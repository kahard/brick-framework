#pragma once

#include <cstdint>

#include "brick/ui/Widget.h"

namespace brick::ui
{

/// A row of choices of equal width (the zoom: 1x, 1.5x, 2x, 4x); the chosen
/// one is marked, a tap on another chooses it (changed). The labels are the
/// application's.
class Segmented final : public Widget
{
public:
    Segmented(const char* const* labels, std::uint8_t count);

    std::uint8_t selected() const { return selected_; }
    void         set_selected(std::uint8_t index);
    std::uint8_t count() const { return count_; }

protected:
    void  draw(const DrawContext& context) override;
    Event release(Point point, bool inside) override;

private:
    const char* const* labels_;
    std::uint8_t       count_;
    std::uint8_t       selected_ = 0;
};

}  // namespace brick::ui
