#include "brick/ui/Canvas.h"

#include <array>
#include <cstddef>

#include "brick/core/display/Rgb565Pixels.h"
#include "brick/core/memory/ProgramMemory.h"

namespace brick::ui
{

namespace
{
    // Shapes are measured in 1/16 of a pixel; a pixel's centre is at +8.
    constexpr std::int32_t kSub  = 16;
    constexpr std::int32_t kHalf = kSub / 2;
    // Full coverage of a pixel.
    constexpr std::int32_t kFull = 256;

    // 4x4 ordered dither: what is added to an 8-bit opacity before it is cut
    // to 5 bits, so that a smooth fade does not fall into visible steps.
    constexpr std::uint8_t kDither[16] = { 0, 4, 1, 5, 6, 2, 7, 3, 1, 5, 0, 4, 7, 3, 6, 2 };

    constexpr std::int32_t minimum(std::int32_t a, std::int32_t b)
    {
        return a < b ? a : b;
    }
    constexpr std::int32_t maximum(std::int32_t a, std::int32_t b)
    {
        return a > b ? a : b;
    }
    constexpr std::int32_t clamp(std::int32_t value, std::int32_t low, std::int32_t high)
    {
        return value < low ? low : value > high ? high : value;
    }
    constexpr std::int32_t magnitude(std::int32_t value)
    {
        return value < 0 ? -value : value;
    }

    constexpr std::int32_t floor_div(std::int32_t value, std::int32_t divisor)
    {
        const std::int32_t quotient = value / divisor;
        return (value % divisor != 0 && value < 0) ? quotient - 1 : quotient;
    }

    constexpr std::int32_t ceil_div(std::int32_t value, std::int32_t divisor)
    {
        return -floor_div(-value, divisor);
    }

    std::uint32_t square_root(std::uint32_t value)
    {
        std::uint32_t result = 0;
        std::uint32_t bit    = 1U << 30U;
        while (bit > value)
            bit >>= 2U;
        while (bit != 0)
        {
            if (value >= result + bit)
            {
                value -= result + bit;
                result = (result >> 1U) + bit;
            }
            else
            {
                result >>= 1U;
            }
            bit >>= 2U;
        }
        return result;
    }

    /// The square root rounded up.
    std::uint32_t root_up(std::uint32_t value)
    {
        const std::uint32_t root = square_root(value);
        return root * root < value ? root + 1U : root;
    }

    std::uint8_t read_byte(const std::uint8_t* address)
    {
        return static_cast<std::uint8_t>(brick_progmem_read_byte(address));
    }

    Color read_pixel(const std::uint8_t* address)
    {
        return static_cast<Color>(read_byte(address) | (static_cast<std::uint32_t>(read_byte(address + 1)) << 8U));
    }
}  // namespace

/// A rounded rectangle measured for rasterize_(), in 1/16 of a pixel.
struct Canvas::Shape
{
    std::int32_t cx = 0;  ///< centre
    std::int32_t cy = 0;
    std::int32_t hw = 0;  ///< half the width and the height
    std::int32_t hh = 0;
    std::int32_t radius[4]{};     ///< top left, top right, bottom right, bottom left
    std::int32_t feather = kSub;  ///< how far the edge fades
    std::int32_t scale   = 0;     ///< coverage per 1/16 pixel of distance, << 8
    Rect         bounds;          ///< the pixels it may touch
    // Columns [left_end, right_start) are so far from the left and right
    // edges that coverage there depends on the row only.
    std::int32_t left_end    = 0;
    std::int32_t right_start = 0;
    // from_distance() is full at full_at and closer, nothing at zero_at and
    // further (its rounding included: not always half the fade).
    std::int32_t full_at = 0;
    std::int32_t zero_at = 0;

