#pragma once

#include "brick/ui/Canvas.h"
#include "brick/ui/Theme.h"
#include "brick/ui/Widget.h"

namespace brick::ui
{

/// One line of text, in the middle of the frame's height; cut with an
/// ellipsis when wider than the frame. The text is the application's: it
/// stays where it is (set_text() again after changing it in place). Sized by
/// its content, it is as wide as the text and as high as the line.
class Label final : public Widget
{
public:
    explicit Label(const char* text = "", TextStyle style = TextStyle::body, Paint ink = Ink::text,
                   Align align = Align::left);

    const char* text() const { return text_; }
    void        set_text(const char* text);
    void        set_style(TextStyle style);
    /// A font instead of the theme's for the style (a big number); nullptr: the theme's.
    void set_font(const Font* font);
    void set_ink(Paint ink);
    void set_align(Align align);

protected:
    void draw(const DrawContext& context) override;
    Rect reach(const Theme& theme, Rect area) const override;
    Size natural_size(const Theme& theme) const override;

private:
    const Font* font_(const Theme& theme) const;

    const char* text_;
    const Font* font_override_ = nullptr;
    Paint       ink_;
    TextStyle   style_;
    Align       align_;
};

}  // namespace brick::ui
