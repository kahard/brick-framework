#pragma once

#include "brick/platform/esp32/SdSpiFileSystem.h"
#include "brick/platform/esp32/audio/I2sPcmOutput.h"
#include "brick/platform/esp32/s3/St7701sRgbDisplay.h"
#include "brick/platform/esp32/touch/Gt911Touchscreen.h"
#include "driver/gpio.h"

// 4-inch 480x480 ESP32-S3 panel: ST7701S RGB display configured over 3-wire
// SPI, GT911 touch and an SPI SD card slot sharing the display SPI pins.
namespace brick::boards::panel480
{

/// The backlight's enable line: switched on by the display, dimmed by PWM
/// (LEDC timer 0, channel 0) once the backlight starts.
inline constexpr gpio_num_t kBacklightGpio = GPIO_NUM_38;

inline brick::platform::esp32::s3::St7701sRgbPanelConfig display_config()
{
    static constexpr std::uint8_t sequence[] = {
        0x06, 0xFF, 0xFF, 0x05, 0x77, 0x01, 0x00, 0x00, 0x10, 0xC0, 0x02, 0x3B, 0x00, 0xC1, 0x02, 0x0D, 0x02, 0xC2,
        0x02, 0x31, 0x05, 0xCD, 0x01, 0x08, 0xB0, 0x10, 0x00, 0x11, 0x18, 0x0E, 0x11, 0x06, 0x07, 0x08, 0x07, 0x22,
        0x04, 0x12, 0x0F, 0xAA, 0x31, 0x18, 0xB1, 0x10, 0x00, 0x11, 0x19, 0x0E, 0x12, 0x07, 0x08, 0x08, 0x08, 0x22,
        0x04, 0x11, 0x11, 0xA9, 0x32, 0x18, 0xFF, 0x05, 0x77, 0x01, 0x00, 0x00, 0x11, 0xB0, 0x01, 0x60, 0xB1, 0x01,
        0x32, 0xB2, 0x01, 0x07, 0xB3, 0x01, 0x80, 0xB5, 0x01, 0x49, 0xB7, 0x01, 0x85, 0xB8, 0x01, 0x21, 0xC1, 0x01,
        0x78, 0x0A, 0xFF, 0xC2, 0x01, 0x78, 0x0A, 0xFF, 0xE0, 0x03, 0x00, 0x1B, 0x02, 0xE1, 0x0B, 0x08, 0xA0, 0x00,
        0x00, 0x07, 0xA0, 0x00, 0x00, 0x00, 0x44, 0x44, 0xE2, 0x0C, 0x11, 0x11, 0x44, 0x44, 0xED, 0xA0, 0x00, 0x00,
        0xEC, 0xA0, 0x00, 0x00, 0xE3, 0x04, 0x00, 0x00, 0x11, 0x11, 0xE4, 0x02, 0x44, 0x44, 0xE5, 0x10, 0x0A, 0xE9,
        0xD8, 0xA0, 0x0C, 0xEB, 0xD8, 0xA0, 0x0E, 0xED, 0xD8, 0xA0, 0x10, 0xEF, 0xD8, 0xA0, 0xE6, 0x04, 0x00, 0x00,
        0x11, 0x11, 0xE7, 0x02, 0x44, 0x44, 0xE8, 0x10, 0x09, 0xE8, 0xD8, 0xA0, 0x0B, 0xEA, 0xD8, 0xA0, 0x0D, 0xEC,
        0xD8, 0xA0, 0x0F, 0xEE, 0xD8, 0xA0, 0xEB, 0x07, 0x02, 0x00, 0xE4, 0xE4, 0x88, 0x00, 0x40, 0xEC, 0x02, 0x3C,
        0x00, 0xED, 0x10, 0xAB, 0x89, 0x76, 0x54, 0x02, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x20, 0x45, 0x67, 0x98,
        0xBA, 0xFF, 0x05, 0x77, 0x01, 0x00, 0x00, 0x13, 0xE5, 0x01, 0xE4, 0x3A, 0x01, 0x60, 0xFF, 0x05, 0x77, 0x01,
        0x00, 0x00, 0x10, 0xCD, 0x01, 0x00, 0xC7, 0x01, 0x00, 0x36, 0x01, 0x00, 0x20, 0x00, 0x11, 0x00, 0x78, 0xFF,
        0x29, 0x00, 0x14, 0xFF,
    };
    brick::platform::esp32::s3::St7701sRgbPanelConfig config{};
    config.width              = 480;
    config.height             = 480;
    config.pixel_clock_hz     = 12'000'000;
    config.hsync_pulse_width  = 8;
    config.hsync_back_porch   = 10;
    config.hsync_front_porch  = 50;
    config.vsync_pulse_width  = 8;
    config.vsync_back_porch   = 10;
    config.vsync_front_porch  = 20;
    config.spi_sclk_gpio      = GPIO_NUM_48;
    config.spi_mosi_gpio      = GPIO_NUM_47;
    config.spi_miso_gpio      = GPIO_NUM_41;
    config.spi_cs_gpio        = GPIO_NUM_39;
    config.hsync_gpio         = GPIO_NUM_16;
    config.vsync_gpio         = GPIO_NUM_17;
    config.de_gpio            = GPIO_NUM_18;
    config.pclk_gpio          = GPIO_NUM_21;
    config.backlight_gpio     = kBacklightGpio;
    config.data_gpios         = { 4, 5, 6, 7, 15, 8, 20, 3, 46, 9, 10, 11, 12, 13, 14, 0 };
    config.init_sequence      = sequence;
    config.init_sequence_size = sizeof(sequence);
    return config;
}

/// Display configuration with two PSRAM frame buffers for tear-free
/// full-frame rendering. Bounce buffers (about 6-7 % of the CPU) keep the
/// picture in place while copies into the frame buffers by GDMA load the
/// PSRAM at full speed; with bounce_buffer_lines 0 the DMA scans the frame
/// buffers without CPU work and the driver copies by the CPU.
inline brick::platform::esp32::s3::St7701sRgbPanelConfig double_buffered_display_config()
{
    brick::platform::esp32::s3::St7701sRgbPanelConfig config = display_config();
    config.frame_buffer_count                                = 2;
    config.bounce_buffer_lines                               = 10;
    return config;
}

inline brick::platform::esp32::touch::Gt911Config touch_config()
{
    brick::platform::esp32::touch::Gt911Config config{};
    config.port         = I2C_NUM_0;
    config.sda_gpio     = GPIO_NUM_19;
    config.scl_gpio     = GPIO_NUM_45;
    config.clock_hz     = 100'000;
    config.display_size = { 480, 480 };
    return config;
}

inline brick::platform::esp32::SdSpiFileSystemConfig sd_config()
{
    brick::platform::esp32::SdSpiFileSystemConfig config{};
    config.cs   = GPIO_NUM_42;
    config.sck  = GPIO_NUM_48;
    config.mosi = GPIO_NUM_47;
    config.miso = GPIO_NUM_41;
    return config;
}

/// I2S amplifier without a codec (no MCLK, no enable pin): BCLK 1, LRCK 2,
/// data 40; the volume scales the samples.
inline brick::platform::esp32::audio::I2sPcmOutputConfig audio_config()
{
    brick::platform::esp32::audio::I2sPcmOutputConfig config;
    config.bclk_gpio = GPIO_NUM_1;
    config.ws_gpio   = GPIO_NUM_2;
    config.dout_gpio = GPIO_NUM_40;
    return config;
}

}  // namespace brick::boards::panel480
