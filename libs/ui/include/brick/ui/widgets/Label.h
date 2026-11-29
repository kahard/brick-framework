#pragma once

#include "brick/ui/Canvas.h"
#include "brick/ui/Theme.h"
#include "brick/ui/Widget.h"

namespace brick::ui
{

/// One line of text, in the middle of the frame's height; cut with an
/// ellipsis when wider than the frame. The text is the application's: it
/// stays where it is (set_text() again after changing it in place).
class Label final : public Widget
{
public:
    explicit Label(const char* text = "", TextStyle style = TextStyle::body, Ink ink = Ink::text,
                   Align align = Align::left);

    const char* text() const { return text_; }
    void        set_text(const char* text);
    void        set_style(TextStyle style);
    void        set_ink(Ink ink);
    void        set_align(Align align);

protected:
    void draw(const DrawContext& context) override;
    Rect reach(const Theme& theme, Rect area) const override;

private:
    const char* text_;
    TextStyle   style_;
    Ink         ink_;
    Align       align_;
};

}  // namespace brick::ui
