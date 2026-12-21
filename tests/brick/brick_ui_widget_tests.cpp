#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <utility>
#include <vector>

#include "brick/interfaces/display/IDisplayDevice.h"
#include "brick/interfaces/display/IFrameBufferDisplay.h"
#include "brick/mocks/Fakes.h"
#include "brick/ui/Canvas.h"
#include "brick/ui/DirtyRegion.h"
#include "brick/ui/DisplayOutput.h"
#include "brick/ui/FrameBufferOutput.h"
#include "brick/ui/TreeWalk.h"
#include "brick/ui/Ui.h"
#include "brick/ui/themes/Glass.h"
#include "brick/ui/themes/Minimal.h"
#include "brick/ui/themes/Tonal.h"
#include "brick/ui/widgets/Box.h"
#include "brick/ui/widgets/Button.h"
#include "brick/ui/widgets/Label.h"
#include "brick/ui/widgets/ListItem.h"
#include "brick/ui/widgets/Scrim.h"
#include "brick/ui/widgets/ScrollView.h"
#include "brick/ui/widgets/Segmented.h"
#include "brick/ui/widgets/Shade.h"
#include "brick/ui/widgets/Slider.h"
#include "brick/ui/widgets/Switch.h"

namespace
{

using namespace brick::ui;  // NOLINT(google-build-using-namespace): a test of the whole library
using brick::interfaces::display::DisplayRect;
using brick::interfaces::display::DisplaySize;
using brick::interfaces::display::PixelBuffer;
using brick::interfaces::display::PixelFormat;
using brick::interfaces::display::TouchPoint;
using brick::interfaces::display::TouchState;
using brick::interfaces::display::WritablePixelBuffer;

constexpr std::int32_t kWidth  = 64;
constexpr std::int32_t kHeight = 48;
constexpr Color        kWhite  = 0xFFFF;
constexpr Color        kBlack  = 0x0000;

// A tiny font: ' ', '?' and 'A'.
constexpr std::uint8_t kFontData[] = { 0xF0, 0xFF, 0xFF };
constexpr Glyph      kGlyphs[] = { { 0, 0x20, 0, 0, 0, 0, 2 }, { 0, 0x3F, 1, 1, 0, 0, 2 }, { 1, 0x41, 2, 2, 0, 1, 3 } };
constexpr Font       kFont{ kGlyphs, 3, kFontData, 4, 3 };
constexpr ThemeFonts kFonts{ &kFont, &kFont, &kFont, &kFont };

constexpr Theme kTonal   = themes::tonal(kFonts);
constexpr Theme kGlass   = themes::glass(kFonts);
constexpr Theme kMinimal = themes::minimal(kFonts);

struct Screen
{
    std::vector<std::uint16_t> pixels = std::vector<std::uint16_t>(kWidth * kHeight, 0x1234);

    Canvas         canvas() { return Canvas(pixels.data(), kWidth, Rect{ 0, 0, kWidth, kHeight }); }
    std::uint16_t& at(int x, int y) { return pixels[static_cast<std::size_t>(y * kWidth + x)]; }
};

/// The whole screen drawn at once.
Screen reference(Ui& ui)
{
    Screen screen;
    Canvas canvas = screen.canvas();
    ui.paint(canvas);
    return screen;
}

int g_order = 0;  // counts draw calls across probes

/// A widget that fills its frame and tells what happened to it.
class Probe final : public Widget
{
public:
    explicit Probe(Color color = kWhite, Alpha alpha = kOpaque, bool opaque = false)
        : color_(color), alpha_(alpha), opaque_(opaque)
    {
    }
    using Widget::set_touchable;

    int      draws = 0, overs = 0, drawn_at = 0, over_at = 0;
    Alpha    seen_opacity = 0;
    Rect     drawn_in{};  // the canvas's clip of the last draw
    DragAxis axis    = DragAxis::none;
    int      presses = 0, drags_seen = 0, releases = 0, cancels = 0;
    Point    last_point{};
    bool     last_inside = false;

protected:
    void draw(const DrawContext& context) override
    {
        ++draws;
        drawn_at     = ++g_order;
        seen_opacity = context.opacity;
        drawn_in     = context.canvas.clip();
        context.canvas.fill(context.area, color_, context.alpha(alpha_));
    }
    void draw_over(const DrawContext& context) override
    {
        (void)context;
        ++overs;
        over_at = ++g_order;
    }
    bool opaque(const Theme& theme) const override
    {
        (void)theme;
        return opaque_;
    }
    DragAxis drags() const override { return axis; }
    Event    press(Point point) override
    {
        ++presses;
        last_point = point;
        return Event::none;
    }
    Event drag(Point point) override
    {
        ++drags_seen;
        last_point = point;
        return Event::none;
    }
    Event release(Point point, bool inside) override
    {
        ++releases;
        last_point  = point;
        last_inside = inside;
        return inside ? Event::clicked : Event::none;
    }
    Event cancel() override
    {
        ++cancels;
        return Event::none;
    }

private:
    Color color_;
    Alpha alpha_;
    bool  opaque_;
};

class Recorder final : public IEventListener
{
public:
    void on_event(Widget& widget, Event event) override { events.emplace_back(&widget, event); }

