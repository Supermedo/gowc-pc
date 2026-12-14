// SuperMedo God of War Collection PC - PC harness (no PS3 counterpart): raw device input injection.
//
// Injects keyboard keys and XInput controller state BEFORE src/platform/input_bindings.cpp and
// src/platform/pc_menu.cpp so bindings, rebinding, button-icon device tracking, the F1 controls screen,
// and gamesel's menus can be exercised end-to-end.
//
// Semantics relative to input_mode (script_only) and window focus:
//   - Physical keyboard and physical XInput controller are blocked when script_only is true, and the
//     physical keyboard also requires the game window to have focus.
//   - Harness-injected raw keyboard and XInput inputs are ALWAYS delivered while the harness is enabled,
//     even when script_only is true and even when the game window is unfocused (off-screen gamescope).
//   - When the harness is disabled (GOWC_HARNESS unset), every hook returns immediately with no effect.
#ifdef _WIN32
#include <winsock2.h>
#include <windows.h>
#include <xinput.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

#include "platform/harness/harness.h"
#include "platform/harness/internal.h"
#include "platform/harness/json.h"
#include "platform/input_bindings.h"

namespace gowc::harness {
namespace {

namespace bindings = gowc::platform::bindings;

// ---------------------------------------------------------------- fast-path atomics (trivially destructible)
// Checked on every port-0 pad read and key query; zero locks when idle or harness is off.
std::atomic<bool> g_any_injected{false};
std::atomic<bool> g_has_active_keys{false};
std::atomic<uint64_t> g_active_key_bits[4] = {};

struct XpadSnapshot {
    bool active = false;
    uint16_t buttons = 0;
    bool has_lt = false, has_rt = false;
    uint8_t lt = 0, rt = 0;
    bool has_lx = false, has_ly = false, has_rx = false, has_ry = false;
    int16_t lx = 0, ly = 0, rx = 0, ry = 0;
};

// Updated and read solely on the game thread inside cellPadGetData(0, ...).
XpadSnapshot g_active_xpad{};

// ---------------------------------------------------------------- bitset helpers for 256 VK codes
inline void vk_set(uint64_t bits[4], uint8_t vk) { bits[vk >> 6] |= (uint64_t(1) << (vk & 63)); }
inline void vk_clear(uint64_t bits[4], uint8_t vk) { bits[vk >> 6] &= ~(uint64_t(1) << (vk & 63)); }
inline bool vk_test(const uint64_t bits[4], uint8_t vk) { return (bits[vk >> 6] & (uint64_t(1) << (vk & 63))) != 0; }
inline bool vk_any(const uint64_t bits[4]) { return (bits[0] | bits[1] | bits[2] | bits[3]) != 0; }

// ---------------------------------------------------------------- step & state structs
struct KeyStep {
    bool flips = false;
    bool ms = false;
    uint32_t from = 0;
    uint32_t count = 1;
    std::vector<uint8_t> vks;
};

struct PendingKeyBatch {
    bool replace = false;
    std::vector<KeyStep> steps;
};

struct XpadStep {
    bool flips = false;
    bool ms = false;
    uint32_t from = 0;
    uint32_t count = 1;
    uint16_t buttons = 0;
    bool has_lt = false, has_rt = false;
    uint8_t lt = 0, rt = 0;
    bool has_lx = false, has_ly = false, has_rx = false, has_ry = false;
    int16_t lx = 0, ly = 0, rx = 0, ry = 0;

    bool has_any() const {
        return buttons != 0 || has_lt || has_rt || has_lx || has_ly || has_rx || has_ry;
    }
};

struct PendingXpadBatch {
    bool replace = false;
    std::vector<XpadStep> steps;
};

// Immortal heap state (same pattern as harness.cpp RuntimeState so atexit never destroys a locked mutex).
struct InjectState {
    std::mutex mx;

    uint64_t held_keys[4] = {};
    std::vector<KeyStep> active_key_steps;
    std::vector<PendingKeyBatch> pending_key_batches;

    XpadSnapshot held_xpad{};
    std::vector<XpadStep> active_xpad_steps;
    std::vector<PendingXpadBatch> pending_xpad_batches;
};

InjectState& inject_state() {
    static InjectState* const s = new InjectState();
    return *s;
}

bool has_any_work_locked(const InjectState& s) {
    return vk_any(s.held_keys) || !s.active_key_steps.empty() || !s.pending_key_batches.empty() ||
           s.held_xpad.active || !s.active_xpad_steps.empty() || !s.pending_xpad_batches.empty();
}

// ---------------------------------------------------------------- string & token helpers
std::string_view trim_sv(std::string_view sv) {
    while (!sv.empty() && (sv.front() == ' ' || sv.front() == '\t' || sv.front() == '\r' || sv.front() == '\n'))
        sv.remove_prefix(1);
    while (!sv.empty() && (sv.back() == ' ' || sv.back() == '\t' || sv.back() == '\r' || sv.back() == '\n'))
        sv.remove_suffix(1);
    return sv;
}

bool ieq(std::string_view a, const char* b) {
    const size_t n = std::strlen(b);
    if (a.size() != n) return false;
    for (size_t i = 0; i < n; ++i)
        if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i])))
            return false;
    return true;
}

bool parse_vk_number(std::string_view s, uint8_t& out) {
    if (s.empty()) return false;
    int64_t v = 0;
    if (!parse_i64_str(s, v)) return false;
    if (v < 1 || v > 254) return false;
    out = uint8_t(v);
    return true;
}

