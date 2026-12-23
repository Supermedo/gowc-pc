#include "steam.hpp"
#include "paths.hpp"
#include "proton.hpp"
#include "util.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cerrno>
#include <charconv>
#include <cstdlib>
#include <cstring>
#include <string_view>
#include <system_error>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <tlhelp32.h>
#else
#include <dirent.h>
#include <fcntl.h>
#include <limits.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace gowc {
namespace {
using namespace gowc::util;

constexpr uint8_t kBvdfDict = 0x00;
constexpr uint8_t kBvdfString = 0x01;
constexpr uint8_t kBvdfInt32 = 0x02;
constexpr uint8_t kBvdfFloat32 = 0x03;
constexpr uint8_t kBvdfWString = 0x05;
constexpr uint8_t kBvdfColor = 0x06;
constexpr uint8_t kBvdfUInt64 = 0x07;
constexpr uint8_t kBvdfEnd = 0x08;
constexpr uint8_t kBvdfInt64 = 0x0A;
constexpr uint8_t kBvdfEndAlt = 0x0B;

constexpr uint64_t kSteamId64Base = 76561197960265728ULL;
constexpr int kMaxVdfDepth = 64;

inline std::string_view strip_quotes_sv(std::string_view s) {
    s = trim_sv(s);
    if (s.size() >= 2 && s.front() == '"' && s.back() == '"') {
        s.remove_prefix(1);
        s.remove_suffix(1);
    }
    return s;
}

constexpr std::array<uint32_t, 256> make_crc32_table() {
    std::array<uint32_t, 256> t{};
    for (uint32_t i = 0; i < 256; ++i) {
        uint32_t c = i;
        for (int b = 0; b < 8; ++b) {
            c = (c & 1u) ? ((c >> 1) ^ 0xEDB88320u) : (c >> 1);
        }
        t[i] = c;
    }
    return t;
}

constexpr auto kCrc32Table = make_crc32_table();

inline uint32_t crc32_update(uint32_t crc, const uint8_t* data, size_t len) {
    for (size_t i = 0; i < len; ++i) {
        crc = (crc >> 8) ^ kCrc32Table[(crc ^ data[i]) & 0xFFu];
    }
    return crc;
}

inline void append_bytes(std::vector<uint8_t>& out, const void* src, size_t len) {
    if (len == 0) return;
    size_t old = out.size();
    out.resize(old + len);
    std::memcpy(out.data() + old, src, len);
}

inline void push_u32_le(std::vector<uint8_t>& out, uint32_t v) {
    uint8_t b[4] = {
        static_cast<uint8_t>(v & 0xFFu),
        static_cast<uint8_t>((v >> 8) & 0xFFu),
        static_cast<uint8_t>((v >> 16) & 0xFFu),
        static_cast<uint8_t>((v >> 24) & 0xFFu),
    };
    append_bytes(out, b, 4);
}

inline void push_u64_le(std::vector<uint8_t>& out, uint64_t v) {
    uint8_t b[8];
    for (int i = 0; i < 8; ++i) b[i] = static_cast<uint8_t>((v >> (i * 8)) & 0xFFu);
    append_bytes(out, b, 8);
}

inline uint32_t read_u32_le(const uint8_t* p) {
    return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}

inline uint64_t read_u64_le(const uint8_t* p) {
    uint64_t v = 0;
    for (int i = 0; i < 8; ++i) v |= uint64_t(p[i]) << (i * 8);
    return v;
}

// ---------------------------------------------------------------------------
// Binary VDF codec
// ---------------------------------------------------------------------------
bool parse_bvdf_dict(const uint8_t* base, size_t total, size_t& pos, bool is_root, BvdfDict& out, std::string* err, int depth = 0) {
    if (depth > kMaxVdfDepth) {
        if (err) *err = "Maximum binary VDF nesting depth exceeded";
        return false;
    }
    out.entries.reserve(16);
    auto read_cstr = [&](std::string& s) -> bool {
        const void* nul = std::memchr(base + pos, 0, total - pos);
        if (!nul) {
            if (err) *err = "Unterminated C-string in binary VDF";
            return false;
        }
        size_t len = static_cast<size_t>(static_cast<const uint8_t*>(nul) - (base + pos));
        s.assign(reinterpret_cast<const char*>(base + pos), len);
        pos += len + 1;
        return true;
    };

    while (pos < total) {
        uint8_t tag = base[pos++];
        if (tag == kBvdfEnd || tag == kBvdfEndAlt) return true;

        std::string key;
        if (!read_cstr(key)) return false;

        if (tag == kBvdfDict) {
            BvdfDict child;
            if (!parse_bvdf_dict(base, total, pos, false, child, err, depth + 1)) return false;
            out.entries.emplace_back(std::move(key), std::move(child));
        } else if (tag == kBvdfString) {
            std::string val;
            if (!read_cstr(val)) return false;
            out.entries.emplace_back(std::move(key), std::move(val));
        } else if (tag == kBvdfInt32) {
            if (pos + 4 > total) {
                if (err) *err = "Truncated int32 in binary VDF";
                return false;
            }
            int32_t v = static_cast<int32_t>(read_u32_le(base + pos));
            pos += 4;
            out.entries.emplace_back(std::move(key), v);
        } else if (tag == kBvdfFloat32) {
            if (pos + 4 > total) {
                if (err) *err = "Truncated float32 in binary VDF";
                return false;
            }
            uint32_t bits = read_u32_le(base + pos);
            pos += 4;
            float f = 0.0f;
            std::memcpy(&f, &bits, sizeof(float));
            out.entries.emplace_back(std::move(key), f);
        } else if (tag == kBvdfWString) {
            BvdfWString ws;
            bool closed = false;
            while (pos + 2 <= total) {
                uint16_t u = static_cast<uint16_t>(base[pos]) | (static_cast<uint16_t>(base[pos + 1]) << 8);
                pos += 2;
                if (u == 0) {
                    closed = true;
                    break;
                }
                ws.value.push_back(static_cast<char16_t>(u));
            }
            if (!closed) {
                if (err) *err = "Unterminated UTF-16LE string in binary VDF";
                return false;
            }
            out.entries.emplace_back(std::move(key), std::move(ws));
        } else if (tag == kBvdfColor) {
            if (pos + 4 > total) {
                if (err) *err = "Truncated color in binary VDF";
                return false;
            }
            BvdfColor col;
            std::memcpy(col.rgba.data(), base + pos, 4);
            pos += 4;
            out.entries.emplace_back(std::move(key), col);
        } else if (tag == kBvdfUInt64) {
            if (pos + 8 > total) {
                if (err) *err = "Truncated uint64 in binary VDF";
                return false;
            }
            uint64_t v = read_u64_le(base + pos);
            pos += 8;
            out.entries.emplace_back(std::move(key), v);
        } else if (tag == kBvdfInt64) {
            if (pos + 8 > total) {
                if (err) *err = "Truncated int64 in binary VDF";
                return false;
            }
            int64_t v = static_cast<int64_t>(read_u64_le(base + pos));
            pos += 8;
            out.entries.emplace_back(std::move(key), v);
        } else {
            if (err) *err = "Unsupported binary VDF type tag";
            return false;
        }
    }
    if (!is_root) {
        if (err) *err = "Unexpected EOF in nested binary VDF dictionary";
        return false;
    }
    return true;
}

size_t calc_bvdf_size(const BvdfDict& dict) {
    size_t sz = 1;  // trailing kBvdfEnd
    for (const auto& [k, v] : dict.entries) {
        sz += 1 + k.size() + 1;  // tag + key + NUL
        if (const auto* d = std::get_if<BvdfDict>(&v)) {
            sz += calc_bvdf_size(*d);
        } else if (const auto* s = std::get_if<std::string>(&v)) {
            sz += s->size() + 1;
        } else if (std::holds_alternative<int32_t>(v) ||
                   std::holds_alternative<float>(v) ||
                   std::holds_alternative<BvdfColor>(v)) {
            sz += 4;
        } else if (const auto* ws = std::get_if<BvdfWString>(&v)) {
            sz += (ws->value.size() + 1) * 2;
        } else {
            sz += 8;
        }
    }
    return sz;
}

void write_bvdf_dict(const BvdfDict& dict, std::vector<uint8_t>& out) {
    for (const auto& [k, v] : dict.entries) {
        if (const auto* d = std::get_if<BvdfDict>(&v)) {
            out.push_back(kBvdfDict);
            append_bytes(out, k.data(), k.size());
            out.push_back(0x00);
            write_bvdf_dict(*d, out);
        } else if (const auto* s = std::get_if<std::string>(&v)) {
            out.push_back(kBvdfString);
            append_bytes(out, k.data(), k.size());
            out.push_back(0x00);
            append_bytes(out, s->data(), s->size());
            out.push_back(0x00);
        } else if (const auto* i32 = std::get_if<int32_t>(&v)) {
            out.push_back(kBvdfInt32);
            append_bytes(out, k.data(), k.size());
            out.push_back(0x00);
            push_u32_le(out, static_cast<uint32_t>(*i32));
        } else if (const auto* f32 = std::get_if<float>(&v)) {
            out.push_back(kBvdfFloat32);
            append_bytes(out, k.data(), k.size());
            out.push_back(0x00);
            uint32_t bits = 0;
            std::memcpy(&bits, f32, sizeof(float));
            push_u32_le(out, bits);
        } else if (const auto* ws = std::get_if<BvdfWString>(&v)) {
            out.push_back(kBvdfWString);
            append_bytes(out, k.data(), k.size());
            out.push_back(0x00);
            for (char16_t ch : ws->value) {
                uint16_t u = static_cast<uint16_t>(ch);
                out.push_back(static_cast<uint8_t>(u & 0xFFu));
                out.push_back(static_cast<uint8_t>((u >> 8) & 0xFFu));
            }
            out.push_back(0x00);
            out.push_back(0x00);
        } else if (const auto* col = std::get_if<BvdfColor>(&v)) {
            out.push_back(kBvdfColor);
            append_bytes(out, k.data(), k.size());
            out.push_back(0x00);
            append_bytes(out, col->rgba.data(), 4);
        } else if (const auto* u64 = std::get_if<uint64_t>(&v)) {
            out.push_back(kBvdfUInt64);
            append_bytes(out, k.data(), k.size());
            out.push_back(0x00);
            push_u64_le(out, *u64);
        } else if (const auto* i64 = std::get_if<int64_t>(&v)) {
            out.push_back(kBvdfInt64);
            append_bytes(out, k.data(), k.size());
            out.push_back(0x00);
            push_u64_le(out, static_cast<uint64_t>(*i64));
        }
    }
    out.push_back(kBvdfEnd);
}

// ---------------------------------------------------------------------------
// Zero-copy streaming Text VDF lexer + single-pass parser + fast serializer
// ---------------------------------------------------------------------------
enum class VdfTokStatus { Eof, Ok, Error };

VdfTokStatus next_tvdf_tok(
    std::string_view text,
    size_t& pos,
    bool strict,
    std::string* err,
    std::string& scratch,
    std::string_view& out_tok,
    bool& out_quoted) {
    const size_t n = text.size();
    while (pos < n) {
        char ch = text[pos];
        if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') {
            ++pos;
            continue;
        }
        if (ch == '/' && pos + 1 < n && text[pos + 1] == '/') {
            size_t nl = text.find('\n', pos + 2);
            if (nl == std::string_view::npos) {
                pos = n;
                return VdfTokStatus::Eof;
            }
            pos = nl + 1;
            continue;
        }
        if (ch == '{' || ch == '}') {
            out_tok = text.substr(pos, 1);
            out_quoted = false;
            ++pos;
            return VdfTokStatus::Ok;
        }
        if (ch == '"') {
            ++pos;
            size_t start = pos;
            bool has_esc = false;
            bool closed = false;
            while (pos < n) {
                char c = text[pos];
                if (c == '\\' && pos + 1 < n) {
                    has_esc = true;
                    pos += 2;
                    continue;
                }
                if (c == '"') {
                    closed = true;
                    break;
                }
                ++pos;
            }
            size_t end = pos;
            if (closed) ++pos;
            if (strict && !closed) {
                if (err) *err = "Unterminated quoted string in text VDF";
                return VdfTokStatus::Error;
            }
            out_quoted = true;
            if (!has_esc) {
                out_tok = text.substr(start, end - start);
            } else {
                scratch.clear();
                scratch.reserve(end - start);
                for (size_t k = start; k < end; ++k) {
                    if (text[k] == '\\' && k + 1 < end) {
                        char nxt = text[++k];
                        if (nxt == 'n') scratch.push_back('\n');
                        else if (nxt == 't') scratch.push_back('\t');
                        else if (nxt == 'r') scratch.push_back('\r');
                        else scratch.push_back(nxt);
                    } else {
                        scratch.push_back(text[k]);
                    }
                }
                out_tok = scratch;
            }
            return VdfTokStatus::Ok;
        }
        size_t start = pos;
        while (pos < n && text[pos] != ' ' && text[pos] != '\t' && text[pos] != '\r' &&
               text[pos] != '\n' && text[pos] != '{' && text[pos] != '}' && text[pos] != '"') {
            if (text[pos] == '/' && pos + 1 < n && text[pos + 1] == '/') break;
            ++pos;
        }
        out_tok = text.substr(start, pos - start);
        out_quoted = false;
        return VdfTokStatus::Ok;
    }
    return VdfTokStatus::Eof;
}