    std::vector<std::pair<Widget*, Event>> events;
};

void finger(Ui& ui, int x, int y)
{
    TouchPoint point{};
    point.x     = static_cast<std::int16_t>(x);
    point.y     = static_cast<std::int16_t>(y);
    point.state = TouchState::pressed;
    ui.touch(&point, 1);
}

void lift(Ui& ui)
{
    ui.touch(nullptr, 0);
}

void tap(Ui& ui, int x, int y)
{
    finger(ui, x, y);
    lift(ui);
}

void test_themes()
{
    static_assert(!kTonal.shades && kGlass.shades && kMinimal.shades);
    static_assert(kTonal.page.opaque() && kTonal.bar.opaque() && !kTonal.sheet.opaque());
    static_assert(kGlass.bottom_bar_margin == 12 && kGlass.sheet.fill_alpha < kOpaque);
    static_assert(kMinimal.list.icon_box == 0 && kMinimal.segmented.underline == 2);
    static_assert(kTonal.fonts.body == &kFont);
    static_assert(ink(kTonal.palette, Ink::accent) == hex(0xA8C7FA));
    // Every theme draws every widget.
    for (const Theme* theme : { &kTonal, &kGlass, &kMinimal })
    {
        Ui                ui(*theme, kWidth, kHeight);
        Box               sheet(SurfaceRole::sheet);
        Button            button(ButtonRole::primary, nullptr, "A");
        Slider            slider;
        Switch            toggle(true);
        ListItem          item("A", "A");
        const char* const choices[] = { "A", "AA" };
        Segmented         segmented(choices, 2);
        sheet.set_frame({ 0, 20, 64, 28 });
        button.set_frame({ 4, 2, 20, 20 });
        slider.set_frame({ 28, 2, 30, 10 });
        toggle.set_frame({ 28, 12, 30, 14 });
        item.set_frame({ 0, 0, 64, 18 });
        segmented.set_frame({ 0, 0, 40, 18 });
        ui.add(item);
        ui.add(segmented);
        ui.add(sheet);
        sheet.add(button);
        sheet.add(slider);
        sheet.add(toggle);
        const Screen screen = reference(ui);
        assert(screen.pixels[0] != 0x1234);  // the background is drawn
    }
}

void test_theme_options()
{
    // Without options a theme is its own, at compile time too.
    static_assert(themes::glass(kFonts, {}).tile.normal.radius == 18);
    assert(kGlass.tile.normal.fill_alpha == 11 && kGlass.tile.pressed.fill_alpha == 46);
    assert(kGlass.palette.accent == hex(0x4FD1C5) && kGlass.palette.on_accent == hex(0x04211D));
    assert(kTonal.tile.normal.radius == 16 && kTonal.card.radius == 24 && kTonal.tile.normal.fill_alpha == kOpaque);
    assert(kTonal.palette.page == hex(0x12161E) && kTonal.palette.surface == hex(0x1B202B));
    assert(kMinimal.tile.normal.radius == 0 && kMinimal.palette.accent == hex(0xFF8A3D));

    // The radius: the tiles' as asked, the rest in step, pills kept.
    ThemeOptions round;
    round.radius      = 8;
    const Theme glass = themes::glass(kFonts, round);
    assert(glass.tile.normal.radius == 8 && glass.tile.selected.radius == 8 && glass.card.radius == 8);
    assert(glass.sheet.radius == 10);  // 22 / 18 of the tiles'
    assert(glass.badge.radius == kPill && glass.primary_button.normal.radius == kPill);
    const Theme tonal = themes::tonal(kFonts, round);
    assert(tonal.tile.normal.radius == 8 && tonal.card.radius == 12 && tonal.sheet.radius == 14);
    assert(themes::minimal(kFonts, round).tile.normal.radius == 8);
    round.radius = 0;
    assert(themes::tonal(kFonts, round).card.radius == 0 && themes::glass(kFonts, round).popup.radius == 0);
    round.radius = 100;
    assert(themes::glass(kFonts, round).tile.normal.radius == kMaxThemeRadius);

    // Translucency: 0 % covers, 100 % shows all.
    ThemeOptions clear;
    clear.translucency = 0;
    assert(themes::glass(kFonts, clear).tile.normal.fill_alpha == 64);
    assert(themes::glass(kFonts, clear).tile.pressed.fill_alpha == 99);
    assert(themes::tonal(kFonts, clear).tile.normal.fill_alpha == kOpaque);
    clear.translucency = 50;
    assert(themes::tonal(kFonts, clear).tile.normal.fill_alpha == 128
           && themes::tonal(kFonts, clear).card.fill_alpha == 128);
    clear.translucency = 100;
    assert(themes::glass(kFonts, clear).card.fill_alpha == 0
           && themes::tonal(kFonts, clear).tile.pressed.fill_alpha == 0);

    // An accent: the tonal surfaces take shades of it, the text on it is read.
    ThemeOptions pink;
    pink.has_accent   = true;
    pink.accent       = hex(0xFF8FB8);
    const Theme toned = themes::tonal(kFonts, pink);
    assert(toned.palette.accent == pink.accent && toned.palette.page != kTonal.palette.page);
    assert(red8(toned.palette.surface) > green8(toned.palette.surface));              // pink, not the blue-grey
    assert(toned.palette.on_accent != kWhite && red8(toned.palette.on_accent) < 64);  // dark on a light accent
    ThemeOptions navy;
    navy.has_accent = true;
    navy.accent     = hex(0x1A237E);
    assert(themes::glass(kFonts, navy).palette.on_accent == kWhite);  // white on a dark one
    assert(themes::minimal(kFonts, navy).palette.accent == navy.accent);
    assert(themes::minimal(kFonts, navy).palette.live == navy.accent);

    // The page and the tiles: the person's colours, the steps made from them;
    // the text stays light on dark ones.
    ThemeOptions blue;
    blue.has_page    = true;
    blue.page        = hex(0x0D1626);
    blue.has_surface = true;
    blue.surface     = hex(0x1B2A44);
    const Theme deep = themes::tonal(kFonts, blue);
    assert(deep.palette.page == blue.page && deep.page.fill == blue.page);
    assert(deep.palette.surface == blue.surface && deep.tile.normal.fill == blue.surface
           && deep.bar.fill == blue.surface);
    assert(blue8(deep.palette.raised) > blue8(blue.surface) && deep.palette.raised != blue.surface);  // lighter
    assert(deep.palette.text == kTonal.palette.text);
    const Theme deep_glass = themes::glass(kFonts, blue);
    assert(deep_glass.page.fill == blue.page && deep_glass.tile.normal.fill == blue.surface);
    assert(deep_glass.tile.normal.fill_alpha == 43);  // a coloured veil, 83 % shows through
    assert(deep_glass.tile.normal.stroke == kWhite);
    const Theme deep_minimal = themes::minimal(kFonts, blue);
    assert(deep_minimal.page.fill == blue.page && deep_minimal.tile.normal.fill == blue.surface);
    assert(deep_minimal.tile.normal.fill_alpha == kOpaque && deep_minimal.tile.normal.stroke_alpha == kOpaque);

    // A light page and tiles: dark text, steps darker, black veils on glass.
    ThemeOptions paper;
    paper.has_page    = true;
    paper.page        = hex(0xEEF0F3);
    paper.has_surface = true;
    paper.surface     = hex(0xFFFFFF);
    const Theme light = themes::tonal(kFonts, paper);
    assert(themes::parts::luma(light.palette.text) < 64
           && themes::parts::luma(light.palette.muted) > themes::parts::luma(light.palette.text));
    assert(themes::parts::luma(light.palette.raised) < themes::parts::luma(paper.surface));
    paper.has_surface       = false;
    const Theme light_glass = themes::glass(kFonts, paper);
    assert(light_glass.tile.normal.fill == 0 && light_glass.tile.normal.stroke == 0);  // black veil and hairline
    assert(themes::parts::luma(light_glass.palette.text) < 64);
    assert(themes::parts::luma(themes::minimal(kFonts, paper).palette.text) < 64);

    // Only the page: tonal tiles a step lighter than it.
    ThemeOptions page_only;
    page_only.has_page        = true;
    page_only.page            = hex(0x101010);
    const Theme stepped_tonal = themes::tonal(kFonts, page_only);
    assert(themes::parts::luma(stepped_tonal.palette.surface) > themes::parts::luma(page_only.page));

    // A text colour of the person's goes everywhere, its muted shade too.
    ThemeOptions cream;
    cream.has_text = true;
    cream.text     = hex(0xF3EAD8);
    for (const Theme& theme :
         { themes::tonal(kFonts, cream), themes::glass(kFonts, cream), themes::minimal(kFonts, cream) })
    {
        assert(theme.palette.text == cream.text);
        assert(theme.palette.muted != cream.text);
    }
}

void test_tree()
{
    Box root, a, b, c, d;
    root.add(a);
    root.add(d);
    a.add(b);
    a.add(c);
    assert(root.first_child() == &a && a.next() == &d && d.next() == nullptr && b.parent() == &a);

    // Drawing order, without recursion.
    std::vector<std::pair<Widget*, TreeWalk::Step>> steps;
    TreeWalk                                        walk(root, { 0, 0, 100, 100 });
    while (walk.next())
        steps.emplace_back(&walk.widget(), walk.step());
    const std::vector<std::pair<Widget*, TreeWalk::Step>> expected = {
        { &root, TreeWalk::Step::enter }, { &a, TreeWalk::Step::enter }, { &b, TreeWalk::Step::enter },
        { &b, TreeWalk::Step::leave },    { &c, TreeWalk::Step::enter }, { &c, TreeWalk::Step::leave },
        { &a, TreeWalk::Step::leave },    { &d, TreeWalk::Step::enter }, { &d, TreeWalk::Step::leave },
        { &root, TreeWalk::Step::leave },
    };
    assert(steps == expected);

    // Hidden ones and their children are left out; so is opacity 0.
    a.set_visible(false);
    d.set_opacity(0);
    TreeWalk hidden(root, { 0, 0, 100, 100 });
    int      entered = 0;
    while (hidden.next())
        entered += hidden.step() == TreeWalk::Step::enter ? 1 : 0;
    assert(entered == 1);
    a.set_visible(true);
    d.set_opacity(kOpaque);

    // Removing: the middle, the last, the first.
    Box e;
    a.add(e);
    a.add(e);  // again: it goes to the top
    c.remove();
    assert(a.first_child() == &b && b.next() == &e && e.next() == nullptr);
    e.remove();
    b.remove();
    assert(a.first_child() == nullptr);
    a.add(b);
    assert(a.first_child() == &b);
    b.add(a);  // a cycle is refused
    assert(b.first_child() == nullptr && a.parent() == &root);
    d.add(b);  // moved to another parent
    assert(a.first_child() == nullptr && d.first_child() == &b && b.parent() == &d);

    // A parent destroyed first lets its children go.
    {
        Box parent;
        parent.add(e);
        assert(e.parent() == &parent);
    }
    assert(e.parent() == nullptr);

    // Frames on the screen: offsets and scrolling; clipping.
    Box top, list, row;
    top.set_frame({ 0, 0, 100, 100 });
    list.set_frame({ 10, 5, 30, 20 });
    list.set_offset(1, 1);
    list.set_scroll(0, 3);
    list.set_clips(true);
    row.set_frame({ 2, 2, 50, 10 });
    top.add(list);
    list.add(row);
    assert((row.screen_frame() == Rect{ 13, 5, 50, 10 }));
    TreeWalk frames(top, { 0, 0, 100, 100 });
    while (frames.next())
        if (frames.step() == TreeWalk::Step::enter && &frames.widget() == &row)
            assert((frames.frame() == Rect{ 13, 5, 50, 10 }) && (frames.clip() == Rect{ 11, 6, 30, 20 }));

    // Deeper than kMaxDepth is left out.
    std::vector<Box> chain(TreeWalk::kMaxDepth + 2);
    for (std::size_t index = 1; index < chain.size(); ++index)
        chain[index - 1].add(chain[index]);
    TreeWalk    deep(chain[0], { 0, 0, 1, 1 });
    std::size_t deepest = 0;
    while (deep.next())
        deepest = deep.depth() > deepest ? deep.depth() : deepest;
    assert(deepest == TreeWalk::kMaxDepth - 1);
}

void test_invalidation()
{
    Ui ui(kTonal, kWidth, kHeight);
    assert(ui.dirty().size() == 1 && (ui.dirty()[0] == Rect{ 0, 0, kWidth, kHeight }));
    ui.clear_dirty();

    Box box;
    box.set_frame({ 10, 10, 8, 8 });
    ui.add(box);
    assert(ui.dirty().size() == 1 && (ui.dirty()[0] == Rect{ 10, 10, 8, 8 }));
    ui.clear_dirty();
    box.set_offset(30, 0);  // far: the old place and the new one
    assert(ui.dirty().size() == 2 && ui.dirty().pixels() == 128);
    ui.clear_dirty();
    box.set_offset(0, 0);
    ui.clear_dirty();

    // Children move with their parent; a part of a widget; outside the screen.
    Box child;
    child.set_frame({ 4, 4, 2, 2 });
    box.add(child);
    ui.clear_dirty();
    child.invalidate({ 1, 0, 1, 1 });
    assert(ui.dirty().size() == 1 && (ui.dirty()[0] == Rect{ 15, 14, 1, 1 }));
    ui.clear_dirty();
    box.set_position(60, 44);
    assert((ui.dirty().bounds() == Rect::from_edges(10, 10, kWidth, kHeight)));
    ui.clear_dirty();

    // A clipping parent cuts what its children mark; a hidden one: nothing.
    box.set_clips(true);
    ui.clear_dirty();
    child.set_frame({ 2, 2, 20, 20 });
    assert(ui.dirty().size() == 1 && (ui.dirty()[0] == Rect{ 62, 46, 2, 2 }));
    ui.clear_dirty();
    box.set_visible(false);
    ui.clear_dirty();
    child.set_frame({ 0, 0, 3, 3 });
    assert(ui.dirty().empty());
    box.set_visible(true);
    ui.clear_dirty();

    // A shadow is part of what a widget marks.
    Surface shadowed{};
    shadowed.fill         = kWhite;
    shadowed.fill_alpha   = kOpaque;
    shadowed.shadow_alpha = 100;
    shadowed.shadow_blur  = 6;
    shadowed.shadow_y     = 2;
    Box card;
    card.set_surface(&shadowed);
    card.set_frame({ 20, 20, 10, 10 });
    ui.add(card);
    assert((ui.dirty().bounds() == Rect::from_edges(16, 18, 34, 36)));
    ui.clear_dirty();

    // Not on a Ui: nothing to mark, nothing breaks.
    Box loose;
    loose.set_frame({ 1, 1, 1, 1 });
    loose.invalidate();
    assert(ui.dirty().empty());

    // A new theme draws everything again.
    ui.set_theme(kGlass);
    assert((ui.dirty().bounds() == Rect{ 0, 0, kWidth, kHeight }));
}

void test_dirty_region()
{
    DirtyRegion region;
    region.add({ 0, 0, 10, 10 });
    region.add({ 2, 2, 3, 3 });  // inside
    assert(region.size() == 1);
    region.add({ 10, 0, 2, 10 });  // next to it: cheaper as one
    assert(region.size() == 1 && (region[0] == Rect{ 0, 0, 12, 10 }));
    region.add({ 40, 40, 4, 4 });  // far away
    assert(region.size() == 2);
    region.add({ 0, 0, 50, 50 });  // around all
    assert(region.size() == 1 && (region[0] == Rect{ 0, 0, 50, 50 }));
    region.add({ 0, 0, 0, 5 });
    assert(region.size() == 1);

    // Full: the new one joins the rectangle it enlarges least.
    region.clear();
    for (int index = 0; index < static_cast<int>(DirtyRegion::kCapacity); ++index)
        region.add({ static_cast<std::int16_t>(index * 20), 0, 2, 2 });
    assert(region.size() == DirtyRegion::kCapacity);
    region.add({ 41, 30, 2, 2 });
    assert(region.size() == DirtyRegion::kCapacity);
    bool joined = false;
    for (const Rect& area : region)
        joined = joined || area == Rect::from_edges(40, 0, 43, 32);
    assert(joined);
}

void test_paint()
{
    Ui     ui(kGlass, kWidth, kHeight);
    Box    card(SurfaceRole::card);
    Probe  half(hex(0xFF0000), 128);
    Label  label("AAA", TextStyle::body, Ink::accent);
    Scrim  scrim;
    Button button(ButtonRole::primary, nullptr, "A");
    card.set_frame({ 4, 4, 40, 30 });
    half.set_frame({ 10, 10, 30, 30 });
    label.set_frame({ 2, 2, 30, 10 });
    scrim.set_frame({ 0, 30, 64, 18 });
    button.set_frame({ 30, 20, 30, 24 });
    ui.add(card);
    card.add(half);
    card.add(label);
    ui.add(scrim);
    ui.add(button);

    // Bands of 5 rows give the same pixels as the whole screen at once.
    const Screen whole = reference(ui);
    Screen       bands;
    for (int top = 0; top < kHeight; top += 5)
    {
        const int rows = top + 5 <= kHeight ? 5 : kHeight - top;
        Canvas    band(&bands.at(0, top), kWidth,
                       Rect{ 0, static_cast<std::int16_t>(top), kWidth, static_cast<std::int16_t>(rows) });
        ui.paint(band);
    }
    assert(bands.pixels == whole.pixels);
    // So does a small window anywhere.
    Screen window = whole;
    Canvas part(&window.at(17, 9), kWidth, Rect{ 17, 9, 11, 7 });
    for (int y = 9; y < 16; ++y)
        for (int x = 17; x < 28; ++x)
            window.at(x, y) = 0x5555;
    ui.paint(part);
    assert(window.pixels == whole.pixels);

    // Under an opaque widget that covers the clip nothing is drawn; the
    // pixels are the same.
    Probe below(hex(0x00FF00));
    Probe cover(hex(0x0000FF), kOpaque, true);
    below.set_frame({ 0, 0, 64, 48 });
    cover.set_frame({ 20, 0, 40, 48 });
    ui.add(below);
    // A container that cuts its child, before the cover: a walk of a clip
    // beside it skips the child.
    Probe group(hex(0x00FF00)), member(hex(0x00FF00));
    group.set_frame({ 10, 8, 4, 4 });
    member.set_frame({ 1, 1, 2, 2 });
    group.set_clips(true);
    group.add(member);
    ui.add(group);
    ui.add(cover);
    Probe above(kWhite, 100);
    above.set_frame({ 25, 5, 5, 5 });
    ui.add(above);
    Screen covered;
    Canvas inside(&covered.at(22, 2), kWidth, Rect{ 22, 2, 10, 10 });
    ui.paint(inside);
    assert(below.draws == 0 && cover.draws == 1 && above.draws == 1);
    assert(covered.at(22, 2) == hex(0x0000FF) && covered.at(26, 6) == blend(hex(0x0000FF), kWhite, 100));
    Screen partly;
    Canvas across(&partly.at(10, 2), kWidth, Rect{ 10, 2, 20, 10 });
    ui.paint(across);
    assert(below.draws == 1);
    // The cover spans all of that clip's height (a page part of the way in):
    // the clip is drawn in strips, below only left of the cover.
    assert(below.drawn_in == (Rect{ 10, 2, 10, 10 }) && cover.draws == 2 && above.draws == 2);
    assert(across.clip() == (Rect{ 10, 2, 20, 10 }));
    assert(partly.at(10, 2) == hex(0x00FF00) && partly.at(19, 11) == hex(0x00FF00));
    assert(partly.at(20, 2) == hex(0x0000FF) && partly.at(29, 11) == hex(0x0000FF));
    assert(partly.at(26, 6) == blend(hex(0x0000FF), kWhite, 100) && partly.at(30, 2) == 0x1234);
    // Across all of the width (moved up or down): strips of rows.
    Probe bar(hex(0xFF0000), kOpaque, true);
    bar.set_frame({ 0, 30, 20, 18 });
    ui.add(bar);
    Screen stacked;
    Canvas lower(&stacked.at(2, 20), kWidth, Rect{ 2, 20, 16, 20 });
    ui.paint(lower);
    assert(below.drawn_in == (Rect{ 2, 20, 16, 10 }) && bar.drawn_in == (Rect{ 2, 30, 16, 10 }));
    assert(stacked.at(2, 20) == hex(0x00FF00) && stacked.at(17, 29) == hex(0x00FF00));
    assert(stacked.at(2, 30) == hex(0xFF0000) && stacked.at(17, 39) == hex(0xFF0000));
    // Too little of it covered (under a quarter): drawn at once.
    Canvas edge(&stacked.at(2, 10), kWidth, Rect{ 2, 10, 16, 23 });
    ui.paint(edge);
    assert(below.drawn_in == (Rect{ 2, 10, 16, 23 }) && bar.drawn_in == (Rect{ 2, 10, 16, 23 }));
    assert(stacked.at(2, 10) == hex(0x00FF00) && stacked.at(17, 32) == hex(0xFF0000));
    bar.remove();
    below.remove();
    group.remove();
    cover.remove();
    above.remove();

    // Before the children, over them after; opacity multiplies, disabled dims.
    Probe parent(kBlack), child(kWhite);
    parent.set_frame({ 0, 0, 20, 20 });
    child.set_frame({ 2, 2, 4, 4 });
    parent.add(child);
    ui.add(parent);
    parent.set_opacity(128);
    g_order = 0;
    (void)reference(ui);
    assert(parent.drawn_at < child.drawn_at && child.drawn_at < parent.over_at && child.over_at < parent.over_at);
    assert(child.seen_opacity == 128);
    parent.set_opacity(kOpaque);
    parent.set_enabled(false);
    (void)reference(ui);
    assert(child.seen_opacity == kGlass.disabled);

    // Off, the background leaves the canvas as it was (rows of a video frame).
    ui.set_background(false);
    parent.remove();
    Screen video;
    Canvas rows(&video.at(0, 0), kWidth, Rect{ 0, 0, kWidth, 3 });
    ui.paint(rows);
    assert(video.at(63, 0) == 0x1234);
}

void test_touch_buttons()
{
    Ui       ui(kTonal, kWidth, kHeight);
    Recorder recorder;
    ui.set_listener(&recorder);
    Button button;
    button.set_frame({ 10, 10, 20, 20 });
    button.set_id(7);
    ui.add(button);

    finger(ui, 15, 15);
    assert(button.pressed() && ui.touching());
    lift(ui);
    assert(!button.pressed() && !ui.touching());
    assert(recorder.events.size() == 1 && recorder.events[0].first == &button
           && recorder.events[0].second == Event::clicked && recorder.events[0].first->id() == 7);

    // Off it before the lift: no click; back on it: a click.
    recorder.events.clear();
    finger(ui, 15, 15);
    finger(ui, 50, 40);
    assert(!button.pressed());
    lift(ui);
    assert(recorder.events.empty());
    finger(ui, 15, 15);
    finger(ui, 50, 40);
    finger(ui, 20, 20);
    assert(button.pressed());
    lift(ui);
    assert(recorder.events.size() == 1);

    // The one on top wins; a disabled one takes the touch and does nothing;
    // a hidden one is not there.
    recorder.events.clear();
    Button top;
    top.set_frame({ 20, 20, 20, 20 });
    ui.add(top);
    tap(ui, 25, 25);
    assert(recorder.events.size() == 1 && recorder.events[0].first == &top);
    top.set_enabled(false);
    tap(ui, 25, 25);
    assert(recorder.events.size() == 1);
    top.set_visible(false);
    tap(ui, 25, 25);
    assert(recorder.events.size() == 2 && recorder.events[1].first == &button);
    tap(ui, 60, 5);  // nothing there
    assert(recorder.events.size() == 2);

    // A toggle switches itself; a cancelled touch clicks nothing.
    button.set_toggles(true);
    tap(ui, 12, 12);
    assert(button.selected());
    finger(ui, 12, 12);
    ui.cancel_touch();
    lift(ui);
    assert(button.selected() && !button.pressed() && recorder.events.size() == 3);

    // Read from a touch screen.
    brick::mocks::ScriptedTouchscreen touchscreen;
    TouchPoint                        down{};
    down.x        = 12;
    down.y        = 12;
    down.state    = TouchState::pressed;
    TouchPoint up = down;
    up.state      = TouchState::released;
    touchscreen.samples.push_back({ down });
    touchscreen.samples.push_back({ up });
    assert(ui.poll(touchscreen) == brick::Status::ok && button.pressed());
    assert(ui.poll(touchscreen) == brick::Status::ok && !button.pressed());
    assert(ui.poll(touchscreen) == brick::Status::ok);  // no data
    assert(recorder.events.size() == 4 && !button.selected());
}

void test_touch_drags()
{
    Ui       ui(kTonal, kWidth, kHeight);
    Recorder recorder;
    ui.set_listener(&recorder);

    // A finger on a list item that moves up scrolls the list instead.
    ScrollView list;
    list.set_frame({ 0, 0, 64, 40 });
    list.set_content_height(200);
    ListItem first("A"), second("A");
    first.set_frame({ 0, 0, 64, 20 });
    second.set_frame({ 0, 20, 64, 20 });
    list.add(first);
    list.add(second);
    ui.add(list);
    finger(ui, 30, 30);
    assert(second.pressed());
    finger(ui, 30, 25);  // not past the slop yet
    assert(list.position() == 0);
    finger(ui, 30, 15);  // the list takes it here
    assert(!second.pressed());
    finger(ui, 30, 5);
    assert(list.position() == 10);
    lift(ui);
    assert(recorder.events.empty());
    list.scroll_to(1000);
    assert(list.position() == 160);
    // Scrolled: the finger finds the item under it.
    tap(ui, 30, 5);
    assert(recorder.events.size() == 0);
    list.scroll_to(15);
    tap(ui, 30, 2);  // content y 17: the first item
    assert(recorder.events.size() == 1 && recorder.events[0].first == &first);
    list.scroll_to(0);
    recorder.events.clear();

    // A slider follows sideways, gives way to the list up and down.
    Slider slider(100);
    slider.set_frame({ 10, 30, 40, 10 });
    list.add(slider);
    finger(ui, 30, 35);  // the middle
    assert(slider.value() == 50 && recorder.events.size() == 1 && recorder.events[0].second == Event::changed);
    finger(ui, 50, 35);
    assert(slider.value() == 100 && slider.pressed());
    finger(ui, 0, 35);
    assert(slider.value() == 0);
    lift(ui);
    assert(recorder.events.back().second == Event::released && !slider.pressed());
    slider.set_value(30);
    recorder.events.clear();
    finger(ui, 30, 35);
    assert(slider.value() == 50);
    finger(ui, 31, 10);  // up: the list's
    assert(slider.value() == 30 && list.position() == 0);
    lift(ui);
    assert(recorder.events.size() == 2 && recorder.events[1].second == Event::changed);
    slider.set_interactive(false);
    recorder.events.clear();
    tap(ui, 30, 35);  // the item under it gets the tap
    assert(slider.value() == 30 && recorder.events.size() == 1 && recorder.events[0].first == &second);
    slider.remove();

    // A widget that follows any way keeps the finger when no parent wants it.
    Probe knob;
    knob.set_touchable(true);
    knob.axis = DragAxis::horizontal;
    knob.set_frame({ 0, 0, 10, 10 });
    ui.add(knob);
    finger(ui, 5, 5);
    finger(ui, 5, 30);
    finger(ui, 6, 40);
    lift(ui);
    assert(knob.presses == 1 && knob.drags_seen == 2 && knob.releases == 1 && knob.cancels == 0);
    assert(knob.last_point.x == 6 && knob.last_point.y == 40);
    knob.remove();
}

void test_switch_choices_scrim()
{
    Ui       ui(kMinimal, kWidth, kHeight);
    Recorder recorder;
    ui.set_listener(&recorder);
    Switch toggle;
    toggle.set_frame({ 0, 0, 50, 30 });
    ui.add(toggle);
    tap(ui, 10, 10);
    assert(toggle.on() && recorder.events.size() == 1 && recorder.events[0].second == Event::changed);

    const char* const zooms[] = { "A", "AA", "A", "AA" };
    Segmented         segmented(zooms, 4);
    segmented.set_frame({ 0, 30, 64, 18 });
    ui.add(segmented);
    tap(ui, 40, 40);
    assert(segmented.selected() == 2 && recorder.events.size() == 2);
    tap(ui, 40, 40);  // already chosen
    assert(recorder.events.size() == 2);
    segmented.set_selected(9);  // no such choice
    assert(segmented.selected() == 2);

    // A scrim over everything takes the taps.
    Scrim scrim;
    scrim.set_frame({ 0, 0, kWidth, kHeight });
    ui.add(scrim);
    tap(ui, 10, 10);
    assert(toggle.on() && recorder.events.size() == 3 && recorder.events[2].first == &scrim);
    // It darkens what is under it, and fades with its opacity.
    const Screen shown = reference(ui);
    scrim.set_visible(false);
    const Screen clear = reference(ui);
    assert(shown.pixels[63] == darken32(clear.pixels[63], 32 - to_alpha32(kMinimal.scrim)));
    // A shade in a theme without shades draws nothing.
    Ui    tonal(kTonal, kWidth, kHeight);
    Shade shade(ShadeSide::top);
    shade.set_frame({ 0, 0, kWidth, 20 });
    const Screen without = reference(tonal);
    tonal.add(shade);
    assert(reference(tonal).pixels == without.pixels);
}

/// A display with frame buffers whose transfers and copies can run "in the
/// background": until waited for, the next one is refused. Deferred, a copy
/// lands only when it is waited for or the next copy starts (as a DMA copy
/// reads its pixels after the call), so pixels changed before then show.
class FakeDisplay final : public brick::interfaces::display::IDisplayDevice,
                          public brick::interfaces::display::IFrameBufferDisplay
{
public:
    FakeDisplay(std::uint8_t buffers, bool async)
        : frames(buffers, std::vector<std::uint16_t>(kWidth * kHeight, 0x1234)), async_(async)
    {
    }

    // IDisplayDevice
    brick::Status                                   begin() override { return brick::Status::ok; }
    DisplaySize                                     size() const override { return { kWidth, kHeight }; }
    brick::interfaces::display::DisplayCapabilities capabilities() const override
    {
        brick::interfaces::display::DisplayCapabilities result = IDisplayDevice::capabilities();
        result.dma_alignment_bytes                             = alignment;
        return result;
    }
    PixelFormat   pixel_format() const override { return PixelFormat::rgb565; }
    brick::Status set_rotation(brick::interfaces::display::Rotation) override { return brick::Status::ok; }
    brick::Status draw_buffer(DisplayRect area, const PixelBuffer& buffer) override
    {
        return submit_buffer(area, buffer);
    }
    brick::Status submit_buffer(DisplayRect area, const PixelBuffer& buffer) override
    {
        if (busy_)
            return brick::Status::busy;
        put_(screen, area, buffer);
        busy_ = async_;
        sent.push_back(buffer.data);
        return brick::Status::ok;
    }
    brick::Status wait_for_transfer_complete(std::uint32_t) override
    {
        land_();
        busy_ = false;
        ++waits;
        return brick::Status::ok;
    }
    brick::Status wait_for_vsync(std::uint32_t) override
    {
        ++vsyncs;
        return brick::Status::ok;
    }

    // IFrameBufferDisplay
    std::uint8_t  frame_buffer_count() const override { return static_cast<std::uint8_t>(frames.size()); }
    brick::Status get_frame_buffer(std::uint8_t index, WritablePixelBuffer& buffer) override
    {
        buffer = { reinterpret_cast<std::uint8_t*>(frames[index].data()),
                   kWidth,
                   kHeight,
                   kWidth * 2,
                   PixelFormat::rgb565,
                   true };
        return brick::Status::ok;
    }
    brick::Status present_frame_buffer(std::uint8_t index) override
    {
        assert(!pending_);  // shown before its copies landed
        presents.push_back(index);
        vsyncs_at_present.push_back(vsyncs);
        return brick::Status::ok;
    }
    brick::Status copy_to_frame_buffer(std::uint8_t index, DisplayRect area, const PixelBuffer& pixels) override
    {
        if (!copy_engine)
            return brick::Status::not_supported;
        copied_areas.push_back(area);
        copied_from.push_back(pixels.data);
        ++copies;
        if (deferred)
        {
            // The copy before ends first, this one later.
            land_();
            pending_       = true;
            pending_index_ = index;
            pending_area_  = area;
            pending_from_  = pixels;
            return brick::Status::ok;
        }
        if (busy_)
            return brick::Status::busy;
        put_(frames[index], area, pixels);
        busy_ = async_;
        return brick::Status::ok;
    }

    std::vector<std::uint16_t>              screen = std::vector<std::uint16_t>(kWidth * kHeight, 0x1234);
    std::vector<std::vector<std::uint16_t>> frames;
    std::vector<const std::uint8_t*>        sent;
    std::vector<std::uint8_t>               presents;
    std::vector<int>                        vsyncs_at_present;
    std::vector<DisplayRect>                copied_areas;
    std::vector<const std::uint8_t*>        copied_from;
    int                                     waits = 0, vsyncs = 0, copies = 0;
    bool                                    copy_engine = false;
    bool                                    deferred    = false;
    std::size_t                             alignment   = 1;

private:
    void land_()
    {
        if (pending_)
            put_(frames[pending_index_], pending_area_, pending_from_);
        pending_ = false;
    }

    static void put_(std::vector<std::uint16_t>& target, DisplayRect area, const PixelBuffer& pixels)
    {
        for (int row = 0; row < area.height; ++row)
            std::memcpy(&target[static_cast<std::size_t>((area.y + row) * kWidth + area.x)],
                        pixels.data + static_cast<std::size_t>(row) * pixels.stride_bytes,
                        static_cast<std::size_t>(area.width) * 2);
    }

    bool         async_;
    bool         busy_          = false;
    bool         pending_       = false;
    std::uint8_t pending_index_ = 0;
    DisplayRect  pending_area_{};
    PixelBuffer  pending_from_{};
};

/// A screen of a few widgets for the outputs.
struct Scene
{
    Ui     ui{ kGlass, kWidth, kHeight };
    Box    sheet{ SurfaceRole::sheet };
    Button play{ ButtonRole::primary, nullptr, "AA" };
    Slider slider;

