#include "brick/core/storage/NorFlashStorage.h"

#include <cstring>

namespace brick::core::storage
{

NorFlashStorage::NorFlashStorage(interfaces::storage::INorFlash& flash, std::uint32_t base, std::uint32_t size,
                                 std::uint8_t* sector)
    : flash_(flash), base_(base), size_(size), sector_(sector)
{
}

bool NorFlashStorage::fits_(std::uint32_t address, std::size_t size) const
{
    return sector_ != nullptr && base_ % kSectorBytes == 0 && size_ % kSectorBytes == 0 && address <= size_
           && size <= size_ - address;
}

Status NorFlashStorage::read(std::uint32_t address, void* data, std::size_t size)
{
    if ((data == nullptr && size != 0) || !fits_(address, size))
        return Status::invalid_argument;
    return size == 0 ? Status::ok : flash_.read(base_ + address, data, size);
}

Status NorFlashStorage::write(std::uint32_t address, const void* data, std::size_t size)
{
    if ((data == nullptr && size != 0) || !fits_(address, size))
        return Status::invalid_argument;
    const auto* bytes = static_cast<const std::uint8_t*>(data);
    while (size > 0)
    {
        const std::uint32_t at     = base_ + address;
        const std::size_t   offset = at % kSectorBytes;
        const std::size_t   count  = size < kSectorBytes - offset ? size : kSectorBytes - offset;
        if (const Status status = write_sector_(at - static_cast<std::uint32_t>(offset), offset, bytes, count);
            !is_ok(status))
            return status;
        address += static_cast<std::uint32_t>(count);
        bytes += count;
        size -= count;
    }
    return Status::ok;
}

Status NorFlashStorage::write_sector_(std::uint32_t start, std::size_t offset, const std::uint8_t* data,
                                      std::size_t count)
{
    if (count == kSectorBytes)
    {
        if (const Status status = flash_.erase_sector(start); !is_ok(status))
            return status;
        return flash_.program(start, data, count);
    }
    if (const Status status = flash_.read(start, sector_, kSectorBytes); !is_ok(status))
        return status;
    bool same      = true;
    bool clearable = true;  ///< only bits going from 1 to 0
    for (std::size_t index = 0; index < count; ++index)
    {
        const std::uint8_t old = sector_[offset + index];
        same                   = same && old == data[index];
        clearable              = clearable && (old & data[index]) == data[index];
    }
    if (same)
        return Status::ok;
    if (clearable)
        return flash_.program(start + static_cast<std::uint32_t>(offset), data, count);
    std::memcpy(sector_ + offset, data, count);
    if (const Status status = flash_.erase_sector(start); !is_ok(status))
        return status;
    return flash_.program(start, sector_, kSectorBytes);
}

}  // namespace brick::core::storage
