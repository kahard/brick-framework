#pragma once

#include <cstdint>

#include "brick/ui/Surface.h"
#include "brick/ui/Theme.h"
#include "brick/ui/Widget.h"

namespace brick::ui
{

/// A level between a minimum and a maximum (a download, a battery, a
/// brightness shown but not set): the track filled up to the value from the
/// left. Rounded ends by default.
class Bar final : public Widget
{
public:
    explicit Bar(std::int32_t min = 0, std::int32_t max = 100);

    std::int32_t value() const { return value_; }
    void         set_value(std::int32_t value);
    void         set_range(std::int32_t min, std::int32_t max);
    void         set_fill(Paint fill);
    void         set_track(Paint track);
    void         set_radius(std::uint8_t radius);

protected:
    void draw(const DrawContext& context) override;

private:
    std::int32_t min_;
    std::int32_t max_;
    std::int32_t value_;
    Paint        fill_   = Ink::accent;
    Paint        track_  = Ink::track;
    std::uint8_t radius_ = kPill;
};

}  // namespace brick::ui
