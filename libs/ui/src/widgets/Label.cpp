#include "brick/ui/widgets/Label.h"

namespace brick::ui
{

Label::Label(const char* text, TextStyle style, Ink ink, Align align)
    : text_(text != nullptr ? text : ""), style_(style), ink_(ink), align_(align)
{
}

void Label::set_text(const char* text)
{
    text_ = text != nullptr ? text : "";
    invalidate();
}

void Label::set_style(TextStyle style)
{
    style_ = style;
    invalidate();
}

void Label::set_ink(Ink ink)
{
    ink_ = ink;
    invalidate();
}

void Label::set_align(Align align)
{
    align_ = align;
    invalidate();
}

Rect Label::reach(const Theme& theme, Rect area) const
{
    // A frame lower than the line: the text stands out above and below it.
    const Font* const font = brick::ui::font(theme.fonts, style_);
    if (font == nullptr || font->line_height <= area.h)
        return area;
    const std::int32_t top = area.top() + (area.h - font->line_height) / 2;
    return Rect::from_edges(area.left(), top, area.right(), top + font->line_height);
}

void Label::draw(const DrawContext& context)
{
    const Font* const font = brick::ui::font(context.theme.fonts, style_);
    if (font == nullptr || text_[0] == '\0')
        return;
    const Rect&        area = context.area;
    const std::int32_t x    = align_ == Align::left   ? area.left() :
                              align_ == Align::center ? area.left() + area.w / 2 :
                                                        area.right();
    context.canvas.text(x, area.top() + (area.h - font->line_height) / 2, *font, ink(context.theme.palette, ink_),
                        text_, area.w, align_, context.opacity);
}

}  // namespace brick::ui
