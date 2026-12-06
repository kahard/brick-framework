#include "brick/ui/widgets/Shade.h"

namespace brick::ui
{

void Shade::draw(const DrawContext& context)
{
    const Theme& theme = context.theme;
    if (!theme.shades)
        return;
    constexpr Color kBlack = 0x0000;
    if (side_ == ShadeSide::top)
        context.canvas.gradient(context.area, kBlack, context.alpha(theme.top_shade_alpha), kBlack, 0);
    else
        context.canvas.gradient(context.area, kBlack, 0, kBlack, context.alpha(theme.bottom_shade_alpha));
}

}  // namespace brick::ui
