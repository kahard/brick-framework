#pragma once

#include <cstdint>

#include "brick/Status.h"

// What a bootloader on an STM32H7 needs around the program it starts: the
// check that a program lies at an address, the jump into it and the
// independent watchdog for a program on trial.
namespace brick::platform::stm32::h7
{

/// Whether the vector table at vector_table looks like a program's: its
/// stack in RAM, its start in the flash and in Thumb code.
bool program_present(std::uint32_t vector_table);

/// Starts the program whose vector table lies at vector_table as if the
/// device had just been reset into it: caches and memory protection off,
/// clocks back to the internal oscillator, every peripheral reset, every
/// interrupt off and cleared, the vector table moved, its stack taken.
[[noreturn]] void start_program(std::uint32_t vector_table);

/// The longest watchdog period: 32 kHz / 256, 4095 ticks.
constexpr std::uint32_t kMaxWatchdogMs = 32760;

/// Starts the independent watchdog (IWDG1) with a period of timeout_ms (up
/// to kMaxWatchdogMs): unless fed in time it resets the device, and only a
/// reset stops it. It stands still while a debug probe halts the core.
Status start_watchdog(std::uint32_t timeout_ms);

/// Feeds the watchdog; does nothing harmful when it was never started.
void feed_watchdog();

}  // namespace brick::platform::stm32::h7
