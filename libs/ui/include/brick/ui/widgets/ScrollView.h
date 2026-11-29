#pragma once

#include <cstdint>

#include "brick/ui/Widget.h"

namespace brick::ui
{

/// Holds content taller than its frame (a list) and moves it up and down
/// with the finger; the content is cut to the frame. Lifted while moving, the
/// finger leaves the content coasting on and slowing down (the theme's
/// coast motion); a touch on the coasting content stops it without tapping
/// what is under the finger. Its children are laid out in the content's
/// coordinates, from 0 to content_height().
class ScrollView final : public Widget
{
public:
    ScrollView();

    std::int32_t content_height() const { return content_height_; }
    void         set_content_height(std::int32_t height);
    std::int32_t position() const { return scroll().y; }
    /// Scrolls to y (clamped to the content); animated: with the theme's page motion.
    void         scroll_to(std::int32_t y, bool animated = false);
    std::int32_t max_position() const;

protected:
    DragAxis drags() const override { return DragAxis::vertical; }
    Event    press(Point point) override;
    Event    drag(Point point) override;
    Event    release(Point point, bool inside) override;
    bool     catches_touch() const override;

private:
    /// A finger still for this long before it is lifted leaves the content still.
    static constexpr std::uint32_t kStillMs = 80;

    std::int32_t clamp_(std::int32_t y) const;

    std::int32_t  content_height_ = 0;
    std::int32_t  press_y_        = 0;
    std::int32_t  press_position_ = 0;
    std::int32_t  last_y_         = 0;
    std::uint32_t last_ms_        = 0;
    std::int32_t  speed_          = 0;  ///< of the finger, 1/256 pixel per millisecond, down +
};

}  // namespace brick::ui
