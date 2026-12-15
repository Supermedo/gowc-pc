// SuperMedo God of War Collection PC - PC development feature (no PS3 counterpart): minimal JSON parser/writer,
// Args/Reply implementation, and numeric/hex helpers for the agent harness.
#include "platform/harness/json.h"

#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>

namespace gowc::harness {
namespace {

constexpr int kMaxDepth = 64;

bool is_ws(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

int hex_digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

std::string_view trim_ws(std::string_view sv) {
    while (!sv.empty() && is_ws(sv.front())) sv.remove_prefix(1);
    while (!sv.empty() && is_ws(sv.back())) sv.remove_suffix(1);
    return sv;
}

void append_utf8(std::string& out, uint32_t cp) {
    if (cp <= 0x7F) {
        out.push_back(char(cp));
    } else if (cp <= 0x7FF) {
        out.push_back(char(0xC0 | (cp >> 6)));
        out.push_back(char(0x80 | (cp & 0x3F)));
    } else if (cp <= 0xFFFF) {
        out.push_back(char(0xE0 | (cp >> 12)));
        out.push_back(char(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(char(0x80 | (cp & 0x3F)));
    } else if (cp <= 0x10FFFF) {
        out.push_back(char(0xF0 | (cp >> 18)));
        out.push_back(char(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(char(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(char(0x80 | (cp & 0x3F)));
    }
}

// Length in bytes of a valid UTF-8 sequence starting at s[pos], or 0 if invalid.
size_t valid_utf8_len(const std::string& s, size_t pos) {
    const unsigned char c0 = static_cast<unsigned char>(s[pos]);
    if (c0 < 0x80) return 1;
    const size_t rem = s.size() - pos;
    if ((c0 & 0xE0) == 0xC0) {
        if (rem < 2) return 0;
        const unsigned char c1 = static_cast<unsigned char>(s[pos + 1]);
        if ((c1 & 0xC0) != 0x80) return 0;
        const uint32_t cp = ((c0 & 0x1Fu) << 6) | (c1 & 0x3Fu);
        return cp >= 0x80 ? 2 : 0;
    }
    if ((c0 & 0xF0) == 0xE0) {
        if (rem < 3) return 0;
        const unsigned char c1 = static_cast<unsigned char>(s[pos + 1]);
        const unsigned char c2 = static_cast<unsigned char>(s[pos + 2]);
        if ((c1 & 0xC0) != 0x80 || (c2 & 0xC0) != 0x80) return 0;
        const uint32_t cp = ((c0 & 0x0Fu) << 12) | ((c1 & 0x3Fu) << 6) | (c2 & 0x3Fu);
        return (cp >= 0x800 && !(cp >= 0xD800 && cp <= 0xDFFF)) ? 3 : 0;
    }
    if ((c0 & 0xF8) == 0xF0) {
        if (rem < 4) return 0;
        const unsigned char c1 = static_cast<unsigned char>(s[pos + 1]);
        const unsigned char c2 = static_cast<unsigned char>(s[pos + 2]);
        const unsigned char c3 = static_cast<unsigned char>(s[pos + 3]);
        if ((c1 & 0xC0) != 0x80 || (c2 & 0xC0) != 0x80 || (c3 & 0xC0) != 0x80) return 0;
        const uint32_t cp = ((c0 & 0x07u) << 18) | ((c1 & 0x3Fu) << 12) | ((c2 & 0x3Fu) << 6) | (c3 & 0x3Fu);
        return (cp >= 0x10000 && cp <= 0x10FFFF) ? 4 : 0;
    }
    return 0;
}

class Parser {
public:
    Parser(std::string_view sv, std::string& err) : s_(sv), err_(err) {}

    bool parse(JsonValue& out) {
        skip_ws();
        if (!parse_value(out, 0)) return false;
        skip_ws();
        if (p_ != s_.size()) return fail("trailing characters");
        return true;
    }

private:
    std::string_view s_;
    size_t p_ = 0;
    std::string& err_;

    bool fail(const char* msg) {
        if (err_.empty()) err_ = msg;
        return false;
    }

    void skip_ws() {
        while (p_ < s_.size() && is_ws(s_[p_])) ++p_;
    }

    bool parse_value(JsonValue& out, int depth) {
        if (depth > kMaxDepth) return fail("nesting too deep");
        if (p_ >= s_.size()) return fail("unexpected end of input");
        const char c = s_[p_];
        if (c == '{') return parse_object(out, depth + 1);
        if (c == '[') return parse_array(out, depth + 1);
        if (c == '"') {
            out = JsonValue{};
            out.kind = JsonValue::Kind::String;
            return parse_string(out.s);
        }
        if (c == 't') return parse_literal("true", JsonValue::Kind::Bool, true, out);
        if (c == 'f') return parse_literal("false", JsonValue::Kind::Bool, false, out);
        if (c == 'n') return parse_literal("null", JsonValue::Kind::Null, false, out);
        if (c == '-' || (c >= '0' && c <= '9')) return parse_number(out);
        return fail("unexpected character");
    }

    bool parse_literal(std::string_view lit, JsonValue::Kind kind, bool bval, JsonValue& out) {
        if (s_.substr(p_, lit.size()) != lit) return fail("invalid literal");
        p_ += lit.size();
        out = JsonValue{};
        out.kind = kind;
        out.b = bval;
        return true;
    }

    bool parse_hex4(uint32_t& out) {
        if (p_ + 4 > s_.size()) return fail("truncated \\u escape");
        uint32_t v = 0;
        for (int i = 0; i < 4; ++i) {
            const int d = hex_digit(s_[p_++]);
            if (d < 0) return fail("invalid hex digit in \\u escape");
            v = (v << 4) | uint32_t(d);
        }
        out = v;
        return true;
    }

    bool parse_string(std::string& out) {
        if (p_ >= s_.size() || s_[p_] != '"') return fail("expected string");
        ++p_;
        out.clear();
        while (p_ < s_.size()) {
            const unsigned char c = static_cast<unsigned char>(s_[p_++]);
            if (c == '"') return true;
            if (c < 0x20) return fail("unescaped control character in string");
            if (c != '\\') {
                out.push_back(char(c));
                continue;
            }
            if (p_ >= s_.size()) return fail("truncated escape sequence");
            const char e = s_[p_++];
            switch (e) {
            case '"': out.push_back('"'); break;
            case '\\': out.push_back('\\'); break;
            case '/': out.push_back('/'); break;
            case 'b': out.push_back('\b'); break;
            case 'f': out.push_back('\f'); break;
            case 'n': out.push_back('\n'); break;
            case 'r': out.push_back('\r'); break;
            case 't': out.push_back('\t'); break;
            case 'u': {
                uint32_t cp = 0;
                if (!parse_hex4(cp)) return false;
                if (cp >= 0xD800 && cp <= 0xDBFF) {
                    // High surrogate: combine with following low surrogate if present.
                    if (p_ + 2 <= s_.size() && s_[p_] == '\\' && s_[p_ + 1] == 'u') {
                        const size_t saved = p_;
                        p_ += 2;
                        uint32_t lo = 0;
                        if (!parse_hex4(lo)) return false;
                        if (lo >= 0xDC00 && lo <= 0xDFFF) {
                            cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                        } else {
                            p_ = saved;
                            cp = 0xFFFD;
                        }
                    } else {
                        cp = 0xFFFD;
                    }
                } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
                    cp = 0xFFFD;
                }
                append_utf8(out, cp);
                break;
            }
            default:
                return fail("unknown escape sequence");
            }
        }
        return fail("unterminated string");
    }

    bool parse_number(JsonValue& out) {
        const size_t start = p_;
        bool neg = false;
        if (s_[p_] == '-') {
            neg = true;
            ++p_;
        }
        if (p_ >= s_.size()) return fail("invalid number");
        if (s_[p_] == '0') {
            ++p_;
            if (p_ < s_.size() && s_[p_] >= '0' && s_[p_] <= '9') return fail("leading zero in number");
        } else if (s_[p_] >= '1' && s_[p_] <= '9') {
            while (p_ < s_.size() && s_[p_] >= '0' && s_[p_] <= '9') ++p_;
        } else {
            return fail("invalid number");
        }
        bool is_float = false;
        if (p_ < s_.size() && s_[p_] == '.') {
            is_float = true;
            ++p_;
            if (p_ >= s_.size() || s_[p_] < '0' || s_[p_] > '9') return fail("missing fraction digits");
            while (p_ < s_.size() && s_[p_] >= '0' && s_[p_] <= '9') ++p_;
        }
        if (p_ < s_.size() && (s_[p_] == 'e' || s_[p_] == 'E')) {
            is_float = true;
            ++p_;
            if (p_ < s_.size() && (s_[p_] == '+' || s_[p_] == '-')) ++p_;
            if (p_ >= s_.size() || s_[p_] < '0' || s_[p_] > '9') return fail("missing exponent digits");
            while (p_ < s_.size() && s_[p_] >= '0' && s_[p_] <= '9') ++p_;
        }

        const std::string_view tok = s_.substr(start, p_ - start);
        out = JsonValue{};
        if (!is_float) {
            int64_t iv = 0;
            auto res = std::from_chars(tok.data(), tok.data() + tok.size(), iv, 10);
            if (res.ec == std::errc{} && res.ptr == tok.data() + tok.size()) {
                out.kind = JsonValue::Kind::Int;
                out.i = iv;
                return true;
            }
            if (!neg) {
                uint64_t uv = 0;
                auto ures = std::from_chars(tok.data(), tok.data() + tok.size(), uv, 10);
                if (ures.ec == std::errc{} && ures.ptr == tok.data() + tok.size()) {
                    out.kind = JsonValue::Kind::UInt;
                    out.u = uv;
                    return true;
                }
            }
        }
        // Float, or integer outside 64-bit range: parse as double.
        std::string tmp(tok);
        char* end = nullptr;
        const double dv = std::strtod(tmp.c_str(), &end);
        if (!end || end != tmp.c_str() + tmp.size() || !std::isfinite(dv)) return fail("number out of range");
        out.kind = JsonValue::Kind::Double;
        out.d = dv;
        return true;
    }

    bool parse_array(JsonValue& out, int depth) {
        ++p_;  // '['
        out = JsonValue{};
        out.kind = JsonValue::Kind::Array;
        skip_ws();
        if (p_ < s_.size() && s_[p_] == ']') {
            ++p_;
            return true;
        }
        while (true) {
            skip_ws();
            JsonValue elem;
            if (!parse_value(elem, depth)) return false;
            out.arr.push_back(std::move(elem));
            skip_ws();
            if (p_ >= s_.size()) return fail("unterminated array");
            if (s_[p_] == ']') {
                ++p_;
                return true;
            }
            if (s_[p_] != ',') return fail("expected ',' or ']' in array");
            ++p_;
        }
    }

    bool parse_object(JsonValue& out, int depth) {
        ++p_;  // '{'
        out = JsonValue{};
        out.kind = JsonValue::Kind::Object;
        skip_ws();
        if (p_ < s_.size() && s_[p_] == '}') {
            ++p_;
            return true;
        }
        while (true) {
            skip_ws();
            if (p_ >= s_.size() || s_[p_] != '"') return fail("expected object key");
            std::string key;
            if (!parse_string(key)) return false;
            skip_ws();
            if (p_ >= s_.size() || s_[p_] != ':') return fail("expected ':' after key");
            ++p_;
            skip_ws();
            JsonValue val;
            if (!parse_value(val, depth)) return false;
            // Last duplicate key wins, matching standard JSON parsers.
            bool replaced = false;
            for (auto& kv : out.obj) {
                if (kv.first == key) {
                    kv.second = std::move(val);
                    replaced = true;
                    break;
                }
            }
            if (!replaced) out.obj.emplace_back(std::move(key), std::move(val));
            skip_ws();
            if (p_ >= s_.size()) return fail("unterminated object");
            if (s_[p_] == '}') {
                ++p_;
                return true;
            }
            if (s_[p_] != ',') return fail("expected ',' or '}' in object");
            ++p_;
        }
    }
};

}  // namespace

const JsonValue* JsonValue::find(std::string_view key) const {
    if (kind != Kind::Object) return nullptr;
    for (const auto& kv : obj) {
        if (kv.first == key) return &kv.second;
    }
    return nullptr;
}

bool json_parse(std::string_view text, JsonValue& out, std::string& error) {
    error.clear();
    Parser parser(text, error);
    return parser.parse(out);
}

std::string json_quote(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 2);
    out.push_back('"');
    for (size_t i = 0; i < s.size();) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        switch (c) {
        case '"': out += "\\\""; ++i; break;
        case '\\': out += "\\\\"; ++i; break;
        case '\b': out += "\\b"; ++i; break;
        case '\f': out += "\\f"; ++i; break;
        case '\n': out += "\\n"; ++i; break;
        case '\r': out += "\\r"; ++i; break;
        case '\t': out += "\\t"; ++i; break;
        default:
            if (c < 0x20) {
                char buf[8];
                std::snprintf(buf, sizeof buf, "\\u%04x", unsigned(c));
                out += buf;
                ++i;
            } else if (c < 0x80) {
                out.push_back(char(c));
                ++i;
            } else {
                // Keep valid UTF-8 sequences verbatim; escape stray non-UTF-8 bytes so the wire stays valid UTF-8.
                const size_t n = valid_utf8_len(s, i);
                if (n > 0) {
                    out.append(s, i, n);
                    i += n;
                } else {
                    char buf[8];
                    std::snprintf(buf, sizeof buf, "\\u%04x", unsigned(c));
                    out += buf;
                    ++i;
                }
            }
            break;
        }
    }
    out.push_back('"');
    return out;
}

std::string json_format_double(double v) {
    if (!std::isfinite(v)) return "null";
    if (v == 0.0) return "0";  // avoid "-0"
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.17g", v);
    return buf;
}

std::string json_array(const double* v, size_t n) {
    std::string out = "[";
    for (size_t i = 0; i < n; ++i) {
        if (i) out.push_back(',');
        out += json_format_double(v[i]);
    }
    out.push_back(']');
    return out;
}

std::string json_array(const std::vector<std::string>& v) {
    std::string out = "[";
    for (size_t i = 0; i < v.size(); ++i) {
        if (i) out.push_back(',');
        out += json_quote(v[i]);
    }
    out.push_back(']');
    return out;
}

std::string json_stringify(const JsonValue& v) {
    switch (v.kind) {
    case JsonValue::Kind::Null: return "null";
    case JsonValue::Kind::Bool: return v.b ? "true" : "false";
    case JsonValue::Kind::Int: return std::to_string(v.i);
    case JsonValue::Kind::UInt: return std::to_string(v.u);
    case JsonValue::Kind::Double: return json_format_double(v.d);
    case JsonValue::Kind::String: return json_quote(v.s);
    case JsonValue::Kind::Array: {
        std::string out = "[";
        for (size_t i = 0; i < v.arr.size(); ++i) {
            if (i) out.push_back(',');
            out += json_stringify(v.arr[i]);
        }
        out.push_back(']');
        return out;
    }
    case JsonValue::Kind::Object: {
        std::string out = "{";
        for (size_t i = 0; i < v.obj.size(); ++i) {
            if (i) out.push_back(',');
            out += json_quote(v.obj[i].first);
            out.push_back(':');
            out += json_stringify(v.obj[i].second);
        }
        out.push_back('}');
        return out;
    }
    }
    return "null";
}

bool parse_u64_str(std::string_view text, uint64_t& out) {
    text = trim_ws(text);
    if (text.empty()) return false;
    if (text.front() == '+') text.remove_prefix(1);
    if (text.empty() || text.front() == '-') return false;
    int base = 10;
    if (text.size() >= 2 && text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) {
        base = 16;
        text.remove_prefix(2);
    }
    if (text.empty()) return false;
    uint64_t val = 0;
    auto res = std::from_chars(text.data(), text.data() + text.size(), val, base);
    if (res.ec != std::errc{} || res.ptr != text.data() + text.size()) return false;
    out = val;
    return true;
}

bool parse_i64_str(std::string_view text, int64_t& out) {
    text = trim_ws(text);
    if (text.empty()) return false;
    bool neg = false;
    if (text.front() == '-') {
        neg = true;
        text.remove_prefix(1);
    } else if (text.front() == '+') {
        text.remove_prefix(1);
    }
    if (text.empty()) return false;
    int base = 10;
    if (text.size() >= 2 && text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) {
        base = 16;
        text.remove_prefix(2);
    }
    if (text.empty()) return false;
    if (neg) {
        uint64_t mag = 0;
        auto res = std::from_chars(text.data(), text.data() + text.size(), mag, base);
        if (res.ec != std::errc{} || res.ptr != text.data() + text.size()) return false;
        constexpr uint64_t kMaxNeg = uint64_t(std::numeric_limits<int64_t>::max()) + 1u;
        if (mag > kMaxNeg) return false;
        out = (mag == kMaxNeg) ? std::numeric_limits<int64_t>::min() : -int64_t(mag);
        return true;
    }
    // Non-negative: allow full uint64 hex (e.g. 64-bit addresses) to round-trip through i64().
    uint64_t uv = 0;
    auto res = std::from_chars(text.data(), text.data() + text.size(), uv, base);
    if (res.ec != std::errc{} || res.ptr != text.data() + text.size()) return false;
    out = static_cast<int64_t>(uv);
    return true;
}

bool parse_f64_str(std::string_view text, double& out) {
    text = trim_ws(text);
    if (text.empty()) return false;
    if (text.size() >= 2 && text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) {
        uint64_t uv = 0;
        if (!parse_u64_str(text, uv)) return false;
        out = static_cast<double>(uv);
        return true;
    }
    std::string tmp(text);
    char* end = nullptr;
    const double dv = std::strtod(tmp.c_str(), &end);
    if (!end || end != tmp.c_str() + tmp.size() || !std::isfinite(dv)) return false;
    out = dv;
    return true;
}

bool json_to_i64(const JsonValue& v, int64_t& out) {
    switch (v.kind) {
    case JsonValue::Kind::Int: out = v.i; return true;
    case JsonValue::Kind::UInt: out = static_cast<int64_t>(v.u); return true;
    case JsonValue::Kind::Double:
        if (!std::isfinite(v.d) || v.d < -0x1p63 || v.d >= 0x1p63) return false;
        out = static_cast<int64_t>(v.d);
        return true;
    case JsonValue::Kind::String: return parse_i64_str(v.s, out);
    default: return false;
    }
}

bool json_to_u64(const JsonValue& v, uint64_t& out) {
    switch (v.kind) {
    case JsonValue::Kind::Int:
        if (v.i < 0) return false;
        out = static_cast<uint64_t>(v.i);
        return true;
    case JsonValue::Kind::UInt: out = v.u; return true;
    case JsonValue::Kind::Double:
        if (!std::isfinite(v.d) || v.d < 0.0 || v.d >= 0x1p64) return false;
        out = static_cast<uint64_t>(v.d);
        return true;
    case JsonValue::Kind::String: return parse_u64_str(v.s, out);
    default: return false;
    }
}

bool json_to_f64(const JsonValue& v, double& out) {
    switch (v.kind) {
    case JsonValue::Kind::Int: out = static_cast<double>(v.i); return true;
    case JsonValue::Kind::UInt: out = static_cast<double>(v.u); return true;
    case JsonValue::Kind::Double: out = v.d; return true;
    case JsonValue::Kind::String: return parse_f64_str(v.s, out);
    default: return false;
    }
}

const JsonValue* args_root(const Args& args) {
    // Args only exposes methods publicly; friend-less access via helper in Args below.
    struct Accessor { const Args::Impl* impl; };
    static_assert(sizeof(Args) == sizeof(Accessor));
    const Args::Impl* impl = nullptr;
    std::memcpy(&impl, &args, sizeof impl);
    return impl ? impl->root : nullptr;
}

bool opt_i64_arg(const Args& in, const char* key, int64_t def, int64_t& out, Reply& reply) {
    const JsonValue* root = args_root(in);
    const JsonValue* v = (root && key) ? root->find(key) : nullptr;
    if (!v || v->is_null()) {
        out = def;
        return true;
    }
    if (!json_to_i64(*v, out)) {
        reply.fail(std::string(key) + " must be a number");
        return false;
    }
    return true;
}

bool req_i64_arg(const Args& in, const char* key, int64_t& out, Reply& reply) {
    const JsonValue* root = args_root(in);
    const JsonValue* v = (root && key) ? root->find(key) : nullptr;
    if (!v || v->is_null()) {
        reply.fail(std::string("missing '") + (key ? key : "") + "'");
        return false;
    }
    if (!json_to_i64(*v, out)) {
        reply.fail(std::string(key) + " must be a number");
        return false;
    }
    return true;
}

bool opt_str_arg(const Args& in, const char* key, const char* def, std::string& out, Reply& reply) {
    const JsonValue* root = args_root(in);
    const JsonValue* v = (root && key) ? root->find(key) : nullptr;
    if (!v || v->is_null()) {
        out = def ? std::string(def) : std::string();
        return true;
    }
    if (!v->is_string()) {
        reply.fail(std::string(key) + " must be a string");
        return false;
    }
    out = v->s;
    return true;
}

bool opt_bool_arg(const Args& in, const char* key, bool def, bool& out, Reply& reply) {
    const JsonValue* root = args_root(in);
    const JsonValue* v = (root && key) ? root->find(key) : nullptr;
    if (!v || v->is_null()) {
        out = def;
        return true;
    }
    switch (v->kind) {
    case JsonValue::Kind::Bool: out = v->b; return true;
    case JsonValue::Kind::Int: out = (v->i != 0); return true;
    case JsonValue::Kind::UInt: out = (v->u != 0); return true;
    case JsonValue::Kind::Double:
        if (!std::isfinite(v->d)) {
            reply.fail(std::string(key) + " must be a boolean");
            return false;
        }
        out = (v->d != 0.0);
        return true;
    default:
        reply.fail(std::string(key) + " must be a boolean");
        return false;
    }
}

// ---------------------------------------------------------------- Args
bool Args::has(const char* key) const {
    if (!impl_ || !impl_->root || !key) return false;
    const JsonValue* v = impl_->root->find(key);
    return v != nullptr && !v->is_null();
}

int64_t Args::i64(const char* key, int64_t def) const {
    if (!impl_ || !impl_->root || !key) return def;
    const JsonValue* v = impl_->root->find(key);
    if (!v) return def;
    int64_t out = def;
    return json_to_i64(*v, out) ? out : def;
}

double Args::f64(const char* key, double def) const {
    if (!impl_ || !impl_->root || !key) return def;
    const JsonValue* v = impl_->root->find(key);
    if (!v) return def;
    double out = def;
    return json_to_f64(*v, out) ? out : def;
}

bool Args::boolean(const char* key, bool def) const {
    if (!impl_ || !impl_->root || !key) return def;
    const JsonValue* v = impl_->root->find(key);
    if (!v) return def;
    switch (v->kind) {
    case JsonValue::Kind::Bool: return v->b;
    case JsonValue::Kind::Int: return v->i != 0;
    case JsonValue::Kind::UInt: return v->u != 0;
    case JsonValue::Kind::Double: return v->d != 0.0;
    default: return def;
    }
}

std::string Args::str(const char* key, const char* def) const {
    const std::string fallback = def ? std::string(def) : std::string();
    if (!impl_ || !impl_->root || !key) return fallback;
    const JsonValue* v = impl_->root->find(key);
    if (!v || !v->is_string()) return fallback;
    return v->s;
}

std::vector<std::string> Args::str_list(const char* key) const {
    std::vector<std::string> out;
    if (!impl_ || !impl_->root || !key) return out;
    const JsonValue* v = impl_->root->find(key);
    if (!v) return out;
    if (v->is_string()) {
        out.push_back(v->s);
    } else if (v->is_array()) {
        out.reserve(v->arr.size());
        for (const auto& elem : v->arr) {
            if (elem.is_string()) out.push_back(elem.s);
        }
    }
    return out;
}

std::vector<double> Args::num_list(const char* key) const {
    std::vector<double> out;
    if (!impl_ || !impl_->root || !key) return out;
    const JsonValue* v = impl_->root->find(key);
    if (!v) return out;
    double d = 0.0;
    if (v->is_array()) {
        out.reserve(v->arr.size());
        for (const auto& elem : v->arr) {
            if (json_to_f64(elem, d)) out.push_back(d);
        }
    } else if (json_to_f64(*v, d)) {
        out.push_back(d);
    }
    return out;
}

// ---------------------------------------------------------------- Reply
void Reply::Impl::set_field(std::string_view key, std::string raw_json) {
    for (auto& kv : fields) {
        if (kv.first == key) {
            kv.second = std::move(raw_json);
            return;
        }
    }
    fields.emplace_back(std::string(key), std::move(raw_json));
}

std::string Reply::Impl::serialize(const std::string* id_json) const {
    std::string out = "{";
    if (id_json) {
        out += "\"id\":";
        out += *id_json;
        out.push_back(',');
    }
    if (has_error) {
        out += "\"ok\":false,\"error\":";
        out += json_quote(error);
        out.push_back('}');
        return out;
    }
    out += "\"ok\":true";
    for (const auto& kv : fields) {
        out.push_back(',');
        out += json_quote(kv.first);
        out.push_back(':');
        out += kv.second;
    }
    out.push_back('}');
    return out;
}

Reply& Reply::set_int(const char* key, int64_t v) {
    if (impl_ && key) impl_->set_field(key, std::to_string(v));
    return *this;
}

Reply& Reply::set_num(const char* key, double v) {
    if (impl_ && key) impl_->set_field(key, json_format_double(v));
    return *this;
}

Reply& Reply::set_bool(const char* key, bool v) {
    if (impl_ && key) impl_->set_field(key, v ? "true" : "false");
    return *this;
}

Reply& Reply::set_str(const char* key, const std::string& v) {
    if (impl_ && key) impl_->set_field(key, json_quote(v));
    return *this;
}

Reply& Reply::set_hex(const char* key, uint64_t v) {
    if (impl_ && key) {
        char buf[32];
        std::snprintf(buf, sizeof buf, "\"0x%08llx\"", static_cast<unsigned long long>(v));
        impl_->set_field(key, buf);
    }
    return *this;
}

Reply& Reply::set_raw(const char* key, const std::string& json) {
    if (impl_ && key) impl_->set_field(key, json.empty() ? std::string("null") : json);
    return *this;
}

void Reply::fail(const std::string& message) {
    if (!impl_) return;
    impl_->has_error = true;
    impl_->error = message;
}

bool Reply::failed() const { return impl_ && impl_->has_error; }

// ---------------------------------------------------------------- Hex
std::string hex_encode(const uint8_t* data, size_t len) {
    static constexpr char kHex[] = "0123456789abcdef";
    std::string out;
    out.reserve(len * 2);
    for (size_t i = 0; i < len; ++i) {
        out.push_back(kHex[data[i] >> 4]);
        out.push_back(kHex[data[i] & 0x0F]);
    }
    return out;
}

bool hex_decode(std::string_view hex, std::vector<uint8_t>& out, std::string& error) {
    out.clear();
    error.clear();
    if (hex.size() & 1u) {
        error = "hex string has odd length";
        return false;
    }
    out.reserve(hex.size() / 2);
    for (size_t i = 0; i < hex.size(); i += 2) {
        const int hi = hex_digit(hex[i]);
        const int lo = hex_digit(hex[i + 1]);
        if (hi < 0 || lo < 0) {
            error = "invalid hex character";
            out.clear();
            return false;
        }
        out.push_back(static_cast<uint8_t>((hi << 4) | lo));
    }
    return true;
}

}  // namespace gowc::harness
