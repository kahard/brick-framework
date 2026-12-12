#include "brick/core/update/FirmwareImage.h"

#include <cstring>

namespace brick::core::update
{

namespace
{
    constexpr std::uint8_t kMagic[4]      = { 'B', 'F', 'W', '1' };
    constexpr std::size_t  kRegionsAt     = 16;
    constexpr std::size_t  kDescriptionAt = kRegionsAt + FirmwareImageHeader::kMaxRegions * 8U;
    constexpr std::size_t  kReservedAt    = kDescriptionAt + FirmwareImageHeader::kDescriptionBytes;
    static_assert(kReservedAt <= FirmwareImageHeader::kDigestAt, "the header's fields overlap its digest");

    std::uint32_t get32(const std::uint8_t* at)
    {
        return static_cast<std::uint32_t>(at[0]) | (static_cast<std::uint32_t>(at[1]) << 8U)
               | (static_cast<std::uint32_t>(at[2]) << 16U) | (static_cast<std::uint32_t>(at[3]) << 24U);
    }

    void put32(std::uint8_t* at, std::uint32_t value)
    {
        at[0] = static_cast<std::uint8_t>(value);
        at[1] = static_cast<std::uint8_t>(value >> 8U);
        at[2] = static_cast<std::uint8_t>(value >> 16U);
        at[3] = static_cast<std::uint8_t>(value >> 24U);
    }

    /// The header's fields before the description: magic, sizes, regions.
    constexpr std::size_t kFieldsBytes = kDescriptionAt;

