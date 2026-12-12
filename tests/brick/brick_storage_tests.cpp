#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "brick/core/storage/DocumentStore.h"
#include "brick/core/storage/NorFlashStorage.h"

namespace
{

using brick::Status;
using brick::core::storage::DocumentStore;
using brick::core::storage::NorFlashStorage;

/// EEPROM in memory that can lose power: after cut_after more bytes a write
/// stops half way and fails. Reads longer than max_read are refused, as a
/// bus with a short timeout would.
class TestStorage final : public brick::interfaces::storage::IByteStorage
{
public:
    explicit TestStorage(std::size_t size) : bytes(size, 0xFF) {}

    Status read(std::uint32_t address, void* data, std::size_t size) override
    {
        if (address + size > bytes.size() || size > max_read)
            return Status::invalid_argument;
        std::memcpy(data, bytes.data() + address, size);
        ++reads;
        return Status::ok;
    }

    Status write(std::uint32_t address, const void* data, std::size_t size) override
    {
        if (address + size > bytes.size())
            return Status::invalid_argument;
        const auto* from = static_cast<const std::uint8_t*>(data);
        for (std::size_t index = 0; index < size; ++index)
        {
            if (cut_after == 0)
                return Status::error;
            if (cut_after > 0)
                --cut_after;
            bytes[address + index] = from[index];
        }
        return Status::ok;
    }

