#include "brick/ui/TreeWalk.h"

#include "brick/ui/Widget.h"

namespace brick::ui
{

TreeWalk::TreeWalk(Widget& root, Rect clip) : root_(root), clip_(clip)
{
}

bool TreeWalk::next()
{
    if (phase_ == Phase::done)
        return false;
    if (phase_ == Phase::start)
    {
        phase_ = Phase::walking;
        if (!enter_(root_, 0))
        {
            phase_ = Phase::done;
            return false;
        }
        step_ = Step::enter;
        return true;
    }
    if (step_ == Step::enter)
    {
        const Level& level = levels_[depth_];
        const bool   into  = !skip_ && !level.child_clip.empty() && depth_ + 1 < kMaxDepth;
        skip_              = false;
        for (Widget* child = into ? level.widget->first_ : nullptr; child != nullptr; child = child->next_)
            if (enter_(*child, depth_ + 1))
            {
                ++depth_;
                ++index_;
                return true;
            }
        step_ = Step::leave;
        return true;
    }
    if (depth_ == 0)
    {
        phase_ = Phase::done;
        return false;
    }
    if (sibling_(depth_))
    {
        ++index_;
        step_ = Step::enter;
        return true;
    }
    --depth_;
    return true;
}

bool TreeWalk::sibling_(std::size_t depth)
{
    for (Widget* sibling = levels_[depth].widget->next_; sibling != nullptr; sibling = sibling->next_)
        if (enter_(*sibling, depth))
            return true;
    return false;
}

bool TreeWalk::enter_(Widget& widget, std::size_t depth)
{
    if (!widget.visible() || widget.opacity_ == 0U)
        return false;
    const Level*       parent = depth == 0 ? nullptr : &levels_[depth - 1];
    const std::int32_t x      = (parent != nullptr ? parent->content_x : 0) + widget.frame_.x + widget.offset_.x;
    const std::int32_t y      = (parent != nullptr ? parent->content_y : 0) + widget.frame_.y + widget.offset_.y;
    const Rect         clip   = parent != nullptr ? parent->child_clip : clip_;

    Level& level     = levels_[depth];
    level.widget     = &widget;
    level.frame      = { static_cast<std::int16_t>(x), static_cast<std::int16_t>(y), widget.frame_.w, widget.frame_.h };
    level.child_clip = widget.clips() ? intersect(clip, level.frame) : clip;
    level.content_x  = static_cast<std::int16_t>(x - widget.scroll_.x);
    level.content_y  = static_cast<std::int16_t>(y - widget.scroll_.y);
    level.opacity    = parent != nullptr ? multiply(parent->opacity, widget.opacity_) : widget.opacity_;
    level.enabled    = (parent == nullptr || parent->enabled) && widget.enabled();
    return true;
}

}  // namespace brick::ui
