#include "brick/ui/Surface.h"

namespace brick::ui
{

namespace
{

    std::int32_t radius_on(const Surface& surface, Rect area)
    {
        const std::int32_t shorter = area.w < area.h ? area.w : area.h;
        const std::int32_t most    = shorter / 2;
        if (surface.radius == kPill)
            return most;
        return surface.radius < most ? surface.radius : most;
    }

    /// The outline on some edges of a rectangle with square corners.
    void stroke_edges(Canvas& canvas, const Surface& surface, Color color, Rect area, Alpha alpha)
    {
        const std::int32_t width = surface.stroke_width;
        if ((surface.edges & kTopEdge) != 0U)
            canvas.fill(Rect::from_edges(area.left(), area.top(), area.right(), area.top() + width), color, alpha);
        if ((surface.edges & kBottomEdge) != 0U)
            canvas.fill(Rect::from_edges(area.left(), area.bottom() - width, area.right(), area.bottom()), color,
                        alpha);
        const std::int32_t top    = area.top() + ((surface.edges & kTopEdge) != 0U ? width : 0);
        const std::int32_t bottom = area.bottom() - ((surface.edges & kBottomEdge) != 0U ? width : 0);
        if ((surface.edges & kLeftEdge) != 0U)
            canvas.fill(Rect::from_edges(area.left(), top, area.left() + width, bottom), color, alpha);
        if ((surface.edges & kRightEdge) != 0U)
            canvas.fill(Rect::from_edges(area.right() - width, top, area.right(), bottom), color, alpha);
    }

}  // namespace

Radii surface_radii(const Surface& surface, Rect area)
{
    const std::int32_t radius = radius_on(surface, area);
    return { (surface.corners & kTopLeft) != 0U ? radius : 0, (surface.corners & kTopRight) != 0U ? radius : 0,
             (surface.corners & kBottomRight) != 0U ? radius : 0, (surface.corners & kBottomLeft) != 0U ? radius : 0 };
}

Rect surface_reach(const Surface& surface, Rect area)
{
    if (surface.shadow_alpha == 0U)
        return area;
    const Rect shadow = area.translated(0, surface.shadow_y).inset(-(surface.shadow_blur / 2 + 1));
    return unite(area, shadow);
}

void draw_surface(Canvas& canvas, const Surface& surface, Rect area, Alpha opacity, Color accent)
{
    if (area.empty() || opacity == 0U || !canvas.touches(surface_reach(surface, area)))
        return;
    const Radii radii = surface_radii(surface, area);
    if (surface.shadow_alpha != 0U)
        canvas.shadow(area.translated(0, surface.shadow_y), radii, surface.shadow_blur,
                      (surface.accent & kAccentShadow) != 0U ? accent : surface.shadow,
                      multiply(surface.shadow_alpha, opacity));
    if (surface.fill_alpha != 0U)
        canvas.fill_round(area, radii, (surface.accent & kAccentFill) != 0U ? accent : surface.fill,
                          multiply(surface.fill_alpha, opacity));
    if (surface.stroke_alpha == 0U || surface.stroke_width == 0U)
        return;
    const Alpha stroke = multiply(surface.stroke_alpha, opacity);
    const Color color  = (surface.accent & kAccentStroke) != 0U ? accent : surface.stroke;
    if (surface.edges != kAllEdges && radius_on(surface, area) == 0)
        stroke_edges(canvas, surface, color, area, stroke);
    else
        canvas.stroke_round(area, radii, surface.stroke_width, color, stroke);
}

}  // namespace brick::ui
