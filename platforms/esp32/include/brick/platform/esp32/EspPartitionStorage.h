#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "brick/interfaces/storage/IByteStorage.h"
#include "esp_partition.h"

namespace brick::platform::esp32
{

/// IByteStorage over a data partition of the flash (partitions.csv), found by
/// its label, so settings and documents need no card. write() rewrites each
/// 4 KB erase sector it touches (read, changed, erased, written back; a
/// sector already holding the bytes is left alone), so the partition behaves
/// like an EEPROM. A sector being rewritten is lost at a power cut: records
/// that must survive one lie in separate sectors (DocumentStore with
/// alignment kSectorBytes). A sector lasts about 100 000 erases: for
/// settings, not for logs. While the flash is erased and written the caches
/// of both cores wait unless the code runs from PSRAM
/// (CONFIG_SPIRAM_FETCH_INSTRUCTIONS and CONFIG_SPIRAM_RODATA).
class EspPartitionStorage final : public brick::interfaces::storage::IByteStorage
{
public:
    static constexpr std::size_t kSectorBytes = 4096;

    explicit EspPartitionStorage(const char* label) : label_(label) {}

    EspPartitionStorage(const EspPartitionStorage&)            = delete;
    EspPartitionStorage& operator=(const EspPartitionStorage&) = delete;

    /// Finds the partition; read() and write() call it when needed.
    /// Status::not_found without one.
    Status begin();
    /// The partition's size; 0 before begin().
    std::size_t size() const { return partition_ != nullptr ? partition_->size : 0; }

    Status read(std::uint32_t address, void* data, std::size_t size) override;
    Status write(std::uint32_t address, const void* data, std::size_t size) override;

private:
    bool fits_(std::uint32_t address, std::size_t size) const;

    const char*                            label_;
    const esp_partition_t*                 partition_ = nullptr;
    std::array<std::uint8_t, kSectorBytes> sector_{};
};

}  // namespace brick::platform::esp32
