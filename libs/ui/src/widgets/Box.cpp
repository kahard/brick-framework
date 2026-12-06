#include "brick/ui/widgets/Box.h"

namespace brick::ui
{

namespace
{

    constexpr Surface kNothing{};

}  // namespace

const Surface& theme_surface(const Theme& theme, SurfaceRole role)
{
    switch (role)
    {
        case SurfaceRole::page:
            return theme.page;
        case SurfaceRole::bar:
            return theme.bar;
        case SurfaceRole::sheet:
            return theme.sheet;
        case SurfaceRole::card:
            return theme.card;
        case SurfaceRole::popup:
            return theme.popup;
        case SurfaceRole::badge:
            return theme.badge;
        case SurfaceRole::none:
            break;
    }
    return kNothing;
}

void Box::set_role(SurfaceRole role)
{
    if (role == role_)
        return;
    invalidate();
    role_ = role;
    invalidate();
}

void Box::set_surface(const Surface* surface)
{
    if (surface == surface_override_)
        return;
    invalidate();
    surface_override_ = surface;
    invalidate();
}

void Box::set_layout(const Layout* layout)
{
    if (layout == layout_)
        return;
    layout_ = layout;
    relayout();
}

void Box::draw(const DrawContext& context)
{
    draw_surface(context.canvas, surface_(context.theme), context.area, context.opacity, context.accent);
}

Rect Box::reach(const Theme& theme, Rect area) const
{
    return surface_reach(surface_(theme), area);
}

bool Box::opaque(const Theme& theme) const
{
    return surface_(theme).opaque();
}

const Surface& Box::surface_(const Theme& theme) const
{
    return surface_override_ != nullptr ? *surface_override_ : theme_surface(theme, role_);
}

}  // namespace brick::ui
