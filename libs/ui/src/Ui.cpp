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
    // A page part of the way in or out covers only part of what is drawn:
    // each strip on its own, so under the page nothing is drawn.
    std::array<Rect, kStrips> strips{};
    std::size_t               cover = 0;
    const std::size_t         count = split_(target, strips, cover);
    if (count == 1)
    {
        paint_(canvas, target, cover);
        return;
    }
    for (std::size_t index = 0; index < count; ++index)
    {
        canvas.set_clip(strips[index]);
        paint_(canvas, strips[index], cover_(strips[index]));
    }
    canvas.set_clip(target);
}

std::size_t Ui::split_(Rect area, std::array<Rect, kStrips>& strips, std::size_t& cover)
{
    // The last widget that covers all of the area with opaque pixels, and
    // above it the largest opaque part that spans all of its height (a page
    // moved sideways) or width (moved up or down).
    cover = 0;
    Rect         best{};
    std::int32_t best_pixels = 0;
    TreeWalk     walk(*this, area);
    while (walk.next())
    {
        if (walk.step() != TreeWalk::Step::enter || walk.opacity() != kOpaque || !walk.enabled())
            continue;
        const Rect seen = intersect(intersect(walk.frame(), walk.clip()), area);
        const bool tall = !seen.empty() && seen.y == area.y && seen.h == area.h;
        const bool wide = !seen.empty() && seen.x == area.x && seen.w == area.w;
        if (!tall && !wide)
            continue;
        const std::int32_t pixels = static_cast<std::int32_t>(seen.w) * seen.h;
        if ((tall && wide) || pixels > best_pixels)
            if (walk.widget().opaque(*theme_))
            {
                best        = seen;
                best_pixels = tall && wide ? 0 : pixels;
                cover       = tall && wide ? walk.index() : cover;
            }
    }
    // Small strips are not worth drawing what crosses them more than once.
    strips[0] = area;
    if (best_pixels == 0 || best_pixels * kStripShare < static_cast<std::int32_t>(area.w) * area.h)
        return 1;
    const bool                      tall  = best.h == area.h;
    const std::array<Rect, kStrips> parts = {
        tall ? Rect::from_edges(area.left(), area.top(), best.left(), area.bottom()) :
               Rect::from_edges(area.left(), area.top(), area.right(), best.top()),
        best,
        tall ? Rect::from_edges(best.right(), area.top(), area.right(), area.bottom()) :
               Rect::from_edges(area.left(), best.bottom(), area.right(), area.bottom()),
    };
    std::size_t count = 0;
    for (const Rect& part : parts)
        if (!part.empty())
            strips[count++] = part;
    return count;
}

void Ui::paint_(Canvas& canvas, Rect target, std::size_t start)
{
    bool reached = start == 0;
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
