#include "brick/ui/Font.h"

#include "brick/core/memory/ProgramMemory.h"

namespace brick::ui
{

namespace
{
    Glyph glyph_at(const Glyph* glyphs, std::size_t index)
    {
        Glyph glyph{};
        brick_progmem_copy(&glyph, glyphs + index, sizeof(Glyph));
        return glyph;
    }
}  // namespace

bool Font::find(char32_t code, Glyph& glyph) const
{
    if (glyphs == nullptr || count == 0 || code > 0xFFFFU)
        return false;
    // Text is mostly ASCII, whose glyphs come first and usually without gaps.
    if (code >= U' ' && code - U' ' < count)
    {
        glyph = glyph_at(glyphs, code - U' ');
        if (glyph.code == code)
            return true;
    }
    std::size_t low  = 0;
    std::size_t high = count;
    while (low < high)
    {
        const std::size_t middle = (low + high) / 2;
        glyph                    = glyph_at(glyphs, middle);
        if (glyph.code < code)
            low = middle + 1;
        else
            high = middle;
    }
    if (low == count)
        return false;
    glyph = glyph_at(glyphs, low);
    return glyph.code == code;
}

char32_t next_code_point(const char*& text)
{
    const auto*         bytes = reinterpret_cast<const unsigned char*>(text);
    const unsigned char first = bytes[0];
    if (first == 0)
        return 0;
    if (first < 0x80U)
    {
        ++text;
        return first;
    }
    std::size_t length = 0;
    char32_t    code   = 0;
    if ((first & 0xE0U) == 0xC0U)
    {
        length = 2;
        code   = first & 0x1FU;
    }
    else if ((first & 0xF0U) == 0xE0U)
    {
        length = 3;
        code   = first & 0x0FU;
    }
    else if ((first & 0xF8U) == 0xF0U)
    {
        length = 4;
        code   = first & 0x07U;
    }
    else
    {
        ++text;
        return 0xFFFD;
    }
    for (std::size_t index = 1; index < length; ++index)
    {
        if ((bytes[index] & 0xC0U) != 0x80U)
        {
            ++text;
            return 0xFFFD;
        }
        code = (code << 6U) | (bytes[index] & 0x3FU);
    }
    // The shortest form only, no surrogates, nothing past U+10FFFF.
    static constexpr char32_t kSmallest[5] = { 0, 0, 0x80, 0x800, 0x10000 };
    if (code < kSmallest[length] || code > 0x10FFFFU || (code >= 0xD800U && code <= 0xDFFFU))
    {
        ++text;
        return 0xFFFD;
    }
    text += length;
    return code;
}

}  // namespace brick::ui
