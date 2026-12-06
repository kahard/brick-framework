#include "brick/ui/widgets/Button.h"

#include "brick/ui/Canvas.h"
#include "brick/ui/Surface.h"

namespace brick::ui
{

const ButtonStyle& theme_button(const Theme& theme, ButtonRole role)
{
    switch (role)
    {
        case ButtonRole::primary:
            return theme.primary_button;
        case ButtonRole::tonal:
            return theme.tonal_button;
        case ButtonRole::icon:
            break;
    }
    return theme.icon_button;
}

Button::Button(ButtonRole role, const Image* icon, const char* text) : icon_(icon), text_(text), role_(role)
{
    set_touchable(true);
}

void Button::set_role(ButtonRole role)
{
    if (role == role_)
        return;
    invalidate();
    role_ = role;
    invalidate();
}

void Button::set_icon(const Image* icon)
{
    if (icon == icon_)
        return;
    icon_ = icon;
    invalidate();
}

void Button::set_text(const char* text)
{
    text_ = text;
    invalidate();
    relayout();
}

void Button::set_selected(bool selected)
{
    if (selected == selected_)
        return;
    selected_ = selected;
    invalidate();
}

void Button::draw(const DrawContext& context)
{
    const ButtonStyle& style   = theme_button(context.theme, role_);
    const bool         held    = pressed();
    const Surface&     surface = held ? style.pressed : selected_ ? style.selected : style.normal;
    const Rect         shape   = held ? context.area.inset(style.press_inset) : context.area;
    draw_surface(context.canvas, surface, shape, context.opacity, context.accent);
    content_(context, held ? style.content_pressed : selected_ ? style.content_selected : style.content);
}

void Button::content_(const DrawContext& context, Color color) const
{
    const Rect&        area     = context.area;
    const Font* const  font     = text_ != nullptr && text_[0] != '\0' ? context.theme.fonts.label : nullptr;
    const bool         has_icon = icon_ != nullptr && icon_->valid();
    const std::int32_t icon_w   = has_icon ? icon_->width : 0;
    const std::int32_t text_w   = font != nullptr ? Canvas::text_width(*font, text_) : 0;
    const std::int32_t gap      = icon_w != 0 && text_w != 0 ? kGap : 0;
    const std::int32_t room     = area.w - (font != nullptr ? 2 * kPadding : 0);
    const std::int32_t wanted   = icon_w + gap + text_w;
    const std::int32_t total    = wanted < room ? wanted : room;
    const std::int32_t x        = area.left() + (area.w - total) / 2;
    if (has_icon)
        context.canvas.draw(x, area.top() + (area.h - icon_->height) / 2, *icon_, color, context.opacity);
    if (font != nullptr)
        context.canvas.text(x + icon_w + gap, area.top() + (area.h - font->line_height) / 2, *font, color, text_,
                            total - icon_w - gap, Align::left, context.opacity);
}

Size Button::natural_size(const Theme& theme) const
{
    const ButtonStyle& style    = theme_button(theme, role_);
    const Font* const  font     = text_ != nullptr && text_[0] != '\0' ? theme.fonts.label : nullptr;
    const bool         has_icon = icon_ != nullptr && icon_->valid();
    const std::int32_t icon_w   = has_icon ? icon_->width : 0;
    const std::int32_t text_w   = font != nullptr ? Canvas::text_width(*font, text_) : 0;
    const std::int32_t content =
        icon_w + (icon_w != 0 && text_w != 0 ? kGap : 0) + text_w + (font != nullptr ? 2 * kPadding : 0);
    return { static_cast<std::int16_t>(content > style.width ? content : style.width),
             static_cast<std::int16_t>(style.height) };
}

Rect Button::reach(const Theme& theme, Rect area) const
{
    const ButtonStyle& style = theme_button(theme, role_);
    return unite(surface_reach(style.normal, area),
                 unite(surface_reach(style.pressed, area), surface_reach(style.selected, area)));
}

Event Button::release(Point point, bool inside)
{
    (void)point;
    if (!inside)
        return Event::none;
    if (toggles_)
        set_selected(!selected_);
    return Event::clicked;
}

}  // namespace brick::ui
