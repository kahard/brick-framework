#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "brick/ui/Geometry.h"

namespace brick::ui
{

/// The parts of the screen to draw again: a few rectangles. One that lies
/// inside another is dropped, two that are cheaper to draw as one are
/// merged, and when all places are taken the new one joins the rectangle it
/// enlarges least. They may overlap; drawing an overlap twice gives the same
/// pixels, because every part is drawn from the bottom up.
class DirtyRegion final
{
public:
    static constexpr std::size_t kCapacity = 12;

    void add(Rect area);
    void clear() { count_ = 0; }

    bool        empty() const { return count_ == 0; }
    std::size_t size() const { return count_; }
    Rect        operator[](std::size_t index) const { return rects_[index]; }
    const Rect* begin() const { return rects_.data(); }
    const Rect* end() const { return rects_.data() + count_; }
    /// The smallest rectangle around all of them.
    Rect bounds() const;
    /// Pixels in all of them (an overlap counted twice).
    std::uint32_t pixels() const;

private:
    static std::uint32_t pixels_(Rect area);
    /// The rectangle area enlarges least (when all places are taken).
    std::size_t cheapest_(Rect area) const;

    std::array<Rect, kCapacity> rects_{};
    std::size_t                 count_ = 0;
};

}  // namespace brick::ui
