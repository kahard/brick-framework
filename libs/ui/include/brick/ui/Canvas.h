#pragma once

#include <cstdint>

#include "brick/interfaces/display/WritablePixelBuffer.h"
#include "brick/ui/Color.h"
#include "brick/ui/Font.h"
#include "brick/ui/Geometry.h"
#include "brick/ui/Image.h"

namespace brick::ui
{

enum class Align : std::uint8_t
{
    left,
    center,
    right,
};

/// Draws into an RGB565 window of the screen: a whole frame buffer, a band of
/// a few rows in fast memory before it goes to the display, or the rows of a
/// video frame about to be shown. Positions are those of the screen and what
/// falls outside the clip is cut off, so the same calls draw any part of a
/// picture; drawing goes over what is there.
///
/// Edges are antialiased; opacity has 5 bits per pixel (33 steps), and the
/// gradients are dithered so that the steps do not show as bands. Integer
/// and fixed-point arithmetic only.
class Canvas final
{
public:
    /// pixels: the window's first pixel; stride: pixels from one row to the next.
    Canvas(std::uint16_t* pixels, std::int32_t stride, Rect window);

    /// window of a frame buffer whose first pixel is the screen's first one.
    Canvas(const brick::interfaces::display::WritablePixelBuffer& target, Rect window);

    Rect window() const { return window_; }
    Rect clip() const { return clip_; }

    /// Limits drawing to area (within the window); returns the clip before, to
    /// hand back to set_clip() afterwards.
    Rect clip_to(Rect area);
    void set_clip(Rect area);

    /// Part of area is inside the clip.
    bool touches(Rect area) const { return clip_.overlaps(area); }

    void fill(Rect area, Color color, Alpha alpha = kOpaque);

    /// A rectangle with rounded corners (each radius at most half a side).
    void fill_round(Rect area, Radii radii, Color color, Alpha alpha = kOpaque);

    /// The outline of fill_round(), width pixels wide inside area.
    void stroke_round(Rect area, Radii radii, std::int32_t width, Color color, Alpha alpha = kOpaque);

    /// A soft shadow of a rounded rectangle: its edge fades over blur pixels
    /// (half outside area, half inside). Draw it before the shape it belongs to.
    void shadow(Rect area, Radii radii, std::int32_t blur, Color color, Alpha alpha);

    /// A disc with its middle at the corner between four pixels (cx, cy) and
    /// (cx - 1, cy - 1): 2 * radius pixels across.
    void disc(std::int32_t cx, std::int32_t cy, std::int32_t radius, Color color, Alpha alpha = kOpaque);

    void ring(std::int32_t cx, std::int32_t cy, std::int32_t radius, std::int32_t width, Color color,
              Alpha alpha = kOpaque);

    /// From top_color at top_alpha in the first row to bottom_color at
    /// bottom_alpha in the last one, such as the shade behind a bar.
    void gradient(Rect area, Color top_color, Alpha top_alpha, Color bottom_color, Alpha bottom_alpha);

    /// Darkens what is in area by amount (0: nothing, 255: black): a scrim.
    void dim(Rect area, Alpha amount);

    /// An image with its top-left pixel at x, y. Masks (a4, a8) are drawn in
    /// tint; alpha applies to the whole image.
    void draw(std::int32_t x, std::int32_t y, const Image& image, Color tint, Alpha alpha = kOpaque);

    /// One line of UTF-8 text; y is the top of the line, x its left end, middle
    /// or right end. Wider than max_width (0: no limit) it ends with an
    /// ellipsis. Characters the font lacks are drawn as '?', if it has one.
    void text(std::int32_t x, std::int32_t y, const Font& font, Color color, const char* utf8,
              std::int32_t max_width = 0, Align align = Align::left, Alpha alpha = kOpaque);

    /// Width of the line text() would draw without a limit.
    static std::int32_t text_width(const Font& font, const char* utf8);

private:
    struct Shape;

    std::uint16_t* pixel_(std::int32_t x, std::int32_t y) const
    {
        return pixels_ + (y - window_.top()) * stride_ + (x - window_.left());
    }

    void         span_(std::int32_t x, std::int32_t y, std::int32_t count, Color color, std::uint32_t alpha32);
    void         rasterize_(const Shape& outer, const Shape* inner, Color color, Alpha alpha);
    void         mask_(std::int32_t x, std::int32_t y, const Image& image, Color tint, Alpha alpha);
    void         pixels_565_(std::int32_t x, std::int32_t y, const Image& image, Alpha alpha);
    std::int32_t glyphs_(std::int32_t x, std::int32_t y, const Font& font, Color color, const char* utf8,
                         std::int32_t max_width, Alpha alpha, bool draw);

    std::uint16_t* pixels_;
    std::int32_t   stride_;
    Rect           window_;
    Rect           clip_;
};

}  // namespace brick::ui
