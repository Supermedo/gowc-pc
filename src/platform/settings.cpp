// SuperMedo God of War Collection PC - the PC settings, see settings.h.
#include "platform/settings.h"

#ifdef _WIN32
#include <windows.h>
#else
#include "platform/linux_compat.h"
#endif

#include <atomic>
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
    {"ShowFPS", 0, 0, 1},
    {"RenderHeight", 0, 0, 4320},
    {"CameraFov", 100, 75, 150},
    {"CameraDistance", 100, 80, 130},
    {"PhotoMode", 0, 0, 1},
    {"ControlPreset", 0, 0, 4},
    {"CustomButtons", 0x1ac688, 0, 0x1fffff},   // (each action on its own button: 0 1 2 3 4 5 6)
    {"CustomFlags", 0, 0, 0xff},
    {"VibrationStrength", 3, 0, 3},   // (PC feature) Max: the games' hits are short pulses, only felt on today's pads at Max
    {"DLSSModel", 0, 0, 3},           // (PC test feature) Auto: the DLSS DLL's own preset
    {"FPSCounterSize", 2, 0, 2},      // (issue #79) Large: the size it has always had
    {"HideCursor", 1, 0, 1},          // (issue #106)
    {"HUDOpacity", 100, 0, 100},      // (issue #111)
    {"TrophySound", 1, 0, 1},         // (issue #97)
    {"AutoQTE", 0, 0, 1},             // (request #11)
    {"CheatHealth", 0, 0, 1},         // (request #13)
    {"CheatMagic", 0, 0, 1},
    {"CheatRage", 0, 0, 1},
    {"OrbMultiplier", 0, 0, 3},
    {"WideScreen", 0, 0, 1},          // (requests #31, #48, #116)
    {"TextureDump", 0, 0, 1},         // (request #19)
    {"Costume", 0, 0, 7},             // (request #87; GOW1 has 5)
    {"HudAspect", 0, 0, 2},           // GOW1 HUD aspect: 0 Original, 1 Centered, 2 Anchored
};

// values written by name
const char* const kUpscalerNames[] = {"Off", "DLSS", "FSR"};
const char* const kUpscaleModeNames[] = {"Native", "Quality", "Balanced", "Performance", "UltraPerformance"};
const char* const kControlPresetNames[] = {"Classic", "ClassicPlus", "Modern", "Southpaw", "Custom"};
const char* const kVibrationStrengthNames[] = {"Light", "Original", "Strong", "Max"};
const char* const kDlssModelNames[] = {"Auto", "K", "M", "L"};
const char* const kFpsCounterSizeNames[] = {"Small", "Medium", "Large"};
const char* const kHudAspectNames[] = {"Original", "Centered", "Anchored"};
int value_count(Key k, const char* const** names) {
    if (k == kHudAspect) { *names = kHudAspectNames; return 3; }
    if (k == kFpsCounterSize) { *names = kFpsCounterSizeNames; return 3; }
    if (k == kUpscaler) { *names = kUpscalerNames; return 3; }
    if (k == kUpscaleMode) { *names = kUpscaleModeNames; return 5; }
    if (k == kControlPreset) { *names = kControlPresetNames; return 5; }
    if (k == kVibrationStrength) { *names = kVibrationStrengthNames; return 4; }
    if (k == kDlssModel) { *names = kDlssModelNames; return 4; }
    return 0;
}
// a value as written: a name (any case; DLAA / NativeAA also stand for Native) or a number
int parse_value(Key k, const char* text) {
    while (*text == ' ' || *text == '\t') ++text;
    char v[32];
    size_t n = 0;
    while (text[n] && text[n] != '\r' && text[n] != '\n' && text[n] != ' ' && text[n] != ';' && n + 1 < sizeof v) v[n] = text[n], ++n;
    v[n] = 0;
    const char* const* names = nullptr;
    const int count = value_count(k, &names);
    for (int i = 0; i < count; ++i)
        if (_stricmp(v, names[i]) == 0) return i;
    if (k == kUpscaleMode && (_stricmp(v, "DLAA") == 0 || _stricmp(v, "NativeAA") == 0)) return 0;
    return std::atoi(v);
}

std::atomic<int> g_val[kKeyCount];
std::once_flag g_once;
std::mutex g_file_lock;

#ifdef _WIN32
std::wstring file_path() {
    wchar_t exe[MAX_PATH];
    const DWORD n = GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring p(exe, n);
    const size_t slash = p.find_last_of(L"\\/");
    return (slash == std::wstring::npos ? std::wstring() : p.substr(0, slash + 1)) + L"settings.ini";
}
#else
std::string file_path() { return (gowc::linux_compat::exe_dir() / "settings.ini").string(); }
#endif

int clamp(Key k, int v) { return v < kDefs[k].lo ? kDefs[k].lo : v > kDefs[k].hi ? kDefs[k].hi : v; }

void load() {
    for (int k = 0; k < kKeyCount; ++k) g_val[k] = kDefs[k].def;
#ifdef _WIN32
    FILE* f = _wfopen(file_path().c_str(), L"rb");
#else
    FILE* f = std::fopen(file_path().c_str(), "rb");
#endif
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
#ifdef _WIN32
    FILE* f = _wfopen(file_path().c_str(), L"wb");
#else
    FILE* f = std::fopen(file_path().c_str(), "wb");
#endif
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

const char* key_name(Key k) { return k >= 0 && k < kKeyCount ? kDefs[k].name : nullptr; }
int default_value(Key k) { return k >= 0 && k < kKeyCount ? kDefs[k].def : 0; }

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
    if (k == kRenderScale) window::set_window_size(uint32_t(1280 * v), uint32_t(720 * v));   // fitted to the screen
    save();
}

}  // namespace gowc::platform::settings
