# Program updates through a bootloader

A device whose program runs from the microcontroller's internal flash (the
STM32H7 so far) takes a new program while it runs and installs it at the
next start. The program receives the image, over Wi-Fi for instance, into
a slot of external NOR flash. A small bootloader in the first flash sector
copies it into the internal flash and starts it. If the new program does not
say that it works, the bootloader brings the one before back.

```text
PC ── image (.bfw) ──> program ── NorFirmwareUpdate ──> NOR slot + record "pending"
                                                            │ restart
bootloader ── FirmwareInstaller ── reads the record ────────┘
     │  backs the program up into the other slot, writes the new one, checks it
     └─> start_program() ──> new program (on trial) ── confirm() ──> record "idle"
```

## The parts

| Part | Where | What |
|---|---|---|
| `IInternalFlash` | `libs/interfaces` (`storage/`) | the flash the program runs from: its sectors, erase, program in units (32 B on the STM32H7), read |
| `Sha256` | `libs/core` (`crypto/`) | SHA-256 in pieces, no heap |
| `FirmwareImageHeader`, `FirmwareLayout` | `libs/core` (`update/FirmwareImage.h`) | the image format, where the program and the slots lie, `check_image()` |
| `UpdateRecord`, `UpdateRecordStore` | `libs/core` (`update/UpdateRecord.h`) | where an update stands, in two copies (`DocumentStore`) |
| `NorFirmwareUpdate` | `libs/core` (`update/`) | the program's side, an `IFirmwareUpdate`: receives an image into a slot, checks it, marks it pending, restarts; `confirm()` |
| `FirmwareInstaller` | `libs/core` (`update/`) | the bootloader's side: installs, counts the trial starts, rolls back |
| `Stm32InternalFlash` | `platforms/stm32` (`h7/`) | `IInternalFlash` on the STM32H7's two banks |
| `ProgramStart.h` | `platforms/stm32` (`h7/`) | `program_present()`, `start_program()`, `start_watchdog()`, `feed_watchdog()` |
| `brick_firmware_image.py` | `tools/firmware` | makes an image of a linked program (ELF), `--show` tells what an image holds |

## The image

An image is a header of 256 bytes followed by the program's bytes. The
header is little-endian:

| Offset | Bytes | What |
|---|---|---|
| 0 | 4 | `BFW1` |
| 4 | 4 | header bytes (256) |
| 8 | 4 | payload bytes |
| 12 | 4 | region count, 1 to 4 |
| 16 | 32 | regions: address and bytes, four times (unused ones zero) |
| 48 | 64 | description, ended by a zero: what names the program |
| 112 | 112 | zeros |
| 224 | 32 | SHA-256 of the header's first 224 bytes and then the payload |

The payload holds the regions one after another. A region starts at a
multiple of the flash's program unit; the last unit is padded with 0xFF
when written.

`brick_firmware_image.py` takes the ELF's loadable segments at their load
addresses and joins segments closer than `--gap` (4 KB) into one region. The
description comes from `--description`, else from the program's own symbol
`brick_firmware_description` (a `const char[]` the program also shows as its
name), else from the file's name and time:

```text
python tools/firmware/brick_firmware_image.py firmware.elf -o firmware.bfw
python tools/firmware/brick_firmware_image.py --show firmware.bfw
```

The image is checked for integrity only: the SHA-256 catches a damaged or
cut image, and `FirmwareLayout` refuses one whose regions lie outside the
program areas, for example over the bootloader or for another board. It is
not signed: whoever can reach the upload can install a program. Keep the
upload where only the owner reaches it, or add a signature check before
`finish()` accepts an image.

## The update record

`UpdateRecord` is 8 bytes and is saved in two copies (`DocumentStore`), so a
power cut while saving keeps the record before:

| State | Meaning | Who sets it |
|---|---|---|
| `idle` | nothing to do | the program's `confirm()`, the bootloader after a rejected image or a rollback |
| `pending` | a checked image waits in slot `next` | the program's `finish()` |
| `installing` | the bootloader writes the image of slot `next` | the bootloader |
| `trial` | the new program runs and has not said it works; `starts` counts its starts | the bootloader |
| `rolling_back` | the bootloader writes the program of slot `previous` again | the bootloader |

`current` is the slot the running program came from (`0xFF` when it came
through a debug probe), `previous` the slot to go back to, and `result` what
the last update came to: `installed`, `rejected`, `rolled_back` or
`failed`.