void skip_tvdf_block(std::string_view text, size_t& pos, std::string& scratch) {
    int depth = 1;
    std::string_view tok;
    bool quoted = false;
    while (depth > 0 && next_tvdf_tok(text, pos, false, nullptr, scratch, tok, quoted) == VdfTokStatus::Ok) {
        if (!quoted && tok == "{") ++depth;
        else if (!quoted && tok == "}") --depth;
    }
}

bool parse_tvdf_block_streaming(
    std::string_view text,
    size_t& pos,
    bool strict,
    bool expect_close,
    std::string* err,
    std::string& scratch,
    std::vector<TvdfNode>& out,
    int depth = 0) {
    if (depth > kMaxVdfDepth) {
        if (err) *err = "Maximum text VDF nesting depth exceeded";
        return false;
    }
    std::string_view tok;
    bool quoted = false;
    while (true) {
        VdfTokStatus st = next_tvdf_tok(text, pos, strict, err, scratch, tok, quoted);
        if (st == VdfTokStatus::Error) return false;
        if (st == VdfTokStatus::Eof) break;

        if (!quoted && tok == "}") {
            if (!expect_close) {
                if (strict) {
                    if (err) *err = "Unexpected '}' at top level";
                    return false;
                }
                return true;
            }
            return true;
        }
        if (!quoted && tok == "{") {
            if (strict) {
                if (err) *err = "Unexpected '{' without key";
                return false;
            }
            continue;
        }

        std::string key(tok);
        std::string_view nxt;
        bool nquoted = false;
        VdfTokStatus nst = next_tvdf_tok(text, pos, strict, err, scratch, nxt, nquoted);
        if (nst == VdfTokStatus::Error) return false;
        if (nst == VdfTokStatus::Eof) {
            if (strict) {
                if (err) *err = "Missing value for key";
                return false;
            }
            break;
        }
        if (!nquoted && nxt == "{") {
            TvdfNode block;
            block.key = std::move(key);
            block.is_block = true;
            if (!parse_tvdf_block_streaming(text, pos, strict, true, err, scratch, block.children, depth + 1)) return false;
            out.push_back(std::move(block));
        } else if (!nquoted && nxt == "}") {
            if (strict) {
                if (err) *err = "Missing value before '}'";
                return false;
            }
            if (!expect_close) {
                // Non-strict: put back? Matches original behavior (didn't consume '}' when !expect_close).
                --pos;
            }
            return true;
        } else {
            TvdfNode leaf;
            leaf.key = std::move(key);
            leaf.is_block = false;
            leaf.scalar.assign(nxt.data(), nxt.size());
            out.push_back(std::move(leaf));
        }
    }
    if (expect_close && strict) {
        if (err) *err = "Unclosed '{' block in text VDF";
        return false;
    }
    return true;
}