    std::vector<std::uint8_t> bytes;
    long                      cut_after = -1;  ///< bytes still written before the power goes; -1: never
    std::size_t               max_read  = 1U << 20;
    std::size_t               reads     = 0;
};

std::string read_text(DocumentStore& store, Status expected = Status::ok)
{
    char        buffer[4096];
    std::size_t size   = 99;
    const auto  status = store.read(buffer, sizeof(buffer), size);
    assert(status == expected);
    if (status != Status::ok)
    {
        assert(size == 0);
        return "";
    }
    return std::string(buffer, size);
}

void write_text(DocumentStore& store, const std::string& text, Status expected = Status::ok)
{
    assert(store.write(text.data(), text.size()) == expected);
}

void test_blank_and_layout()
{
    TestStorage   storage(1024);
    DocumentStore store(storage, 100, 200);
    assert(store.capacity() == 200);
    assert(store.footprint() == 2 * (DocumentStore::kHeaderBytes + 200));
    read_text(store, Status::not_found);

    DocumentStore aligned(storage, 0, 100, 64);
    assert(aligned.footprint() == 256);
    write_text(aligned, "abc");
    // Only the store's own bytes are touched.
    for (std::size_t index = 256; index < storage.bytes.size(); ++index)
        assert(storage.bytes[index] == 0xFF);
}

void test_write_read_and_alternate()
{
    TestStorage   storage(1024);
    DocumentStore store(storage, 0, 200);
    write_text(store, "first");
    assert(read_text(store) == "first");
    write_text(store, "second, longer");
    assert(read_text(store) == "second, longer");
    write_text(store, "");
    assert(read_text(store).empty());
    write_text(store, "fourth");

    // A new store on the same bytes (a restart) reads the newest.
    DocumentStore again(storage, 0, 200);
    assert(read_text(again) == "fourth");
    write_text(again, "fifth");
    DocumentStore third(storage, 0, 200);
    assert(read_text(third) == "fifth");
}

void test_power_cut_keeps_the_previous_one()
{
    for (long cut = 0; cut < 40; ++cut)
    {
        TestStorage   storage(1024);
        DocumentStore store(storage, 0, 64);
        write_text(store, "the old document");
        write_text(store, "the one before");
        storage.cut_after = cut;  // in the document (16 bytes) or in its header (16 more)
        write_text(store, "the new document", cut < 32 ? Status::error : Status::ok);
        storage.cut_after = -1;
        DocumentStore restarted(storage, 0, 64);
        assert(read_text(restarted) == (cut < 32 ? "the one before" : "the new document"));
        // The next write goes over the damaged copy, not over the whole one.
        write_text(store, "again");
        DocumentStore later(storage, 0, 64);
        assert(read_text(later) == "again");
    }
}

void test_damaged_copy_is_passed_over()
{
    TestStorage   storage(1024);
    DocumentStore store(storage, 0, 64);
    write_text(store, "older");
    write_text(store, "newer");
    // "newer" lies in the second copy: one of its bytes goes bad.
    storage.bytes[store.footprint() / 2 + DocumentStore::kHeaderBytes + 4] ^= 0x01;
    DocumentStore restarted(storage, 0, 64);
    assert(read_text(restarted) == "older");
    // Written over the bad copy: "older" survives a cut in this write too.
    storage.cut_after = 2;
    write_text(restarted, "newest", Status::error);
    storage.cut_after = -1;
    DocumentStore later(storage, 0, 64);
    assert(read_text(later) == "older");
}

void test_limits_and_erase()
{
    TestStorage   storage(1024);
    DocumentStore store(storage, 0, 8);
    write_text(store, "123456789", Status::invalid_argument);
    write_text(store, "12345678");
    char        small[4];
    std::size_t size = 0;
    assert(store.read(small, sizeof(small), size) == Status::no_memory && size == 0);
    assert(store.read(nullptr, 8, size) == Status::invalid_argument);
    assert(store.erase() == Status::ok);
    read_text(store, Status::not_found);
    DocumentStore restarted(storage, 0, 8);
    read_text(restarted, Status::not_found);
    write_text(restarted, "back");
    assert(read_text(restarted) == "back");
}

void test_reads_in_pieces()
{
    TestStorage   storage(8192);
    DocumentStore store(storage, 0, 3000);
    std::string   text;
    for (int index = 0; text.size() < 2900; ++index)
        text += "line " + std::to_string(index) + "\n";
    write_text(store, text);
    storage.max_read = 512;
    storage.reads    = 0;
    assert(read_text(store) == text);
    assert(storage.reads == 2 + (text.size() + 511) / 512);
}

void test_sequence_wraps()
{
    // Copy 0 written with the last sequence number before the wrap: a
    // document written after it (sequence 0) is still the newer one.
    TestStorage   storage(1024);
    DocumentStore store(storage, 0, 32);
    write_text(store, "a");
    std::uint32_t header[4];
    std::memcpy(header, storage.bytes.data(), sizeof(header));
    assert(header[1] == 1);
    // FNV-1a of the sequence, the size and the byte, as the store checks it.
    const std::uint32_t last   = 0xFFFFFFFFU;
    const std::uint8_t  part[] = { 0xFF, 0xFF, 0xFF, 0xFF, 1, 0, 0, 0, 'a' };
    std::uint32_t       hash   = 2166136261U;
    for (const std::uint8_t byte : part)
        hash = (hash ^ byte) * 16777619U;
    header[1] = last;
    header[3] = hash;
    std::memcpy(storage.bytes.data(), header, sizeof(header));
    DocumentStore restarted(storage, 0, 32);
    assert(read_text(restarted) == "a");
    write_text(restarted, "b");
    std::memcpy(header, storage.bytes.data() + 48, sizeof(header));
    assert(header[1] == 0);
    DocumentStore later(storage, 0, 32);
    assert(read_text(later) == "b");
}

/// NOR flash in memory as the chip behaves: programming only clears bits,
/// erasing sets a 4 KB sector to 0xFF; erases counted.
class TestNorFlash final : public brick::interfaces::storage::INorFlash
{
public:
    explicit TestNorFlash(std::size_t size) : bytes(size, 0xFF) {}

    Status read_id(brick::interfaces::storage::JedecId& id) override
    {
        id = { 0xEF, 0x40, 0x17 };
        return Status::ok;
    }

    Status read(std::uint32_t address, void* data, std::size_t size) override
    {
        if (address + size > bytes.size())
            return Status::invalid_argument;
        std::memcpy(data, bytes.data() + address, size);
        return Status::ok;
    }

