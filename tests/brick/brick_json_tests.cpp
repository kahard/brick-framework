#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

#include "brick/core/format/JsonReader.h"

namespace
{

using brick::Status;
using brick::core::format::JsonReader;
using brick::core::format::JsonToken;

JsonReader reader_of(const char* text)
{
    return JsonReader(text, std::strlen(text));
}

/// Reads to the end or the first error; the last token.
JsonToken read_all(JsonReader& reader)
{
    JsonToken token = JsonToken::none;
    for (int rounds = 0; rounds < 10000; ++rounds)
    {
        token = reader.next();
        if (token == JsonToken::end || token == JsonToken::error)
            return token;
    }
    return token;
}

std::string text_of(const JsonReader& reader)
{
    char buffer[128];
    assert(reader.text(buffer, sizeof(buffer)) == Status::ok);
    return buffer;
}

void test_document_walk()
{
    JsonReader reader = reader_of(" {\"name\": \"Dom\", \"cols\": 4, \"on\": true, \"off\": false, \"none\": null,\n"
                                  "  \"tiles\": [ {\"x\": 1}, [], {} ] } ");
    assert(reader.token() == JsonToken::none);
    assert(reader.next() == JsonToken::object_begin && reader.depth() == 1);
    assert(reader.next() == JsonToken::key && reader.is("name") && !reader.is("nam") && !reader.is("names"));
    assert(reader.next() == JsonToken::string && text_of(reader) == "Dom");
    assert(reader.next() == JsonToken::key && reader.is("cols"));
    std::int32_t value = 0;
    assert(reader.next() == JsonToken::number && reader.integer(value) == Status::ok && value == 4);
    assert(reader.next() == JsonToken::key && reader.next() == JsonToken::boolean && reader.boolean());
    assert(reader.next() == JsonToken::key && reader.next() == JsonToken::boolean && !reader.boolean());
    assert(reader.next() == JsonToken::key && reader.next() == JsonToken::null);
    assert(reader.next() == JsonToken::key && reader.is("tiles"));
    assert(reader.next() == JsonToken::array_begin && reader.depth() == 2);
    assert(reader.next() == JsonToken::object_begin && reader.depth() == 3);
    assert(reader.next() == JsonToken::key && reader.is("x"));
    assert(reader.next() == JsonToken::number && reader.integer(value) == Status::ok && value == 1);
    assert(reader.next() == JsonToken::object_end && reader.depth() == 2);
    assert(reader.next() == JsonToken::array_begin && reader.next() == JsonToken::array_end);
    assert(reader.next() == JsonToken::object_begin && reader.next() == JsonToken::object_end);
    assert(reader.next() == JsonToken::array_end && reader.depth() == 1);
    assert(reader.next() == JsonToken::object_end && reader.depth() == 0);
    assert(reader.next() == JsonToken::end && reader.status() == Status::ok);
    assert(reader.next() == JsonToken::end);  // and stays there

    // A value alone is a document too.
    JsonReader number = reader_of("  -12 ");
    assert(number.next() == JsonToken::number && number.integer(value) == Status::ok && value == -12);
    assert(number.next() == JsonToken::end);
    JsonReader word = reader_of("null");
    assert(word.next() == JsonToken::null && word.next() == JsonToken::end);
}

void test_strings()
{
    JsonReader reader =
        reader_of(R"(["a\"b\\c\/d\b\f\n\r\t", "\u0041\u00f3\u20ac", "\ud83d\ude00", "\ud83d!", "\ude00",)"
                  "\"\xC5\xBC\xC3\xB3\xC5\x82w\", \"\"]");
    assert(reader.next() == JsonToken::array_begin);
    assert(reader.next() == JsonToken::string && text_of(reader) == "a\"b\\c/d\b\f\n\r\t");
    assert(reader.is("a\"b\\c/d\b\f\n\r\t") && !reader.is("a\"b"));
    assert(reader.next() == JsonToken::string && text_of(reader) == "A\xC3\xB3\xE2\x82\xAC");      // Aó€
    assert(reader.next() == JsonToken::string && text_of(reader) == "\xF0\x9F\x98\x80");           // a pair
    assert(reader.next() == JsonToken::string && text_of(reader) == "\xEF\xBF\xBD!");              // lone high half
    assert(reader.next() == JsonToken::string && text_of(reader) == "\xEF\xBF\xBD");               // lone low half
    assert(reader.next() == JsonToken::string && text_of(reader) == "\xC5\xBC\xC3\xB3\xC5\x82w");  // żółw as it is
    assert(reader.is("\xC5\xBC\xC3\xB3\xC5\x82w"));

