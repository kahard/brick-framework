# BRICK STM32 platform

Generic STM32 adapters for BRICK, one namespace per family:
`brick::platform::stm32::f1` (headers in `f1/`, sources directly in `src/`)
and `brick::platform::stm32::h7` (headers in `h7/`, sources in `src/h7/`).
Concrete panel wiring and board profiles are supplied by the application or
a separate board package; a build compiles the sources of its family only.

## STM32F1

The drivers deliberately keep the board wiring in a profile.  The display
adapter accepts packed RGB565 BRICK buffers and expands them to the SSD1963
18-bit memory-write format.  It is a synchronous, partial-update device.

## STM32H7

| Header | What |
|---|---|
| `SystemSetup.h` | system clock from the HSE through PLL1 (400 MHz by default), memory protection (external RAM write-through, the empty FMC bank closed), caches |
| `Stm32Sdram.h` | SDRAM on the FMC, kernel clock from PLL2; `begin()` checks a test pattern over the whole memory before the data cache is on |
| `LtdcDisplay.h` | RGB panel on the LTDC, pixel clock from PLL3 R (PLL3 Q is switched on too: 48 MHz for USB with the default settings), one RGB565 layer showing one of up to three frame buffers (`IDisplayDevice` + `IFrameBufferDisplay`); flips at the vertical blanking (with three buffers the next picture is drawn without waiting for it), panel and backlight enables; `set_vsync_front_porch()` changes the blanking, and with it the refresh rate, while the panel runs |
| `Stm32I2cBus.h` | I2C master; the TIMINGR value comes from the board |
| `CapacitiveTouchscreen.h` | FT6x36 or GT911, whichever answers; every finger pressed, moved and released |
| `RttSerialPort.h` | `ISerialPort` over SEGGER RTT (the debug probe), for `SerialLogger` on boards without a free UART; `end()` hides its control block, so a bootloader leaves the probe to find the program's |
| `Stm32Pwm.h`, `Stm32PwmBacklight.h`, `Stm32PwmBuzzer.h` | a timer PWM channel; backlight dimming; a sounder without its own oscillator |
| `I2cEeprom.h`, `Stm32SpiBus.h`, `SpiNorFlash.h` | the STM32F1 storage drivers on the H7 HAL; `SpiNorFlash` reads, erases 4 KB sectors and programs pages (both waited for on the status register, bounded; on the H7 an erased sector is read back and erased again, up to three times, when it is not blank: the ST-1656's FM25Q64 now and then ignores an erase) and does not check the JEDEC ID (units of one board carry different chips: the ST-1656 has a Winbond W25Q64, EF 40 17, or a Fudan FM25Q64, A1 40 17), `describe_nor_flash()` in `brick/core/storage/NorFlashCatalog.h` names it |
| `Stm32MemoryProvider.h` | `IMemoryProvider` over fixed regions (on-chip RAM reachable by DMA, external RAM) |
| `Stm32Uart.h` | 8N1 UART up to the kernel clock / 8 (8x oversampling above / 16) on DMA both ways, no interrupts: a receive ring that `read()` empties, a transmit buffer in two halves; `set_baud_rate()` after the queue has drained; framing, noise and overrun counters. The buffers come from the memory provider or from given memory: with the LTDC, DMA2D and JPEG codec busy on the AXI bus, DMA1 misses requests for buffers in the AXI SRAM, so give it the D2 SRAM; a transmit transfer that stopped that way is set going again |
| `Stm32JpegDecoder.h` | baseline JPEG with the hardware codec, YCbCr to RGB565 with the DMA2D into a frame buffer; in bands through a small on-chip buffer (one band converted while the codec fills the next: 15 ms for 800x480 4:2:0) or the whole image at once; the CPU moves the codec's data by words, without the HAL's polling loop; `IJpegBandObserver` is told between the bands |
| `Stm32InternalFlash.h` | `IInternalFlash` on both flash banks: 32-byte flash words, 128 KB sectors; clears the error flags before each operation and invalidates the data cache over what it wrote |
| `ProgramStart.h` | for a bootloader: `program_present()` (a vector table with its stack in RAM and its start in flash), `start_program()` (caches, MPU, clocks, peripherals and interrupts as after a reset, the vector table moved, the stack taken), the independent watchdog (`start_watchdog()` up to 32.76 s, frozen while a probe halts the core; `feed_watchdog()`). See [docs/firmware-update.md](../../docs/firmware-update.md) |
| `Stm32UsbHost.h`, `Stm32UsbFileSystem.h` | USB host on the OTG HS core's built-in full-speed PHY (PB14/PB15) with the mass storage class, and FAT on the device through FatFs (`IRemovableFileSystem`); VBUS switch from the board, 48 MHz from PLL3 Q (`begin()` says `not_ready` without it). An application compiles these two only with the ST USB host library, FatFs and its own `ffconf.h`; the loop calls `process()` |

The board starts them in this order: `HAL_Init()`, memory protection, system
clock, SDRAM, caches, then the peripherals. Frame buffers are cached
write-through, so the LTDC sees every write without a cache clean.

## Per-project features

USB storage read/write feature macros may be provided by a board package or
project `board_config.h`; when absent they default to `1`.
`BRICK_STM32_USB_FS_MAX_OPEN_FILES` (default `2`) sets how many files
`Stm32UsbFileSystem` can keep open at once; each holds a FatFs `FIL`.

The common `IFile` interface provides `read`, `seek` and `write`; read-only
implementations may keep the default `write` method, which returns zero.
