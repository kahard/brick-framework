#pragma once

#include <cstddef>
#include <cstdint>

#include "brick/interfaces/storage/INorFlash.h"
#include "brick/platform/stm32/h7/Gpio.h"
#include "stm32h7xx_hal.h"

namespace brick::platform::stm32::h7
{

struct SpiNorFlashConfig
{
    SPI_HandleTypeDef* spi = nullptr;
    GpioPin            chip_select;
    std::uint32_t      timeout_ms = 100;
};

/// Serial NOR flash on an SPI bus the board starts (Stm32SpiBus): JEDEC ID,
/// reads with the plain READ command (0x03), 4 KB sector erase (0x20) and
/// page program (0x02), each waited for by polling the status register.
/// The same driver as the STM32F1 one, except that an erased sector is read
/// back and erased again when it is not blank: the ST-1656's FM25Q64 now and
/// then ignores a sector erase (about 1 in 40 while a program image was
/// written), and what is then programmed over the old data comes out wrong.
class SpiNorFlash final : public brick::interfaces::storage::INorFlash
{
public:
    explicit SpiNorFlash(SpiNorFlashConfig config) : config_(config) {}

    /// Configures the chip select; the bus must be started already.
    Status begin();
    Status read_id(brick::interfaces::storage::JedecId& id) override;
    Status read(std::uint32_t address, void* data, std::size_t size) override;
    Status erase_sector(std::uint32_t address) override;
    Status program(std::uint32_t address, const void* data, std::size_t size) override;

private:
    /// Until the chip is no longer busy, at most limit_ms.
    Status wait_(std::uint32_t limit_ms);
    /// Whether every byte of the sector at start reads 0xFF.
    Status blank_(std::uint32_t start, bool& blank);
    /// A command, then data sent, under one chip select.
    Status send_(const std::uint8_t* command, std::size_t command_size, const std::uint8_t* data, std::size_t size);
    /// A command, then data received, under one chip select.
    Status transfer_(const std::uint8_t* command, std::size_t command_size, void* data, std::size_t size);

    SpiNorFlashConfig config_;
    bool              started_ = false;
};

}  // namespace brick::platform::stm32::h7
