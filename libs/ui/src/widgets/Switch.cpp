#include "brick/ui/widgets/Switch.h"

#include "brick/ui/Surface.h"
#include "brick/ui/Ui.h"

namespace brick::ui
{

namespace
{

    constexpr std::int32_t kOn        = 256;  ///< position_ of a switch that is on
    constexpr std::int32_t kOvershoot = 4;    ///< pixels a springing knob may pass its end by

}  // namespace

Switch::Switch(bool on) : on_(on), position_(on ? kOn : 0)
{
    set_touchable(true);
}

void Switch::set_on(bool on, bool animated)
{
    if (on == on_)
        return;
    on_                       = on;
    Ui* const          ui     = this->ui();
    const std::int32_t target = on ? kOn : 0;
    if (ui != nullptr)  // also stops a knob still sliding
        ui->animate(*this, Property::value, target, animated ? ui->theme().motion.toggle : Motion{});
    else
        set_motion_value(target);
}

void Switch::set_motion_value(std::int32_t value)
{
    if (value == position_)
        return;
    position_ = static_cast<std::int16_t>(value);
    invalidate();
}

void Switch::draw(const DrawContext& context)
{
    const SwitchStyle& style = context.theme.toggle;
    const Rect&        area  = context.area;
    const Rect         track{ area.x, static_cast<std::int16_t>(area.top() + (area.h - style.height) / 2),
                      static_cast<std::int16_t>(style.width), static_cast<std::int16_t>(style.height) };
    // The knob may spring past its ends; the colours stay between theirs.
    const std::int32_t shade = position_ < 0 ? 0 : position_ > kOn ? kOn : position_;
    const auto         on    = static_cast<Alpha>(shade * kOpaque / kOn);
    if (on != kOpaque)
        draw_surface(context.canvas, style.off, track, context.alpha(static_cast<Alpha>(kOpaque - on)));
    if (on != 0U)
        draw_surface(context.canvas, style.on, track, context.alpha(on));

    const std::int32_t start  = track.left() + style.height / 2;
    const std::int32_t travel = track.w - style.height;
    const std::int32_t middle = start + travel * position_ / kOn;
    const std::int32_t size   = style.knob_off + (style.knob_on - style.knob_off) * shade / kOn;
    const Rect         knob{ static_cast<std::int16_t>(middle - size / 2),
                     static_cast<std::int16_t>(track.top() + (track.h - size) / 2), static_cast<std::int16_t>(size),
                     static_cast<std::int16_t>(size) };
    context.canvas.fill_round(knob, style.knob_radius == kPill ? size / 2 : style.knob_radius,
                              mix(style.knob_off_color, style.knob_on_color, on), context.opacity);
}

Rect Switch::reach(const Theme& theme, Rect area) const
{
    // The track may be taller than the frame; the knob may spring past its ends.
    const SwitchStyle& style = theme.toggle;
    const Rect         track{ area.x, static_cast<std::int16_t>(area.top() + (area.h - style.height) / 2),
                      static_cast<std::int16_t>(style.width), static_cast<std::int16_t>(style.height) };
    const Rect         both = unite(area, track);
    return Rect::from_edges(both.left() - kOvershoot, both.top(), both.right() + kOvershoot, both.bottom());
}

Event Switch::release(Point point, bool inside)
{
    (void)point;
    if (!inside)
        return Event::none;
    set_on(!on_, true);
    return Event::changed;
}

}  // namespace brick::ui