// Parse a key name or virtual-key code into a Windows VK code (1..254).
// Single digits "0".."9" map to the digit keys ('0'..'9', 0x30..0x39), matching input_bindings.cpp.
// Numeric VK codes use "#112", "0x70", "vk112", "vk_0x70", or a 2+ digit decimal string ("112").
bool parse_key_token(std::string_view raw, uint8_t& vk_out, std::string& err) {
    const std::string_view tok = trim_sv(raw);
    if (tok.empty()) {
        err = "empty key name";
        return false;
    }

    // Explicit VK code prefixes: "#112", "#0x70", "0x70", "vk112", "vk_112", "vk:112"
    if (tok[0] == '#') {
        if (parse_vk_number(tok.substr(1), vk_out)) return true;
        err = "invalid virtual-key code: " + std::string(tok);
        return false;
    }
    if (tok.size() > 2 && tok[0] == '0' && (tok[1] == 'x' || tok[1] == 'X')) {
        if (parse_vk_number(tok, vk_out)) return true;
        err = "invalid hex virtual-key code: " + std::string(tok);
        return false;
    }
    if (tok.size() > 2 && (tok[0] == 'v' || tok[0] == 'V') && (tok[1] == 'k' || tok[1] == 'K')) {
        std::string_view rest = tok.substr(2);
        if (!rest.empty() && (rest[0] == '_' || rest[0] == ':')) rest.remove_prefix(1);
        if (parse_vk_number(rest, vk_out)) return true;
        err = "invalid virtual-key code: " + std::string(tok);
        return false;
    }

    // Single ASCII character
    if (tok.size() == 1) {
        const unsigned char c = static_cast<unsigned char>(tok[0]);
        if (c >= 'a' && c <= 'z') { vk_out = uint8_t(c - 'a' + 'A'); return true; }
        if (c >= 'A' && c <= 'Z') { vk_out = uint8_t(c); return true; }
        if (c >= '0' && c <= '9') { vk_out = uint8_t(c); return true; }
        switch (c) {
        case ';': vk_out = VK_OEM_1; return true;
        case '/': vk_out = VK_OEM_2; return true;
        case '`': vk_out = VK_OEM_3; return true;
        case '[': vk_out = VK_OEM_4; return true;
        case '\\': vk_out = VK_OEM_5; return true;
        case ']': vk_out = VK_OEM_6; return true;
        case '\'': vk_out = VK_OEM_7; return true;
        case ',': vk_out = VK_OEM_COMMA; return true;
        case '.': vk_out = VK_OEM_PERIOD; return true;
        case '-': vk_out = VK_OEM_MINUS; return true;
        case '=': vk_out = VK_OEM_PLUS; return true;
        default: break;
        }
    }

    // Multi-digit pure decimal string -> numeric VK code (10..254)
    if (tok.size() >= 2) {
        bool all_digits = true;
        for (char c : tok) {
            if (c < '0' || c > '9') { all_digits = false; break; }
        }
        if (all_digits) {
            if (parse_vk_number(tok, vk_out)) return true;
            err = "virtual-key code out of range (1..254): " + std::string(tok);
            return false;
        }
    }

    // Function keys F1..F24
    if ((tok[0] == 'f' || tok[0] == 'F') && tok.size() >= 2 && tok.size() <= 3) {
        int64_t fn = 0;
        if (parse_i64_str(tok.substr(1), fn) && fn >= 1 && fn <= 24) {
            vk_out = uint8_t(VK_F1 + fn - 1);
            return true;
        }
    }

    // Named keys & friendly aliases
    static const struct { const char* name; uint8_t vk; } kAliases[] = {
        {"space", VK_SPACE},
        {"enter", VK_RETURN}, {"return", VK_RETURN},
        {"bksp", VK_BACK}, {"backspace", VK_BACK}, {"back", VK_BACK},
        {"tab", VK_TAB},
        {"esc", VK_ESCAPE}, {"escape", VK_ESCAPE},
        {"up", VK_UP}, {"down", VK_DOWN}, {"left", VK_LEFT}, {"right", VK_RIGHT},
        {"shift", VK_SHIFT},
        {"lshift", VK_LSHIFT}, {"left_shift", VK_LSHIFT}, {"l_shift", VK_LSHIFT},
        {"rshift", VK_RSHIFT}, {"right_shift", VK_RSHIFT}, {"r_shift", VK_RSHIFT},
        {"ctrl", VK_CONTROL}, {"control", VK_CONTROL},
        {"lctrl", VK_LCONTROL}, {"lcontrol", VK_LCONTROL}, {"left_ctrl", VK_LCONTROL}, {"l_ctrl", VK_LCONTROL},
        {"rctrl", VK_RCONTROL}, {"rcontrol", VK_RCONTROL}, {"right_ctrl", VK_RCONTROL}, {"r_ctrl", VK_RCONTROL},
        {"alt", VK_MENU}, {"menu", VK_MENU},
        {"lalt", VK_LMENU}, {"lmenu", VK_LMENU}, {"left_alt", VK_LMENU}, {"l_alt", VK_LMENU},
        {"ralt", VK_RMENU}, {"rmenu", VK_RMENU}, {"right_alt", VK_RMENU}, {"r_alt", VK_RMENU},
        {"caps", VK_CAPITAL}, {"capslock", VK_CAPITAL}, {"caps_lock", VK_CAPITAL},
        {"ins", VK_INSERT}, {"insert", VK_INSERT},
        {"del", VK_DELETE}, {"delete", VK_DELETE},
        {"home", VK_HOME}, {"end", VK_END},
        {"pgup", VK_PRIOR}, {"pageup", VK_PRIOR}, {"page_up", VK_PRIOR}, {"prior", VK_PRIOR},
        {"pgdn", VK_NEXT}, {"pagedown", VK_NEXT}, {"page_down", VK_NEXT}, {"next", VK_NEXT},
        {"comma", VK_OEM_COMMA}, {"period", VK_OEM_PERIOD}, {"dot", VK_OEM_PERIOD},
        {"semicolon", VK_OEM_1}, {"slash", VK_OEM_2},
        {"grave", VK_OEM_3}, {"backtick", VK_OEM_3}, {"tilde", VK_OEM_3},
        {"lbracket", VK_OEM_4}, {"left_bracket", VK_OEM_4},
        {"backslash", VK_OEM_5},
        {"rbracket", VK_OEM_6}, {"right_bracket", VK_OEM_6},
        {"quote", VK_OEM_7}, {"apostrophe", VK_OEM_7},
        {"minus", VK_OEM_MINUS}, {"dash", VK_OEM_MINUS},
        {"equals", VK_OEM_PLUS}, {"equal", VK_OEM_PLUS}, {"plus", VK_OEM_PLUS},
        {"mouse1", VK_LBUTTON}, {"lbutton", VK_LBUTTON},
        {"mouse2", VK_RBUTTON}, {"rbutton", VK_RBUTTON},
        {"mouse3", VK_MBUTTON}, {"mbutton", VK_MBUTTON},
        {"mouse4", VK_XBUTTON1}, {"xbutton1", VK_XBUTTON1},
        {"mouse5", VK_XBUTTON2}, {"xbutton2", VK_XBUTTON2},
        {"num0", VK_NUMPAD0}, {"numpad0", VK_NUMPAD0},
        {"num1", VK_NUMPAD1}, {"numpad1", VK_NUMPAD1},
        {"num2", VK_NUMPAD2}, {"numpad2", VK_NUMPAD2},
        {"num3", VK_NUMPAD3}, {"numpad3", VK_NUMPAD3},
        {"num4", VK_NUMPAD4}, {"numpad4", VK_NUMPAD4},
        {"num5", VK_NUMPAD5}, {"numpad5", VK_NUMPAD5},
        {"num6", VK_NUMPAD6}, {"numpad6", VK_NUMPAD6},
        {"num7", VK_NUMPAD7}, {"numpad7", VK_NUMPAD7},
        {"num8", VK_NUMPAD8}, {"numpad8", VK_NUMPAD8},
        {"num9", VK_NUMPAD9}, {"numpad9", VK_NUMPAD9},
        {"num+", VK_ADD}, {"numadd", VK_ADD}, {"add", VK_ADD},
        {"num-", VK_SUBTRACT}, {"numsub", VK_SUBTRACT}, {"subtract", VK_SUBTRACT},
        {"num*", VK_MULTIPLY}, {"nummul", VK_MULTIPLY}, {"multiply", VK_MULTIPLY},
        {"num/", VK_DIVIDE}, {"numdiv", VK_DIVIDE}, {"divide", VK_DIVIDE},
        {"num.", VK_DECIMAL}, {"numdec", VK_DECIMAL}, {"decimal", VK_DECIMAL},
    };
    for (const auto& a : kAliases) {
        if (ieq(tok, a.name)) {
            vk_out = a.vk;
            return true;
        }
    }

    // Fallback to bindings::key_from_name
    const std::string copy(tok);
    const uint16_t k = bindings::key_from_name(copy.c_str());
    if (k >= 1 && k <= 254) {
        vk_out = uint8_t(k);
        return true;
    }

    err = "unknown key: " + copy;
    return false;
}

