#pragma once

#include <cstddef>
#include <cstdint>

#include "brick/Status.h"
#include "brick/interfaces/storage/IByteStorage.h"
#include "brick/interfaces/storage/INorFlash.h"

namespace brick::core::storage
{

/// A region of a NOR flash chip as bytes written anywhere (IByteStorage).
/// A write goes sector by sector (INorFlash::kSectorBytes): a sector it
/// covers whole is erased and programmed; one it covers in part is read
/// first and left alone when nothing changes, programmed in place when only
/// bits are cleared, otherwise merged, erased and programmed again. Nothing
/// is allocated: the sector's copy goes to a buffer the caller gives (from
/// IMemoryProvider or a static, never the stack).
class NorFlashStorage final : public interfaces::storage::IByteStorage
{
public:
    static constexpr std::size_t kSectorBytes = interfaces::storage::INorFlash::kSectorBytes;

    /// The region [base, base + size) of flash, both multiples of
    /// kSectorBytes; sector: kSectorBytes of room.
    NorFlashStorage(interfaces::storage::INorFlash& flash, std::uint32_t base, std::uint32_t size,
                    std::uint8_t* sector);

    std::uint32_t size() const { return size_; }

    /// Status::invalid_argument outside the region (or a region not on
    /// sector bounds, or no buffer).
    Status read(std::uint32_t address, void* data, std::size_t size) override;
    Status write(std::uint32_t address, const void* data, std::size_t size) override;

private:
    bool fits_(std::uint32_t address, std::size_t size) const;
    /// count bytes of data at offset within the sector starting at start.
    Status write_sector_(std::uint32_t start, std::size_t offset, const std::uint8_t* data, std::size_t count);

    interfaces::storage::INorFlash& flash_;
    std::uint32_t                   base_;
    std::uint32_t                   size_;
    std::uint8_t*                   sector_;
};

}  // namespace brick::core::storage
