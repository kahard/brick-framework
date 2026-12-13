#pragma once

#include <cstdint>

#include "brick/ui/Color.h"
#include "brick/ui/DrawContext.h"
#include "brick/ui/Event.h"
#include "brick/ui/Geometry.h"
#include "brick/ui/Layout.h"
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
///
/// The frame may also come from the parent: an anchor places the widget in
/// the parent's content, a parent with a Layout arranges its children in
/// rows or columns, and a size may follow the content or fill the parent.
/// The Ui works it out before the next frame, after anything it depends on
/// changed.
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

    Rect frame() const { return frame_; }
    /// Also its own size: a layout that stretches it starts from that size
    /// again the next time, so the widget does not keep what it was given.
    void  set_frame(Rect frame);
    void  set_position(std::int32_t x, std::int32_t y);
    void  set_size(std::int32_t width, std::int32_t height);
    Point offset() const { return offset_; }
    void  set_offset(std::int32_t dx, std::int32_t dy);
    /// Placed by its parent: at anchor in the parent's content, moved by dx,
    /// dy (Anchor::none: back to the frame as set, or to the parent's row).
    void   set_anchor(Anchor anchor, std::int32_t dx = 0, std::int32_t dy = 0);
    Anchor anchor() const { return anchor_; }
    Point  anchor_offset() const { return { anchor_dx_, anchor_dy_ }; }
    /// How its width and height are found (Sizing::fixed, the default: as set).
    void   set_sizing(Sizing width, Sizing height);
    Sizing width_sizing() const { return static_cast<Sizing>(sizing_ & 3U); }
    Sizing height_sizing() const { return static_cast<Sizing>(sizing_ >> 2U); }
    /// In a row or column with room left over: its share (0: none; a widget
    /// that fills along the line counts as 1).
    void         set_grow(std::uint8_t grow);
    std::uint8_t grow() const { return grow_; }

    /// An accent for it and all it holds (Ink::accent, surfaces with
    /// kAccent* parts): a preset's colour chosen by the user.
    void  set_accent(Color accent);
    void  clear_accent();
    bool  has_accent() const { return has_(kAccent); }
    Color accent() const { return accent_; }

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
    /// The finger stayed on it without moving for TouchRouter::kHoldMs.
    virtual Event hold() { return Event::none; }
    /// How far a hold has come while the finger stays still on it, in
    /// thousandths of TouchRouter::kHoldMs: called on every tick until the
    /// hold (1000 just before hold()), and with 0 once the finger moves, is
    /// lifted or the touch is called off. A widget that holds can show it.
    virtual void holding(std::uint16_t permille) { (void)permille; }

    /// How it arranges its children; nullptr (the default): it does not.
    virtual const Layout* arrangement() const { return nullptr; }
    /// The room what it shows needs (Sizing::content without children):
    /// a label's text, an icon's image.
    virtual Size natural_size(const Theme& theme) const
    {
        (void)theme;
        return { frame_.w, frame_.h };
    }
    /// Something its size or its children's places depend on changed (a
    /// text, an image, the layout): worked out again before the next frame.
    void relayout();
    /// The colour its children's Ink::content gets (a Pressable's, for its
    /// state); false: their parent's.
    virtual bool content_ink(const DrawContext& context, Color& color) const
    {
        (void)context;
        (void)color;
        return false;
    }

    /// The value Property::value animates (a switch's knob).
    virtual std::int32_t motion_value() const { return 0; }
    virtual void         set_motion_value(std::int32_t value) { (void)value; }

private:
    friend class Animator;
    friend class LayoutPass;
    friend class TreeWalk;
    friend class TouchRouter;
    friend class Ui;

    static constexpr std::uint8_t kVisible   = 1U;
    static constexpr std::uint8_t kEnabled   = 2U;
    static constexpr std::uint8_t kClips     = 4U;
    static constexpr std::uint8_t kTouchable = 8U;
    static constexpr std::uint8_t kPressed   = 16U;
    static constexpr std::uint8_t kRoot      = 32U;
    static constexpr std::uint8_t kAccent    = 64U;

    bool has_(std::uint8_t flag) const { return (flags_ & flag) != 0U; }
    void set_(std::uint8_t flag, bool on) { flags_ = static_cast<std::uint8_t>(on ? flags_ | flag : flags_ & ~flag); }
    void set_pressed_(bool pressed);
    /// The frame from a layout: drawn again, no new layout asked for.
    void place_(Rect frame);
    /// Its frame depends on its parent's or its children's.
    bool laid_out_() const;
    /// The Ui it is shown in (nullptr when not in one or hidden); origin: where
    /// its parent's content starts on the screen; clip: what the parents cut.
    Ui*  locate_(Point& origin, Rect& clip, bool& clipped) const;
    void mark_(const Rect* part);

    Widget*       parent_    = nullptr;
    Widget*       first_     = nullptr;
    Widget*       last_      = nullptr;
    Widget*       next_      = nullptr;
    Rect          frame_     = {};
    Size          own_       = {};  ///< the size set_frame() gave, before any layout
    Point         offset_    = {};
    Point         scroll_    = {};
    std::int16_t  anchor_dx_ = 0;
    std::int16_t  anchor_dy_ = 0;
    std::uint16_t id_        = 0;
    Color         accent_    = 0;
    Alpha         opacity_   = kOpaque;
    std::uint8_t  flags_     = kVisible | kEnabled;
    Anchor        anchor_    = Anchor::none;
    std::uint8_t  sizing_    = 0;  ///< width's Sizing in bits 0-1, height's in bits 2-3
    std::uint8_t  grow_      = 0;
};

}  // namespace brick::ui
