#include "brick/core/storage/NorFlashCatalog.h"

#include <cstdio>

namespace brick::core::storage
{

namespace
{
    struct NorFlashVendor
    {
        std::uint8_t manufacturer;
        const char*  name;
    };

    constexpr std::uint32_t kKiB = 1024U;
    constexpr std::uint32_t kMiB = 1024U * kKiB;

    /// JEDEC manufacturer bytes (JEP106, first bank) of serial NOR flash
    /// vendors. 0x20 is used by Micron (with the former Numonyx and ST parts)
    /// and by XMC. Add a vendor here; keep the names short (the text of
    /// format_nor_flash() must fit kNorFlashTextCapacity).
    constexpr NorFlashVendor kVendors[] = {
        { 0x01, "Infineon" }, { 0x0B, "XTX" },       { 0x1F, "Adesto" },   { 0x20, "Micron/XMC" },
        { 0x5E, "Zbit" },     { 0x68, "Boya" },      { 0x85, "Puya" },     { 0x9D, "ISSI" },
        { 0xA1, "Fudan" },    { 0xBF, "Microchip" }, { 0xC2, "Macronix" }, { 0xC8, "GigaDevice" },
        { 0xEF, "Winbond" },
    };

    /// Chips known by the whole ID. Seen on BRICK boards: W25Q64 (ST-280 and
    /// some ST-1656 units) and FM25Q64 (other ST-1656 units); the other W25Q
    /// and GD25Q sizes are from their datasheets. Add a chip here:
    /// vendor and model as the datasheet names them, size in bytes.
    constexpr NorFlashChip kChips[] = {
        { 0xEF, 0x40, 0x15, "Winbond", "W25Q16", 2U * kMiB },
        { 0xEF, 0x40, 0x16, "Winbond", "W25Q32", 4U * kMiB },
        { 0xEF, 0x40, 0x17, "Winbond", "W25Q64", 8U * kMiB },
        { 0xEF, 0x40, 0x18, "Winbond", "W25Q128", 16U * kMiB },
        { 0xC8, 0x40, 0x15, "GigaDevice", "GD25Q16", 2U * kMiB },
        { 0xC8, 0x40, 0x16, "GigaDevice", "GD25Q32", 4U * kMiB },
        { 0xC8, 0x40, 0x17, "GigaDevice", "GD25Q64", 8U * kMiB },
        { 0xC8, 0x40, 0x18, "GigaDevice", "GD25Q128", 16U * kMiB },
        { 0xA1, 0x40, 0x17, "Fudan", "FM25Q64", 8U * kMiB },
    };

    constexpr std::size_t kChipCount = sizeof(kChips) / sizeof(kChips[0]);

    constexpr NorFlashChip kNoChip{};

    /// Smallest and largest capacity byte read as a power of two.
    constexpr std::uint8_t kSmallestCapacity = 0x10;
    constexpr std::uint8_t kLargestCapacity  = 0x1F;

    const char* vendor_name(std::uint8_t manufacturer)
    {
        for (const NorFlashVendor& vendor : kVendors)
            if (vendor.manufacturer == manufacturer)
                return vendor.name;
        return nullptr;
    }

    std::uint32_t size_from_capacity(std::uint8_t capacity)
    {
        if (capacity < kSmallestCapacity || capacity > kLargestCapacity)
            return 0;
        return std::uint32_t{ 1 } << capacity;
    }

    /// Writes "8 MiB", "512 KiB" or "size unknown".
    void format_size(std::uint32_t size_bytes, char* text, std::size_t capacity)
    {
        if (size_bytes == 0)
            std::snprintf(text, capacity, "size unknown");
        else if (size_bytes >= kMiB && size_bytes % kMiB == 0)
            std::snprintf(text, capacity, "%lu MiB", static_cast<unsigned long>(size_bytes / kMiB));
        else
            std::snprintf(text, capacity, "%lu KiB", static_cast<unsigned long>(size_bytes / kKiB));
    }
}  // namespace

NorFlashInfo describe_nor_flash(const interfaces::storage::JedecId& id)
{
    NorFlashInfo info;
    if (!id.present())
        return info;
    for (const NorFlashChip& chip : kChips)
    {
        if (chip.manufacturer == id.manufacturer && chip.memory_type == id.memory_type && chip.capacity == id.capacity)
        {
            info.vendor     = chip.vendor;
            info.model      = chip.model;
            info.size_bytes = chip.size_bytes;
            return info;
        }
    }
    info.vendor     = vendor_name(id.manufacturer);
    info.size_bytes = size_from_capacity(id.capacity);
    return info;
}

Status format_nor_flash(const interfaces::storage::JedecId& id, char* text, std::size_t capacity)
{
    if (text == nullptr)
        return Status::invalid_argument;
    if (capacity < kNorFlashTextCapacity)
        return Status::no_memory;
    if (!id.present())
    {
        std::snprintf(text, capacity, "no chip");
        return Status::ok;
    }
    const NorFlashInfo info = describe_nor_flash(id);
    char               size[16];
    format_size(info.size_bytes, size, sizeof(size));
    if (info.model != nullptr)
        std::snprintf(text, capacity, "%s %s, %s", info.vendor, info.model, size);
    else if (info.vendor != nullptr)
        std::snprintf(text, capacity, "%s (model not in the catalog), %s", info.vendor, size);
    else
        std::snprintf(text, capacity, "manufacturer 0x%02X not in the catalog, %s",
                      static_cast<unsigned>(id.manufacturer), size);
    return Status::ok;
}

std::size_t nor_flash_chip_count()
{
    return kChipCount;
}

const NorFlashChip& nor_flash_chip(std::size_t index)
{
    return index < kChipCount ? kChips[index] : kNoChip;
}

}  // namespace brick::core::storage