    Status erase_sector(std::uint32_t address) override
    {
        const std::size_t start = address - address % kSectorBytes;
        std::fill(bytes.begin() + static_cast<long>(start), bytes.begin() + static_cast<long>(start + kSectorBytes),
                  0xFF);
        ++erases;
        return Status::ok;
    }

    Status program(std::uint32_t address, const void* data, std::size_t size) override
    {
        if (address + size > bytes.size())
            return Status::invalid_argument;
        const auto* from = static_cast<const std::uint8_t*>(data);
        for (std::size_t index = 0; index < size; ++index)
            bytes[address + index] &= from[index];
        ++programs;
        return Status::ok;
    }

    std::vector<std::uint8_t> bytes;
    int                       erases   = 0;
    int                       programs = 0;
};

void test_nor_flash_storage()
{
    constexpr std::size_t     kSector = NorFlashStorage::kSectorBytes;
    TestNorFlash              flash(8 * kSector);
    std::vector<std::uint8_t> sector(kSector);
    // Three sectors from the second one on.
    NorFlashStorage storage(flash, kSector, 3 * kSector, sector.data());
    assert(storage.size() == 3 * kSector);

    // Into erased flash: programmed in place, nothing erased.
    const char hello[] = "hello";
    assert(storage.write(10, hello, 5) == Status::ok);
    assert(flash.erases == 0 && flash.bytes[kSector + 10] == 'h');
    char back[8] = {};
    assert(storage.read(10, back, 5) == Status::ok && std::memcmp(back, "hello", 5) == 0);

    // The same again: nothing done; bits only cleared ("L" over "l"):
    // programmed in place; bits set: the sector merged and erased.
    const int programs = flash.programs;
    assert(storage.write(10, hello, 5) == Status::ok);
    assert(flash.programs == programs && flash.erases == 0);
    assert(storage.write(11, "E", 1) == Status::ok);
    assert(flash.erases == 0 && flash.bytes[kSector + 11] == 'E');
    assert(storage.write(12, "zz", 2) == Status::ok);  // z sets bits l has clear
    assert(flash.erases == 1);
    assert(storage.read(10, back, 5) == Status::ok && std::memcmp(back, "hEzzo", 5) == 0);

    // Across a sector's end, and a whole sector: the whole one written blind.
    std::vector<std::uint8_t> big(kSector + 100);
    for (std::size_t index = 0; index < big.size(); ++index)
        big[index] = static_cast<std::uint8_t>(index * 7);
    assert(storage.write(kSector - 50, big.data(), big.size()) == Status::ok);
    std::vector<std::uint8_t> read_back(big.size());
    assert(storage.read(kSector - 50, read_back.data(), read_back.size()) == Status::ok && read_back == big);
    assert(storage.read(10, back, 5) == Status::ok && std::memcmp(back, "hEzzo", 5) == 0);
    // Outside the region nothing changed.
    assert(flash.bytes[kSector - 1] == 0xFF && flash.bytes[4 * kSector] == 0xFF);

    // Refused: beyond the region, no buffer, a region off the sectors.
    assert(storage.write(3 * kSector - 2, hello, 5) == Status::invalid_argument);
    assert(storage.read(3 * kSector, back, 1) == Status::invalid_argument);
    NorFlashStorage no_buffer(flash, 0, kSector, nullptr);
    assert(no_buffer.write(0, hello, 1) == Status::invalid_argument);
    NorFlashStorage off(flash, 100, kSector, sector.data());
    assert(off.read(0, back, 1) == Status::invalid_argument);

    // A document store on it, as a panel keeps a file in NOR.
    DocumentStore document(storage, 0, 1000, kSector);
    assert(document.write("{\"a\": 1}", 8) == Status::ok);
    assert(read_text(document) == "{\"a\": 1}");
}

}  // namespace

int main()
{
    test_nor_flash_storage();
    test_blank_and_layout();
    test_write_read_and_alternate();
    test_power_cut_keeps_the_previous_one();
    test_damaged_copy_is_passed_over();
    test_limits_and_erase();
    test_reads_in_pieces();
    test_sequence_wraps();
    std::puts("brick_storage_tests: ok");
    return 0;
}
