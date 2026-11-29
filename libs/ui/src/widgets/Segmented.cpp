#include "brick/ui/widgets/Segmented.h"

#include "brick/ui/Canvas.h"
#include "brick/ui/Surface.h"

namespace brick::ui
{

Segmented::Segmented(const char* const* labels, std::uint8_t count)
    : labels_(labels), count_(labels != nullptr ? count : 0)
{
    set_touchable(true);
}

void Segmented::set_selected(std::uint8_t index)
{
    if (index >= count_ || index == selected_)
        return;
    selected_ = index;
    invalidate();
}

void Segmented::draw(const DrawContext& context)
{
    const SegmentedStyle& style = context.theme.segmented;
    draw_surface(context.canvas, style.frame, context.area, context.opacity);
    if (count_ == 0)
        return;
    const Rect         inner = context.area.inset(style.inset);
    const std::int32_t width = inner.w / count_;
    const Rect         chosen{ static_cast<std::int16_t>(inner.x + selected_ * width), inner.y,
                       static_cast<std::int16_t>(width), inner.h };
    if (style.underline != 0U)
        draw_surface(
            context.canvas, style.indicator,
            Rect::from_edges(chosen.left(), chosen.bottom() - style.underline, chosen.right(), chosen.bottom()),
            context.opacity);
    else
        draw_surface(context.canvas, style.indicator, chosen, context.opacity);

    const Font* const font = context.theme.fonts.label;
    if (font == nullptr)
        return;
    const std::int32_t top = inner.top() + (inner.h - font->line_height) / 2;
    for (std::uint8_t index = 0; index < count_; ++index)
        context.canvas.text(inner.left() + index * width + width / 2, top, *font,
                            index == selected_ ? style.text_selected : style.text, labels_[index], width, Align::center,
                            context.opacity);
}

Event Segmented::release(Point point, bool inside)
{
    // The frame's inset (a few pixels) moves the borders between the choices
    // too little to matter to a finger.
    if (!inside || count_ == 0 || frame().w <= 0)
        return Event::none;
    std::int32_t index = point.x * count_ / frame().w;
    index              = index < 0 ? 0 : index >= count_ ? count_ - 1 : index;
    if (index == selected_)
        return Event::none;
    set_selected(static_cast<std::uint8_t>(index));
    return Event::changed;
}

}  // namespace brick::ui
