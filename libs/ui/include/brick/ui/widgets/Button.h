#pragma once

#include <cstdint>

#include "brick/ui/Image.h"
#include "brick/ui/Theme.h"
#include "brick/ui/Widget.h"

namespace brick::ui
{

/// Which of the theme's buttons it is.
enum class ButtonRole : std::uint8_t
{
    icon,     ///< an icon on the bar: drawn only when pressed or on
    primary,  ///< the main one (play)
    tonal,    ///< a button with text
};

const ButtonStyle& theme_button(const Theme& theme, ButtonRole role);

/// An icon, a text or both, centred. A tap clicks it; a button that toggles
/// is switched on or off by the tap too (selected()).
class Button final : public Widget
{
public:
    explicit Button(ButtonRole role = ButtonRole::icon, const Image* icon = nullptr, const char* text = nullptr);

    void set_role(ButtonRole role);
    void set_icon(const Image* icon);
    /// The text is the application's: set it again after changing it in place.
    void set_text(const char* text);
    bool selected() const { return selected_; }
    void set_selected(bool selected);
    void set_toggles(bool toggles) { toggles_ = toggles; }

protected:
    void  draw(const DrawContext& context) override;
    Rect  reach(const Theme& theme, Rect area) const override;
    Event release(Point point, bool inside) override;
    /// The theme's size for it, wider when its text needs it.
    Size natural_size(const Theme& theme) const override;

private:
    static constexpr std::int32_t kGap     = 8;  ///< between the icon and the text
    static constexpr std::int32_t kPadding = 12;

    void content_(const DrawContext& context, Color color) const;

    const Image* icon_;
    const char*  text_;
    ButtonRole   role_;
    bool         selected_ = false;
    bool         toggles_  = false;
};

}  // namespace brick::ui
