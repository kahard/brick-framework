#include <cassert>
#include <cstdint>
#include <cstdio>
#include <utility>
#include <vector>

#include "brick/interfaces/display/TouchscreenTypes.h"
#include "brick/ui/Canvas.h"
#include "brick/ui/Layout.h"
#include "brick/ui/Ui.h"
#include "brick/ui/themes/Parts.h"
#include "brick/ui/themes/Tonal.h"
#include "brick/ui/widgets/Bar.h"
#include "brick/ui/widgets/Box.h"
#include "brick/ui/widgets/Divider.h"
#include "brick/ui/widgets/Label.h"
#include "brick/ui/widgets/Pressable.h"

namespace
{

using namespace brick::ui;  // NOLINT(google-build-using-namespace): a test of the whole library
using brick::interfaces::display::TouchPoint;
using brick::interfaces::display::TouchState;

constexpr std::int32_t kWidth  = 200;
constexpr std::int32_t kHeight = 120;

// A tiny font: ' ', '?' and 'A' (3 pixels wide, a solid 2 x 2 square).
constexpr std::uint8_t kFontData[] = { 0xF0, 0xFF, 0xFF };
constexpr Glyph      kGlyphs[] = { { 0, 0x20, 0, 0, 0, 0, 2 }, { 0, 0x3F, 1, 1, 0, 0, 2 }, { 1, 0x41, 2, 2, 0, 1, 3 } };
constexpr Font       kFont{ kGlyphs, 3, kFontData, 4, 3 };
constexpr ThemeFonts kFonts{ &kFont, &kFont, &kFont, &kFont };
constexpr Theme      kTonal = themes::tonal(kFonts);

constexpr Color kRed   = 0xF800;
constexpr Color kGreen = 0x07E0;

struct Screen
{
    std::vector<std::uint16_t> pixels = std::vector<std::uint16_t>(kWidth * kHeight, 0x1234);