bool parse_key_json_elem(const JsonValue& v, std::vector<uint8_t>& out, std::string& err) {
    if (v.is_int() || v.is_uint()) {
        int64_t iv = 0;
        if (!json_to_i64(v, iv) || iv < 1 || iv > 254) {
            err = "virtual-key code must be between 1 and 254";
            return false;
        }
        out.push_back(uint8_t(iv));
        return true;
    }
    if (v.is_string()) {
        // Allow comma-separated list in a single string too (e.g. "W,LShift"), unless the string is "," itself.
        if (v.s == ",") {
            out.push_back(VK_OEM_COMMA);
            return true;
        }
        std::string_view sv(v.s);
        size_t pos = 0;
        while (pos <= sv.size()) {
            const size_t comma = sv.find(',', pos);
            const std::string_view part = comma == std::string_view::npos ? sv.substr(pos) : sv.substr(pos, comma - pos);
            uint8_t vk = 0;
            if (!parse_key_token(part, vk, err)) return false;
            out.push_back(vk);
            if (comma == std::string_view::npos) break;
            pos = comma + 1;
        }
        return true;
    }
    err = "key must be a string name or integer virtual-key code";
    return false;
}

bool parse_keys_arg(const JsonValue* root, std::vector<uint8_t>& out, bool& present, std::string& err) {
    out.clear();
    present = false;
    if (!root) return true;
    const JsonValue* kv = root->find("keys");
    if (!kv || kv->is_null()) kv = root->find("key");
    if (!kv || kv->is_null()) return true;
    present = true;
    if (kv->is_array()) {
        for (const auto& elem : kv->arr) {
            if (!parse_key_json_elem(elem, out, err)) return false;
        }
        return true;
    }
    return parse_key_json_elem(*kv, out, err);
}

// Parse a timing header "[f|t]N[+M]:" from a script.
bool parse_step_header(const char*& p, bool& flips, bool& ms, uint32_t& from, uint32_t& count, std::string& err) {
    flips = false;
    ms = false;
    if (*p == 'f' || *p == 'F') { flips = true; ++p; }
    else if (*p == 't' || *p == 'T') { ms = true; ++p; }

    if (*p < '0' || *p > '9') {
        err = "expected step start number";
        return false;
    }
    char* e = nullptr;
    const unsigned long start_v = std::strtoul(p, &e, 10);
    if (!e || e == p) {
        err = "invalid step start number";
        return false;
    }
    from = uint32_t(start_v);
    count = 1;
    if (*e == '+') {
        ++e;
        if (*e < '0' || *e > '9') {
            err = "expected duration after '+'";
            return false;
        }
        char* e2 = nullptr;
        const unsigned long dur_v = std::strtoul(e, &e2, 10);
        if (!e2 || e2 == e || dur_v == 0) {
            err = "step duration must be >= 1";
            return false;
        }
        count = uint32_t(dur_v);
        e = e2;
    }
    if (*e != ':') {
        err = "expected ':' after step timing";
        return false;
    }
    p = e + 1;
    return true;
}

bool parse_key_script(const char* p, std::vector<KeyStep>& out, std::string& err) {
    out.clear();
    if (!p) return true;
    while (*p) {
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n' || *p == ';') ++p;
        if (!*p) break;
        if (*p == '#') {
            while (*p && *p != '\r' && *p != '\n' && *p != ';') ++p;
            continue;
        }
        KeyStep st{};
        if (!parse_step_header(p, st.flips, st.ms, st.from, st.count, err)) return false;

        while (*p && *p != ';' && *p != '\r' && *p != '\n') {
            while (*p == ' ' || *p == '\t') ++p;
            // '#' followed by a digit is a '#<vk>' key code (e.g. '#112'); otherwise it starts a comment.
            if (*p == '#' && !(p[1] >= '0' && p[1] <= '9')) {
                while (*p && *p != ';' && *p != '\r' && *p != '\n') ++p;
                break;
            }
            if (!*p || *p == ';' || *p == '\r' || *p == '\n') break;
            const char* b = p;
            if (*p == '#') ++p;
            while (*p && *p != ',' && *p != ';' && *p != '\r' && *p != '\n' && *p != ' ' && *p != '\t' && *p != '#') ++p;
            uint8_t vk = 0;
            if (!parse_key_token(std::string_view(b, size_t(p - b)), vk, err)) return false;
            st.vks.push_back(vk);
            while (*p == ' ' || *p == '\t') ++p;
            if (*p == '#') {
                while (*p && *p != ';' && *p != '\r' && *p != '\n') ++p;
                break;
            }
            if (*p == ',') ++p;
        }
        if (st.vks.empty()) {
            err = "key script step has no keys";
            return false;
        }
        out.push_back(std::move(st));
        if (*p == ';' || *p == '\r' || *p == '\n') ++p;
    }
    return true;
}

// ---------------------------------------------------------------- XInput token & script parsing
struct XpadButtonDef {
    const char* name;
    uint16_t bit;
};

