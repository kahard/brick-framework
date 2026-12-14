#include "brick/ui/widgets/Pressable.h"

#include "brick/ui/Surface.h"
#include "brick/ui/TouchRouter.h"

namespace brick::ui
{

Pressable::Pressable(const TileStyle* style) : style_override_(style)
{
    set_touchable(true);
}

void Pressable::set_style(const TileStyle* style)
{
    if (style == style_override_)
        return;
    invalidate();
    style_override_ = style;
    invalidate();
}

void Pressable::set_layout(const Layout* layout)
{
    if (layout == layout_)
        return;
    layout_ = layout;
    relayout();
    invalidate();
}

void Pressable::set_selected(bool selected)
{
    if (selected == selected_)
        return;
    selected_ = selected;
    invalidate();
}

void Pressable::set_holds(bool holds)
{
    holds_ = holds;
    if (!holds)
        holding(0);
}

void Pressable::draw(const DrawContext& context)
{
    const TileStyle& style   = style_(context.theme);
    const bool       held    = pressed();
    const Surface&   surface = held ? style.pressed : selected_ ? style.selected : style.normal;
    const Rect       area    = held ? context.area.inset(style.press_inset) : context.area;
    draw_surface(context.canvas, surface, area, context.opacity, context.accent);
    if (held && hold_step_ != 0U)
        draw_hold_(context, surface, area);
}

void Pressable::draw_hold_(const DrawContext& context, const Surface& surface, Rect area) const
{
    // The accent rises from the bottom: a tint over the surface and, on top
    // of it, the outline, both cut at the same height.
    const Radii        radii  = surface_radii(surface, area);
    const std::int32_t height = area.h * hold_step_ / kHoldSteps;
    const Rect         before = context.canvas.clip_to(
        { area.x, static_cast<std::int16_t>(area.bottom() - height), area.w, static_cast<std::int16_t>(height) });
    context.canvas.fill_round(area, radii, context.accent, context.alpha(kHoldAlpha));
    context.canvas.stroke_round(area, radii, kHoldStroke, context.accent, context.alpha());
    context.canvas.set_clip(before);
}

Rect Pressable::reach(const Theme& theme, Rect area) const
{
    const TileStyle& style = style_(theme);
    return unite(surface_reach(style.normal, area),
                 unite(surface_reach(style.pressed, area), surface_reach(style.selected, area)));
}

bool Pressable::content_ink(const DrawContext& context, Color& color) const
{
    const TileStyle& style = style_(context.theme);
    color = context.paint(pressed() ? style.content_pressed : selected_ ? style.content_selected : style.content);
    return true;
}

Event Pressable::press(Point point)
{
    (void)point;
    held_ = false;
    return Event::none;
}

Event Pressable::release(Point point, bool inside)
{
    (void)point;
    const bool held = held_;
    held_           = false;
    if (!inside || held)
        return Event::none;
    if (toggles_)
        set_selected(!selected_);
    return Event::clicked;
}

void Pressable::holding(std::uint16_t permille)
{
    std::uint8_t step = 0;
    if (holds_ && permille >= kHoldShownFrom)
    {
        const std::uint32_t past  = static_cast<std::uint32_t>(permille - kHoldShownFrom);
        const std::uint32_t whole = static_cast<std::uint32_t>(TouchRouter::kHoldPermille - kHoldShownFrom);
        step = static_cast<std::uint8_t>(past >= whole ? kHoldSteps : 1U + past * (kHoldSteps - 1U) / whole);
    }
    if (step == hold_step_)
        return;
    hold_step_ = step;
    invalidate();
}

Event Pressable::hold()
{
    if (!holds_)
        return Event::none;
    held_ = true;
    return Event::held;
}

}  // namespace brick::ui
