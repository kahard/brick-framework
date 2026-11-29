#pragma once

#include "brick/ui/Color.h"
#include "brick/ui/Widget.h"

namespace brick::ui
{

/// Darkens what is under it (a pop-up's background) and takes the touches
/// that would go there: a tap on it is a click (to close the pop-up). Its
/// opacity fades it in and out.
class Scrim final : public Widget
{
public:
    /// amount: 0 for the theme's (Theme::scrim), else how much it darkens.
    explicit Scrim(Alpha amount = 0);

    void set_amount(Alpha amount);

protected:
    void  draw(const DrawContext& context) override;
    Event release(Point point, bool inside) override;

private:
    Alpha amount_;
};

}  // namespace brick::ui
