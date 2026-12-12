#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "brick/core/crypto/Sha256.h"
#include "brick/core/logging/NullLogger.h"
#include "brick/core/storage/NorFlashStorage.h"
#include "brick/core/update/FirmwareImage.h"
#include "brick/core/update/FirmwareInstaller.h"
#include "brick/core/update/NorFirmwareUpdate.h"
#include "brick/core/update/UpdateRecord.h"

namespace
{

using brick::Status;
using brick::core::crypto::Sha256;
using brick::core::storage::NorFlashStorage;
using brick::core::update::FirmwareImageHeader;
using brick::core::update::FirmwareInstaller;
using brick::core::update::FirmwareLayout;
using brick::core::update::FirmwareRegion;
using brick::core::update::NorFirmwareUpdate;
using brick::core::update::UpdateRecord;
using brick::core::update::UpdateRecordStore;
using brick::core::update::UpdateResult;
using brick::core::update::UpdateState;
using Bytes = std::vector<std::uint8_t>;

std::string hex(const Sha256::Digest& digest)
{
    std::string text;
    char        pair[3];
    for (const std::uint8_t byte : digest)
    {
        std::snprintf(pair, sizeof(pair), "%02x", byte);
        text += pair;
    }
    return text;
}

/// The power of the pretend device: after cut_after more erase or program
/// steps the power goes; the step under way is left half done and every
/// access fails until on() again.
struct Power
{
    long cut_after = -1;  ///< steps still done; -1: never cut
    bool off       = false;
    long steps     = 0;  ///< steps done since the last count reset

    /// Whether the next step may run; false: it is cut half way.
    bool step()
    {
        if (off)
            return false;
        ++steps;
        if (cut_after == 0)
        {
            off = true;
            return false;
        }
        if (cut_after > 0)
            --cut_after;
        return true;
    }

    void on()
    {
        off       = false;
        cut_after = -1;
    }
};

/// A NOR flash chip in memory on the pretend power.
class TestNor final : public brick::interfaces::storage::INorFlash
{
public:
    TestNor(Power& power, std::size_t size) : bytes(size, 0xFF), power_(power) {}

    Status read_id(brick::interfaces::storage::JedecId& id) override
    {
        id = { 0xEF, 0x40, 0x17 };
        return Status::ok;
    }

    Status read(std::uint32_t address, void* data, std::size_t size) override
    {
        if (power_.off)
            return Status::error;
        if (address + size > bytes.size())
            return Status::invalid_argument;
        std::memcpy(data, bytes.data() + address, size);
        return Status::ok;
    }

    Status erase_sector(std::uint32_t address) override
    {
        if (address >= bytes.size())
            return Status::invalid_argument;
        if (power_.off)
            return Status::error;
        const std::size_t start = address - address % kSectorBytes;
        const bool        whole = power_.step();
        const std::size_t end   = whole ? start + kSectorBytes : start + kSectorBytes / 2;
        std::memset(bytes.data() + start, 0xFF, end - start);
        return whole ? Status::ok : Status::error;
    }

    Status program(std::uint32_t address, const void* data, std::size_t size) override
    {
        if (address + size > bytes.size())
            return Status::invalid_argument;
        if (power_.off)
            return Status::error;
        const bool        whole = power_.step();
        const std::size_t count = whole ? size : size / 2;
        const auto*       from  = static_cast<const std::uint8_t*>(data);
        for (std::size_t index = 0; index < count; ++index)
            bytes[address + index] &= from[index];
        return whole ? Status::ok : Status::error;
    }

    Bytes bytes;

private:
    Power& power_;
};

/// A microcontroller's flash in memory on the pretend power: two banks of
/// eight 4 KB sectors, programmed 32 bytes at a time into erased bytes only.
class TestFlash final : public brick::interfaces::storage::IInternalFlash
{
public:
    static constexpr std::uint32_t kBank1  = 0x08000000;
    static constexpr std::uint32_t kBank2  = 0x08100000;
    static constexpr std::uint32_t kBank   = 0x8000;
    static constexpr std::uint32_t kSector = 0x1000;

