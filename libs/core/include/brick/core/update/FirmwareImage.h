#pragma once

#include <cstddef>
#include <cstdint>

#include "brick/Status.h"
#include "brick/core/crypto/Sha256.h"
#include "brick/interfaces/storage/INorFlash.h"

namespace brick::core::update
{

/// Bytes of a program at an address of the internal flash.
struct FirmwareRegion final
{
    std::uint32_t address = 0;
    std::uint32_t bytes   = 0;
};

/// Where a device with a bootloader keeps its programs: the areas of its
/// internal flash a program may fill (never the bootloader's own), the
/// flash's program unit, and two slots of a NOR flash chip for program
/// images (a new one comes into the slot the program in use did not come
/// from; the other keeps the program to go back to).
struct FirmwareLayout final
{
    const FirmwareRegion* program_areas      = nullptr;
    std::size_t           program_area_count = 0;
    std::uint32_t         program_unit       = 32;  ///< see IInternalFlash::program_unit()
    std::uint32_t         slots[2]           = {};  ///< NOR addresses, multiples of INorFlash::kSectorBytes
    std::uint32_t         slot_bytes         = 0;   ///< a multiple of INorFlash::kSectorBytes
};

/// The header of a program image: what a slot of NOR flash holds and what
/// travels from the PC (tools/firmware/brick_firmware_image.py makes one of
/// a linked program). The payload follows the header: the bytes of every
/// region one after another. Little-endian:
///
///   0    "BFW1"
///   4    header bytes (256)
///   8    payload bytes
///   12   region count (1 to 4)
///   16   regions: address, bytes (4 x 8 bytes, unused ones zero)
///   48   description (64 bytes, ended by a zero): what names the program
///   112  zeros
///   224  SHA-256 of the header's first 224 bytes and then the payload
///
/// Each region starts at a multiple of the flash's program unit; its last
/// unit is filled up with 0xFF when written.
struct FirmwareImageHeader final
{
    static constexpr std::size_t kBytes            = 256;
    static constexpr std::size_t kMaxRegions       = 4;
    static constexpr std::size_t kDescriptionBytes = 64;
    /// Where the digest lies: it covers the bytes before it.
    static constexpr std::size_t kDigestAt = kBytes - crypto::Sha256::kDigestBytes;

    /// The header in bytes (kBytes of them). Status::not_supported: not a
    /// program image; Status::invalid_argument: one that contradicts itself.
    Status parse(const std::uint8_t* bytes);
    /// Into bytes (kBytes of them), the digest as it is.
    void write(std::uint8_t* bytes) const;
    /// The bytes the digest covers before the payload into hash.
    void add_to(crypto::Sha256& hash) const;
    /// Whether every region lies inside one of layout's program areas, at a
    /// multiple of its program unit, and no two regions share a unit.
    bool fits(const FirmwareLayout& layout) const;

    std::uint32_t          payload_bytes = 0;
    std::size_t            region_count  = 0;
    FirmwareRegion         regions[kMaxRegions]{};
    char                   description[kDescriptionBytes]{};
    crypto::Sha256::Digest digest{};
};

/// The header of the image at address of flash. Status::not_found: erased
/// there (no image); Status::not_supported: something else lies there.
Status read_image_header(interfaces::storage::INorFlash& flash, std::uint32_t address, FirmwareImageHeader& header);

/// Whether the payload behind the header at address of flash has the
/// header's digest (Status::error when not). Reads it in pieces of up to
/// buffer_bytes into buffer.
Status check_image(interfaces::storage::INorFlash& flash, std::uint32_t address, const FirmwareImageHeader& header,
                   std::uint8_t* buffer, std::size_t buffer_bytes);

}  // namespace brick::core::update
