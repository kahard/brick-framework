#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <utility>
#include <vector>

#include "brick/ui/Motion.h"
#include "brick/ui/Transitions.h"
#include "brick/ui/Ui.h"
#include "brick/ui/themes/Glass.h"
#include "brick/ui/themes/Minimal.h"
#include "brick/ui/themes/Tonal.h"
#include "brick/ui/widgets/Box.h"
#include "brick/ui/widgets/Button.h"
#include "brick/ui/widgets/Icon.h"
#include "brick/ui/widgets/Label.h"
#include "brick/ui/widgets/ListItem.h"
#include "brick/ui/widgets/Scrim.h"
#include "brick/ui/widgets/ScrollView.h"
#include "brick/ui/widgets/Segmented.h"
#include "brick/ui/widgets/Slider.h"
#include "brick/ui/widgets/Switch.h"

namespace
{

using namespace brick::ui;  // NOLINT(google-build-using-namespace): a test of the whole library
using brick::interfaces::display::TouchPoint;
using brick::interfaces::display::TouchState;

constexpr Theme  kTonal   = themes::tonal({});
constexpr Theme  kMinimal = themes::minimal({});
constexpr Motion kLinear100{ 100, Easing::linear };

class Recorder final : public IEventListener
{
public:
    void on_event(Widget& widget, Event event) override { events.emplace_back(&widget, event); }
    int  count(Event event) const
    {
        int found = 0;
        for (const auto& entry : events)
            found += entry.second == event ? 1 : 0;
        return found;
    }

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

/// The y of a CSS cubic-bezier at x, computed the slow way.
double bezier_at(double x1, double y1, double x2, double y2, double x)
{
    auto curve = [](double p1, double p2, double t)
    { return 3 * (1 - t) * (1 - t) * t * p1 + 3 * (1 - t) * t * t * p2 + t * t * t; };
    double low = 0, high = 1;
    for (int step = 0; step < 60; ++step)
    {
        const double middle                      = (low + high) / 2;
        (curve(x1, x2, middle) < x ? low : high) = middle;
    }
    return curve(y1, y2, (low + high) / 2);
}

void test_easing()
{
    const Easing all[] = { Easing::linear,     Easing::ease_out,  Easing::ease_in_out,
                           Easing::emphasized, Easing::overshoot, Easing::decelerate };
    for (const Easing easing : all)
    {
        assert(ease(easing, 0) == 0 && ease(easing, kMotionOne) == kMotionOne);
        assert(ease(easing, -5) == 0 && ease(easing, kMotionOne + 5) == kMotionOne);
        int previous = 0;
        int highest  = 0;
        for (int progress = 0; progress <= kMotionOne; ++progress)
        {
            const int value = ease(easing, progress);
            if (easing != Easing::overshoot)
                assert(value >= previous);
            highest  = value > highest ? value : highest;
            previous = value;
        }
        if (easing == Easing::overshoot)
            assert(highest > kMotionOne && highest < kMotionOne * 12 / 10);
        else
            assert(highest == kMotionOne);
    }
    assert(ease(Easing::linear, 300) == 300);
    // Against the curves computed in double precision.
    struct Check
    {
        Easing easing;
        double x1, y1, x2, y2;
    };
    const Check checks[] = { { Easing::ease_out, 0, 0, 0.58, 1 },
                             { Easing::ease_in_out, 0.42, 0, 0.58, 1 },
                             { Easing::emphasized, 0.2, 0.8, 0.2, 1 },
                             { Easing::overshoot, 0.34, 1.56, 0.64, 1 },
                             { Easing::decelerate, 0.33, 1, 0.68, 1 } };
    for (const Check& check : checks)
        for (int progress = 0; progress <= kMotionOne; progress += 7)
        {
            const double expected =
                bezier_at(check.x1, check.y1, check.x2, check.y2, progress / double(kMotionOne)) * kMotionOne;
            assert(std::fabs(ease(check.easing, progress) - expected) <= 6.0);
        }
}

void test_animate()
{
    Ui       ui(kTonal, 100, 100);
    Recorder recorder;
    ui.set_listener(&recorder);
    Box box(SurfaceRole::card);
    box.set_frame({ 10, 10, 20, 20 });
    ui.add(box);
    ui.tick(1000);

    ui.animate(box, Property::offset_y, -50, kLinear100);
    assert(ui.animating(box) && ui.animating(box, Property::offset_y) && box.offset().y == 0);
    ui.clear_dirty();
    ui.tick(1050);
    assert(box.offset().y == -25 && !ui.dirty().empty());
    ui.tick(1100);
    assert(box.offset().y == -50 && !ui.animating());
    assert(recorder.events.size() == 1 && recorder.events[0].first == &box
           && recorder.events[0].second == Event::finished);

    // After a delay, from a given value.
    ui.animate_from(box, Property::opacity, 0, 255, kLinear100, AnimationEnd::stay, 50);
    assert(box.opacity() == 0);
    ui.tick(1125);
    assert(box.opacity() == 0);
    ui.tick(1200);
    assert(box.opacity() == 127);
    ui.tick(1250);
    assert(box.opacity() == 255 && recorder.count(Event::finished) == 2);

    // A new target is reached from wherever the old animation was.
    ui.animate(box, Property::offset_x, 100, kLinear100);
    ui.tick(1300);
    assert(box.offset().x == 50);
    ui.animate(box, Property::offset_x, 0, kLinear100);
    ui.tick(1350);
    assert(box.offset().x == 25);
    // Stopped where it is; finished at its end.
    ui.stop_animations(box);
    ui.tick(1400);
    assert(box.offset().x == 25 && !ui.animating());
    ui.animate(box, Property::offset_x, 70, kLinear100);
    ui.finish_animations(box);
    assert(box.offset().x == 70 && !ui.animating());
    // Hidden at the end.
    ui.animate(box, Property::opacity, 0, kLinear100, AnimationEnd::hide);
    ui.tick(1500);
    assert(!box.visible() && box.opacity() == 0);
    box.set_visible(true);
    box.set_opacity(kOpaque);

    // A widget leaving the tree takes its animations, and its children's, along.
    Box child;
    box.add(child);
    ui.animate(child, Property::offset_x, 30, kLinear100);
    assert(ui.animating(child));
    box.remove();
    assert(!ui.animating());
    ui.tick(1600);
    // Not in this Ui, or no time: set at once.
    ui.animate(child, Property::offset_x, 40, kLinear100);
    assert(child.offset().x == 40 && !ui.animating());
    ui.add(box);
    ui.animate(box, Property::offset_y, 5, Motion{});
    assert(box.offset().y == 5 && !ui.animating());

    // A full table: the one that does not fit is set at once.
    std::vector<Box> boxes(Animator::kCapacity + 1);
    for (Box& each : boxes)
        ui.add(each);
    for (Box& each : boxes)
        ui.animate(each, Property::offset_x, 9, kLinear100);
    assert(boxes.back().offset().x == 9 && !ui.animating(boxes.back()) && ui.animating(boxes.front()));
    for (Box& each : boxes)
        each.remove();

    // The clock wraps around.
    ui.tick(0xFFFFFFF0U);
    ui.animate_from(box, Property::offset_x, 0, 1024, { 128, Easing::linear });
    ui.tick(0x00000040U);  // 80 ms later
    assert(box.offset().x == 640);
}

void test_transitions()
{
    Ui       ui(kTonal, 100, 100);
    Recorder recorder;
    ui.set_listener(&recorder);
    Box page(SurfaceRole::page);
    page.set_frame({ 0, 0, 100, 100 });
    page.set_visible(false);
    ui.add(page);
    Box bar(SurfaceRole::sheet);
    bar.set_frame({ 0, 80, 100, 20 });
    ui.add(bar);
    assert(distance_to_edge(ui, bar, Edge::bottom) == 20 && distance_to_edge(ui, bar, Edge::top) == 100);
    assert(distance_to_edge(ui, bar, Edge::left) == 100 && distance_to_edge(ui, bar, Edge::right) == 100);

    // The whole screen comes down from the top.
    ui.tick(0);
    slide_in(ui, page, Edge::top, kLinear100);
    assert(page.visible() && page.offset().y == -100);
    ui.tick(50);
    assert(page.offset().y == -50);
    ui.tick(100);
    assert(page.offset().y == 0);
    // Out to the right, hidden at the end.
    slide_out(ui, page, Edge::right, kLinear100);
    ui.tick(150);
    assert(page.offset().x == 50 && page.visible());
    // Called back half way: it turns from where it is.
    slide_in(ui, page, Edge::right, kLinear100);
    ui.tick(200);
    assert(page.offset().x == 25);
    ui.tick(250);
    assert(page.offset().x == 0 && page.visible());
    slide_out(ui, page, Edge::right, kLinear100);
    ui.tick(350);
    assert(!page.visible() && page.offset().x == 100);

    // Fades.
    fade_out(ui, bar, kLinear100);
    ui.tick(400);
    assert(bar.opacity() == 128);
    ui.tick(450);
    assert(!bar.visible());
    fade_in(ui, bar, kLinear100);
    assert(bar.visible() && bar.opacity() == 0);
    ui.tick(550);
    assert(bar.opacity() == kOpaque);
    // A faded-out widget slides in opaque.
    fade_out(ui, page, Motion{});
    slide_in(ui, page, Edge::left, kLinear100);
    assert(page.opacity() == kOpaque && page.offset().x == -100);
}

void test_switch_and_choices()
{
    for (const Theme* theme : { &kTonal, &kMinimal })
    {
        Ui     ui(*theme, 100, 100);
        Switch toggle;
        toggle.set_frame({ 0, 0, 60, 40 });
        ui.add(toggle);
        ui.tick(0);
        finger(ui, 10, 10);
        lift(ui);
        assert(toggle.on() && ui.animating(toggle, Property::value));
        int highest = 0;
        for (std::uint32_t now = 10; now <= 400; now += 10)
        {
            ui.tick(now);
            highest = std::max(highest, static_cast<int>(Animator::value_of(toggle, Property::value)));
        }
        assert(Animator::value_of(toggle, Property::value) == 256 && !ui.animating());
        // Tonal springs past the end, minimal does not.
        assert(theme == &kTonal ? highest > 256 : highest == 256);
        toggle.set_on(false);  // without animation: at once
        assert(Animator::value_of(toggle, Property::value) == 0);

        const char* const labels[] = { "1", "2", "3", "4" };
        Segmented         choices(labels, 4);
        choices.set_frame({ 0, 50, 100, 40 });
        ui.add(choices);
        finger(ui, 90, 60);
        lift(ui);
        assert(choices.selected() == 3 && ui.animating(choices));
        ui.tick(450);
        ui.tick(900);
        assert(Animator::value_of(choices, Property::value) == 3 * 256);
        choices.set_selected(1);
        assert(Animator::value_of(choices, Property::value) == 256);
    }
}

void test_coasting_list()
{
    Ui       ui(kTonal, 100, 100);
    Recorder recorder;
    ui.set_listener(&recorder);
    ScrollView list;
    list.set_frame({ 0, 0, 100, 100 });
    list.set_content_height(1000);
    std::vector<ListItem> items(20);
    for (std::size_t index = 0; index < items.size(); ++index)
    {
        items[index].set_frame({ 0, static_cast<std::int16_t>(index * 50), 100, 50 });
        list.add(items[index]);
    }
    ui.add(list);

    // A flick upwards: 20 pixels every 16 ms when lifted.
    std::uint32_t now = 0;
    ui.tick(now);
    finger(ui, 50, 80);
    ui.tick(now += 16);
    finger(ui, 50, 70);
    ui.tick(now += 16);
    finger(ui, 50, 50);  // past the slop: the list takes it
    ui.tick(now += 16);
    finger(ui, 50, 30);
    ui.tick(now += 16);
    finger(ui, 50, 10);
    assert(list.position() == 40);
    lift(ui);
    assert(ui.animating(list, Property::scroll_y) && recorder.events.empty());
    ui.tick(now += 300);
    const std::int32_t coasting = list.position();
    assert(coasting > 100);
    ui.tick(now += 1000);
    assert(!ui.animating() && list.position() > coasting && list.position() < 600);

    // A touch on a coasting list stops it; the item under the finger is not tapped.
    finger(ui, 50, 80);
    ui.tick(now += 16);
    finger(ui, 50, 40);
    ui.tick(now += 16);
    finger(ui, 50, 0);
    lift(ui);
    assert(ui.animating(list));
    ui.tick(now += 100);
    const std::int32_t before = list.position();
    finger(ui, 50, 50);
    assert(!ui.animating());
    ui.tick(now += 100);
    lift(ui);
    assert(list.position() == before && recorder.count(Event::clicked) == 0);
    // At rest a tap reaches the item again.
    finger(ui, 50, 50);
    lift(ui);
    assert(recorder.count(Event::clicked) == 1);

    // A slow drag, or a finger that stops before it is lifted: no coasting.
    finger(ui, 50, 80);
    ui.tick(now += 200);
    finger(ui, 50, 60);
    ui.tick(now += 200);
    finger(ui, 50, 40);
    ui.tick(now += 200);
    lift(ui);
    assert(!ui.animating());
    finger(ui, 50, 80);
    ui.tick(now += 16);
    finger(ui, 50, 40);
    ui.tick(now += 16);
    finger(ui, 50, 10);
    ui.tick(now += 200);
    lift(ui);
    assert(!ui.animating());
    // Animated scrolling to a place, clamped to the content.
    list.scroll_to(5000, true);
    ui.tick(now += 1000);
    assert(list.position() == list.max_position() && list.max_position() == 900);
}

// A tiny font ('A' and '?') with lines taller than some frames below.
constexpr std::uint8_t kFontData[] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
constexpr Glyph        kGlyphs[]   = { { 0, 0x3F, 2, 8, 0, 0, 3 }, { 0, 0x41, 2, 8, 0, 0, 3 } };
constexpr Font         kFont{ kGlyphs, 2, kFontData, 8, 6 };
constexpr ThemeFonts   kFonts{ &kFont, &kFont, &kFont, &kFont };
constexpr Theme        kThemes[] = { themes::tonal(kFonts), themes::glass(kFonts), themes::minimal(kFonts) };
// A 6x6 mask, larger than the icon's frame.
constexpr std::uint8_t kMask[36] = { 255, 255, 255, 255, 255, 255, 255, 0, 0, 0, 0, 255, 255, 0,   255, 255, 0,   255,
                                     255, 0,   255, 255, 0,   255, 255, 0, 0, 0, 0, 255, 255, 255, 255, 255, 255, 255 };
constexpr Image        kSquare{ kMask, nullptr, 6, 6, 6, ImageFormat::a8 };

/// Each frame drawn as an output does it (the dirty parts over the last
/// frame) equals the whole frame drawn from scratch: nothing a widget draws
/// is left behind when it moves, fades, springs or changes its look.
void test_dirty_matches_whole()
{
    constexpr int     kSize = 120;
    Ui                ui(kThemes[0], kSize, kSize);
    Box               card(SurfaceRole::card);
    Label             label("AAA", TextStyle::body);  // 2 rows high, the line is 8
    Icon              icon(&kSquare);                 // 2x2, the image 6x6
    Switch            toggle;                         // 20 high, the track 32
    Slider            slider(100);
    Button            button(ButtonRole::primary, &kSquare, "A");
    const char* const labels[] = { "A", "AA", "A" };
    Segmented         choices(labels, 3);
    ScrollView        list;
    ListItem          rows[6];
    Box               sheet(SurfaceRole::sheet);
    Scrim             scrim;
    card.set_frame({ 4, 4, 70, 50 });
    label.set_frame({ 4, 4, 40, 2 });
    icon.set_frame({ 50, 6, 2, 2 });
    toggle.set_frame({ 4, 20, 60, 20 });
    slider.set_frame({ 80, 8, 36, 12 });
    button.set_frame({ 78, 26, 40, 30 });
    choices.set_frame({ 4, 60, 112, 24 });
    list.set_frame({ 4, 88, 60, 30 });
    list.set_content_height(6 * 20);
    sheet.set_frame({ 66, 86, 54, 34 });
    scrim.set_frame({ 0, 0, kSize, kSize });
    scrim.set_visible(false);
    ui.add(card);
    card.add(label);
    card.add(icon);
    card.add(toggle);
    ui.add(slider);
    ui.add(button);
    ui.add(choices);
    ui.add(list);
    for (int index = 0; index < 6; ++index)
    {
        rows[index].set_title("AA");
        rows[index].set_frame({ 0, static_cast<std::int16_t>(index * 20), 60, 20 });
        list.add(rows[index]);
    }
    ui.add(sheet);
    ui.add(scrim);

    std::vector<std::uint16_t> screen(kSize * kSize, 0), fresh(kSize * kSize, 0);
    std::uint32_t              now = 0;
    for (int frame = 0; frame < 400; ++frame, now += 16)
    {
        ui.tick(now);
        switch (frame)
        {
            case 5:
                finger(ui, 10, 30);  // the switch springs on
                lift(ui);
                break;
            case 30:
                finger(ui, 100, 70);  // the third choice
                lift(ui);
                break;
            case 50:
                slide_out(ui, card, Edge::left, kThemes[0].motion.bar);
                slider.set_value(77);
                break;
            case 70:
                slide_in(ui, card, Edge::top, kThemes[0].motion.page);
                fade_in(ui, scrim, kThemes[0].motion.fade);
                break;
            case 90:
                fade_out(ui, scrim, kThemes[0].motion.fade);
                ui.animate(sheet, Property::offset_y, -40, kThemes[0].motion.bar);
                break;
            case 110:
                ui.set_theme(kThemes[1]);
                finger(ui, 10, 30);  // and off again, in another look
                lift(ui);
                break;
            case 140:
                finger(ui, 30, 115);  // a flick on the list
                ui.tick(now += 16);
                finger(ui, 30, 100);
                ui.tick(now += 16);
                finger(ui, 30, 90);
                lift(ui);
                break;
            case 200:
                ui.set_theme(kThemes[2]);
                finger(ui, 10, 70);  // the first choice, without overshoot
                lift(ui);
                button.set_selected(true);
                break;
            case 260:
                finger(ui, 90, 40);  // the button held down
                break;
            case 280:
                lift(ui);
                card.set_enabled(false);
                ui.animate(card, Property::opacity, 100, kThemes[2].motion.fade);
                break;
            default:
                break;
        }
        for (const Rect& area : ui.dirty())
        {
            Canvas canvas(&screen[static_cast<std::size_t>(area.y * kSize + area.x)], kSize, area);
            ui.paint(canvas);
        }
        ui.clear_dirty();
        Canvas whole(fresh.data(), kSize, Rect{ 0, 0, kSize, kSize });
        ui.paint(whole);
        if (fresh != screen)
            std::printf("frame %d: the dirty parts missed pixels\n", frame);
        assert(fresh == screen);
    }
    assert(toggle.on() == false && choices.selected() == 0 && list.position() > 0);
    assert(card.offset().x == 0 && card.offset().y == 0 && card.opacity() == 100);
}

}  // namespace

int main()
{
    test_easing();
    test_animate();
    test_transitions();
    test_switch_and_choices();
    test_coasting_list();
    test_dirty_matches_whole();
    std::puts("brick_ui_motion_tests: all passed");
    return 0;
}