    explicit TestFlash(Power& power) : bank1(kBank, 0xFF), bank2(kBank, 0xFF), power_(power) {}

    std::size_t program_unit() const override { return 32; }

    Status sector(std::uint32_t address, std::uint32_t& start, std::uint32_t& size) const override
    {
        if (at(address) == nullptr)
            return Status::invalid_argument;
        start = address - address % kSector;
        size  = kSector;
        return Status::ok;
    }

    Status read(std::uint32_t address, void* data, std::size_t size) override
    {
        if (power_.off)
            return Status::error;
        const std::uint8_t* from = at(address);
        if (from == nullptr || at(static_cast<std::uint32_t>(address + size - 1U)) == nullptr)
            return Status::invalid_argument;
        std::memcpy(data, from, size);
        ++reads;
        return Status::ok;
    }

    Status erase_sector(std::uint32_t address) override
    {
        std::uint8_t* to = at(address - address % kSector);
        if (to == nullptr)
            return Status::invalid_argument;
        assert(address >= kBank1 + kProtected || address >= kBank2);  // never the bootloader's sectors
        if (power_.off)
            return Status::error;
        const bool whole = power_.step();
        std::memset(to, 0xFF, whole ? kSector : kSector / 3);
        ++erases;
        return whole ? Status::ok : Status::error;
    }

    Status program(std::uint32_t address, const void* data, std::size_t size) override
    {
        std::uint8_t* to = at(address);
        if (to == nullptr || at(static_cast<std::uint32_t>(address + size - 1U)) == nullptr || address % 32U != 0
            || size % 32U != 0)
            return Status::invalid_argument;
        for (std::size_t index = 0; index < size; ++index)
            if (to[index] != 0xFF)
                return Status::error;  // not erased: the real flash would break its check code
        if (power_.off)
            return Status::error;
        const bool whole = power_.step();
        std::memcpy(to, data, whole ? size : size / 2);
        return whole ? Status::ok : Status::error;
    }

    std::uint8_t* at(std::uint32_t address)
    {
        if (address >= kBank1 && address < kBank1 + kBank)
            return bank1.data() + (address - kBank1);
        if (address >= kBank2 && address < kBank2 + kBank)
            return bank2.data() + (address - kBank2);
        return nullptr;
    }
    const std::uint8_t* at(std::uint32_t address) const { return const_cast<TestFlash*>(this)->at(address); }

    static constexpr std::uint32_t kProtected = 0x2000;  ///< the bootloader's two sectors at the start of bank 1

    Bytes bank1;
    Bytes bank2;
    int   reads  = 0;
    int   erases = 0;

private:
    Power& power_;
};

constexpr FirmwareRegion kAreas[] = {
    { TestFlash::kBank1 + TestFlash::kProtected, TestFlash::kBank - TestFlash::kProtected },
    { TestFlash::kBank2, TestFlash::kBank },
};

constexpr std::uint32_t kSlotBytes  = 0x10000;
constexpr std::uint32_t kRecordBase = 2 * kSlotBytes;
constexpr std::uint32_t kNorBytes   = kRecordBase + 0x4000;

FirmwareLayout layout()
{
    FirmwareLayout layout;
    layout.program_areas      = kAreas;
    layout.program_area_count = 2;
    layout.program_unit       = 32;
    layout.slots[0]           = 0;
    layout.slots[1]           = kSlotBytes;
    layout.slot_bytes         = kSlotBytes;
    return layout;
}

/// A program: bytes for some regions, as an image (header and payload).
struct Program
{
    std::vector<FirmwareRegion> regions;
    std::vector<Bytes>          parts;
    std::string                 name;

