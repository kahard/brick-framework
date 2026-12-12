#pragma once

#include <cstddef>
#include <cstdint>

#include "brick/Status.h"

namespace brick::interfaces::storage
{

/// The microcontroller's own flash, where its program lies: read like
/// memory, erased a sector at a time (the sectors may differ in size) and
/// programmed in units of program_unit() bytes, each unit once after its
/// sector was erased. A bootloader writes a new program through it.
/// Erasing and programming wait until the flash is done, a bounded time
/// (seconds for a sector of an STM32H7).
class IInternalFlash
{
public:
    virtual ~IInternalFlash() = default;

    /// Bytes programmed at once (32 on an STM32H7): program() takes whole
    /// units at addresses that are multiples of it.
    virtual std::size_t program_unit() const = 0;
    /// The sector holding address: its first address and its size.
    /// Status::invalid_argument outside the flash.
    virtual Status sector(std::uint32_t address, std::uint32_t& start, std::uint32_t& size) const = 0;
    virtual Status read(std::uint32_t address, void* data, std::size_t size)                      = 0;
    /// The sector holding address set to erased (every byte 0xFF).
    virtual Status erase_sector(std::uint32_t address) = 0;
    /// size bytes, a multiple of program_unit(), from address on (a multiple
    /// of it too) into erased flash.
    virtual Status program(std::uint32_t address, const void* data, std::size_t size) = 0;
};

}  // namespace brick::interfaces::storage
