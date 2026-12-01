#pragma once

#include <cstdint>

#include "brick/ui/Widget.h"

namespace brick::ui
{

/// A row of choices of equal width (the zoom: 1x, 1.5x, 2x, 4x); the chosen
/// one is marked, a tap on another chooses it (changed) and the mark moves
/// there with the theme's motion. The labels are the application's.
class Segmented final : public Widget
{
public:
    Segmented(const char* const* labels, std::uint8_t count);

    std::uint8_t selected() const { return selected_; }
    /// animated: the mark moves there (in a Ui); otherwise it jumps.
    void         set_selected(std::uint8_t index, bool animated = false);
    std::uint8_t count() const { return count_; }

protected:
    void         draw(const DrawContext& context) override;
    Rect         reach(const Theme& theme, Rect area) const override;
    Event        release(Point point, bool inside) override;
    std::int32_t motion_value() const override { return mark_; }
    void         set_motion_value(std::int32_t value) override;

private:
    static constexpr std::int32_t kSegment = 256;  ///< mark_ per choice

    const char* const* labels_;
    std::int32_t       mark_ = 0;  ///< where the mark is: the chosen index times kSegment
    std::uint8_t       count_;
    std::uint8_t       selected_ = 0;
};

}  // namespace brick::ui
