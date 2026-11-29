#pragma once

#include <cstdint>

#include "brick/ui/Widget.h"

namespace brick::ui
{

/// Holds content taller than its frame (a list) and moves it up and down
/// with the finger; the content is cut to the frame. Its children are laid
/// out in the content's coordinates, from 0 to content_height().
class ScrollView final : public Widget
{
public:
    ScrollView();

    std::int32_t content_height() const { return content_height_; }
    void         set_content_height(std::int32_t height);
    std::int32_t position() const { return scroll().y; }
    /// Scrolls to y (clamped to the content).
    void         scroll_to(std::int32_t y);
    std::int32_t max_position() const;

protected:
    DragAxis drags() const override { return DragAxis::vertical; }
    Event    press(Point point) override;
    Event    drag(Point point) override;

private:
    std::int32_t content_height_ = 0;
    std::int32_t press_y_        = 0;
    std::int32_t press_position_ = 0;
};

}  // namespace brick::ui
