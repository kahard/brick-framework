#pragma once

#include "brick/ui/Theme.h"
#include "brick/ui/themes/Parts.h"

namespace brick::ui::themes
{

/// The default look: opaque tonal surfaces in a few shades of blue-grey,
/// pills, a light blue accent. Nothing is translucent, so a moved widget
/// costs only its own pixels and the look is the same on any panel. Set in
/// Plus Jakarta Sans in the mock-ups. With options: the accent (the
/// surfaces take shades of it), the tiles' radius (16) and how much of what
/// is under a tile shows through it (nothing).
constexpr Theme tonal(const ThemeFonts& fonts, const ThemeOptions& options = {})
{
    using parts::accented;
    using parts::filled;
    using parts::outlined;
    using parts::radius;
    using parts::rounded;
    using parts::stepped;
    using parts::tinted;

    Theme theme{};
    theme.fonts = fonts;

    constexpr std::uint8_t kTile       = 16;
    const std::uint8_t     tile_radius = radius(options, kTile, kTile);
    const Alpha            solid       = parts::opacity(options, kOpaque, kOpaque);  // a tile's and a card's

    Palette& colors  = theme.palette;
    colors.page      = tinted(options, hex(0x12161E), hex(0x131416), 12);
    colors.surface   = tinted(options, hex(0x1B202B), hex(0x1C1D21), 16);
    colors.raised    = tinted(options, hex(0x2A3142), hex(0x2A2C32), 28);
    colors.selected  = tinted(options, hex(0x34405A), hex(0x30333A), 56);
    colors.text      = tinted(options, hex(0xE6E9F0), hex(0xE8E9EC), 10);
    colors.muted     = tinted(options, hex(0xB3BBCB), hex(0xB6B9C0), 28);
    colors.accent    = parts::accent(options, hex(0xA8C7FA));
    colors.on_accent = parts::on_accent(options, hex(0x0A2A57));
    colors.line      = tinted(options, hex(0x2C3343), hex(0x2C2E34), 18);
    colors.track     = colors.line;
    colors.live      = hex(0xFFB4AB);
    Color outline    = tinted(options, hex(0x8A93A6), hex(0x8D9099), 36);
    Color icon_box   = tinted(options, hex(0x232937), hex(0x232529), 18);

    // The person's page, tiles or text: the steps between them made anew.
    if (options.has_page || options.has_surface)
    {
        colors.page     = options.has_page ? options.page : colors.page;
        colors.surface  = options.has_surface ? options.surface : stepped(colors.page, 16);
        colors.raised   = stepped(colors.surface, 16);
        colors.selected = stepped(colors.surface, 26);
        colors.line     = stepped(colors.surface, 16);
        colors.track    = colors.line;
        icon_box        = stepped(colors.surface, 6);
    }
    if (options.has_page || options.has_surface || options.has_text)
    {
        colors.text  = parts::text_on(options, colors.surface, colors.text);
        colors.muted = parts::muted_on(colors.text, colors.surface);
        outline      = mix(colors.surface, colors.text, 110);
    }

    theme.page  = filled(colors.page);
    theme.bar   = filled(colors.surface);
    theme.sheet = rounded(filled(colors.surface), radius(options, 28, kTile), kTopCorners);
    theme.card  = filled(colors.surface, radius(options, 24, kTile), solid);
    theme.popup = outlined(filled(colors.surface, radius(options, 18, kTile)), colors.line);
    theme.badge = filled(colors.raised, radius(options, 8, kTile));

    ButtonStyle& icon     = theme.icon_button;
    icon.pressed          = filled(colors.raised, kPill);
    icon.selected         = filled(colors.selected, kPill);
    icon.content          = colors.text;
    icon.content_pressed  = colors.text;
    icon.content_selected = colors.accent;
    icon.press_inset      = 2;

    ButtonStyle& primary     = theme.primary_button;
    primary.width            = 64;
    primary.height           = 48;
    primary.normal           = filled(colors.accent, tile_radius);
    primary.pressed          = filled(mix(colors.accent, colors.on_accent, 40), tile_radius);
    primary.selected         = primary.normal;
    primary.content          = colors.on_accent;
    primary.content_pressed  = colors.on_accent;
    primary.content_selected = colors.on_accent;
    primary.press_inset      = 2;

    ButtonStyle& tonal_button     = theme.tonal_button;
    tonal_button.width            = 120;
    tonal_button.height           = 40;
    tonal_button.normal           = filled(colors.raised, kPill);
    tonal_button.pressed          = filled(colors.selected, kPill);
    tonal_button.selected         = filled(colors.accent, kPill);
    tonal_button.content          = colors.text;
    tonal_button.content_pressed  = colors.text;
    tonal_button.content_selected = colors.on_accent;

    // A tile: raised when pressed, outlined in its accent when selected.
    TileStyle& tile      = theme.tile;
    tile.normal          = filled(colors.surface, tile_radius, solid);
    tile.pressed         = filled(colors.raised, tile_radius, solid);
    tile.selected        = accented(outlined(filled(colors.surface, tile_radius, solid), 0, kOpaque, 2), kAccentStroke);
    tile.content         = Ink::text;
    tile.content_pressed = Ink::text;
    tile.content_selected = Ink::accent;

    SliderStyle& slider = theme.slider;
    slider.track        = 12;
    slider.track_radius = 6;
    slider.track_color  = colors.track;
    slider.fill         = Ink::accent;
    slider.knob         = KnobShape::bar;
    slider.knob_width   = 4;
    slider.knob_height  = 28;
    slider.knob_radius  = 2;
    slider.knob_color   = Ink::accent;
    slider.pressed_grow = 2;

    SwitchStyle& toggle   = theme.toggle;
    toggle.width          = 52;
    toggle.height         = 32;
    toggle.off            = outlined(filled(colors.track, kPill), outline, kOpaque, 2);
    toggle.on             = filled(colors.accent, kPill);
    toggle.knob_off       = 16;
    toggle.knob_on        = 22;
    toggle.knob_off_color = outline;
    toggle.knob_on_color  = colors.on_accent;

    SegmentedStyle& choices = theme.segmented;
    choices.frame           = filled(colors.page, radius(options, 20, kTile));  // darker than the card it sits on
    choices.indicator       = filled(colors.selected, tile_radius);
    choices.text            = colors.muted;
    choices.text_selected   = colors.accent;

    ListStyle& list     = theme.list;
    list.row_pressed    = filled(colors.raised, radius(options, 22, kTile));
    list.row_selected   = filled(colors.selected, radius(options, 22, kTile));
    list.icon_surface   = filled(icon_box, kPill);
    list.icon           = colors.accent;
    list.title          = colors.text;
    list.title_selected = colors.text;
    list.detail         = colors.muted;
    list.mark           = colors.accent;

    theme.shades = false;
    return theme;
}

}  // namespace brick::ui::themes
