#pragma once

#include <cstddef>
#include <cstdint>

#include "brick/Status.h"
#include "brick/core/crypto/Sha256.h"
#include "brick/core/update/FirmwareImage.h"
#include "brick/core/update/UpdateRecord.h"
#include "brick/interfaces/storage/INorFlash.h"
#include "brick/interfaces/system/IFirmwareUpdate.h"

namespace brick::core::update
{

/// The program's part of an update on a device with a bootloader
/// (FirmwareInstaller): a program image (FirmwareImageHeader) taken piece
/// by piece into the NOR flash slot the program in use did not come from.
/// finish() checks its digest, reads it back and checks it again, then
/// marks it pending in the record; the bootloader writes it at the next
/// restart. Until then nothing of the program in use changes.
///
/// A new program runs on trial: once it works (its screen and network are
/// up), it calls confirm(), else the bootloader brings the one before back.
/// Nothing is allocated; buffer (a few KB) carries the read-back.
class NorFirmwareUpdate final : public interfaces::system::IFirmwareUpdate
{
public:
    /// Restarts the device (does not return there).
    using RestartFunction = void (*)(void* context);

    /// description: what names this program (as the image tool puts it in
    /// the header, e.g. version and build time).
    NorFirmwareUpdate(interfaces::storage::INorFlash& images, UpdateRecordStore& records, const FirmwareLayout& layout,
                      std::uint8_t* buffer, std::size_t buffer_bytes, const char* description, RestartFunction restart,
                      void* context);

    /// Reads the record: once at start, before trial() and result().
    Status load();
    /// Whether this program is new and has not confirmed yet.
    bool trial() const { return record_.state == UpdateState::trial; }
    /// The program works: the update is done (result installed).
    Status confirm();
    /// What the last update came to (none, installed, rejected, ...).
    UpdateResult result() const { return record_.result; }

    // IFirmwareUpdate
    Status      begin(std::uint32_t size) override;
    Status      write(const std::uint8_t* data, std::size_t size, std::size_t& written) override;
    Status      finish() override;
    void        abort() override;
    Status      restart() override;
    const char* description() const override { return description_; }

private:
    enum class Phase : std::uint8_t
    {
        idle,
        header,   ///< the header's bytes come in
        payload,  ///< the payload's bytes come in, into the slot
        ready,    ///< checked and pending: restart() hands it to the bootloader
    };

    /// The header's bytes are all there: is it an image for this device?
    Status take_header_();
    Status take_payload_(const std::uint8_t* data, std::size_t size);

    interfaces::storage::INorFlash& images_;
    UpdateRecordStore&              records_;
    const FirmwareLayout&           layout_;
    std::uint8_t*                   buffer_;
    std::size_t                     buffer_bytes_;
    const char*                     description_;
    RestartFunction                 restart_;
    void*                           context_;

    UpdateRecord        record_;
    FirmwareImageHeader header_;
    crypto::Sha256      hash_;
    Phase               phase_                             = Phase::idle;
    std::uint8_t        slot_                              = 0;
    std::uint32_t       size_                              = 0;  ///< the whole image's bytes
    std::uint32_t       taken_                             = 0;  ///< of them so far
    std::uint32_t       erased_                            = 0;  ///< the slot's bytes erased so far, from its start
    std::uint8_t        head_[FirmwareImageHeader::kBytes] = {};
};

}  // namespace brick::core::update