    Bytes image() const
    {
        FirmwareImageHeader header;
        header.region_count = regions.size();
        for (std::size_t index = 0; index < regions.size(); ++index)
        {
            header.regions[index] = regions[index];
            header.payload_bytes += regions[index].bytes;
        }
        std::snprintf(header.description, sizeof(header.description), "%s", name.c_str());
        Sha256 hash;
        header.add_to(hash);
        Bytes payload;
        for (const Bytes& part : parts)
            payload.insert(payload.end(), part.begin(), part.end());
        hash.add(payload.data(), payload.size());
        header.digest = hash.finish();
        Bytes bytes(FirmwareImageHeader::kBytes);
        header.write(bytes.data());
        bytes.insert(bytes.end(), payload.begin(), payload.end());
        return bytes;
    }
};

Program make_program(const char* name, std::uint32_t first, std::uint32_t second, std::uint8_t seed)
{
    Program program;
    program.name = name;
    program.regions.push_back({ kAreas[0].address, first });
    program.regions.push_back({ kAreas[1].address, second });
    for (const FirmwareRegion& region : program.regions)
    {
        Bytes part(region.bytes);
        for (std::size_t index = 0; index < part.size(); ++index)
            part[index] = static_cast<std::uint8_t>((index * 31U + seed + index / 251U) & 0xFFU);
        // Some erased-looking bytes inside, as a real program has.
        if (part.size() > 100)
            std::memset(part.data() + 40, 0xFF, 50);
        program.parts.push_back(part);
    }
    return program;
}

/// Puts program into the internal flash the way a debug probe does.
void flash_by_probe(TestFlash& flash, const Program& program)
{
    std::fill(flash.bank1.begin() + TestFlash::kProtected, flash.bank1.end(), 0xFF);
    std::fill(flash.bank2.begin(), flash.bank2.end(), 0xFF);
    for (std::size_t index = 0; index < program.regions.size(); ++index)
        std::memcpy(flash.at(program.regions[index].address), program.parts[index].data(), program.parts[index].size());
}

/// Whether the internal flash holds program (and nothing else in its areas).
bool flash_holds(TestFlash& flash, const Program& program)
{
    Bytes expected1(TestFlash::kBank - TestFlash::kProtected, 0xFF);
    Bytes expected2(TestFlash::kBank, 0xFF);
    for (std::size_t index = 0; index < program.regions.size(); ++index)
    {
        const FirmwareRegion& region = program.regions[index];
        Bytes&                target = region.address >= TestFlash::kBank2 ? expected2 : expected1;
        const std::uint32_t   at =
            region.address - (region.address >= TestFlash::kBank2 ? TestFlash::kBank2 : kAreas[0].address);
        std::memcpy(target.data() + at, program.parts[index].data(), program.parts[index].size());
    }
    return std::equal(expected1.begin(), expected1.end(), flash.bank1.begin() + TestFlash::kProtected)
           && std::equal(expected2.begin(), expected2.end(), flash.bank2.begin());
}

/// The pretend device: NOR, internal flash, record, a program's updater and
/// the bootloader's installer, as the ST-1656 has them.
struct Device
{
    Device()
        : nor(power, kNorBytes), flash(power), record_area(nor, kRecordBase, 0x4000, sector.data()),
          records(record_area, 0, NorFlashStorage::kSectorBytes),
          updater(nor, records, the_layout, buffer.data(), buffer.size(), "program in use", restart, this),
          installer(nor, flash, records, the_layout, buffer.data(), buffer.size(), logger)
    {
    }

    static void restart(void* context) { ++static_cast<Device*>(context)->restarts; }

    UpdateRecord record()
    {
        UpdateRecord record;
        assert(records.load(record) == Status::ok);
        return record;
    }

    /// The image sent to the program in pieces of piece bytes.
    Status send(const Bytes& image, std::size_t piece = 700)
    {
        if (const Status status = updater.begin(static_cast<std::uint32_t>(image.size())); !is_ok(status))
            return status;
        for (std::size_t at = 0; at < image.size(); at += piece)
        {
            std::size_t       written = 0;
            const std::size_t size    = image.size() - at < piece ? image.size() - at : piece;
            if (const Status status = updater.write(image.data() + at, size, written); !is_ok(status))
                return status;
            assert(written == size);
        }
        return updater.finish();
    }

