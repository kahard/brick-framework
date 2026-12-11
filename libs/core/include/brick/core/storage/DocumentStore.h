#pragma once

#include <cstddef>
#include <cstdint>

#include "brick/Status.h"
#include "brick/interfaces/storage/IByteStorage.h"

namespace brick::core::storage
{

/// One document (a JSON file, settings: up to capacity bytes) kept in byte
/// storage (EEPROM, a flash partition, a file) across restarts. It lies there
/// twice, each copy behind a header with a sequence number, its size and an
/// FNV-1a check of both and of the bytes. write() puts the new document over
/// the copy not read last and its header after it, so a power cut while
/// writing leaves the other copy whole: read() takes the newer copy whose
/// check holds.
///
///   address                         address + footprint() / 2
///   | header | document | (padding) | header | document | (padding) |
///
/// On flash, whose storage rewrites whole erase sectors, align the copies to
/// the sector size so they never share one. Nothing is allocated; read()
/// reads in pieces, so a slow bus never moves the whole document at once.
class DocumentStore final
{
public:
    static constexpr std::size_t kHeaderBytes = 16;

    /// The copies start at address and at the first multiple of alignment
    /// (counted from address) after the first copy's end.
    DocumentStore(interfaces::storage::IByteStorage& storage, std::uint32_t address, std::size_t capacity,
                  std::size_t alignment = 1);

    std::size_t capacity() const { return capacity_; }
    /// Bytes from address the two copies take: where the next record may lie.
    std::size_t footprint() const { return 2 * stride_; }

    /// The newer whole copy into data (room bytes there), its length into
    /// size. Status::not_found when there is none (never written, erased, or
    /// both copies damaged); Status::no_memory when it is longer than room.
    Status read(void* data, std::size_t room, std::size_t& size);
    /// size bytes of data as the new document. Status::invalid_argument when
    /// longer than capacity().
    Status write(const void* data, std::size_t size);
    /// Both copies forgotten: read() then says Status::not_found.
    Status erase();

private:
    struct Header
    {
        std::uint32_t magic    = 0;
        std::uint32_t sequence = 0;
        std::uint32_t size     = 0;
        std::uint32_t check    = 0;
    };
    static_assert(sizeof(Header) == kHeaderBytes, "the header is stored as it lies in memory");

    std::uint32_t at_(std::size_t copy) const { return address_ + static_cast<std::uint32_t>(copy * stride_); }
    /// Both headers; valid[i]: copy i's header can be a document's (its data
    /// is checked only when read).
    Status headers_(Header (&headers)[2], bool (&valid)[2]);

    interfaces::storage::IByteStorage& storage_;
    std::uint32_t                      address_;
    std::size_t                        capacity_;
    std::size_t                        stride_;
    std::size_t                        current_ = 0;  ///< the copy read whole or written last
    bool                               known_   = false;
};

}  // namespace brick::core::storage
