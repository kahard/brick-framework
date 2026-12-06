#pragma once

#include <cstdint>

#include "brick/ui/Geometry.h"
#include "brick/ui/Layout.h"
#include "brick/ui/Theme.h"

namespace brick::ui
{

class Widget;

/// Works out the frames that come from layouts (Ui::layout() runs it), in
/// two walks over the visible widgets, both loops: first from the leaves up,
/// the sizes that follow the content; then from the root down, each
/// container placing its children (anchors, rows and columns, fills), so a
/// child's frame is known before its own children are placed. Hidden
/// widgets take no room. Only frames change, and only widgets that take part
/// in a layout: anything placed by hand stays where it is.
class LayoutPass final
{
public:
    static void run(Widget& root, const Theme& theme);

private:
    /// The items of one line of a row or column.
    struct Line
    {
        Widget*      first = nullptr;
        Widget*      end   = nullptr;  ///< the item after the last one (nullptr: none)
        std::int32_t count = 0;
        std::int32_t main  = 0;  ///< the items' lengths and the gaps between them
        std::int32_t cross = 0;  ///< the thickest item
        std::int32_t grow  = 0;  ///< the shares of the room left
    };

    /// The room a widget takes in its parent's arrangement: its own size
    /// (none along a side that fills the parent), or what its content needs.
    static Size room_(const Widget& widget);
    static void measure_(Widget& widget, const Theme& theme);
    static Size natural_(const Widget& widget, const Theme& theme);
    static void arrange_(Widget& widget);
    static void place_anchored_(Widget& child, Rect box);
    static void flow_(Widget& container, const Layout& layout, Rect box);
    static Line line_(Widget* first, const Layout& layout, bool horizontal, std::int32_t room);

    /// The first visible widget from widget on (itself included).
    static Widget* visible_(Widget* widget);
    /// The first visible widget from widget on that a row or column places.
    static Widget* item_(Widget* widget);
    static Widget* deepest_(Widget& widget);
};

}  // namespace brick::ui
