#include "brick/ui/widgets/Bar.h"

namespace brick::ui
{

Bar::Bar(std::int32_t min, std::int32_t max) : min_(min), max_(max > min ? max : min + 1), value_(min)
{
}

void Bar::set_value(std::int32_t value)
{
    const std::int32_t clamped = value < min_ ? min_ : value > max_ ? max_ : value;
    if (clamped == value_)
        return;
    value_ = clamped;
    invalidate();
}

void Bar::set_range(std::int32_t min, std::int32_t max)
{
    min_ = min;
    max_ = max > min ? max : min + 1;
    set_value(value_);
    invalidate();
}

void Bar::set_fill(Paint fill)
{
    fill_ = fill;
    invalidate();
}

void Bar::set_track(Paint track)
{
    track_ = track;
    invalidate();
}

void Bar::set_radius(std::uint8_t radius)
{
    radius_ = radius;
    invalidate();
}

void Bar::draw(const DrawContext& context)
{
    const Rect&        area    = context.area;
    const std::int32_t shorter = area.w < area.h ? area.w : area.h;
    const std::int32_t radius  = radius_ == kPill || radius_ > shorter / 2 ? shorter / 2 : radius_;
    context.canvas.fill_round(area, radius, context.paint(track_), context.opacity);
    const std::int32_t width = (area.w * (value_ - min_)) / (max_ - min_);
    if (width > 0)
        context.canvas.fill_round(Rect::from_edges(area.left(), area.top(), area.left() + width, area.bottom()), radius,
                                  context.paint(fill_), context.opacity);
}

}  // namespace brick::ui
