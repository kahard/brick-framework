#include "brick/ui/Ui.h"

#include <array>

#include "brick/ui/LayoutPass.h"
#include "brick/ui/TreeWalk.h"

namespace brick::ui
{

using brick::interfaces::display::TouchPoint;
using brick::interfaces::display::TouchState;

Ui::Ui(const Theme& theme, std::int32_t width, std::int32_t height) : theme_(&theme)
{
    set_(kRoot, true);
    set_frame({ 0, 0, static_cast<std::int16_t>(width), static_cast<std::int16_t>(height) });
}

void Ui::set_theme(const Theme& theme)
{
    theme_ = &theme;
    add_dirty(frame());
    layout_due_ = true;  // fonts and sizes of the new theme
}

void Ui::layout()
{
    if (!layout_due_)
        return;
    layout_due_ = false;
    LayoutPass::run(*this, *theme_);
}

void Ui::set_background(bool shown)
{
    if (shown == background_)
        return;
    background_ = shown;
    add_dirty(frame());
}

void Ui::add_dirty(Rect area)
{
    dirty_.add(intersect(area, frame()));
}

void Ui::paint(Canvas& canvas)
{
    const Rect target = canvas.clip();
    if (target.empty())
        return;
    const std::size_t start   = cover_(target);
    bool              reached = start == 0;
    // The accent and the colour of Ink::content go down the tree: per depth,
    // what a widget there gives its children.
    std::array<Color, TreeWalk::kMaxDepth> accents{};
    std::array<Color, TreeWalk::kMaxDepth> contents{};
    TreeWalk                               walk(*this, target);
    while (walk.next())
    {
        const bool        entering = walk.step() == TreeWalk::Step::enter;
        Widget&           widget   = walk.widget();
        const Rect        area     = walk.frame();
        const std::size_t depth    = walk.depth();
        const Alpha       opacity  = walk.enabled() ? walk.opacity() : multiply(walk.opacity(), theme_->disabled);
        const Color       content  = depth == 0 ? theme_->palette.text : contents[depth - 1];
        if (entering)
            accents[depth] = widget.has_(kAccent) ? widget.accent_ :
                             depth == 0           ? theme_->palette.accent :
                                                    accents[depth - 1];
        const DrawContext context{ canvas, *theme_, area, opacity, accents[depth], content };
        if (entering)
        {
            Color given     = content;
            contents[depth] = widget.content_ink(context, given) ? given : content;
        }
        reached = reached || (entering && walk.index() == start);
        if (!reached || !walk.clip().overlaps(widget.reach(*theme_, area)))
            continue;
        canvas.set_clip(walk.clip());
        if (entering)
            widget.draw(context);
        else
            widget.draw_over(context);
    }
    canvas.set_clip(target);
}

std::size_t Ui::cover_(Rect area)
{
    std::size_t cover = 0;
    TreeWalk    walk(*this, area);
    while (walk.next())
        if (walk.step() == TreeWalk::Step::enter && walk.opacity() == kOpaque && walk.enabled()
            && intersect(walk.frame(), walk.clip()).contains(area) && walk.widget().opaque(*theme_))
            cover = walk.index();
    return cover;
}

void Ui::touch(const TouchPoint* points, std::size_t count)
{
    for (std::size_t index = 0; index < count; ++index)
        if (points[index].state != TouchState::released)
        {
            router_.down(*this, { points[index].x, points[index].y }, now_ms_, listener_);
            return;
        }
    router_.up(listener_);
}

Status Ui::poll(brick::interfaces::display::ITouchscreen& touchscreen)
{
    std::array<TouchPoint, kTouchPoints> points{};
    std::size_t                          count  = 0;
    const auto                           status = touchscreen.read(points.data(), points.size(), count);
    if (status == Status::no_data)
        return Status::ok;
    if (!is_ok(status))
        return status;
    touch(points.data(), count < points.size() ? count : points.size());
    return Status::ok;
}

void Ui::tick(std::uint32_t now_ms)
{
    now_ms_ = now_ms;
    router_.tick(now_ms, listener_);
    animator_.tick(now_ms, listener_);
    layout();
}

void Ui::animate(Widget& widget, Property property, std::int32_t target, Motion motion, AnimationEnd end,
                 std::uint16_t delay_ms)
{
    animate_from(widget, property, Animator::value_of(widget, property), target, motion, end, delay_ms);
}

void Ui::animate_from(Widget& widget, Property property, std::int32_t from, std::int32_t target, Motion motion,
                      AnimationEnd end, std::uint16_t delay_ms)
{
    if (widget.ui() != this || (motion.duration_ms == 0U && delay_ms == 0U))
    {
        animator_.cancel(widget, property);
        Animator::apply(widget, property, target);
        Animator::end(widget, end);
        return;
    }
    (void)animator_.start(widget, property, from, target, motion, end, delay_ms, now_ms_);
}

void Ui::draw(const DrawContext& context)
{
    if (background_)
        context.canvas.fill(context.area, context.theme.palette.page);
}

bool Ui::opaque(const Theme& theme) const
{
    (void)theme;
    return background_;
}

}  // namespace brick::ui
