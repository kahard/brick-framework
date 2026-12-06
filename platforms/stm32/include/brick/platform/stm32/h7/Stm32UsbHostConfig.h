#pragma once

#include <cstdint>

#include "brick/platform/stm32/h7/Gpio.h"

namespace brick::platform::stm32::h7
{

/// Kept apart from Stm32UsbHost.h, which needs the ST USB host library, so
/// a board profile can describe the port without it.
struct Stm32UsbHostConfig
{
    /// D- and D+ of the OTG HS core's built-in full-speed PHY (PB14, PB15).
    AlternatePin minus;
    AlternatePin plus;
    /// VBUS switch, high = on; not connected when VBUS is always on.
    GpioPin      power;
    std::uint8_t host_id = 0;
};

}  // namespace brick::platform::stm32::h7
