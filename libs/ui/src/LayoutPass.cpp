#include "brick/ui/LayoutPass.h"

#include "brick/ui/Widget.h"

namespace brick::ui
{

namespace
{

    std::int32_t larger(std::int32_t a, std::int32_t b)
    {
        return a > b ? a : b;
    }

    Rect rect(std::int32_t x, std::int32_t y, std::int32_t w, std::int32_t h)
    {
        return { static_cast<std::int16_t>(x), static_cast<std::int16_t>(y), static_cast<std::int16_t>(w),
                 static_cast<std::int16_t>(h) };
    }

    /// Its share of the room left in a line.
    std::int32_t share_of(const Widget& widget, bool horizontal)
    {
        if (widget.grow() != 0U)
            return widget.grow();
        const Sizing sizing = horizontal ? widget.width_sizing() : widget.height_sizing();
        return sizing == Sizing::fill ? 1 : 0;
    }

    /// The spare room before item index of count (added up to it, so nothing
    /// is lost to rounding).
    std::int32_t space_before(Justify mode, std::int32_t spare, std::int32_t count, std::int32_t index)
    {
        if (count <= 0)
            return 0;
        switch (mode)
        {
            case Justify::center:
                return spare / 2;
            case Justify::end:
                return spare;
            case Justify::space_between:
                return spare < 0 || count < 2 ? 0 : spare * index / (count - 1);
            case Justify::space_around:
                return spare < 0 ? spare / 2 : spare * (2 * index + 1) / (2 * count);
            case Justify::space_evenly:
                return spare < 0 ? spare / 2 : spare * (index + 1) / (count + 1);
            case Justify::start:
                break;
        }
        return 0;
    }

    /// 0, 1 or 2: an anchor at the start, the middle or the end of the width.
    std::int32_t column_of(Anchor anchor)
    {
        switch (anchor)
        {
            case Anchor::top:
            case Anchor::center:
            case Anchor::bottom:
                return 1;
            case Anchor::top_right:
            case Anchor::right:
            case Anchor::bottom_right:
                return 2;
            case Anchor::none:
            case Anchor::top_left:
            case Anchor::left:
            case Anchor::bottom_left:
                break;
        }
        return 0;
    }

    /// The same along the height.
    std::int32_t row_of(Anchor anchor)
    {
        switch (anchor)
        {
            case Anchor::left:
            case Anchor::center:
            case Anchor::right:
                return 1;
            case Anchor::bottom_left:
            case Anchor::bottom:
            case Anchor::bottom_right:
                return 2;
            case Anchor::none:
            case Anchor::top_left:
            case Anchor::top:
            case Anchor::top_right:
                break;
        }
        return 0;
    }

