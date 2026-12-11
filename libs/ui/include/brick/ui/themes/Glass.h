#pragma once

#include "brick/ui/Theme.h"
#include "brick/ui/themes/Parts.h"

namespace brick::ui::themes
{

/// Translucent dark surfaces with a hairline edge over the picture, a teal
/// accent, a floating bottom bar. Translucency costs a blend per pixel and
/// a moved widget repaints what is under it. Set in Inter in the mock-ups.
/// With options: the accent, the tiles' radius (18) and how much of the
/// picture shows through a tile (its white veil: 4.5 %, 25 % at none).
constexpr Theme glass(const ThemeFonts& fonts, const ThemeOptions& options = {})
{
    using parts::filled;
    using parts::kWhite;
    using parts::outlined;
    using parts::radius;

    Theme theme{};
    theme.fonts = fonts;

    constexpr Alpha        kSurface    = 168;  // rgba(12, 16, 22, .66)
    constexpr Alpha        kLine       = 26;   // white, .10
    constexpr Alpha        kCard       = 11;   // white, .045
    constexpr Alpha        kPressed    = 26;
    constexpr Alpha        kChosen     = 36;  // white, .14
    constexpr Alpha        kDense      = 64;  // a tile's veil with nothing showing through
    constexpr Alpha        kPress      = 35;  // a pressed tile's veil over its own
    constexpr std::uint8_t kTile       = 18;
    const Alpha            card        = parts::opacity(options, kCard, kDense);
    const Alpha            pressed     = static_cast<Alpha>(card + kPress > kOpaque ? kOpaque : card + kPress);
    const std::uint8_t     tile_radius = radius(options, kTile, kTile);

    Palette& colors  = theme.palette;
    colors.page      = hex(0x0B0F14);
    colors.surface   = hex(0x0C1016);
    colors.raised    = mix(colors.page, kWhite, kPressed);
    colors.selected  = mix(colors.page, kWhite, kChosen);
    colors.text      = hex(0xF2F5F7);
    colors.muted     = hex(0xA3ADB8);
    colors.accent    = parts::accent(options, hex(0x4FD1C5));
    colors.on_accent = parts::on_accent(options, hex(0x04211D));
    colors.line      = mix(colors.page, kWhite, kLine);
    colors.track     = mix(colors.page, kWhite, 56);
    colors.live      = hex(0xFF5A5F);

    const Surface glass_surface = outlined(filled(colors.surface, 0, kSurface), kWhite, kLine);

    theme.page  = filled(colors.page);
    theme.sheet = parts::rounded(glass_surface, radius(options, 22, kTile));
    theme.card  = outlined(filled(kWhite, tile_radius, card), kWhite, kLine);
    theme.popup = parts::rounded(glass_surface, tile_radius);
    theme.badge = parts::rounded(glass_surface, kPill);

    ButtonStyle& icon     = theme.icon_button;
    icon.pressed          = filled(kWhite, kPill, kPressed);
    icon.content          = colors.text;
    icon.content_pressed  = colors.text;
    icon.content_selected = colors.accent;
    icon.press_inset      = 2;

    ButtonStyle& primary     = theme.primary_button;
    primary.width            = 54;
    primary.height           = 54;
    primary.normal           = filled(colors.accent, kPill);
    primary.pressed          = filled(mix(colors.accent, colors.on_accent, 40), kPill);
    primary.selected         = primary.normal;
    primary.content          = colors.on_accent;
    primary.content_pressed  = colors.on_accent;
    primary.content_selected = colors.on_accent;
    primary.press_inset      = 2;

    ButtonStyle& tonal_button     = theme.tonal_button;
    tonal_button.width            = 120;
    tonal_button.height           = 40;
    tonal_button.normal           = filled(kWhite, kPill, kPressed);
    tonal_button.pressed          = filled(kWhite, kPill, 46);
    tonal_button.selected         = filled(colors.accent, kPill);
    tonal_button.content          = colors.text;
    tonal_button.content_pressed  = colors.text;
    tonal_button.content_selected = colors.on_accent;

    // A tile of frosted glass; selected, its outline takes the accent.
    TileStyle& tile       = theme.tile;
    tile.normal           = outlined(filled(kWhite, tile_radius, card), kWhite, kLine);
    tile.pressed          = outlined(filled(kWhite, tile_radius, pressed), kWhite, kLine);
    tile.selected         = parts::accented(outlined(filled(kWhite, tile_radius, card), 0, kOpaque, 2), kAccentStroke);
    tile.content          = Ink::text;
    tile.content_pressed  = Ink::text;
    tile.content_selected = Ink::accent;

    SliderStyle& slider = theme.slider;
    slider.track_color  = kWhite;
    slider.track_alpha  = 56;
    slider.fill         = Ink::accent;
    slider.knob_color   = Paint::fixed(kWhite);
    slider.knob_shadow  = 128;
    slider.pressed_grow = 6;

    SwitchStyle& toggle   = theme.toggle;
    toggle.off            = filled(kWhite, kPill, 46);
    toggle.on             = filled(colors.accent, kPill);
    toggle.knob_off_color = kWhite;
    toggle.knob_on_color  = kWhite;

    SegmentedStyle& choices = theme.segmented;
    choices.frame           = parts::rounded(glass_surface, tile_radius);
    choices.indicator       = filled(kWhite, radius(options, 14, kTile), kChosen);
    choices.text            = colors.muted;
    choices.text_selected   = colors.text;

    ListStyle& list     = theme.list;
    list.row            = filled(kWhite, radius(options, 16, kTile), kCard);
    list.row_pressed    = filled(kWhite, radius(options, 16, kTile), kPressed);
    list.row_selected   = list.row;
    list.icon_surface   = filled(kWhite, radius(options, 12, kTile), 15);
    list.icon           = colors.muted;
    list.title          = colors.text;
    list.title_selected = colors.accent;
    list.detail         = colors.muted;
    list.mark           = colors.accent;

    theme.bottom_bar_height = 92;
    theme.bottom_bar_margin = 12;
    return theme;
}

}  // namespace brick::ui::themes
