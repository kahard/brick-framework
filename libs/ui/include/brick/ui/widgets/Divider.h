#pragma once

#include "brick/ui/Theme.h"
#include "brick/ui/Widget.h"

namespace brick::ui
{

/// A rule or a block of colour: it fills its frame (one pixel high, it is a
/// line between rows; in a column it fills the width).
class Divider final : public Widget
{
public:
    explicit Divider(Paint paint = Ink::line) : paint_(paint) {}

    void set_paint(Paint paint);

protected:
    void draw(const DrawContext& context) override;
    bool opaque(const Theme& theme) const override
    {
        (void)theme;
        return true;
    }

private:
    Paint paint_;
};

}  // namespace brick::ui
