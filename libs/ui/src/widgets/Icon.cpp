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
    relayout();
}

void Icon::set_ink(Paint ink)
{
    ink_ = ink;
    invalidate();
}

Size Icon::natural_size(const Theme& theme) const
{
    (void)theme;
    if (image_ == nullptr || !image_->valid())
        return {};
    return { static_cast<std::int16_t>(image_->width), static_cast<std::int16_t>(image_->height) };
}

Rect Icon::reach(const Theme& theme, Rect area) const
{
    (void)theme;
    if (image_ == nullptr || !image_->valid())
        return area;
    const Rect image{ static_cast<std::int16_t>(area.left() + (area.w - image_->width) / 2),
                      static_cast<std::int16_t>(area.top() + (area.h - image_->height) / 2),
                      static_cast<std::int16_t>(image_->width), static_cast<std::int16_t>(image_->height) };
    return unite(area, image);
}

void Icon::draw(const DrawContext& context)
{
    if (image_ == nullptr || !image_->valid())
        return;
    const Rect& area = context.area;
    context.canvas.draw(area.left() + (area.w - image_->width) / 2, area.top() + (area.h - image_->height) / 2, *image_,
                        context.paint(ink_), context.opacity);
}

}  // namespace brick::ui
