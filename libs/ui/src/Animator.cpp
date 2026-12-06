#include "brick/ui/Animator.h"

#include "brick/ui/IEventListener.h"
#include "brick/ui/Widget.h"

namespace brick::ui
{

bool Animator::start(Widget& widget, Property property, std::int32_t from, std::int32_t to, Motion motion,
                     AnimationEnd end, std::uint16_t delay_ms, std::uint32_t now_ms)
{
    cancel(widget, property);
    if (count_ == kCapacity)
    {
        apply(widget, property, to);
        this->end(widget, end);
        return false;
    }
    Animation& animation = animations_[count_++];
    animation.widget     = &widget;
    animation.from       = from;
    animation.to         = to;
    animation.start_ms   = now_ms + delay_ms;
    animation.duration   = motion.duration_ms;
    animation.easing     = motion.easing;
    animation.property   = property;
    animation.end        = end;
    apply(widget, property, from);
    return true;
}

void Animator::stop(Widget& widget, bool finish)
{
    for (std::size_t index = 0; index < count_;)
    {
        const Animation animation = animations_[index];
        if (animation.widget != &widget)
        {
            ++index;
            continue;
        }
        remove_(index);
        if (finish)
        {
            apply(widget, animation.property, animation.to);
            end(widget, animation.end);
        }
    }
}

void Animator::cancel(const Widget& widget, Property property)
{
    for (std::size_t index = 0; index < count_; ++index)
        if (animations_[index].widget == &widget && animations_[index].property == property)
        {
            remove_(index);
            return;
        }
}

void Animator::forget(const Widget& subtree)
{
    for (std::size_t index = 0; index < count_;)
    {
        bool under = false;
        for (const Widget* widget = animations_[index].widget; widget != nullptr && !under; widget = widget->parent())
            under = widget == &subtree;
        if (under)
            remove_(index);
        else
            ++index;
    }
}

bool Animator::running(const Widget& widget) const
{
    for (std::size_t index = 0; index < count_; ++index)
        if (animations_[index].widget == &widget)
            return true;
    return false;
}

bool Animator::running(const Widget& widget, Property property) const
{
    for (std::size_t index = 0; index < count_; ++index)
        if (animations_[index].widget == &widget && animations_[index].property == property)
            return true;
    return false;
}

void Animator::tick(std::uint32_t now_ms, IEventListener* listener)
{
    for (std::size_t index = 0; index < count_;)
    {
        const Animation animation = animations_[index];
        bool            done      = false;
        const auto      value     = value_at_(animation, now_ms, done);
        apply(*animation.widget, animation.property, value);
        if (!done)
        {
            ++index;
            continue;
        }
        // Removed before the listener hears of it: it may start another one.
        remove_(index);
        end(*animation.widget, animation.end);
        if (listener != nullptr)
            listener->on_event(*animation.widget, Event::finished);
    }
}

std::int32_t Animator::value_at_(const Animation& animation, std::uint32_t now_ms, bool& done)
{
    const auto elapsed = static_cast<std::int32_t>(now_ms - animation.start_ms);
    done               = elapsed >= static_cast<std::int32_t>(animation.duration);
    if (done)
        return animation.to;
    if (elapsed <= 0)
        return animation.from;
    const std::int32_t progress = elapsed * kMotionOne / animation.duration;
    return animation.from + (animation.to - animation.from) * ease(animation.easing, progress) / kMotionOne;
}

std::int32_t Animator::value_of(const Widget& widget, Property property)
{
    switch (property)
    {
        case Property::offset_x:
            return widget.offset().x;
        case Property::offset_y:
            return widget.offset().y;
        case Property::opacity:
            return widget.opacity();
        case Property::scroll_y:
            return widget.scroll().y;
        case Property::value:
            return widget.motion_value();
    }
    return 0;
}

void Animator::apply(Widget& widget, Property property, std::int32_t value)
{
    switch (property)
    {
        case Property::offset_x:
            widget.set_offset(value, widget.offset().y);
            break;
        case Property::offset_y:
            widget.set_offset(widget.offset().x, value);
            break;
        case Property::opacity:
            widget.set_opacity(static_cast<Alpha>(value < 0 ? 0 : value > kOpaque ? kOpaque : value));
            break;
        case Property::scroll_y:
            widget.set_scroll(widget.scroll().x, value);
            break;
        case Property::value:
            widget.set_motion_value(value);
            break;
    }
}

void Animator::end(Widget& widget, AnimationEnd end)
{
    if (end == AnimationEnd::hide)
        widget.set_visible(false);
}

void Animator::remove_(std::size_t index)
{
    animations_[index] = animations_[count_ - 1];
    --count_;
}

}  // namespace brick::ui
