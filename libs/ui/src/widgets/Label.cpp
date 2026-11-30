#include "brick/ui/widgets/Label.h"

namespace brick::ui
{

Label::Label(const char* text, TextStyle style, Paint ink, Align align)
    : text_(text != nullptr ? text : ""), ink_(ink), style_(style), align_(align)
{
}

void Label::set_text(const char* text)
{
    text_ = text != nullptr ? text : "";
    invalidate();
    relayout();
}

void Label::set_style(TextStyle style)
{
    style_ = style;
    invalidate();
    relayout();
}

void Label::set_font(const Font* font)
{
    if (font == font_override_)
        return;
    invalidate();
    font_override_ = font;
    invalidate();
    relayout();
}

void Label::set_ink(Paint ink)
{
    ink_ = ink;
    invalidate();
}

const Font* Label::font_(const Theme& theme) const
{
    return font_override_ != nullptr ? font_override_ : brick::ui::font(theme.fonts, style_);
}

Size Label::natural_size(const Theme& theme) const
{
    const Font* const font = font_(theme);
    if (font == nullptr)
        return {};
    return { static_cast<std::int16_t>(Canvas::text_width(*font, text_)),
             static_cast<std::int16_t>(font->line_height) };
}

void Label::set_align(Align align)
{
    align_ = align;
    invalidate();
}

Rect Label::reach(const Theme& theme, Rect area) const
{
    // A frame lower than the line: the text stands out above and below it.
    const Font* const font = font_(theme);
    if (font == nullptr || font->line_height <= area.h)
        return area;
    const std::int32_t top = area.top() + (area.h - font->line_height) / 2;
    return Rect::from_edges(area.left(), top, area.right(), top + font->line_height);
}

void Label::draw(const DrawContext& context)
{
    const Font* const font = font_(context.theme);
    if (font == nullptr || text_[0] == '\0')
        return;
    const Rect&        area = context.area;
    const std::int32_t x    = align_ == Align::left   ? area.left() :
                              align_ == Align::center ? area.left() + area.w / 2 :
                                                        area.right();
    context.canvas.text(x, area.top() + (area.h - font->line_height) / 2, *font, context.paint(ink_), text_, area.w,
                        align_, context.opacity);
}

}  // namespace brick::ui
