#pragma once

#include <cstdint>

#include "brick/ui/Canvas.h"
#include "brick/ui/Color.h"
#include "brick/ui/Geometry.h"

namespace brick::ui
{

/// A radius of half the shorter side: a pill, or a disc on a square.
inline constexpr std::uint8_t kPill = 255;

/// Bits of Surface::corners.
inline constexpr std::uint8_t kTopLeft     = 1U;
inline constexpr std::uint8_t kTopRight    = 2U;
inline constexpr std::uint8_t kBottomRight = 4U;
inline constexpr std::uint8_t kBottomLeft  = 8U;
inline constexpr std::uint8_t kAllCorners  = 15U;
inline constexpr std::uint8_t kTopCorners  = kTopLeft | kTopRight;

/// Bits of Surface::edges.
inline constexpr std::uint8_t kTopEdge    = 1U;
inline constexpr std::uint8_t kRightEdge  = 2U;
inline constexpr std::uint8_t kBottomEdge = 4U;
inline constexpr std::uint8_t kLeftEdge   = 8U;
inline constexpr std::uint8_t kAllEdges   = 15U;

/// Bits of Surface::accent: parts drawn in the accent of the widget (its
/// own, a parent's or the palette's) instead of their colour.
inline constexpr std::uint8_t kAccentFill   = 1U;
inline constexpr std::uint8_t kAccentStroke = 2U;
inline constexpr std::uint8_t kAccentShadow = 4U;

/// How a theme draws what lies behind content: the fill, the outline and the
/// shadow of a rounded rectangle. A part with alpha 0 is not drawn.
struct Surface
{
    Color        fill         = 0;
    Alpha        fill_alpha   = 0;
    Color        stroke       = 0;
    Alpha        stroke_alpha = 0;
    std::uint8_t stroke_width = 1;
    std::uint8_t radius       = 0;            ///< kPill: half the shorter side
    std::uint8_t corners      = kAllCorners;  ///< the round ones
    std::uint8_t edges        = kAllEdges;    ///< with the outline, when the corners are square
    Color        shadow       = 0;
    Alpha        shadow_alpha = 0;
    std::uint8_t shadow_blur  = 0;
    std::int8_t  shadow_y     = 0;
    std::uint8_t accent       = 0;  ///< kAccent* bits

    constexpr bool visible() const { return fill_alpha != 0 || stroke_alpha != 0 || shadow_alpha != 0; }

    /// Covers its whole rectangle with opaque pixels.
    constexpr bool opaque() const { return fill_alpha == kOpaque && (radius == 0 || corners == 0); }
};

/// The radii surface has on area.
Radii surface_radii(const Surface& surface, Rect area);

/// What drawing surface on area touches: area with its shadow.
Rect surface_reach(const Surface& surface, Rect area);

/// Draws surface on area; opacity scales all of it; accent: the colour of
/// the parts Surface::accent names.
void draw_surface(Canvas& canvas, const Surface& surface, Rect area, Alpha opacity = kOpaque, Color accent = 0);

}  // namespace brick::ui