    Scene()
    {
        sheet.set_frame({ 2, 20, 60, 26 });
        play.set_frame({ 4, 4, 24, 18 });
        slider.set_frame({ 32, 8, 26, 10 });
        slider.set_value(40);
        ui.add(sheet);
        sheet.add(play);
        sheet.add(slider);
    }
};

void test_display_output()
{
    for (const bool async : { false, true })
        for (const bool two : { false, true })
        {
            Scene                      scene;
            FakeDisplay                display(1, async);
            std::vector<std::uint16_t> first(kWidth * 7), second(kWidth * 7);
            DisplayOutput output(display, first.data(), two ? second.data() : nullptr, first.size(), false);
            assert(output.flush(scene.ui, 100) == brick::Status::ok);
            assert(scene.ui.dirty().empty() && display.sent.size() == 7);  // 48 rows in bands of 7
            assert(display.screen == reference(scene.ui).pixels);
            if (two)
                assert(display.sent[0] != display.sent[1] && display.sent[0] == display.sent[2]);
            else
                assert(display.sent[0] == display.sent[1]);

            // Only what changed goes out.
            display.sent.clear();
            scene.slider.set_value(90);
            assert(output.flush(scene.ui, 100) == brick::Status::ok);
            assert(display.screen == reference(scene.ui).pixels && display.sent.size() <= 4);
            display.sent.clear();
            assert(output.flush(scene.ui, 100) == brick::Status::ok && display.sent.empty());
        }
    // A band narrower than the screen cannot work.
    Scene                      scene;
    FakeDisplay                display(1, false);
    std::vector<std::uint16_t> narrow(32);
    DisplayOutput              output(display, narrow.data(), nullptr, narrow.size(), false);
    assert(output.flush(scene.ui, 100) == brick::Status::invalid_argument && !scene.ui.dirty().empty());
}

void test_frame_buffer_output()
{
    // Two buffers, drawn in place.
    {
        Scene             scene;
        FakeDisplay       display(2, false);
        FrameBufferOutput output(display, display);
        assert(output.flush(scene.ui, 100) == brick::Status::ok);
        assert(display.presents == std::vector<std::uint8_t>{ 1 } && output.shown() == 1);
        assert(display.frames[1] == reference(scene.ui).pixels && display.vsyncs == 0);
        // The next one goes into buffer 0 once the display has left it, and
        // catches up with all it missed.
        scene.slider.set_value(80);
        assert(output.flush(scene.ui, 100) == brick::Status::ok);
        assert(display.presents.back() == 0 && display.vsyncs == 1);
        assert(display.frames[0] == reference(scene.ui).pixels);
        scene.play.set_offset(3, 0);
        assert(output.flush(scene.ui, 100) == brick::Status::ok);
        assert(display.presents.back() == 1 && display.frames[1] == reference(scene.ui).pixels);
        // Nothing changed: nothing drawn, nothing shown.
        assert(output.flush(scene.ui, 100) == brick::Status::ok && display.presents.size() == 3);
        // Waited for before the animations' time is taken: the flush then
        // draws at once; waiting again costs nothing.
        assert(output.wait_for_buffer(100) == brick::Status::ok && display.vsyncs == 3);
        assert(output.wait_for_buffer(100) == brick::Status::ok && display.vsyncs == 3);
        scene.slider.set_value(3);
        assert(output.flush(scene.ui, 100) == brick::Status::ok && display.vsyncs == 3);
        assert(display.frames[display.presents.back()] == reference(scene.ui).pixels);
    }
    // Restarted after something else drew into the buffers and showed buffer
    // 0: all of the screen is drawn again into buffer 1 once the display has
    // left 0's flip behind, and buffer 0 catches up in full on its turn.
    for (const std::uint8_t count : { std::uint8_t{ 2 }, std::uint8_t{ 3 } })
    {
        Scene             scene;
        FakeDisplay       display(count, false);
        FrameBufferOutput output(display, display);
        assert(output.flush(scene.ui, 100) == brick::Status::ok);
        for (auto& frame : display.frames)
            std::fill(frame.begin(), frame.end(), std::uint16_t{ 0x1234 });
        output.restart(0);
        assert(output.shown() == 0);
        const auto vsyncs = display.vsyncs;
        assert(output.flush(scene.ui, 100) == brick::Status::ok);
        assert(display.presents.back() == 1 && output.shown() == 1 && display.vsyncs == vsyncs + 1);
        assert(display.frames[1] == reference(scene.ui).pixels);
        for (std::uint8_t round = 0; round + 1U < count; ++round)
        {
            scene.slider.set_value(static_cast<std::uint16_t>(20 + round * 10));
            assert(output.flush(scene.ui, 100) == brick::Status::ok);
            assert(display.frames[display.presents.back()] == reference(scene.ui).pixels);
        }
        assert(display.presents.back() == 0);
    }
    // Three buffers: the one drawn into is never the one just left.
    {
        Scene             scene;
        FakeDisplay       display(3, false);
        FrameBufferOutput output(display, display);
        for (int round = 0; round < 6; ++round)
        {
            scene.slider.set_value(static_cast<std::uint16_t>(round * 10));
            assert(output.flush(scene.ui, 100) == brick::Status::ok);
            assert(display.frames[display.presents.back()] == reference(scene.ui).pixels);
        }
        assert(display.vsyncs == 0);
    }
    // One buffer: drawn in place, shown once.
    {
        Scene             scene;
        FakeDisplay       display(1, false);
        FrameBufferOutput output(display, display);
        assert(output.flush(scene.ui, 100) == brick::Status::ok);
        scene.slider.set_value(10);
        assert(output.flush(scene.ui, 100) == brick::Status::ok);
        assert(display.presents.size() == 1 && display.vsyncs == 0);
        assert(display.frames[0] == reference(scene.ui).pixels);
    }
    // A held buffer (a screenshot of it on its way) is not drawn into: the
    // changes wait until it is released.
    for (const std::uint8_t count : { std::uint8_t{ 1 }, std::uint8_t{ 2 }, std::uint8_t{ 3 } })
    {
        Scene             scene;
        FakeDisplay       display(count, false);
        FrameBufferOutput output(display, display);
        assert(output.flush(scene.ui, 100) == brick::Status::ok);
        const std::uint8_t held = output.shown();
        const auto         kept = display.frames[held];
        output.hold(held);
        assert(output.holding() && output.held() == held);
        std::size_t drawn = 0;  // frames shown while held
        for (int round = 0; round < 5; ++round)
        {
            const auto presents = display.presents.size();
            scene.slider.set_value(static_cast<std::uint16_t>(10 + round * 7));
            assert(output.flush(scene.ui, 100) == brick::Status::ok);
            assert(output.wait_for_buffer(100) == brick::Status::ok);
            drawn += display.presents.size() - presents;
            assert(display.frames[held] == kept);
        }
        assert(drawn == (count == 1 ? 0U : count - 1U) && !scene.ui.dirty().empty());
        output.release();
        assert(output.flush(scene.ui, 100) == brick::Status::ok && scene.ui.dirty().empty());
        assert(display.frames[count == 1 ? 0 : display.presents.back()] == reference(scene.ui).pixels);
    }
    // Through a band: copied by the display's engine, or by the CPU.
    for (const bool engine : { false, true })
    {
        Scene       scene;
        FakeDisplay display(2, true);
        display.copy_engine = engine;
        std::vector<std::uint16_t> band(kWidth * 10);
        FrameBufferOutput          output(display, display, band.data(), band.size(), true);
        assert(output.flush(scene.ui, 100) == brick::Status::ok);
        assert(display.frames[1] == reference(scene.ui).pixels);
        assert(display.copies == (engine ? 5 : 0));
        scene.slider.set_value(5);
        assert(output.flush(scene.ui, 100) == brick::Status::ok);
        assert(display.frames[0] == reference(scene.ui).pixels);
    }
    // Copies that land later, as by DMA: one band is drawn again only after
    // its copy; two take turns, each drawn while the other is copied. The
    // parts are widened to whole units of the display's alignment.
    for (const bool two : { false, true })
    {
        Scene       scene;
        FakeDisplay display(2, true);
        display.copy_engine = true;
        display.deferred    = true;
        display.alignment   = 16;  // 8 pixels
        std::vector<std::uint16_t> first(kWidth * 7), second(kWidth * 7);
        FrameBufferOutput output(display, display, first.data(), first.size(), true, two ? second.data() : nullptr);
        assert(output.flush(scene.ui, 100) == brick::Status::ok);
        assert(display.frames[1] == reference(scene.ui).pixels);
        assert(display.copied_from.size() == 7);  // 48 rows in bands of 7
        if (two)
            assert(display.copied_from[0] != display.copied_from[1]
                   && display.copied_from[0] == display.copied_from[2]);
        else
            assert(display.copied_from[0] == display.copied_from[1]);
        scene.slider.set_value(77);
        assert(output.flush(scene.ui, 100) == brick::Status::ok);
        assert(display.frames[0] == reference(scene.ui).pixels);
        display.copied_areas.clear();
        scene.slider.set_value(12);
        assert(output.flush(scene.ui, 100) == brick::Status::ok);
        assert(display.frames[1] == reference(scene.ui).pixels && !display.copied_areas.empty());
        for (const DisplayRect& area : display.copied_areas)
            assert(area.x % 8 == 0 && (area.x + area.width) % 8 == 0 && area.width < kWidth);
    }
}

}  // namespace

int main()
{
    test_themes();
    test_theme_options();
    test_tree();
    test_invalidation();
    test_dirty_region();
    test_paint();
    test_touch_buttons();
    test_touch_drags();
    test_switch_choices_scrim();
    test_display_output();
    test_frame_buffer_output();
    std::puts("brick_ui_widget_tests: all passed");
    return 0;
}
