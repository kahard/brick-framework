#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "brick/Status.h"
#include "brick/interfaces/display/ITouchscreen.h"
#include "brick/interfaces/display/TouchscreenTypes.h"
#include "brick/ui/Animator.h"
#include "brick/ui/Canvas.h"
#include "brick/ui/DirtyRegion.h"
#include "brick/ui/IEventListener.h"
#include "brick/ui/Theme.h"
#include "brick/ui/TouchRouter.h"
#include "brick/ui/Widget.h"

namespace brick::ui
{

/// The screen: the root of the widget tree, its theme, the parts to draw
/// again and the touch. Widgets are added to it like to any other widget.
///
/// Drawing goes through an output (DisplayOutput, FrameBufferOutput) that
/// asks paint() for the dirty parts, or straight through paint() into rows
/// about to be shown, e.g. over the frames of a video: then
/// set_background(false), and paint() draws only the widgets.
class Ui final : public Widget
{
public:
    Ui(const Theme& theme, std::int32_t width, std::int32_t height);

    const Theme& theme() const { return *theme_; }
    /// Another look; everything is drawn again.
    void set_theme(const Theme& theme);
    /// Under the widgets, the page colour of the theme (the default); off,
    /// they are drawn over what the canvas holds.
    void set_background(bool shown);
    void set_listener(IEventListener* listener) { listener_ = listener; }

    /// Works out the frames that come from layouts, if anything they depend
    /// on changed (tick() and the outputs call it; see LayoutPass).
    void layout();

    /// Part of the screen to draw again (Widget::invalidate() comes here).
    void               add_dirty(Rect area);
    const DirtyRegion& dirty() const { return dirty_; }
    void               clear_dirty() { dirty_.clear(); }

    /// Draws what lies in the canvas's clip: from the topmost widget that
    /// covers all of it with opaque pixels, or from the background, upwards.
    /// An opaque widget across all of the clip's height or width (a page part
    /// of the way in) splits it: what it hides is not drawn either.
    void paint(Canvas& canvas);

    /// A sample of the touch screen: the first point that is down is the
    /// finger; none is down: it was lifted.
    void touch(const brick::interfaces::display::TouchPoint* points, std::size_t count);
    /// Reads the touch screen and passes on what changed.
    Status poll(brick::interfaces::display::ITouchscreen& touchscreen);
    /// Calls off a touch in progress (the screen changes under the finger).
    void cancel_touch() { router_.cancel(listener_); }
    bool touching() const { return router_.active(); }

    /// Moves the animations on to now_ms and lays out what changed (every
    /// round of the loop, before the output draws); a finger held still long
    /// enough holds what it is on (Event::held).
    void          tick(std::uint32_t now_ms);
    std::uint32_t now() const { return now_ms_; }

    /// Moves property of widget from where it is to target along motion (the
    /// theme's: Theme::motion), after delay_ms; replaces an animation of the
    /// same property, so a new target is reached smoothly from wherever it
    /// was. The listener hears Event::finished at the end. A widget in another
    /// Ui (or none), a zero duration or a full table: set at once.
    void animate(Widget& widget, Property property, std::int32_t target, Motion motion,
                 AnimationEnd end = AnimationEnd::stay, std::uint16_t delay_ms = 0);
    /// The same from a given value (set at once, also during the delay).
    void animate_from(Widget& widget, Property property, std::int32_t from, std::int32_t target, Motion motion,
                      AnimationEnd end = AnimationEnd::stay, std::uint16_t delay_ms = 0);
    /// Its animations stop where they are.
    void stop_animations(Widget& widget) { animator_.stop(widget, false); }
    /// Its animations jump to their ends.
    void finish_animations(Widget& widget) { animator_.stop(widget, true); }
    bool animating() const { return animator_.running(); }
    bool animating(const Widget& widget) const { return animator_.running(widget); }
    bool animating(const Widget& widget, Property property) const { return animator_.running(widget, property); }

protected:
    void draw(const DrawContext& context) override;
    bool opaque(const Theme& theme) const override;

private:
    friend class Widget;

    static constexpr std::size_t kTouchPoints = 5;
    /// Strips a part of the screen is drawn in: before, under and after the
    /// opaque widget across it.
    static constexpr std::size_t kStrips = 3;
    /// It must cover at least this share (1 / n) of the part to split it.
    static constexpr std::int32_t kStripShare = 4;

    void forget_animations_(const Widget& subtree) { animator_.forget(subtree); }

    /// Part of the screen to draw, from start, which covers all of it with
    /// opaque pixels (none: from the background). A widget, not its place
    /// in a walk: a walk of another clip skips other children.
    struct Strip
    {
        Rect          area;
        const Widget* start = nullptr;
    };

    /// The strips to draw area in: area itself, or the strips around the
    /// largest opaque widget across all of its height or width.
    std::size_t split_(Rect area, std::array<Strip, kStrips>& strips);
    /// Draws target from start upwards (none: from the background).
    void paint_(Canvas& canvas, Rect target, const Widget* start);

    const Theme*    theme_;
    DirtyRegion     dirty_;
    TouchRouter     router_;
    Animator        animator_;
    IEventListener* listener_   = nullptr;
    std::uint32_t   now_ms_     = 0;
    bool            background_ = true;
    bool            layout_due_ = false;
};

}  // namespace brick::ui