void append_escaped_tvdf(std::string& out, std::string_view s) {
    size_t seg_start = 0;
    for (size_t i = 0; i < s.size(); ++i) {
        const char* repl = nullptr;
        switch (s[i]) {
            case '\\': repl = "\\\\"; break;
            case '"':  repl = "\\\""; break;
            case '\n': repl = "\\n"; break;
            case '\r': repl = "\\r"; break;
            case '\t': repl = "\\t"; break;
            default: continue;
        }
        if (i > seg_start) out.append(s.data() + seg_start, i - seg_start);
        out.append(repl, 2);
        seg_start = i + 1;
    }
    if (seg_start < s.size()) out.append(s.data() + seg_start, s.size() - seg_start);
}

size_t estimate_tvdf_size(const std::vector<TvdfNode>& nodes, int indent) {
    size_t total = 0;
    for (const auto& n : nodes) {
        if (n.is_block) {
            total += static_cast<size_t>(indent) * 3 + n.key.size() + 10 + estimate_tvdf_size(n.children, indent + 1);
        } else {
            total += static_cast<size_t>(indent) + n.key.size() + n.scalar.size() + 8;
        }
    }
    return total;
}

void dump_tvdf_into(const std::vector<TvdfNode>& nodes, int indent, std::string& out) {
    for (size_t i = 0; i < nodes.size(); ++i) {
        const auto& n = nodes[i];
        if (i > 0) out.push_back('\n');
        out.append(static_cast<size_t>(indent), '\t');
        out.push_back('"');
        append_escaped_tvdf(out, n.key);
        if (n.is_block) {
            out.append("\"\n", 2);
            out.append(static_cast<size_t>(indent), '\t');
            out.append("{\n", 2);
            if (!n.children.empty()) {
                dump_tvdf_into(n.children, indent + 1, out);
                out.push_back('\n');
            }
            out.append(static_cast<size_t>(indent), '\t');
            out.push_back('}');
        } else {
            out.append("\"\t\t\"", 4);
            append_escaped_tvdf(out, n.scalar);
            out.push_back('"');
        }
    }
}

TvdfNode* tvdf_find(std::vector<TvdfNode>& nodes, std::string_view key) {
    for (auto& n : nodes) if (n.key == key) return &n;
    for (auto& n : nodes) if (iequals_ascii(n.key, key)) return &n;
    return nullptr;
}

TvdfNode& tvdf_ensure_section(std::vector<TvdfNode>& nodes, const char* key) {
    if (auto* existing = tvdf_find(nodes, key)) {
        if (!existing->is_block) {
            existing->is_block = true;
            existing->scalar.clear();
            existing->children.clear();
        }
        return *existing;
    }
    nodes.push_back(TvdfNode{key, true, {}, {}});
    return nodes.back();
}

TvdfNode& tvdf_ensure_section(std::vector<TvdfNode>& nodes, const std::string& key) {
    if (auto* existing = tvdf_find(nodes, key)) {
        if (!existing->is_block) {
            existing->is_block = true;
            existing->scalar.clear();
            existing->children.clear();
        }
        return *existing;
    }
    nodes.push_back(TvdfNode{key, true, {}, {}});
    return nodes.back();
}

void tvdf_set_scalar(std::vector<TvdfNode>& nodes, const char* key, const std::string& val) {
    if (auto* existing = tvdf_find(nodes, key)) {
        existing->is_block = false;
        existing->children.clear();
        existing->scalar = val;
        return;
    }
    nodes.push_back(TvdfNode{key, false, val, {}});
}

void backup_bytes_for_file(const fs::path& target, const void* data, size_t size) {
#ifndef _WIN32
    const std::string& base = target.native();
    std::string orig = base + ".orig.bak";
    // Atomic create-only O_EXCL saves a separate stat() syscall!
    int ofd = ::open(orig.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0644);
    if (ofd >= 0) {
        const uint8_t* ptr = static_cast<const uint8_t*>(data);
        size_t left = size;
        while (left > 0) {
            ssize_t n = ::write(ofd, ptr, left);
            if (n < 0) {
                if (errno == EINTR) continue;
                break;
            }
            ptr += static_cast<size_t>(n);
            left -= static_cast<size_t>(n);
        }
        ::close(ofd);
    }
    std::string bak = base + ".bak";
    write_file_bytes_direct(bak, data, size);
#else
    std::error_code ec;
    fs::path orig = target.parent_path() / (target.filename().string() + ".orig.bak");
    if (!fs::exists(orig, ec)) {
        write_file_bytes_direct(orig, data, size);
    }
    fs::path bak = target.parent_path() / (target.filename().string() + ".bak");
    write_file_bytes_direct(bak, data, size);
#endif
}

// Fast zero-DOM streaming scanner for localconfig.vdf -> UserLocalConfigStore/friends/PersonaName
std::optional<std::string> parse_persona_name_fast(const fs::path& localconfig) {
    std::string content;
    if (!read_file_to_string(localconfig, content)) return std::nullopt;
    std::string_view sv(content);
    if (sv.size() >= 3 && static_cast<uint8_t>(sv[0]) == 0xEF &&
        static_cast<uint8_t>(sv[1]) == 0xBB && static_cast<uint8_t>(sv[2]) == 0xBF) {
        sv.remove_prefix(3);
    }

    size_t pos = 0;
    std::string k_buf, v_buf, scratch;
    std::string_view tok, nxt;
    bool q = false, nq = false;

    while (next_tvdf_tok(sv, pos, false, nullptr, k_buf, tok, q) == VdfTokStatus::Ok) {
        if (!q && (tok == "{" || tok == "}")) continue;
        std::string_view k0 = tok;
        bool match_store = iequals_ascii(k0, "UserLocalConfigStore");
        if (next_tvdf_tok(sv, pos, false, nullptr, v_buf, nxt, nq) != VdfTokStatus::Ok) break;
        if (!nq && nxt == "{") {
            if (!match_store) { skip_tvdf_block(sv, pos, scratch); continue; }
            while (next_tvdf_tok(sv, pos, false, nullptr, k_buf, tok, q) == VdfTokStatus::Ok) {
                if (!q && tok == "}") break;
                if (!q && tok == "{") continue;
                bool match_friends = iequals_ascii(tok, "friends");
                if (next_tvdf_tok(sv, pos, false, nullptr, v_buf, nxt, nq) != VdfTokStatus::Ok) break;
                if (!nq && nxt == "{") {
                    if (!match_friends) { skip_tvdf_block(sv, pos, scratch); continue; }
                    while (next_tvdf_tok(sv, pos, false, nullptr, k_buf, tok, q) == VdfTokStatus::Ok) {
                        if (!q && tok == "}") break;
                        if (!q && tok == "{") continue;
                        bool match_pn = iequals_ascii(tok, "PersonaName");
                        if (next_tvdf_tok(sv, pos, false, nullptr, v_buf, nxt, nq) != VdfTokStatus::Ok) break;
                        if (!nq && nxt == "{") {
                            skip_tvdf_block(sv, pos, scratch);
                        } else if (!nq && nxt == "}") {
                            break;
                        } else if (match_pn) {
                            std::string_view t = trim_sv(nxt);
                            if (!t.empty()) return std::string(t);
                        }
                    }
                    return std::nullopt;
                } else if (!nq && nxt == "}") {
                    break;
                }
            }
            return std::nullopt;
        }
    }
    return std::nullopt;
}

