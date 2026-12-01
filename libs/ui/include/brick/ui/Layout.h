#pragma once

#include <cstdint>

namespace brick::ui
{

/// Where a widget sits in its parent's content (the frame without the
/// padding), moved by an offset: Anchor::right with dx -18 is 18 pixels from
/// the right edge, in the middle of the height. A widget with an anchor
/// floats over a row or column without taking room in it (a badge on a tile).
enum class Anchor : std::uint8_t
{
    none,  ///< where set_frame() put it, or where the parent's row or column puts it
    top_left,
    top,
    top_right,
    left,
    center,
    right,
    bottom_left,
    bottom,
    bottom_right,
};

/// How a widget's width or height is found.
enum class Sizing : std::uint8_t
{
    fixed,    ///< as set (set_size(), set_frame())
    content,  ///< what it shows or holds: a label's text, an icon, a row's children
    fill,     ///< the parent's content; along a row or a column: the room left, shared with grow
};

/// How a container arranges its visible children (those without an anchor).
enum class Flow : std::uint8_t
{
    none,         ///< not at all: each keeps its frame or goes to its anchor
    row,          ///< one line, left to right
    column,       ///< one line, top to bottom
    row_wrap,     ///< lines left to right, a new line below when one is full
    column_wrap,  ///< lines top to bottom, a new line to the right when one is full
};

/// Where items go along a line, or lines across the container, with the room
/// left over.
enum class Justify : std::uint8_t
{
    start,
    center,
    end,
    space_between,  ///< the first at the start, the last at the end
    space_around,   ///< half the space before the first and after the last
    space_evenly,   ///< the same space before, between and after
};

/// Where items go across their line.
enum class Cross : std::uint8_t
{
    start,
    center,
    end,
    stretch,  ///< as high as the line (as wide, in a column)
};

/// Room inside a container's frame, on each side.
struct Padding
{
    std::uint8_t left   = 0;
    std::uint8_t top    = 0;
    std::uint8_t right  = 0;
    std::uint8_t bottom = 0;

    static constexpr Padding all(std::uint8_t pixels) { return { pixels, pixels, pixels, pixels }; }
    static constexpr Padding sides(std::uint8_t horizontal, std::uint8_t vertical)
    {
        return { horizontal, vertical, horizontal, vertical };
    }
};

/// How a container (Box, Pressable) arranges what it holds: data, usually a
/// constexpr object in flash shared by all containers that look alike. The
/// Ui applies it before the next frame whenever something it depends on
/// changes (a widget added, shown or hidden, a text, a size).
struct Layout
{
    Flow         flow     = Flow::none;
    Justify      main     = Justify::start;  ///< along a line
    Cross        cross    = Cross::start;    ///< across a line
    Justify      lines    = Justify::start;  ///< wrapping flows: where the lines go
    std::uint8_t gap      = 0;               ///< between items in a line
    std::uint8_t line_gap = 0;               ///< between lines
    Padding      padding;
};

/// Short forms.
constexpr Layout row(std::uint8_t gap = 0, Justify main = Justify::start, Cross cross = Cross::center)
{
    return { Flow::row, main, cross, Justify::start, gap, 0, {} };
}

constexpr Layout column(std::uint8_t gap = 0, Justify main = Justify::start, Cross cross = Cross::stretch)
{
    return { Flow::column, main, cross, Justify::start, gap, 0, {} };
}

/// Rows of tiles that wrap, spread evenly both ways (a grid of presets).
constexpr Layout grid(std::uint8_t gap = 0, std::uint8_t line_gap = 0, Justify main = Justify::space_evenly,
                      Justify lines = Justify::space_evenly)
{
    return { Flow::row_wrap, main, Cross::center, lines, gap, line_gap, {} };
}

constexpr Layout padded(Layout layout, Padding padding)
{
    layout.padding = padding;
    return layout;
}

}  // namespace brick::ui
