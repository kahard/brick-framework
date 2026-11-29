#include "brick/ui/widgets/Switch.h"

#include "brick/ui/Surface.h"

namespace brick::ui
{

Switch::Switch(bool on) : on_(on)
{
    set_touchable(true);
}

void Switch::set_on(bool on)
{
    if (on == on_)
        return;
    on_ = on;
    invalidate();
}

void Switch::draw(const DrawContext& context)
{
    const SwitchStyle& style = context.theme.toggle;
    const Rect&        area  = context.area;
    const Rect         track{ area.x, static_cast<std::int16_t>(area.top() + (area.h - style.height) / 2),
                      static_cast<std::int16_t>(style.width), static_cast<std::int16_t>(style.height) };
    draw_surface(context.canvas, on_ ? style.on : style.off, track, context.opacity);

    const std::int32_t size   = on_ ? style.knob_on : style.knob_off;
    const std::int32_t middle = on_ ? track.right() - style.height / 2 : track.left() + style.height / 2;
    const Rect         knob{ static_cast<std::int16_t>(middle - size / 2),
                     static_cast<std::int16_t>(track.top() + (track.h - size) / 2), static_cast<std::int16_t>(size),
                     static_cast<std::int16_t>(size) };
    context.canvas.fill_round(knob, style.knob_radius == kPill ? size / 2 : style.knob_radius,
                              on_ ? style.knob_on_color : style.knob_off_color, context.opacity);
}

Event Switch::release(Point point, bool inside)
{
    (void)point;
    if (!inside)
        return Event::none;
    set_on(!on_);
    return Event::changed;
}

}  // namespace brick::ui