    Shape(Rect area, Radii radii, std::int32_t feather_sub)
    {
        cx                       = (area.left() + area.right()) * kHalf;
        cy                       = (area.top() + area.bottom()) * kHalf;
        hw                       = area.w * kHalf;
        hh                       = area.h * kHalf;
        const std::int32_t limit = minimum(hw, hh);
        radius[0]                = clamp(radii.top_left * kSub, 0, limit);
        radius[1]                = clamp(radii.top_right * kSub, 0, limit);
        radius[2]                = clamp(radii.bottom_right * kSub, 0, limit);
        radius[3]                = clamp(radii.bottom_left * kSub, 0, limit);
        feather                  = maximum(feather_sub, kSub);
        scale                    = (kFull << 8) / feather;
        bounds                   = area.inset(-ceil_div(feather / 2, kSub));
        // The first column whose centre is at least the left radius and half
        // the fade from the left edge, and the last one as far from the right.
        const std::int32_t left_radius  = maximum(radius[0], radius[3]);
        const std::int32_t right_radius = maximum(radius[1], radius[2]);
        left_end                        = ceil_div(area.left() * kSub + left_radius + feather / 2 - kHalf, kSub);
        right_start                     = floor_div(area.right() * kSub - right_radius - feather / 2 - kHalf, kSub) + 1;
        if (right_start < left_end)
        {
            left_end    = bounds.right();
            right_start = bounds.right();
        }
        // Coverage falls as the distance grows: a few steps from half the
        // fade find where it is still full and where it is gone.
        full_at = -(feather / 2);
        while (from_distance(full_at) < kFull)
            --full_at;
        while (from_distance(full_at + 1) == kFull)
            ++full_at;
        zero_at = feather / 2;
        while (from_distance(zero_at) > 0)
            ++zero_at;
        while (from_distance(zero_at - 1) == 0)
            --zero_at;
    }

    std::int32_t from_distance(std::int32_t distance) const
    {
        return clamp(kFull / 2 - ((distance * scale) >> 8), 0, kFull);
    }

    /// Coverage (0..256) of the pixel whose centre is at px, py (1/16 px).
    std::int32_t coverage(std::int32_t px, std::int32_t py) const
    {
        const std::int32_t dx = px - cx;
        const std::int32_t dy = py - cy;
        const std::int32_t r  = dx < 0 ? (dy < 0 ? radius[0] : radius[3]) : (dy < 0 ? radius[1] : radius[2]);
        const std::int32_t qx = magnitude(dx) - (hw - r);
        const std::int32_t qy = magnitude(dy) - (hh - r);
        if (qx > 0 && qy > 0)
        {
            // Round corner: the root only near its edge.
            const auto         squared = static_cast<std::uint32_t>(qx * qx + qy * qy);
            const std::int32_t inside  = r - feather / 2;
            if (inside > 0 && squared <= static_cast<std::uint32_t>(inside * inside))
                return kFull;
            const std::int32_t outside = r + feather / 2;
            if (squared >= static_cast<std::uint32_t>(outside * outside))
                return 0;
            return from_distance(static_cast<std::int32_t>(square_root(squared)) - r);
        }
        return from_distance(maximum(qx, qy) - r);
    }

    /// Coverage of the columns between left_end and right_start.
    std::int32_t row_coverage(std::int32_t py) const { return from_distance(magnitude(py - cy) - hh); }

    /// The columns of one row (inclusive): those it may cover at all, and
    /// those it covers fully (none when full_first > full_last).
    struct Columns
    {
        std::int32_t first      = 0;
        std::int32_t last       = -1;
        std::int32_t full_first = 0;
        std::int32_t full_last  = -1;
    };

    /// On the row dy from the centre, on a side whose corner has radius r:
    /// how far from the centre (|dx|, 1/16 px) pixels are fully covered, and
    /// beyond how far nothing is covered; -1: no such pixel on that side.
    void side(std::int32_t r, std::int32_t dy, std::int32_t& full, std::int32_t& reach) const
    {
        // As coverage(): beside the corner (qx <= 0) by the straight distance,
        // in it by the round one, whose shortcuts (fully inside, fully
        // outside) are what is trusted here; the rest is measured per pixel.
        const std::int32_t half = feather / 2;
        const std::int32_t qy   = magnitude(dy) - (hh - r);
        if (qy > 0)
        {
            const std::int32_t in  = r - half;
            const std::int32_t out = r + half;
            full                   = -1;
            if (qy - r <= full_at)
                full = (hw - r)
                       + (in > 0 && qy <= in ?
                              static_cast<std::int32_t>(square_root(static_cast<std::uint32_t>(in * in - qy * qy))) :
                              0);
            if (qy < out)
                reach = (hw - r) + static_cast<std::int32_t>(root_up(static_cast<std::uint32_t>(out * out - qy * qy)));
            else
                reach = qy - r < zero_at ? hw - r : -1;
            return;
        }
        full  = qy - r <= full_at && hw + full_at >= 0 ? hw + full_at : -1;
        reach = hw + zero_at;
    }

