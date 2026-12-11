#include "brick/platform/esp32/EspPartitionStorage.h"

#include <cstring>

#include "brick/platform/esp32/EspStatus.h"

namespace brick::platform::esp32
{

Status EspPartitionStorage::begin()
{
    if (partition_ != nullptr)
        return Status::ok;
    partition_ = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, label_);
    if (partition_ == nullptr)
        return Status::not_found;
    // Data partitions start on a sector; a size cut inside one would leave
    // a sector this class cannot rewrite.
    if (partition_->size % kSectorBytes != 0)
    {
        partition_ = nullptr;
        return Status::not_supported;
    }
    return Status::ok;
}

Status EspPartitionStorage::read(std::uint32_t address, void* data, std::size_t size)
{
    if (const Status status = begin(); !is_ok(status))
        return status;
    if (data == nullptr || !fits_(address, size))
        return Status::invalid_argument;
    return to_status(esp_partition_read(partition_, address, data, size));
}

Status EspPartitionStorage::write(std::uint32_t address, const void* data, std::size_t size)
{
    if (const Status status = begin(); !is_ok(status))
        return status;
    if (data == nullptr || !fits_(address, size))
        return Status::invalid_argument;
    const auto* bytes = static_cast<const std::uint8_t*>(data);
    while (size > 0)
    {
        const std::uint32_t sector    = address - address % kSectorBytes;
        const std::size_t   offset    = address - sector;
        const std::size_t   chunk     = size < kSectorBytes - offset ? size : kSectorBytes - offset;
        bool                unchanged = false;
        if (chunk < kSectorBytes)
        {
            // Part of a sector: the rest of it is kept.
            if (const esp_err_t error = esp_partition_read(partition_, sector, sector_.data(), kSectorBytes);
                error != ESP_OK)
                return to_status(error);
            unchanged = std::memcmp(sector_.data() + offset, bytes, chunk) == 0;
        }
        if (!unchanged)
        {
            std::memcpy(sector_.data() + offset, bytes, chunk);
            if (const esp_err_t error = esp_partition_erase_range(partition_, sector, kSectorBytes); error != ESP_OK)
                return to_status(error);
            if (const esp_err_t error = esp_partition_write(partition_, sector, sector_.data(), kSectorBytes);
                error != ESP_OK)
                return to_status(error);
        }
        address += static_cast<std::uint32_t>(chunk);
        bytes += chunk;
        size -= chunk;
    }
    return Status::ok;
}

bool EspPartitionStorage::fits_(std::uint32_t address, std::size_t size) const
{
    return address <= partition_->size && size <= partition_->size - address;
}

}  // namespace brick::platform::esp32