struct LoginUserMeta {
    uint64_t account_id = 0;
    std::string persona;
    bool most_recent = false;
    int64_t timestamp = 0;
};

// Fast single-read zero-DOM streaming scanner for loginusers.vdf
std::vector<LoginUserMeta> parse_loginusers_fast(const fs::path& steam_root, int steam_root_fd = -1) {
    std::vector<LoginUserMeta> out;
    std::string content;
#ifndef _WIN32
    bool ok = (steam_root_fd >= 0)
                  ? read_openat_to_string(steam_root_fd, "config/loginusers.vdf", content)
                  : read_file_to_string(steam_root.native() + "/config/loginusers.vdf", content);
    if (!ok) return out;
#else
    (void)steam_root_fd;
    if (!read_file_to_string(steam_root / "config" / "loginusers.vdf", content)) return out;
#endif

    std::string_view sv(content);
    if (sv.size() >= 3 && static_cast<uint8_t>(sv[0]) == 0xEF &&
        static_cast<uint8_t>(sv[1]) == 0xBB && static_cast<uint8_t>(sv[2]) == 0xBF) {
        sv.remove_prefix(3);
    }

    out.reserve(4);
    size_t pos = 0;
    std::string k_buf, v_buf, scratch;
    std::string_view tok, nxt;
    bool q = false, nq = false;

    while (next_tvdf_tok(sv, pos, false, nullptr, k_buf, tok, q) == VdfTokStatus::Ok) {
        if (!q && (tok == "{" || tok == "}")) continue;
        bool is_users = iequals_ascii(tok, "users");
        if (next_tvdf_tok(sv, pos, false, nullptr, v_buf, nxt, nq) != VdfTokStatus::Ok) break;
        if (!nq && nxt == "{") {
            if (!is_users) { skip_tvdf_block(sv, pos, scratch); continue; }
            while (next_tvdf_tok(sv, pos, false, nullptr, k_buf, tok, q) == VdfTokStatus::Ok) {
                if (!q && tok == "}") break;
                if (!q && tok == "{") continue;
                uint64_t sid64 = 0;
                bool valid_id = is_all_digits(tok);
                if (valid_id) {
                    auto fc = std::from_chars(tok.data(), tok.data() + tok.size(), sid64);
                    valid_id = (fc.ec == std::errc{} && fc.ptr == tok.data() + tok.size() && sid64 > kSteamId64Base);
                }
                if (next_tvdf_tok(sv, pos, false, nullptr, v_buf, nxt, nq) != VdfTokStatus::Ok) break;
                if (!nq && nxt == "{") {
                    if (!valid_id) { skip_tvdf_block(sv, pos, scratch); continue; }
                    LoginUserMeta m;
                    m.account_id = sid64 - kSteamId64Base;
                    while (next_tvdf_tok(sv, pos, false, nullptr, k_buf, tok, q) == VdfTokStatus::Ok) {
                        if (!q && tok == "}") break;
                        if (!q && tok == "{") continue;
                        int field = 0;
                        if (iequals_ascii(tok, "PersonaName")) field = 1;
                        else if (iequals_ascii(tok, "MostRecent")) field = 2;
                        else if (iequals_ascii(tok, "Timestamp")) field = 3;

                        if (next_tvdf_tok(sv, pos, false, nullptr, v_buf, nxt, nq) != VdfTokStatus::Ok) break;
                        if (!nq && nxt == "{") {
                            skip_tvdf_block(sv, pos, scratch);
                        } else if (!nq && nxt == "}") {
                            break;
                        } else if (field == 1) {
                            std::string_view t = trim_sv(nxt);
                            m.persona.assign(t.data(), t.size());
                        } else if (field == 2) {
                            m.most_recent = (trim_sv(nxt) == "1");
                        } else if (field == 3) {
                            std::string_view t = trim_sv(nxt);
                            int64_t ts = 0;
                            auto fc = std::from_chars(t.data(), t.data() + t.size(), ts);
                            if (fc.ec == std::errc{}) m.timestamp = ts;
                        }
                    }
                    // Replace existing entry if same account_id appears twice
                    bool updated = false;
                    for (auto& ex : out) {
                        if (ex.account_id == m.account_id) {
                            ex = std::move(m);
                            updated = true;
                            break;
                        }
                    }
                    if (!updated) out.push_back(std::move(m));
                } else if (!nq && nxt == "}") {
                    break;
                }
            }
            break;
        }
    }
    return out;
}

std::vector<SteamUser> scan_users(const fs::path& steam_root, int steam_root_fd = -1, int userdata_fd = -1) {
    struct Ranked {
        bool recent = false;
        int64_t ts = 0;
        uint64_t id_num = 0;
        SteamUser user;
    };
    std::vector<Ranked> ranked;

#ifndef _WIN32
    std::string ud_str = steam_root.native() + "/userdata";
    int ufd = (userdata_fd >= 0)
                  ? userdata_fd
                  : ((steam_root_fd >= 0)
                         ? ::openat(steam_root_fd, "userdata", O_RDONLY | O_DIRECTORY | O_CLOEXEC)
                         : ::open(ud_str.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC));
    if (ufd < 0) return {};
    DIR* dp = ::fdopendir(ufd);
    if (!dp) {
        ::close(ufd);
        return {};
    }

    auto login_meta = parse_loginusers_fast(steam_root, steam_root_fd);
    ranked.reserve(4);

    std::string user_dir;
    user_dir.reserve(ud_str.size() + 32);

    while (struct dirent* ent = ::readdir(dp)) {
        const char* dn = ent->d_name;
        std::string_view name(dn);
        if (name.empty() || name == "0" || !is_all_digits(name)) continue;

        bool is_d = (ent->d_type == DT_DIR);
        if (ent->d_type == DT_UNKNOWN || ent->d_type == DT_LNK) {
            is_d = fstatat_is_dir(ufd, dn);
        }
        if (!is_d) continue;

        uint64_t id_num = 0;
        auto fc = std::from_chars(name.data(), name.data() + name.size(), id_num);
        if (fc.ec != std::errc{} || fc.ptr != name.data() + name.size()) continue;

        user_dir.assign(ud_str);
        user_dir.push_back('/');
        user_dir.append(name);

        Ranked r;
        r.id_num = id_num;
        std::string persona;
        for (const auto& lm : login_meta) {
            if (lm.account_id == id_num) {
                r.recent = lm.most_recent;
                r.ts = lm.timestamp;
                persona = lm.persona;
                break;
            }
        }
        if (persona.empty()) {
            std::string localcfg = user_dir + "/config/localconfig.vdf";
            if (auto pn = parse_persona_name_fast(localcfg)) {
                persona = std::move(*pn);
            } else {
                persona = "Steam User ";
                persona.append(name);
            }
        }
        std::string sc_path = user_dir + "/config/shortcuts.vdf";
        r.user = SteamUser{std::string(name), std::move(persona), fs::path(user_dir), fs::path(std::move(sc_path))};
        ranked.push_back(std::move(r));
    }
    ::closedir(dp);
#else
    (void)steam_root_fd;
    (void)userdata_fd;
    fs::path ud = steam_root / "userdata";
    std::error_code ec;
    if (!fs::is_directory(ud, ec)) return {};
    auto login_meta = parse_loginusers_fast(steam_root);
    ranked.reserve(4);

    for (auto it = fs::directory_iterator(ud, ec); !ec && it != fs::directory_iterator(); ++it) {
        if (!it->is_directory(ec)) continue;
        std::string name = it->path().filename().string();
        if (name.empty() || name == "0" || !is_all_digits(name)) continue;
        uint64_t id_num = 0;
        auto fc = std::from_chars(name.data(), name.data() + name.size(), id_num);
        if (fc.ec != std::errc{} || fc.ptr != name.data() + name.size()) continue;

        Ranked r;
        r.id_num = id_num;
        std::string persona;
        for (const auto& lm : login_meta) {
            if (lm.account_id == id_num) {
                r.recent = lm.most_recent;
                r.ts = lm.timestamp;
                persona = lm.persona;
                break;
            }
        }
        if (persona.empty()) {
            if (auto pn = parse_persona_name_fast(it->path() / "config" / "localconfig.vdf")) {
                persona = std::move(*pn);
            } else {
                persona = "Steam User " + name;
            }
        }
        r.user = SteamUser{std::move(name), std::move(persona), it->path(), it->path() / "config" / "shortcuts.vdf"};
        ranked.push_back(std::move(r));
    }
#endif

    std::sort(ranked.begin(), ranked.end(), [](const Ranked& a, const Ranked& b) {
        if (a.recent != b.recent) return a.recent > b.recent;
        if (a.ts != b.ts) return a.ts > b.ts;
        return a.id_num < b.id_num;
    });
    std::vector<SteamUser> out;
    out.reserve(ranked.size());
    for (auto& r : ranked) out.push_back(std::move(r.user));
    return out;
}

