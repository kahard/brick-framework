#include "brick/platform/stm32/h7/ProgramStart.h"

#include <cstddef>

#include "stm32h7xx_hal.h"

namespace brick::platform::stm32::h7
{

namespace
{
    struct Range
    {
        std::uint32_t start;
        std::uint32_t bytes;
    };

    // Where a program's stack may start (DTCM, AXI SRAM, SRAM1-3, SRAM4; the
    // top of each counts) and where its code lies.
    constexpr Range kRam[] = {
        { 0x20000000U, 0x20000U },
        { 0x24000000U, 0x80000U },
        { 0x30000000U, 0x48000U },
        { 0x38000000U, 0x10000U },
    };
    constexpr Range kFlash[] = {
        { FLASH_BANK1_BASE, 0x100000U },
        { FLASH_BANK2_BASE, 0x100000U },
    };

    bool within(const Range* ranges, std::size_t count, std::uint32_t address, bool top_counts)
    {
        for (std::size_t index = 0; index < count; ++index)
        {
            const std::uint32_t offset = address - ranges[index].start;
            if (address >= ranges[index].start
                && (offset < ranges[index].bytes || (top_counts && offset == ranges[index].bytes)))
                return true;
        }
        return false;
    }

    constexpr std::uint32_t kWatchdogStart  = 0xCCCCU;
    constexpr std::uint32_t kWatchdogAccess = 0x5555U;
    constexpr std::uint32_t kWatchdogFeed   = 0xAAAAU;
    constexpr std::uint32_t kPrescaler256   = 6U;
    constexpr std::uint32_t kTickMs         = 8U;  // 32 kHz / 256
    constexpr std::uint32_t kMaxReload      = 0xFFFU;
    constexpr std::uint32_t kUpdateWaitMs   = 100U;
}  // namespace

bool program_present(std::uint32_t vector_table)
{
    const auto*         vectors = reinterpret_cast<const volatile std::uint32_t*>(vector_table);
    const std::uint32_t stack   = vectors[0];
    const std::uint32_t entry   = vectors[1];
    return within(kRam, sizeof(kRam) / sizeof(kRam[0]), stack, true) && (entry & 1U) != 0U
           && within(kFlash, sizeof(kFlash) / sizeof(kFlash[0]), entry & ~1U, false);
}

void start_program(std::uint32_t vector_table)
{
    const auto*         vectors = reinterpret_cast<const volatile std::uint32_t*>(vector_table);
    const std::uint32_t stack   = vectors[0];
    const std::uint32_t entry   = vectors[1];

    if ((SCB->CCR & SCB_CCR_DC_Msk) != 0U)
        SCB_DisableDCache();
    if ((SCB->CCR & SCB_CCR_IC_Msk) != 0U)
        SCB_DisableICache();
    HAL_MPU_Disable();
    (void)HAL_RCC_DeInit();  // waits on the tick: before it stops
    (void)HAL_DeInit();

    __disable_irq();
    SysTick->CTRL = 0;
    SysTick->LOAD = 0;
    SysTick->VAL  = 0;
    SCB->ICSR     = SCB_ICSR_PENDSTCLR_Msk;
    for (std::size_t index = 0; index < sizeof(NVIC->ICER) / sizeof(NVIC->ICER[0]); ++index)
    {
        NVIC->ICER[index] = 0xFFFFFFFFU;
        NVIC->ICPR[index] = 0xFFFFFFFFU;
    }
    SCB->VTOR = vector_table;
    __DSB();
    __ISB();
    __enable_irq();  // as after a reset; nothing can interrupt now
    // The stack moves and the program starts in one go: nothing of this
    // function's frame is used after the move.
    // brick-rules: allow(volatile) an asm statement the compiler must neither move nor drop
    __asm volatile("msr msp, %0\n\tbx %1\n" : : "r"(stack), "r"(entry) : "memory");
    for (;;)
    {
    }
}

Status start_watchdog(std::uint32_t timeout_ms)
{
    if (timeout_ms == 0 || timeout_ms > kMaxWatchdogMs)
        return Status::invalid_argument;
    std::uint32_t reload = timeout_ms / kTickMs;
    if (reload == 0)
        reload = 1;
    if (reload > kMaxReload)
        reload = kMaxReload;
    __HAL_DBGMCU_FREEZE_IWDG1();
    IWDG1->KR                 = kWatchdogStart;
    IWDG1->KR                 = kWatchdogAccess;
    IWDG1->PR                 = kPrescaler256;
    IWDG1->RLR                = reload;
    const std::uint32_t start = HAL_GetTick();
    while ((IWDG1->SR & (IWDG_SR_PVU | IWDG_SR_RVU | IWDG_SR_WVU)) != 0U)
        if (HAL_GetTick() - start > kUpdateWaitMs)
            return Status::timeout;
    IWDG1->KR = kWatchdogFeed;
    return Status::ok;
}

void feed_watchdog()
{
    IWDG1->KR = kWatchdogFeed;
}

}  // namespace brick::platform::stm32::h7