constexpr XpadButtonDef kXpadCanonicalButtons[] = {
    {"a", XINPUT_GAMEPAD_A},
    {"b", XINPUT_GAMEPAD_B},
    {"x", XINPUT_GAMEPAD_X},
    {"y", XINPUT_GAMEPAD_Y},
    {"lb", XINPUT_GAMEPAD_LEFT_SHOULDER},
    {"rb", XINPUT_GAMEPAD_RIGHT_SHOULDER},
    {"ls", XINPUT_GAMEPAD_LEFT_THUMB},
    {"rs", XINPUT_GAMEPAD_RIGHT_THUMB},
    {"menu", XINPUT_GAMEPAD_START},
    {"view", XINPUT_GAMEPAD_BACK},
    {"up", XINPUT_GAMEPAD_DPAD_UP},
    {"down", XINPUT_GAMEPAD_DPAD_DOWN},
    {"left", XINPUT_GAMEPAD_DPAD_LEFT},
    {"right", XINPUT_GAMEPAD_DPAD_RIGHT},
};

bool parse_xpad_button_bit(std::string_view tok, uint16_t& bit_out) {
    static const XpadButtonDef kAll[] = {
        {"a", XINPUT_GAMEPAD_A},
        {"b", XINPUT_GAMEPAD_B},
        {"x", XINPUT_GAMEPAD_X},
        {"y", XINPUT_GAMEPAD_Y},
        {"lb", XINPUT_GAMEPAD_LEFT_SHOULDER}, {"left_shoulder", XINPUT_GAMEPAD_LEFT_SHOULDER},
        {"rb", XINPUT_GAMEPAD_RIGHT_SHOULDER}, {"right_shoulder", XINPUT_GAMEPAD_RIGHT_SHOULDER},
        {"ls", XINPUT_GAMEPAD_LEFT_THUMB}, {"l3", XINPUT_GAMEPAD_LEFT_THUMB}, {"left_thumb", XINPUT_GAMEPAD_LEFT_THUMB},
        {"rs", XINPUT_GAMEPAD_RIGHT_THUMB}, {"r3", XINPUT_GAMEPAD_RIGHT_THUMB}, {"right_thumb", XINPUT_GAMEPAD_RIGHT_THUMB},
        {"menu", XINPUT_GAMEPAD_START}, {"start", XINPUT_GAMEPAD_START},
        {"view", XINPUT_GAMEPAD_BACK}, {"back", XINPUT_GAMEPAD_BACK}, {"select", XINPUT_GAMEPAD_BACK},
        {"up", XINPUT_GAMEPAD_DPAD_UP}, {"dpad_up", XINPUT_GAMEPAD_DPAD_UP}, {"dup", XINPUT_GAMEPAD_DPAD_UP},
        {"down", XINPUT_GAMEPAD_DPAD_DOWN}, {"dpad_down", XINPUT_GAMEPAD_DPAD_DOWN}, {"ddown", XINPUT_GAMEPAD_DPAD_DOWN},
        {"left", XINPUT_GAMEPAD_DPAD_LEFT}, {"dpad_left", XINPUT_GAMEPAD_DPAD_LEFT}, {"dleft", XINPUT_GAMEPAD_DPAD_LEFT},
        {"right", XINPUT_GAMEPAD_DPAD_RIGHT}, {"dpad_right", XINPUT_GAMEPAD_DPAD_RIGHT}, {"dright", XINPUT_GAMEPAD_DPAD_RIGHT},
    };
    for (const auto& d : kAll) {
        if (ieq(tok, d.name)) {
            bit_out = d.bit;
            return true;
        }
    }
    return false;
}

bool parse_xpad_token(std::string_view raw, XpadStep& st, std::string& err) {
    const std::string_view tok = trim_sv(raw);
    if (tok.empty()) {
        err = "empty xpad input";
        return false;
    }

    // key=value tokens: lt=N, rt=N, lx=N, ly=N, rx=N, ry=N
    const size_t eq = tok.find('=');
    if (eq != std::string_view::npos) {
        const std::string_view lhs = tok.substr(0, eq);
        const std::string_view rhs = tok.substr(eq + 1);
        int64_t val = 0;
        if (!parse_i64_str(rhs, val)) {
            err = "invalid numeric value in xpad token: " + std::string(tok);
            return false;
        }
        if (ieq(lhs, "lt") || ieq(lhs, "rt")) {
            if (val < 0 || val > 255) {
                err = "trigger value out of range (0..255): " + std::string(tok);
                return false;
            }
            if (ieq(lhs, "lt")) { st.has_lt = true; st.lt = uint8_t(val); }
            else { st.has_rt = true; st.rt = uint8_t(val); }
            return true;
        }
        if (ieq(lhs, "lx") || ieq(lhs, "ly") || ieq(lhs, "rx") || ieq(lhs, "ry")) {
            if (val < -32768 || val > 32767) {
                err = "stick axis out of range (-32768..32767): " + std::string(tok);
                return false;
            }
            if (ieq(lhs, "lx")) { st.has_lx = true; st.lx = int16_t(val); }
            else if (ieq(lhs, "ly")) { st.has_ly = true; st.ly = int16_t(val); }
            else if (ieq(lhs, "rx")) { st.has_rx = true; st.rx = int16_t(val); }
            else { st.has_ry = true; st.ry = int16_t(val); }
            return true;
        }
        err = "unknown xpad axis/trigger: " + std::string(lhs);
        return false;
    }

    // Full triggers
    if (ieq(tok, "lt")) { st.has_lt = true; st.lt = 255; return true; }
    if (ieq(tok, "rt")) { st.has_rt = true; st.rt = 255; return true; }

    // Stick direction shorthands
    if (ieq(tok, "ls_up")) { st.has_ly = true; st.ly = 32767; return true; }
    if (ieq(tok, "ls_down")) { st.has_ly = true; st.ly = -32768; return true; }
    if (ieq(tok, "ls_left")) { st.has_lx = true; st.lx = -32768; return true; }
    if (ieq(tok, "ls_right")) { st.has_lx = true; st.lx = 32767; return true; }
    if (ieq(tok, "rs_up")) { st.has_ry = true; st.ry = 32767; return true; }
    if (ieq(tok, "rs_down")) { st.has_ry = true; st.ry = -32768; return true; }
    if (ieq(tok, "rs_left")) { st.has_rx = true; st.rx = -32768; return true; }
    if (ieq(tok, "rs_right")) { st.has_rx = true; st.rx = 32767; return true; }

    uint16_t bit = 0;
    if (parse_xpad_button_bit(tok, bit)) {
        st.buttons |= bit;
        return true;
    }

    err = "unknown xpad input: " + std::string(tok);
    return false;
}