std::string shell_single_quote(std::string_view s) {
    std::string out;
    out.reserve(s.size() + 2);
    out.push_back('\'');
    for (char c : s) {
        if (c == '\'') out.append("'\\''");
        else out.push_back(c);
    }
    out.push_back('\'');
    return out;
}

std::string unquote_shell_value(std::string_view v) {
    std::string out;
    out.reserve(v.size());
    bool in_sq = false, in_dq = false;
    for (size_t i = 0; i < v.size(); ++i) {
        char c = v[i];
        if (c == '\\' && !in_sq && i + 1 < v.size()) {
            out.push_back(v[++i]);
        } else if (c == '\'' && !in_dq) {
            in_sq = !in_sq;
        } else if (c == '"' && !in_sq) {
            in_dq = !in_dq;
        } else {
            out.push_back(c);
        }
    }
    return out;
}

std::string extract_and_strip_env_var(std::string_view prefix, std::string_view var_name, std::string* extracted_val) {
    // Strip any existing VAR=... assignment(s) (single-quoted, double-quoted, or unquoted) and capture the last value.
    std::string out;
    out.reserve(prefix.size());
    size_t i = 0;
    const size_t n = prefix.size();
    while (i < n) {
        while (i < n && (prefix[i] == ' ' || prefix[i] == '\t')) ++i;
        if (i >= n) break;
        const size_t start = i;
        bool in_sq = false, in_dq = false;
        while (i < n) {
            char c = prefix[i];
            if (c == '\\' && !in_sq && i + 1 < n) { i += 2; continue; }
            if (c == '\'' && !in_dq) { in_sq = !in_sq; ++i; continue; }
            if (c == '"' && !in_sq) { in_dq = !in_dq; ++i; continue; }
            if (!in_sq && !in_dq && (c == ' ' || c == '\t')) break;
            ++i;
        }
        std::string_view tok = prefix.substr(start, i - start);
        if (tok.size() > var_name.size() &&
            tok.substr(0, var_name.size()) == var_name &&
            tok[var_name.size()] == '=') {
            if (extracted_val) {
                *extracted_val = unquote_shell_value(tok.substr(var_name.size() + 1));
            }
            continue;
        }
        if (!out.empty()) out.push_back(' ');
        out.append(tok);
    }
    return out;
}

std::string merge_launch_options(const std::string& existing, const std::optional<fs::path>& disc_path) {
    std::string_view opts = trim_sv(existing);
    auto mnt = needs_compat_mount(disc_path);

    std::string_view prefix, suffix;
    auto pos = opts.find("%command%");
    if (pos != std::string_view::npos) {
        prefix = trim_sv(opts.substr(0, pos));
        suffix = trim_sv(opts.substr(pos + 9));
    } else if (!opts.empty()) {
        suffix = opts;
    }

    // Preserve still-existing custom STEAM_COMPAT_MOUNTS entries while replacing stale/duplicate entries cleanly.
    std::string prev_mounts;
    std::string clean_prefix = extract_and_strip_env_var(prefix, "STEAM_COMPAT_MOUNTS", &prev_mounts);

    std::vector<std::string> mount_entries;
    if (!prev_mounts.empty()) {
        size_t mpos = 0;
        while (mpos <= prev_mounts.size()) {
            size_t colon = prev_mounts.find(':', mpos);
            std::string entry = (colon == std::string::npos)
                                    ? prev_mounts.substr(mpos)
                                    : prev_mounts.substr(mpos, colon - mpos);
            if (!entry.empty()) {
                std::error_code ec;
                // Keep existing custom mounts that still exist on disk; drop stale moved/removed paths.
                if (fs::exists(entry, ec) && !ec &&
                    std::find(mount_entries.begin(), mount_entries.end(), entry) == mount_entries.end()) {
                    mount_entries.push_back(std::move(entry));
                }
            }
            if (colon == std::string::npos) break;
            mpos = colon + 1;
        }
    }
    if (mnt) {
        std::string ms = mnt->string();
        if (std::find(mount_entries.begin(), mount_entries.end(), ms) == mount_entries.end()) {
            mount_entries.push_back(std::move(ms));
        }
    }

    std::string head;
    head.reserve(clean_prefix.size() + 64);
    if (clean_prefix.find("GOWC_NO_UPDATE=") == std::string::npos) {
        head.append("GOWC_NO_UPDATE=1");
    }
    if (!mount_entries.empty()) {
        std::string joined;
        for (size_t k = 0; k < mount_entries.size(); ++k) {
            if (k > 0) joined.push_back(':');
            joined.append(mount_entries[k]);
        }
        if (!head.empty()) head.push_back(' ');
        head.append("STEAM_COMPAT_MOUNTS=");
        head.append(shell_single_quote(joined));
    }
    if (!clean_prefix.empty()) {
        if (!head.empty()) head.push_back(' ');
        head.append(clean_prefix);
    }

    std::string result;
    result.reserve(head.size() + suffix.size() + 16);
    if (head.empty()) {
        result.append("%command%");
    } else {
        result.append(head);
        result.append(" %command%");
    }
    if (!suffix.empty()) {
        result.push_back(' ');
        result.append(suffix);
    }
    return result;
}

std::string merge_native_launch_options(const std::string& existing, const std::optional<fs::path>& disc_path) {
    std::string_view opts = trim_sv(existing);
    std::string_view prefix, suffix;
    auto pos = opts.find("%command%");
    if (pos != std::string_view::npos) {
        prefix = trim_sv(opts.substr(0, pos));
        suffix = trim_sv(opts.substr(pos + 9));
    } else if (!opts.empty()) {
        suffix = opts;
    }

    std::string clean_prefix = extract_and_strip_env_var(prefix, "GOWC_DISC", nullptr);
    clean_prefix = extract_and_strip_env_var(clean_prefix, "STEAM_COMPAT_MOUNTS", nullptr);

    std::string head;
    head.reserve(clean_prefix.size() + 128);
    if (clean_prefix.find("GOWC_NO_UPDATE=") == std::string::npos) {
        head.append("GOWC_NO_UPDATE=1");
    }
    if (disc_path && !disc_path->empty()) {
        if (!head.empty()) head.push_back(' ');
        head.append("GOWC_DISC=");
        head.append(shell_single_quote(disc_path->string()));
    }
    if (!clean_prefix.empty()) {
        if (!head.empty()) head.push_back(' ');
        head.append(clean_prefix);
    }

    std::string result;
    result.reserve(head.size() + suffix.size() + 16);
    if (head.empty()) {
        result.append("%command%");
    } else {
        result.append(head);
        result.append(" %command%");
    }
    if (!suffix.empty()) {
        result.push_back(' ');
        result.append(suffix);
    }
    return result;
}

}  // namespace

