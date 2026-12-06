#include "brick/ui/widgets/ListItem.h"

#include "brick/ui/Canvas.h"
#include "brick/ui/Surface.h"

namespace brick::ui
{

ListItem::ListItem(const char* title, const char* detail, const Image* icon)
    : title_(title != nullptr ? title : ""), detail_(detail), icon_(icon)
{
    set_touchable(true);
}

void ListItem::set_title(const char* title)
{
    title_ = title != nullptr ? title : "";
    invalidate();
}

void ListItem::set_detail(const char* detail)
{
    detail_ = detail;
    invalidate();
}

void ListItem::set_icon(const Image* icon)
{
    icon_ = icon;
    invalidate();
}

void ListItem::set_mark(const Image* mark)
{
    mark_ = mark;
    invalidate();
}

void ListItem::set_selected(bool selected)
{
    if (selected == selected_)
        return;
    selected_ = selected;
    invalidate();
}

void ListItem::draw(const DrawContext& context)
{
    const ListStyle& style = context.theme.list;
    const Rect&      area  = context.area;
    draw_surface(context.canvas,
                 pressed() ? style.row_pressed :
                 selected_ ? style.row_selected :
                             style.row,
                 area, context.opacity);
    const std::int32_t left  = draw_icon_(context);
    std::int32_t       right = area.right() - style.padding;
    if (selected_ && mark_ != nullptr && mark_->valid())
    {
        right -= mark_->width;
        context.canvas.draw(right, area.top() + (area.h - mark_->height) / 2, *mark_, style.mark, context.opacity);
        right -= style.gap;
    }
    draw_texts_(context, left, right);
}

std::int32_t ListItem::draw_icon_(const DrawContext& context) const
{
    const ListStyle&   style = context.theme.list;
    const Rect&        area  = context.area;
    const std::int32_t left  = area.left() + style.padding;
    const bool         shown = icon_ != nullptr && icon_->valid();
    const std::int32_t box   = style.icon_box != 0U ? style.icon_box : shown ? icon_->width : 0;
    if (box == 0)
        return left;
    const Rect frame{ static_cast<std::int16_t>(left), static_cast<std::int16_t>(area.top() + (area.h - box) / 2),
                      static_cast<std::int16_t>(box), static_cast<std::int16_t>(box) };
    if (style.icon_box != 0U)
        draw_surface(context.canvas, style.icon_surface, frame, context.opacity);
    if (shown)
        context.canvas.draw(frame.left() + (box - icon_->width) / 2, frame.top() + (box - icon_->height) / 2, *icon_,
                            style.icon, context.opacity);
    return frame.right() + style.gap;
}

void ListItem::draw_texts_(const DrawContext& context, std::int32_t left, std::int32_t right) const
{
    const ListStyle&  style  = context.theme.list;
    const Rect&       area   = context.area;
    const Font* const title  = context.theme.fonts.body;
    const Font* const detail = detail_ != nullptr && detail_[0] != '\0' ? context.theme.fonts.caption : nullptr;
    if (title == nullptr || right <= left)
        return;
    const std::int32_t height = title->line_height + (detail != nullptr ? detail->line_height : 0);
    const std::int32_t top    = area.top() + (area.h - height) / 2;
    context.canvas.text(left, top, *title, selected_ ? style.title_selected : style.title, title_, right - left,
                        Align::left, context.opacity);
    if (detail != nullptr)
        context.canvas.text(left, top + title->line_height, *detail, style.detail, detail_, right - left, Align::left,
                            context.opacity);
}

Rect ListItem::reach(const Theme& theme, Rect area) const
{
    const ListStyle& style = theme.list;
    return unite(surface_reach(style.row, area),
                 unite(surface_reach(style.row_pressed, area), surface_reach(style.row_selected, area)));
}

Event ListItem::release(Point point, bool inside)
{
    (void)point;
    return inside ? Event::clicked : Event::none;
}

}  // namespace brick::ui
