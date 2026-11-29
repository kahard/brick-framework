#pragma once

#include <cstddef>
#include <cstdint>

#include "brick/Status.h"
#include "brick/interfaces/display/ITouchscreen.h"
#include "brick/interfaces/display/TouchscreenTypes.h"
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

    /// Part of the screen to draw again (Widget::invalidate() comes here).
    void               add_dirty(Rect area);
    const DirtyRegion& dirty() const { return dirty_; }
    void               clear_dirty() { dirty_.clear(); }

    /// Draws what lies in the canvas's clip: from the topmost widget that
    /// covers all of it with opaque pixels, or from the background, upwards.
    void paint(Canvas& canvas);

    /// A sample of the touch screen: the first point that is down is the
    /// finger; none is down: it was lifted.
    void touch(const brick::interfaces::display::TouchPoint* points, std::size_t count);
    /// Reads the touch screen and passes on what changed.
    Status poll(brick::interfaces::display::ITouchscreen& touchscreen);
    /// Calls off a touch in progress (the screen changes under the finger).
    void cancel_touch() { router_.cancel(listener_); }
    bool touching() const { return router_.active(); }

protected:
    void draw(const DrawContext& context) override;
    bool opaque(const Theme& theme) const override;

private:
    static constexpr std::size_t kTouchPoints = 5;

    /// The last widget entered that covers all of area with opaque pixels.
    std::size_t cover_(Rect area);

    const Theme*    theme_;
    DirtyRegion     dirty_;
    TouchRouter     router_;
    IEventListener* listener_   = nullptr;
    bool            background_ = true;
};

}  // namespace brick::ui
