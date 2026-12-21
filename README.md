# BRICK Framework

**BRICK** means **Building Reusable Interfaces, Components and Kits**.

BRICK is a modular C++17 framework for portable embedded software. Small
interfaces separate application logic from hardware and vendor SDKs, so the
same application runs on ESP32, ESP8266 and STM32 boards and, unchanged, in a
PC simulator and in PC tests.

Polish version: [README.pl.md](README.pl.md).

## Status

- Current release: **v0.3.0** (2026-12-06), checked on every board. It
  breaks the 0.2 API (`brick::Status` results, allocation-free file
  systems); see [CHANGELOG.md](CHANGELOG.md).
- Work towards **0.4.0** on `develop`: `VERSION` is `0.4.0-dev`.
- Previous release: v0.2.1 (2026-08-21).
- A board check (every part of the board in one round) and demos for every
  board are in
  [`brick-test-apps`](https://github.com/kahard/brick-test-apps).

## What it gives an application

| Area | Interfaces (`libs/interfaces`) | Portable parts (`libs/core`, `libs/ui`, `libs/lvgl`) |
|---|---|---|
| Application and board | `IBoard`, `BoardDescriptor` | the contract `Status initialize(); void update();`, boards as `<Name>BoardTemplate<Features>` |
| Display | `IDisplayDevice`, `IFrameBufferDisplay`, `IBacklight`, pixel buffers | `Screen` (fill, text, canvases), RGB565 colour profiles, frame-buffer copies, assets (`AssetBundle`, `AssetRepository`, `AssetStreamer`, BMP), LVGL 9 adapters (PARTIAL, DIRECT, FULL, tear-free RAM + flip); own GUI Lico (`brick::ui`) in progress: `Canvas` (antialiased rounded shapes, shadows, dithered gradients, scrims, tinted icons, UTF-8 text), widget tree with dirty rectangles, layouts (anchors, rows and columns that wrap, content and fill sizes), touch, widgets (buttons, containers that are buttons, sliders, switches, choices, lists, scrims, levels), three themes switched at run time, animations and screen transitions, outputs to band and frame-buffer displays, and `brick_ui_assets.py` (fonts, SVG/PNG icons, images) |
| Input | `ITouchscreen`, `IButton` | `TouchMapper` (calibration, rotation), `DragSlider` |
| Audio | `IPcmOutput`, `IAudioOutput`, `IAudioPlayer`, `IBuzzer` | streaming PCM (`ToneSource`, `WavSource`, `PcmPlayer`), WAV decoding, `BeepSequence` |
| Storage | `IFileSystem`, `IRemovableFileSystem`, `IFile`, `IByteStorage`, `INorFlash`, `IInternalFlash` | `StorageWriteVerify`, allocation-free file handles, `NorFlashCatalog` (vendor, model and size from a JEDEC ID), `DocumentStore` (a document in two checked copies in EEPROM or flash, safe from power cuts) |
| Network | `INetworkInterface`, `IWifiStation`, `IWifiAccessPoint`, `IDnsResolver`, `ITcpSocket`, `ITcpListener`, `IUdpSocket` | `WifiManager` (best known network, retries, fallback hotspot), `NetworkSelector` (Ethernet before Wi-Fi), `HttpProbe`, `HttpServer` (also large request bodies, answers made piece by piece), `MqttClient` (MQTT 3.1.1: QoS 0/1, retained messages, last will, reconnection; no heap), Wi-Fi setup page (`WifiSetupPortal`, `CaptiveDns`, `WifiCredentialStore`) |
| Wi-Fi co-processor | the network interfaces above, `ISerialPort` | `SerialPacketLink` (SLIP, CRC-16, selective repeat), `RemoteNetworkHost` / `RemoteNetworkDevice`: an MCU without a radio uses an ESP32 on a UART as its network |
| Data formats | | `JsonReader` (JSON token by token: no heap, no recursion, fixed-point numbers) |
| System | `IFirmwareUpdate`, `IMemoryProvider`, `ILogger`, `IClock`, `ITimeProvider` | firmware update of a co-processor over the link, program updates through a bootloader (`NorFirmwareUpdate`, `FirmwareInstaller`: images with SHA-256 in NOR flash, trial starts and rollback, safe from power cuts; `brick_firmware_image.py`), `MemoryBlock`, `SerialLogger`, `NullLogger`, `PeriodicTimer`, `Timer` |

Guides: [network](docs/network.md), [audio](docs/audio.md),
[PC simulator](docs/pc-simulator.md),
[application architecture](docs/application-architecture.md),
[program updates](docs/firmware-update.md).

## Platforms

| Platform | Directory, namespace | Chips | SDK | Drivers and services |
|---|---|---|---|---|
| ESP32 | `platforms/esp32`, `brick::platform::esp32` | ESP32, ESP32-S3, ESP32-P4, ESP32-S2 | ESP-IDF 5 (PlatformIO, pioarduino) | MIPI DSI with PPA copies and rotation (P4), ST7701S RGB (S3), ILI9341 SPI; GT911, GSL3680, XPT2046 touch; SD over SPI and SDMMC, NVS, assets in flash partitions; I2S with ES8311 or an I2S amplifier, DAC, PWM audio; Wi-Fi (on the P4 through an ESP32-C6), Ethernet, DNS, TCP, UDP; UART; program update with rollback (`EspFirmwareUpdate`) |
| ESP8266 | `platforms/esp8266`, `brick::platform::esp8266` | ESP-12F | Arduino | ST7789 through TFT_eSPI, GPIO button, Wi-Fi station and hotspot, DNS, TCP and UDP on raw lwIP, EEPROM storage, serial logger |
| STM32F1 | `platforms/stm32` (`f1/`), `brick::platform::stm32::f1` | STM32F105 | STM32Cube HAL | SSD1963 parallel display, resistive and FT5x06 touch, I2C and SPI buses, I2C EEPROM, SPI NOR, buzzer, PWM backlight, UART, USB host mass storage with FatFs |
| STM32H7 | `platforms/stm32` (`h7/`), `brick::platform::stm32::h7` | STM32H743 | STM32Cube HAL | clock, MPU and cache setup; SDRAM on the FMC; LTDC RGB panel with up to three frame buffers; FT6x36 / GT911 touch; hardware JPEG decoding with DMA2D; UART on DMA up to 12.5 Mbaud; PWM backlight and buzzer; I2C EEPROM, SPI NOR; USB host mass storage with FatFs; log over SEGGER RTT; internal flash writes, program start for a bootloader, watchdog |
| PC | `platforms/pc`, `brick::platform::pc` | Windows, Linux | CMake, SDL2 (optional) | simulator: screen in a window or a web browser, touch and button, a directory as SD card, sockets, simulated Wi-Fi, buzzer, EEPROM, NOR flash, headless smoke tests |

Details: [ESP32](platforms/esp32/README.md), [ESP8266](platforms/esp8266/README.md),
[STM32](platforms/stm32/README.md).

## Boards

Board packages in `boards/include/brick/boards/` put the platform drivers
together with the wiring of one board. Each board is a
`<Name>BoardTemplate<Features>` class with a `<Name>Board` alias for the
default features; the wiring lives in `<name>/Profile.h`. An application
enables what it needs (`wifi`, `audio`, `sd`, ...) in its own `Features`
struct and the board compiles only that. Link `BRICK::Boards` (or add
`boards/include` to the include path).

| Board | Header | Chip | Screen | Touch | Other |
|---|---|---|---|---|---|
| JC1060 (Guition JC1060P470C) | `esp32/p4/Jc1060Board.h` | ESP32-P4 + ESP32-C6 | 7" 1024x600 MIPI DSI | GT911 | SD (SDMMC), Ethernet, Wi-Fi, ES8311 audio |
| JC8012 | `esp32/p4/Jc8012Board.h` | ESP32-P4 + ESP32-C6 | 10.1" 800x1280 MIPI DSI | GSL3680 | SD (SDMMC), Wi-Fi, ES8311 audio |
| Panel 480 | `esp32/s3/Panel480Board.h` | ESP32-S3 | 4" 480x480 ST7701S RGB | GT911 | PWM backlight, SD (SPI), Wi-Fi, I2S amplifier |
| CYD (Cheap Yellow Display) | `esp32/wroom32/CydBoard.h` | ESP32 | 2.8" 320x240 ILI9341 | XPT2046 | SD, Wi-Fi, DAC audio; with or without PSRAM |
| ESP-12F ST7789 | `esp8266/Esp12fSt7789Board.h` | ESP8266 | 240x240 ST7789 SPI | button | Wi-Fi |
| Simulator | `pc/SimulatorBoard.h` | PC | any board's profile | mouse | everything above, simulated |

Boards of non-public hardware follow the same pattern in separate private
repositories (`brick-boards-private`).

## Repository layout

```text
brick-framework/
├── libs/
│   ├── interfaces/   small contracts (header only, BRICK::Interfaces)
│   ├── core/         portable algorithms and components (BRICK::Core)
│   ├── ui/           own light GUI: drawing, fonts, images (BRICK::Ui)
│   ├── lvgl/         LVGL 9 adapters for the display and touch contracts (BRICK::Lvgl)
│   ├── mocks/        test doubles that record calls (BRICK::Mocks)
│   └── rules/        checker of the embedded coding rules (brick_rules.py)
├── platforms/        esp32, esp8266, stm32 (f1, h7), pc
├── boards/           board packages (BRICK::Boards)
├── tests/            PC tests: brick/ (core), pc/ (PC platform)
├── tools/            asset generator (tools/assets), program images (tools/firmware), formatting
├── cmake/            BrickSimulator.cmake: brick_add_simulator()
├── docs/             guides and rules
└── examples/         pointer to brick-test-apps
```

Core code depends only on interfaces, never on ESP-IDF, Arduino, the STM32
HAL or LVGL. Platform code is compiled only by the applications that use it:
the framework's own CMake builds the interfaces, core, the PC platform and the
tests; embedded builds happen in the application repositories (PlatformIO).

## Build and test on a PC

Requirements: CMake 3.20+, a C++17 compiler; Python 3 for formatting and the
rules checker.

```text
cmake -S . -B build -DBRICK_BUILD_TESTS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

```text
make setup          # .venv with clang-format 17 and Pillow (asset tools)
make format         # or: make format-check
python libs/rules/brick_rules.py --strict libs boards platforms
```

CI (`.github/workflows/ci.yml`) runs the tests, the format check and the
rules checker on every push and pull request.

## PC simulator

`platforms/pc` implements the interfaces on Windows and Linux and
`boards/include/brick/boards/pc/SimulatorBoard.h` assembles them like a real
board. With SDL2 the screen is a window (mouse = touch, space = button);
`--web [PORT]` shows it in a web browser (default http://localhost:8080/,
`--web-lan` for a phone on the same network); `--headless` runs without a
screen, as CI runs the applications' smoke tests. Link `BRICK::PlatformPC`
and use `brick_add_simulator()` from `cmake/BrickSimulator.cmake`. Full guide:
[docs/pc-simulator.md](docs/pc-simulator.md).

## Rules

Code that runs on a microcontroller follows the
[embedded coding rules](docs/embedded-coding-rules.md): no heap after
initialization, no allocating standard containers, no lambdas, exceptions or
RTTI, no `double`, bounded waits, results as `brick::Status`, classes `final`.
[`libs/rules`](libs/rules/README.md) checks what can be checked mechanically;
a justified exception is marked `// brick-rules: allow(<rule>) <reason>`.

## Development workflow

- `develop` is the integration branch, `master` holds releases only.
- Work goes on branches from `develop` (`feat/...`, `fix/...`, `docs/...`)
  and into `develop` through pull requests.
- Merge pull requests with a **merge commit**, not squash or rebase: the
  application repositories pin this repository as a submodule to commits of
  these branches, and new hashes would leave those pins dangling.
- Commit messages: Conventional Commits, `type(scope): summary`, e.g.
  `feat(stm32): ...`, `fix(network): ...`.
- [CHANGELOG.md](CHANGELOG.md) (in Polish) gets an entry with every change.
- Releases follow [VERSIONING.md](VERSIONING.md): release candidates
  `vX.Y.Z-rc.N` are checked on every board, then `vX.Y.Z` on `master`.

See also [CONTRIBUTING.md](CONTRIBUTING.md).

## Documentation

| Document | What |
|---|---|
| [docs/application-architecture.md](docs/application-architecture.md) | layers, portable applications, the PC simulator, migration status |
| [docs/pc-simulator.md](docs/pc-simulator.md) | window, web screen, headless runs, writing an application for it |
| [docs/embedded-coding-rules.md](docs/embedded-coding-rules.md) | rules for microcontroller code and why |
| [docs/network.md](docs/network.md) | network interfaces, Wi-Fi manager, setup page, platforms, limits |
| [docs/audio.md](docs/audio.md) | streaming PCM playback, outputs per board |
| [docs/firmware-update.md](docs/firmware-update.md) | program updates through a bootloader: image, record, install, rollback |
| [docs/architecture-pl.md](docs/architecture-pl.md), [docs/display-architecture-pl.md](docs/display-architecture-pl.md) | original design notes (Polish) |
| [tools/assets/README.md](tools/assets/README.md) | generating image and font assets |
| [platforms/stm32/README.md](platforms/stm32/README.md) | STM32F1 and STM32H7 drivers, start-up order |

## Design principles

- keep interfaces small and driven by real use cases,
- keep portable code independent from vendor SDKs,
- inject platform implementations and mocks,
- prefer deterministic memory and timing in embedded code,
- add an abstraction only when it improves reuse or testability.