BvdfValue* BvdfDict::find(const std::string& key) {
    for (auto& [k, v] : entries) if (k == key) return &v;
    return nullptr;
}

const BvdfValue* BvdfDict::find(const std::string& key) const {
    for (const auto& [k, v] : entries) if (k == key) return &v;
    return nullptr;
}

BvdfValue* BvdfDict::find_ci(const std::string& key) {
    for (auto& [k, v] : entries) if (k == key) return &v;
    for (auto& [k, v] : entries) if (iequals_ascii(k, key)) return &v;
    return nullptr;
}

const BvdfValue* BvdfDict::find_ci(const std::string& key) const {
    for (const auto& [k, v] : entries) if (k == key) return &v;
    for (const auto& [k, v] : entries) if (iequals_ascii(k, key)) return &v;
    return nullptr;
}

void BvdfDict::set_canonical(const std::string& canonical_key, BvdfValue val) {
    for (auto& [k, v] : entries) {
        if (iequals_ascii(k, canonical_key)) {
            k = canonical_key;
            v = std::move(val);
            return;
        }
    }
    entries.emplace_back(canonical_key, std::move(val));
}

uint32_t compute_shortcut_appid(const std::string& exe, const std::string& app_name) {
    uint32_t crc = 0xFFFFFFFFu;
    crc = crc32_update(crc, reinterpret_cast<const uint8_t*>(exe.data()), exe.size());
    crc = crc32_update(crc, reinterpret_cast<const uint8_t*>(app_name.data()), app_name.size());
    return ((~crc) | 0x80000000u) & 0xFFFFFFFFu;
}

std::optional<BvdfDict> parse_shortcuts_vdf(const std::vector<uint8_t>& data, std::string* err) {
    BvdfDict root;
    if (data.empty()) return root;
    size_t pos = 0;
    if (!parse_bvdf_dict(data.data(), data.size(), pos, true, root, err)) return std::nullopt;
    return root;
}

std::vector<uint8_t> dump_shortcuts_vdf(const BvdfDict& root) {
    std::vector<uint8_t> out;
    out.reserve(calc_bvdf_size(root));
    write_bvdf_dict(root, out);
    return out;
}

std::optional<std::vector<TvdfNode>> parse_text_vdf(const std::string& text, bool strict, std::string* err) {
    std::string_view sv(text);
    if (sv.size() >= 3 && static_cast<uint8_t>(sv[0]) == 0xEF &&
        static_cast<uint8_t>(sv[1]) == 0xBB && static_cast<uint8_t>(sv[2]) == 0xBF) {
        sv.remove_prefix(3);
    }

    size_t pos = 0;
    std::string scratch;
    std::vector<TvdfNode> root;
    if (!parse_tvdf_block_streaming(sv, pos, strict, false, err, scratch, root)) {
        return std::nullopt;
    }
    if (strict) {
        std::string_view trailing;
        bool tq = false;
        VdfTokStatus st = next_tvdf_tok(sv, pos, true, err, scratch, trailing, tq);
        if (st != VdfTokStatus::Eof) {
            if (st == VdfTokStatus::Ok && err) *err = "Trailing tokens in text VDF";
            return std::nullopt;
        }
    }
    return root;
}

std::vector<SteamInstallation> detect_steam_installations(
    const std::optional<std::vector<std::pair<fs::path, bool>>>& search_roots) {
    std::vector<std::pair<fs::path, bool>> cands;
    if (search_roots) {
        cands = *search_roots;
    } else if (under_recomplauncher()) {
        return {};   // it makes the shortcuts itself
    } else {
#ifdef _WIN32
        HKEY hkey = nullptr;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", 0, KEY_READ, &hkey) == ERROR_SUCCESS) {
            wchar_t buf[MAX_PATH * 2];
            DWORD sz = sizeof(buf);
            DWORD type = 0;
            if (RegQueryValueExW(hkey, L"SteamPath", nullptr, &type, reinterpret_cast<LPBYTE>(buf), &sz) == ERROR_SUCCESS &&
                (type == REG_SZ || type == REG_EXPAND_SZ)) {
                cands.emplace_back(fs::path(buf), false);
            }
            RegCloseKey(hkey);
        }
        cands.emplace_back(fs::path("C:\\Program Files (x86)\\Steam"), false);
        cands.emplace_back(fs::path("C:\\Program Files\\Steam"), false);
#else
        std::string hs = get_home_dir().native();
        cands = {
            {fs::path(hs + "/.local/share/Steam"), false},
            {fs::path(hs + "/.steam/root"), false},
            {fs::path(hs + "/.steam/steam"), false},
            {fs::path(hs + "/.steam/debian-installation"), false},
            {fs::path(hs + "/.var/app/" + kFlatpakSteamAppId + "/.local/share/Steam"), true},
            {fs::path(hs + "/.var/app/" + kFlatpakSteamAppId + "/.steam/root"), true},
        };
#endif
    }

    std::vector<SteamInstallation> out;
    out.reserve(cands.size());
#ifndef _WIN32
    std::string probe;
    for (const auto& [root, is_fp] : cands) {
        char rbuf[PATH_MAX];
        if (!::realpath(root.c_str(), rbuf)) continue;
        std::string real_str(rbuf);

        bool dup = false;
        for (const auto& ex : out) {
            if (ex.root.native() == real_str) { dup = true; break; }
        }
        if (dup) continue;

        // Open userdata directly: if it exists, both proves looks_like_steam AND scans users in 1 open!
        probe.assign(real_str);
        probe.append("/userdata");
        int ufd = ::open(probe.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
        if (ufd >= 0) {
            fs::path real_p(std::move(real_str));
            auto users = scan_users(real_p, -1, ufd);  // takes ownership of ufd
            out.push_back(SteamInstallation{std::move(real_p), is_fp, std::move(users)});
            continue;
        }
        auto has_subdir = [&](const char* sub) -> bool {
            probe.assign(real_str);
            probe.push_back('/');
            probe.append(sub);
            return fast_is_dir_cstr(probe.c_str());
        };
        if (has_subdir("config") || has_subdir("steamapps") || has_subdir("SteamApps")) {
            out.push_back(SteamInstallation{fs::path(std::move(real_str)), is_fp, {}});
        }
    }
#else
    std::vector<std::string> seen;
    std::error_code ec;
    for (const auto& [root, is_fp] : cands) {
        if (!fs::is_directory(root, ec)) continue;
        fs::path real = fs::canonical(root, ec);
        if (ec) real = root;
        std::string key = real.string();
        if (std::find(seen.begin(), seen.end(), key) != seen.end()) continue;
        seen.push_back(std::move(key));
        bool looks_like_steam = fs::is_directory(real / "userdata", ec) ||
                                fs::is_directory(real / "config", ec) ||
                                fs::is_directory(real / "steamapps", ec) ||
                                fs::is_directory(real / "SteamApps", ec);
        if (!looks_like_steam) continue;
        out.push_back(SteamInstallation{real, is_fp, scan_users(real)});
    }
#endif
    return out;
}

bool is_steam_running() {
#ifdef _WIN32
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    bool found = false;
    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, L"steam.exe") == 0) {
                found = true;
                break;
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return found;
#else
    DIR* dp = ::opendir("/proc");
    if (!dp) return false;
    int pfd = ::dirfd(dp);
    char rel[32];
    char comm[16];
    bool found = false;

    while (struct dirent* ent = ::readdir(dp)) {
        const char* dn = ent->d_name;
        if (dn[0] < '0' || dn[0] > '9') continue;
        size_t len = 0;
        bool all_d = true;
        while (dn[len] != '\0') {
            if (dn[len] < '0' || dn[len] > '9') { all_d = false; break; }
            ++len;
        }
        if (!all_d || len == 0 || len + 6 >= sizeof(rel)) continue;
        std::memcpy(rel, dn, len);
        std::memcpy(rel + len, "/comm", 6);

        int fd = ::openat(pfd, rel, O_RDONLY | O_CLOEXEC);
        if (fd < 0) continue;
        ssize_t n = ::read(fd, comm, sizeof(comm));
        ::close(fd);
        if (n >= 5) {
            std::string_view sv = trim_sv(std::string_view(comm, static_cast<size_t>(n)));
            if (sv == "steam") {
                found = true;
                break;
            }
        }
    }
    ::closedir(dp);
    return found;
#endif
}

