#pragma once

#include <cstddef>
#include <cstdint>

#include "brick/ui/Image.h"

namespace brick::ui
{

/// One character of a Font: an a4 mask (rows of whole bytes) placed against
/// the pen. left and top are from the pen and from the top of the line.
struct Glyph
{
    std::uint32_t offset;  ///< of the mask in Font::data
    std::uint16_t code;
    std::uint8_t  width;
    std::uint8_t  height;
    std::int8_t   left;
    std::int8_t   top;
    std::uint8_t  advance;
};

/// Antialiased glyphs of one face and size, in ascending order of their codes
/// (tools/assets/brick_ui_assets.py). Codes reach to U+FFFF; icons kept as a
/// font use the private area from U+E000. The tables may be in program memory
/// (BRICK_PROGMEM on ESP8266): they are read through brick_progmem_* only.
struct Font
{
    const Glyph*        glyphs;
    std::uint16_t       count;
    const std::uint8_t* data;
    std::uint8_t        line_height;
    std::uint8_t        baseline;  ///< from the top of the line

    /// Copies the glyph of code into glyph; false when the font lacks it.
    bool find(char32_t code, Glyph& glyph) const;

    /// The mask of a glyph as an image.
    Image mask(const Glyph& glyph) const
    {
        return { data + glyph.offset,
                 nullptr,
                 glyph.width,
                 glyph.height,
                 static_cast<std::uint16_t>((glyph.width + 1U) / 2U),
                 ImageFormat::a4 };
    }
};

/// UTF-8 text, one code point at a time. A broken sequence gives U+FFFD and
/// moves on by one byte; the end gives 0.
char32_t next_code_point(const char*& text);

}  // namespace brick::ui
