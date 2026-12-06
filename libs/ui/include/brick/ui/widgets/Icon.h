#pragma once

#include "brick/ui/Image.h"
#include "brick/ui/Theme.h"
#include "brick/ui/Widget.h"

namespace brick::ui
{

/// An image in the middle of the frame; a mask (a4, a8) in a colour of the
/// theme. Sized by its content, it is as large as the image.
class Icon final : public Widget
{
public:
    explicit Icon(const Image* image = nullptr, Paint ink = Ink::text) : image_(image), ink_(ink) {}

    void set_image(const Image* image);
    void set_ink(Paint ink);

protected:
    void draw(const DrawContext& context) override;
    Rect reach(const Theme& theme, Rect area) const override;
    Size natural_size(const Theme& theme) const override;

private:
    const Image* image_;
    Paint        ink_;
};

}  // namespace brick::ui
