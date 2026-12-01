#include "brick/ui/widgets/Pressable.h"

#include "brick/ui/Surface.h"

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

void Pressable::draw(const DrawContext& context)
{
    const TileStyle& style   = style_(context.theme);
    const bool       held    = pressed();
    const Surface&   surface = held ? style.pressed : selected_ ? style.selected : style.normal;
    draw_surface(context.canvas, surface, held ? context.area.inset(style.press_inset) : context.area, context.opacity,
                 context.accent);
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

Event Pressable::hold()
{
    if (!holds_)
        return Event::none;
    held_ = true;
    return Event::held;
}

}  // namespace brick::ui
