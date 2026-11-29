#pragma once

#include "brick/ui/Canvas.h"
#include "brick/ui/Color.h"
#include "brick/ui/Geometry.h"
#include "brick/ui/Theme.h"

namespace brick::ui
{

/// What a widget draws with.
struct DrawContext
{
    Canvas&      canvas;
    const Theme& theme;
    Rect         area;     ///< the widget's frame on the screen
    Alpha        opacity;  ///< its own times its parents' (lower when disabled)

    /// value scaled by the widget's opacity.
    Alpha alpha(Alpha value = kOpaque) const { return multiply(value, opacity); }
};

}  // namespace brick::ui
