#include "brick/ui/TouchRouter.h"

#include "brick/ui/IEventListener.h"
#include "brick/ui/TreeWalk.h"
#include "brick/ui/Widget.h"

namespace brick::ui
{

namespace
{

    std::int32_t distance(std::int32_t from, std::int32_t to)
    {
        return to > from ? to - from : from - to;
    }

    bool follows(DragAxis widget, DragAxis axis)
    {
        return widget == DragAxis::both || widget == axis;
    }

}  // namespace

void TouchRouter::down(Widget& root, Point point, std::uint32_t now_ms, IEventListener* listener)
{
    if (phase_ != Phase::idle)
    {
        move_(point, listener);
        return;
    }
    phase_      = Phase::pressing;
    start_      = point;
    last_       = point;
    pressed_at_ = now_ms;
    held_       = false;
    target_     = find_(root, point);
    if (target_ == nullptr)
        return;
    target_->set_pressed_(true);
    emit_(*target_, target_->press(local_(*target_, point)), listener);
}

void TouchRouter::move_(Point point, IEventListener* listener)
{
    last_ = point;
    if (target_ == nullptr)
        return;
    if (phase_ == Phase::pressing)
    {
        const std::int32_t dx = distance(start_.x, point.x);
        const std::int32_t dy = distance(start_.y, point.y);
        if (dx <= kSlopPixels && dy <= kSlopPixels)
            return;
        Widget* const taker = taker_(*target_, dx >= dy ? DragAxis::horizontal : DragAxis::vertical);
        target_->holding(0);  // no hold once the finger moves
        if (taker == nullptr)
            phase_ = Phase::sliding;
        else
        {
            if (taker != target_)
            {
                target_->set_pressed_(false);
                emit_(*target_, target_->cancel(), listener);
                target_ = taker;
                emit_(*target_, target_->press(local_(*target_, point)), listener);
            }
            phase_ = Phase::dragging;
        }
    }
    if (phase_ == Phase::sliding)
        target_->set_pressed_(target_->screen_frame().contains(point.x, point.y));
    else
        emit_(*target_, target_->drag(local_(*target_, point)), listener);
}

void TouchRouter::tick(std::uint32_t now_ms, IEventListener* listener)
{
    if (phase_ != Phase::pressing || held_ || target_ == nullptr)
        return;
    const std::uint32_t elapsed = now_ms - pressed_at_;
    if (elapsed < kHoldMs)
    {
        target_->holding(static_cast<std::uint16_t>(elapsed * kHoldPermille / kHoldMs));
        return;
    }
    held_ = true;
    target_->holding(kHoldPermille);
    emit_(*target_, target_->hold(), listener);
}

void TouchRouter::up(IEventListener* listener)
{
    if (phase_ == Phase::idle)
        return;
    Widget* const target = target_;
    const Phase   phase  = phase_;
    phase_               = Phase::idle;
    target_              = nullptr;
    if (target == nullptr)
        return;
    const bool inside = target->screen_frame().contains(last_.x, last_.y);
    if (phase == Phase::pressing)
        target->holding(0);
    target->set_pressed_(false);
    emit_(*target, target->release(local_(*target, last_), inside), listener);
}

void TouchRouter::cancel(IEventListener* listener)
{
    Widget* const target = target_;
    const Phase   phase  = phase_;
    phase_               = Phase::idle;
    target_              = nullptr;
    if (target == nullptr)
        return;
    if (phase == Phase::pressing)
        target->holding(0);
    target->set_pressed_(false);
    emit_(*target, target->cancel(), listener);
}

Widget* TouchRouter::find_(Widget& root, Point point)
{
    // The last one entered is drawn on top. A disabled one takes the touch
    // and does nothing with it, as a widget under it would not expect it.
    TreeWalk walk(root, { point.x, point.y, 1, 1 });
    Widget*  found   = nullptr;
    bool     enabled = false;
    while (walk.next())
    {
        if (walk.step() != TreeWalk::Step::enter)
            continue;
        Widget& widget = walk.widget();
        if (widget.has_(Widget::kTouchable) && intersect(walk.frame(), walk.clip()).contains(point.x, point.y))
        {
            found   = &widget;
            enabled = walk.enabled();
        }
    }
    if (!enabled)
        return nullptr;
    // A parent may take touches that start on its children (a coasting list).
    for (Widget* above = found->parent_; above != nullptr; above = above->parent_)
        if (above->has_(Widget::kTouchable) && above->catches_touch())
            return above;
    return found;
}

Widget* TouchRouter::taker_(Widget& widget, DragAxis axis)
{
    if (follows(widget.drags(), axis))
        return &widget;
    for (Widget* above = widget.parent_; above != nullptr; above = above->parent_)
        if (above->has_(Widget::kTouchable) && above->enabled() && follows(above->drags(), axis))
            return above;
    return widget.drags() != DragAxis::none ? &widget : nullptr;
}

Point TouchRouter::local_(const Widget& widget, Point point)
{
    const Rect frame = widget.screen_frame();
    return { static_cast<std::int16_t>(point.x - frame.x), static_cast<std::int16_t>(point.y - frame.y) };
}

void TouchRouter::emit_(Widget& widget, Event event, IEventListener* listener)
{
    if (event != Event::none && listener != nullptr)
        listener->on_event(widget, event);
}

}  // namespace brick::ui
