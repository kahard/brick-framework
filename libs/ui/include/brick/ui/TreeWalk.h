#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "brick/ui/Color.h"
#include "brick/ui/Geometry.h"

namespace brick::ui
{

class Widget;

/// Goes through the visible widgets under a root in drawing order, without
/// recursion: each is entered (before its children) and left (after them),
/// with its frame on the screen, the clip its parents set and its opacity.
/// A clipping widget outside the clip is entered, but its children are not.
/// Widgets deeper than kMaxDepth are left out.
class TreeWalk final
{
public:
    static constexpr std::size_t kMaxDepth = 8;

    enum class Step : std::uint8_t
    {
        enter,
        leave,
    };

    /// clip: the part of the screen that matters (what is drawn, a finger).
    TreeWalk(Widget& root, Rect clip);

    /// The next step; false at the end.
    bool next();

    Step        step() const { return step_; }
    Widget&     widget() const { return *levels_[depth_].widget; }
    Rect        frame() const { return levels_[depth_].frame; }
    Rect        clip() const { return depth_ == 0 ? clip_ : levels_[depth_ - 1].child_clip; }
    Alpha       opacity() const { return levels_[depth_].opacity; }
    bool        enabled() const { return levels_[depth_].enabled; }
    std::size_t depth() const { return depth_; }
    /// Counts the widgets entered: the root is 0.
    std::size_t index() const { return index_; }
    /// After entering a widget: go on without its children.
    void skip_children() { skip_ = true; }

private:
    struct Level
    {
        Widget*      widget = nullptr;
        Rect         frame;
        Rect         child_clip;
        std::int16_t content_x = 0;
        std::int16_t content_y = 0;
        Alpha        opacity   = 0;
        bool         enabled   = false;
    };

    enum class Phase : std::uint8_t
    {
        start,
        walking,
        done,
    };

    /// Fills the level at depth for widget; false when it is not drawn.
    bool enter_(Widget& widget, std::size_t depth);
    /// From the level at depth to the next visible sibling; false: none.
    bool sibling_(std::size_t depth);

    std::array<Level, kMaxDepth> levels_{};
    Widget&                      root_;
    Rect                         clip_;
    std::size_t                  depth_ = 0;
    std::size_t                  index_ = 0;
    Step                         step_  = Step::enter;
    Phase                        phase_ = Phase::start;
    bool                         skip_  = false;
};

}  // namespace brick::ui