bool parse_xpad_script(const char* p, std::vector<XpadStep>& out, std::string& err) {
    out.clear();
    if (!p) return true;
    while (*p) {
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n' || *p == ';') ++p;
        if (!*p) break;
        if (*p == '#') {
            while (*p && *p != '\r' && *p != '\n' && *p != ';') ++p;
            continue;
        }
        XpadStep st{};
        if (!parse_step_header(p, st.flips, st.ms, st.from, st.count, err)) return false;

        while (*p && *p != ';' && *p != '\r' && *p != '\n') {
            while (*p == ' ' || *p == '\t') ++p;
            if (*p == '#') {
                while (*p && *p != ';' && *p != '\r' && *p != '\n') ++p;
                break;
            }
            if (!*p || *p == ';' || *p == '\r' || *p == '\n') break;
            const char* b = p;
            while (*p && *p != ',' && *p != ';' && *p != '\r' && *p != '\n' && *p != ' ' && *p != '\t' && *p != '#') ++p;
            if (!parse_xpad_token(std::string_view(b, size_t(p - b)), st, err)) return false;
            while (*p == ' ' || *p == '\t') ++p;
            if (*p == '#') {
                while (*p && *p != ';' && *p != '\r' && *p != '\n') ++p;
                break;
            }
            if (*p == ',') ++p;
        }
        if (!st.has_any()) {
            err = "xpad script step has no inputs";
            return false;
        }
        out.push_back(st);
        if (*p == ';' || *p == '\r' || *p == '\n') ++p;
    }
    return true;
}

bool parse_xpad_buttons_list(const JsonValue* root, std::vector<std::string>& tokens, bool& present, std::string& err) {
    tokens.clear();
    present = false;
    if (!root) return true;
    const JsonValue* bv = root->find("buttons");
    if (!bv || bv->is_null()) bv = root->find("button");
    if (!bv || bv->is_null()) return true;
    present = true;

    auto split_str = [&](const std::string& s) {
        std::string_view sv(s);
        size_t pos = 0;
        while (pos <= sv.size()) {
            const size_t comma = sv.find(',', pos);
            const std::string_view part = trim_sv(comma == std::string_view::npos ? sv.substr(pos) : sv.substr(pos, comma - pos));
            if (!part.empty()) tokens.emplace_back(part);
            if (comma == std::string_view::npos) break;
            pos = comma + 1;
        }
    };

    if (bv->is_string()) {
        split_str(bv->s);
        return true;
    }
    if (bv->is_array()) {
        for (const auto& elem : bv->arr) {
            if (!elem.is_string()) {
                err = "xpad 'buttons' elements must be strings";
                return false;
            }
            split_str(elem.s);
        }
        return true;
    }
    err = "xpad 'buttons' must be a string or array of strings";
    return false;
}

bool parse_xpad_structured(const Args& in, XpadStep& st, std::string& err) {
    const JsonValue* root = args_root(in);
    std::vector<std::string> tokens;
    bool has_btn_field = false;
    if (!parse_xpad_buttons_list(root, tokens, has_btn_field, err)) return false;
    for (const auto& tok : tokens) {
        if (!parse_xpad_token(tok, st, err)) return false;
    }

    auto read_range = [&](const char* name, int64_t lo, int64_t hi, bool& flag, int64_t& val_out) -> bool {
        if (!root) return true;
        const JsonValue* v = root->find(name);
        if (!v || v->is_null()) return true;
        int64_t iv = 0;
        if (v->is_bool() || !json_to_i64(*v, iv)) {
            err = std::string(name) + " must be an integer";
            return false;
        }
        if (iv < lo || iv > hi) {
            err = std::string(name) + " out of range (" + std::to_string(lo) + ".." + std::to_string(hi) + ")";
            return false;
        }
        flag = true;
        val_out = iv;
        return true;
    };

    int64_t tmp = 0;
    if (!read_range("lt", 0, 255, st.has_lt, tmp)) return false;
    if (st.has_lt && root && root->find("lt") && !root->find("lt")->is_null()) st.lt = uint8_t(tmp);
    if (!read_range("rt", 0, 255, st.has_rt, tmp)) return false;
    if (st.has_rt && root && root->find("rt") && !root->find("rt")->is_null()) st.rt = uint8_t(tmp);
    if (!read_range("lx", -32768, 32767, st.has_lx, tmp)) return false;
    if (st.has_lx && root && root->find("lx") && !root->find("lx")->is_null()) st.lx = int16_t(tmp);
    if (!read_range("ly", -32768, 32767, st.has_ly, tmp)) return false;
    if (st.has_ly && root && root->find("ly") && !root->find("ly")->is_null()) st.ly = int16_t(tmp);
    if (!read_range("rx", -32768, 32767, st.has_rx, tmp)) return false;
    if (st.has_rx && root && root->find("rx") && !root->find("rx")->is_null()) st.rx = int16_t(tmp);
    if (!read_range("ry", -32768, 32767, st.has_ry, tmp)) return false;
    if (st.has_ry && root && root->find("ry") && !root->find("ry")->is_null()) st.ry = int16_t(tmp);
    return true;
}

// ---------------------------------------------------------------- reply formatters
void fill_key_reply_locked(const InjectState& s, Reply& out) {
    std::vector<std::string> held;
    for (int vk = 1; vk < 255; ++vk) {
        if (vk_test(s.held_keys, uint8_t(vk))) {
            const char* n = bindings::key_name(uint16_t(vk));
            held.emplace_back(n && *n ? n : ("#" + std::to_string(vk)));
        }
    }
    size_t pending_steps = 0;
    for (const auto& b : s.pending_key_batches) pending_steps += b.steps.size();
    out.set_raw("held", json_array(held))
       .set_int("steps", int64_t(s.active_key_steps.size() + pending_steps));
}

void fill_xpad_reply_locked(const InjectState& s, Reply& out) {
    const XpadSnapshot& h = s.held_xpad;
    std::vector<std::string> btns;
    for (const auto& d : kXpadCanonicalButtons) {
        if (h.buttons & d.bit) btns.emplace_back(d.name);
    }
    std::string obj = "{\"active\":";
    obj += h.active ? "true" : "false";
    obj += ",\"buttons\":";
    obj += json_array(btns);
    obj += ",\"lt\":" + std::to_string(unsigned(h.lt));
    obj += ",\"rt\":" + std::to_string(unsigned(h.rt));
    obj += ",\"lx\":" + std::to_string(int(h.lx));
    obj += ",\"ly\":" + std::to_string(int(h.ly));
    obj += ",\"rx\":" + std::to_string(int(h.rx));
    obj += ",\"ry\":" + std::to_string(int(h.ry));
    obj += "}";

    size_t pending_steps = 0;
    for (const auto& b : s.pending_xpad_batches) pending_steps += b.steps.size();
    out.set_raw("held", obj)
       .set_int("steps", int64_t(s.active_xpad_steps.size() + pending_steps));
}