    void write_fields(const FirmwareImageHeader& header, std::uint8_t (&bytes)[kFieldsBytes])
    {
        std::memset(bytes, 0, sizeof(bytes));
        std::memcpy(bytes, kMagic, sizeof(kMagic));
        put32(bytes + 4, FirmwareImageHeader::kBytes);
        put32(bytes + 8, header.payload_bytes);
        put32(bytes + 12, static_cast<std::uint32_t>(header.region_count));
        for (std::size_t index = 0; index < header.region_count && index < FirmwareImageHeader::kMaxRegions; ++index)
        {
            put32(bytes + kRegionsAt + 8U * index, header.regions[index].address);
            put32(bytes + kRegionsAt + 8U * index + 4U, header.regions[index].bytes);
        }
    }
}  // namespace

Status FirmwareImageHeader::parse(const std::uint8_t* bytes)
{
    if (bytes == nullptr)
        return Status::invalid_argument;
    if (std::memcmp(bytes, kMagic, sizeof(kMagic)) != 0)
        return Status::not_supported;
    const std::uint32_t header_bytes = get32(bytes + 4);
    const std::uint32_t count        = get32(bytes + 12);
    if (header_bytes != kBytes || count == 0 || count > kMaxRegions)
        return Status::invalid_argument;
    payload_bytes     = get32(bytes + 8);
    region_count      = count;
    std::uint64_t sum = 0;
    for (std::size_t index = 0; index < kMaxRegions; ++index)
    {
        FirmwareRegion region{ get32(bytes + kRegionsAt + 8U * index), get32(bytes + kRegionsAt + 8U * index + 4U) };
        if (index < count)
        {
            if (region.bytes == 0)
                return Status::invalid_argument;
            sum += region.bytes;
        }
        else if (region.address != 0 || region.bytes != 0)
            return Status::invalid_argument;
        regions[index] = index < count ? region : FirmwareRegion{};
    }
    if (sum != payload_bytes)
        return Status::invalid_argument;
    std::memcpy(description, bytes + kDescriptionAt, kDescriptionBytes);
    if (description[kDescriptionBytes - 1U] != '\0')
        return Status::invalid_argument;
    // The bytes after the description are zeros: the digest is checked over
    // the header as write() makes it.
    for (std::size_t at = kReservedAt; at < kDigestAt; ++at)
        if (bytes[at] != 0)
            return Status::invalid_argument;
    std::memcpy(digest.data(), bytes + kDigestAt, digest.size());
    return Status::ok;
}

void FirmwareImageHeader::write(std::uint8_t* bytes) const
{
    std::uint8_t fields[kFieldsBytes];
    write_fields(*this, fields);
    std::memset(bytes, 0, kBytes);
    std::memcpy(bytes, fields, sizeof(fields));
    std::memcpy(bytes + kDescriptionAt, description, kDescriptionBytes);
    bytes[kDescriptionAt + kDescriptionBytes - 1U] = 0;
    std::memcpy(bytes + kDigestAt, digest.data(), digest.size());
}

void FirmwareImageHeader::add_to(crypto::Sha256& hash) const
{
    std::uint8_t fields[kFieldsBytes];
    write_fields(*this, fields);
    hash.add(fields, sizeof(fields));
    char text[kDescriptionBytes];
    std::memcpy(text, description, sizeof(text));
    text[kDescriptionBytes - 1U] = '\0';
    hash.add(text, sizeof(text));
    constexpr std::uint8_t kZeros[16] = {};
    for (std::size_t at = kReservedAt; at < kDigestAt; at += sizeof(kZeros))
        hash.add(kZeros, kDigestAt - at < sizeof(kZeros) ? kDigestAt - at : sizeof(kZeros));
}

bool FirmwareImageHeader::fits(const FirmwareLayout& layout) const
{
    if (region_count == 0 || region_count > kMaxRegions || layout.program_unit == 0)
        return false;
    for (std::size_t index = 0; index < region_count; ++index)
    {
        const FirmwareRegion& region = regions[index];
        const std::uint64_t   end    = static_cast<std::uint64_t>(region.address) + region.bytes;
        if (region.bytes == 0 || region.address % layout.program_unit != 0)
            return false;
        bool inside = false;
        for (std::size_t area = 0; area < layout.program_area_count && !inside; ++area)
        {
            const FirmwareRegion& room = layout.program_areas[area];
            inside = region.address >= room.address && end <= static_cast<std::uint64_t>(room.address) + room.bytes;
        }
        if (!inside)
            return false;
        // The units this region takes, [first, last], against every other's.
        const std::uint64_t last = (end - 1U) / layout.program_unit;
        for (std::size_t other = 0; other < index; ++other)
        {
            const FirmwareRegion& them = regions[other];
            const std::uint64_t   them_last =
                (static_cast<std::uint64_t>(them.address) + them.bytes - 1U) / layout.program_unit;
            const std::uint64_t first      = region.address / layout.program_unit;
            const std::uint64_t them_first = them.address / layout.program_unit;
            if (first <= them_last && them_first <= last)
                return false;
        }
    }
    return true;
}

Status read_image_header(interfaces::storage::INorFlash& flash, std::uint32_t address, FirmwareImageHeader& header)
{
    std::uint8_t bytes[FirmwareImageHeader::kBytes];
    if (const Status status = flash.read(address, bytes, sizeof(bytes)); !is_ok(status))
        return status;
    bool erased = true;
    for (const std::uint8_t byte : bytes)
        erased = erased && byte == 0xFF;
    if (erased)
        return Status::not_found;
    return header.parse(bytes);
}

Status check_image(interfaces::storage::INorFlash& flash, std::uint32_t address, const FirmwareImageHeader& header,
                   std::uint8_t* buffer, std::size_t buffer_bytes)
{
    if (buffer == nullptr || buffer_bytes == 0)
        return Status::invalid_argument;
    crypto::Sha256 hash;
    header.add_to(hash);
    std::uint32_t at   = address + static_cast<std::uint32_t>(FirmwareImageHeader::kBytes);
    std::uint32_t left = header.payload_bytes;
    while (left > 0)
    {
        const std::size_t piece = left < buffer_bytes ? left : buffer_bytes;
        if (const Status status = flash.read(at, buffer, piece); !is_ok(status))
            return status;
        hash.add(buffer, piece);
        at += static_cast<std::uint32_t>(piece);
        left -= static_cast<std::uint32_t>(piece);
    }
    return hash.finish() == header.digest ? Status::ok : Status::error;
}

}  // namespace brick::core::update
