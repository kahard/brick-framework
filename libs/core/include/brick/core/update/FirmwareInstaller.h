#pragma once

#include <cstddef>
#include <cstdint>

#include "brick/Status.h"
#include "brick/core/update/FirmwareImage.h"
#include "brick/core/update/UpdateRecord.h"
#include "brick/interfaces/logging/ILogger.h"
#include "brick/interfaces/storage/IInternalFlash.h"
#include "brick/interfaces/storage/INorFlash.h"

namespace brick::core::update
{

/// The bootloader's part of an update: run() at every start, before the
/// program, does what the record asks.
///
/// pending: the image of slot next is checked (rejected when damaged or not
/// for this device: nothing changes). Unless the program in use is the
/// image of slot current, it is copied into the other slot first, so there
/// is always a program to go back to. Then installing: every sector of the
/// program areas that holds data is erased, the image written and checked
/// in the internal flash, and the new program starts on trial. It has
/// kTrialStarts starts (a watchdog ends one that hangs) to say it works
/// (NorFirmwareUpdate::confirm()); after that the program before comes back
/// (rolling_back) and the record says rolled_back. A program written by
/// other means while one is on trial (a debug probe) ends the trial: it is
/// left alone and starts as it is.
///
/// A power cut anywhere leaves the record as it was before the step, so the
/// next start does the step again: the program in use is only touched once
/// a checked copy of it lies in a slot. Nothing is allocated; buffer (a few
/// KB, a multiple of the program unit) carries every copy.
class FirmwareInstaller final
{
public:
    static constexpr std::uint8_t kTrialStarts = 3;

    enum class Start : std::uint8_t
    {
        program,  ///< start the program as usual
        trial,    ///< start the new program with a watchdog: it is on trial
    };

    FirmwareInstaller(interfaces::storage::INorFlash& images, interfaces::storage::IInternalFlash& flash,
                      UpdateRecordStore& records, const FirmwareLayout& layout, std::uint8_t* buffer,
                      std::size_t buffer_bytes, interfaces::logging::ILogger& logger);

    /// Finishes whatever the record says, then tells how to start the
    /// program. Takes seconds when it writes the flash, a few milliseconds
    /// otherwise.
    Start run();

private:
    /// The image in slot: its header, every byte checked.
    Status check_slot_(std::uint8_t slot, FirmwareImageHeader& header);
    /// Whether the internal flash holds the image header describes.
    bool flash_holds_(const FirmwareImageHeader& header);
    /// Whether the program on trial was replaced by other means: the internal
    /// flash does not hold the image of slot current.
    bool replaced_(const UpdateRecord& record);
    bool blank_(std::uint32_t address, std::uint32_t size);
    /// The program in the internal flash, as it lies, into slot as an image.
    Status back_up_(std::uint8_t slot);
    /// The image of slot into the internal flash, checked there.
    Status install_(std::uint8_t slot);
    Start  take_pending_(UpdateRecord& record);
    Start  install_next_(UpdateRecord& record);
    Start  roll_back_(UpdateRecord& record);
    Status save_(const UpdateRecord& record);

    interfaces::storage::INorFlash&      images_;
    interfaces::storage::IInternalFlash& flash_;
    UpdateRecordStore&                   records_;
    const FirmwareLayout&                layout_;
    std::uint8_t*                        buffer_;
    std::size_t                          buffer_bytes_;  ///< a multiple of the program unit
    interfaces::logging::ILogger&        logger_;
};

}  // namespace brick::core::update
