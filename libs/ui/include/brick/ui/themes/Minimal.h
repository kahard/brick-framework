#pragma once

#include "brick/ui/Theme.h"
#include "brick/ui/themes/Parts.h"

namespace brick::ui::themes
{

/// Pure black, hairlines and an orange accent; almost nothing is filled, so
/// it is the cheapest look to draw. Set in Space Grotesk in the mock-ups.
/// With options: the accent and the radius of the tiles' and buttons'
/// outlines (square); a tile has nothing to see through.
constexpr Theme minimal(const ThemeFonts& fonts, const ThemeOptions& options = {})
{
    using parts::filled;
    using parts::kBlack;
    using parts::lined;
    using parts::outlined;

    Theme theme{};
    theme.fonts = fonts;

    // A tile's and a button's shape: an outline, filled with the person's
    // tile colour when there is one.
    Surface shape = parts::rounded({}, parts::radius(options, 0, 0));
    if (options.has_surface)
        shape = parts::rounded(filled(options.surface), shape.radius);

    Palette& colors  = theme.palette;
    colors.page      = kBlack;
    colors.surface   = kBlack;
    colors.raised    = hex(0x1A1A1A);
    colors.selected  = hex(0x1A1A1A);
    colors.text      = hex(0xFFFFFF);
    colors.muted     = hex(0x8C8C8C);
    colors.accent    = parts::accent(options, hex(0xFF8A3D));
    colors.on_accent = parts::on_accent(options, kBlack);
    colors.line      = hex(0x262626);
    colors.track     = hex(0x3A3A3A);
    colors.live      = colors.accent;
    Color outline    = hex(0x5A5A5A);

    // The person's page, tiles or text: lines and tracks stepped from them.
    if (options.has_page || options.has_surface || options.has_text)
    {
        colors.page     = options.has_page ? options.page : kBlack;
        colors.surface  = options.has_surface ? options.surface : colors.page;
        colors.raised   = parts::stepped(colors.surface, 26);
        colors.selected = colors.raised;
        colors.text     = parts::text_on(options, colors.surface, colors.text);
        colors.muted    = parts::muted_on(colors.text, colors.surface);
        colors.line     = parts::stepped(colors.page, 38);
        colors.track    = parts::stepped(colors.page, 58);
        outline         = mix(colors.surface, colors.text, 90);
    }

    theme.page  = filled(colors.page);
    theme.card  = lined(colors.line, kTopEdge);
    theme.popup = filled(colors.page, 0, 219);  // rgba(0, 0, 0, .86)

    ButtonStyle& icon     = theme.icon_button;
    icon.content          = colors.text;
    icon.content_pressed  = colors.accent;
    icon.content_selected = colors.accent;

    ButtonStyle& primary     = theme.primary_button;
    primary.width            = 50;
    primary.height           = 50;
    primary.normal           = outlined(parts::rounded({}, kPill), colors.text, kOpaque, 2);
    primary.pressed          = outlined(parts::rounded({}, kPill), colors.accent, kOpaque, 2);
    primary.selected         = primary.normal;
    primary.content          = colors.text;
    primary.content_pressed  = colors.accent;
    primary.content_selected = colors.text;

    ButtonStyle& tonal_button     = theme.tonal_button;
    tonal_button.width            = 120;
    tonal_button.height           = 40;
    tonal_button.normal           = outlined(shape, outline);
    tonal_button.pressed          = outlined(shape, colors.accent);
    tonal_button.selected         = outlined(shape, colors.accent);
    tonal_button.content          = colors.text;
    tonal_button.content_pressed  = colors.accent;
    tonal_button.content_selected = colors.accent;

    // A tile is an outline; pressed or selected, the outline and the text
    // take the accent.
    TileStyle& tile       = theme.tile;
    tile.normal           = outlined(shape, outline);
    tile.pressed          = parts::accented(outlined(shape, 0), kAccentStroke);
    tile.selected         = parts::accented(outlined(shape, 0, kOpaque, 2), kAccentStroke);
    tile.content          = Ink::text;
    tile.content_pressed  = Ink::accent;
    tile.content_selected = Ink::accent;

    SliderStyle& slider = theme.slider;
    slider.track        = 2;
    slider.track_radius = 0;
    slider.track_color  = colors.track;
    slider.fill         = Ink::accent;
    slider.knob         = KnobShape::bar;
    slider.knob_width   = 3;
    slider.knob_height  = 16;
    slider.knob_radius  = 0;
    slider.knob_color   = Ink::accent;
    slider.pressed_grow = 2;

    SwitchStyle& toggle   = theme.toggle;
    toggle.width          = 46;
    toggle.height         = 24;
    toggle.off            = outlined({}, outline, kOpaque, 2);
    toggle.on             = outlined({}, colors.accent, kOpaque, 2);
    toggle.knob_off       = 16;
    toggle.knob_on        = 16;
    toggle.knob_off_color = colors.muted;
    toggle.knob_on_color  = colors.accent;
    toggle.knob_radius    = 0;

    SegmentedStyle& choices = theme.segmented;
    choices.frame           = theme.popup;
    choices.indicator       = filled(colors.accent);
    choices.underline       = 2;
    choices.text            = colors.muted;
    choices.text_selected   = colors.accent;

    ListStyle& list             = theme.list;
    list.height                 = 63;
    list.padding                = 6;
    list.icon_box               = 0;
    list.row                    = lined(colors.line, kBottomEdge);
    list.row_pressed            = list.row;
    list.row_pressed.fill       = colors.raised;
    list.row_pressed.fill_alpha = kOpaque;
    list.row_selected           = list.row;
    list.icon                   = colors.muted;
    list.title                  = colors.text;
    list.title_selected         = colors.accent;
    list.detail                 = colors.muted;
    list.mark                   = colors.accent;

    // Quicker and without overshoot, like the lines it is made of.
    theme.motion.fade   = { 150, Easing::ease_out };
    theme.motion.bar    = { 200, Easing::ease_out };
    theme.motion.page   = { 280, Easing::emphasized };
    theme.motion.toggle = { 180, Easing::ease_out };
    theme.motion.choice = { 220, Easing::ease_out };
    return theme;
}

}  // namespace brick::ui::themes
