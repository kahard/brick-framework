#pragma once

#include "brick/ui/Layout.h"
#include "brick/ui/Theme.h"
#include "brick/ui/Widget.h"

namespace brick::ui
{

/// A container that is a button: whatever it holds (labels, icons, a level,
/// a badge) lies on its surface, and a tap on any of it clicks the
/// container. Children with Ink::content take the colour of its state, so a
/// whole tile lights up when it is pressed or selected; its accent
/// (set_accent) colours them and the parts of its surfaces marked kAccent*.
/// Children sit at their anchors, or it arranges them (set_layout).
class Pressable final : public Widget
{
public:
    /// style: nullptr for the theme's tile.
    explicit Pressable(const TileStyle* style = nullptr);

    void set_style(const TileStyle* style);
    void set_layout(const Layout* layout);
    bool selected() const { return selected_; }
    void set_selected(bool selected);
    /// A tap switches it on and off (selected()).
    void set_toggles(bool toggles) { toggles_ = toggles; }
    /// A finger held on it gives Event::held, and no click. While the finger
    /// stays, the tile fills with its accent from the bottom up, outline
    /// first, so it shows that holding does something before it happens.
    void set_holds(bool holds);

protected:
    void          draw(const DrawContext& context) override;
    Rect          reach(const Theme& theme, Rect area) const override;
    Event         press(Point point) override;
    Event         release(Point point, bool inside) override;
    Event         hold() override;
    void          holding(std::uint16_t permille) override;
    const Layout* arrangement() const override { return layout_; }
    bool          content_ink(const DrawContext& context, Color& color) const override;

private:
    /// The fill is shown from this far into the hold (thousandths), so a tap
    /// does not flash, and grows in this many steps up to the hold.
    static constexpr std::uint16_t kHoldShownFrom = 300;
    static constexpr std::uint8_t  kHoldSteps     = 24;
    static constexpr Alpha         kHoldAlpha     = 0x50;
    static constexpr std::int32_t  kHoldStroke    = 3;

    void             draw_hold_(const DrawContext& context, const Surface& surface, Rect area) const;
    const TileStyle& style_(const Theme& theme) const
    {
        return style_override_ != nullptr ? *style_override_ : theme.tile;
    }

    const TileStyle* style_override_ = nullptr;
    const Layout*    layout_         = nullptr;
    bool             selected_       = false;
    bool             toggles_        = false;
    bool             holds_          = false;
    bool             held_           = false;
    std::uint8_t     hold_step_      = 0;  ///< 0: no fill; kHoldSteps: full
};

}  // namespace brick::ui
