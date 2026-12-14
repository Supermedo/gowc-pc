// SuperMedo God of War Collection PC - the PC settings, see settings.h.
#include "platform/settings.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>

#include "platform/input_bindings.h"
#include "platform/window.h"

namespace gowc::platform::settings {
namespace {

struct Def {
    const char* name;
    int def, lo, hi;
};
constexpr Def kDefs[kKeyCount] = {
    {"Fullscreen", 0, 0, 1},
    {"TextureFilter", 2, 0, 2},
    {"Vibration", 1, 0, 1},
    {"BackgroundAudio", 1, 0, 1},
    {"WindowWidth", 1280, 320, 7680},
    {"WindowHeight", 720, 240, 4320},
    {"UnlockedFPS", 0, 0, 1},
    {"MaxFPS", 0, 0, 1000},
    {"RenderScale", 1, 1, 3},
    {"VSync", 1, 0, 1},
    {"AntiAliasing", 0, 0, 1},
    {"Upscaler", 0, 0, 2},
    {"UpscaleMode", 1, 0, 4},
    {"Sharpness", 3, 0, 10},
    {"AspectRatio", 0, 0, 5},
    {"HudAspect", 0, 0, 4},
    {"CutsceneAspect", 0, 0, 4},
};

// values written by name
const char* const kUpscalerNames[] = {"Off", "DLSS", "FSR"};
const char* const kUpscaleModeNames[] = {"Native", "Quality", "Balanced", "Performance", "UltraPerformance"};
const char* const kAspectRatioNames[] = {"Auto", "4:3", "16:10", "16:9", "21:9", "32:9"};
const char* const kHudAspectNames[] = {"Wide", "Wide4:3", "16:9", "4:3", "Stretch"};
const char* const kCutsceneAspectNames[] = {"Auto", "4:3", "16:9", "Fill", "Stretch"};
int value_count(Key k, const char* const** names) {
    if (k == kUpscaler) { *names = kUpscalerNames; return 3; }
    if (k == kUpscaleMode) { *names = kUpscaleModeNames; return 5; }
    if (k == kAspectRatio) { *names = kAspectRatioNames; return 6; }
    if (k == kHudAspect) { *names = kHudAspectNames; return 5; }
    if (k == kCutsceneAspect) { *names = kCutsceneAspectNames; return 5; }
    return 0;
}
// a value as written: a name (any case; DLAA / NativeAA -> Native, PS2 / Original PS2 -> 4:3) or a number
int parse_value(Key k, const char* text) {
    while (*text == ' ' || *text == '\t') ++text;
    char v[32];
    size_t n = 0;
    while (text[n] && text[n] != '\r' && text[n] != '\n' && text[n] != ';' && n + 1 < sizeof v) v[n] = text[n], ++n;
    while (n > 0 && (v[n - 1] == ' ' || v[n - 1] == '\t')) --n;
    v[n] = 0;
    const char* const* names = nullptr;
    const int count = value_count(k, &names);
    for (int i = 0; i < count; ++i)
        if (_stricmp(v, names[i]) == 0) return i;
    if (k == kUpscaleMode && (_stricmp(v, "DLAA") == 0 || _stricmp(v, "NativeAA") == 0)) return 0;
    if ((k == kAspectRatio || k == kCutsceneAspect) &&
        (_stricmp(v, "PS2") == 0 || _stricmp(v, "Original PS2") == 0 || _stricmp(v, "Original PS2 (4:3)") == 0))
        return 1;
    if (k == kHudAspect) {
        if (_stricmp(v, "Wide (16:9)") == 0 || _stricmp(v, "Wide16:9") == 0 || _stricmp(v, "Ultrawide") == 0 || _stricmp(v, "Auto") == 0)
            return 0;
        if (_stricmp(v, "Wide (PS2 4:3)") == 0 || _stricmp(v, "WidePS2") == 0 || _stricmp(v, "Ultrawide4:3") == 0)
            return 1;
        if (_stricmp(v, "Centered") == 0) return 2;
        if (_stricmp(v, "PS2") == 0 || _stricmp(v, "Original PS2") == 0 || _stricmp(v, "Original PS2 (4:3)") == 0)
            return 3;
        if (_stricmp(v, "Match") == 0 || _stricmp(v, "Match Gameplay") == 0 || _stricmp(v, "Full") == 0)
            return 4;
    }
    if (k == kCutsceneAspect && (_stricmp(v, "Fill (Zoom)") == 0 || _stricmp(v, "Zoom") == 0))
        return 3;
    return std::atoi(v);
}

std::atomic<int> g_val[kKeyCount];
std::once_flag g_once;
std::mutex g_file_lock;

std::wstring file_path() {
    wchar_t exe[MAX_PATH];
    const DWORD n = GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring p(exe, n);
    const size_t slash = p.find_last_of(L"\\/");
    return (slash == std::wstring::npos ? std::wstring() : p.substr(0, slash + 1)) + L"settings.ini";
}

int clamp(Key k, int v) { return v < kDefs[k].lo ? kDefs[k].lo : v > kDefs[k].hi ? kDefs[k].hi : v; }

void load() {
    for (int k = 0; k < kKeyCount; ++k) g_val[k] = kDefs[k].def;
    FILE* f = _wfopen(file_path().c_str(), L"rb");
    if (!f) return;
    char line[256];
    while (std::fgets(line, sizeof line, f)) {
        char* eq = std::strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        bool known = false;
        for (int k = 0; k < kKeyCount; ++k)
            if (_stricmp(line, kDefs[k].name) == 0) g_val[k] = clamp(Key(k), parse_value(Key(k), eq + 1)), known = true;
        if (!known) bindings::load_line(line, eq + 1);   // PC controls lines
    }
    std::fclose(f);
}

void ensure() { std::call_once(g_once, load); }

void save() {
    std::lock_guard lk(g_file_lock);
    FILE* f = _wfopen(file_path().c_str(), L"wb");
    if (!f) return;
    std::fputs("; God of War Collection PC settings\r\n", f);
    for (int k = 0; k < kKeyCount; ++k) {
        if (const char* n = value_name(Key(k), g_val[k].load())) std::fprintf(f, "%s=%s\r\n", kDefs[k].name, n);
        else std::fprintf(f, "%s=%d\r\n", kDefs[k].name, g_val[k].load());
    }
    bindings::save_lines(f);   // PC controls (platform/input_bindings.cpp)
    std::fclose(f);
}

}  // namespace

const char* value_name(Key k, int v) {
    const char* const* names = nullptr;
    const int count = value_count(k, &names);
    return v >= 0 && v < count ? names[v] : nullptr;
}

int menu_var(const char* name) {
    static const struct { const char* name; Key key; } kNames[] = {
        {"PC_AntiAliasing", kAntiAliasing}, {"PC_AntiAl_B", kAntiAliasing},
        {"PC_VSync", kVSync}, {"PC_VSync_A", kVSync},
        {"PC_Resolution", kRenderScale}, {"PC_ResScl", kRenderScale},
        {"PC_UnlockedFps", kUnlockedFps}, {"PC_Unlock", kUnlockedFps},
        {"PC_Vibrat", kVibration},
    };
    for (const auto& n : kNames)
        if (std::strcmp(name, n.name) == 0) return n.key;
    return -1;
}

void save_now() {
    ensure();
    save();
}

int get(Key k) {
    ensure();
    return g_val[k].load();
}

void set(Key k, int v) {
    ensure();
    v = clamp(k, v);
    if (g_val[k].exchange(v) == v) return;
    if (k == kFullscreen && window::fullscreen() != (v != 0)) window::set_fullscreen(v != 0);
    if (k == kRenderScale) {
        uint32_t cw = 0, ch = 0;
        if (window::exists()) window::client_size(cw, ch);
        const int ar = g_val[kAspectRatio].load();
        const double wa = (cw > 0 && ch > 0) ? (double(cw) / double(ch)) : (16.0 / 9.0);
        uint32_t w = uint32_t(1280 * v);
        if (ar == 1) {
            w = uint32_t(960 * v);
        } else if (ar == 2) {
            w = uint32_t(1152 * v);
        } else if (ar != 3 && wa > (16.0 / 9.0) * 1.01) {
            // Preserve ultrawide client window ratio (snapping near-16:9 to 16:9, clamped to 4.0) without coupling to RSX.
            w = uint32_t(std::lround(720.0 * v * std::min(wa, 4.0)));
        }
        window::set_window_size(w, uint32_t(720 * v));   // fitted to the screen
    }
    save();
}

}  // namespace gowc::platform::settings
