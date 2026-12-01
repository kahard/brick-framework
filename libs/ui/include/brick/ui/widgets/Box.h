#pragma once

#include <cstdint>

#include "brick/ui/Surface.h"
#include "brick/ui/Widget.h"

namespace brick::ui
{

/// Which of the theme's surfaces a Box shows.
enum class SurfaceRole : std::uint8_t
{
    none,  ///< nothing: a group that holds and moves other widgets
    page,
    bar,
    sheet,
    card,
    popup,
    badge,
};

const Surface& theme_surface(const Theme& theme, SurfaceRole role);

/// A rectangle of the theme (a bar, a card, a page) holding other widgets.
class Box final : public Widget
{
public:
    explicit Box(SurfaceRole role = SurfaceRole::none) : role_(role) {}

    SurfaceRole role() const { return role_; }
    void        set_role(SurfaceRole role);
    /// Its own surface instead of the theme's; nullptr: the theme's again.
    void set_surface(const Surface* surface);

protected:
    void draw(const DrawContext& context) override;
    Rect reach(const Theme& theme, Rect area) const override;
    bool opaque(const Theme& theme) const override;

private:
    const Surface& surface_(const Theme& theme) const;

    const Surface* surface_override_ = nullptr;
    SurfaceRole    role_;
};

}  // namespace brick::ui
