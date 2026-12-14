// SuperMedo God of War Collection PC - PC development feature (no PS3 counterpart): minimal JSON parser/writer
// and Args/Reply backing types for the agent harness.
//
// Kept portable (standard C++20 only, no <windows.h>) so it can be unit-tested natively on Linux with g++
// as well as compiled for Windows into gowc_platform.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "platform/harness/harness.h"

namespace gowc::harness {

struct JsonValue {
    enum class Kind { Null, Bool, Int, UInt, Double, String, Array, Object };

    Kind kind = Kind::Null;
    bool b = false;
    int64_t i = 0;
    uint64_t u = 0;
    double d = 0.0;
    std::string s;
    std::vector<JsonValue> arr;
    std::vector<std::pair<std::string, JsonValue>> obj;

    bool is_null() const { return kind == Kind::Null; }
    bool is_bool() const { return kind == Kind::Bool; }
    bool is_int() const { return kind == Kind::Int; }
    bool is_uint() const { return kind == Kind::UInt; }
    bool is_double() const { return kind == Kind::Double; }
    bool is_number() const { return kind == Kind::Int || kind == Kind::UInt || kind == Kind::Double; }
    bool is_string() const { return kind == Kind::String; }
    bool is_array() const { return kind == Kind::Array; }
    bool is_object() const { return kind == Kind::Object; }
    bool is_scalar() const { return !is_array() && !is_object(); }

    const JsonValue* find(std::string_view key) const;
};

struct Args::Impl {
    const JsonValue* root = nullptr;
};

struct Reply::Impl {
    bool has_error = false;
    std::string error;
    std::vector<std::pair<std::string, std::string>> fields;

    void set_field(std::string_view key, std::string raw_json);
    std::string serialize(const std::string* id_json) const;
};

// Parse one JSON value from `text`. On failure returns false and writes a short reason into `error`.
bool json_parse(std::string_view text, JsonValue& out, std::string& error);

// Serialize a scalar (or any) JsonValue back to compact JSON (used to echo request "id" verbatim).
std::string json_stringify(const JsonValue& v);

// Format a double as a JSON number, or "null" for NaN / infinity.
std::string json_format_double(double v);

// Parse an integer from a string (decimal, or 0x/0X hex; optional leading sign). Returns false on bad text.
bool parse_i64_str(std::string_view text, int64_t& out);
bool parse_u64_str(std::string_view text, uint64_t& out);
bool parse_f64_str(std::string_view text, double& out);

// Extract a 64-bit integer (signed or unsigned) or double from a JsonValue (number or numeric/hex string).
bool json_to_i64(const JsonValue& v, int64_t& out);
bool json_to_u64(const JsonValue& v, uint64_t& out);
bool json_to_f64(const JsonValue& v, double& out);

// Access the underlying request JsonValue from an Args (for commands needing exact u64 / typed arrays).
const JsonValue* args_root(const Args& args);

// Strict argument extractors for core commands (internal; does not change the public Args API).
// Missing or null uses `def` (for opt_*); a present non-null value of the wrong type calls reply.fail()
// and returns false.
bool opt_i64_arg(const Args& in, const char* key, int64_t def, int64_t& out, Reply& reply);
bool req_i64_arg(const Args& in, const char* key, int64_t& out, Reply& reply);
bool opt_str_arg(const Args& in, const char* key, const char* def, std::string& out, Reply& reply);
bool opt_bool_arg(const Args& in, const char* key, bool def, bool& out, Reply& reply);

// Hex helpers (lowercase output; decoder accepts upper/lower, rejects odd length or non-hex bytes).
std::string hex_encode(const uint8_t* data, size_t len);
bool hex_decode(std::string_view hex, std::vector<uint8_t>& out, std::string& error);

}  // namespace gowc::harness