    Columns columns(std::int32_t py) const
    {
        const std::int32_t dy          = py - cy;
        std::int32_t       full_left   = -1;
        std::int32_t       reach_left  = -1;
        std::int32_t       full_right  = -1;
        std::int32_t       reach_right = -1;
        side(dy < 0 ? radius[0] : radius[3], dy, full_left, reach_left);
        side(dy < 0 ? radius[1] : radius[2], dy, full_right, reach_right);
        const std::int32_t centre = ceil_div(cx - kHalf, kSub);  // the first column right of the centre
        Columns            row;
        row.first      = reach_left >= 0 ? floor_div(cx - reach_left - kHalf, kSub) : centre;
        row.last       = reach_right >= 0 ? ceil_div(cx + reach_right - kHalf, kSub) : centre - 1;
        row.full_first = full_left >= 0 ? ceil_div(cx - full_left - kHalf, kSub) : centre;
        row.full_last  = full_right >= 0 ? floor_div(cx + full_right - kHalf, kSub) : centre - 1;
        return row;
    }
};

Canvas::Canvas(std::uint16_t* pixels, std::int32_t stride, Rect window)
    : pixels_(pixels), stride_(stride), window_(window), clip_(window)
{
}

Canvas::Canvas(const brick::interfaces::display::WritablePixelBuffer& target, Rect window)
    : pixels_(nullptr), stride_(static_cast<std::int32_t>(target.stride_bytes / sizeof(std::uint16_t))),
      window_(intersect(
          window, Rect{ 0, 0, static_cast<std::int16_t>(target.width), static_cast<std::int16_t>(target.height) })),
      clip_(window_)
{
    if (target.valid() && !window_.empty())
        pixels_ =
            reinterpret_cast<std::uint16_t*>(target.data + static_cast<std::size_t>(window_.top()) * target.stride_bytes
                                             + static_cast<std::size_t>(window_.left()) * sizeof(std::uint16_t));
    else
        window_ = clip_ = Rect{};
}

Rect Canvas::clip_to(Rect area)
{
    const Rect before = clip_;
    clip_             = intersect(clip_, area);
    return before;
}

void Canvas::set_clip(Rect area)
{
    clip_ = intersect(window_, area);
}

void Canvas::span_(std::int32_t x, std::int32_t y, std::int32_t count, Color color, std::uint32_t alpha32)
{
    std::uint16_t* pixel = pixel_(x, y);
    if (alpha32 >= 32U)
    {
        brick::core::display::fill_rgb565(pixel, static_cast<std::size_t>(count), color);
        return;
    }
    for (std::int32_t index = 0; index < count; ++index)
        pixel[index] = blend32(pixel[index], color, alpha32);
}

void Canvas::fill(Rect area, Color color, Alpha alpha)
{
    const Rect part = intersect(area, clip_);
    if (part.empty() || alpha == 0)
        return;
    const std::uint32_t alpha32 = to_alpha32(alpha);
    for (std::int32_t y = part.top(); y < part.bottom(); ++y)
        span_(part.left(), y, part.w, color, alpha32);
}

void Canvas::rasterize_(const Shape& outer, const Shape* inner, Color color, Alpha alpha)
{
    const Rect part = intersect(outer.bounds, clip_);
    if (part.empty() || alpha == 0)
        return;
    std::int32_t middle_left  = outer.left_end;
    std::int32_t middle_right = outer.right_start;
    if (inner != nullptr)
    {
        middle_left  = maximum(middle_left, inner->left_end);
        middle_right = minimum(middle_right, inner->right_start);
    }
    middle_left              = clamp(middle_left, part.left(), part.right());
    middle_right             = clamp(middle_right, middle_left, part.right());
    const std::uint32_t full = to_alpha32(alpha);  // a fully covered pixel
    for (std::int32_t y = part.top(); y < part.bottom(); ++y)
    {
        const std::int32_t py = y * kSub + kHalf;
        if (middle_right > middle_left)
        {
            std::int32_t covered = outer.row_coverage(py);
            if (inner != nullptr)
                covered = maximum(covered - inner->row_coverage(py), 0);
            const std::uint32_t alpha32 = to_alpha32(static_cast<Alpha>((covered * alpha) >> 8));
            if (alpha32 != 0)
                span_(middle_left, y, middle_right - middle_left, color, alpha32);
        }
        // Either side of the middle: what the shape covers fully is filled at
        // once, what it does not cover skipped (the hole of an outline too),
        // and only the pixels on its edge are measured one by one.
        const Shape::Columns around = outer.columns(py);
        Shape::Columns       hole;
        if (inner != nullptr)
            hole = inner->columns(py);
        const bool         middle = middle_right > middle_left;
        const std::int32_t stop   = minimum(part.right(), around.last + 1);
        std::uint16_t*     row    = pixel_(part.left(), y);
        for (std::int32_t x = maximum(part.left(), around.first); x < stop;)
        {
            if (middle && x >= middle_left && x < middle_right)
            {
                x = middle_right;
                continue;
            }
            const std::int32_t end = middle && x < middle_left ? minimum(stop, middle_left) : stop;
            if (inner != nullptr && x >= hole.full_first && x <= hole.full_last)
            {
                x = minimum(end, hole.full_last + 1);
                continue;
            }
            if (x >= around.full_first && x <= around.full_last
                && (inner == nullptr || x < hole.first || x > hole.last))
            {
                std::int32_t run = minimum(end, around.full_last + 1);
                if (inner != nullptr && x < hole.first)
                    run = minimum(run, hole.first);
                if (full != 0)
                    span_(x, y, run - x, color, full);
                x = run;
                continue;
            }
            const std::int32_t px      = x * kSub + kHalf;
            std::int32_t       covered = outer.coverage(px, py);
            if (inner != nullptr && covered != 0)
                covered = maximum(covered - inner->coverage(px, py), 0);
            if (covered != 0)
            {
                const std::uint32_t alpha32 = to_alpha32(static_cast<Alpha>((covered * alpha) >> 8));
                std::uint16_t&      pixel   = row[x - part.left()];
                if (alpha32 >= 32U)
                    pixel = color;
                else if (alpha32 != 0)
                    pixel = blend32(pixel, color, alpha32);
            }
            ++x;
        }
    }
}

void Canvas::fill_round(Rect area, Radii radii, Color color, Alpha alpha)
{
    if (radii.top_left == 0 && radii.top_right == 0 && radii.bottom_right == 0 && radii.bottom_left == 0)
    {
        fill(area, color, alpha);
        return;
    }
    if (area.empty() || !touches(area))
        return;
    rasterize_(Shape(area, radii, kSub), nullptr, color, alpha);
}

void Canvas::stroke_round(Rect area, Radii radii, std::int32_t width, Color color, Alpha alpha)
{
    const Rect inside = area.inset(width);
    if (inside.empty())
    {
        fill_round(area, radii, color, alpha);
        return;
    }
    if (width <= 0 || !touches(area))
        return;
    const Radii inner_radii{ maximum(radii.top_left - width, 0), maximum(radii.top_right - width, 0),
                             maximum(radii.bottom_right - width, 0), maximum(radii.bottom_left - width, 0) };
    const Shape inner(inside, inner_radii, kSub);
    rasterize_(Shape(area, radii, kSub), &inner, color, alpha);
}

void Canvas::shadow(Rect area, Radii radii, std::int32_t blur, Color color, Alpha alpha)
{
    if (area.empty() || !touches(area.inset(-blur)))
        return;
    rasterize_(Shape(area, radii, blur * kSub), nullptr, color, alpha);
}

void Canvas::disc(std::int32_t cx, std::int32_t cy, std::int32_t radius, Color color, Alpha alpha)
{
    fill_round(Rect::from_edges(cx - radius, cy - radius, cx + radius, cy + radius), radius, color, alpha);
}

void Canvas::ring(std::int32_t cx, std::int32_t cy, std::int32_t radius, std::int32_t width, Color color, Alpha alpha)
{
    stroke_round(Rect::from_edges(cx - radius, cy - radius, cx + radius, cy + radius), radius, width, color, alpha);
}

void Canvas::gradient(Rect area, Color top_color, Alpha top_alpha, Color bottom_color, Alpha bottom_alpha)
{
    const Rect part = intersect(area, clip_);
    if (part.empty())
        return;
    const std::int32_t steps = maximum(area.h - 1, 1);
    for (std::int32_t y = part.top(); y < part.bottom(); ++y)
    {
        const std::int32_t t = (y - area.top()) * 255 / steps;
        const Color color = top_color == bottom_color ? top_color : mix(top_color, bottom_color, static_cast<Alpha>(t));
        const std::int32_t opacity = top_alpha + (bottom_alpha - top_alpha) * t / 255;
        if (opacity <= 0)
            continue;
        std::uint16_t*      pixel  = pixel_(part.left(), y);
        const std::uint8_t* dither = kDither + ((y & 3) << 2);
        if (opacity >= 255 && top_color == bottom_color)
        {
            span_(part.left(), y, part.w, color, 32U);
            continue;
        }
        if (opacity >= 255)
        {
            // Opaque: the colour itself is dithered, so that 5 and 6 bits per
            // channel do not show as bands. The dither repeats every 4
            // columns: the row's 4 colours are computed once.
            const std::int32_t   red   = red8(top_color) + (red8(bottom_color) - red8(top_color)) * t / 255;
            const std::int32_t   green = green8(top_color) + (green8(bottom_color) - green8(top_color)) * t / 255;
            const std::int32_t   blue  = blue8(top_color) + (blue8(bottom_color) - blue8(top_color)) * t / 255;
            std::array<Color, 4> pattern{};
            for (std::size_t column = 0; column < pattern.size(); ++column)
            {
                const std::int32_t step = dither[column];
                pattern[column]         = static_cast<Color>((minimum((red + step) >> 3, 31) << 11)
                                                     | (minimum((green + (step >> 1)) >> 2, 63) << 5)
                                                     | minimum((blue + step) >> 3, 31));
            }
            for (std::int32_t x = part.left(); x < part.right(); ++x, ++pixel)
                *pixel = pattern[static_cast<std::size_t>(x & 3)];
            continue;
        }
        std::array<std::uint32_t, 4> alphas{};
        for (std::size_t column = 0; column < alphas.size(); ++column)
            alphas[column] = static_cast<std::uint32_t>(opacity + dither[column]) >> 3U;
        for (std::int32_t x = part.left(); x < part.right(); ++x, ++pixel)
        {
            const std::uint32_t alpha32 = alphas[static_cast<std::size_t>(x & 3)];
            if (alpha32 != 0)
                *pixel = blend32(*pixel, color, alpha32);
        }
    }
}

void Canvas::dim(Rect area, Alpha amount)
{
    const Rect part = intersect(area, clip_);
    if (part.empty() || amount == 0)
        return;
    const std::uint32_t keep32 = 32U - to_alpha32(amount);
    for (std::int32_t y = part.top(); y < part.bottom(); ++y)
    {
        std::uint16_t* pixel = pixel_(part.left(), y);
        for (std::int32_t index = 0; index < part.w; ++index)
            pixel[index] = darken32(pixel[index], keep32);
    }
}

void Canvas::draw(std::int32_t x, std::int32_t y, const Image& image, Color tint, Alpha alpha)
{
    if (!image.valid() || alpha == 0)
        return;
    if (image.is_mask())
        mask_(x, y, image, tint, alpha);
    else
        pixels_565_(x, y, image, alpha);
}

void Canvas::mask_(std::int32_t x, std::int32_t y, const Image& image, Color tint, Alpha alpha)
{
    const Rect part = intersect(Rect{ static_cast<std::int16_t>(x), static_cast<std::int16_t>(y),
                                      static_cast<std::int16_t>(image.width), static_cast<std::int16_t>(image.height) },
                                clip_);
    if (part.empty())
        return;
    const bool four_bits = image.format == ImageFormat::a4;
    for (std::int32_t row = part.top(); row < part.bottom(); ++row)
    {
        const std::uint8_t* source = image.pixels + static_cast<std::size_t>(row - y) * image.stride;
        std::uint16_t*      pixel  = pixel_(part.left(), row);
        for (std::int32_t column = part.left(); column < part.right(); ++column, ++pixel)
        {
            const std::int32_t index = column - x;
            std::uint32_t      value = 0;
            if (four_bits)
            {
                const std::uint8_t pair = read_byte(source + (index >> 1));
                value                   = ((index & 1) != 0 ? pair & 0x0FU : pair >> 4U) * 17U;
            }
            else
            {
                value = read_byte(source + index);
            }
            if (value == 0)
                continue;
            if (alpha != kOpaque)
                value = multiply(static_cast<Alpha>(value), alpha);
            const std::uint32_t alpha32 = to_alpha32(static_cast<Alpha>(value));
            if (alpha32 >= 32U)
                *pixel = tint;
            else if (alpha32 != 0)
                *pixel = blend32(*pixel, tint, alpha32);
        }
    }
}

void Canvas::pixels_565_(std::int32_t x, std::int32_t y, const Image& image, Alpha alpha)
{
    const Rect part = intersect(Rect{ static_cast<std::int16_t>(x), static_cast<std::int16_t>(y),
                                      static_cast<std::int16_t>(image.width), static_cast<std::int16_t>(image.height) },
                                clip_);
    if (part.empty())
        return;
    const bool          has_alpha = image.format == ImageFormat::rgb565a8;
    const std::uint32_t alpha32   = to_alpha32(alpha);
    for (std::int32_t row = part.top(); row < part.bottom(); ++row)
    {
        const std::size_t   line = static_cast<std::size_t>(row - y);
        const std::uint8_t* source =
            image.pixels + line * image.stride + static_cast<std::size_t>(part.left() - x) * 2U;
        std::uint16_t* pixel = pixel_(part.left(), row);
        if (!has_alpha && alpha32 >= 32U)
        {
            brick_progmem_copy(pixel, source, static_cast<std::size_t>(part.w) * 2U);
            continue;
        }
        const std::uint8_t* opacity = has_alpha ? image.alpha + line * image.width + (part.left() - x) : nullptr;
        for (std::int32_t index = 0; index < part.w; ++index, ++pixel, source += 2)
        {
            std::uint32_t pixel_alpha = alpha32;
            if (has_alpha)
                pixel_alpha = to_alpha32(multiply(read_byte(opacity + index), alpha));
            if (pixel_alpha >= 32U)
                *pixel = read_pixel(source);
            else if (pixel_alpha != 0)
                *pixel = blend32(*pixel, read_pixel(source), pixel_alpha);
        }
    }
}

std::int32_t Canvas::glyphs_(std::int32_t x, std::int32_t y, const Font& font, Color color, const char* utf8,
                             std::int32_t max_width, Alpha alpha, bool draw)
{
    Glyph      question{};
    const bool has_question = font.find(U'?', question);
    // With a limit: room is kept for the ellipsis (or three dots).
    Glyph        ellipsis{};
    std::int32_t ellipsis_width = 0;
    bool         single         = false;
    if (max_width > 0)
    {
        single = font.find(U'…', ellipsis);
        if (!single && font.find(U'.', ellipsis))
            ellipsis_width = 3 * ellipsis.advance;
        else if (single)
            ellipsis_width = ellipsis.advance;
    }
    const bool   rows_shown = draw && y < clip_.bottom() && y + font.line_height > clip_.top();
    std::int32_t pen        = x;
    const char*  cursor     = utf8;
    for (char32_t code = next_code_point(cursor); code != 0; code = next_code_point(cursor))
    {
        Glyph glyph{};
        if (!font.find(code, glyph))
        {
            if (!has_question)
                continue;
            glyph = question;
        }
        if (max_width > 0 && pen - x + glyph.advance > max_width - ellipsis_width)
        {
            for (int dot = 0; dot < (single ? 1 : 3) && ellipsis_width != 0; ++dot)
            {
                if (rows_shown)
                    mask_(pen + ellipsis.left, y + ellipsis.top, font.mask(ellipsis), color, alpha);
                pen += ellipsis.advance;
            }
            break;
        }
        if (rows_shown && glyph.width != 0)
            mask_(pen + glyph.left, y + glyph.top, font.mask(glyph), color, alpha);
        pen += glyph.advance;
    }
    return pen - x;
}

void Canvas::text(std::int32_t x, std::int32_t y, const Font& font, Color color, const char* utf8,
                  std::int32_t max_width, Align align, Alpha alpha)
{
    if (utf8 == nullptr || alpha == 0)
        return;
    const std::int32_t width   = text_width(font, utf8);
    const bool         limited = max_width > 0 && width > max_width;
    const std::int32_t shown   = limited ? max_width : width;
    const std::int32_t left    = align == Align::center ? x - shown / 2 : align == Align::right ? x - shown : x;
    (void)glyphs_(left, y, font, color, utf8, limited ? max_width : 0, alpha, true);
}

std::int32_t Canvas::text_width(const Font& font, const char* utf8)
{
    if (utf8 == nullptr)
        return 0;
    std::int32_t width = 0;
    Glyph        question{};
    const bool   has_question = font.find(U'?', question);
    const char*  cursor       = utf8;
    for (char32_t code = next_code_point(cursor); code != 0; code = next_code_point(cursor))
    {
        Glyph glyph{};
        if (font.find(code, glyph))
            width += glyph.advance;
        else if (has_question)
            width += question.advance;
    }
    return width;
}

}  // namespace brick::ui