    Canvas        canvas() { return Canvas(pixels.data(), kWidth, Rect{ 0, 0, kWidth, kHeight }); }
    std::uint16_t at(int x, int y) const { return pixels[static_cast<std::size_t>(y * kWidth + x)]; }
    bool          has(Rect area, Color color) const
    {
        for (int y = area.top(); y < area.bottom(); ++y)
            for (int x = area.left(); x < area.right(); ++x)
                if (at(x, y) == color)
                    return true;
        return false;
    }
};

Screen painted(Ui& ui)
{
    Screen screen;
    Canvas canvas = screen.canvas();
    ui.paint(canvas);
    return screen;
}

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

Rect rect(int x, int y, int w, int h)
{
    return { static_cast<std::int16_t>(x), static_cast<std::int16_t>(y), static_cast<std::int16_t>(w),
             static_cast<std::int16_t>(h) };
}

void test_anchors()
{
    Ui                      ui(kTonal, kWidth, kHeight);
    static constexpr Layout kPadded = padded(Layout{}, Padding::all(5));
    Box                     box;
    box.set_frame(rect(10, 10, 100, 60));
    box.set_layout(&kPadded);
    Widget corner;
    Widget middle;
    Widget end;
    Widget wide;
    Widget manual;
    for (Widget* child : { &corner, &middle, &end, &wide, &manual })
    {
        child->set_size(20, 10);
        box.add(*child);
    }
    corner.set_anchor(Anchor::top_left);
    middle.set_anchor(Anchor::center);
    end.set_anchor(Anchor::bottom_right, -2, -3);
    wide.set_anchor(Anchor::top);
    wide.set_sizing(Sizing::fill, Sizing::fixed);
    manual.set_position(1, 2);
    ui.add(box);
    ui.layout();

    assert(corner.frame() == rect(5, 5, 20, 10));
    assert(middle.frame() == rect(40, 25, 20, 10));
    assert(end.frame() == rect(73, 42, 20, 10));
    assert(wide.frame() == rect(5, 5, 90, 10));
    assert(manual.frame() == rect(1, 2, 20, 10));  // placed by hand: left alone

    // A bigger box moves what is anchored to it before the next frame.
    box.set_size(120, 60);
    ui.tick(16);
    assert(end.frame() == rect(93, 42, 20, 10));
    assert(wide.frame() == rect(5, 5, 110, 10));
    assert(manual.frame() == rect(1, 2, 20, 10));
}

void test_built_before_shown()
{
    // A page built before it joins the Ui, with nothing laid out at its own
    // level: what it holds is placed all the same; a hidden page shown later
    // too.
    Ui     ui(kTonal, kWidth, kHeight);
    Box    page;
    Widget badge;
    page.set_frame(rect(0, 0, 100, 100));
    badge.set_size(10, 10);
    badge.set_anchor(Anchor::bottom_right);
    page.add(badge);
    ui.add(page);
    ui.tick(16);
    assert(badge.frame() == rect(90, 90, 10, 10));

    Box    hidden;
    Widget mark;
    hidden.set_frame(rect(0, 0, 50, 50));
    hidden.set_visible(false);
    mark.set_size(10, 10);
    hidden.add(mark);
    ui.add(hidden);
    ui.tick(32);
    mark.set_anchor(Anchor::center);  // while hidden
    ui.tick(48);
    hidden.set_visible(true);
    ui.tick(64);
    assert(mark.frame() == rect(20, 20, 10, 10));
}

void test_rows()
{
    Ui     ui(kTonal, kWidth, kHeight);
    Box    row;
    Widget items[3];
    row.set_frame(rect(0, 0, 100, 20));
    for (int index = 0; index < 3; ++index)
    {
        items[index].set_size(10 * (index + 1), 8);
        row.add(items[index]);
    }
    ui.add(row);

    static constexpr Layout kStart = brick::ui::row(4);
    row.set_layout(&kStart);
    ui.layout();
    assert(items[0].frame() == rect(0, 6, 10, 8));
    assert(items[1].frame() == rect(14, 6, 20, 8));
    assert(items[2].frame() == rect(38, 6, 30, 8));

    // 100 - 60 - 8 = 32 pixels to spread: 8 before each and after the last.
    static constexpr Layout kEvenly = brick::ui::row(4, Justify::space_evenly, Cross::end);
    row.set_layout(&kEvenly);
    ui.layout();
    assert(items[0].frame() == rect(8, 12, 10, 8));
    assert(items[1].frame() == rect(30, 12, 20, 8));
    assert(items[2].frame() == rect(62, 12, 30, 8));

    static constexpr Layout kBetween = brick::ui::row(0, Justify::space_between, Cross::stretch);
    row.set_layout(&kBetween);
    ui.layout();
    assert(items[0].frame() == rect(0, 0, 10, 20));
    assert(items[1].frame() == rect(30, 0, 20, 20));
    assert(items[2].frame() == rect(70, 0, 30, 20));

    // Hidden, it takes no room; shown again, it takes its place back.
    row.set_layout(&kStart);
    items[1].set_visible(false);
    ui.tick(16);
    assert(items[2].frame() == rect(14, 6, 30, 8));
    items[1].set_visible(true);
    ui.tick(32);
    assert(items[2].frame() == rect(38, 6, 30, 8));
}

void test_grow_and_fill()
{
    Ui     ui(kTonal, kWidth, kHeight);
    Box    row;
    Widget fixed;
    Widget one;
    Widget three;
    row.set_frame(rect(0, 0, 100, 20));
    static constexpr Layout kRow = brick::ui::row();
    row.set_layout(&kRow);
    fixed.set_size(20, 10);
    one.set_size(0, 10);
    three.set_size(0, 10);
    one.set_grow(1);
    three.set_grow(3);
    row.add(fixed);
    row.add(one);
    row.add(three);
    ui.add(row);
    ui.layout();
    assert(fixed.frame() == rect(0, 5, 20, 10));
    assert(one.frame() == rect(20, 5, 20, 10));
    assert(three.frame() == rect(40, 5, 60, 10));

    // A column: the items as wide as it, one filling the height left.
    Box    column;
    Widget top;
    Widget rest;
    Widget bottom;
    column.set_frame(rect(0, 30, 50, 80));
    static constexpr Layout kColumn = padded(brick::ui::column(2), Padding::sides(4, 0));
    column.set_layout(&kColumn);
    top.set_size(0, 10);
    bottom.set_size(0, 20);
    rest.set_sizing(Sizing::fixed, Sizing::fill);
    column.add(top);
    column.add(rest);
    column.add(bottom);
    ui.add(column);
    ui.layout();
    assert(top.frame() == rect(4, 0, 42, 10));
    assert(rest.frame() == rect(4, 12, 42, 46));
    assert(bottom.frame() == rect(4, 60, 42, 20));
}

void test_grid()
{
    Ui     ui(kTonal, kWidth, kHeight);
    Box    grid;
    Widget tiles[5];
    grid.set_frame(rect(0, 0, 100, 100));
    static constexpr Layout kGrid = brick::ui::grid();
    grid.set_layout(&kGrid);
    for (Widget& tile : tiles)
    {
        tile.set_size(30, 20);
        grid.add(tile);
    }
    ui.add(grid);
    ui.layout();
    // Three in the first line, two in the second; 60 pixels between the lines
    // spread evenly (20 above, 20 between, 20 below).
    assert(tiles[0].frame() == rect(2, 20, 30, 20));
    assert(tiles[1].frame() == rect(35, 20, 30, 20));
    assert(tiles[2].frame() == rect(67, 20, 30, 20));
    assert(tiles[3].frame() == rect(13, 60, 30, 20));
    assert(tiles[4].frame() == rect(56, 60, 30, 20));

    // A badge with an anchor floats over the flow without taking room in it.
    Widget badge;
    badge.set_size(8, 8);
    badge.set_anchor(Anchor::top_right);
    grid.add(badge);
    ui.tick(16);
    assert(badge.frame() == rect(92, 0, 8, 8));
    assert(tiles[2].frame() == rect(67, 20, 30, 20));
}

void test_content_sizes()
{
    Ui                      ui(kTonal, kWidth, kHeight);
    static constexpr Layout kRow = padded(brick::ui::row(2), Padding::all(3));
    Pressable               tile;
    Label                   short_text("A");
    Label                   long_text("AA");
    tile.set_layout(&kRow);
    tile.set_sizing(Sizing::content, Sizing::content);
    for (Label* label : { &short_text, &long_text })
    {
        label->set_sizing(Sizing::content, Sizing::content);
        tile.add(*label);
    }
    ui.add(tile);
    ui.layout();
    const std::int32_t one = Canvas::text_width(kFont, "A");
    const std::int32_t two = Canvas::text_width(kFont, "AA");
    assert(short_text.frame() == rect(3, 3, one, kFont.line_height));
    assert(long_text.frame() == rect(3 + one + 2, 3, two, kFont.line_height));
    assert(tile.frame().w == 3 + one + 2 + two + 3 && tile.frame().h == 3 + kFont.line_height + 3);

    // A longer text: the label and the tile around it grow before the next frame.
    long_text.set_text("AAA");
    ui.tick(16);
    const std::int32_t three = Canvas::text_width(kFont, "AAA");
    assert(long_text.frame().w == three);
    assert(tile.frame().w == 3 + one + 2 + three + 3);

    // Nothing changed: no layout and nothing to draw.
    ui.clear_dirty();
    ui.tick(32);
    assert(ui.dirty().empty());
}

void test_pressable_touch()
{
    Ui        ui(kTonal, kWidth, kHeight);
    Recorder  recorder;
    Pressable tile;
    Label     caption("A");
    ui.set_listener(&recorder);
    tile.set_frame(rect(10, 10, 60, 40));
    caption.set_size(20, 10);
    caption.set_anchor(Anchor::center);
    tile.add(caption);
    ui.add(tile);
    ui.tick(0);

    // A tap on the label inside clicks the tile.
    finger(ui, 40, 30);
    assert(tile.pressed());
    lift(ui);
    assert(!tile.pressed());
    assert(recorder.events.size() == 1 && recorder.events[0].first == &tile
           && recorder.events[0].second == Event::clicked);

    // It toggles.
    tile.set_toggles(true);
    finger(ui, 15, 15);
    lift(ui);
    assert(tile.selected());
    finger(ui, 15, 15);
    lift(ui);
    assert(!tile.selected());

    // Held still, it is held and not clicked; without set_holds a long touch
    // is still a click.
    recorder.events.clear();
    tile.set_toggles(false);
    finger(ui, 20, 20);
    ui.tick(TouchRouter::kHoldMs + 10);
    lift(ui);
    assert(recorder.events.size() == 1 && recorder.events[0].second == Event::clicked);
    recorder.events.clear();
    tile.set_holds(true);
    ui.tick(1000);
    finger(ui, 20, 20);
    ui.tick(1000 + TouchRouter::kHoldMs - 1);
    assert(recorder.events.empty());
    ui.tick(1000 + TouchRouter::kHoldMs);
    ui.tick(1000 + 2 * TouchRouter::kHoldMs);  // once only
    lift(ui);
    assert(recorder.events.size() == 1 && recorder.events[0].first == &tile
           && recorder.events[0].second == Event::held);
}

void test_hold_fill()
{
    // Held, a tile fills with its accent from the bottom up: a tint and the
    // outline. A tap is over before it shows; it goes when the finger is
    // lifted or moves.
    static constexpr TileStyle kTile = []() constexpr
    {
        TileStyle style;
        style.normal   = themes::parts::filled(0x0000);
        style.pressed  = style.normal;
        style.selected = style.normal;
        return style;
    }();
    Ui        ui(kTonal, kWidth, kHeight);
    Recorder  recorder;
    Pressable tile(&kTile);
    ui.set_listener(&recorder);
    tile.set_frame(rect(10, 10, 80, 40));
    tile.set_accent(kRed);
    tile.set_holds(true);
    ui.add(tile);
    ui.tick(0);

    finger(ui, 50, 30);
    ui.tick(100);  // as long as a tap
    Screen early = painted(ui);
    assert(early.at(50, 48) == 0x0000 && early.at(11, 45) == 0x0000);

    ui.tick(390);  // past the middle: the lower half
    Screen half = painted(ui);
    assert(half.at(50, 45) != 0x0000 && half.at(50, 45) != kRed);  // tinted
    assert(half.at(11, 45) == kRed && half.at(50, 48) == kRed);    // the outline
    assert(half.at(50, 20) == 0x0000 && half.at(11, 20) == 0x0000);
    assert(recorder.events.empty());

    ui.tick(TouchRouter::kHoldMs);  // the hold: all of it
    Screen full = painted(ui);
    assert(full.at(50, 11) == kRed && full.at(50, 20) != 0x0000);
    lift(ui);
    Screen after = painted(ui);
    assert(after.at(50, 45) == 0x0000 && after.at(50, 11) == 0x0000);
    assert(recorder.events.size() == 1 && recorder.events[0].second == Event::held);

    // A finger that moves away from where it started holds nothing.
    recorder.events.clear();
    ui.tick(1000);
    finger(ui, 50, 30);
    ui.tick(1400);
    assert(painted(ui).at(50, 45) != 0x0000);
    finger(ui, 70, 30);
    assert(painted(ui).at(50, 45) == 0x0000);
    ui.tick(2000);
    lift(ui);
    assert(recorder.events.size() == 1 && recorder.events[0].second == Event::clicked);

    // A tile that does not hold shows nothing.
    tile.set_holds(false);
    ui.tick(3000);
    finger(ui, 50, 30);
    ui.tick(3500);
    assert(painted(ui).at(50, 45) == 0x0000);
    lift(ui);
}

void test_accent_and_content()
{
    // Selected, the tile's outline is in its accent, and so is the text on it
    // (Ink::content of the theme's tile); not selected, the text is plain.
    static constexpr TileStyle kTile = []() constexpr
    {
        TileStyle style;
        style.normal   = themes::parts::filled(0x0000);
        style.pressed  = style.normal;
        style.selected = themes::parts::accented(themes::parts::outlined(themes::parts::filled(0x0000), 0, kOpaque, 2),
                                                 kAccentStroke);
        style.content  = Ink::text;
        style.content_pressed  = Ink::text;
        style.content_selected = Ink::accent;
        return style;
    }();
    Ui        ui(kTonal, kWidth, kHeight);
    Pressable tile(&kTile);
    Label     caption("AAAA", TextStyle::body, Ink::content);
    Label     marked("AAAA", TextStyle::body, Ink::accent);
    tile.set_frame(rect(10, 10, 80, 40));
    caption.set_frame(rect(5, 5, 30, 10));
    marked.set_frame(rect(5, 20, 30, 10));
    tile.add(caption);
    tile.add(marked);
    ui.add(tile);
    tile.set_accent(kRed);
    ui.tick(0);

    Screen plain = painted(ui);
    assert(plain.has(rect(15, 15, 30, 10), kTonal.palette.text));
    assert(!plain.has(rect(15, 15, 30, 10), kRed));
    assert(plain.has(rect(15, 30, 30, 10), kRed));  // the accent goes down to it
    assert(plain.at(40, 10) == 0x0000);             // no outline

    tile.set_selected(true);
    Screen chosen = painted(ui);
    assert(chosen.has(rect(15, 15, 30, 10), kRed));
    assert(!chosen.has(rect(15, 15, 30, 10), kTonal.palette.text));
    assert(chosen.at(40, 10) == kRed && chosen.at(40, 11) == kRed && chosen.at(40, 12) == 0x0000);

    // Without its own accent the palette's is used.
    tile.clear_accent();
    Screen palette = painted(ui);
    assert(palette.at(40, 10) == kTonal.palette.accent);
    assert(palette.has(rect(15, 15, 30, 10), kTonal.palette.accent));
}

void test_divider_and_bar()
{
    Ui      ui(kTonal, kWidth, kHeight);
    Divider rule;
    Divider block(Paint::fixed(kGreen));
    Bar     level(0, 100);
    rule.set_frame(rect(0, 0, 50, 1));
    block.set_frame(rect(0, 10, 10, 10));
    level.set_frame(rect(0, 30, 40, 4));
    level.set_radius(0);
    level.set_value(50);
    ui.add(rule);
    ui.add(block);
    ui.add(level);
    Screen screen = painted(ui);
    assert(screen.at(25, 0) == kTonal.palette.line && screen.at(25, 1) == kTonal.palette.page);
    assert(screen.at(5, 15) == kGreen);
    assert(screen.at(10, 31) == kTonal.palette.accent && screen.at(30, 31) == kTonal.palette.track);
    level.set_value(150);  // clamped to the maximum
    assert(level.value() == 100);
}

}  // namespace

int main()
{
    test_anchors();
    test_built_before_shown();
    test_rows();
    test_grow_and_fill();
    test_grid();
    test_content_sizes();
    test_pressable_touch();
    test_hold_fill();
    test_accent_and_content();
    test_divider_and_bar();
    std::puts("brick_ui_layout_tests: all passed");
    return 0;
}
