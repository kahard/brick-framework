#pragma once

#include <cstdint>

#include "brick/interfaces/display/DisplayRect.h"

namespace brick::ui
{

/// A point on the screen in pixels.
struct Point
{
    std::int16_t x = 0;
    std::int16_t y = 0;
};

/// A width and a height in pixels.
struct Size
{
    std::int16_t w = 0;
    std::int16_t h = 0;
};

/// A rectangle on the screen: x, y is its top-left pixel; right() and
/// bottom() are just past it. 16-bit fields keep the widget nodes small;
/// the arithmetic is done in 32 bits.
struct Rect
{
    std::int16_t x = 0;
    std::int16_t y = 0;
    std::int16_t w = 0;
    std::int16_t h = 0;

    /// From the edges (left, top inclusive; right, bottom exclusive).
    static constexpr Rect from_edges(std::int32_t left, std::int32_t top, std::int32_t right, std::int32_t bottom)
    {
        return { static_cast<std::int16_t>(left), static_cast<std::int16_t>(top),
                 static_cast<std::int16_t>(right > left ? right - left : 0),
                 static_cast<std::int16_t>(bottom > top ? bottom - top : 0) };
    }

    static constexpr Rect from(const brick::interfaces::display::DisplayRect& rect)
    {
        return { static_cast<std::int16_t>(rect.x), static_cast<std::int16_t>(rect.y),
                 static_cast<std::int16_t>(rect.width), static_cast<std::int16_t>(rect.height) };
    }

    constexpr brick::interfaces::display::DisplayRect display() const { return { x, y, w, h }; }

    constexpr std::int32_t left() const { return x; }
    constexpr std::int32_t top() const { return y; }
    constexpr std::int32_t right() const { return static_cast<std::int32_t>(x) + w; }
    constexpr std::int32_t bottom() const { return static_cast<std::int32_t>(y) + h; }
    constexpr bool         empty() const { return w <= 0 || h <= 0; }

    constexpr bool contains(std::int32_t px, std::int32_t py) const
    {
        return px >= left() && px < right() && py >= top() && py < bottom();
    }

    constexpr bool contains(const Rect& other) const
    {
        return other.left() >= left() && other.top() >= top() && other.right() <= right() && other.bottom() <= bottom();
    }

    constexpr bool overlaps(const Rect& other) const
    {
        return !empty() && !other.empty() && other.left() < right() && other.right() > left() && other.top() < bottom()
               && other.bottom() > top();
    }

    constexpr Rect translated(std::int32_t dx, std::int32_t dy) const
    {
        return { static_cast<std::int16_t>(x + dx), static_cast<std::int16_t>(y + dy), w, h };
    }

    /// Smaller by d on every side (larger for a negative d).
    constexpr Rect inset(std::int32_t d) const { return from_edges(left() + d, top() + d, right() - d, bottom() - d); }

    constexpr bool operator==(const Rect& other) const
    {
        return x == other.x && y == other.y && w == other.w && h == other.h;
    }
    constexpr bool operator!=(const Rect& other) const { return !(*this == other); }
};

/// The part both have; empty when they do not overlap.
constexpr Rect intersect(const Rect& a, const Rect& b)
{
    const std::int32_t left   = a.left() > b.left() ? a.left() : b.left();
    const std::int32_t top    = a.top() > b.top() ? a.top() : b.top();
    const std::int32_t right  = a.right() < b.right() ? a.right() : b.right();
    const std::int32_t bottom = a.bottom() < b.bottom() ? a.bottom() : b.bottom();
    return Rect::from_edges(left, top, right, bottom);
}

/// The smallest rectangle around both; an empty one does not count.
constexpr Rect unite(const Rect& a, const Rect& b)
{
    if (a.empty())
        return b;
    if (b.empty())
        return a;
    const std::int32_t left   = a.left() < b.left() ? a.left() : b.left();
    const std::int32_t top    = a.top() < b.top() ? a.top() : b.top();
    const std::int32_t right  = a.right() > b.right() ? a.right() : b.right();
    const std::int32_t bottom = a.bottom() > b.bottom() ? a.bottom() : b.bottom();
    return Rect::from_edges(left, top, right, bottom);
}

/// Corner radii in pixels, clockwise from the top left.
struct Radii
{
    std::int16_t top_left     = 0;
    std::int16_t top_right    = 0;
    std::int16_t bottom_right = 0;
    std::int16_t bottom_left  = 0;

    constexpr Radii() = default;
    constexpr Radii(std::int32_t all)  // NOLINT(google-explicit-constructor): a radius is a Radii
        : top_left(static_cast<std::int16_t>(all)), top_right(static_cast<std::int16_t>(all)),
          bottom_right(static_cast<std::int16_t>(all)), bottom_left(static_cast<std::int16_t>(all))
    {
    }
    constexpr Radii(std::int32_t tl, std::int32_t tr, std::int32_t br, std::int32_t bl)
        : top_left(static_cast<std::int16_t>(tl)), top_right(static_cast<std::int16_t>(tr)),
          bottom_right(static_cast<std::int16_t>(br)), bottom_left(static_cast<std::int16_t>(bl))
    {
    }

    static constexpr Radii top(std::int32_t radius) { return { radius, radius, 0, 0 }; }
    static constexpr Radii bottom(std::int32_t radius) { return { 0, 0, radius, radius }; }
};

}  // namespace brick::ui