    Power                            power;
    TestNor                          nor;
    TestFlash                        flash;
    std::vector<std::uint8_t>        sector = std::vector<std::uint8_t>(NorFlashStorage::kSectorBytes);
    NorFlashStorage                  record_area;
    UpdateRecordStore                records;
    FirmwareLayout                   the_layout = layout();
    std::vector<std::uint8_t>        buffer     = std::vector<std::uint8_t>(1000);
    brick::core::logging::NullLogger logger;
    NorFirmwareUpdate                updater;
    FirmwareInstaller                installer;
    int                              restarts = 0;
};

void test_sha256()
{
    Sha256 hash;
    assert(hex(hash.finish()) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    hash.add("abc", 3);
    assert(hex(hash.finish()) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    const char two_blocks[] = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    hash.add(two_blocks, sizeof(two_blocks) - 1U);
    assert(hex(hash.finish()) == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    // A million 'a' in pieces of odd sizes.
    std::vector<char> letters(1000, 'a');
    std::size_t       left = 1000000;
    for (std::size_t piece = 1; left > 0; piece = piece % 900U + 13U)
    {
        const std::size_t size = piece < left ? piece : left;
        hash.add(letters.data(), size);
        left -= size;
    }
    assert(hex(hash.finish()) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
    // Each length around a block's end gives what one piece gives.
    for (std::size_t length = 50; length < 140; ++length)
    {
        Bytes message(length);
        for (std::size_t index = 0; index < length; ++index)
            message[index] = static_cast<std::uint8_t>(index * 7U);
        hash.add(message.data(), length);
        const Sha256::Digest whole = hash.finish();
        hash.add(message.data(), length / 3U);
        hash.add(message.data() + length / 3U, length - length / 3U);
        assert(hash.finish() == whole);
    }
}

void test_header()
{
    const Program       program = make_program("v1.2.3 2026-12-12", 3000, 1000, 1);
    const Bytes         image   = program.image();
    FirmwareImageHeader header;
    assert(header.parse(image.data()) == Status::ok);
    assert(header.region_count == 2 && header.payload_bytes == 4000);
    assert(std::strcmp(header.description, "v1.2.3 2026-12-12") == 0);
    Bytes again(FirmwareImageHeader::kBytes);
    header.write(again.data());
    assert(std::equal(again.begin(), again.end(), image.begin()));
    assert(header.fits(layout()));

    Bytes broken = image;
    broken[0]    = 'X';
    assert(header.parse(broken.data()) == Status::not_supported);
    broken    = image;
    broken[8] = 1;  // payload bytes not the regions' sum
    assert(header.parse(broken.data()) == Status::invalid_argument);
    broken     = image;
    broken[12] = 0;  // no region
    assert(header.parse(broken.data()) == Status::invalid_argument);
    broken      = image;
    broken[200] = 1;  // reserved bytes
    assert(header.parse(broken.data()) == Status::invalid_argument);

    // Regions: inside the areas, on the unit, not sharing a unit.
    FirmwareLayout bounds = layout();
    assert(header.parse(image.data()) == Status::ok);
    header.regions[0].address = TestFlash::kBank1;  // the bootloader's sector
    assert(!header.fits(bounds));
    header.regions[0].address = kAreas[0].address + 4;  // off the unit
    assert(!header.fits(bounds));
    header.regions[0] = { kAreas[0].address, kAreas[0].bytes + 32 };  // past the area
    assert(!header.fits(bounds));
    header.regions[0] = { kAreas[1].address, 40 };
    header.regions[1] = { kAreas[1].address + 32, 32 };  // shares the unit at +32
    assert(!header.fits(bounds));
    header.regions[1] = { kAreas[1].address + 64, 32 };
    assert(header.fits(bounds));
}

void test_record_store()
{
    Device       device;
    UpdateRecord record = device.record();
    assert(record.state == UpdateState::idle && record.current == UpdateRecord::kNoSlot);
    record.state    = UpdateState::trial;
    record.starts   = 2;
    record.current  = 1;
    record.previous = 0;
    record.result   = UpdateResult::rolled_back;
    assert(device.records.save(record) == Status::ok);
    const UpdateRecord back = device.record();
    assert(back.state == UpdateState::trial && back.starts == 2 && back.current == 1 && back.previous == 0
           && back.next == UpdateRecord::kNoSlot && back.result == UpdateResult::rolled_back);
}

void test_upload()
{
    Device        device;
    const Program program = make_program("new", 5000, 3000, 2);
    const Bytes   image   = program.image();
    assert(device.updater.load() == Status::ok && !device.updater.trial());
    assert(device.send(image, 333) == Status::ok);
    UpdateRecord record = device.record();
    assert(record.state == UpdateState::pending && record.next == 0);
    assert(std::equal(image.begin(), image.end(), device.nor.bytes.begin()));
    assert(device.updater.restart() == Status::ok && device.restarts == 1);
    assert(std::strcmp(device.updater.description(), "program in use") == 0);

    // Sent again before the restart: the same slot, still one pending.
    assert(device.send(image, 4096) == Status::ok);
    record = device.record();
    assert(record.state == UpdateState::pending && record.next == 0);

    // A damaged byte: refused at the end, nothing pending.
    Bytes damaged = image;
    damaged[FirmwareImageHeader::kBytes + 1234] ^= 0x10;
    assert(device.send(damaged) == Status::error);
    assert(device.record().state == UpdateState::idle);

    // Not a program image, a region on the bootloader, too big, cut short.
    Bytes other = image;
    other[0]    = 0xE9;  // an ESP32 image
    assert(device.send(other) == Status::not_supported);
    Program low            = make_program("low", 64, 64, 3);
    low.regions[0].address = TestFlash::kBank1;
    assert(device.send(low.image()) == Status::invalid_argument);
    assert(device.updater.begin(kSlotBytes + 1) == Status::no_memory);
    assert(device.updater.begin(static_cast<std::uint32_t>(image.size())) == Status::ok);
    std::size_t written = 0;
    assert(device.updater.write(image.data(), 1000, written) == Status::ok);
    assert(device.updater.finish() == Status::invalid_argument);
    assert(device.record().state == UpdateState::idle);

    // While a new program is on trial no other comes in.
    record       = device.record();
    record.state = UpdateState::trial;
    assert(device.records.save(record) == Status::ok);
    assert(device.updater.begin(static_cast<std::uint32_t>(image.size())) == Status::busy);
}

void test_install_confirm_and_next()
{
    Device        device;
    const Program first  = make_program("first", 6000, 2000, 4);
    const Program second = make_program("second", 9000, 5000, 5);
    const Program third  = make_program("third", 4000, 7000, 6);
    flash_by_probe(device.flash, first);

    // Nothing to do: a start reads the record only.
    assert(device.installer.run() == FirmwareInstaller::Start::program);
    assert(device.flash.erases == 0);

    assert(device.send(second.image()) == Status::ok);
    assert(device.installer.run() == FirmwareInstaller::Start::trial);
    assert(flash_holds(device.flash, second));
    UpdateRecord record = device.record();
    assert(record.state == UpdateState::trial && record.current == 0 && record.previous == 1 && record.starts == 1);

    // The new program works and says so.
    assert(device.updater.load() == Status::ok && device.updater.trial());
    assert(device.updater.confirm() == Status::ok && !device.updater.trial());
    record = device.record();
    assert(record.state == UpdateState::idle && record.result == UpdateResult::installed && record.current == 0);
    assert(device.installer.run() == FirmwareInstaller::Start::program);

    // The next one comes into the other slot; the program in use is the
    // image in slot 0, so it is not copied first.
    assert(device.send(third.image()) == Status::ok);
    assert(device.record().next == 1);
    assert(device.installer.run() == FirmwareInstaller::Start::trial);
    assert(flash_holds(device.flash, third));
    record = device.record();
    assert(record.current == 1 && record.previous == 0);
    FirmwareImageHeader kept;
    assert(brick::core::update::read_image_header(device.nor, 0, kept) == Status::ok);
    assert(std::strcmp(kept.description, "second") == 0);
}

void test_roll_back()
{
    Device        device;
    const Program first  = make_program("first", 6000, 2000, 7);
    const Program second = make_program("second", 9000, 5000, 8);
    flash_by_probe(device.flash, first);
    assert(device.send(second.image()) == Status::ok);

    // Started three times, it never says it works.
    assert(device.installer.run() == FirmwareInstaller::Start::trial);
    assert(device.installer.run() == FirmwareInstaller::Start::trial);
    assert(device.installer.run() == FirmwareInstaller::Start::trial);
    assert(device.record().starts == FirmwareInstaller::kTrialStarts);
    assert(flash_holds(device.flash, second));
    assert(device.installer.run() == FirmwareInstaller::Start::program);
    assert(flash_holds(device.flash, first));
    const UpdateRecord record = device.record();
    assert(record.state == UpdateState::idle && record.result == UpdateResult::rolled_back && record.current == 1
           && record.previous == UpdateRecord::kNoSlot);
    // The program back in use is the copy in slot 1: the next image goes to slot 0.
    assert(device.send(second.image()) == Status::ok);
    assert(device.record().next == 0);
}

void test_program_by_probe_during_trial()
{
    Device        device;
    const Program first  = make_program("first", 6000, 2000, 21);
    const Program second = make_program("second", 9000, 5000, 22);
    const Program third  = make_program("third", 7000, 3000, 23);
    flash_by_probe(device.flash, first);
    assert(device.send(second.image()) == Status::ok);
    assert(device.installer.run() == FirmwareInstaller::Start::trial);

    // Another program through the probe before the new one said it works:
    // it stays, however often the device starts.
    flash_by_probe(device.flash, third);
    for (int start = 0; start < 5; ++start)
        assert(device.installer.run() == FirmwareInstaller::Start::program);
    assert(flash_holds(device.flash, third));
    UpdateRecord record = device.record();
    assert(record.state == UpdateState::idle && record.current == UpdateRecord::kNoSlot
           && record.previous == UpdateRecord::kNoSlot);

    // The next update copies it first, as any program that came by probe.
    assert(device.send(second.image()) == Status::ok);
    assert(device.record().next == 0);
    assert(device.installer.run() == FirmwareInstaller::Start::trial);
    assert(flash_holds(device.flash, second));
    assert(device.record().previous == 1);
    for (int start = 0; start < FirmwareInstaller::kTrialStarts; ++start)
        (void)device.installer.run();
    assert(flash_holds(device.flash, third));
}

void test_rejected_image()
{
    Device        device;
    const Program first  = make_program("first", 6000, 2000, 9);
    const Program second = make_program("second", 9000, 5000, 10);
    flash_by_probe(device.flash, first);
    assert(device.send(second.image()) == Status::ok);
    device.nor.bytes[FirmwareImageHeader::kBytes + 77] ^= 0x01;  // damaged in the chip after the check
    assert(device.installer.run() == FirmwareInstaller::Start::program);
    assert(flash_holds(device.flash, first) && device.flash.erases == 0);
    const UpdateRecord record = device.record();
    assert(record.state == UpdateState::idle && record.result == UpdateResult::rejected);

    // An image with a region on the bootloader put into the slot some other
    // way: refused too, the bootloader's sectors never touched.
    Program low            = make_program("low", 64, 64, 11);
    low.regions[0].address = TestFlash::kBank1;
    const Bytes image      = low.image();
    std::memcpy(device.nor.bytes.data(), image.data(), image.size());
    UpdateRecord pending = device.record();
    pending.state        = UpdateState::pending;
    pending.next         = 0;
    assert(device.records.save(pending) == Status::ok);
    assert(device.installer.run() == FirmwareInstaller::Start::program);
    assert(flash_holds(device.flash, first));
    assert(device.record().result == UpdateResult::rejected);
}

/// The power goes after each step of an update in turn; at the next start
/// the update goes on and ends with the new program on trial, the old one
/// kept in a slot.
void test_power_cuts_while_installing()
{
    const Program first  = make_program("first", 6000, 2000, 12);
    const Program second = make_program("second", 9000, 5000, 13);

    long steps = 0;
    {
        Device device;
        flash_by_probe(device.flash, first);
        assert(device.send(second.image()) == Status::ok);
        device.power.steps = 0;
        assert(device.installer.run() == FirmwareInstaller::Start::trial);
        steps = device.power.steps;
    }
    assert(steps > 20);
    for (long cut = 0; cut < steps; ++cut)
    {
        Device device;
        flash_by_probe(device.flash, first);
        assert(device.send(second.image()) == Status::ok);
        device.power.cut_after = cut;
        (void)device.installer.run();
        assert(device.power.off);
        device.power.on();
        // Starts until one starts a program: no more than a few.
        FirmwareInstaller::Start start = device.installer.run();
        assert(start == FirmwareInstaller::Start::trial);
        assert(flash_holds(device.flash, second));
        const UpdateRecord record = device.record();
        assert(record.state == UpdateState::trial && record.current == 0 && record.previous == 1);
        assert(record.starts >= 1 && record.starts <= 2);
        // The copy of the first program is whole: going back gives it.
        for (int start = 0; start < 5 && device.record().state == UpdateState::trial; ++start)
            (void)device.installer.run();
        assert(flash_holds(device.flash, first));
        assert(device.record().result == UpdateResult::rolled_back);
    }
}

/// The power goes during the way back: the next start finishes it.
void test_power_cuts_while_rolling_back()
{
    const Program first  = make_program("first", 6000, 2000, 14);
    const Program second = make_program("second", 9000, 5000, 15);

    auto prepare = [&](Device& device)
    {
        flash_by_probe(device.flash, first);
        assert(device.send(second.image()) == Status::ok);
        for (int start = 0; start < FirmwareInstaller::kTrialStarts; ++start)
            assert(device.installer.run() == FirmwareInstaller::Start::trial);
        device.power.steps = 0;
    };
    long steps = 0;
    {
        Device device;
        prepare(device);
        assert(device.installer.run() == FirmwareInstaller::Start::program);
        steps = device.power.steps;
    }
    for (long cut = 0; cut < steps; ++cut)
    {
        Device device;
        prepare(device);
        device.power.cut_after = cut;
        (void)device.installer.run();
        device.power.on();
        assert(device.installer.run() == FirmwareInstaller::Start::program);
        assert(flash_holds(device.flash, first));
        assert(device.record().result == UpdateResult::rolled_back);
    }
}

/// The power goes while the program takes an image: the program in use
/// stays and nothing is pending (or the whole image is).
void test_power_cuts_while_receiving()
{
    const Program first  = make_program("first", 6000, 2000, 16);
    const Program second = make_program("second", 9000, 5000, 17);
    for (long cut = 0; cut < 60; ++cut)
    {
        Device device;
        flash_by_probe(device.flash, first);
        device.power.cut_after = cut;
        const Status status    = device.send(second.image());
        device.power.on();
        const UpdateRecord record = device.record();
        if (is_ok(status))
            assert(record.state == UpdateState::pending);
        const FirmwareInstaller::Start start = device.installer.run();
        if (record.state == UpdateState::pending)
        {
            assert(start == FirmwareInstaller::Start::trial && flash_holds(device.flash, second));
        }
        else
        {
            assert(start == FirmwareInstaller::Start::program && flash_holds(device.flash, first));
        }
    }
}

}  // namespace

int main()
{
    test_sha256();
    test_header();
    test_record_store();
    test_upload();
    test_install_confirm_and_next();
    test_roll_back();
    test_program_by_probe_during_trial();
    test_rejected_image();
    test_power_cuts_while_installing();
    test_power_cuts_while_rolling_back();
    test_power_cuts_while_receiving();
    std::puts("brick_update_tests: ok");
    return 0;
}
