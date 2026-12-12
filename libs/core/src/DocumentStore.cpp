#include "brick/core/storage/DocumentStore.h"

namespace brick::core::storage
{

namespace
{
    constexpr std::uint32_t kMagic     = 0x31434442U;  // "BDC1"
    constexpr std::uint32_t kFnvStart  = 2166136261U;
    constexpr std::uint32_t kFnvPrime  = 16777619U;
    constexpr std::size_t   kReadPiece = 512;  ///< bytes per read(): one bus transfer stays short

    std::uint32_t fnv(std::uint32_t hash, const void* data, std::size_t size)
    {
        const auto* bytes = static_cast<const std::uint8_t*>(data);
        for (std::size_t index = 0; index < size; ++index)
            hash = (hash ^ bytes[index]) * kFnvPrime;
        return hash;
    }

    /// The check of a copy: its sequence, its size, its bytes.
    std::uint32_t check_of(std::uint32_t sequence, std::uint32_t size, const void* data)
    {
        std::uint32_t hash = fnv(kFnvStart, &sequence, sizeof(sequence));
        hash               = fnv(hash, &size, sizeof(size));
        return fnv(hash, data, size);
    }

    /// a was written after b; sequence numbers wrap, so by subtraction.
    bool newer(std::uint32_t a, std::uint32_t b)
    {
        return static_cast<std::int32_t>(a - b) > 0;
    }

    std::size_t round_up(std::size_t value, std::size_t alignment)
    {
        return (value + alignment - 1) / alignment * alignment;
    }
}  // namespace

DocumentStore::DocumentStore(interfaces::storage::IByteStorage& storage, std::uint32_t address, std::size_t capacity,
                             std::size_t alignment)
    : storage_(storage), address_(address), capacity_(capacity),
      stride_(round_up(kHeaderBytes + capacity, alignment == 0 ? 1 : alignment))
{
}

Status DocumentStore::headers_(Header (&headers)[2], bool (&valid)[2])
{
    for (std::size_t copy = 0; copy < 2; ++copy)
    {
        if (const Status status = storage_.read(at_(copy), &headers[copy], sizeof(Header)); !is_ok(status))
            return status;
        valid[copy] = headers[copy].magic == kMagic && headers[copy].size <= capacity_;
    }
    return Status::ok;
}

Status DocumentStore::read(void* data, std::size_t room, std::size_t& size)
{
    size = 0;
    if (data == nullptr)
        return Status::invalid_argument;
    Header headers[2];
    bool   valid[2] = { false, false };
    if (const Status status = headers_(headers, valid); !is_ok(status))
        return status;
    // The newer copy first; the older one when the newer is damaged.
    const std::size_t first = valid[1] && (!valid[0] || newer(headers[1].sequence, headers[0].sequence)) ? 1 : 0;
    for (std::size_t attempt = 0; attempt < 2; ++attempt)
    {
        const std::size_t copy = attempt == 0 ? first : 1 - first;
        if (!valid[copy])
            continue;
        const std::size_t length = headers[copy].size;
        if (length > room)
            return Status::no_memory;
        auto* bytes = static_cast<std::uint8_t*>(data);
        for (std::size_t done = 0; done < length; done += kReadPiece)
        {
            const std::size_t piece = length - done < kReadPiece ? length - done : kReadPiece;
            if (const Status status =
                    storage_.read(at_(copy) + static_cast<std::uint32_t>(kHeaderBytes + done), bytes + done, piece);
                !is_ok(status))
                return status;
        }
        if (check_of(headers[copy].sequence, headers[copy].size, data) == headers[copy].check)
        {
            size     = length;
            current_ = copy;
            known_   = true;
            return Status::ok;
        }
    }
    return Status::not_found;
}

Status DocumentStore::write(const void* data, std::size_t size)
{
    if (size > capacity_ || (data == nullptr && size > 0))
        return Status::invalid_argument;
    Header headers[2];
    bool   valid[2] = { false, false };
    if (const Status status = headers_(headers, valid); !is_ok(status))
        return status;
    // Not over the copy read or written last: it may be the only whole one.
    // Without one, over the older (or the never written) copy.
    std::size_t target = 0;
    if (known_)
        target = 1 - current_;
    else if (valid[0] && valid[1])
        target = newer(headers[0].sequence, headers[1].sequence) ? 1 : 0;
    else
        target = valid[0] ? 1 : 0;
    // After the newest header, damaged copies included.
    bool          any    = false;
    std::uint32_t newest = 0;
    for (std::size_t copy = 0; copy < 2; ++copy)
        if (valid[copy] && (!any || newer(headers[copy].sequence, newest)))
        {
            newest = headers[copy].sequence;
            any    = true;
        }
    const std::uint32_t sequence = any ? newest + 1 : 1;
    // Until the write is done the other copy is the one kept: a failed
    // write is repeated over the same copy.
    current_ = 1 - target;
    known_   = true;
    if (size > 0)
        if (const Status status = storage_.write(at_(target) + static_cast<std::uint32_t>(kHeaderBytes), data, size);
            !is_ok(status))
            return status;
    Header header;
    header.magic    = kMagic;
    header.sequence = sequence;
    header.size     = static_cast<std::uint32_t>(size);
    header.check    = check_of(sequence, header.size, data);
    if (const Status status = storage_.write(at_(target), &header, sizeof(header)); !is_ok(status))
        return status;
    current_ = target;
    return Status::ok;
}

Status DocumentStore::erase()
{
    known_ = false;
    const Header blank;
    for (std::size_t copy = 0; copy < 2; ++copy)
        if (const Status status = storage_.write(at_(copy), &blank, sizeof(blank)); !is_ok(status))
            return status;
    return Status::ok;
}

}  // namespace brick::core::storage
