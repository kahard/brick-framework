#include "brick/ui/Transitions.h"

#include "brick/ui/Ui.h"

namespace brick::ui
{

namespace
{

    bool vertical(Edge edge)
    {
        return edge == Edge::top || edge == Edge::bottom;
    }

    /// The offset that puts widget just past edge.
    std::int32_t outside(const Ui& ui, const Widget& widget, Edge edge)
    {
        const std::int32_t distance = distance_to_edge(ui, widget, edge);
        return edge == Edge::top || edge == Edge::left ? -distance : distance;
    }

}  // namespace

std::int32_t distance_to_edge(const Ui& ui, const Widget& widget, Edge edge)
{
    const Point offset = widget.offset();
    const Rect  frame  = widget.screen_frame().translated(-offset.x, -offset.y);
    switch (edge)
    {
        case Edge::top:
            return frame.bottom();
        case Edge::bottom:
            return ui.frame().h - frame.top();
        case Edge::left:
            return frame.right();
        case Edge::right:
            break;
    }
    return ui.frame().w - frame.left();
}

void slide_in(Ui& ui, Widget& widget, Edge from, Motion motion, std::uint16_t delay_ms)
{
    const Property property = vertical(from) ? Property::offset_y : Property::offset_x;
    if (!widget.visible())
    {
        // It may have left by another edge: only this way's offset is set.
        ui.stop_animations(widget);
        widget.set_offset(0, 0);
        widget.set_opacity(kOpaque);
        Animator::apply(widget, property, outside(ui, widget, from));
        widget.set_visible(true);
    }
    ui.animate(widget, property, 0, motion, AnimationEnd::stay, delay_ms);
}

void slide_out(Ui& ui, Widget& widget, Edge to, Motion motion, std::uint16_t delay_ms)
{
    if (!widget.visible())
        return;
    ui.animate(widget, vertical(to) ? Property::offset_y : Property::offset_x, outside(ui, widget, to), motion,
               AnimationEnd::hide, delay_ms);
}

void fade_in(Ui& ui, Widget& widget, Motion motion, std::uint16_t delay_ms)
{
    if (!widget.visible())
    {
        widget.set_opacity(0);
        widget.set_visible(true);
    }
    ui.animate(widget, Property::opacity, kOpaque, motion, AnimationEnd::stay, delay_ms);
}

void fade_out(Ui& ui, Widget& widget, Motion motion, std::uint16_t delay_ms)
{
    if (!widget.visible())
        return;
    ui.animate(widget, Property::opacity, 0, motion, AnimationEnd::hide, delay_ms);
}

}  // namespace brick::ui
