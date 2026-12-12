#pragma once

#include <cstddef>
#include <cstdint>

#include "brick/Status.h"
#include "brick/interfaces/storage/IInternalFlash.h"
#include "stm32h7xx_hal.h"

namespace brick::platform::stm32::h7
{

/// The STM32H7's own flash: one or two banks of 128 KB sectors at
/// FLASH_BANK1_BASE and FLASH_BANK2_BASE (the device's size register says
/// how large), programmed a flash word (32 bytes) at a time. Erasing and
/// programming wait within the HAL's time limit; a sector takes about a
/// second or two. The data cache, when on, forgets what changed.
class Stm32InternalFlash final : public brick::interfaces::storage::IInternalFlash
{
public:
    static constexpr std::size_t kWordBytes = FLASH_NB_32BITWORD_IN_FLASHWORD * 4U;

    std::size_t program_unit() const override { return kWordBytes; }
    Status      sector(std::uint32_t address, std::uint32_t& start, std::uint32_t& size) const override;
    Status      read(std::uint32_t address, void* data, std::size_t size) override;
    Status      erase_sector(std::uint32_t address) override;
    Status      program(std::uint32_t address, const void* data, std::size_t size) override;

private:
    /// The bank holding address (FLASH_BANK_1 or FLASH_BANK_2) and the
    /// address's offset in it; false outside the flash.
    static bool locate_(std::uint32_t address, std::uint32_t& bank, std::uint32_t& offset);
    /// Whether [address, address + size) lies in one bank.
    static bool inside_(std::uint32_t address, std::size_t size);
};

}  // namespace brick::platform::stm32::h7
