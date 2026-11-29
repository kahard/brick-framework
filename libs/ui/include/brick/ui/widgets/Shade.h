#pragma once

#include <cstdint>

#include "brick/ui/Widget.h"

namespace brick::ui
{

enum class ShadeSide : std::uint8_t
{
    top,     ///< dark at the top, clear at the bottom
    bottom,  ///< clear at the top, dark at the bottom
};

/// The dark gradient behind a bar over a picture, where the theme has one
/// (Theme::shades; the sizes are Theme::top_shade_height and so on).
class Shade final : public Widget
{
public:
    explicit Shade(ShadeSide side = ShadeSide::top) : side_(side) {}

protected:
    void draw(const DrawContext& context) override;

private:
    ShadeSide side_;
};

}  // namespace brick::ui
