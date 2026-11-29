#include "brick/ui/widgets/ScrollView.h"

namespace brick::ui
{

ScrollView::ScrollView()
{
    set_clips(true);
    set_touchable(true);
}

void ScrollView::set_content_height(std::int32_t height)
{
    content_height_ = height > 0 ? height : 0;
    scroll_to(position());
}

std::int32_t ScrollView::max_position() const
{
    const std::int32_t most = content_height_ - frame().h;
    return most > 0 ? most : 0;
}

void ScrollView::scroll_to(std::int32_t y)
{
    const std::int32_t most = max_position();
    set_scroll(0, y < 0 ? 0 : y > most ? most : y);
}

Event ScrollView::press(Point point)
{
    press_y_        = point.y;
    press_position_ = position();
    return Event::none;
}

Event ScrollView::drag(Point point)
{
    scroll_to(press_position_ - (point.y - press_y_));
    return Event::none;
}

}  // namespace brick::ui
