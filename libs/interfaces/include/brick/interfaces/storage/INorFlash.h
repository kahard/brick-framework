#pragma once

#include <cstddef>
#include <cstdint>

#include "brick/Status.h"

namespace brick::interfaces::storage
{

/// Manufacturer and device ID of a serial NOR flash (JEDEC command 0x9F).
struct JedecId
{
    std::uint8_t manufacturer = 0;
    std::uint8_t memory_type  = 0;
    std::uint8_t capacity     = 0;

    /// False for 0x00 or 0xFF: no chip answered (data line stuck low or
    /// floating high).
    constexpr bool present() const { return manufacturer != 0x00 && manufacturer != 0xFF; }
};

/// A serial NOR flash chip. Programming only clears bits: a byte is written
/// once the 4 KB sector it lies in was erased (to 0xFF). Erasing and
/// programming wait until the chip is done, a bounded time.
class INorFlash
{
public:
    static constexpr std::size_t kSectorBytes = 4096;  ///< what erase_sector() clears

    virtual ~INorFlash()                                                     = default;
    virtual Status read_id(JedecId& id)                                      = 0;
    virtual Status read(std::uint32_t address, void* data, std::size_t size) = 0;
    /// The sector holding address set to 0xFF.
    virtual Status erase_sector(std::uint32_t address) = 0;
    /// size bytes from address on, across the chip's pages; each byte ends as
    /// the old one AND the new one (erase first for anything else).
    virtual Status program(std::uint32_t address, const void* data, std::size_t size) = 0;
};

}  // namespace brick::interfaces::storage
