#pragma once

#include <cstdint>

#include "brick/ui/Widget.h"

namespace brick::ui
{

/// On or off; a tap switches it (changed) and its knob slides over with the
/// theme's motion. The track (SwitchStyle's size) is at the left of the
/// frame, in the middle of its height; the frame is the finger's part.
class Switch final : public Widget
{
public:
    explicit Switch(bool on = false);

    bool on() const { return on_; }
    /// animated: the knob slides (in a Ui); otherwise it jumps.
    void set_on(bool on, bool animated = false);

protected:
    void         draw(const DrawContext& context) override;
    Rect         reach(const Theme& theme, Rect area) const override;
    Event        release(Point point, bool inside) override;
    std::int32_t motion_value() const override { return position_; }
    void         set_motion_value(std::int32_t value) override;

private:
    bool         on_;
    std::int16_t position_;  ///< of the knob: 0 off, 256 on
};

}  // namespace brick::ui