// ---------------------------------------------------------------- command handlers
void cmd_key(const Args& in, Reply& out) {
    const JsonValue* root = args_root(in);
    const bool has_script = in.has("script");
    std::string action;
    if (!opt_str_arg(in, "action", "", action, out)) return;

    if (has_script) {
        if (!action.empty() && !ieq(action, "script")) {
            out.fail("cannot combine 'script' with action '" + action + "'");
            return;
        }
        std::string script;
        if (!opt_str_arg(in, "script", "", script, out)) return;
        bool append = false;
        if (!opt_bool_arg(in, "append", false, append, out)) return;

        std::vector<KeyStep> steps;
        std::string err;
        if (!parse_key_script(script.c_str(), steps, err)) {
            out.fail(err);
            return;
        }
        const size_t queued = steps.size();
        InjectState& s = inject_state();
        std::lock_guard lk(s.mx);
        if (!append) s.pending_key_batches.clear();
        s.pending_key_batches.push_back(PendingKeyBatch{!append, std::move(steps)});
        g_any_injected.store(true, std::memory_order_release);
        out.set_int("queued_steps", int64_t(queued));
        fill_key_reply_locked(s, out);
        return;
    }

    std::vector<uint8_t> keys;
    bool has_keys = false;
    std::string err;
    if (!parse_keys_arg(root, keys, has_keys, err)) {
        out.fail(err);
        return;
    }

    if (action.empty()) action = has_keys ? "press" : "state";

    if (ieq(action, "state")) {
        InjectState& s = inject_state();
        std::lock_guard lk(s.mx);
        fill_key_reply_locked(s, out);
        return;
    }

    if (ieq(action, "press")) {
        if (keys.empty()) {
            out.fail("key press requires non-empty 'keys'");
            return;
        }
        const bool has_ticks = in.has("ticks");
        const bool has_frames = in.has("frames");
        if (has_ticks && has_frames) {
            out.fail("specify either 'ticks' or 'frames', not both");
            return;
        }
        int64_t dur = 6;
        if (has_frames) {
            if (!req_i64_arg(in, "frames", dur, out)) return;
        } else if (has_ticks) {
            if (!req_i64_arg(in, "ticks", dur, out)) return;
        }
        if (dur < 1) {
            out.fail(has_frames ? "frames must be >= 1" : "ticks must be >= 1");
            return;
        }
        int64_t delay = 0;
        if (!opt_i64_arg(in, "delay", 0, delay, out)) return;
        if (delay < 0) {
            out.fail("delay must be >= 0");
            return;
        }
        bool append = true;
        if (!opt_bool_arg(in, "append", true, append, out)) return;

        KeyStep st{};
        st.flips = has_frames;
        st.from = uint32_t(delay);
        st.count = uint32_t(dur);
        st.vks = std::move(keys);

        InjectState& s = inject_state();
        std::lock_guard lk(s.mx);
        if (!append) s.pending_key_batches.clear();
        PendingKeyBatch batch;
        batch.replace = !append;
        batch.steps.push_back(std::move(st));
        s.pending_key_batches.push_back(std::move(batch));
        g_any_injected.store(true, std::memory_order_release);
        out.set_int("queued_steps", 1);
        fill_key_reply_locked(s, out);
        return;
    }

    if (ieq(action, "hold")) {
        if (keys.empty()) {
            out.fail("key hold requires non-empty 'keys'");
            return;
        }
        InjectState& s = inject_state();
        std::lock_guard lk(s.mx);
        for (uint8_t vk : keys) vk_set(s.held_keys, vk);
        g_any_injected.store(true, std::memory_order_release);
        fill_key_reply_locked(s, out);
        return;
    }

    if (ieq(action, "release")) {
        InjectState& s = inject_state();
        std::lock_guard lk(s.mx);
        if (has_keys) {
            for (uint8_t vk : keys) vk_clear(s.held_keys, vk);
        } else {
            std::memset(s.held_keys, 0, sizeof s.held_keys);
            s.active_key_steps.clear();
            s.pending_key_batches.clear();
        }
        g_any_injected.store(true, std::memory_order_release);  // ensure next tick refreshes g_active_key_bits
        fill_key_reply_locked(s, out);
        return;
    }

    if (ieq(action, "clear")) {
        InjectState& s = inject_state();
        std::lock_guard lk(s.mx);
        std::memset(s.held_keys, 0, sizeof s.held_keys);
        s.active_key_steps.clear();
        s.pending_key_batches.clear();
        g_any_injected.store(true, std::memory_order_release);
        fill_key_reply_locked(s, out);
        return;
    }

    out.fail("unknown key action: " + action);
}

void cmd_key_clear(const Args&, Reply& out) {
    InjectState& s = inject_state();
    std::lock_guard lk(s.mx);
    std::memset(s.held_keys, 0, sizeof s.held_keys);
    s.active_key_steps.clear();
    s.pending_key_batches.clear();
    g_any_injected.store(true, std::memory_order_release);
    fill_key_reply_locked(s, out);
}

