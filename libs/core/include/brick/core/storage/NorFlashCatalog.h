#pragma once

#include <cstddef>
#include <cstdint>

#include "brick/Status.h"
#include "brick/interfaces/storage/INorFlash.h"

namespace brick::core::storage
{

/// A serial NOR flash chip the catalog knows by its whole JEDEC ID.
struct NorFlashChip
{
    std::uint8_t  manufacturer = 0;
    std::uint8_t  memory_type  = 0;
    std::uint8_t  capacity     = 0;
    const char*   vendor       = nullptr;
    const char*   model        = nullptr;
    std::uint32_t size_bytes   = 0;
};

/// What a JEDEC ID tells about a chip.
struct NorFlashInfo
{
    /// "Winbond", "Fudan", ...; nullptr when the manufacturer byte is not in
    /// the catalog.
    const char* vendor = nullptr;
    /// "W25Q64", "FM25Q64", ...; nullptr when the whole ID is not in the
    /// catalog.
    const char* model = nullptr;
    /// From the catalog; otherwise 2^capacity for a capacity byte from 0x10
    /// (64 KiB) to 0x1F (2 GiB), the rule most vendors follow; 0 when unknown.
    std::uint32_t size_bytes = 0;
};

/// Names a chip by its JEDEC ID: the vendor by the manufacturer byte, the
/// model by the whole ID, the size from the catalog or the capacity byte.
/// The drivers do not check the ID; diagnostics use this to say which chip
/// answered. An ID that is not present() gives an empty NorFlashInfo.
NorFlashInfo describe_nor_flash(const interfaces::storage::JedecId& id);

/// Room for the longest text format_nor_flash() writes, with its NUL.
inline constexpr std::size_t kNorFlashTextCapacity = 64;

/// Writes what describe_nor_flash() found, for example "Winbond W25Q64,
/// 8 MiB", "Winbond (model not in the catalog), 32 MiB", "manufacturer 0x12
/// not in the catalog, 4 MiB" or "no chip". Status::no_memory when text is
/// shorter than kNorFlashTextCapacity.
Status format_nor_flash(const interfaces::storage::JedecId& id, char* text, std::size_t capacity);

/// The chips in the catalog, for listings and tests. index below
/// nor_flash_chip_count(); a larger index gives an empty NorFlashChip.
std::size_t         nor_flash_chip_count();
const NorFlashChip& nor_flash_chip(std::size_t index);

}  // namespace brick::core::storage
