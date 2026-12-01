#include "brick/ui/DirtyRegion.h"

namespace brick::ui
{

namespace
{

    /// Two rectangles are drawn as one when that adds at most a quarter of their
    /// pixels: below that, starting another one costs more than the extra pixels.
    constexpr std::uint32_t kMergeNumerator   = 5;
    constexpr std::uint32_t kMergeDenominator = 4;

}  // namespace

void DirtyRegion::add(Rect area)
{
    if (area.empty())
        return;
    for (;;)
    {
        std::size_t merge = count_;
        for (std::size_t index = 0; index < count_; ++index)
        {
            const Rect& known = rects_[index];
            if (known.contains(area))
                return;
            const std::uint32_t together = pixels_(unite(known, area)) * kMergeDenominator;
            if (area.contains(known) || together <= (pixels_(known) + pixels_(area)) * kMergeNumerator)
            {
                merge = index;
                break;
            }
        }
        if (merge == count_ && count_ == kCapacity)
            merge = cheapest_(area);
        if (merge == count_)
            break;
        area          = unite(rects_[merge], area);
        rects_[merge] = rects_[count_ - 1];
        --count_;
    }
    rects_[count_++] = area;
}

Rect DirtyRegion::bounds() const
{
    Rect all;
    for (const Rect& area : *this)
        all = unite(all, area);
    return all;
}

std::uint32_t DirtyRegion::pixels() const
{
    std::uint32_t total = 0;
    for (const Rect& area : *this)
        total += pixels_(area);
    return total;
}

std::uint32_t DirtyRegion::pixels_(Rect area)
{
    return area.empty() ? 0U : static_cast<std::uint32_t>(area.w) * static_cast<std::uint32_t>(area.h);
}

std::size_t DirtyRegion::cheapest_(Rect area) const
{
    std::size_t   best      = 0;
    std::uint32_t best_cost = 0;
    for (std::size_t index = 0; index < count_; ++index)
    {
        const std::uint32_t cost = pixels_(unite(rects_[index], area)) - pixels_(rects_[index]);
        if (index == 0 || cost < best_cost)
        {
            best      = index;
            best_cost = cost;
        }
    }
    return best;
}

}  // namespace brick::ui