void cmd_xpad(const Args& in, Reply& out) {
    const JsonValue* root = args_root(in);
    const bool has_script = in.has("script");
    std::string action;
    if (!opt_str_arg(in, "action", "", action, out)) return;

    if (has_script) {
        if (!action.empty() && !ieq(action, "script")) {
            out.fail("cannot combine 'script' with action '" + action + "'");
            return;
        }
        std::string script;
        if (!opt_str_arg(in, "script", "", script, out)) return;
        bool append = false;
        if (!opt_bool_arg(in, "append", false, append, out)) return;

        std::vector<XpadStep> steps;
        std::string err;
        if (!parse_xpad_script(script.c_str(), steps, err)) {
            out.fail(err);
            return;
        }
        const size_t queued = steps.size();
        InjectState& s = inject_state();
        std::lock_guard lk(s.mx);
        if (!append) s.pending_xpad_batches.clear();
        s.pending_xpad_batches.push_back(PendingXpadBatch{!append, std::move(steps)});
        g_any_injected.store(true, std::memory_order_release);
        out.set_int("queued_steps", int64_t(queued));
        fill_xpad_reply_locked(s, out);
        return;
    }

    const bool has_any_field = in.has("buttons") || in.has("button") || in.has("lt") || in.has("rt") ||
                               in.has("lx") || in.has("ly") || in.has("rx") || in.has("ry");
    if (action.empty()) action = has_any_field ? "press" : "state";

    if (ieq(action, "state")) {
        InjectState& s = inject_state();
        std::lock_guard lk(s.mx);
        fill_xpad_reply_locked(s, out);
        return;
    }

    if (ieq(action, "clear")) {
        InjectState& s = inject_state();
        std::lock_guard lk(s.mx);
        s.held_xpad = XpadSnapshot{};
        s.active_xpad_steps.clear();
        s.pending_xpad_batches.clear();
        g_any_injected.store(true, std::memory_order_release);
        fill_xpad_reply_locked(s, out);
        return;
    }

    if (ieq(action, "release")) {
        std::vector<std::string> tokens;
        bool has_btn = false;
        std::string err;
        if (!parse_xpad_buttons_list(root, tokens, has_btn, err)) {
            out.fail(err);
            return;
        }
        InjectState& s = inject_state();
        std::lock_guard lk(s.mx);
        if (!has_btn) {
            s.held_xpad = XpadSnapshot{};
            s.active_xpad_steps.clear();
            s.pending_xpad_batches.clear();
        } else {
            for (const auto& tok : tokens) {
                uint16_t bit = 0;
                if (parse_xpad_button_bit(tok, bit)) {
                    s.held_xpad.buttons &= uint16_t(~bit);
                } else if (ieq(tok, "lt")) {
                    s.held_xpad.has_lt = false; s.held_xpad.lt = 0;
                } else if (ieq(tok, "rt")) {
                    s.held_xpad.has_rt = false; s.held_xpad.rt = 0;
                } else if (ieq(tok, "lx") || ieq(tok, "ls_left") || ieq(tok, "ls_right")) {
                    s.held_xpad.has_lx = false; s.held_xpad.lx = 0;
                } else if (ieq(tok, "ly") || ieq(tok, "ls_up") || ieq(tok, "ls_down")) {
                    s.held_xpad.has_ly = false; s.held_xpad.ly = 0;
                } else if (ieq(tok, "rx") || ieq(tok, "rs_left") || ieq(tok, "rs_right")) {
                    s.held_xpad.has_rx = false; s.held_xpad.rx = 0;
                } else if (ieq(tok, "ry") || ieq(tok, "rs_up") || ieq(tok, "rs_down")) {
                    s.held_xpad.has_ry = false; s.held_xpad.ry = 0;
                } else if (ieq(tok, "lstick")) {
                    s.held_xpad.has_lx = s.held_xpad.has_ly = false; s.held_xpad.lx = s.held_xpad.ly = 0;
                } else if (ieq(tok, "rstick")) {
                    s.held_xpad.has_rx = s.held_xpad.has_ry = false; s.held_xpad.rx = s.held_xpad.ry = 0;
                } else {
                    out.fail("unknown xpad input to release: " + tok);
                    return;
                }
            }
            s.held_xpad.active = s.held_xpad.buttons != 0 || s.held_xpad.has_lt || s.held_xpad.has_rt ||
                                 s.held_xpad.has_lx || s.held_xpad.has_ly || s.held_xpad.has_rx || s.held_xpad.has_ry;
        }
        g_any_injected.store(true, std::memory_order_release);
        fill_xpad_reply_locked(s, out);
        return;
    }

    XpadStep st{};
    std::string err;
    if (!parse_xpad_structured(in, st, err)) {
        out.fail(err);
        return;
    }

    if (ieq(action, "press")) {
        if (!st.has_any()) {
            out.fail("xpad press requires at least one button, trigger, or axis");
            return;
        }
        const bool has_ticks = in.has("ticks");
        const bool has_frames = in.has("frames");
        if (has_ticks && has_frames) {
            out.fail("specify either 'ticks' or 'frames', not both");
            return;
        }
        int64_t dur = 6;
        if (has_frames) {
            if (!req_i64_arg(in, "frames", dur, out)) return;
        } else if (has_ticks) {
            if (!req_i64_arg(in, "ticks", dur, out)) return;
        }
        if (dur < 1) {
            out.fail(has_frames ? "frames must be >= 1" : "ticks must be >= 1");
            return;
        }
        int64_t delay = 0;
        if (!opt_i64_arg(in, "delay", 0, delay, out)) return;
        if (delay < 0) {
            out.fail("delay must be >= 0");
            return;
        }
        bool append = true;
        if (!opt_bool_arg(in, "append", true, append, out)) return;

        st.flips = has_frames;
        st.from = uint32_t(delay);
        st.count = uint32_t(dur);

        InjectState& s = inject_state();
        std::lock_guard lk(s.mx);
        if (!append) s.pending_xpad_batches.clear();
        PendingXpadBatch batch;
        batch.replace = !append;
        batch.steps.push_back(st);
        s.pending_xpad_batches.push_back(std::move(batch));
        g_any_injected.store(true, std::memory_order_release);
        out.set_int("queued_steps", 1);
        fill_xpad_reply_locked(s, out);
        return;
    }

    if (ieq(action, "hold")) {
        if (!st.has_any()) {
            out.fail("xpad hold requires at least one button, trigger, or axis");
            return;
        }
        InjectState& s = inject_state();
        std::lock_guard lk(s.mx);
        s.held_xpad.buttons |= st.buttons;
        if (st.has_lt) { s.held_xpad.has_lt = true; s.held_xpad.lt = st.lt; }
        if (st.has_rt) { s.held_xpad.has_rt = true; s.held_xpad.rt = st.rt; }
        if (st.has_lx) { s.held_xpad.has_lx = true; s.held_xpad.lx = st.lx; }
        if (st.has_ly) { s.held_xpad.has_ly = true; s.held_xpad.ly = st.ly; }
        if (st.has_rx) { s.held_xpad.has_rx = true; s.held_xpad.rx = st.rx; }
        if (st.has_ry) { s.held_xpad.has_ry = true; s.held_xpad.ry = st.ry; }
        s.held_xpad.active = true;
        g_any_injected.store(true, std::memory_order_release);
        fill_xpad_reply_locked(s, out);
        return;
    }

    if (ieq(action, "set")) {
        InjectState& s = inject_state();
        std::lock_guard lk(s.mx);
        XpadSnapshot nh{};
        nh.buttons = st.buttons;
        nh.has_lt = st.has_lt; nh.lt = st.lt;
        nh.has_rt = st.has_rt; nh.rt = st.rt;
        nh.has_lx = st.has_lx; nh.lx = st.lx;
        nh.has_ly = st.has_ly; nh.ly = st.ly;
        nh.has_rx = st.has_rx; nh.rx = st.rx;
        nh.has_ry = st.has_ry; nh.ry = st.ry;
        nh.active = st.has_any();
        s.held_xpad = nh;
        g_any_injected.store(true, std::memory_order_release);
        fill_xpad_reply_locked(s, out);
        return;
    }

    out.fail("unknown xpad action: " + action);
}

