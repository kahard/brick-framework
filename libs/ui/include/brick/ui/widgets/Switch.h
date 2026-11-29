#pragma once

#include "brick/ui/Widget.h"

namespace brick::ui
{

/// On or off; a tap switches it (changed). The track (SwitchStyle's size) is
/// at the left of the frame, in the middle of its height; the frame is the
/// finger's part.
class Switch final : public Widget
{
public:
    explicit Switch(bool on = false);

    bool on() const { return on_; }
    void set_on(bool on);

protected:
    void  draw(const DrawContext& context) override;
    Event release(Point point, bool inside) override;

private:
    bool on_;
};

}  // namespace brick::ui
