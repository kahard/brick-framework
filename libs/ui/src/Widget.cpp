#include "brick/ui/Widget.h"

#include "brick/ui/TreeWalk.h"
#include "brick/ui/Ui.h"

namespace brick::ui
{

namespace
{

    /// Larger than any screen: a walk that cuts nothing off.
    constexpr Rect kEverywhere{ -16384, -16384, 32767, 32767 };

}  // namespace

Widget::~Widget()
{
    for (Widget* child = first_; child != nullptr;)
    {
        Widget* const next = child->next_;
        child->parent_     = nullptr;
        child->next_       = nullptr;
        child              = next;
    }
    first_ = nullptr;
    last_  = nullptr;
    remove();
}

void Widget::add(Widget& child)
{
    for (const Widget* above = this; above != nullptr; above = above->parent_)
        if (above == &child)
            return;  // a widget cannot hold itself
    child.remove();
    child.parent_ = this;
    child.next_   = nullptr;
    if (last_ != nullptr)
        last_->next_ = &child;
    else
        first_ = &child;
    last_ = &child;
    child.invalidate();
}

void Widget::remove()
{
    Widget* const parent = parent_;
    if (parent == nullptr)
        return;
    invalidate();
    if (Ui* const owner = ui(); owner != nullptr)
        owner->forget_animations_(*this);
    Widget* before = nullptr;
    for (Widget* sibling = parent->first_; sibling != this; sibling = sibling->next_)
        before = sibling;
    if (before == nullptr)
        parent->first_ = next_;
    else
        before->next_ = next_;
    if (parent->last_ == this)
        parent->last_ = before;
    parent_ = nullptr;
    next_   = nullptr;
}

void Widget::set_frame(Rect frame)
{
    if (frame == frame_)
        return;
    invalidate();
    frame_ = frame;
    invalidate();
}

void Widget::set_position(std::int32_t x, std::int32_t y)
{
    set_frame({ static_cast<std::int16_t>(x), static_cast<std::int16_t>(y), frame_.w, frame_.h });
}

void Widget::set_size(std::int32_t width, std::int32_t height)
{
    set_frame({ frame_.x, frame_.y, static_cast<std::int16_t>(width), static_cast<std::int16_t>(height) });
}

void Widget::set_offset(std::int32_t dx, std::int32_t dy)
{
    if (dx == offset_.x && dy == offset_.y)
        return;
    invalidate();
    offset_ = { static_cast<std::int16_t>(dx), static_cast<std::int16_t>(dy) };
    invalidate();
}

void Widget::set_scroll(std::int32_t x, std::int32_t y)
{
    if (x == scroll_.x && y == scroll_.y)
        return;
    invalidate();
    scroll_ = { static_cast<std::int16_t>(x), static_cast<std::int16_t>(y) };
    invalidate();
}

void Widget::set_opacity(Alpha opacity)
{
    if (opacity == opacity_)
        return;
    invalidate();
    opacity_ = opacity;
    invalidate();
}

void Widget::set_visible(bool visible)
{
    if (visible == this->visible())
        return;
    if (!visible)
        invalidate();
    set_(kVisible, visible);
    if (visible)
        invalidate();
}

void Widget::set_enabled(bool enabled)
{
    if (enabled == this->enabled())
        return;
    set_(kEnabled, enabled);
    invalidate();
}

void Widget::set_clips(bool clips)
{
    if (clips == this->clips())
        return;
    invalidate();
    set_(kClips, clips);
    invalidate();
}

void Widget::set_pressed_(bool pressed)
{
    if (pressed == this->pressed())
        return;
    set_(kPressed, pressed);
    invalidate();
}

void Widget::invalidate()
{
    mark_(nullptr);
}

void Widget::invalidate(Rect part)
{
    mark_(&part);
}

Ui* Widget::ui() const
{
    const Widget* top = this;
    while (top->parent_ != nullptr)
        top = top->parent_;
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-static-cast-downcast): only a Ui is a root
    return top->has_(kRoot) ? const_cast<Ui*>(static_cast<const Ui*>(top)) : nullptr;
}

Rect Widget::screen_frame() const
{
    Point origin;
    Rect  clip;
    bool  clipped = false;
    (void)locate_(origin, clip, clipped);
    return frame_.translated(origin.x + offset_.x, origin.y + offset_.y);
}

Ui* Widget::locate_(Point& origin, Rect& clip, bool& clipped) const
{
    // Coordinates relative to the content of the ancestor reached so far.
    std::int32_t  x      = 0;
    std::int32_t  y      = 0;
    bool          shown  = visible();
    const Widget* widget = this;
    clipped              = false;
    for (const Widget* above = parent_; above != nullptr; widget = above, above = above->parent_)
    {
        shown = shown && above->visible() && above->opacity_ != 0U;
        if (above->clips())
        {
            const Rect frame{ above->scroll_.x, above->scroll_.y, above->frame_.w, above->frame_.h };
            clip    = clipped ? intersect(clip, frame) : frame;
            clipped = true;
        }
        const std::int32_t dx = above->frame_.x + above->offset_.x - above->scroll_.x;
        const std::int32_t dy = above->frame_.y + above->offset_.y - above->scroll_.y;
        x += dx;
        y += dy;
        clip = clip.translated(dx, dy);
    }
    origin = { static_cast<std::int16_t>(x), static_cast<std::int16_t>(y) };
    if (!shown || !widget->has_(kRoot))
        return nullptr;
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-static-cast-downcast): only a Ui is a root
    return const_cast<Ui*>(static_cast<const Ui*>(widget));
}

void Widget::mark_(const Rect* part)
{
    Point     origin;
    Rect      clip;
    bool      clipped = false;
    Ui* const ui      = locate_(origin, clip, clipped);
    if (ui == nullptr)
        return;
    Rect area;
    if (part != nullptr)
        area = part->translated(origin.x + frame_.x + offset_.x, origin.y + frame_.y + offset_.y);
    else
    {
        // This widget and its children, shadows included: a walk from it
        // gives the frames relative to its parent's content.
        TreeWalk walk(*this, kEverywhere);
        while (walk.next())
            if (walk.step() == TreeWalk::Step::enter)
                area = unite(area, intersect(walk.widget().reach(ui->theme(), walk.frame()), walk.clip()));
        area = area.translated(origin.x, origin.y);
    }
    ui->add_dirty(clipped ? intersect(area, clip) : area);
}

}  // namespace brick::ui