void cmd_xpad_clear(const Args&, Reply& out) {
    InjectState& s = inject_state();
    std::lock_guard lk(s.mx);
    s.held_xpad = XpadSnapshot{};
    s.active_xpad_steps.clear();
    s.pending_xpad_batches.clear();
    g_any_injected.store(true, std::memory_order_release);
    fill_xpad_reply_locked(s, out);
}

}  // namespace

// ---------------------------------------------------------------- public hooks
void raw_input_step(uint32_t read, uint32_t flip, uint32_t now_ms) {
    if (!enabled()) return;
    if (!g_any_injected.load(std::memory_order_acquire)) {
        g_active_xpad = XpadSnapshot{};
        return;
    }

    InjectState& s = inject_state();
    uint64_t key_bits[4] = {};
    XpadSnapshot xpad{};

    {
        std::lock_guard lk(s.mx);

        // Drain pending key batches and anchor relative timing offsets.
        for (auto& batch : s.pending_key_batches) {
            if (batch.replace) s.active_key_steps.clear();
            for (auto& st : batch.steps) {
                st.from += st.flips ? flip : st.ms ? now_ms : read;
                s.active_key_steps.push_back(std::move(st));
            }
        }
        s.pending_key_batches.clear();

        // Drain pending xpad batches and anchor relative timing offsets.
        for (auto& batch : s.pending_xpad_batches) {
            if (batch.replace) s.active_xpad_steps.clear();
            for (auto& st : batch.steps) {
                st.from += st.flips ? flip : st.ms ? now_ms : read;
                s.active_xpad_steps.push_back(st);
            }
        }
        s.pending_xpad_batches.clear();

        // Prune expired key steps and compute active key bitset for this tick.
        std::memcpy(key_bits, s.held_keys, sizeof key_bits);
        std::erase_if(s.active_key_steps, [&](const KeyStep& st) {
            const uint32_t t = st.flips ? flip : st.ms ? now_ms : read;
            if (t >= st.from && t - st.from >= st.count) return true;
            if (t >= st.from) {
                for (uint8_t vk : st.vks) vk_set(key_bits, vk);
            }
            return false;
        });

        // Prune expired xpad steps and compute active XInput snapshot for this tick.
        xpad = s.held_xpad;
        std::erase_if(s.active_xpad_steps, [&](const XpadStep& st) {
            const uint32_t t = st.flips ? flip : st.ms ? now_ms : read;
            if (t >= st.from && t - st.from >= st.count) return true;
            if (t >= st.from) {
                xpad.active = true;
                xpad.buttons |= st.buttons;
                if (st.has_lt) { xpad.has_lt = true; xpad.lt = st.lt; }
                if (st.has_rt) { xpad.has_rt = true; xpad.rt = st.rt; }
                if (st.has_lx) { xpad.has_lx = true; xpad.lx = st.lx; }
                if (st.has_ly) { xpad.has_ly = true; xpad.ly = st.ly; }
                if (st.has_rx) { xpad.has_rx = true; xpad.rx = st.rx; }
                if (st.has_ry) { xpad.has_ry = true; xpad.ry = st.ry; }
            }
            return false;
        });

        g_any_injected.store(has_any_work_locked(s), std::memory_order_release);
    }

    for (int i = 0; i < 4; ++i) g_active_key_bits[i].store(key_bits[i], std::memory_order_relaxed);
    g_has_active_keys.store(vk_any(key_bits), std::memory_order_release);
    g_active_xpad = xpad;
}

bool injected_key_down(uint16_t vk) {
    if (!enabled() || vk == 0 || vk >= 256) return false;
    if (!g_has_active_keys.load(std::memory_order_acquire)) return false;
    auto bit = [](uint8_t k) -> bool {
        return (g_active_key_bits[k >> 6].load(std::memory_order_relaxed) & (uint64_t(1) << (k & 63))) != 0;
    };
    if (bit(uint8_t(vk))) return true;
    // Match real Windows GetAsyncKeyState where L/R modifiers also report the generic modifier VK.
    if (vk == VK_SHIFT) return bit(VK_LSHIFT) || bit(VK_RSHIFT);
    if (vk == VK_CONTROL) return bit(VK_LCONTROL) || bit(VK_RCONTROL);
    if (vk == VK_MENU) return bit(VK_LMENU) || bit(VK_RMENU);
    return false;
}

bool sample_injected_xpad(uint16_t& buttons, uint8_t& lt, uint8_t& rt,
                          int16_t& lx, int16_t& ly, int16_t& rx, int16_t& ry) {
    if (!enabled() || !g_active_xpad.active) return false;
    buttons |= g_active_xpad.buttons;
    if (g_active_xpad.has_lt) lt = g_active_xpad.lt;
    if (g_active_xpad.has_rt) rt = g_active_xpad.rt;
    if (g_active_xpad.has_lx) lx = g_active_xpad.lx;
    if (g_active_xpad.has_ly) ly = g_active_xpad.ly;
    if (g_active_xpad.has_rx) rx = g_active_xpad.rx;
    if (g_active_xpad.has_ry) ry = g_active_xpad.ry;
    return true;
}

namespace detail {

void register_input_inject_commands() {
    add_command("key", kAnyThread, cmd_key,
                "inject raw keyboard keys (press/hold/release/clear/state or timed script) before PC bindings");
    add_command("key_clear", kAnyThread, cmd_key_clear,
                "release all injected keyboard keys and clear key scripts");
    add_command("xpad", kAnyThread, cmd_xpad,
                "inject raw XInput controller state (press/hold/set/release/clear/state or timed script) before PC bindings");
    add_command("xpad_clear", kAnyThread, cmd_xpad_clear,
                "clear all injected XInput state and xpad scripts");
}

}  // namespace detail
}  // namespace gowc::harness
#else
// (Linux, PR #67 with #70: raw keyboard / XInput injection is Windows only; the harness's pad scripts still drive
// the game there)
#include "platform/harness/harness.h"
#include "platform/harness/internal.h"
namespace gowc::harness {
void raw_input_step(uint32_t, uint32_t, uint32_t) {}
bool injected_key_down(uint16_t) { return false; }
bool sample_injected_xpad(uint16_t&, uint8_t&, uint8_t&, int16_t&, int16_t&, int16_t&, int16_t&) { return false; }
namespace detail {
void register_input_inject_commands() {}
}  // namespace detail
}  // namespace gowc::harness
#endif
