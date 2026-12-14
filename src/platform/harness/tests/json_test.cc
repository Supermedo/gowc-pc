// SuperMedo God of War Collection PC - PC development feature (no PS3 counterpart): native C++20 unit tests
// for the agent harness JSON parser/writer, Args/Reply, and hex helpers.
//
// Build & run on Linux:
//   g++ -std=c++20 -Wall -Wextra -Isrc src/platform/harness/json.cpp src/platform/harness/tests/json_test.cc -o /tmp/json_test && /tmp/json_test
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <string>
#include <vector>

#include "platform/harness/harness.h"
#include "platform/harness/json.h"

namespace {

int g_failed = 0;

#define CHECK(cond)                                                                              \
    do {                                                                                         \
        if (!(cond)) {                                                                           \
            std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                 \
            ++g_failed;                                                                          \
        }                                                                                        \
    } while (0)

using namespace gowc::harness;

void test_parse_primitives() {
    JsonValue v;
    std::string err;

    CHECK(json_parse("null", v, err) && v.is_null());
    CHECK(json_parse("  true \r\n", v, err) && v.is_bool() && v.b);
    CHECK(json_parse("\tfalse", v, err) && v.is_bool() && !v.b);

    CHECK(json_parse("0", v, err) && v.is_int() && v.i == 0);
    CHECK(json_parse("-42", v, err) && v.is_int() && v.i == -42);
    CHECK(json_parse("9223372036854775807", v, err) && v.is_int() && v.i == INT64_MAX);
    CHECK(json_parse("-9223372036854775808", v, err) && v.is_int() && v.i == INT64_MIN);
    CHECK(json_parse("18446744073709551615", v, err) && v.is_uint() && v.u == UINT64_MAX);

    CHECK(json_parse("1.5", v, err) && v.is_double() && v.d == 1.5);
    CHECK(json_parse("-2.5e2", v, err) && v.is_double() && v.d == -250.0);
    CHECK(json_parse("1E-3", v, err) && v.is_double() && std::fabs(v.d - 0.001) < 1e-12);
}

void test_parse_strings() {
    JsonValue v;
    std::string err;

    CHECK(json_parse("\"hello\"", v, err) && v.is_string() && v.s == "hello");
    CHECK(json_parse("\"a\\\"b\\\\c\\/d\\be\\ff\\ng\\rh\\ti\"", v, err));
    CHECK(v.s == std::string("a\"b\\c/d\be\ff\ng\rh\ti"));

    // \uXXXX ASCII, 2-byte, 3-byte, and UTF-16 surrogate pair -> 4-byte UTF-8.
    CHECK(json_parse("\"\\u0041\\u00e9\\u2603\\uD83D\\uDE00\"", v, err));
    CHECK(v.s == std::string("A\xC3\xA9\xE2\x98\x83\xF0\x9F\x98\x80"));

    // Lone high/low surrogate safely turns into U+FFFD.
    CHECK(json_parse("\"\\uD800\"", v, err) && v.s == std::string("\xEF\xBF\xBD"));
    CHECK(json_parse("\"\\uDC00\"", v, err) && v.s == std::string("\xEF\xBF\xBD"));
}

void test_parse_containers_and_errors() {
    JsonValue v;
    std::string err;

    CHECK(json_parse("{\"a\":1,\"b\":[true,null,\"x\"],\"a\":2}", v, err));
    CHECK(v.is_object());
    CHECK(v.find("a") && v.find("a")->i == 2);  // duplicate key: last wins
    CHECK(v.find("b") && v.find("b")->is_array() && v.find("b")->arr.size() == 3);

    const char* bad_cases[] = {
        "",
        "   ",
        "{",
        "}",
        "[1,]",
        "{\"a\":1,}",
        "{\"a\" 1}",
        "{1:2}",
        "01",
        "-01",
        "1.",
        ".5",
        "1e",
        "1e+",
        "true false",
        "\"unterminated",
        "\"line\nbreak\"",
        "\"\\x41\"",
        "\"\\u12\"",
        "\"\\u123g\"",
        "tru",
        "nul",
    };
    for (const char* bad : bad_cases) {
        CHECK(!json_parse(bad, v, err));
        CHECK(!err.empty());
    }

    // Excessive nesting is rejected instead of overflowing the stack.
    std::string deep(100, '[');
    deep.append(100, ']');
    CHECK(!json_parse(deep, v, err));
}

void test_writer_helpers() {
    CHECK(json_quote("a\"b\\c\n\t\x01") == "\"a\\\"b\\\\c\\n\\t\\u0001\"");
    // Valid UTF-8 is kept verbatim; invalid raw byte is escaped so the wire stays valid UTF-8.
    CHECK(json_quote("\xC3\xA9") == "\"\xC3\xA9\"");
    CHECK(json_quote(std::string(1, '\xFF')) == "\"\\u00ff\"");

    const double nums[] = {1.5, 2.0, -0.0, std::numeric_limits<double>::quiet_NaN(),
                           std::numeric_limits<double>::infinity(),
                           -std::numeric_limits<double>::infinity()};
    CHECK(json_array(nums, 6) == "[1.5,2,0,null,null,null]");

    const std::vector<std::string> strs = {"a", "b\"c"};
    CHECK(json_array(strs) == "[\"a\",\"b\\\"c\"]");
}

void test_args() {
    JsonValue root;
    std::string err;
    const char* req =
        "{\"cmd\":\"test\","
        "\"addr\":\"0x10a4f000\","
        "\"big_addr\":\"0xFFFFFFFFFFFFFFFF\","
        "\"neg\":\"-123\","
        "\"bad_num\":\"12abc\","
        "\"flt\":3.25,"
        "\"flag_t\":true,"
        "\"flag_n\":5,"
        "\"flag_z\":0,"
        "\"nil\":null,"
        "\"s\":\"hello\","
        "\"sl\":[\"x\",\"y\"],"
        "\"nl\":[1,\"0x10\",2.5]}";
    CHECK(json_parse(req, root, err));

    Args::Impl impl{&root};
    Args a(&impl);

    CHECK(a.has("cmd"));
    CHECK(!a.has("missing"));
    CHECK(!a.has("nil"));

    CHECK(a.i64("addr") == 0x10a4f000);
    CHECK(static_cast<uint64_t>(a.i64("big_addr")) == 0xFFFFFFFFFFFFFFFFull);
    CHECK(a.i64("neg") == -123);
    CHECK(a.i64("bad_num", 99) == 99);
    CHECK(a.i64("missing", 7) == 7);

    CHECK(a.f64("flt") == 3.25);
    CHECK(a.f64("addr") == double(0x10a4f000));
    CHECK(a.f64("missing", -1.5) == -1.5);

    CHECK(a.boolean("flag_t", false) == true);
    CHECK(a.boolean("flag_n", false) == true);
    CHECK(a.boolean("flag_z", true) == false);
    CHECK(a.boolean("missing", true) == true);

    CHECK(a.str("s") == "hello");
    CHECK(a.str("missing", "def") == "def");
    CHECK(a.str("flt", "def") == "def");

    const auto sl = a.str_list("sl");
    CHECK(sl.size() == 2 && sl[0] == "x" && sl[1] == "y");
    const auto sl1 = a.str_list("s");
    CHECK(sl1.size() == 1 && sl1[0] == "hello");

    const auto nl = a.num_list("nl");
    CHECK(nl.size() == 3 && nl[0] == 1.0 && nl[1] == 16.0 && nl[2] == 2.5);
    const auto nl1 = a.num_list("flt");
    CHECK(nl1.size() == 1 && nl1[0] == 3.25);
}

void test_reply() {
    Reply::Impl rimpl;
    Reply r(&rimpl);
    r.set_int("n", 42)
     .set_num("x", 1.5)
     .set_num("nan", std::numeric_limits<double>::quiet_NaN())
     .set_bool("ok_flag", true)
     .set_str("msg", "hi\n")
     .set_hex("addr", 0x10a4f000)
     .set_raw("arr", "[1,2]")
     .set_int("n", 99);  // overwrite same key

    CHECK(!r.failed());
    const std::string id = "\"req-1\"";
    const std::string line = rimpl.serialize(&id);

    JsonValue parsed;
    std::string err;
    CHECK(json_parse(line, parsed, err));
    CHECK(parsed.is_object());
    CHECK(parsed.find("id") && parsed.find("id")->s == "req-1");
    CHECK(parsed.find("ok") && parsed.find("ok")->b == true);
    CHECK(parsed.find("n") && parsed.find("n")->i == 99);
    CHECK(parsed.find("nan") && parsed.find("nan")->is_null());
    CHECK(parsed.find("addr") && parsed.find("addr")->s == "0x10a4f000");
    CHECK(parsed.find("arr") && parsed.find("arr")->arr.size() == 2);

    // fail() discards previous fields and emits ok: false.
    r.fail("boom");
    CHECK(r.failed());
    const std::string err_line = rimpl.serialize(nullptr);
    CHECK(err_line == "{\"ok\":false,\"error\":\"boom\"}");
}

void test_hex() {
    std::vector<uint8_t> all(256);
    for (int i = 0; i < 256; ++i) all[size_t(i)] = uint8_t(i);
    const std::string enc = hex_encode(all.data(), all.size());
    CHECK(enc.size() == 512);
    CHECK(enc.substr(0, 6) == "000102");
    CHECK(enc.substr(508, 4) == "feff");

    std::vector<uint8_t> dec;
    std::string err;
    CHECK(hex_decode(enc, dec, err) && dec == all);
    CHECK(hex_decode("DEADBEEF", dec, err) && dec == std::vector<uint8_t>({0xDE, 0xAD, 0xBE, 0xEF}));
    CHECK(hex_decode("", dec, err) && dec.empty());

    CHECK(!hex_decode("abc", dec, err));
    CHECK(!hex_decode("zzzz", dec, err));
}

void test_double_to_int_bounds() {
    auto make_dbl = [](double d) {
        JsonValue v;
        v.kind = JsonValue::Kind::Double;
        v.d = d;
        return v;
    };

    int64_t iv = 0;
    uint64_t uv = 0;

    // Out-of-range doubles must fail rather than invoking UB casts.
    CHECK(!json_to_i64(make_dbl(1e30), iv));
    CHECK(!json_to_u64(make_dbl(1e30), uv));
    CHECK(!json_to_i64(make_dbl(-1e30), iv));
    CHECK(!json_to_u64(make_dbl(-1e30), uv));
    CHECK(!json_to_i64(make_dbl(std::numeric_limits<double>::infinity()), iv));
    CHECK(!json_to_u64(make_dbl(std::numeric_limits<double>::infinity()), uv));
    CHECK(!json_to_i64(make_dbl(std::numeric_limits<double>::quiet_NaN()), iv));
    CHECK(!json_to_u64(make_dbl(std::numeric_limits<double>::quiet_NaN()), uv));

    // Exact signed 64-bit boundaries: [-2^63, 2^63).
    CHECK(json_to_i64(make_dbl(-0x1p63), iv) && iv == INT64_MIN);
    CHECK(!json_to_i64(make_dbl(std::nextafter(-0x1p63, -std::numeric_limits<double>::infinity())), iv));
    CHECK(!json_to_i64(make_dbl(0x1p63), iv));
    const double max_i64_dbl = std::nextafter(0x1p63, 0.0);
    CHECK(json_to_i64(make_dbl(max_i64_dbl), iv) && iv == static_cast<int64_t>(max_i64_dbl));

    // Exact unsigned 64-bit boundaries: [0, 2^64).
    CHECK(json_to_u64(make_dbl(0.0), uv) && uv == 0);
    CHECK(json_to_u64(make_dbl(-0.0), uv) && uv == 0);
    CHECK(!json_to_u64(make_dbl(-1.0), uv));
    CHECK(json_to_u64(make_dbl(0x1p63), uv) && uv == (1ull << 63));
    CHECK(!json_to_u64(make_dbl(0x1p64), uv));
    const double max_u64_dbl = std::nextafter(0x1p64, 0.0);
    CHECK(json_to_u64(make_dbl(max_u64_dbl), uv) && uv == static_cast<uint64_t>(max_u64_dbl));

    // Parsed JSON floats and >uint64 integer literals (which fall back to Double).
    JsonValue parsed;
    std::string err;
    CHECK(json_parse("1e30", parsed, err) && parsed.is_double());
    CHECK(!json_to_i64(parsed, iv) && !json_to_u64(parsed, uv));
    CHECK(json_parse("18446744073709551616", parsed, err) && parsed.is_double());
    CHECK(!json_to_i64(parsed, iv) && !json_to_u64(parsed, uv));
}

void test_strict_arg_helpers() {
    JsonValue root;
    std::string err;
    const char* req =
        "{\"ticks\":\"abc\",\"count\":5,\"ret\":123,\"name\":\"ok\",\"flag\":\"nope\",\"ok_flag\":1,"
        "\"huge\":1e30,\"nil\":null}";
    CHECK(json_parse(req, root, err));
    Args::Impl aimpl{&root};
    Args a(&aimpl);

    {
        Reply::Impl rimpl;
        Reply r(&rimpl);
        int64_t v = 0;
        CHECK(!opt_i64_arg(a, "ticks", 1, v, r) && r.failed() && rimpl.error == "ticks must be a number");
    }
    {
        Reply::Impl rimpl;
        Reply r(&rimpl);
        int64_t v = 0;
        CHECK(!opt_i64_arg(a, "huge", 1, v, r) && r.failed());
    }
    {
        Reply::Impl rimpl;
        Reply r(&rimpl);
        int64_t v = 0;
        CHECK(opt_i64_arg(a, "count", 1, v, r) && !r.failed() && v == 5);
        CHECK(opt_i64_arg(a, "missing", 9, v, r) && !r.failed() && v == 9);
        CHECK(opt_i64_arg(a, "nil", 7, v, r) && !r.failed() && v == 7);
    }
    {
        Reply::Impl rimpl;
        Reply r(&rimpl);
        int64_t v = 0;
        CHECK(!req_i64_arg(a, "missing", v, r) && r.failed());
    }
    {
        Reply::Impl rimpl;
        Reply r(&rimpl);
        std::string s;
        CHECK(!opt_str_arg(a, "ret", "u64", s, r) && r.failed() && rimpl.error == "ret must be a string");
    }
    {
        Reply::Impl rimpl;
        Reply r(&rimpl);
        std::string s;
        CHECK(opt_str_arg(a, "name", "def", s, r) && !r.failed() && s == "ok");
        CHECK(opt_str_arg(a, "missing", "u64", s, r) && !r.failed() && s == "u64");
    }
    {
        Reply::Impl rimpl;
        Reply r(&rimpl);
        bool b = false;
        CHECK(!opt_bool_arg(a, "flag", false, b, r) && r.failed() && rimpl.error == "flag must be a boolean");
    }
    {
        Reply::Impl rimpl;
        Reply r(&rimpl);
        bool b = false;
        CHECK(opt_bool_arg(a, "ok_flag", false, b, r) && !r.failed() && b == true);
    }
}

}  // namespace

int main() {
    test_parse_primitives();
    test_parse_strings();
    test_parse_containers_and_errors();
    test_writer_helpers();
    test_args();
    test_reply();
    test_hex();
    test_double_to_int_bounds();
    test_strict_arg_helpers();

    if (g_failed) {
        std::fprintf(stderr, "%d checks failed\n", g_failed);
        return 1;
    }
    std::printf("all json_test checks passed\n");
    return 0;
}