bool set_compat_tools(const fs::path& steam_root, const std::map<uint32_t, std::string>& mappings) {
    if (mappings.empty()) {
#ifndef _WIN32
        return fast_is_dir_cstr(steam_root.c_str());
#else
        std::error_code ec;
        return fs::is_directory(steam_root, ec);
#endif
    }

    fs::path cfg = steam_root / "config" / "config.vdf";
    std::vector<TvdfNode> nodes;
    std::error_code cfg_ec;
    const bool cfg_exists = fs::exists(cfg, cfg_ec);
    if (cfg_ec) return false;
    if (cfg_exists) {
        std::string raw_cfg;
        if (!read_file_to_string(cfg, raw_cfg)) return false;  // Do not clobber unreadable config.vdf
        auto parsed = parse_text_vdf(raw_cfg, true);
        if (!parsed) return false;
        nodes = std::move(*parsed);
        backup_bytes_for_file(cfg, raw_cfg.data(), raw_cfg.size());
    } else {
#ifndef _WIN32
        if (!fast_is_dir_cstr(steam_root.c_str())) return false;
#else
        std::error_code ec;
        if (!fs::is_directory(steam_root, ec)) return false;
#endif
    }

    auto* cur = &nodes;
    for (const char* sec : {"InstallConfigStore", "Software", "Valve", "Steam", "CompatToolMapping"}) {
        cur = &tvdf_ensure_section(*cur, sec).children;
    }

    for (const auto& [appid, tool] : mappings) {
        auto& entry = tvdf_ensure_section(*cur, std::to_string(appid)).children;
        tvdf_set_scalar(entry, "name", tool);
        tvdf_set_scalar(entry, "config", "");
        tvdf_set_scalar(entry, "priority", "250");
    }

    std::string serialized;
    serialized.reserve(estimate_tvdf_size(nodes, 0) + 16);
    dump_tvdf_into(nodes, 0, serialized);
    serialized.push_back('\n');
    return atomic_write_bytes(cfg, serialized.data(), serialized.size());
}

