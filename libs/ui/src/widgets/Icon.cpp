#include "brick/ui/widgets/Icon.h"

namespace brick::ui
{

void Icon::set_image(const Image* image)
{
    if (image == image_)
        return;
    invalidate();
    image_ = image;
    invalidate();
}

void Icon::set_ink(Ink ink)
{
    ink_ = ink;
    invalidate();
}

void Icon::draw(const DrawContext& context)
{
    if (image_ == nullptr || !image_->valid())
        return;
    const Rect& area = context.area;
    context.canvas.draw(area.left() + (area.w - image_->width) / 2, area.top() + (area.h - image_->height) / 2, *image_,
                        ink(context.theme.palette, ink_), context.opacity);
}

}  // namespace brick::ui
