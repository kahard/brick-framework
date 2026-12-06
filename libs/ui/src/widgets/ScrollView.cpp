#include "brick/ui/widgets/ScrollView.h"

#include "brick/ui/Ui.h"

namespace brick::ui
{

namespace
{

    constexpr std::int32_t kSpeedOne = 256;  ///< ScrollView::speed_ of a pixel per millisecond
    /// The coasting curve (Easing::decelerate) starts three times faster than its
    /// average speed: a flick at v covers v * duration / 3.
    constexpr std::int32_t kCoastSlope = 3;
    /// Slower than this (1/256 pixel per millisecond) a lifted finger leaves the
    /// content where it is.
    constexpr std::int32_t kSlowest = 40;

}  // namespace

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

std::int32_t ScrollView::clamp_(std::int32_t y) const
{
    const std::int32_t most = max_position();
    return y < 0 ? 0 : y > most ? most : y;
}

void ScrollView::scroll_to(std::int32_t y, bool animated)
{
    Ui* const ui = this->ui();
    if (ui != nullptr)  // also stops coasting
        ui->animate(*this, Property::scroll_y, clamp_(y), animated ? ui->theme().motion.page : Motion{});
    else
        set_scroll(0, clamp_(y));
}

bool ScrollView::catches_touch() const
{
    const Ui* const ui = this->ui();
    return ui != nullptr && ui->animating(*this, Property::scroll_y);
}

Event ScrollView::press(Point point)
{
    if (Ui* const ui = this->ui(); ui != nullptr)
    {
        ui->stop_animations(*this);
        last_ms_ = ui->now();
    }
    press_y_        = point.y;
    press_position_ = position();
    last_y_         = point.y;
    speed_          = 0;
    return Event::none;
}

Event ScrollView::drag(Point point)
{
    set_scroll(0, clamp_(press_position_ - (point.y - press_y_)));
    const Ui* const ui = this->ui();
    if (ui == nullptr)
        return Event::none;
    const std::uint32_t passed = ui->now() - last_ms_;
    if (passed != 0U)
    {
        const std::int32_t now_speed =
            (point.y - last_y_) * kSpeedOne / static_cast<std::int32_t>(passed < 1000U ? passed : 1000U);
        speed_   = (speed_ + now_speed) / 2;
        last_ms_ = ui->now();
        last_y_  = point.y;
    }
    return Event::none;
}

Event ScrollView::release(Point point, bool inside)
{
    (void)point;
    (void)inside;
    Ui* const ui = this->ui();
    if (ui == nullptr || ui->now() - last_ms_ > kStillMs || (speed_ < kSlowest && speed_ > -kSlowest))
        return Event::none;
    const Motion       coast    = ui->theme().motion.coast;
    const std::int32_t distance = speed_ * coast.duration_ms / (kSpeedOne * kCoastSlope);
    const std::int32_t target   = clamp_(position() - distance);
    if (target != position())
        ui->animate(*this, Property::scroll_y, target, coast);
    return Event::none;
}

}  // namespace brick::ui
