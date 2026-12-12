#include "brick/platform/stm32/h7/SpiNorFlash.h"

#include <array>

#include "brick/platform/stm32/h7/HalStatus.h"

namespace brick::platform::stm32::h7
{

namespace
{
    constexpr std::uint8_t kReadIdCommand      = 0x9F;
    constexpr std::uint8_t kReadDataCommand    = 0x03;
    constexpr std::uint8_t kWriteEnableCommand = 0x06;
    constexpr std::uint8_t kReadStatusCommand  = 0x05;
    constexpr std::uint8_t kPageProgramCommand = 0x02;
    constexpr std::uint8_t kSectorEraseCommand = 0x20;
    constexpr std::uint8_t kBusy               = 0x01;  ///< the status register's WIP bit
    constexpr std::size_t  kPageBytes          = 256;
    // Winbond W25Q64's longest times (datasheet): page program 3 ms, sector
    // erase 400 ms; with room.
    constexpr std::uint32_t kProgramMs = 10;
    constexpr std::uint32_t kEraseMs   = 500;
    /// Erases of a sector that does not read blank afterwards.
    constexpr int kEraseAttempts = 3;
    /// The read-back of an erased sector, a piece at a time on the stack.
    constexpr std::size_t kCheckBytes = 128;

    std::array<std::uint8_t, 4> with_address(std::uint8_t command, std::uint32_t address)
    {
        return { command, static_cast<std::uint8_t>(address >> 16), static_cast<std::uint8_t>(address >> 8),
                 static_cast<std::uint8_t>(address) };
    }
}  // namespace

Status SpiNorFlash::begin()
{
    if (config_.spi == nullptr || !config_.chip_select.connected())
        return Status::invalid_argument;
    configure(config_.chip_select, GPIO_MODE_OUTPUT_PP, GPIO_NOPULL, GPIO_SPEED_FREQ_HIGH);
    write(config_.chip_select, true);
    started_ = true;
    return Status::ok;
}

Status SpiNorFlash::read_id(brick::interfaces::storage::JedecId& id)
{
    std::array<std::uint8_t, 3> bytes{};
    if (const Status status = transfer_(&kReadIdCommand, 1, bytes.data(), bytes.size()); !is_ok(status))
        return status;
    id = { bytes[0], bytes[1], bytes[2] };
    return Status::ok;
}

Status SpiNorFlash::read(std::uint32_t address, void* data, std::size_t size)
{
    const std::array<std::uint8_t, 4> command = with_address(kReadDataCommand, address);
    return transfer_(command.data(), command.size(), data, size);
}

Status SpiNorFlash::erase_sector(std::uint32_t address)
{
    const std::uint32_t start = address - address % kSectorBytes;
    for (int attempt = 0; attempt < kEraseAttempts; ++attempt)
    {
        if (const Status status = transfer_(&kWriteEnableCommand, 1, nullptr, 0); !is_ok(status))
            return status;
        const std::array<std::uint8_t, 4> command = with_address(kSectorEraseCommand, start);
        if (const Status status = transfer_(command.data(), command.size(), nullptr, 0); !is_ok(status))
            return status;
        if (const Status status = wait_(kEraseMs); !is_ok(status))
            return status;
        // An erase the chip ignored ends at once and leaves the old data.
        bool blank = false;
        if (const Status status = blank_(start, blank); !is_ok(status))
            return status;
        if (blank)
            return Status::ok;
    }
    return Status::error;
}

Status SpiNorFlash::blank_(std::uint32_t start, bool& blank)
{
    blank = false;
    std::array<std::uint8_t, kCheckBytes> bytes{};
    for (std::uint32_t at = 0; at < kSectorBytes; at += kCheckBytes)
    {
        if (const Status status = read(start + at, bytes.data(), bytes.size()); !is_ok(status))
            return status;
        for (const std::uint8_t byte : bytes)
            if (byte != 0xFF)
                return Status::ok;
    }
    blank = true;
    return Status::ok;
}

Status SpiNorFlash::program(std::uint32_t address, const void* data, std::size_t size)
{
    if (data == nullptr && size != 0)
        return Status::invalid_argument;
    const auto* bytes = static_cast<const std::uint8_t*>(data);
    while (size > 0)
    {
        // One page at a time: a program wraps at the end of its page.
        const std::size_t room  = kPageBytes - (address % kPageBytes);
        const std::size_t chunk = size < room ? size : room;
        if (const Status status = transfer_(&kWriteEnableCommand, 1, nullptr, 0); !is_ok(status))
            return status;
        const std::array<std::uint8_t, 4> command = with_address(kPageProgramCommand, address);
        if (const Status status = send_(command.data(), command.size(), bytes, chunk); !is_ok(status))
            return status;
        if (const Status status = wait_(kProgramMs); !is_ok(status))
            return status;
        address += static_cast<std::uint32_t>(chunk);
        bytes += chunk;
        size -= chunk;
    }
    return Status::ok;
}

Status SpiNorFlash::wait_(std::uint32_t limit_ms)
{
    const std::uint32_t start = HAL_GetTick();
    for (;;)
    {
        std::uint8_t status_register = 0;
        if (const Status status = transfer_(&kReadStatusCommand, 1, &status_register, 1); !is_ok(status))
            return status;
        if ((status_register & kBusy) == 0U)
            return Status::ok;
        if (HAL_GetTick() - start > limit_ms)
            return Status::timeout;
    }
}

Status SpiNorFlash::send_(const std::uint8_t* command, std::size_t command_size, const std::uint8_t* data,
                          std::size_t size)
{
    if (!started_)
        return Status::not_ready;
    if (command == nullptr || (data == nullptr && size != 0) || size > UINT16_MAX)
        return Status::invalid_argument;
    write(config_.chip_select, false);
    // HAL_SPI_Transmit takes non-const buffers but does not modify them.
    HAL_StatusTypeDef result = HAL_SPI_Transmit(config_.spi, const_cast<std::uint8_t*>(command),
                                                static_cast<std::uint16_t>(command_size), config_.timeout_ms);
    if (result == HAL_OK && size != 0)
        result = HAL_SPI_Transmit(config_.spi, const_cast<std::uint8_t*>(data), static_cast<std::uint16_t>(size),
                                  config_.timeout_ms);
    write(config_.chip_select, true);
    return to_status(result);
}

Status SpiNorFlash::transfer_(const std::uint8_t* command, std::size_t command_size, void* data, std::size_t size)
{
    if (!started_)
        return Status::not_ready;
    if (command == nullptr || (data == nullptr && size != 0) || size > UINT16_MAX)
        return Status::invalid_argument;
    write(config_.chip_select, false);
    // HAL_SPI_Transmit takes a non-const buffer but does not modify it.
    HAL_StatusTypeDef result = HAL_SPI_Transmit(config_.spi, const_cast<std::uint8_t*>(command),
                                                static_cast<std::uint16_t>(command_size), config_.timeout_ms);
    if (result == HAL_OK && size != 0)
        result = HAL_SPI_Receive(config_.spi, static_cast<std::uint8_t*>(data), static_cast<std::uint16_t>(size),
                                 config_.timeout_ms);
    write(config_.chip_select, true);
    return to_status(result);
}

}  // namespace brick::platform::stm32::h7
