#pragma once

#include <cstdint>

#include "brick/ui/Color.h"
#include "brick/ui/Surface.h"

/// Short forms for building the surfaces of a theme.
namespace brick::ui::themes::parts
{

inline constexpr Color kWhite = 0xFFFF;
inline constexpr Color kBlack = 0x0000;

constexpr Surface filled(Color color, std::uint8_t radius = 0, Alpha alpha = kOpaque)
{
    Surface surface{};
    surface.fill       = color;
    surface.fill_alpha = alpha;
    surface.radius     = radius;
    return surface;
}

constexpr Surface outlined(Surface surface, Color stroke, Alpha alpha = kOpaque, std::uint8_t width = 1)
{
    surface.stroke       = stroke;
    surface.stroke_alpha = alpha;
    surface.stroke_width = width;
    return surface;
}

constexpr Surface rounded(Surface surface, std::uint8_t radius, std::uint8_t corners = kAllCorners)
{
    surface.radius  = radius;
    surface.corners = corners;
    return surface;
}

/// The parts (kAccentFill, kAccentStroke, kAccentShadow) drawn in the
/// widget's accent instead of their colour.
constexpr Surface accented(Surface surface, std::uint8_t parts)
{
    surface.accent = parts;
    return surface;
}

constexpr Surface lined(Color stroke, std::uint8_t edges, std::uint8_t width = 1)
{
    Surface surface{};
    surface.stroke       = stroke;
    surface.stroke_alpha = kOpaque;
    surface.stroke_width = width;
    surface.edges        = edges;
    return surface;
}

}  // namespace brick::ui::themes::parts