ShortcutResult add_gow_shortcuts(
    const SteamInstallation& install,
    const SteamUser& user,
    const fs::path& game_dir,
    const std::string& mode,
    const std::optional<std::string>& compat_tool,
    const std::optional<fs::path>& icons_dir,
    const std::optional<fs::path>& disc_path,
    bool allow_running,
    const std::optional<fs::path>& appimage_path,
    bool install_artwork,
    bool native_linux) {
    ShortcutResult res;
    res.shortcuts_vdf = user.shortcuts_vdf;

    if (!allow_running) {
        res.steam_running = is_steam_running();
        if (res.steam_running) {
            res.ok = false;
            res.error = "Steam is currently running. Close Steam first so it does not overwrite your settings.";
            return res;
        }
    }

    struct Spec {
        std::string app_name;
        fs::path exe;
        fs::path start_dir;
        const char* icon_file;
        const char* icon_stem;
    };
    std::vector<Spec> specs;
    specs.reserve(2);
    const bool is_native_appimage = (mode == "appimage");
    const bool is_self_launcher = (mode == "self");
#ifdef _WIN32
    constexpr bool is_windows = true;
#else
    constexpr bool is_windows = false;
#endif
    const bool skip_proton = is_windows || is_native_appimage || is_self_launcher;
    const bool is_native_game = (mode == "separate" && native_linux);
    const bool skip_compat_mapping = skip_proton || is_native_game;
    if (mode == "separate") {
        if (is_native_game) {
            specs.push_back({"God of War", game_dir / "gow1", game_dir, "gow1_256.png", "gow1"});
            specs.push_back({"God of War II", game_dir / "gow2", game_dir, "gow2_256.png", "gow2"});
        } else {
            specs.push_back({"God of War", game_dir / "gow1.exe", game_dir, "gow1_256.png", "gow1"});
            specs.push_back({"God of War II", game_dir / "gow2.exe", game_dir, "gow2_256.png", "gow2"});
        }
    } else if (mode == "launcher") {
        specs.push_back({"God of War Collection", game_dir / "gamesel.exe", game_dir, "gamesel_256.png", "gamesel"});
    } else if (mode == "self") {
        fs::path self_exe = appimage_path ? *appimage_path : get_executable_path();
        if (self_exe.empty()) {
            res.ok = false;
            res.error = "Unable to determine launcher executable path.";
            return res;
        }
        specs.push_back({"God of War Collection", self_exe, self_exe.parent_path(), "gamesel_256.png", "gamesel"});
    } else if (mode == "appimage") {
        if (install.is_flatpak) {
            res.ok = false;
            res.error = "Flatpak Steam cannot launch host AppImages directly. Use 'GoW I & II Separate' or 'Collection (gamesel.exe)'.";
            return res;
        }
        if (!appimage_path) {
            res.ok = false;
            res.error = "Cannot add AppImage shortcut because the launcher is not running from an AppImage.";
            return res;
        }
        specs.push_back({"God of War Collection", *appimage_path, appimage_path->parent_path(), "gamesel_256.png", "gamesel"});
    } else {
        res.ok = false;
        res.error = "Unsupported shortcut mode: " + mode;
        return res;
    }

    BvdfDict vdf_root;
    std::error_code ex_ec;
    const bool vdf_exists = fs::exists(user.shortcuts_vdf, ex_ec);
    if (ex_ec) {
        res.ok = false;
        res.error = "Unable to access shortcuts.vdf: " + ex_ec.message();
        return res;
    }
    if (vdf_exists) {
        std::vector<uint8_t> raw_vdf;
        if (!read_file_to_bytes(user.shortcuts_vdf, raw_vdf)) {
            res.ok = false;
            res.error = "Failed to read existing shortcuts.vdf (check permissions).";
            return res;
        }
        backup_bytes_for_file(user.shortcuts_vdf, raw_vdf.data(), raw_vdf.size());
        if (!raw_vdf.empty()) {
            std::string perr;
            auto parsed = parse_shortcuts_vdf(raw_vdf, &perr);
            if (!parsed) {
                res.ok = false;
                res.error = "Failed to parse existing shortcuts.vdf: " + perr;
                return res;
            }
            vdf_root = std::move(*parsed);
        }
    }

    BvdfValue* sc_val = vdf_root.find_ci("shortcuts");
    if (!sc_val || !std::holds_alternative<BvdfDict>(*sc_val)) {
        vdf_root.set_canonical("shortcuts", BvdfDict{});
        sc_val = vdf_root.find_ci("shortcuts");
    }
    auto& sc_map = std::get<BvdfDict>(*sc_val);

    std::optional<AppPaths> lazy_app_paths;
    std::string icons_base;
    if (icons_dir) {
        icons_base = icons_dir->string();
    }

    for (const auto& sp : specs) {
        std::string exe_raw = sp.exe.string();
        std::string exe_str;
        exe_str.reserve(exe_raw.size() + 2);
        exe_str.push_back('"');
        exe_str.append(exe_raw);
        exe_str.push_back('"');

        std::string start_raw = sp.start_dir.string();
        std::string start_str;
        start_str.reserve(start_raw.size() + 2);
        start_str.push_back('"');
        start_str.append(start_raw);
        start_str.push_back('"');

        std::string icon_str;
        if (icons_dir) {
#ifndef _WIN32
            std::string cand = icons_base + "/" + sp.icon_file;
            if (fast_is_file_cstr(cand.c_str())) icon_str = std::move(cand);
#else
            std::error_code ec;
            fs::path cand = *icons_dir / sp.icon_file;
            if (fs::is_regular_file(cand, ec)) icon_str = cand.string();
#endif
        }
        if (icon_str.empty()) {
            if (!lazy_app_paths) lazy_app_paths = get_paths();
            if (auto found = get_icon_path(sp.icon_stem, *lazy_app_paths)) icon_str = found->string();
        }

        uint32_t unsigned_id = compute_shortcut_appid(exe_str, sp.app_name);
        int32_t signed_id = static_cast<int32_t>(unsigned_id);

        auto same_exe_path = [](std::string_view a, std::string_view b) -> bool {
#ifdef _WIN32
            if (a.size() != b.size()) return false;
            for (size_t i = 0; i < a.size(); ++i) {
                char ca = (a[i] == '/') ? '\\' : ascii_lower(a[i]);
                char cb = (b[i] == '/') ? '\\' : ascii_lower(b[i]);
                if (ca != cb) return false;
            }
            return true;
#else
            return a == b;
#endif
        };

        BvdfDict* matched = nullptr;
        for (auto& [k, v] : sc_map.entries) {
            auto* d = std::get_if<BvdfDict>(&v);
            if (!d) continue;
            auto* ex_v = d->find_ci("Exe");
            if (ex_v && std::holds_alternative<std::string>(*ex_v)) {
                if (same_exe_path(strip_quotes_sv(std::get<std::string>(*ex_v)), exe_raw)) {
                    matched = d;
                    break;
                }
            }
        }
        if (!matched && (is_native_appimage || is_self_launcher)) {
            // Match prior versioned AppImage / standalone launcher shortcuts in-place to prevent duplicates.
            for (auto& [k, v] : sc_map.entries) {
                auto* d = std::get_if<BvdfDict>(&v);
                if (!d) continue;
                auto* ex_v = d->find_ci("Exe");
                auto* nm_v = d->find_ci("AppName");
                if (!ex_v || !std::holds_alternative<std::string>(*ex_v)) continue;
                std::string_view ex_sv = strip_quotes_sv(std::get<std::string>(*ex_v));
                bool is_prior_launcher = false;
                if (is_native_appimage) {
                    is_prior_launcher = ends_with_ci_ascii(ex_sv, ".appimage");
                } else {
                    size_t slash = ex_sv.find_last_of("/\\");
                    std::string_view fname = (slash == std::string_view::npos) ? ex_sv : ex_sv.substr(slash + 1);
                    is_prior_launcher = ends_with_ci_ascii(fname, ".exe") &&
                                        (icontains_ascii(fname, "gowc-launcher") ||
                                         icontains_ascii(fname, "god_of_war_collection_launcher"));
                }
                if (!is_prior_launcher) continue;
                bool name_matches = (nm_v && std::holds_alternative<std::string>(*nm_v) &&
                                     iequals_ascii(std::get<std::string>(*nm_v), sp.app_name));
                bool tag_matches = false;
                if (auto* tv = d->find_ci("tags"); tv && std::holds_alternative<BvdfDict>(*tv)) {
                    for (const auto& [tk, tval] : std::get<BvdfDict>(*tv).entries) {
                        if (std::holds_alternative<std::string>(tval) &&
                            iequals_ascii(std::get<std::string>(tval), kGowTagName)) {
                            tag_matches = true;
                            break;
                        }
                    }
                }
                if (name_matches || tag_matches) {
                    matched = d;
                    break;
                }
            }
        }

        if (matched) {
            std::string existing_lo;
            if (auto* lo = matched->find_ci("LaunchOptions"); lo && std::holds_alternative<std::string>(*lo)) {
                existing_lo = std::get<std::string>(*lo);
            }
            std::string launch_opts = skip_proton
                                          ? existing_lo
                                          : (is_native_game ? merge_native_launch_options(existing_lo, disc_path)
                                                            : merge_launch_options(existing_lo, disc_path));
            matched->set_canonical("appid", signed_id);
            matched->set_canonical("AppName", sp.app_name);
            matched->set_canonical("Exe", exe_str);
            matched->set_canonical("StartDir", start_str);
            if (!icon_str.empty()) matched->set_canonical("icon", icon_str);
            matched->set_canonical("LaunchOptions", std::move(launch_opts));
            matched->set_canonical("AllowDesktopConfig", int32_t(1));
            matched->set_canonical("AllowOverlay", int32_t(1));
        } else {
            int max_idx = -1;
            for (const auto& [k, _] : sc_map.entries) {
                if (is_all_digits(k)) {
                    int idx_val = 0;
                    auto fc = std::from_chars(k.data(), k.data() + k.size(), idx_val);
                    if (fc.ec == std::errc{}) max_idx = std::max(max_idx, idx_val);
                }
            }
            std::string next_key = std::to_string(max_idx + 1);
            BvdfDict tags;
            tags.entries.emplace_back("0", std::string(kGowTagName));
            std::string launch_opts = skip_proton
                                          ? std::string()
                                          : (is_native_game ? merge_native_launch_options("", disc_path)
                                                            : merge_launch_options("", disc_path));

            BvdfDict entry;
            entry.entries.reserve(17);
            entry.entries.emplace_back("appid", signed_id);
            entry.entries.emplace_back("AppName", sp.app_name);
            entry.entries.emplace_back("Exe", std::move(exe_str));
            entry.entries.emplace_back("StartDir", std::move(start_str));
            entry.entries.emplace_back("icon", icon_str);
            entry.entries.emplace_back("ShortcutPath", std::string());
            entry.entries.emplace_back("LaunchOptions", std::move(launch_opts));
            entry.entries.emplace_back("IsHidden", int32_t(0));
            entry.entries.emplace_back("AllowDesktopConfig", int32_t(1));
            entry.entries.emplace_back("AllowOverlay", int32_t(1));
            entry.entries.emplace_back("OpenVR", int32_t(0));
            entry.entries.emplace_back("Devkit", int32_t(0));
            entry.entries.emplace_back("DevkitGameID", std::string());
            entry.entries.emplace_back("DevkitOverrideAppID", int32_t(0));
            entry.entries.emplace_back("LastPlayTime", int32_t(0));
            entry.entries.emplace_back("FlatpakAppID", std::string());
            entry.entries.emplace_back("tags", std::move(tags));
            sc_map.entries.emplace_back(std::move(next_key), std::move(entry));
        }

        res.added_or_updated.push_back(sp.app_name);
        res.app_ids[sp.app_name] = unsigned_id;

        if (install_artwork) {
            fs::path grid_dir = user.userdata_dir / "config" / "grid";
            std::optional<fs::path> ip = icon_str.empty() ? std::nullopt : std::optional<fs::path>(fs::path(icon_str));
            auto files = generate_steam_grid_artwork(grid_dir, unsigned_id, sp.app_name, ip);
            res.artwork_files.insert(res.artwork_files.end(), files.begin(), files.end());
        }
    }

    auto payload = dump_shortcuts_vdf(vdf_root);
    if (!atomic_write_bytes(user.shortcuts_vdf, payload.data(), payload.size())) {
        res.ok = false;
        res.error = "Failed to write shortcuts.vdf";
        return res;
    }

    if (!skip_compat_mapping) {
        std::string tool = compat_tool && !compat_tool->empty() ? *compat_tool : kDefaultCompatTool;
        std::map<uint32_t, std::string> mappings;
        for (const auto& [name, aid] : res.app_ids) mappings[aid] = tool;
        if (set_compat_tools(install.root, mappings)) {
            res.compat_tool_applied = std::move(tool);
        } else {
            res.compat_tool_error = "Shortcut added, but could not update Steam config.vdf Proton mapping (" + tool + ").";
        }
    }

    res.ok = true;
    return res;
}

}  // namespace gowc
