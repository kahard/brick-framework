#pragma once

#include <cstdint>

namespace brick::ui
{

/// A colour as RGB565 frame buffers hold it: red in the top 5 bits, green in
/// the middle 6, blue in the low 5.
using Color = std::uint16_t;

/// Opacity from 0 (nothing) to 255 (opaque).
using Alpha = std::uint8_t;

inline constexpr Alpha kOpaque = 255;

/// The nearest RGB565 colour to 8-bit red, green and blue.
constexpr Color rgb(std::uint8_t red, std::uint8_t green, std::uint8_t blue)
{
    const std::uint32_t r = (static_cast<std::uint32_t>(red) * 31U + 127U) / 255U;
    const std::uint32_t g = (static_cast<std::uint32_t>(green) * 63U + 127U) / 255U;
    const std::uint32_t b = (static_cast<std::uint32_t>(blue) * 31U + 127U) / 255U;
    return static_cast<Color>((r << 11U) | (g << 5U) | b);
}

/// rgb() of 0xRRGGBB, as colours are written in design tools.
constexpr Color hex(std::uint32_t rrggbb)
{
    return rgb(static_cast<std::uint8_t>(rrggbb >> 16U), static_cast<std::uint8_t>(rrggbb >> 8U),
               static_cast<std::uint8_t>(rrggbb));
}

constexpr std::uint8_t red8(Color color)
{
    const std::uint32_t value = (color >> 11U) & 0x1FU;
    return static_cast<std::uint8_t>((value << 3U) | (value >> 2U));
}

constexpr std::uint8_t green8(Color color)
{
    const std::uint32_t value = (color >> 5U) & 0x3FU;
    return static_cast<std::uint8_t>((value << 2U) | (value >> 4U));
}

constexpr std::uint8_t blue8(Color color)
{
    const std::uint32_t value = color & 0x1FU;
    return static_cast<std::uint8_t>((value << 3U) | (value >> 2U));
}

/// a * b / 255, rounded: two opacities applied one over the other.
constexpr Alpha multiply(Alpha a, Alpha b)
{
    const std::uint32_t product = static_cast<std::uint32_t>(a) * b + 128U;
    return static_cast<Alpha>((product + (product >> 8U)) >> 8U);
}

namespace detail
{
    constexpr std::uint8_t mix_channel(std::uint8_t from, std::uint8_t to, std::uint32_t amount)
    {
        return static_cast<std::uint8_t>(
            (static_cast<std::uint32_t>(from) * (255U - amount) + static_cast<std::uint32_t>(to) * amount + 127U)
            / 255U);
    }
    // The three channels spread over a 32-bit word with room above each of
    // them, so that one multiplication blends all three: green in bits
    // 21..26, red in 11..15, blue in 0..4.
    inline constexpr std::uint32_t kSpreadMask = 0x07E0F81FU;

    constexpr std::uint32_t spread(Color color)
    {
        return (static_cast<std::uint32_t>(color) | (static_cast<std::uint32_t>(color) << 16U)) & kSpreadMask;
    }

    constexpr Color pack(std::uint32_t spread_color)
    {
        return static_cast<Color>(spread_color | (spread_color >> 16U));
    }
}  // namespace detail

/// The colour a fraction (0..255) of the way from `from` to `to`, channel by
/// channel at 8 bits. For colours computed once (a row of a gradient), not
/// for every pixel.
constexpr Color mix(Color from, Color to, Alpha amount)
{
    return rgb(detail::mix_channel(red8(from), red8(to), amount), detail::mix_channel(green8(from), green8(to), amount),
               detail::mix_channel(blue8(from), blue8(to), amount));
}

/// over drawn on under with an opacity of alpha32 / 32 (0..32). The 5 bits of
/// opacity are what one multiplication of the spread channels allows; drawing
/// code converts a 0..255 opacity with to_alpha32().
constexpr Color blend32(Color under, Color over, std::uint32_t alpha32)
{
    const std::uint32_t below = detail::spread(under);
    const std::uint32_t above = detail::spread(over);
    return detail::pack((below + (((above - below) * alpha32) >> 5U)) & detail::kSpreadMask);
}

constexpr std::uint32_t to_alpha32(Alpha alpha)
{
    return (static_cast<std::uint32_t>(alpha) + 4U) >> 3U;
}

constexpr Color blend(Color under, Color over, Alpha alpha)
{
    return blend32(under, over, to_alpha32(alpha));
}

/// color with its brightness scaled by keep32 / 32 (0..32): darkening
/// towards black, as a scrim over a picture does.
constexpr Color darken32(Color color, std::uint32_t keep32)
{
    return detail::pack(((detail::spread(color) * keep32) >> 5U) & detail::kSpreadMask);
}

}  // namespace brick::ui
