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
    Rect         area;         ///< the widget's frame on the screen
    Alpha        opacity;      ///< its own times its parents' (lower when disabled)
    Color        accent  = 0;  ///< the accent here: set on it or a parent, else the palette's
    Color        content = 0;  ///< Ink::content here

    /// value scaled by the widget's opacity.
    Alpha alpha(Alpha value = kOpaque) const { return multiply(value, opacity); }

    Color ink(Ink role) const
    {
        if (role == Ink::accent)
            return accent;
        if (role == Ink::content)
            return content;
        return brick::ui::ink(theme.palette, role);
    }

    Color paint(const Paint& paint) const { return paint.role == Ink::fixed ? paint.color : ink(paint.role); }
};

}  // namespace brick::ui
