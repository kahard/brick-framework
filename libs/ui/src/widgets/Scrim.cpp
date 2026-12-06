#include "brick/ui/widgets/Scrim.h"

namespace brick::ui
{

Scrim::Scrim(Alpha amount) : amount_(amount)
{
    set_touchable(true);
}

void Scrim::set_amount(Alpha amount)
{
    if (amount == amount_)
        return;
    amount_ = amount;
    invalidate();
}

void Scrim::draw(const DrawContext& context)
{
    context.canvas.dim(context.area, context.alpha(amount_ != 0U ? amount_ : context.theme.scrim));
}

Event Scrim::release(Point point, bool inside)
{
    (void)point;
    return inside ? Event::clicked : Event::none;
}

}  // namespace brick::ui
