#pragma once

#include <cstdint>

#include "brick/ui/Color.h"
#include "brick/ui/DrawContext.h"
#include "brick/ui/Event.h"
#include "brick/ui/Geometry.h"
#include "brick/ui/Theme.h"

namespace brick::ui
{

class Ui;

/// A node of the widget tree and the base of every widget. The tree links
/// the widgets the application owns (static objects or members): nothing is
/// allocated, and walks over it are loops, not recursion.
///
/// A widget is drawn over its parent and over the children added before it.
/// Its frame is relative to the parent's content (which a scrolling parent
/// shifts); the offset moves it with everything it holds without changing
/// the frame, which is what an animation changes. Every change marks the
/// part of the screen to draw again (invalidate()); nothing is drawn until
/// an output asks the Ui.
// brick-rules: allow(class-final) base of the widget tree: widgets derive from it one level deep, its state is private
class Widget
{
public:
    Widget() = default;
    virtual ~Widget();

    Widget(const Widget&)            = delete;
    Widget& operator=(const Widget&) = delete;

    /// child goes on top of the others; from its old parent, if it had one.
    void    add(Widget& child);
    void    remove();
    Widget* parent() const { return parent_; }
    Widget* first_child() const { return first_; }
    Widget* next() const { return next_; }

    Rect  frame() const { return frame_; }
    void  set_frame(Rect frame);
    void  set_position(std::int32_t x, std::int32_t y);
    void  set_size(std::int32_t width, std::int32_t height);
    Point offset() const { return offset_; }
    void  set_offset(std::int32_t dx, std::int32_t dy);
    /// Children are drawn shifted by -scroll (a scrolling list).
    Point scroll() const { return scroll_; }
    void  set_scroll(std::int32_t x, std::int32_t y);

    /// Multiplies what it and its children draw (0: not drawn, not touched).
    Alpha opacity() const { return opacity_; }
    void  set_opacity(Alpha opacity);
    bool  visible() const { return has_(kVisible); }
    void  set_visible(bool visible);
    /// Disabled, it and its children are dimmed and take no touch.
    bool enabled() const { return has_(kEnabled); }
    void set_enabled(bool enabled);
    /// Children are cut to the frame.
    bool clips() const { return has_(kClips); }
    void set_clips(bool clips);
    /// A finger pressed it and is still on it.
    bool pressed() const { return has_(kPressed); }

    std::uint16_t id() const { return id_; }
    void          set_id(std::uint16_t id) { id_ = id; }

    /// Marks it (with its children, shadows included) to be drawn again.
    void invalidate();
    /// Marks part of it, in its own coordinates.
    void invalidate(Rect part);
    /// The frame on the screen now: offsets and the parents' scrolling included.
    Rect screen_frame() const;

protected:
    /// The Ui it is in (shown or not); nullptr when it is in none.
    Ui* ui() const;

    /// Draws it before its children; context.area is its frame on the screen.
    virtual void draw(const DrawContext& context) { (void)context; }
    /// Draws over its children.
    virtual void draw_over(const DrawContext& context) { (void)context; }
    /// The part of the screen it draws on, given its frame there (larger
    /// with a shadow).
    virtual Rect reach(const Theme& theme, Rect area) const
    {
        (void)theme;
        return area;
    }
    /// Covers its whole frame with opaque pixels: what is under it is not drawn.
    virtual bool opaque(const Theme& theme) const
    {
        (void)theme;
        return false;
    }

    /// Only a touchable widget is found under a finger.
    void set_touchable(bool touchable) { set_(kTouchable, touchable); }
    /// Which way it follows a moving finger; the touch goes to a parent that
    /// follows the other way (a list scrolls when a finger on its button
    /// moves up).
    virtual DragAxis drags() const { return DragAxis::none; }
    /// The finger touched it at point (in its own coordinates).
    virtual Event press(Point point)
    {
        (void)point;
        return Event::none;
    }
    /// The finger moved, after it moved further than a tap allows, and the
    /// widget follows it (drags()).
    virtual Event drag(Point point)
    {
        (void)point;
        return Event::none;
    }
    /// The finger was lifted at point, inside the frame or not.
    virtual Event release(Point point, bool inside)
    {
        (void)point;
        (void)inside;
        return Event::none;
    }
    /// The touch went to another widget or was called off: back to how it was.
    virtual Event cancel() { return Event::none; }
    /// Takes a touch that starts on one of its children (a list still coasting
    /// stops under the finger instead of clicking an item).
    virtual bool catches_touch() const { return false; }

    /// The value Property::value animates (a switch's knob).
    virtual std::int32_t motion_value() const { return 0; }
    virtual void         set_motion_value(std::int32_t value) { (void)value; }

private:
    friend class Animator;
    friend class TreeWalk;
    friend class TouchRouter;
    friend class Ui;

    static constexpr std::uint8_t kVisible   = 1U;
    static constexpr std::uint8_t kEnabled   = 2U;
    static constexpr std::uint8_t kClips     = 4U;
    static constexpr std::uint8_t kTouchable = 8U;
    static constexpr std::uint8_t kPressed   = 16U;
    static constexpr std::uint8_t kRoot      = 32U;

    bool has_(std::uint8_t flag) const { return (flags_ & flag) != 0U; }
    void set_(std::uint8_t flag, bool on) { flags_ = static_cast<std::uint8_t>(on ? flags_ | flag : flags_ & ~flag); }
    void set_pressed_(bool pressed);
    /// The Ui it is shown in (nullptr when not in one or hidden); origin: where
    /// its parent's content starts on the screen; clip: what the parents cut.
    Ui*  locate_(Point& origin, Rect& clip, bool& clipped) const;
    void mark_(const Rect* part);

    Widget*       parent_  = nullptr;
    Widget*       first_   = nullptr;
    Widget*       last_    = nullptr;
    Widget*       next_    = nullptr;
    Rect          frame_   = {};
    Point         offset_  = {};
    Point         scroll_  = {};
    std::uint16_t id_      = 0;
    Alpha         opacity_ = kOpaque;
    std::uint8_t  flags_   = kVisible | kEnabled;
};

}  // namespace brick::ui
