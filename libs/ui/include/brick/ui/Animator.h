#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "brick/ui/Motion.h"

namespace brick::ui
{

class IEventListener;
class Widget;

/// What an animation moves.
enum class Property : std::uint8_t
{
    offset_x,  ///< Widget::offset(): the widget with all it holds
    offset_y,
    opacity,
    scroll_y,  ///< what a scrolling widget holds
    value,     ///< the widget's own (a switch's knob, a choice's mark)
};

/// What happens at the end.
enum class AnimationEnd : std::uint8_t
{
    stay,
    hide,  ///< the widget is hidden (it slid or faded out)
};

/// The running animations of a Ui (Ui::animate()): a fixed table, each entry
/// a property of a widget moving from one value to another along a curve.
/// Every tick sets the values, which marks what to draw again.
class Animator final
{
public:
    static constexpr std::size_t kCapacity = 16;

    /// Replaces an animation of the same property. delay_ms: from now_ms
    /// until it starts (the value is at from meanwhile). false: no room; the
    /// value is set to to at once.
    bool start(Widget& widget, Property property, std::int32_t from, std::int32_t to, Motion motion, AnimationEnd end,
               std::uint16_t delay_ms, std::uint32_t now_ms);
    /// Stops those of widget where they are, or (finish) at their ends.
    void stop(Widget& widget, bool finish);
    /// Drops the one of property, where it is.
    void cancel(const Widget& widget, Property property);
    /// Drops those of subtree and of the widgets under it (it leaves the tree).
    void forget(const Widget& subtree);

    bool running() const { return count_ != 0; }
    bool running(const Widget& widget) const;
    bool running(const Widget& widget, Property property) const;

    /// Sets every value for the time now_ms; finished ones are told to the
    /// listener (Event::finished).
    void tick(std::uint32_t now_ms, IEventListener* listener);

    static std::int32_t value_of(const Widget& widget, Property property);
    static void         apply(Widget& widget, Property property, std::int32_t value);
    static void         end(Widget& widget, AnimationEnd end);

private:
    struct Animation
    {
        Widget*       widget   = nullptr;
        std::int32_t  from     = 0;
        std::int32_t  to       = 0;
        std::uint32_t start_ms = 0;  ///< delay included
        std::uint16_t duration = 0;
        Easing        easing   = Easing::linear;
        Property      property = Property::offset_x;
        AnimationEnd  end      = AnimationEnd::stay;
    };

    /// The value at now_ms; done when it reached the end.
    static std::int32_t value_at_(const Animation& animation, std::uint32_t now_ms, bool& done);
    void                remove_(std::size_t index);

    std::array<Animation, kCapacity> animations_{};
    std::size_t                      count_ = 0;
};

}  // namespace brick::ui
