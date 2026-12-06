#include "brick/ui/widgets/Slider.h"

#include "brick/ui/Canvas.h"

namespace brick::ui
{

namespace
{

    constexpr std::int32_t kShadowBlur = 4;
    constexpr Color        kShadow     = 0x0000;

}  // namespace

Slider::Slider(std::uint16_t maximum) : maximum_(maximum == 0U ? 1U : maximum)
{
    set_touchable(true);
}

void Slider::set_value(std::uint16_t value)
{
    const std::uint16_t clamped = value > maximum_ ? maximum_ : value;
    if (clamped == value_)
        return;
    value_ = clamped;
    invalidate();
}

void Slider::set_maximum(std::uint16_t maximum)
{
    maximum_ = maximum == 0U ? 1U : maximum;
    value_   = value_ > maximum_ ? maximum_ : value_;
    invalidate();
}

void Slider::set_style(const SliderStyle* style)
{
    if (style == style_override_)
        return;
    invalidate();
    style_override_ = style;
    invalidate();
}

void Slider::draw(const DrawContext& context)
{
    const SliderStyle& style  = style_(context.theme);
    const Rect&        area   = context.area;
    const std::int32_t middle = area.top() + area.h / 2;
    const std::int32_t knob_x = area.left() + (static_cast<std::int32_t>(value_) * area.w + maximum_ / 2) / maximum_;
    const Rect         track{ area.x, static_cast<std::int16_t>(middle - style.track / 2), area.w,
                      static_cast<std::int16_t>(style.track) };
    Canvas&            canvas = context.canvas;
    canvas.fill_round(track, style.track_radius, style.track_color, context.alpha(style.track_alpha));
    canvas.fill_round(Rect::from_edges(track.left(), track.top(), knob_x, track.bottom()), style.track_radius,
                      context.paint(style.fill), context.opacity);

    const std::int32_t grow   = pressed() ? style.pressed_grow : 0;
    const std::int32_t width  = style.knob_width + grow;
    const std::int32_t height = style.knob == KnobShape::disc ? width : style.knob_height;
    const Rect knob{ static_cast<std::int16_t>(knob_x - width / 2), static_cast<std::int16_t>(middle - height / 2),
                     static_cast<std::int16_t>(width), static_cast<std::int16_t>(height) };
    const std::int32_t radius = style.knob_radius == kPill ? width / 2 : style.knob_radius;
    if (style.knob_shadow != 0U)
        canvas.shadow(knob.translated(0, 1), radius, kShadowBlur, kShadow, context.alpha(style.knob_shadow));
    canvas.fill_round(knob, radius, context.paint(style.knob_color), context.opacity);
}

Rect Slider::reach(const Theme& theme, Rect area) const
{
    const SliderStyle& style = style_(theme);
    const std::int32_t width = style.knob_width + style.pressed_grow;
    const std::int32_t side  = width / 2 + kShadowBlur;
    const std::int32_t above = (style.knob == KnobShape::disc ? width : style.knob_height) / 2 + kShadowBlur;
    const std::int32_t below = area.h / 2;
    return Rect::from_edges(area.left() - side, area.top() + (above > below ? below - above : 0), area.right() + side,
                            area.bottom() + (above > below ? above - below + 1 : 0));
}

Event Slider::press(Point point)
{
    value_at_press_ = value_;
    return move_to_(value_at_(point.x));
}

Event Slider::drag(Point point)
{
    return move_to_(value_at_(point.x));
}

Event Slider::release(Point point, bool inside)
{
    (void)point;
    (void)inside;
    return Event::released;
}

Event Slider::cancel()
{
    return move_to_(value_at_press_);
}

std::uint16_t Slider::value_at_(std::int32_t x) const
{
    const std::int32_t width = frame().w;
    if (width <= 0 || x <= 0)
        return 0;
    if (x >= width)
        return maximum_;
    return static_cast<std::uint16_t>((x * static_cast<std::int32_t>(maximum_) + width / 2) / width);
}

Event Slider::move_to_(std::uint16_t value)
{
    if (value == value_)
        return Event::none;
    set_value(value);
    return Event::changed;
}

}  // namespace brick::ui
