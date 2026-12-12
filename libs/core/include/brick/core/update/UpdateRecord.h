#pragma once

#include <cstddef>
#include <cstdint>

#include "brick/Status.h"
#include "brick/core/storage/DocumentStore.h"
#include "brick/interfaces/storage/IByteStorage.h"

namespace brick::core::update
{

/// Where an update of a device with a bootloader stands.
enum class UpdateState : std::uint8_t
{
    idle,          ///< nothing to do
    pending,       ///< a checked image waits in slot next for the bootloader
    installing,    ///< the bootloader writes the image of slot next
    trial,         ///< the new program runs and has not said it works yet
    rolling_back,  ///< the bootloader writes the program of slot previous again
};

/// What the last update came to.
enum class UpdateResult : std::uint8_t
{
    none,
    installed,    ///< the new program said it works
    rejected,     ///< the image was damaged or not for this device: nothing changed
    rolled_back,  ///< the new program did not say it works: the one before is back
    failed,       ///< the flash could not be written
};

/// What the bootloader and the program keep about updates: a few bytes in
/// storage, written twice (see DocumentStore) so that a power cut never
/// loses them.
struct UpdateRecord final
{
    static constexpr std::uint8_t kNoSlot = 0xFF;

    UpdateState  state  = UpdateState::idle;
    std::uint8_t starts = 0;  ///< trial: starts of the new program so far
    /// The slot whose image the program in use came from; kNoSlot when it
    /// came some other way (a debug probe).
    std::uint8_t current = kNoSlot;
    std::uint8_t next    = kNoSlot;  ///< the slot of the image to install
    /// The slot of the program to go back to while a new one is on trial.
    std::uint8_t previous = kNoSlot;
    UpdateResult result   = UpdateResult::none;
};

/// The record in byte storage (EEPROM, NOR flash through NorFlashStorage).
class UpdateRecordStore final
{
public:
    /// At address of storage; alignment: its erase sector (1 for EEPROM).
    UpdateRecordStore(interfaces::storage::IByteStorage& storage, std::uint32_t address, std::size_t alignment);

    /// The stored record; a fresh one (idle, no slots) when none was written
    /// or it makes no sense. An error only when the storage cannot be read.
    Status load(UpdateRecord& record);
    Status save(const UpdateRecord& record);
    /// Bytes from address the record's two copies take.
    std::size_t footprint() const { return store_.footprint(); }

private:
    static constexpr std::size_t kBytes = 8;

    storage::DocumentStore store_;
};

}  // namespace brick::core::update
