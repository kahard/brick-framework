#pragma once

#include <cstdint>

#include "brick/ui/Event.h"
#include "brick/ui/Geometry.h"

namespace brick::ui
{

class IEventListener;
class Widget;

/// Takes one finger to the widgets. The widget under it (the topmost
/// touchable one) is pressed; once the finger moves further than a tap
/// allows, the touch goes to whoever follows that way: the widget itself
/// (a slider), else the nearest parent that does (a list scrolls when a
/// finger on one of its items moves up; the item is told cancel()), else
/// the widget again if it follows any way. Without one the widget stays
/// pressed while the finger is on it and is clicked if it is lifted there.
/// A finger that stays still on it for kHoldMs holds it (Widget::hold());
/// until then the widget is told how far the hold has come
/// (Widget::holding()).
class TouchRouter final
{
public:
    /// Further than this (in pixels, either way) a touch is no tap.
    static constexpr std::int32_t kSlopPixels = 10;
    /// A finger still on a widget this long holds it.
    static constexpr std::uint32_t kHoldMs = 600;
    /// Widget::holding() at the hold: the whole of kHoldMs.
    static constexpr std::uint16_t kHoldPermille = 1000;

    /// The finger is on the screen at point: just pressed or moved.
    void down(Widget& root, Point point, std::uint32_t now_ms, IEventListener* listener);
    /// Time passes (Ui::tick()).
    void tick(std::uint32_t now_ms, IEventListener* listener);
    /// The finger was lifted.
    void up(IEventListener* listener);
    /// The touch is called off: what it pressed is not clicked.
    void cancel(IEventListener* listener);

    bool    active() const { return phase_ != Phase::idle; }
    Widget* target() const { return target_; }

private:
    enum class Phase : std::uint8_t
    {
        idle,
        pressing,  ///< not further than a tap allows yet
        sliding,   ///< further, and nobody follows: the target stays pressed while under the finger
        dragging,  ///< the target follows the finger
    };

    void           move_(Point point, IEventListener* listener);
    static Widget* find_(Widget& root, Point point);
    static Widget* taker_(Widget& widget, DragAxis axis);
    static Point   local_(const Widget& widget, Point point);
    static void    emit_(Widget& widget, Event event, IEventListener* listener);

    Widget*       target_     = nullptr;
    Point         start_      = {};
    Point         last_       = {};
    std::uint32_t pressed_at_ = 0;
    Phase         phase_      = Phase::idle;
    bool          held_       = false;
};

}  // namespace brick::ui
