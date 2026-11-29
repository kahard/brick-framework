#pragma once

#include "brick/ui/Image.h"
#include "brick/ui/Widget.h"

namespace brick::ui
{

/// A row of a list: an icon (in a box, where the theme has one), a title, a
/// detail line under it, and a mark at the right end when it is the chosen
/// one. A tap clicks it. The texts and images are the application's.
class ListItem final : public Widget
{
public:
    explicit ListItem(const char* title = "", const char* detail = nullptr, const Image* icon = nullptr);

    void set_title(const char* title);
    void set_detail(const char* detail);
    void set_icon(const Image* icon);
    /// Shown at the right end while selected.
    void set_mark(const Image* mark);
    bool selected() const { return selected_; }
    void set_selected(bool selected);

protected:
    void  draw(const DrawContext& context) override;
    Rect  reach(const Theme& theme, Rect area) const override;
    Event release(Point point, bool inside) override;

private:
    /// Draws the icon; returns where the text starts.
    std::int32_t draw_icon_(const DrawContext& context) const;
    void         draw_texts_(const DrawContext& context, std::int32_t left, std::int32_t right) const;

    const char*  title_;
    const char*  detail_;
    const Image* icon_;
    const Image* mark_     = nullptr;
    bool         selected_ = false;
};

}  // namespace brick::ui
