#include "brick/platform/stm32/h7/Stm32InternalFlash.h"

#include <cstring>

#include "brick/platform/stm32/h7/HalStatus.h"

namespace brick::platform::stm32::h7
{

namespace
{
    std::uint32_t bank_bytes()
    {
#if defined(DUAL_BANK)
        return FLASH_BANK_SIZE;
#else
        return FLASH_SIZE;
#endif
    }

    /// The data cache, when on, drops its lines of what the flash now holds.
    void forget_cached(std::uint32_t address, std::size_t size)
    {
        if ((SCB->CCR & SCB_CCR_DC_Msk) == 0U)
            return;
        const std::uint32_t start = address & ~31U;
        SCB_InvalidateDCache_by_Addr(reinterpret_cast<void*>(start), static_cast<std::int32_t>(address + size - start));
    }

    void clear_errors()
    {
        __HAL_FLASH_CLEAR_FLAG_BANK1(FLASH_FLAG_ALL_ERRORS_BANK1);
#if defined(DUAL_BANK)
        __HAL_FLASH_CLEAR_FLAG_BANK2(FLASH_FLAG_ALL_ERRORS_BANK2);
#endif
    }
}  // namespace

bool Stm32InternalFlash::locate_(std::uint32_t address, std::uint32_t& bank, std::uint32_t& offset)
{
    const std::uint32_t bytes = bank_bytes();
    if (address >= FLASH_BANK1_BASE && address - FLASH_BANK1_BASE < bytes)
    {
        bank   = FLASH_BANK_1;
        offset = address - FLASH_BANK1_BASE;
        return true;
    }
#if defined(DUAL_BANK)
    if (address >= FLASH_BANK2_BASE && address - FLASH_BANK2_BASE < bytes)
    {
        bank   = FLASH_BANK_2;
        offset = address - FLASH_BANK2_BASE;
        return true;
    }
#endif
    return false;
}

bool Stm32InternalFlash::inside_(std::uint32_t address, std::size_t size)
{
    std::uint32_t bank   = 0;
    std::uint32_t offset = 0;
    return size > 0 && locate_(address, bank, offset) && size <= bank_bytes() - offset;
}

Status Stm32InternalFlash::sector(std::uint32_t address, std::uint32_t& start, std::uint32_t& size) const
{
    std::uint32_t bank   = 0;
    std::uint32_t offset = 0;
    if (!locate_(address, bank, offset))
        return Status::invalid_argument;
    start = address - offset % FLASH_SECTOR_SIZE;
    size  = FLASH_SECTOR_SIZE;
    return Status::ok;
}

Status Stm32InternalFlash::read(std::uint32_t address, void* data, std::size_t size)
{
    if (data == nullptr || !inside_(address, size))
        return Status::invalid_argument;
    std::memcpy(data, reinterpret_cast<const void*>(address), size);
    return Status::ok;
}

Status Stm32InternalFlash::erase_sector(std::uint32_t address)
{
    std::uint32_t bank   = 0;
    std::uint32_t offset = 0;
    if (!locate_(address, bank, offset))
        return Status::invalid_argument;
    FLASH_EraseInitTypeDef erase{};
    erase.TypeErase             = FLASH_TYPEERASE_SECTORS;
    erase.Banks                 = bank;
    erase.Sector                = offset / FLASH_SECTOR_SIZE;
    erase.NbSectors             = 1;
    erase.VoltageRange          = FLASH_VOLTAGE_RANGE_4;  // 64 bits at once, as fast as it goes
    std::uint32_t failed_sector = 0;
    HAL_FLASH_Unlock();
    clear_errors();
    const HAL_StatusTypeDef result = HAL_FLASHEx_Erase(&erase, &failed_sector);
    HAL_FLASH_Lock();
    forget_cached(address - offset % FLASH_SECTOR_SIZE, FLASH_SECTOR_SIZE);
    return to_status(result);
}

Status Stm32InternalFlash::program(std::uint32_t address, const void* data, std::size_t size)
{
    if (data == nullptr || size % kWordBytes != 0 || address % kWordBytes != 0 || !inside_(address, size))
        return Status::invalid_argument;
    const auto*       from   = static_cast<const std::uint8_t*>(data);
    HAL_StatusTypeDef result = HAL_OK;
    HAL_FLASH_Unlock();
    clear_errors();
    for (std::size_t done = 0; done < size && result == HAL_OK; done += kWordBytes)
    {
        // The HAL reads the word as 32-bit values: an aligned copy.
        std::uint32_t word[FLASH_NB_32BITWORD_IN_FLASHWORD];
        std::memcpy(word, from + done, kWordBytes);
        result = HAL_FLASH_Program(FLASH_TYPEPROGRAM_FLASHWORD, address + static_cast<std::uint32_t>(done),
                                   reinterpret_cast<std::uint32_t>(word));
    }
    HAL_FLASH_Lock();
    forget_cached(address, size);
    return to_status(result);
}

}  // namespace brick::platform::stm32::h7
