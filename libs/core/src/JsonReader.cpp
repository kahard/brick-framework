#include "brick/core/format/JsonReader.h"

#include <cstring>

namespace brick::core::format
{

namespace
{

    constexpr std::size_t   kMaxDigits     = 18;  ///< significant digits a number keeps (fits in 64 bits)
    constexpr std::int32_t  kMaxExponent   = 100000;
    constexpr std::uint64_t kInt32Limit    = 2147483647U;
    constexpr std::uint32_t kReplacement   = 0xFFFDU;  ///< for a lone UTF-16 surrogate
    constexpr std::uint32_t kHighSurrogate = 0xD800U;
    constexpr std::uint32_t kLowSurrogate  = 0xDC00U;
    constexpr std::uint32_t kSurrogateEnd  = 0xE000U;

    bool is_digit(char c)
    {
        return c >= '0' && c <= '9';
    }

    bool is_space(char c)
    {
        return c == ' ' || c == '\t' || c == '\n' || c == '\r';
    }

    /// The value of a hexadecimal digit; -1 for another character.
    int hex_value(char c)
    {
        if (c >= '0' && c <= '9')
            return c - '0';
        if (c >= 'a' && c <= 'f')
            return c - 'a' + 10;
        if (c >= 'A' && c <= 'F')
            return c - 'A' + 10;
        return -1;
    }

    /// Four hexadecimal digits (checked when the string was scanned).
    std::uint32_t hex4(const char* text)
    {
        std::uint32_t value = 0;
        for (std::size_t index = 0; index < 4; ++index)
            value = (value << 4U) | static_cast<std::uint32_t>(hex_value(text[index]));
        return value;
    }

    std::size_t utf8(std::uint32_t code, char (&out)[4])
    {
        if (code < 0x80U)
        {
            out[0] = static_cast<char>(code);
            return 1;
        }
        if (code < 0x800U)
        {
            out[0] = static_cast<char>(0xC0U | (code >> 6U));
            out[1] = static_cast<char>(0x80U | (code & 0x3FU));
            return 2;
        }
        if (code < 0x10000U)
        {
            out[0] = static_cast<char>(0xE0U | (code >> 12U));
            out[1] = static_cast<char>(0x80U | ((code >> 6U) & 0x3FU));
            out[2] = static_cast<char>(0x80U | (code & 0x3FU));
            return 3;
        }
        out[0] = static_cast<char>(0xF0U | (code >> 18U));
        out[1] = static_cast<char>(0x80U | ((code >> 12U) & 0x3FU));
        out[2] = static_cast<char>(0x80U | ((code >> 6U) & 0x3FU));
        out[3] = static_cast<char>(0x80U | (code & 0x3FU));
        return 4;
    }

    /// Bytes of the UTF-8 character that starts with lead (1 for a byte that
    /// starts none: it is passed on as it is).
    std::size_t utf8_length(char lead)
    {
        const auto byte = static_cast<std::uint8_t>(lead);
        if (byte >= 0xF0U && byte < 0xF8U)
            return 4;
        if (byte >= 0xE0U)
            return byte < 0xF0U ? 3 : 1;
        if (byte >= 0xC0U)
            return 2;
        return 1;
    }