    // Too small a buffer: cut between characters, the whole length still told.
    char        small[5];
    std::size_t length = 0;
    assert(reader.text(small, sizeof(small), &length) == Status::no_memory && length == 7);
    assert(std::strcmp(small, "\xC5\xBC\xC3\xB3") == 0);  // żó, not half of ł
    char tiny[1];
    assert(reader.text(tiny, sizeof(tiny), &length) == Status::no_memory && tiny[0] == '\0');

    assert(reader.next() == JsonToken::string && text_of(reader).empty() && reader.is(""));
    assert(reader.next() == JsonToken::array_end && reader.next() == JsonToken::end);
    assert(reader.text(small, sizeof(small)) == Status::invalid_argument && small[0] == '\0');
    assert(!reader.is(""));
}

void test_numbers()
{
    JsonReader reader = reader_of("[0, -7, 2147483647, -2147483648, 2147483648, -2147483649, 2.0, 2e3, 1.5E1, 2.5, "
                                  "21.45, -21.45, 0.05, 1e-30, 12345678901234567890, 1.0000000000000000001, 7e+0]");
    assert(reader.next() == JsonToken::array_begin);
    std::int32_t value = 0;
    const auto   whole = [&](std::int32_t expected)
    {
        assert(reader.next() == JsonToken::number);
        return reader.integer(value) == Status::ok && value == expected;
    };
    assert(whole(0));
    assert(whole(-7));
    assert(whole(2147483647));
    assert(whole(-2147483647 - 1));
    assert(reader.next() == JsonToken::number && reader.integer(value) == Status::not_supported);
    assert(reader.next() == JsonToken::number && reader.integer(value) == Status::not_supported);
    assert(whole(2));
    assert(whole(2000));
    assert(whole(15));
    assert(reader.next() == JsonToken::number && reader.integer(value) == Status::not_supported);  // 2.5
    assert(reader.fixed(value, 0) == Status::ok && value == 3);                                    // half away from 0
    assert(reader.fixed(value, 1) == Status::ok && value == 25);
    assert(reader.next() == JsonToken::number && reader.fixed(value, 1) == Status::ok && value == 215);  // 21.45
    assert(reader.fixed(value, 2) == Status::ok && value == 2145);
    assert(reader.fixed(value, 3) == Status::ok && value == 21450);
    assert(reader.next() == JsonToken::number && reader.fixed(value, 1) == Status::ok && value == -215);
    assert(reader.next() == JsonToken::number && reader.fixed(value, 2) == Status::ok && value == 5);  // 0.05
    assert(reader.fixed(value, 1) == Status::ok && value == 1);                                        // 0.5 up
    assert(reader.integer(value) == Status::not_supported);
    assert(reader.next() == JsonToken::number && reader.fixed(value, 3) == Status::ok && value == 0);  // 1e-30
    assert(reader.integer(value) == Status::not_supported);
    assert(reader.next() == JsonToken::number && reader.integer(value) == Status::not_supported);  // too large
    assert(reader.next() == JsonToken::number && reader.integer(value) == Status::not_supported);  // a fraction
    assert(reader.fixed(value, 0) == Status::ok && value == 1);
    assert(whole(7));
    assert(reader.next() == JsonToken::array_end);
    assert(reader.integer(value) == Status::invalid_argument && reader.fixed(value, 1) == Status::invalid_argument);
}

