// SuperMedo God of War Collection PC - PC development feature (no PS3 counterpart): core harness commands
// (section 3 of docs/AGENT_HARNESS_PROTOCOL.md).
#ifdef _WIN32
#include <winsock2.h>
#include <windows.h>
#else
#include <cstdio>
#include <strings.h>
#include <unistd.h>
static inline void Sleep(unsigned ms) { ::usleep(ms * 1000u); }
static inline unsigned long GetCurrentProcessId() { return static_cast<unsigned long>(::getpid()); }
static inline int _stricmp(const char* a, const char* b) { return ::strcasecmp(a, b); }
#endif

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

#include "platform/crash_report.h"
#include "platform/harness/harness.h"
#include "platform/harness/internal.h"
#include "platform/harness/json.h"
#include "platform/input_bindings.h"
#include "platform/rsx/gcm_state.h"
#include "platform/settings.h"
#include "platform/window.h"

namespace gowc::harness::detail {
namespace {

namespace settings = gowc::platform::settings;
namespace window = gowc::platform::window;

constexpr size_t kMaxMemBytes = 65536;
constexpr size_t kMaxCstrBytes = 1024;

// A setting's name as settings.ini writes it (settings::key_name: one list, in settings.cpp, so a new setting
// needs no change here)
const char* setting_name(int k) {
    const char* n = settings::key_name(settings::Key(k));
    return n ? n : "";
}

int find_setting_key(const std::string& name) {
    for (int i = 0; i < settings::kKeyCount; ++i) {
        if (_stricmp(name.c_str(), setting_name(i)) == 0) return i;
    }
    return -1;
}

std::string setting_value_json(settings::Key k, int v) {
    if (const char* vn = settings::value_name(k, v)) return json_quote(vn);
    return std::to_string(v);
}

bool parse_setting_value(settings::Key k, const JsonValue& v, int& out) {
    if (v.is_bool()) {
        out = v.b ? 1 : 0;
        return true;
    }
    if (v.is_int() || v.is_uint() || v.is_double()) {
        int64_t iv = 0;
        if (!json_to_i64(v, iv)) return false;
        out = int(iv);
        return true;
    }
    if (v.is_string()) {
        // Match named values (e.g. Off/DLSS/FSR, Native/Quality/Balanced/Performance/UltraPerformance).
        for (int i = 0;; ++i) {
            const char* vn = settings::value_name(k, i);
            if (!vn) break;
            if (_stricmp(v.s.c_str(), vn) == 0) {
                out = i;
                return true;
            }
        }
        if (k == settings::kUpscaleMode &&
            (_stricmp(v.s.c_str(), "DLAA") == 0 || _stricmp(v.s.c_str(), "NativeAA") == 0)) {
            out = 0;
            return true;
        }
        int64_t iv = 0;
        if (parse_i64_str(v.s, iv)) {
            out = int(iv);
            return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------- memory validation
enum class MemAccess { Read, Write, Exec };

#ifdef _WIN32
bool page_allows(DWORD prot, MemAccess access) {
    if (prot == 0 || (prot & (PAGE_GUARD | PAGE_NOACCESS))) return false;
    const DWORD base = prot & 0xFFu;
    switch (access) {
    case MemAccess::Read:
        return base == PAGE_READONLY || base == PAGE_READWRITE || base == PAGE_WRITECOPY ||
               base == PAGE_EXECUTE_READ || base == PAGE_EXECUTE_READWRITE || base == PAGE_EXECUTE_WRITECOPY;
    case MemAccess::Write:
        return base == PAGE_READWRITE || base == PAGE_WRITECOPY ||
               base == PAGE_EXECUTE_READWRITE || base == PAGE_EXECUTE_WRITECOPY;
    case MemAccess::Exec:
        return base == PAGE_EXECUTE || base == PAGE_EXECUTE_READ ||
               base == PAGE_EXECUTE_READWRITE || base == PAGE_EXECUTE_WRITECOPY;
    }
    return false;
}

bool check_memory_range(uintptr_t addr, size_t len, MemAccess access) {
    if (addr == 0) return false;
    const size_t check_len = len == 0 ? 1 : len;
    if (addr + check_len < addr) return false;

    uintptr_t cur = addr;
    const uintptr_t end = addr + check_len;
    while (cur < end) {
        MEMORY_BASIC_INFORMATION mbi{};
        if (VirtualQuery(reinterpret_cast<LPCVOID>(cur), &mbi, sizeof(mbi)) == 0) return false;
        if (mbi.State != MEM_COMMIT || !page_allows(mbi.Protect, access)) return false;
        const uintptr_t region_end = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
        if (region_end <= cur) return false;
        cur = region_end;
    }
    return true;
}

// Read a NUL-terminated string page-by-page so a short string near an unmapped boundary still succeeds.
bool read_cstr_safe(uintptr_t addr, std::string& out) {
    out.clear();
    if (addr == 0) return false;
    uintptr_t cur = addr;
    while (out.size() < kMaxCstrBytes) {
        MEMORY_BASIC_INFORMATION mbi{};
        if (VirtualQuery(reinterpret_cast<LPCVOID>(cur), &mbi, sizeof(mbi)) == 0) return false;
        if (mbi.State != MEM_COMMIT || !page_allows(mbi.Protect, MemAccess::Read)) return false;
        const uintptr_t region_end = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
        if (region_end <= cur) return false;

        const size_t chunk = std::min<size_t>(region_end - cur, kMaxCstrBytes - out.size());
        const auto* bytes = reinterpret_cast<const char*>(cur);
        for (size_t i = 0; i < chunk; ++i) {
            if (bytes[i] == '\0') return true;
            out.push_back(bytes[i]);
        }
        cur += chunk;
    }
    return true;
}
#else
bool find_map_region(uintptr_t cur, MemAccess access, uintptr_t& region_end) {
    FILE* f = std::fopen("/proc/self/maps", "r");
    if (!f) return false;
    char line[1024];
    bool ok = false;
    while (std::fgets(line, sizeof line, f)) {
        // Drain any remaining tail of an overlong line so its path suffix is never parsed as a range.
        if (std::strchr(line, '\n') == nullptr) {
            int ch;
            while ((ch = std::fgetc(f)) != '\n' && ch != EOF) {
            }
        }
        unsigned long long s = 0, e = 0;
        char perms[8] = {};
        if (std::sscanf(line, "%llx-%llx %7s", &s, &e, perms) == 3) {
            if (cur >= uintptr_t(s) && cur < uintptr_t(e)) {
                const bool allow = (access == MemAccess::Read && perms[0] == 'r') ||
                                   (access == MemAccess::Write && perms[1] == 'w') ||
                                   (access == MemAccess::Exec && perms[2] == 'x');
                if (allow) {
                    region_end = uintptr_t(e);
                    ok = true;
                }
                break;
            }
        }
    }
    std::fclose(f);
    return ok;
}

bool check_memory_range(uintptr_t addr, size_t len, MemAccess access) {
    if (addr == 0) return false;
    const size_t check_len = len == 0 ? 1 : len;
    if (addr + check_len < addr) return false;
    uintptr_t cur = addr;
    const uintptr_t end = addr + check_len;
    while (cur < end) {
        uintptr_t region_end = 0;
        if (!find_map_region(cur, access, region_end) || region_end <= cur) return false;
        cur = region_end;
    }
    return true;
}

bool read_cstr_safe(uintptr_t addr, std::string& out) {
    out.clear();
    if (addr == 0) return false;
    uintptr_t cur = addr;
    while (out.size() < kMaxCstrBytes) {
        uintptr_t region_end = 0;
        if (!find_map_region(cur, MemAccess::Read, region_end) || region_end <= cur) return false;
        const size_t chunk = std::min<size_t>(region_end - cur, kMaxCstrBytes - out.size());
        const auto* bytes = reinterpret_cast<const char*>(cur);
        for (size_t i = 0; i < chunk; ++i) {
            if (bytes[i] == '\0') return true;
            out.push_back(bytes[i]);
        }
        cur += chunk;
    }
    return true;
}
#endif

bool require_addr(const Args& in, uint64_t& addr_out, Reply& out) {
    const JsonValue* root = args_root(in);
    const JsonValue* v = root ? root->find("addr") : nullptr;
    if (!v || !json_to_u64(*v, addr_out)) {
        out.fail("missing or invalid 'addr'");
        return false;
    }
    return true;
}

bool parse_endian(const Args& in, bool& big_endian, Reply& out) {
    std::string e;
    if (!opt_str_arg(in, "endian", "big", e, out)) return false;
    if (e == "big") {
        big_endian = true;
        return true;
    }
    if (e == "little") {
        big_endian = false;
        return true;
    }
    out.fail("endian must be 'big' or 'little'");
    return false;
}

// ---------------------------------------------------------------- endianness helpers
uint16_t rd_u16(const uint8_t* p, bool big) {
    return big ? uint16_t((uint16_t(p[0]) << 8) | p[1]) : uint16_t((uint16_t(p[1]) << 8) | p[0]);
}

uint32_t rd_u32(const uint8_t* p, bool big) {
    return big ? ((uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3])
               : ((uint32_t(p[3]) << 24) | (uint32_t(p[2]) << 16) | (uint32_t(p[1]) << 8) | p[0]);
}

uint64_t rd_u64(const uint8_t* p, bool big) {
    if (big) {
        return (uint64_t(rd_u32(p, true)) << 32) | uint64_t(rd_u32(p + 4, true));
    }
    return (uint64_t(rd_u32(p + 4, false)) << 32) | uint64_t(rd_u32(p, false));
}

void wr_u16(uint8_t* p, uint16_t v, bool big) {
    if (big) {
        p[0] = uint8_t(v >> 8);
        p[1] = uint8_t(v & 0xFFu);
    } else {
        p[0] = uint8_t(v & 0xFFu);
        p[1] = uint8_t(v >> 8);
    }
}

void wr_u32(uint8_t* p, uint32_t v, bool big) {
    if (big) {
        p[0] = uint8_t(v >> 24);
        p[1] = uint8_t((v >> 16) & 0xFFu);
        p[2] = uint8_t((v >> 8) & 0xFFu);
        p[3] = uint8_t(v & 0xFFu);
    } else {
        p[0] = uint8_t(v & 0xFFu);
        p[1] = uint8_t((v >> 8) & 0xFFu);
        p[2] = uint8_t((v >> 16) & 0xFFu);
        p[3] = uint8_t(v >> 24);
    }
}

void wr_u64(uint8_t* p, uint64_t v, bool big) {
    if (big) {
        wr_u32(p, uint32_t(v >> 32), true);
        wr_u32(p + 4, uint32_t(v & 0xFFFFFFFFu), true);
    } else {
        wr_u32(p, uint32_t(v & 0xFFFFFFFFu), false);
        wr_u32(p + 4, uint32_t(v >> 32), false);
    }
}

enum class DataType { U8, S8, U16, S16, U32, S32, U64, F32, F64, Ptr, Cstr };

bool parse_type(const std::string& name, DataType& dt, size_t& elem_size) {
    if (name == "u8") { dt = DataType::U8; elem_size = 1; return true; }
    if (name == "s8") { dt = DataType::S8; elem_size = 1; return true; }
    if (name == "u16") { dt = DataType::U16; elem_size = 2; return true; }
    if (name == "s16") { dt = DataType::S16; elem_size = 2; return true; }
    if (name == "u32") { dt = DataType::U32; elem_size = 4; return true; }
    if (name == "s32") { dt = DataType::S32; elem_size = 4; return true; }
    if (name == "u64") { dt = DataType::U64; elem_size = 8; return true; }
    if (name == "f32") { dt = DataType::F32; elem_size = 4; return true; }
    if (name == "f64") { dt = DataType::F64; elem_size = 8; return true; }
    if (name == "ptr") { dt = DataType::Ptr; elem_size = 4; return true; }
    if (name == "cstr") { dt = DataType::Cstr; elem_size = 1; return true; }
    return false;
}

void fill_window_fields(Reply& out) {
    uint32_t w = 0, h = 0;
    const bool has_win = window::exists();
    if (has_win) window::client_size(w, h);
    out.set_int("window_w", int64_t(w))
       .set_int("window_h", int64_t(h))
       .set_bool("fullscreen", has_win && window::fullscreen())
       .set_bool("focused", has_win && window::has_focus())
       .set_bool("offscreen", has_win && window::offscreen());   // GOWC_OFFSCREEN: shown, but off every screen
}

// ---------------------------------------------------------------- command implementations
void cmd_ping(const Args&, Reply& out) { out.set_bool("pong", true); }

void cmd_help(const Args&, Reply& out) {
    const auto cmds = list_commands();
    std::string arr = "[";
    for (size_t i = 0; i < cmds.size(); ++i) {
        if (i) arr.push_back(',');
        arr += "{\"name\":";
        arr += json_quote(cmds[i].name);
        arr += ",\"where\":";
        arr += cmds[i].where == kGameThread ? "\"game\"" : "\"any\"";
        arr += ",\"help\":";
        arr += json_quote(cmds[i].help);
        arr.push_back('}');
    }
    arr.push_back(']');
    out.set_raw("commands", arr);
}

void cmd_info(const Args&, Reply& out) {
    out.set_int("protocol", kProtocol)
       .set_str("game", game_name())
       .set_int("pid", int64_t(GetCurrentProcessId()))
       .set_int("port", listen_port())
       .set_str("exe", exe_path_utf8())
       .set_str("cwd", cwd_utf8())
       .set_bool("headless", gowc::rsx::headless());
}

void cmd_status(const Args&, Reply& out) {
    out.set_int("tick", int64_t(tick_count()))
       .set_int("frame", int64_t(frame_count()))
       .set_bool("paused", paused())
       .set_bool("parked", parked())
       .set_int("fps", recent_fps())
       .set_int("uptime_ms", uptime_ms())
       .set_bool("script_only", script_only())
       .set_bool("can_shoot", can_shoot());
    fill_window_fields(out);
}

void cmd_pause(const Args& in, Reply& out) {
    int64_t timeout_ms = 5000;
    if (!opt_i64_arg(in, "timeout_ms", 5000, timeout_ms, out)) return;
    const auto res = request_pause(timeout_ms);
    out.set_bool("paused", res.paused)
       .set_bool("parked", res.parked)
       .set_int("tick", int64_t(res.tick))
       .set_int("frame", int64_t(res.frame));
}

void cmd_resume(const Args&, Reply& out) {
    const auto res = request_resume();
    out.set_bool("paused", res.paused)
       .set_int("tick", int64_t(res.tick))
       .set_int("frame", int64_t(res.frame));
}

void cmd_step(const Args& in, Reply& out) {
    int64_t ticks = 1;
    if (!opt_i64_arg(in, "ticks", 1, ticks, out)) return;
    if (ticks < 0) {
        out.fail("ticks must be non-negative");
        return;
    }
    int64_t timeout_ms = 10000;
    if (!opt_i64_arg(in, "timeout_ms", 10000, timeout_ms, out)) return;
    const auto res = request_step(ticks, timeout_ms);
    out.set_int("tick", int64_t(res.tick))
       .set_int("frame", int64_t(res.frame))
       .set_bool("parked", res.parked);
}

void cmd_wait(const Args& in, Reply& out) {
    const bool has_ticks = in.has("ticks");
    const bool has_frames = in.has("frames");
    const bool has_until_tick = in.has("until_tick");
    const bool has_until_frame = in.has("until_frame");
    const int count = int(has_ticks) + int(has_frames) + int(has_until_tick) + int(has_until_frame);
    if (count != 1) {
        out.fail("wait requires exactly one of ticks, frames, until_tick, until_frame");
        return;
    }

    WaitKind kind = WaitKind::Ticks;
    int64_t amount = 0;
    if (has_ticks) {
        kind = WaitKind::Ticks;
        if (!req_i64_arg(in, "ticks", amount, out)) return;
    } else if (has_frames) {
        kind = WaitKind::Frames;
        if (!req_i64_arg(in, "frames", amount, out)) return;
    } else if (has_until_tick) {
        kind = WaitKind::UntilTick;
        if (!req_i64_arg(in, "until_tick", amount, out)) return;
    } else {
        kind = WaitKind::UntilFrame;
        if (!req_i64_arg(in, "until_frame", amount, out)) return;
    }

    int64_t timeout_ms = 30000;
    if (!opt_i64_arg(in, "timeout_ms", 30000, timeout_ms, out)) return;

    const auto res = request_wait(kind, amount, timeout_ms);
    if (!res.error.empty()) {
        out.fail(res.error);
        return;
    }
    out.set_int("tick", int64_t(res.tick))
       .set_int("frame", int64_t(res.frame))
       .set_bool("timed_out", res.timed_out);
}

void cmd_screenshot(const Args& in, Reply& out) {
    std::string path;
    if (!opt_str_arg(in, "path", "", path, out)) return;
    int64_t timeout_ms = 5000;
    if (!opt_i64_arg(in, "timeout_ms", 5000, timeout_ms, out)) return;
    const auto res = request_screenshot(path, timeout_ms);
    if (!res.ok) {
        out.fail(res.error.empty() ? "screenshot failed" : res.error);
        return;
    }
    out.set_str("path", res.path)
       .set_int("width", int64_t(res.width))
       .set_int("height", int64_t(res.height))
       .set_int("frame", int64_t(res.frame));
}

void cmd_pad(const Args& in, Reply& out) {
    const JsonValue* root = args_root(in);
    const JsonValue* sv = root ? root->find("script") : nullptr;
    if (!sv || !sv->is_string()) {
        out.fail("pad requires string 'script'");
        return;
    }
    bool append = false;
    if (!opt_bool_arg(in, "append", false, append, out)) return;
    queue_pad_script(sv->s, append);
}

void cmd_pad_clear(const Args&, Reply&) { queue_pad_script({}, false); }

void cmd_input_mode(const Args& in, Reply& out) {
    if (in.has("script_only")) {
        bool on = false;
        if (!opt_bool_arg(in, "script_only", false, on, out)) return;
        set_script_only(on);
    }
    out.set_bool("script_only", script_only());
}

// button_icons {mode?}: the button prompts the game draws (input_bindings.cpp icon_mode: the ButtonIcons
// setting, saved with the settings; GOWC_ICON_MODE overrides it for the whole run). "auto" follows the last
// device used.
const char* const kIconModes[] = {"auto", "xbox", "keyboard", "ps"};
void cmd_button_icons(const Args& in, Reply& out) {
    namespace bindings = gowc::platform::bindings;
    if (in.has("mode")) {
        const std::string m = in.str("mode");
        int idx = -1;
        for (int i = 0; i < 4; ++i)
            if (_stricmp(m.c_str(), kIconModes[i]) == 0) idx = i;
        if (idx < 0) {
            out.fail("mode must be auto, xbox, keyboard or ps");
            return;
        }
        bindings::set_icon_mode(idx);
    }
    const int mode = bindings::icon_mode();
    out.set_str("mode", kIconModes[mode >= 0 && mode < 4 ? mode : 0]);
    const int shown = bindings::icon_set();
    out.set_str("shown", kIconModes[shown >= 0 && shown < 4 ? shown : 0]);
    out.set_bool("env_override", std::getenv("GOWC_ICON_MODE") != nullptr);
}

void cmd_settings_get(const Args& in, Reply& out) {
    if (in.has("name")) {
        std::string name;
        if (!opt_str_arg(in, "name", "", name, out)) return;
        const int idx = find_setting_key(name);
        if (idx < 0) {
            out.fail("unknown setting: " + name);
            return;
        }
        const auto k = settings::Key(idx);
        const int v = settings::get(k);
        std::string obj = "{";
        obj += json_quote(setting_name(idx));
        obj.push_back(':');
        obj += setting_value_json(k, v);
        obj.push_back('}');
        out.set_raw("settings", obj);
        return;
    }

    std::string obj = "{";
    for (int i = 0; i < settings::kKeyCount; ++i) {
        if (i) obj.push_back(',');
        const auto k = settings::Key(i);
        obj += json_quote(setting_name(i));
        obj.push_back(':');
        obj += setting_value_json(k, settings::get(k));
    }
    obj.push_back('}');
    out.set_raw("settings", obj);
}

void cmd_settings_set(const Args& in, Reply& out) {
    std::string name;
    if (!opt_str_arg(in, "name", "", name, out)) return;
    if (name.empty()) {
        out.fail("settings_set requires 'name'");
        return;
    }
    const int idx = find_setting_key(name);
    if (idx < 0) {
        out.fail("unknown setting: " + name);
        return;
    }
    const JsonValue* root = args_root(in);
    const JsonValue* val = root ? root->find("value") : nullptr;
    if (!val || val->is_null()) {
        out.fail("settings_set requires 'value'");
        return;
    }

    const auto k = settings::Key(idx);
    int parsed = 0;
    if (!parse_setting_value(k, *val, parsed)) {
        out.fail("invalid value for " + std::string(setting_name(idx)));
        return;
    }

    settings::set(k, parsed);
    const int actual = settings::get(k);
    out.set_str("name", setting_name(idx));
    if (const char* vn = settings::value_name(k, actual)) {
        out.set_str("value", vn);
    } else {
        out.set_int("value", actual);
    }
}

void cmd_var_list(const Args&, Reply& out) {
    const auto vars = list_vars();
    std::string arr = "[";
    for (size_t i = 0; i < vars.size(); ++i) {
        if (i) arr.push_back(',');
        arr += "{\"name\":";
        arr += json_quote(vars[i].name ? vars[i].name : "");
        arr += ",\"value\":";
        arr += std::to_string(vars[i].value);
        arr += ",\"env\":";
        arr += json_quote(vars[i].env ? vars[i].env : "");
        arr += ",\"help\":";
        arr += json_quote(vars[i].help ? vars[i].help : "");
        arr.push_back('}');
    }
    arr.push_back(']');
    out.set_raw("vars", arr);
}

void cmd_var_get(const Args& in, Reply& out) {
    std::string name;
    if (!opt_str_arg(in, "name", "", name, out)) return;
    if (name.empty()) {
        out.fail("var_get requires 'name'");
        return;
    }
    Var* v = find_var(name);
    if (!v) {
        out.fail("unknown variable: " + name);
        return;
    }
    out.set_str("name", v->name()).set_int("value", v->get());
}

void cmd_var_set(const Args& in, Reply& out) {
    std::string name;
    if (!opt_str_arg(in, "name", "", name, out)) return;
    if (name.empty()) {
        out.fail("var_set requires 'name'");
        return;
    }
    Var* v = find_var(name);
    if (!v) {
        out.fail("unknown variable: " + name);
        return;
    }
    const JsonValue* root = args_root(in);
    const JsonValue* jv = root ? root->find("value") : nullptr;
    if (!jv || jv->is_null()) {
        out.fail("var_set requires 'value'");
        return;
    }
    int64_t nv = 0;
    if (jv->is_bool()) {
        nv = jv->b ? 1 : 0;
    } else if (!json_to_i64(*jv, nv)) {
        out.fail("var_set 'value' must be an integer");
        return;
    }
    v->set(int(nv));
    out.set_str("name", v->name()).set_int("value", v->get());
}

void cmd_log_tail(const Args& in, Reply& out) {
    const bool has_since = in.has("since");
    int64_t since_i = 0;
    if (!opt_i64_arg(in, "since", 0, since_i, out)) return;
    const uint64_t since = since_i > 0 ? uint64_t(since_i) : 0;
    int64_t max_i = 200;
    if (!opt_i64_arg(in, "max", 200, max_i, out)) return;
    if (max_i < 0) max_i = 0;

    const auto slice = read_log_tail(has_since, since, size_t(max_i));
    std::string arr = "[";
    for (size_t i = 0; i < slice.lines.size(); ++i) {
        if (i) arr.push_back(',');
        arr += "{\"seq\":";
        arr += std::to_string(slice.lines[i].seq);
        arr += ",\"text\":";
        arr += json_quote(slice.lines[i].text);
        arr.push_back('}');
    }
    arr.push_back(']');
    out.set_raw("lines", arr).set_int("next", int64_t(slice.next));
}

void cmd_window(const Args& in, Reply& out) {
    const bool want_fs = in.has("fullscreen");
    const bool want_size = in.has("width") || in.has("height");

    if (!window::exists()) {
        if (want_fs || want_size) {
            out.fail("no window (headless)");
            return;
        }
        fill_window_fields(out);
        return;
    }

    bool target_fs = false;
    if (want_fs && !opt_bool_arg(in, "fullscreen", false, target_fs, out)) return;

    int64_t nw = 0;
    int64_t nh = 0;
    if (want_size) {
        uint32_t cw = 0, ch = 0;
        window::client_size(cw, ch);
        if (!opt_i64_arg(in, "width", int64_t(cw), nw, out)) return;
        if (!opt_i64_arg(in, "height", int64_t(ch), nh, out)) return;
        if (nw < 64 || nh < 64 || nw > 16384 || nh > 16384) {
            out.fail("window width/height out of range (64..16384)");
            return;
        }
    }

    if (want_fs) {
        window::set_fullscreen(target_fs);
        // set_fullscreen posts asynchronously to the window thread; give it a brief moment to apply.
        for (int i = 0; i < 50 && window::fullscreen() != target_fs; ++i) Sleep(2);
    }
    if (want_size) {
        window::set_window_size(uint32_t(nw), uint32_t(nh));
        if (!window::fullscreen()) {
            for (int i = 0; i < 25; ++i) {
                uint32_t aw = 0, ah = 0;
                window::client_size(aw, ah);
                if (aw == uint32_t(nw) && ah == uint32_t(nh)) break;
                Sleep(2);
            }
        }
    }

    fill_window_fields(out);
}

void cmd_mem_read(const Args& in, Reply& out) {
    uint64_t addr = 0;
    if (!require_addr(in, addr, out)) return;
    if (!in.has("len")) {
        out.fail("mem_read requires 'len'");
        return;
    }
    int64_t len_i = 0;
    if (!req_i64_arg(in, "len", len_i, out)) return;
    if (len_i < 0 || size_t(len_i) > kMaxMemBytes) {
        out.fail("len must be between 0 and 65536");
        return;
    }
    const size_t len = size_t(len_i);
    if (!check_memory_range(uintptr_t(addr), len, MemAccess::Read)) {
        out.fail("memory range is not readable committed memory");
        return;
    }
    if (len == 0) {
        out.set_hex("addr", addr).set_str("hex", "");
        return;
    }
    std::vector<uint8_t> buf(len);
    std::memcpy(buf.data(), reinterpret_cast<const void*>(uintptr_t(addr)), len);
    out.set_hex("addr", addr).set_str("hex", hex_encode(buf.data(), buf.size()));
}

void cmd_mem_write(const Args& in, Reply& out) {
    uint64_t addr = 0;
    if (!require_addr(in, addr, out)) return;
    const JsonValue* root = args_root(in);
    const JsonValue* hv = root ? root->find("hex") : nullptr;
    if (!hv || !hv->is_string()) {
        out.fail("mem_write requires string 'hex'");
        return;
    }
    std::vector<uint8_t> bytes;
    std::string hex_err;
    if (!hex_decode(hv->s, bytes, hex_err)) {
        out.fail("bad hex: " + hex_err);
        return;
    }
    if (bytes.size() > kMaxMemBytes) {
        out.fail("write exceeds 65536 bytes");
        return;
    }
    if (!check_memory_range(uintptr_t(addr), bytes.size(), MemAccess::Write)) {
        out.fail("memory range is not writable committed memory");
        return;
    }
    if (!bytes.empty()) {
        std::memcpy(reinterpret_cast<void*>(uintptr_t(addr)), bytes.data(), bytes.size());
    }
    out.set_hex("addr", addr).set_int("len", int64_t(bytes.size()));
}

void cmd_peek(const Args& in, Reply& out) {
    uint64_t addr = 0;
    if (!require_addr(in, addr, out)) return;

    std::string type_name;
    if (!opt_str_arg(in, "type", "", type_name, out)) return;
    DataType dt = DataType::U32;
    size_t elem_size = 0;
    if (!parse_type(type_name, dt, elem_size)) {
        out.fail("unknown type: " + type_name);
        return;
    }

    bool big = true;
    if (!parse_endian(in, big, out)) return;

    if (dt == DataType::Cstr) {
        std::string s;
        if (!read_cstr_safe(uintptr_t(addr), s)) {
            out.fail("memory range is not readable committed memory");
            return;
        }
        out.set_str("value", s);
        return;
    }

    int64_t count_i = 1;
    if (!opt_i64_arg(in, "count", 1, count_i, out)) return;
    if (count_i < 1 || uint64_t(count_i) > kMaxMemBytes / elem_size) {
        out.fail("count out of range");
        return;
    }
    const size_t count = size_t(count_i);
    const size_t total = count * elem_size;
    if (!check_memory_range(uintptr_t(addr), total, MemAccess::Read)) {
        out.fail("memory range is not readable committed memory");
        return;
    }

    std::vector<uint8_t> buf(total);
    std::memcpy(buf.data(), reinterpret_cast<const void*>(uintptr_t(addr)), total);

    std::string arr = "[";
    for (size_t i = 0; i < count; ++i) {
        if (i) arr.push_back(',');
        const uint8_t* p = buf.data() + i * elem_size;
        switch (dt) {
        case DataType::U8: arr += std::to_string(unsigned(p[0])); break;
        case DataType::S8: arr += std::to_string(int(static_cast<int8_t>(p[0]))); break;
        case DataType::U16: arr += std::to_string(rd_u16(p, big)); break;
        case DataType::S16: arr += std::to_string(static_cast<int16_t>(rd_u16(p, big))); break;
        case DataType::U32: arr += std::to_string(rd_u32(p, big)); break;
        case DataType::S32: arr += std::to_string(static_cast<int32_t>(rd_u32(p, big))); break;
        case DataType::U64: arr += std::to_string(rd_u64(p, big)); break;
        case DataType::F32: {
            const uint32_t bits = rd_u32(p, big);
            float f = 0.0f;
            std::memcpy(&f, &bits, 4);
            arr += json_format_double(double(f));
            break;
        }
        case DataType::F64: {
            const uint64_t bits = rd_u64(p, big);
            double d = 0.0;
            std::memcpy(&d, &bits, 8);
            arr += json_format_double(d);
            break;
        }
        case DataType::Ptr: {
            char hex[16];
            std::snprintf(hex, sizeof hex, "\"0x%08x\"", unsigned(rd_u32(p, big)));
            arr += hex;
            break;
        }
        case DataType::Cstr: break;
        }
    }
    arr.push_back(']');
    out.set_raw("values", arr);
}

void cmd_poke(const Args& in, Reply& out) {
    uint64_t addr = 0;
    if (!require_addr(in, addr, out)) return;

    std::string type_name;
    if (!opt_str_arg(in, "type", "", type_name, out)) return;
    DataType dt = DataType::U32;
    size_t elem_size = 0;
    if (!parse_type(type_name, dt, elem_size)) {
        out.fail("unknown type: " + type_name);
        return;
    }

    bool big = true;
    if (!parse_endian(in, big, out)) return;

    const JsonValue* root = args_root(in);
    const JsonValue* vv = root ? root->find("values") : nullptr;
    if (!vv || vv->is_null()) {
        out.fail("poke requires 'values'");
        return;
    }

    if (dt == DataType::Cstr) {
        const std::string* sp = nullptr;
        if (vv->is_string()) {
            sp = &vv->s;
        } else if (vv->is_array() && vv->arr.size() == 1 && vv->arr[0].is_string()) {
            sp = &vv->arr[0].s;
        } else {
            out.fail("poke cstr requires a string value");
            return;
        }
        const size_t len = sp->size() + 1;
        if (len > kMaxMemBytes) {
            out.fail("cstr write exceeds 65536 bytes");
            return;
        }
        if (!check_memory_range(uintptr_t(addr), len, MemAccess::Write)) {
            out.fail("memory range is not writable committed memory");
            return;
        }
        std::memcpy(reinterpret_cast<void*>(uintptr_t(addr)), sp->c_str(), len);
        out.set_hex("addr", addr).set_int("len", int64_t(len));
        return;
    }

    std::vector<const JsonValue*> elems;
    if (vv->is_array()) {
        elems.reserve(vv->arr.size());
        for (const auto& e : vv->arr) elems.push_back(&e);
    } else {
        elems.push_back(vv);
    }
    if (elems.empty()) {
        out.fail("poke 'values' must not be empty");
        return;
    }
    if (elems.size() > kMaxMemBytes / elem_size) {
        out.fail("poke write exceeds 65536 bytes");
        return;
    }

    std::vector<uint8_t> buf(elems.size() * elem_size);
    for (size_t i = 0; i < elems.size(); ++i) {
        uint8_t* p = buf.data() + i * elem_size;
        const JsonValue& ev = *elems[i];
        switch (dt) {
        case DataType::U8:
        case DataType::U16:
        case DataType::U32:
        case DataType::U64:
        case DataType::Ptr: {
            uint64_t u = 0;
            if (!json_to_u64(ev, u)) {
                out.fail("invalid unsigned integer in values");
                return;
            }
            if (dt == DataType::U8) p[0] = uint8_t(u);
            else if (dt == DataType::U16) wr_u16(p, uint16_t(u), big);
            else if (dt == DataType::U32 || dt == DataType::Ptr) wr_u32(p, uint32_t(u), big);
            else wr_u64(p, u, big);
            break;
        }
        case DataType::S8:
        case DataType::S16:
        case DataType::S32: {
            int64_t s = 0;
            if (!json_to_i64(ev, s)) {
                out.fail("invalid signed integer in values");
                return;
            }
            if (dt == DataType::S8) p[0] = uint8_t(static_cast<int8_t>(s));
            else if (dt == DataType::S16) wr_u16(p, uint16_t(static_cast<int16_t>(s)), big);
            else wr_u32(p, uint32_t(static_cast<int32_t>(s)), big);
            break;
        }
        case DataType::F32: {
            double d = 0.0;
            if (!json_to_f64(ev, d)) {
                out.fail("invalid float in values");
                return;
            }
            const float f = float(d);
            uint32_t bits = 0;
            std::memcpy(&bits, &f, 4);
            wr_u32(p, bits, big);
            break;
        }
        case DataType::F64: {
            double d = 0.0;
            if (!json_to_f64(ev, d)) {
                out.fail("invalid double in values");
                return;
            }
            uint64_t bits = 0;
            std::memcpy(&bits, &d, 8);
            wr_u64(p, bits, big);
            break;
        }
        case DataType::Cstr: break;
        }
    }

    if (!check_memory_range(uintptr_t(addr), buf.size(), MemAccess::Write)) {
        out.fail("memory range is not writable committed memory");
        return;
    }
    std::memcpy(reinterpret_cast<void*>(uintptr_t(addr)), buf.data(), buf.size());
    out.set_hex("addr", addr).set_int("len", int64_t(buf.size()));
}

void cmd_call(const Args& in, Reply& out) {
    uint64_t addr = 0;
    if (!require_addr(in, addr, out)) return;

    if (!check_memory_range(uintptr_t(addr), 1, MemAccess::Exec)) {
        out.fail("call address is not executable committed memory");
        return;
    }

    uint64_t a[4] = {0, 0, 0, 0};
    const JsonValue* root = args_root(in);
    if (const JsonValue* av = root ? root->find("args") : nullptr; av && !av->is_null()) {
        if (av->is_array()) {
            if (av->arr.size() > 4) {
                out.fail("call supports at most 4 arguments");
                return;
            }
            for (size_t i = 0; i < av->arr.size(); ++i) {
                int64_t v = 0;
                if (!json_to_i64(av->arr[i], v)) {
                    out.fail("call arguments must be integers or hex strings");
                    return;
                }
                a[i] = static_cast<uint64_t>(v);
            }
        } else {
            int64_t v = 0;
            if (!json_to_i64(*av, v)) {
                out.fail("call arguments must be integers or hex strings");
                return;
            }
            a[0] = static_cast<uint64_t>(v);
        }
    }

    std::string ret;
    if (!opt_str_arg(in, "ret", "u64", ret, out)) return;
    const uintptr_t fn_addr = uintptr_t(addr);
    if (ret == "u64") {
        using Fn = uint64_t (*)(uint64_t, uint64_t, uint64_t, uint64_t);
        const uint64_t r = reinterpret_cast<Fn>(fn_addr)(a[0], a[1], a[2], a[3]);
        out.set_raw("ret", std::to_string(r));
    } else if (ret == "u32") {
        using Fn = uint32_t (*)(uint64_t, uint64_t, uint64_t, uint64_t);
        const uint32_t r = reinterpret_cast<Fn>(fn_addr)(a[0], a[1], a[2], a[3]);
        out.set_int("ret", int64_t(r));
    } else if (ret == "f32") {
        using Fn = float (*)(uint64_t, uint64_t, uint64_t, uint64_t);
        const float r = reinterpret_cast<Fn>(fn_addr)(a[0], a[1], a[2], a[3]);
        out.set_num("ret", double(r));
    } else if (ret == "none") {
        using Fn = void (*)(uint64_t, uint64_t, uint64_t, uint64_t);
        reinterpret_cast<Fn>(fn_addr)(a[0], a[1], a[2], a[3]);
        out.set_raw("ret", "null");
    } else {
        out.fail("unknown ret type: " + ret);
    }
}

void cmd_quit(const Args& in, Reply& out) {
    int64_t code_i = 0;
    if (!opt_i64_arg(in, "code", 0, code_i, out)) return;
    const int code = int(code_i);
    out.set_int("code", code);
    schedule_quit(code);
}

}  // namespace

void register_core_commands() {
    add_command("ping", kAnyThread, cmd_ping, "liveness check; answers pong: true");
    add_command("help", kAnyThread, cmd_help, "list all registered commands");
    add_command("info", kAnyThread, cmd_info, "process, port, game, paths and headless flag");
    add_command("status", kAnyThread, cmd_status, "tick/frame counts, pause state, fps, window state");
    add_command("pause", kAnyThread, cmd_pause, "pause the game thread at its next tick");
    add_command("resume", kAnyThread, cmd_resume, "resume the paused game thread");
    add_command("step", kAnyThread, cmd_step, "run N ticks then park again (default ticks=1)");
    add_command("wait", kAnyThread, cmd_wait, "wait for ticks/frames/until_tick/until_frame");
    add_command("screenshot", kAnyThread, cmd_screenshot, "capture a 32-bit BMP of the next shown frame");
    add_command("pad", kAnyThread, cmd_pad, "queue a GOWC_PADSCRIPT sequence for port 0");
    add_command("pad_clear", kAnyThread, cmd_pad_clear, "stop all harness pad script steps");
    add_command("input_mode", kAnyThread, cmd_input_mode, "toggle script_only pad input mode");
    add_command("settings_get", kAnyThread, cmd_settings_get, "read one or all PC settings");
    add_command("settings_set", kAnyThread, cmd_settings_set, "change and save a PC setting");
    add_command("button_icons", kAnyThread, cmd_button_icons,
                "read or set the button prompts shown (mode=auto|xbox|keyboard|ps; saved like a setting)");
    add_command("var_list", kAnyThread, cmd_var_list, "list all runtime debug variables");
    add_command("var_get", kAnyThread, cmd_var_get, "read a runtime debug variable");
    add_command("var_set", kAnyThread, cmd_var_set, "set a runtime debug variable");
    add_command("log_tail", kAnyThread, cmd_log_tail, "read recent gowc.log lines from memory");
    add_command("window", kAnyThread, cmd_window, "query or resize/toggle fullscreen on the window");
    add_command("mem_read", kAnyThread, cmd_mem_read, "read raw bytes as hex from readable memory");
    add_command("mem_write", kGameThread, cmd_mem_write, "write hex bytes to writable memory on the game thread");
    add_command("peek", kAnyThread, cmd_peek, "read typed values (u8..f64, ptr, cstr) from memory");
    add_command("poke", kGameThread, cmd_poke, "write typed values to memory on the game thread");
    add_command("call", kGameThread, cmd_call, "call a native x64 function on the game thread");
    add_command("quit", kAnyThread, cmd_quit, "reply, remove discovery file, and exit the process");
    register_input_inject_commands();
    register_frame_stats_commands();
    platform::crash_report::register_harness_commands();   // crash_test
}

}  // namespace gowc::harness::detail