    /// One character of a scanned string's content at text[pos], before end,
    /// decoded into out: an escape, or a UTF-8 character as it is. Moves pos
    /// past it; returns the bytes written.
    std::size_t decode_one(const char* text, std::size_t& pos, std::size_t end, char (&out)[4])
    {
        if (text[pos] != '\\')
        {
            std::size_t length = utf8_length(text[pos]);
            if (length > end - pos)
                length = end - pos;
            for (std::size_t index = 0; index < length; ++index)
                out[index] = text[pos + index];
            pos += length;
            return length;
        }
        const char escape = text[pos + 1];
        pos += 2;
        switch (escape)
        {
            case 'b':
                out[0] = '\b';
                return 1;
            case 'f':
                out[0] = '\f';
                return 1;
            case 'n':
                out[0] = '\n';
                return 1;
            case 'r':
                out[0] = '\r';
                return 1;
            case 't':
                out[0] = '\t';
                return 1;
            case 'u':
                break;
            default:  // ", \ and /
                out[0] = escape;
                return 1;
        }
        std::uint32_t code = hex4(text + pos);
        pos += 4;
        if (code >= kHighSurrogate && code < kLowSurrogate)
        {
            // A pair: the low half must follow as the next escape.
            if (end - pos >= 6 && text[pos] == '\\' && text[pos + 1] == 'u')
            {
                const std::uint32_t low = hex4(text + pos + 2);
                if (low >= kLowSurrogate && low < kSurrogateEnd)
                {
                    pos += 6;
                    return utf8(0x10000U + ((code - kHighSurrogate) << 10U) + (low - kLowSurrogate), out);
                }
            }
            code = kReplacement;
        }
        else if (code >= kLowSurrogate && code < kSurrogateEnd)
            code = kReplacement;
        return utf8(code, out);
    }

}  // namespace

JsonReader::JsonReader(const char* text, std::size_t size) : text_(text), size_(text != nullptr ? size : 0)
{
    if (size_ >= 3 && static_cast<std::uint8_t>(text_[0]) == 0xEFU && static_cast<std::uint8_t>(text_[1]) == 0xBBU
        && static_cast<std::uint8_t>(text_[2]) == 0xBFU)
        pos_ = 3;
}

JsonToken JsonReader::next()
{
    if (token_ == JsonToken::error || token_ == JsonToken::end)
        return token_;
    skip_space_();
    start_ = pos_;
    switch (expect_)
    {
        case Expect::nothing:
            if (pos_ < size_)
                return fail_("text after the document", pos_);
            token_ = JsonToken::end;
            return token_;
        case Expect::comma_or_end:
        {
            if (pos_ >= size_)
                return fail_("the document ends too early", pos_);
            const bool object = in_object_();
            const char c      = text_[pos_];
            if (c == ',')
            {
                ++pos_;
                skip_space_();
                start_ = pos_;
                return object ? read_key_() : read_value_();
            }
            if (c == (object ? '}' : ']'))
            {
                ++pos_;
                return close_(object);
            }
            return fail_(object ? "expected , or }" : "expected , or ]", pos_);
        }
        case Expect::key_or_end:
            if (pos_ < size_ && text_[pos_] == '}')
            {
                ++pos_;
                return close_(true);
            }
            return read_key_();
        case Expect::key:
            return read_key_();
        case Expect::value_or_end:
            if (pos_ < size_ && text_[pos_] == ']')
            {
                ++pos_;
                return close_(false);
            }
            return read_value_();
        case Expect::value:
        default:
            return read_value_();
    }
}

Status JsonReader::text(char* out, std::size_t capacity, std::size_t* length) const
{
    if (token_ != JsonToken::key && token_ != JsonToken::string)
    {
        if (length != nullptr)
            *length = 0;
        if (out != nullptr && capacity != 0)
            out[0] = '\0';
        return Status::invalid_argument;
    }
    const std::size_t end     = span_ + length_;
    std::size_t       pos     = span_;
    std::size_t       written = 0;
    std::size_t       total   = 0;
    bool              fits    = out != nullptr && capacity != 0;
    while (pos < end)
    {
        char              character[4];
        const std::size_t bytes = decode_one(text_, pos, end, character);
        total += bytes;
        if (fits && written + bytes < capacity)
        {
            for (std::size_t index = 0; index < bytes; ++index)
                out[written + index] = character[index];
            written += bytes;
        }
        else
            fits = false;
    }
    if (out != nullptr && capacity != 0)
        out[written] = '\0';
    if (length != nullptr)
        *length = total;
    return total == written && out != nullptr && capacity != 0 ? Status::ok : Status::no_memory;
}

bool JsonReader::is(const char* expected) const
{
    if ((token_ != JsonToken::key && token_ != JsonToken::string) || expected == nullptr)
        return false;
    const std::size_t wanted = std::strlen(expected);
    if (!escaped_)
        return wanted == length_ && std::memcmp(text_ + span_, expected, wanted) == 0;
    const std::size_t end = span_ + length_;
    std::size_t       pos = span_;
    std::size_t       at  = 0;
    while (pos < end)
    {
        char              character[4];
        const std::size_t bytes = decode_one(text_, pos, end, character);
        if (at + bytes > wanted || std::memcmp(expected + at, character, bytes) != 0)
            return false;
        at += bytes;
    }
    return at == wanted;
}

Status JsonReader::integer(std::int32_t& value) const
{
    return scale_(value, 0, true);
}

Status JsonReader::fixed(std::int32_t& value, std::uint8_t decimals) const
{
    return scale_(value, decimals, false);
}

Status JsonReader::skip()
{
    if (token_ == JsonToken::key)
    {
        if (next() == JsonToken::error)
            return status_;
    }
    if (token_ != JsonToken::object_begin && token_ != JsonToken::array_begin)
        return status_;
    // Every round reads at least one character or stops: the loop ends with the text.
    const std::size_t outside = depth_ - 1;
    for (;;)
    {
        const JsonToken token = next();
        if (token == JsonToken::error)
            return status_;
        if ((token == JsonToken::object_end || token == JsonToken::array_end) && depth_ == outside)
            return Status::ok;
    }
}

std::size_t JsonReader::line() const
{
    std::size_t lines = 1;
    for (std::size_t index = 0; index < start_ && index < size_; ++index)
        lines += text_[index] == '\n' ? 1U : 0U;
    return lines;
}

JsonToken JsonReader::fail_(const char* reason, std::size_t at)
{
    status_ = Status::error;
    error_  = reason;
    start_  = at;
    token_  = JsonToken::error;
    return token_;
}

void JsonReader::skip_space_()
{
    while (pos_ < size_ && is_space(text_[pos_]))
        ++pos_;
}

JsonToken JsonReader::read_value_()
{
    if (pos_ >= size_)
        return fail_("the document ends too early", pos_);
    const char c = text_[pos_];
    if (c == '{' || c == '[')
        return open_(c == '{');
    if (c == '"')
    {
        if (!scan_string_())
            return token_;
        token_ = JsonToken::string;
    }
    else if (c == '-' || is_digit(c))
    {
        if (!scan_number_())
            return token_;
        token_ = JsonToken::number;
    }
    else if (c == 't' || c == 'f')
    {
        if (!scan_word_(c == 't' ? "true" : "false"))
            return token_;
        boolean_ = c == 't';
        token_   = JsonToken::boolean;
    }
    else if (c == 'n')
    {
        if (!scan_word_("null"))
            return token_;
        token_ = JsonToken::null;
    }
    else
        return fail_("expected a value", pos_);
    after_value_();
    return token_;
}

JsonToken JsonReader::read_key_()
{
    if (pos_ >= size_ || text_[pos_] != '"')
        return fail_("expected a key", pos_);
    if (!scan_string_())
        return token_;
    const std::size_t key = start_;
    skip_space_();
    if (pos_ >= size_ || text_[pos_] != ':')
        return fail_("expected :", pos_);
    ++pos_;
    start_  = key;
    expect_ = Expect::value;
    token_  = JsonToken::key;
    return token_;
}

JsonToken JsonReader::open_(bool object)
{
    if (depth_ >= kMaxDepth)
        return fail_("nested too deep", pos_);
    const std::uint32_t bit = 1U << depth_;
    objects_                = object ? objects_ | bit : objects_ & ~bit;
    ++depth_;
    ++pos_;
    expect_ = object ? Expect::key_or_end : Expect::value_or_end;
    token_  = object ? JsonToken::object_begin : JsonToken::array_begin;
    return token_;
}

JsonToken JsonReader::close_(bool object)
{
    --depth_;
    after_value_();
    token_ = object ? JsonToken::object_end : JsonToken::array_end;
    return token_;
}

bool JsonReader::scan_string_()
{
    start_   = pos_;
    escaped_ = false;
    ++pos_;
    span_ = pos_;
    while (pos_ < size_)
    {
        const char c = text_[pos_];
        if (c == '"')
        {
            length_ = pos_ - span_;
            ++pos_;
            return true;
        }
        if (static_cast<std::uint8_t>(c) < 0x20U)
        {
            (void)fail_("control character in a string", pos_);
            return false;
        }
        if (c != '\\')
        {
            ++pos_;
            continue;
        }
        escaped_ = true;
        if (pos_ + 1 >= size_)
            break;
        const char escape = text_[pos_ + 1];
        if (escape == 'u')
        {
            bool hex = pos_ + 6 <= size_;
            for (std::size_t index = 2; hex && index < 6; ++index)
                hex = hex_value(text_[pos_ + index]) >= 0;
            if (!hex)
            {
                (void)fail_("bad \\u escape", pos_);
                return false;
            }
            pos_ += 6;
        }
        else if (std::strchr("\"\\/bfnrt", escape) != nullptr && escape != '\0')
            pos_ += 2;
        else
        {
            (void)fail_("bad escape in a string", pos_);
            return false;
        }
    }
    (void)fail_("the string does not end", start_);
    return false;
}

bool JsonReader::scan_number_()
{
    const std::size_t start = pos_;
    std::size_t       pos   = pos_;
    if (text_[pos] == '-')
        ++pos;
    bool good = pos < size_ && is_digit(text_[pos]);
    if (good)
    {
        if (text_[pos] == '0')
            ++pos;
        else
            while (pos < size_ && is_digit(text_[pos]))
                ++pos;
    }
    if (good && pos < size_ && text_[pos] == '.')
    {
        ++pos;
        good = pos < size_ && is_digit(text_[pos]);
        while (pos < size_ && is_digit(text_[pos]))
            ++pos;
    }
    if (good && pos < size_ && (text_[pos] == 'e' || text_[pos] == 'E'))
    {
        ++pos;
        if (pos < size_ && (text_[pos] == '+' || text_[pos] == '-'))
            ++pos;
        good = pos < size_ && is_digit(text_[pos]);
        while (pos < size_ && is_digit(text_[pos]))
            ++pos;
    }
    if (!good)
    {
        (void)fail_("bad number", start);
        return false;
    }
    span_   = start;
    length_ = pos - start;
    pos_    = pos;
    return true;
}

bool JsonReader::scan_word_(const char* word)
{
    const std::size_t length = std::strlen(word);
    if (size_ - pos_ < length || std::memcmp(text_ + pos_, word, length) != 0)
    {
        (void)fail_("expected a value", pos_);
        return false;
    }
    pos_ += length;
    return true;
}

void JsonReader::after_value_()
{
    expect_ = depth_ == 0 ? Expect::nothing : Expect::comma_or_end;
}

bool JsonReader::in_object_() const
{
    return depth_ != 0 && ((objects_ >> (depth_ - 1)) & 1U) != 0U;
}

Status JsonReader::scale_(std::int32_t& value, std::uint8_t decimals, bool exact) const
{
    if (token_ != JsonToken::number)
        return Status::invalid_argument;
    const char*       p        = text_ + span_;
    const char* const end      = p + length_;
    const bool        negative = *p == '-';
    if (negative)
        ++p;
    // The number as mantissa * 10^exponent, with at most kMaxDigits digits kept.
    std::uint64_t mantissa = 0;
    std::int32_t  exponent = 0;
    std::size_t   digits   = 0;
    bool          dropped  = false;  ///< a digit that is not 0 did not fit
    bool          fraction = false;
    for (; p < end && (is_digit(*p) || *p == '.'); ++p)
    {
        if (*p == '.')
        {
            fraction = true;
            continue;
        }
        const auto digit = static_cast<std::uint64_t>(*p - '0');
        if (mantissa == 0 && digit == 0)
        {
            exponent -= fraction ? 1 : 0;
            continue;
        }
        if (digits < kMaxDigits)
        {
            mantissa = mantissa * 10U + digit;
            ++digits;
            exponent -= fraction ? 1 : 0;
        }
        else
        {
            exponent += fraction ? 0 : 1;
            dropped = dropped || digit != 0;
        }
    }
    if (p < end)  // e or E
    {
        ++p;
        const bool below = *p == '-';
        if (*p == '+' || *p == '-')
            ++p;
        std::int32_t power = 0;
        for (; p < end; ++p)
            if (power < kMaxExponent)
                power = power * 10 + (*p - '0');
        exponent += below ? -power : power;
    }
    if (mantissa == 0)
    {
        value = 0;
        return Status::ok;
    }
    const std::uint64_t limit = negative ? kInt32Limit + 1U : kInt32Limit;
    const std::int32_t  shift = exponent + decimals;
    if (shift >= 0)
    {
        if (exact && dropped)
            return Status::not_supported;
        for (std::int32_t step = 0; step < shift; ++step)
        {
            if (mantissa > limit / 10U)
                return Status::not_supported;
            mantissa *= 10U;
        }
    }
    else
    {
        const std::int32_t down = -shift;
        if (down > 19)  // 10^20 does not fit: the mantissa (below 10^18) rounds to 0
        {
            if (exact)
                return Status::not_supported;
            value = 0;
            return Status::ok;
        }
        std::uint64_t divisor = 1;
        for (std::int32_t step = 0; step < down; ++step)
            divisor *= 10U;
        const std::uint64_t rest = mantissa % divisor;
        mantissa /= divisor;
        if (exact && (rest != 0 || dropped))
            return Status::not_supported;
        if (rest >= divisor - rest)
            ++mantissa;
    }
    if (mantissa > limit)
        return Status::not_supported;
    value = negative ? static_cast<std::int32_t>(-static_cast<std::int64_t>(mantissa)) :
                       static_cast<std::int32_t>(mantissa);
    return Status::ok;
}

}  // namespace brick::core::format
