#include <array>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "brick/ui/Canvas.h"
#include "brick/ui/Color.h"
#include "brick/ui/Font.h"
#include "brick/ui/Geometry.h"
#include "brick/ui/Image.h"

namespace
{

using brick::ui::Align;
using brick::ui::Canvas;
using brick::ui::Color;
using brick::ui::Glyph;
using brick::ui::Image;
using brick::ui::ImageFormat;
using brick::ui::Rect;

constexpr Color kBlack = 0x0000;
constexpr Color kWhite = 0xFFFF;
constexpr Color kRed   = brick::ui::hex(0xFF0000);

/// A small screen of RGB565 pixels.
template <int Width, int Height>
struct Screen
{
    std::array<std::uint16_t, Width * Height> pixels{};

    explicit Screen(Color color = kBlack) { pixels.fill(color); }
    Canvas         canvas() { return Canvas(pixels.data(), Width, Rect{ 0, 0, Width, Height }); }
    std::uint16_t& at(int x, int y) { return pixels[static_cast<std::size_t>(y * Width + x)]; }
};

int channel_error(std::uint8_t a, std::uint8_t b)
{
    return std::abs(static_cast<int>(a) - static_cast<int>(b));
}

void test_colors()
{
    static_assert(brick::ui::rgb(255, 255, 255) == 0xFFFF);
    static_assert(brick::ui::rgb(0, 0, 0) == 0x0000);
    static_assert(brick::ui::hex(0xFF0000) == 0xF800);
    static_assert(brick::ui::hex(0x00FF00) == 0x07E0);
    static_assert(brick::ui::hex(0x0000FF) == 0x001F);
    static_assert(brick::ui::red8(0xF800) == 255 && brick::ui::green8(0x07E0) == 255
                  && brick::ui::blue8(0x001F) == 255);
    static_assert(brick::ui::multiply(255, 255) == 255 && brick::ui::multiply(255, 0) == 0);
    static_assert(brick::ui::multiply(128, 255) == 128);
    static_assert(brick::ui::mix(kBlack, kWhite, 0) == kBlack && brick::ui::mix(kBlack, kWhite, 255) == kWhite);

    // The ends and every 5-bit step against a per-channel blend.
    std::uint32_t seed = 12345;
    for (int sample = 0; sample < 20000; ++sample)
    {
        seed                       = seed * 1103515245U + 12345U;
        const auto under           = static_cast<Color>(seed >> 8U);
        seed                       = seed * 1103515245U + 12345U;
        const auto          over   = static_cast<Color>(seed >> 8U);
        const std::uint32_t a32    = (seed >> 3U) % 33U;
        const Color         result = brick::ui::blend32(under, over, a32);
        const auto          expect = [&](std::uint32_t low, std::uint32_t high, std::uint32_t shift, std::uint32_t mask)
        {
            const int below = static_cast<int>((low >> shift) & mask);
            const int above = static_cast<int>((high >> shift) & mask);
            return below + (above - below) * static_cast<int>(a32) / 32;
        };
        assert(std::abs(static_cast<int>((result >> 11U) & 0x1FU) - expect(under, over, 11, 0x1F)) <= 1);
        assert(std::abs(static_cast<int>((result >> 5U) & 0x3FU) - expect(under, over, 5, 0x3F)) <= 1);
        assert(std::abs(static_cast<int>(result & 0x1FU) - expect(under, over, 0, 0x1F)) <= 1);
        assert(brick::ui::blend32(under, over, 0) == under);
        assert(brick::ui::blend32(under, over, 32) == over);
    }
    assert(brick::ui::blend(kBlack, kWhite, 0) == kBlack);
    assert(brick::ui::blend(kBlack, kWhite, 255) == kWhite);
    const Color half = brick::ui::darken32(kWhite, 16);
    assert(channel_error(brick::ui::red8(half), 128) <= 8 && channel_error(brick::ui::green8(half), 128) <= 4);
    assert(brick::ui::darken32(kWhite, 0) == kBlack && brick::ui::darken32(kRed, 32) == kRed);
}

void test_geometry()
{
    constexpr Rect a{ 0, 0, 10, 10 };
    constexpr Rect b{ 5, 5, 10, 10 };
    static_assert(brick::ui::intersect(a, b) == Rect{ 5, 5, 5, 5 });
    static_assert(brick::ui::unite(a, b) == Rect{ 0, 0, 15, 15 });
    static_assert(brick::ui::intersect(a, Rect{ 20, 20, 5, 5 }).empty());
    static_assert(brick::ui::unite(Rect{}, b) == b);
    static_assert(a.overlaps(b) && !a.overlaps(Rect{ 10, 0, 5, 5 }));
    static_assert(a.inset(2) == Rect{ 2, 2, 6, 6 } && a.inset(-1) == Rect{ -1, -1, 12, 12 });
    static_assert(a.contains(9, 9) && !a.contains(10, 9));
    static_assert(Rect::from_edges(4, 4, 2, 9).empty());
}

void test_fill_and_clip()
{
    Screen<8, 8> screen;
    Canvas       canvas = screen.canvas();
    canvas.fill(Rect{ -2, -2, 4, 4 }, kWhite);
    assert(screen.at(0, 0) == kWhite && screen.at(1, 1) == kWhite && screen.at(2, 2) == kBlack);
    const Rect before = canvas.clip_to(Rect{ 4, 4, 2, 2 });
    canvas.fill(Rect{ 0, 0, 8, 8 }, kRed);
    assert(screen.at(4, 4) == kRed && screen.at(5, 5) == kRed && screen.at(6, 6) == kBlack
           && screen.at(3, 4) == kBlack);
    canvas.set_clip(before);
    canvas.fill(Rect{ 7, 0, 1, 8 }, kWhite, 128);
    assert(channel_error(brick::ui::green8(screen.at(7, 3)), 128) <= 8);

    // A band of a taller screen: positions stay those of the screen.
    std::array<std::uint16_t, 8 * 2> band{};
    Canvas                           rows(band.data(), 8, Rect{ 0, 10, 8, 2 });
    rows.fill(Rect{ 2, 0, 3, 11 }, kWhite);
    assert(band[2] == kWhite && band[4] == kWhite && band[5] == kBlack && band[8 + 2] == kBlack);
}

void test_round_rect()
{
    Screen<40, 30> screen;
    Canvas         canvas = screen.canvas();
    canvas.fill_round(Rect{ 4, 4, 30, 20 }, 8, kWhite);
    // Outside the corner, inside, and the antialiased edge between.
    assert(screen.at(4, 4) == kBlack && screen.at(19, 14) == kWhite && screen.at(4, 14) == kWhite);
    bool partial = false;
    for (int x = 4; x < 12; ++x)
        partial = partial || (screen.at(x, 5) != kBlack && screen.at(x, 5) != kWhite);
    assert(partial);
    // Symmetric left to right and top to bottom.
    for (int y = 0; y < 30; ++y)
        for (int x = 0; x < 40; ++x)
        {
            const int mirror_x = 4 + 4 + 30 - 1 - x;
            const int mirror_y = 4 + 4 + 20 - 1 - y;
            if (mirror_x >= 0 && mirror_x < 40)
                assert(screen.at(x, y) == screen.at(mirror_x, y));
            if (mirror_y >= 0 && mirror_y < 30)
                assert(screen.at(x, y) == screen.at(x, mirror_y));
        }

    // Drawn in bands of 7 rows it is the same picture, pixel for pixel.
    std::array<std::uint16_t, 40 * 7> band{};
    for (int top = 0; top < 30; top += 7)
    {
        band.fill(kBlack);
        const int height = top + 7 <= 30 ? 7 : 30 - top;
        Canvas rows(band.data(), 40, Rect{ 0, static_cast<std::int16_t>(top), 40, static_cast<std::int16_t>(height) });
        rows.fill_round(Rect{ 4, 4, 30, 20 }, 8, kWhite);
        for (int y = 0; y < height; ++y)
            for (int x = 0; x < 40; ++x)
                assert(band[static_cast<std::size_t>(y * 40 + x)] == screen.at(x, top + y));
    }

    // Different radii per corner: the top ones round, the bottom ones square.
    Screen<20, 20> sheet;
    Canvas         sheet_canvas = sheet.canvas();
    sheet_canvas.fill_round(Rect{ 0, 0, 20, 20 }, brick::ui::Radii::top(8), kWhite);
    assert(sheet.at(0, 0) == kBlack && sheet.at(19, 0) == kBlack && sheet.at(0, 19) == kWhite
           && sheet.at(19, 19) == kWhite);
}

void test_stroke_disc_shadow()
{
    Screen<30, 30> screen;
    Canvas         canvas = screen.canvas();
    canvas.stroke_round(Rect{ 2, 2, 26, 26 }, 6, 2, kWhite);
    assert(screen.at(15, 2) == kWhite && screen.at(15, 3) == kWhite && screen.at(15, 4) == kBlack);
    assert(screen.at(15, 15) == kBlack && screen.at(2, 15) == kWhite && screen.at(27, 15) == kWhite);

    Screen<20, 20> disc;
    Canvas         disc_canvas = disc.canvas();
    disc_canvas.disc(10, 10, 6, kWhite);
    assert(disc.at(9, 9) == kWhite && disc.at(10, 10) == kWhite && disc.at(10, 2) == kBlack);
    assert(disc.at(9, 4) == disc.at(10, 4) && disc.at(4, 9) == disc.at(15, 9));

    Screen<40, 40> shade(kWhite);
    Canvas         shade_canvas = shade.canvas();
    shade_canvas.shadow(Rect{ 10, 10, 20, 20 }, 4, 8, kBlack, 255);
    // Dark in the middle, fading outward, untouched far away.
    assert(shade.at(20, 20) == kBlack && shade.at(0, 0) == kWhite);
    assert(brick::ui::green8(shade.at(20, 7)) > brick::ui::green8(shade.at(20, 12)));
}

void test_gradient_and_dim()
{
    Screen<16, 64> screen(kWhite);
    Canvas         canvas = screen.canvas();
    canvas.gradient(Rect{ 0, 0, 16, 64 }, kBlack, 255, kBlack, 0);
    assert(screen.at(5, 0) == kBlack && screen.at(5, 63) == kWhite);
    // The dithered middle averages about half the brightness.
    int sum = 0;
    for (int x = 0; x < 16; ++x)
        for (int y = 30; y < 34; ++y)
            sum += brick::ui::green8(screen.at(x, y));
    const int average = sum / 64;
    assert(average > 100 && average < 155);

    // Opaque from black to white: the dithered rows grow brighter step by step.
    Screen<16, 64> ramp;
    Canvas         ramp_canvas = ramp.canvas();
    ramp_canvas.gradient(Rect{ 0, 0, 16, 64 }, kBlack, 255, kWhite, 255);
    int previous = -1;
    for (int y = 0; y < 64; ++y)
    {
        int row = 0;
        for (int x = 0; x < 16; ++x)
            row += brick::ui::green8(ramp.at(x, y));
        assert(row / 16 >= previous && std::abs(row / 16 - y * 255 / 63) <= 6);
        previous = row / 16;
    }
    assert(ramp.at(0, 0) == kBlack && ramp.at(15, 63) == kWhite);

    Screen<4, 4> dim(kWhite);
    Canvas       dim_canvas = dim.canvas();
    dim_canvas.dim(Rect{ 0, 0, 2, 4 }, 128);
    assert(channel_error(brick::ui::green8(dim.at(0, 0)), 128) <= 8 && dim.at(3, 0) == kWhite);
}

void test_images()
{
    // A 3x2 a4 mask: full, half, none / none, full, full.
    static constexpr std::uint8_t kMask[] = { 0xF8, 0x00, 0x0F, 0xF0 };
    const Image                   mask{ kMask, nullptr, 3, 2, 2, ImageFormat::a4 };
    Screen<6, 4>                  screen;
    Canvas                        canvas = screen.canvas();
    canvas.draw(1, 1, mask, kWhite);
    assert(screen.at(1, 1) == kWhite && screen.at(3, 1) == kBlack && screen.at(1, 2) == kBlack
           && screen.at(2, 2) == kWhite && screen.at(3, 2) == kWhite);
    assert(screen.at(2, 1) != kWhite && screen.at(2, 1) != kBlack);
    // Partly outside the screen.
    canvas.draw(-2, 3, mask, kRed);
    assert(screen.at(0, 3) == kBlack);

    static constexpr std::uint8_t kPixels[] = { 0x00, 0xF8, 0xE0, 0x07 };  // red, green (little endian)
    static constexpr std::uint8_t kAlpha[]  = { 255, 0 };
    const Image                   picture{ kPixels, kAlpha, 2, 1, 4, ImageFormat::rgb565a8 };
    Screen<2, 1>                  small(kWhite);
    Canvas                        small_canvas = small.canvas();
    small_canvas.draw(0, 0, picture, 0);
    assert(small.at(0, 0) == kRed && small.at(1, 0) == kWhite);
    const Image opaque{ kPixels, nullptr, 2, 1, 4, ImageFormat::rgb565 };
    small_canvas.draw(0, 0, opaque, 0);
    assert(small.at(1, 0) == 0x07E0);
}

// A tiny font: ' ', '.', '?', 'A', 'ą' and the ellipsis.
constexpr std::uint8_t kFontData[] = {
    0xF0,        // '.'  1x1
    0xF0,        // '?'  1x1
    0xFF, 0xFF,  // 'A'  2x2
    0xFF, 0xFF,  // 'ą'  2x2
    0xFF, 0xF0,  // '…'  3x1
};
constexpr Glyph kGlyphs[] = {
    { 0, 0x20, 0, 0, 0, 0, 2 }, { 0, 0x2E, 1, 1, 0, 3, 2 },  { 1, 0x3F, 1, 1, 0, 0, 2 },
    { 2, 0x41, 2, 2, 0, 1, 3 }, { 4, 0x105, 2, 2, 0, 1, 3 }, { 6, 0x2026, 3, 1, 0, 3, 4 },
};
constexpr brick::ui::Font kFont{ kGlyphs, 6, kFontData, 4, 3 };

void test_utf8()
{
    const char* text = "A\xC4\x85\xE2\x80\xA6";  // A ą …
    assert(brick::ui::next_code_point(text) == U'A');
    assert(brick::ui::next_code_point(text) == U'ą');
    assert(brick::ui::next_code_point(text) == U'…');
    assert(brick::ui::next_code_point(text) == 0);
    const char* broken = "\xC4"
                         "A\xC0\x80\xED\xA0\x80";
    assert(brick::ui::next_code_point(broken) == 0xFFFD);  // a lead byte without its continuation
    assert(brick::ui::next_code_point(broken) == U'A');
    assert(brick::ui::next_code_point(broken) == 0xFFFD);  // overlong
    (void)brick::ui::next_code_point(broken);
    assert(brick::ui::next_code_point(broken) == 0xFFFD);  // a surrogate
}

void test_text()
{
    Glyph glyph{};
    assert(kFont.find(U'A', glyph) && glyph.advance == 3);
    assert(kFont.find(U'ą', glyph) && glyph.code == 0x105);
    assert(!kFont.find(U'B', glyph));
    assert(Canvas::text_width(kFont, "AA") == 6);
    assert(Canvas::text_width(kFont, "AB") == 5);  // 'B' is drawn as '?'
    assert(Canvas::text_width(kFont, "A\xC4\x85") == 6);

    Screen<20, 6> screen;
    Canvas        canvas = screen.canvas();
    canvas.text(1, 0, kFont, kWhite, "AA");
    assert(screen.at(1, 1) == kWhite && screen.at(2, 2) == kWhite && screen.at(3, 1) == kBlack
           && screen.at(4, 1) == kWhite);
    // Right-aligned to x = 20: it ends at column 19.
    Screen<20, 6> right;
    Canvas        right_canvas = right.canvas();
    right_canvas.text(20, 0, kFont, kWhite, "A", 0, Align::right);
    assert(right.at(17, 1) == kWhite && right.at(18, 1) == kWhite && right.at(19, 1) == kBlack);
    // Too wide for 8 pixels: one 'A', then the ellipsis.
    Screen<20, 6> cut;
    Canvas        cut_canvas = cut.canvas();
    cut_canvas.text(0, 0, kFont, kWhite, "AAAA", 8);
    assert(cut.at(0, 1) == kWhite && cut.at(3, 1) == kBlack && cut.at(3, 3) == kWhite && cut.at(5, 3) == kWhite
           && cut.at(6, 1) == kBlack && cut.at(6, 3) == kBlack);
}

}  // namespace

int main()
{
    test_colors();
    test_geometry();
    test_fill_and_clip();
    test_round_rect();
    test_stroke_disc_shadow();
    test_gradient_and_dim();
    test_images();
    test_utf8();
    test_text();
    std::puts("brick_ui_tests: all passed");
    return 0;
}
