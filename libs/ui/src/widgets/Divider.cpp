#include "brick/ui/widgets/Divider.h"

namespace brick::ui
{

void Divider::set_paint(Paint paint)
{
    if (paint == paint_)
        return;
    paint_ = paint;
    invalidate();
}

void Divider::draw(const DrawContext& context)
{
    context.canvas.fill(context.area, context.paint(paint_), context.opacity);
}

}  // namespace brick::ui
