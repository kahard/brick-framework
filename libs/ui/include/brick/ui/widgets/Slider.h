#pragma once

#include <cstdint>

#include "brick/ui/Widget.h"

namespace brick::ui
{

/// A value from 0 to maximum along a track across the frame: the knob's
/// middle is at the left edge for 0 and at the right edge for maximum (the
/// knob sticks out by half). The finger moves the knob where it presses and
/// drags it; changed comes with every new value, released when the finger is
/// lifted. Not touchable, it shows progress.
class Slider final : public Widget
{
public:
    explicit Slider(std::uint16_t maximum = 100);

    std::uint16_t value() const { return value_; }
    std::uint16_t maximum() const { return maximum_; }
    void          set_value(std::uint16_t value);
    void          set_maximum(std::uint16_t maximum);
    /// false: shows a value, the finger does not move it.
    void set_interactive(bool interactive) { set_touchable(interactive); }

    /// Its own look instead of the theme's (constexpr data); nullptr: the theme's.
    void set_style(const SliderStyle* style);

protected:
    void     draw(const DrawContext& context) override;
    Rect     reach(const Theme& theme, Rect area) const override;
    DragAxis drags() const override { return DragAxis::horizontal; }
    Event    press(Point point) override;
    Event    drag(Point point) override;
    Event    release(Point point, bool inside) override;
    Event    cancel() override;

private:
    /// The value at x pixels from the left edge.
    std::uint16_t      value_at_(std::int32_t x) const;
    Event              move_to_(std::uint16_t value);
    const SliderStyle& style_(const Theme& theme) const
    {
        return style_override_ != nullptr ? *style_override_ : theme.slider;
    }

    const SliderStyle* style_override_ = nullptr;

    std::uint16_t value_          = 0;
    std::uint16_t maximum_        = 100;
    std::uint16_t value_at_press_ = 0;
};

}  // namespace brick::ui
