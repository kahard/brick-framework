#pragma once

#include <cstdint>

#include "brick/interfaces/board/IBoard.h"
#include "brick/platform/pc/PcFileSystem.h"
#include "brick/platform/pc/PcFrameBufferDisplay.h"
#include "brick/platform/pc/PcInput.h"
#include "brick/platform/pc/PcLogger.h"
#include "brick/platform/pc/PcMemory.h"
#include "brick/platform/pc/PcPeripherals.h"
#include "brick/platform/pc/PcSerialPort.h"
#include "brick/platform/pc/PcSockets.h"
#include "brick/platform/pc/PcTime.h"
#include "brick/platform/pc/PcWifi.h"
#include "brick/platform/pc/Simulator.h"

namespace brick::boards
{

/// What the simulated board looks like. Use the profile of the real board an
/// application targets, e.g. SimulatorBoardConfig::cyd().
struct SimulatorBoardConfig
{
    const char*   name          = "PC simulator";
    std::uint16_t width         = 320;
    std::uint16_t height        = 240;
    std::uint8_t  frame_buffers = 0;  ///< 0 = partial-update panel, N = scan-out frame buffers
    bool          debug_log     = false;
    bool          button        = false;  ///< a push button: the web page shows one, the window maps space

    static constexpr SimulatorBoardConfig cyd() { return { "CYD 2.8-inch (simulated)", 320, 240, 0, false }; }
    static constexpr SimulatorBoardConfig panel480() { return { "ESP32-S3 480x480 (simulated)", 480, 480, 2, false }; }
    static constexpr SimulatorBoardConfig jc1060() { return { "JC1060 7-inch (simulated)", 1024, 600, 2, false }; }
    static constexpr SimulatorBoardConfig jc8012() { return { "JC8012 10-inch (simulated)", 800, 1280, 2, false }; }
    static constexpr SimulatorBoardConfig esp12f_st7789()
    {
        return { "ESP-12F ST7789 (simulated)", 240, 240, 0, false, true };
    }
};

/// Board for the PC simulator. It offers the same accessors as the hardware
/// boards (display(), touch(), backlight(), button(), buzzer(), sd(),
/// eeprom(), flash(), wifi(), ethernet(), time(), logger()) so a target entry
/// point for the PC looks like the embedded one. Wi-Fi is simulated (--wifi);
/// ethernet() is the PC's own network, down with --offline. The simulator
/// drives button() (browser, space key, --press) only for a config with a
/// button, as on the real boards.
class SimulatorBoard final : public brick::interfaces::board::IBoard
{
public:
    static constexpr std::size_t kEepromBytes = 64 * 1024;
    static constexpr std::size_t kFlashBytes  = 64 * 1024;
    /// A Winbond W25Q64 answers with this ID.
    static constexpr brick::interfaces::storage::JedecId kFlashId{ 0xEF, 0x40, 0x17 };

    SimulatorBoard(const SimulatorBoardConfig& config, const brick::platform::pc::SimulatorOptions& options)
        : config_(config), time_(options.manual_time), logger_(config.debug_log),
          display_({ config.width, config.height, config.frame_buffers }), sd_(options.fs_root),
          eeprom_(kEepromBytes, options.eeprom_file), flash_(kFlashId, kFlashBytes), serial_(options.serial_input),
          wifi_(time_, options.wifi_networks), ethernet_("ethernet", options.offline),
          simulator_(options, display_, time_, config.name)
    {
        simulator_.attach(touch_);
        if (config.button)
            simulator_.attach(button_);
        simulator_.attach(backlight_);
    }

    brick::interfaces::board::BoardDescriptor descriptor() const override
    {
        using brick::interfaces::board::Capability;
        return { config_.name, "PC",
                 static_cast<std::uint32_t>(Capability::display) | static_cast<std::uint32_t>(Capability::touchscreen)
                     | static_cast<std::uint32_t>(Capability::backlight)
                     | static_cast<std::uint32_t>(Capability::sd_card) | static_cast<std::uint32_t>(Capability::buzzer)
                     | static_cast<std::uint32_t>(Capability::eeprom)
                     | static_cast<std::uint32_t>(Capability::spi_flash) | static_cast<std::uint32_t>(Capability::wifi)
                     | static_cast<std::uint32_t>(Capability::ethernet) };
    }

    /// Starts every peripheral, even after a failure, and returns the first
    /// failure (Status::ok when all started).
    Status begin() override
    {
        const Status results[] = { display_.begin(), backlight_.begin(), touch_.begin(), button_.begin(),
                                   buzzer_.begin(),  serial_.begin(),    wifi_.begin(),  ethernet_.begin() };
        for (const Status status : results)
            if (!is_ok(status))
                return status;
        return Status::ok;
    }

    brick::interfaces::display::IDisplayDevice* display_device() override { return &display_; }
    brick::interfaces::display::ITouchscreen*   touchscreen() override { return &touch_; }

    brick::platform::pc::PcFrameBufferDisplay& display() { return display_; }
    brick::platform::pc::PcTouchscreen&        touch() { return touch_; }
    brick::platform::pc::PcBacklight&          backlight() { return backlight_; }
    brick::platform::pc::PcButton&             button() { return button_; }
    brick::platform::pc::PcBuzzer&             buzzer() { return buzzer_; }
    /// The speaker (counts the frames, no sound).
    brick::platform::pc::PcPcmOutput&   audio() { return audio_; }
    brick::platform::pc::PcFileSystem&  sd() { return sd_; }
    brick::platform::pc::PcByteStorage& eeprom() { return eeprom_; }
    brick::platform::pc::PcNorFlash&    flash() { return flash_; }
    brick::platform::pc::PcMemory&      memory() { return memory_; }
    brick::platform::pc::PcSerialPort&  serial() { return serial_; }
    brick::platform::pc::PcWifi&        wifi() { return wifi_; }
    brick::platform::pc::PcHostNetwork& ethernet() { return ethernet_; }
    brick::platform::pc::PcTime&        time() { return time_; }
    brick::platform::pc::PcLogger&      logger() { return logger_; }
    brick::platform::pc::Simulator&     simulator() { return simulator_; }

private:
    SimulatorBoardConfig                      config_;
    brick::platform::pc::PcTime               time_;
    brick::platform::pc::PcLogger             logger_;
    brick::platform::pc::PcFrameBufferDisplay display_;
    brick::platform::pc::PcTouchscreen        touch_;
    brick::platform::pc::PcBacklight          backlight_;
    brick::platform::pc::PcButton             button_;
    brick::platform::pc::PcBuzzer             buzzer_;
    brick::platform::pc::PcPcmOutput          audio_{ time_ };
    brick::platform::pc::PcFileSystem         sd_;
    brick::platform::pc::PcByteStorage        eeprom_;
    brick::platform::pc::PcNorFlash           flash_;
    brick::platform::pc::PcSerialPort         serial_;
    brick::platform::pc::PcWifi               wifi_;
    brick::platform::pc::PcHostNetwork        ethernet_;
    brick::platform::pc::PcMemory             memory_;
    brick::platform::pc::Simulator            simulator_;
};

}  // namespace brick::boards
