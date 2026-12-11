#pragma once

#include <cstddef>
#include <cstdint>

#include "brick/Status.h"

namespace brick::core::format
{

/// What JsonReader::next() found.
enum class JsonToken : std::uint8_t
{
    none,          ///< nothing read yet
    object_begin,  ///< {
    object_end,    ///< }
    array_begin,   ///< [
    array_end,     ///< ]
    key,           ///< a member's name (text(), is()); its value is the next token
    string,        ///< text(), is()
    number,        ///< integer(), fixed()
    boolean,       ///< boolean()
    null,
    end,    ///< the document is whole and only white space follows it
    error,  ///< see status(), error() and offset(); next() returns it again
};

/// Reads JSON text (RFC 8259) token by token, in the order of the document:
/// the caller walks it with next() and takes what it needs, skip() passes a
/// value it does not know. Nothing is allocated and nothing is copied: a
/// string stays in the text until text() decodes it into the caller's
/// buffer. Nesting is followed with a stack of bits, not by recursion, up to
/// kMaxDepth objects and arrays. The grammar is checked as the text is read:
/// a document that is not JSON ends in JsonToken::error, with the reason and
/// where it was found. Numbers are read as integers or in fixed point (no
/// floating point). Keys may repeat; that is for the caller to judge.
class JsonReader final
{
public:
    static constexpr std::size_t kMaxDepth = 32;

    /// text need not end with a NUL; a UTF-8 byte order mark is skipped.
    JsonReader(const char* text, std::size_t size);

    /// The next token.
    JsonToken next();
    JsonToken token() const { return token_; }
    /// Objects and arrays open around the current token (its own included
    /// when it begins one).
    std::size_t depth() const { return depth_; }

    /// The current key or string, decoded (escapes, \uXXXX as UTF-8), into
    /// out with a NUL. Status::no_memory when it does not fit: out then holds
    /// as much as fits, cut between characters. length: the whole decoded
    /// length, also when it did not fit. Status::invalid_argument for another
    /// token.
    Status text(char* out, std::size_t capacity, std::size_t* length = nullptr) const;
    /// The current key or string, decoded, is expected (false for other tokens).
    bool is(const char* expected) const;
    /// The current number as a whole number. Status::not_supported when it
    /// has a fraction (2.5; 2.0 and 2e3 are whole) or does not fit;
    /// Status::invalid_argument for another token.
    Status integer(std::int32_t& value) const;
    /// The current number times 10^decimals, rounded half away from zero:
    /// 21.45 with 1 decimal is 215. Status::not_supported when it does not
    /// fit; Status::invalid_argument for another token.
    Status fixed(std::int32_t& value, std::uint8_t decimals) const;
    /// The current boolean.
    bool boolean() const { return boolean_; }

    /// Passes the value the current token starts: after object_begin or
    /// array_begin, up to its end (the current token is then that end); after
    /// a key, its value whole. Other tokens are a whole value already.
    /// Status::error when the document breaks on the way.
    Status skip();

    /// ok, or why reading stopped (Status::error: the text is not JSON or is
    /// nested more than kMaxDepth deep).
    Status status() const { return status_; }
    /// Why reading stopped, in a few words; "" while all is well.
    const char* error() const { return error_; }
    /// Where the current token starts, or where the error was found (bytes
    /// from the start of the text).
    std::size_t offset() const { return start_; }
    /// The line of offset(), counted from 1.
    std::size_t line() const;

private:
    /// What may come next.
    enum class Expect : std::uint8_t
    {
        value,         ///< at the top, after a colon or after a comma in an array
        value_or_end,  ///< right after [
        key_or_end,    ///< right after {
        key,           ///< after a comma in an object
        comma_or_end,  ///< after a value inside an object or an array
        nothing,       ///< after the top value
    };

    JsonToken fail_(const char* reason, std::size_t at);
    void      skip_space_();
    JsonToken read_value_();
    JsonToken read_key_();
    JsonToken open_(bool object);
    JsonToken close_(bool object);
    /// Scans a string from the opening quote at pos_; false (after fail_()) on an error.
    bool scan_string_();
    bool scan_number_();
    bool scan_word_(const char* word);
    /// After a value: the comma or end of the container, or the end of the document.
    void after_value_();
    bool in_object_() const;
    /// The current number times 10^decimals; exact: Status::not_supported
    /// when that leaves a fraction.
    Status scale_(std::int32_t& value, std::uint8_t decimals, bool exact) const;

    const char*   text_;
    std::size_t   size_;
    std::size_t   pos_     = 0;
    std::size_t   start_   = 0;  ///< of the current token
    std::size_t   span_    = 0;  ///< a string's content (without quotes) or a number's characters
    std::size_t   length_  = 0;
    std::uint32_t objects_ = 0;  ///< bit n set: level n + 1 is an object
    std::size_t   depth_   = 0;
    Status        status_  = Status::ok;
    const char*   error_   = "";
    JsonToken     token_   = JsonToken::none;
    Expect        expect_  = Expect::value;
    bool          escaped_ = false;  ///< the string has escapes
    bool          boolean_ = false;
};

}  // namespace brick::core::format