    std::int32_t placed(std::int32_t room, std::int32_t size, std::int32_t where)
    {
        return where == 0 ? 0 : where == 1 ? (room - size) / 2 : room - size;
    }

}  // namespace

void LayoutPass::run(Widget& root, const Theme& theme)
{
    if (!root.visible())
        return;
    // From the leaves up: the sizes that follow the content.
    Widget* widget = deepest_(root);
    while (true)
    {
        measure_(*widget, theme);
        if (widget == &root)
            break;
        Widget* const sibling = visible_(widget->next_);
        widget                = sibling != nullptr ? deepest_(*sibling) : widget->parent_;
    }
    // From the root down: every container places its children.
    widget = &root;
    while (widget != nullptr)
    {
        arrange_(*widget);
        Widget* following = visible_(widget->first_);
        for (Widget* up = widget; following == nullptr && up != &root; up = up->parent_)
            following = visible_(up->next_);
        widget = following;
    }
}

Size LayoutPass::room_(const Widget& widget)
{
    const Sizing width  = widget.width_sizing();
    const Sizing height = widget.height_sizing();
    return { width == Sizing::fill    ? static_cast<std::int16_t>(0) :
             width == Sizing::content ? widget.frame_.w :
                                        widget.own_.w,
             height == Sizing::fill    ? static_cast<std::int16_t>(0) :
             height == Sizing::content ? widget.frame_.h :
                                         widget.own_.h };
}

void LayoutPass::measure_(Widget& widget, const Theme& theme)
{
    const bool width  = widget.width_sizing() == Sizing::content;
    const bool height = widget.height_sizing() == Sizing::content;
    if (!width && !height)
        return;
    const Size natural = natural_(widget, theme);
    Rect       frame   = widget.frame_;
    if (width)
        frame.w = natural.w;
    if (height)
        frame.h = natural.h;
    widget.place_(frame);
}

Size LayoutPass::natural_(const Widget& widget, const Theme& theme)
{
    const Layout* const layout     = widget.arrangement();
    const Padding       padding    = layout != nullptr ? layout->padding : Padding{};
    const std::int32_t  horizontal = padding.left + padding.right;
    const std::int32_t  vertical   = padding.top + padding.bottom;
    Widget* const       first      = visible_(widget.first_);
    if (first == nullptr)
        return layout != nullptr ? Size{ static_cast<std::int16_t>(horizontal), static_cast<std::int16_t>(vertical) } :
                                   widget.natural_size(theme);
    std::int32_t width  = 0;
    std::int32_t height = 0;
    if (layout != nullptr && layout->flow != Flow::none)
    {
        // One line of all the items (a wrapping flow too).
        const bool   rows   = layout->flow == Flow::row || layout->flow == Flow::row_wrap;
        std::int32_t length = 0;
        std::int32_t depth  = 0;
        std::int32_t count  = 0;
        for (Widget* child = item_(first); child != nullptr; child = item_(child->next_))
        {
            const Size room = room_(*child);
            length += rows ? room.w : room.h;
            depth = larger(depth, rows ? room.h : room.w);
            ++count;
        }
        if (count > 1)
            length += layout->gap * (count - 1);
        width  = rows ? length : depth;
        height = rows ? depth : length;
    }
    else
        for (Widget* child = first; child != nullptr; child = visible_(child->next_))
        {
            const Size room = room_(*child);
            width           = larger(width, room.w);
            height          = larger(height, room.h);
        }
    return { static_cast<std::int16_t>(width + horizontal), static_cast<std::int16_t>(height + vertical) };
}

void LayoutPass::arrange_(Widget& widget)
{
    Widget* const first = visible_(widget.first_);
    if (first == nullptr)
        return;
    const Layout* const layout  = widget.arrangement();
    const Padding       padding = layout != nullptr ? layout->padding : Padding{};
    const Rect          box =
        Rect::from_edges(padding.left, padding.top, widget.frame_.w - padding.right, widget.frame_.h - padding.bottom);
    const bool flows = layout != nullptr && layout->flow != Flow::none;
    for (Widget* child = first; child != nullptr; child = visible_(child->next_))
    {
        if (child->anchor_ != Anchor::none)
            place_anchored_(*child, box);
        else if (!flows && child->sizing_ != 0U)
        {
            const Size room  = room_(*child);
            Rect       frame = { child->frame_.x, child->frame_.y, room.w, room.h };
            if (child->width_sizing() == Sizing::fill)
            {
                frame.x = box.x;
                frame.w = box.w;
            }
            if (child->height_sizing() == Sizing::fill)
            {
                frame.y = box.y;
                frame.h = box.h;
            }
            child->place_(frame);
        }
    }
    if (flows)
        flow_(widget, *layout, box);
}

void LayoutPass::place_anchored_(Widget& child, Rect box)
{
    const Size room  = room_(child);
    Rect       frame = { 0, 0, room.w, room.h };
    if (child.width_sizing() == Sizing::fill)
        frame.w = box.w;
    if (child.height_sizing() == Sizing::fill)
        frame.h = box.h;
    frame.x =
        static_cast<std::int16_t>(box.left() + placed(box.w, frame.w, column_of(child.anchor_)) + child.anchor_dx_);
    frame.y = static_cast<std::int16_t>(box.top() + placed(box.h, frame.h, row_of(child.anchor_)) + child.anchor_dy_);
    child.place_(frame);
}

LayoutPass::Line LayoutPass::line_(Widget* first, const Layout& layout, bool horizontal, std::int32_t room)
{
    const bool wraps = layout.flow == Flow::row_wrap || layout.flow == Flow::column_wrap;
    Line       line;
    line.first   = first;
    Widget* item = first;
    for (; item != nullptr; item = item_(item->next_))
    {
        const Size         size   = room_(*item);
        const std::int32_t length = horizontal ? size.w : size.h;
        const std::int32_t needed = line.main + (line.count > 0 ? layout.gap : 0) + length;
        if (wraps && line.count > 0 && needed > room)
            break;
        line.main  = needed;
        line.cross = larger(line.cross, horizontal ? size.h : size.w);
        line.grow += share_of(*item, horizontal);
        ++line.count;
    }
    line.end = item;
    return line;
}

void LayoutPass::flow_(Widget& container, const Layout& layout, Rect box)
{
    Widget* const first = item_(container.first_);
    if (first == nullptr)
        return;
    const bool         horizontal = layout.flow == Flow::row || layout.flow == Flow::row_wrap;
    const bool         wraps      = layout.flow == Flow::row_wrap || layout.flow == Flow::column_wrap;
    const std::int32_t room       = horizontal ? box.w : box.h;  // along a line
    const std::int32_t depth      = horizontal ? box.h : box.w;  // across the lines

    // How many lines there are and how thick they are together.
    std::int32_t lines     = 1;
    std::int32_t thickness = depth;
    if (wraps)
    {
        lines     = 0;
        thickness = 0;
        for (Line line = line_(first, layout, horizontal, room); line.count > 0;
             line      = line_(line.end, layout, horizontal, room))
        {
            ++lines;
            thickness += line.cross;
        }
        thickness += layout.line_gap * (lines > 1 ? lines - 1 : 0);
    }
    const std::int32_t spare_across = depth - thickness;
    const std::int32_t line_origin  = horizontal ? box.top() : box.left();
    const std::int32_t item_origin  = horizontal ? box.left() : box.top();

    std::int32_t before = 0;  // the lines placed so far, with their gaps
    std::int32_t index  = 0;
    for (Line line = line_(first, layout, horizontal, room); line.count > 0;
         line      = line_(line.end, layout, horizontal, room), ++index)
    {
        const std::int32_t thick = wraps ? line.cross : depth;
        const std::int32_t top   = line_origin + before + space_before(layout.lines, spare_across, lines, index);
        // The room left goes to the items that grow, or else between them.
        const std::int32_t spare = room - line.main;
        const std::int32_t extra = spare > 0 && line.grow > 0 ? spare : 0;
        const std::int32_t loose = extra > 0 ? 0 : spare;

        std::int32_t lengths = 0;  // the items placed so far, with their gaps
        std::int32_t shares  = 0;
        std::int32_t given   = 0;
        std::int32_t number  = 0;
        for (Widget* item = line.first; item != line.end; item = item_(item->next_), ++number)
        {
            const Size   size   = room_(*item);
            std::int32_t length = horizontal ? size.w : size.h;
            if (const std::int32_t share = share_of(*item, horizontal); extra > 0 && share > 0)
            {
                shares += share;
                const std::int32_t upto = extra * shares / line.grow;
                length += upto - given;
                given = upto;
            }
            const Sizing across  = horizontal ? item->height_sizing() : item->width_sizing();
            std::int32_t breadth = horizontal ? size.h : size.w;
            std::int32_t offset  = 0;
            if (layout.cross == Cross::stretch || across == Sizing::fill)
                breadth = thick;
            else if (layout.cross == Cross::center)
                offset = (thick - breadth) / 2;
            else if (layout.cross == Cross::end)
                offset = thick - breadth;
            const std::int32_t start = item_origin + lengths + space_before(layout.main, loose, line.count, number);
            item->place_(horizontal ? rect(start, top + offset, length, breadth) :
                                      rect(top + offset, start, breadth, length));
            lengths += length + layout.gap;
        }
        before += thick + layout.line_gap;
    }
}

Widget* LayoutPass::visible_(Widget* widget)
{
    while (widget != nullptr && !widget->visible())
        widget = widget->next_;
    return widget;
}

Widget* LayoutPass::item_(Widget* widget)
{
    while (widget != nullptr && (!widget->visible() || widget->anchor_ != Anchor::none))
        widget = widget->next_;
    return widget;
}

Widget* LayoutPass::deepest_(Widget& widget)
{
    Widget* deepest = &widget;
    for (Widget* child = visible_(deepest->first_); child != nullptr; child = visible_(deepest->first_))
        deepest = child;
    return deepest;
}

}  // namespace brick::ui
