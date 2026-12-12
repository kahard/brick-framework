#include "brick/core/update/FirmwareInstaller.h"

#include <cstring>

namespace brick::core::update
{

namespace
{
    constexpr char kTag[] = "firmware";

    constexpr char kBackupDescription[] = "the program before an update";

    std::uint32_t round_up(std::uint32_t value, std::uint32_t unit)
    {
        return (value + unit - 1U) / unit * unit;
    }
}  // namespace

FirmwareInstaller::FirmwareInstaller(interfaces::storage::INorFlash& images, interfaces::storage::IInternalFlash& flash,
                                     UpdateRecordStore& records, const FirmwareLayout& layout, std::uint8_t* buffer,
                                     std::size_t buffer_bytes, interfaces::logging::ILogger& logger)
    : images_(images), flash_(flash), records_(records), layout_(layout), buffer_(buffer),
      buffer_bytes_(layout.program_unit == 0 ? 0 : buffer_bytes - buffer_bytes % layout.program_unit), logger_(logger)
{
}

FirmwareInstaller::Start FirmwareInstaller::run()
{
    if (buffer_ == nullptr || buffer_bytes_ == 0 || flash_.program_unit() != layout_.program_unit)
    {
        logger_.error(kTag, "no buffer, or the layout's program unit is not the flash's: no update");
        return Start::program;
    }
    UpdateRecord record;
    if (const Status status = records_.load(record); !is_ok(status))
    {
        logger_.error(kTag, "the update record cannot be read: %s", to_string(status));
        return Start::program;
    }
    switch (record.state)
    {
        case UpdateState::pending:
            return take_pending_(record);
        case UpdateState::installing:
            return install_next_(record);
        case UpdateState::trial:
            if (replaced_(record))
            {
                logger_.info(kTag, "the program in the flash is not the one on trial (a debug probe wrote it?): "
                                   "the trial ends, it starts as it is");
                record.state    = UpdateState::idle;
                record.current  = UpdateRecord::kNoSlot;
                record.previous = UpdateRecord::kNoSlot;
                record.starts   = 0;
                (void)save_(record);
                return Start::program;
            }
            if (record.starts >= kTrialStarts)
            {
                logger_.error(kTag, "the new program did not say it works in %u starts: back to the one before",
                              static_cast<unsigned>(record.starts));
                record.state = UpdateState::rolling_back;
                if (!is_ok(save_(record)))
                    return Start::trial;
                return roll_back_(record);
            }
            ++record.starts;
            if (!is_ok(save_(record)))
                return Start::trial;
            logger_.info(kTag, "the new program on trial: start %u of %u", static_cast<unsigned>(record.starts),
                         static_cast<unsigned>(kTrialStarts));
            return Start::trial;
        case UpdateState::rolling_back:
            return roll_back_(record);
        case UpdateState::idle:
        default:
            return Start::program;
    }
}

FirmwareInstaller::Start FirmwareInstaller::take_pending_(UpdateRecord& record)
{
    FirmwareImageHeader header;
    if (const Status status = check_slot_(record.next, header); !is_ok(status))
    {
        logger_.error(kTag, "the image in slot %u is damaged or not for this device (%s): nothing changes",
                      static_cast<unsigned>(record.next), to_string(status));
        record.state  = UpdateState::idle;
        record.next   = UpdateRecord::kNoSlot;
        record.result = UpdateResult::rejected;
        (void)save_(record);
        return Start::program;
    }
    logger_.info(kTag, "a new program in slot %u: %s, %lu bytes", static_cast<unsigned>(record.next),
                 header.description, static_cast<unsigned long>(header.payload_bytes));

    std::uint8_t previous = UpdateRecord::kNoSlot;
    if (record.current < 2U && record.current != record.next)
    {
        FirmwareImageHeader running;
        if (is_ok(check_slot_(record.current, running)) && flash_holds_(running))
            previous = record.current;
    }
    if (previous == UpdateRecord::kNoSlot)
    {
        const std::uint8_t spare = record.next == 0 ? 1 : 0;
        logger_.info(kTag, "copying the program in use into slot %u first", static_cast<unsigned>(spare));
        if (const Status status = back_up_(spare); !is_ok(status))
        {
            logger_.error(kTag, "the program in use cannot be copied (%s): no update", to_string(status));
            record.state  = UpdateState::idle;
            record.next   = UpdateRecord::kNoSlot;
            record.result = UpdateResult::failed;
            (void)save_(record);
            return Start::program;
        }
        previous = spare;
    }
    record.state    = UpdateState::installing;
    record.previous = previous;
    if (!is_ok(save_(record)))
        return Start::program;
    return install_next_(record);
}

FirmwareInstaller::Start FirmwareInstaller::install_next_(UpdateRecord& record)
{
    logger_.info(kTag, "writing the program of slot %u", static_cast<unsigned>(record.next));
    if (const Status status = install_(record.next); !is_ok(status))
    {
        logger_.error(kTag, "the new program cannot be written (%s): back to the one before", to_string(status));
        record.state = UpdateState::rolling_back;
        if (!is_ok(save_(record)))
            return Start::program;
        return roll_back_(record);
    }
    record.state   = UpdateState::trial;
    record.current = record.next;
    record.next    = UpdateRecord::kNoSlot;
    record.starts  = 1;
    (void)save_(record);
    logger_.info(kTag, "the new program is written: start 1 of %u on trial", static_cast<unsigned>(kTrialStarts));
    return Start::trial;
}

FirmwareInstaller::Start FirmwareInstaller::roll_back_(UpdateRecord& record)
{
    if (record.previous >= 2U)
    {
        logger_.error(kTag, "no program to go back to");
        record.state  = UpdateState::idle;
        record.result = UpdateResult::failed;
        (void)save_(record);
        return Start::program;
    }
    logger_.info(kTag, "writing the program of slot %u back", static_cast<unsigned>(record.previous));
    if (const Status status = install_(record.previous); !is_ok(status))
    {
        // The record stays: the next start tries again.
        logger_.error(kTag, "the program before cannot be written back: %s", to_string(status));
        return Start::program;
    }
    record.state    = UpdateState::idle;
    record.current  = record.previous;
    record.previous = UpdateRecord::kNoSlot;
    record.next     = UpdateRecord::kNoSlot;
    record.starts   = 0;
    record.result   = UpdateResult::rolled_back;
    (void)save_(record);
    logger_.info(kTag, "the program before is back");
    return Start::program;
}

Status FirmwareInstaller::check_slot_(std::uint8_t slot, FirmwareImageHeader& header)
{
    if (slot >= 2U)
        return Status::invalid_argument;
    const std::uint32_t base = layout_.slots[slot];
    if (const Status status = read_image_header(images_, base, header); !is_ok(status))
        return status;
    if (!header.fits(layout_) || header.payload_bytes > layout_.slot_bytes - FirmwareImageHeader::kBytes)
        return Status::invalid_argument;
    return check_image(images_, base, header, buffer_, buffer_bytes_);
}

bool FirmwareInstaller::flash_holds_(const FirmwareImageHeader& header)
{
    crypto::Sha256 hash;
    header.add_to(hash);
    for (std::size_t index = 0; index < header.region_count; ++index)
    {
        std::uint32_t at   = header.regions[index].address;
        std::uint32_t left = header.regions[index].bytes;
        while (left > 0)
        {
            const std::uint32_t piece = left < buffer_bytes_ ? left : static_cast<std::uint32_t>(buffer_bytes_);
            if (!is_ok(flash_.read(at, buffer_, piece)))
                return false;
            hash.add(buffer_, piece);
            at += piece;
            left -= piece;
        }
    }
    return hash.finish() == header.digest;
}

bool FirmwareInstaller::replaced_(const UpdateRecord& record)
{
    FirmwareImageHeader on_trial;
    if (record.current >= 2U || !is_ok(read_image_header(images_, layout_.slots[record.current], on_trial))
        || !on_trial.fits(layout_))
        return false;  // nothing to compare with: the trial goes on
    return !flash_holds_(on_trial);
}

bool FirmwareInstaller::blank_(std::uint32_t address, std::uint32_t size)
{
    while (size > 0)
    {
        const std::uint32_t piece = size < buffer_bytes_ ? size : static_cast<std::uint32_t>(buffer_bytes_);
        if (!is_ok(flash_.read(address, buffer_, piece)))
            return false;
        for (std::uint32_t index = 0; index < piece; ++index)
            if (buffer_[index] != 0xFF)
                return false;
        address += piece;
        size -= piece;
    }
    return true;
}

Status FirmwareInstaller::back_up_(std::uint8_t slot)
{
    FirmwareImageHeader header;
    if (layout_.program_area_count > FirmwareImageHeader::kMaxRegions)
        return Status::not_supported;
    // Each program area up to its last byte that is not erased.
    for (std::size_t area = 0; area < layout_.program_area_count; ++area)
    {
        const FirmwareRegion& room = layout_.program_areas[area];
        std::uint32_t         used = 0;
        std::uint32_t         end  = room.bytes;
        while (end > 0 && used == 0)
        {
            const std::uint32_t piece = end < buffer_bytes_ ? end : static_cast<std::uint32_t>(buffer_bytes_);
            if (const Status status = flash_.read(room.address + end - piece, buffer_, piece); !is_ok(status))
                return status;
            for (std::uint32_t index = piece; index > 0 && used == 0; --index)
                if (buffer_[index - 1U] != 0xFF)
                    used = end - piece + index;
            end -= piece;
        }
        if (used > 0)
        {
            header.regions[header.region_count] = { room.address, round_up(used, layout_.program_unit) };
            header.payload_bytes += header.regions[header.region_count].bytes;
            ++header.region_count;
        }
    }
    if (header.region_count == 0)
        return Status::not_found;
    if (header.payload_bytes > layout_.slot_bytes - FirmwareImageHeader::kBytes)
        return Status::no_memory;
    std::memcpy(header.description, kBackupDescription, sizeof(kBackupDescription));

    const std::uint32_t base = layout_.slots[slot];
    const std::uint32_t end  = base + static_cast<std::uint32_t>(FirmwareImageHeader::kBytes) + header.payload_bytes;
    for (std::uint32_t sector = base; sector < end; sector += interfaces::storage::INorFlash::kSectorBytes)
        if (const Status status = images_.erase_sector(sector); !is_ok(status))
            return status;

    crypto::Sha256 hash;
    header.add_to(hash);
    std::uint32_t to = base + static_cast<std::uint32_t>(FirmwareImageHeader::kBytes);
    for (std::size_t index = 0; index < header.region_count; ++index)
    {
        std::uint32_t at   = header.regions[index].address;
        std::uint32_t left = header.regions[index].bytes;
        while (left > 0)
        {
            const std::uint32_t piece = left < buffer_bytes_ ? left : static_cast<std::uint32_t>(buffer_bytes_);
            if (const Status status = flash_.read(at, buffer_, piece); !is_ok(status))
                return status;
            if (const Status status = images_.program(to, buffer_, piece); !is_ok(status))
                return status;
            hash.add(buffer_, piece);
            at += piece;
            to += piece;
            left -= piece;
        }
    }
    header.digest = hash.finish();
    std::uint8_t bytes[FirmwareImageHeader::kBytes];
    header.write(bytes);
    if (const Status status = images_.program(base, bytes, sizeof(bytes)); !is_ok(status))
        return status;
    return check_image(images_, base, header, buffer_, buffer_bytes_);
}

Status FirmwareInstaller::install_(std::uint8_t slot)
{
    FirmwareImageHeader header;
    if (const Status status = check_slot_(slot, header); !is_ok(status))
        return status;

    for (std::size_t area = 0; area < layout_.program_area_count; ++area)
    {
        const FirmwareRegion& room = layout_.program_areas[area];
        std::uint32_t         at   = room.address;
        while (at < room.address + room.bytes)
        {
            std::uint32_t start = 0;
            std::uint32_t size  = 0;
            if (const Status status = flash_.sector(at, start, size); !is_ok(status))
                return status;
            if (size == 0)
                return Status::error;
            if (!blank_(start, size))
                if (const Status status = flash_.erase_sector(start); !is_ok(status))
                    return status;
            at = start + size;
        }
    }

    std::uint32_t from = layout_.slots[slot] + static_cast<std::uint32_t>(FirmwareImageHeader::kBytes);
    for (std::size_t index = 0; index < header.region_count; ++index)
    {
        std::uint32_t at   = header.regions[index].address;
        std::uint32_t left = header.regions[index].bytes;
        while (left > 0)
        {
            const std::uint32_t piece = left < buffer_bytes_ ? left : static_cast<std::uint32_t>(buffer_bytes_);
            if (const Status status = images_.read(from, buffer_, piece); !is_ok(status))
                return status;
            const std::uint32_t padded = round_up(piece, layout_.program_unit);
            std::memset(buffer_ + piece, 0xFF, padded - piece);
            if (const Status status = flash_.program(at, buffer_, padded); !is_ok(status))
                return status;
            at += piece;
            from += piece;
            left -= piece;
        }
    }
    return flash_holds_(header) ? Status::ok : Status::error;
}

Status FirmwareInstaller::save_(const UpdateRecord& record)
{
    const Status status = records_.save(record);
    if (!is_ok(status))
        logger_.error(kTag, "the update record cannot be written: %s", to_string(status));
    return status;
}

}  // namespace brick::core::update
