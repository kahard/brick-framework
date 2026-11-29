#pragma once

#include "brick/ui/Image.h"
#include "brick/ui/Theme.h"
#include "brick/ui/Widget.h"

namespace brick::ui
{

/// An image in the middle of the frame; a mask (a4, a8) in a colour of the theme.
class Icon final : public Widget
{
public:
    explicit Icon(const Image* image = nullptr, Ink ink = Ink::text) : image_(image), ink_(ink) {}

    void set_image(const Image* image);
    void set_ink(Ink ink);

protected:
    void draw(const DrawContext& context) override;
    Rect reach(const Theme& theme, Rect area) const override;

private:
    const Image* image_;
    Ink          ink_;
};

}  // namespace brick::ui
