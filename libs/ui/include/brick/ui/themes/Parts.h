#pragma once

#include <cstdint>

#include "brick/ui/Color.h"
#include "brick/ui/Surface.h"
#include "brick/ui/Theme.h"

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

/// A radius of the theme (own, where its tiles have tile) with the tiles'
/// radius from options: the others in step with it, a pill stays a pill.
constexpr std::uint8_t radius(const ThemeOptions& options, std::uint8_t own, std::uint8_t tile)
{
    if (options.radius < 0 || own == kPill)
        return own;
    const std::uint32_t wanted =
        static_cast<std::uint32_t>(options.radius > kMaxThemeRadius ? kMaxThemeRadius : options.radius);
    if (tile == 0)
        return static_cast<std::uint8_t>(wanted);
    return static_cast<std::uint8_t>((own * wanted + tile / 2U) / tile);
}

/// An opacity of the theme (own) with the translucency from options: 0 %
/// gives full, 100 % nothing.
constexpr Alpha opacity(const ThemeOptions& options, Alpha own, Alpha full)
{
    if (options.translucency < 0)
        return own;
    const std::uint32_t percent = static_cast<std::uint32_t>(options.translucency > 100 ? 100 : options.translucency);
    return static_cast<Alpha>((full * (100U - percent) + 50U) / 100U);
}

/// The theme's accent (own) or the one from options.
constexpr Color accent(const ThemeOptions& options, Color own)
{
    return options.has_accent ? options.accent : own;
}

/// How bright a colour looks, 0 to 255.
constexpr std::uint32_t luma(Color color)
{
    return (299U * red8(color) + 587U * green8(color) + 114U * blue8(color)) / 1000U;
}

/// Light enough for dark text on it.
constexpr bool is_light(Color color)
{
    return luma(color) >= 140U;
}

/// A colour moved by amount away from its own lightness: lighter from a dark
/// one, darker from a light one (what is raised, pressed or drawn on it).
constexpr Color stepped(Color color, Alpha amount)
{
    return mix(color, is_light(color) ? kBlack : kWhite, amount);
}

/// Text and icons on accent: a deep shade of it on a light accent, white on
/// a dark one.
constexpr Color on_accent(Color accent)
{
    return is_light(accent) ? mix(accent, kBlack, 215) : kWhite;
}

/// The theme's colour for text on its accent (own) or one for the accent
/// from options.
constexpr Color on_accent(const ThemeOptions& options, Color own)
{
    return options.has_accent ? on_accent(options.accent) : own;
}

/// A neutral colour of the theme (own) tinted towards the accent from
/// options by amount; own when the accent is the theme's.
constexpr Color tinted(const ThemeOptions& options, Color own, Color neutral, Alpha amount)
{
    return options.has_accent ? mix(neutral, options.accent, amount) : own;
}

/// The text on background: the person's (options), the theme's light text
/// (own) on a dark background, a deep shade of the background on a light one.
constexpr Color text_on(const ThemeOptions& options, Color background, Color own)
{
    if (options.has_text)
        return options.text;
    return is_light(background) ? mix(background, kBlack, 225) : own;
}

/// The secondary text: the text a third of the way to the background.
constexpr Color muted_on(Color text, Color background)
{
    return mix(text, background, 90);
}

}  // namespace brick::ui::themes::parts