## What the bootloader does

`FirmwareInstaller::run()` runs at every start, before the program:

1. **pending**: it checks every byte of the image in slot `next`. A damaged
   image, or one for other addresses, is rejected and nothing changes.
2. Unless the program in the internal flash is the image of slot `current`,
   the bootloader first copies it, as it lies, into the other slot
   (`previous`). There is always a program to go back to, even when the
   first one came through a debug probe.
3. **installing**: it erases every sector of the program areas that holds
   data, writes the image and reads it back.
4. **trial**: the new program starts with `starts = 1`. Each start in trial
   adds one. After `kTrialStarts` (3) starts without `confirm()`, the
   bootloader writes the program of slot `previous` back
   (**rolling_back**), and the result is `rolled_back`. A program written
   through a debug probe while another is on trial ends the trial: the
   internal flash no longer holds the image of slot `current`, so the
   bootloader leaves the new program alone and starts it as it is.

A power cut anywhere leaves the record at the step before, and the next
start does that step again. The program in use is only touched once a
checked copy of it lies in a slot. The PC tests cut the power at every
write and erase of an install, a rollback and an upload, then start again
(`tests/brick/brick_update_tests.cpp`).

The bootloader starts a program on trial with the independent watchdog, so
a program that hangs is restarted and its start counted. The watchdog cannot
be stopped once started. The program feeds it in its loop for as long as it
runs, also after `confirm()`. A start outside trial gets no watchdog.

## The program's side

```cpp
brick::core::storage::NorFlashStorage  record_area(nor, kRecordBase, kRecordBytes, sector_buffer);
brick::core::update::UpdateRecordStore records(record_area, 0, 4096);
brick::core::update::NorFirmwareUpdate update(nor, records, layout, buffer, sizeof(buffer),
                                              brick_firmware_description, restart, nullptr);
(void)update.load();
// begin(size), write(...) as the bytes come, finish(): the image is checked,
// its header written last, the record set to pending; then restart().
// In the loop: feed_watchdog(); after a while running well, if update.trial(): confirm().
```

`begin()` refuses (`busy`) while a program is on trial or an install is
under way. A new upload replaces an image that is still pending. The slot
written is the one the running program did not come from.

## A bootloader on the STM32H7

```cpp
HAL_Init();
configure_system_clock(clock);
// the NOR flash on its SPI bus, Stm32InternalFlash, the record as above
FirmwareInstaller installer(nor, flash, records, layout, buffer, sizeof(buffer), logger);
const FirmwareInstaller::Start start = installer.run();
if (!program_present(kProgramStart)) { /* stay: nothing to start */ }
if (start == FirmwareInstaller::Start::trial)
    (void)start_watchdog(kMaxWatchdogMs);
rtt.end();  // the program's RTT control block is the one the probe should find
start_program(kProgramStart);
```

`start_program()` leaves the device as after a reset. It turns the caches
and the MPU off, puts the clocks back on the internal oscillator, resets
the peripherals, turns every interrupt off and clears it. Then it moves the
vector table and takes the program's stack. The program is linked behind
the bootloader. Its `SystemInit()` must not set `VTOR` back to 0x08000000:
the CMSIS one does not, unless `USER_VECT_TAB_ADDRESS` is defined.

`Stm32InternalFlash` writes 32-byte flash words, erases 128 KB sectors in
both banks, and invalidates the data cache over what it wrote. Code that
runs from the bank being written stalls until each operation ends. The
bootloader runs from bank 1's first sector, which it never writes.

## An example: the ST-1656

The ST-1656 panel (STM32H743, 1 MB flash, an 8 MB SPI NOR flash) lays its
memory out so:

| Where | Bytes | What |
|---|---|---|
| 0x08000000 | 128 KB | the bootloader |
| 0x08020000 | 384 KB | the program's code and vector table |
| 0x08100000 | 512 KB | the program's constants (`.rodata`, the second bank) |
| NOR 0x400000 | 1 MB | slot 0 |
| NOR 0x500000 | 1 MB | slot 1 |
| NOR 0x600000 | 8 KB | the update record |

Its tile panel takes images in its editor (`POST /api/firmware`). The
bootloader, the linker scripts and the tools that upload through the debug
probe or over Wi-Fi are in the private test applications.
