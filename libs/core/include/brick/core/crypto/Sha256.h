#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace brick::core::crypto
{

/// SHA-256 (FIPS 180-4) of bytes given in pieces of any size. Nothing is
/// allocated; the state is 108 bytes.
class Sha256 final
{
public:
    static constexpr std::size_t kDigestBytes = 32;
    using Digest                              = std::array<std::uint8_t, kDigestBytes>;

    Sha256() { reset(); }

    /// Starts over: no bytes taken yet.
    void reset();
    void add(const void* data, std::size_t size);
    /// The digest of every byte taken since the start; then starts over.
    Digest finish();

private:
    static constexpr std::size_t kBlockBytes = 64;

    void block_(const std::uint8_t* block);

    std::uint32_t                         state_[8] = {};
    std::array<std::uint8_t, kBlockBytes> buffer_{};
    std::uint64_t                         length_ = 0;  ///< bytes taken
    std::size_t                           used_   = 0;  ///< bytes in buffer_
};

}  // namespace brick::core::crypto