void test_skip()
{
    JsonReader reader = reader_of(R"({"skip": {"a": [1, {"b": [[]]}], "c": "}"}, "scalar": 5, "list": [1, [2], {}],)"
                                  R"( "keep": "yes"})");
    assert(reader.next() == JsonToken::object_begin);
    assert(reader.next() == JsonToken::key && reader.is("skip"));
    assert(reader.skip() == Status::ok && reader.token() == JsonToken::object_end && reader.depth() == 1);
    assert(reader.next() == JsonToken::key && reader.is("scalar"));
    assert(reader.skip() == Status::ok && reader.token() == JsonToken::number);
    assert(reader.next() == JsonToken::key && reader.is("list"));
    assert(reader.next() == JsonToken::array_begin);
    assert(reader.skip() == Status::ok && reader.token() == JsonToken::array_end && reader.depth() == 1);
    assert(reader.next() == JsonToken::key && reader.is("keep"));
    assert(reader.next() == JsonToken::string && reader.skip() == Status::ok && text_of(reader) == "yes");
    assert(reader.next() == JsonToken::object_end && reader.next() == JsonToken::end);

    JsonReader broken = reader_of(R"({"skip": [1, 2 3]})");
    assert(broken.next() == JsonToken::object_begin && broken.next() == JsonToken::key);
    assert(broken.skip() == Status::error && broken.token() == JsonToken::error);
}

struct Bad
{
    const char* text;
    std::size_t offset;
    const char* error;
};

void test_errors()
{
    const Bad cases[] = {
        { "", 0, "the document ends too early" },
        { "   ", 3, "the document ends too early" },
        { "[1, 2,]", 6, "expected a value" },
        { "{\"a\": 1,}", 8, "expected a key" },
        { "{\"a\" 1}", 5, "expected :" },
        { "{a: 1}", 1, "expected a key" },
        { "[1 2]", 3, "expected , or ]" },
        { "{\"a\": 1 \"b\": 2}", 8, "expected , or }" },
        { "[1}", 2, "expected , or ]" },
        { "\"abc", 0, "the string does not end" },
        { "\"a\tb\"", 2, "control character in a string" },
        { "\"a\\x\"", 2, "bad escape in a string" },
        { "\"\\u12g4\"", 1, "bad \\u escape" },
        { "\"\\u12\"", 1, "bad \\u escape" },
        { "-", 0, "bad number" },
        { "1.", 0, "bad number" },
        { "1e", 0, "bad number" },
        { ".5", 0, "expected a value" },
        { "01", 1, "text after the document" },
        { "tru", 0, "expected a value" },
        { "true false", 5, "text after the document" },
        { "{} {}", 3, "text after the document" },
        { "[", 1, "the document ends too early" },
        { "{\"a\": [1, 2}", 11, "expected , or ]" },
    };
    for (const Bad& bad : cases)
    {
        JsonReader reader = reader_of(bad.text);
        if (read_all(reader) != JsonToken::error || reader.status() != Status::error || reader.offset() != bad.offset
            || std::strcmp(reader.error(), bad.error) != 0)
        {
            std::printf("case '%s': offset %u, '%s'\n", bad.text, static_cast<unsigned>(reader.offset()),
                        reader.error());
            assert(false);
        }
        assert(reader.next() == JsonToken::error);  // and stays there
    }

    // Where: the line of the error, counted from 1.
    JsonReader lines = reader_of("{\n  \"a\": 1,\n  \"b\": [1,, 2]\n}");
    assert(read_all(lines) == JsonToken::error && lines.line() == 3 && lines.offset() == 22);

    // Nesting: kMaxDepth levels are fine, one more is not.
    std::string deep(JsonReader::kMaxDepth, '[');
    deep += std::string(JsonReader::kMaxDepth, ']');
    JsonReader fine(deep.data(), deep.size());
    assert(read_all(fine) == JsonToken::end);
    std::string deeper(JsonReader::kMaxDepth + 1, '[');
    deeper += std::string(JsonReader::kMaxDepth + 1, ']');
    JsonReader too_deep(deeper.data(), deeper.size());
    assert(read_all(too_deep) == JsonToken::error && std::strcmp(too_deep.error(), "nested too deep") == 0);
    assert(too_deep.offset() == JsonReader::kMaxDepth);
}

void test_text_edges()
{
    // A byte order mark is skipped; the text need not end with a NUL.
    const char with_mark[] = "\xEF\xBB\xBF{\"k\": 1}garbage";
    JsonReader reader(with_mark, std::strlen(with_mark) - 7);
    assert(reader.next() == JsonToken::object_begin && reader.offset() == 3);
    assert(read_all(reader) == JsonToken::end);

    JsonReader nothing(nullptr, 5);
    assert(nothing.next() == JsonToken::error);
}

}  // namespace

int main()
{
    test_document_walk();
    test_strings();
    test_numbers();
    test_skip();
    test_errors();
    test_text_edges();
    std::puts("brick_json_tests: all passed");
    return 0;
}
