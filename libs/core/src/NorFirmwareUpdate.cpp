#include "brick/core/update/NorFirmwareUpdate.h"

#include <cstring>

namespace brick::core::update
{

namespace
{
    constexpr std::uint32_t kSector = interfaces::storage::INorFlash::kSectorBytes;
    constexpr std::uint32_t kHead   = FirmwareImageHeader::kBytes;
}  // namespace

NorFirmwareUpdate::NorFirmwareUpdate(interfaces::storage::INorFlash& images, UpdateRecordStore& records,
                                     const FirmwareLayout& layout, std::uint8_t* buffer, std::size_t buffer_bytes,
                                     const char* description, RestartFunction restart, void* context)
    : images_(images), records_(records), layout_(layout), buffer_(buffer), buffer_bytes_(buffer_bytes),
      description_(description != nullptr ? description : ""), restart_(restart), context_(context)
{
}

Status NorFirmwareUpdate::load()
{
    return records_.load(record_);
}

Status NorFirmwareUpdate::confirm()
{
    if (record_.state != UpdateState::trial)
        return Status::ok;
    UpdateRecord done = record_;
    done.state        = UpdateState::idle;
    done.starts       = 0;
    done.next         = UpdateRecord::kNoSlot;
    done.result       = UpdateResult::installed;
    if (const Status status = records_.save(done); !is_ok(status))
        return status;
    record_ = done;
    return Status::ok;
}

Status NorFirmwareUpdate::begin(std::uint32_t size)
{
    if (phase_ == Phase::header || phase_ == Phase::payload)
        return Status::busy;
    if (buffer_ == nullptr || buffer_bytes_ == 0)
        return Status::not_supported;
    if (size <= kHead)
        return Status::invalid_argument;
    if (size > layout_.slot_bytes)
        return Status::no_memory;
    if (const Status status = records_.load(record_); !is_ok(status))
        return status;
    // A new program on trial or a step of the bootloader's left: not now.
    if (record_.state != UpdateState::idle && record_.state != UpdateState::pending)
        return Status::busy;
    if (record_.state == UpdateState::pending)
    {
        // An image waits but was not installed yet: this one replaces it
        // (in its slot, which then is no longer pending).
        slot_         = record_.next < 2U ? record_.next : 0;
        record_.state = UpdateState::idle;
        record_.next  = UpdateRecord::kNoSlot;
        if (const Status status = records_.save(record_); !is_ok(status))
            return status;
    }
    else
        slot_ = record_.current == 0 ? 1 : 0;
    if (const Status status = images_.erase_sector(layout_.slots[slot_]); !is_ok(status))
        return status;
    erased_ = kSector;
    size_   = size;
    taken_  = 0;
    hash_.reset();
    phase_ = Phase::header;
    return Status::ok;
}

Status NorFirmwareUpdate::write(const std::uint8_t* data, std::size_t size, std::size_t& written)
{
    written = 0;
    if (phase_ != Phase::header && phase_ != Phase::payload)
        return Status::not_ready;
    if (data == nullptr && size > 0)
        return Status::invalid_argument;
    if (size > size_ - taken_)
    {
        abort();
        return Status::invalid_argument;
    }
    while (written < size)
    {
        if (phase_ == Phase::header)
        {
            const std::size_t piece = size - written < kHead - taken_ ? size - written : kHead - taken_;
            std::memcpy(head_ + taken_, data + written, piece);
            taken_ += static_cast<std::uint32_t>(piece);
            written += piece;
            if (taken_ == kHead)
                if (const Status status = take_header_(); !is_ok(status))
                {
                    abort();
                    return status;
                }
            continue;
        }
        const std::size_t piece = size - written;
        if (const Status status = take_payload_(data + written, piece); !is_ok(status))
        {
            abort();
            return status;
        }
        written += piece;
    }
    return Status::ok;
}

Status NorFirmwareUpdate::take_header_()
{
    if (const Status status = header_.parse(head_); !is_ok(status))
        return status;
    if (!header_.fits(layout_) || kHead + header_.payload_bytes != size_)
        return Status::invalid_argument;
    header_.add_to(hash_);
    phase_ = Phase::payload;
    return Status::ok;
}

Status NorFirmwareUpdate::take_payload_(const std::uint8_t* data, std::size_t size)
{
    const std::uint32_t base = layout_.slots[slot_];
    while (size > 0)
    {
        // The sector the next byte goes to is erased before it is programmed.
        if (taken_ >= erased_)
        {
            if (const Status status = images_.erase_sector(base + erased_); !is_ok(status))
                return status;
            erased_ += kSector;
        }
        const std::size_t room  = erased_ - taken_;
        const std::size_t piece = size < room ? size : room;
        if (const Status status = images_.program(base + taken_, data, piece); !is_ok(status))
            return status;
        hash_.add(data, piece);
        taken_ += static_cast<std::uint32_t>(piece);
        data += piece;
        size -= piece;
    }
    return Status::ok;
}

Status NorFirmwareUpdate::finish()
{
    if (phase_ == Phase::ready)
        return Status::ok;
    if (phase_ != Phase::payload || taken_ != size_)
    {
        abort();
        return Status::invalid_argument;
    }
    if (hash_.finish() != header_.digest)
    {
        abort();
        return Status::error;
    }
    const std::uint32_t base = layout_.slots[slot_];
    // What the chip holds now, read back: the header last makes it an image.
    if (const Status status = images_.program(base, head_, kHead); !is_ok(status))
    {
        abort();
        return status;
    }
    if (const Status status = check_image(images_, base, header_, buffer_, buffer_bytes_); !is_ok(status))
    {
        abort();
        return status;
    }
    record_.state  = UpdateState::pending;
    record_.next   = slot_;
    record_.result = UpdateResult::none;
    if (const Status status = records_.save(record_); !is_ok(status))
    {
        abort();
        return status;
    }
    phase_ = Phase::ready;
    return Status::ok;
}

void NorFirmwareUpdate::abort()
{
    if (phase_ != Phase::ready)
        phase_ = Phase::idle;
}

Status NorFirmwareUpdate::restart()
{
    if (restart_ == nullptr)
        return Status::not_supported;
    restart_(context_);
    return Status::ok;
}

}  // namespace brick::core::update
