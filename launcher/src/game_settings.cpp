#include "game_settings.hpp"
#include "paths.hpp"
#include "util.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <string_view>
#include <utility>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <cwctype>
#include <windows.h>
#endif

namespace fs = std::filesystem;

namespace gowc {
namespace {
using namespace gowc::util;

constexpr const char* kUpscalerFileNames[3] = {"Off", "DLSS", "FSR"};
constexpr const char* kUpscaleModeFileNames[5] = {
    "Native", "Quality", "Balanced", "Performance", "UltraPerformance"
};
constexpr const char* kControlPresetFileNames[5] = {
    "Classic", "ClassicPlus", "Modern", "Southpaw", "Custom"
};
constexpr const char* kVibrationStrengthFileNames[4] = {
    "Light", "Original", "Strong", "Max"
};
constexpr const char* kFpsCounterSizeFileNames[3] = {
    "Small", "Medium", "Large"
};

constexpr int kRenderHeightPresets[] = {720, 1080, 1440, 2160};

struct ResolutionPreset {
    int w;
    int h;
};

constexpr ResolutionPreset kResPresets[] = {
    {1280, 720},
    {1280, 800},
    {1920, 1080},
    {2560, 1440},
    {3440, 1440},
    {3840, 2160},
};

constexpr int kMaxFpsPresets[] = {0, 60, 90, 120, 144, 165, 240};

std::string_view strip_inline_comment(std::string_view v) {
    v = trim_sv(v);
    auto semi = v.find(';');
    if (semi != std::string_view::npos) v = trim_sv(v.substr(0, semi));
    return v;
}

int parse_int_clamped(std::string_view v, int lo, int hi, int fallback) {
    v = strip_inline_comment(v);
    if (v.empty()) return fallback;
    std::string tmp(v);
    char* end = nullptr;
    long parsed = std::strtol(tmp.c_str(), &end, 10);
    if (end == tmp.c_str()) return fallback;
    return static_cast<int>(std::clamp<long>(parsed, lo, hi));
}

int parse_upscaler(std::string_view v) {
    v = strip_inline_comment(v);
    for (int i = 0; i < 3; ++i) {
        if (iequals_ascii(v, kUpscalerFileNames[i])) return i;
    }
    return parse_int_clamped(v, 0, 2, 0);
}

int parse_upscale_mode(std::string_view v) {
    v = strip_inline_comment(v);
    for (int i = 0; i < 5; ++i) {
        if (iequals_ascii(v, kUpscaleModeFileNames[i])) return i;
    }
    if (iequals_ascii(v, "DLAA") || iequals_ascii(v, "NativeAA")) return 0;
    return parse_int_clamped(v, 0, 4, 1);
}

int parse_control_preset(std::string_view v) {
    v = strip_inline_comment(v);
    for (int i = 0; i < 5; ++i) {
        if (iequals_ascii(v, kControlPresetFileNames[i])) return i;
    }
    if (iequals_ascii(v, "Classic+")) return 1;
    return parse_int_clamped(v, 0, 4, 0);
}

int parse_vibration_strength(std::string_view v) {
    v = strip_inline_comment(v);
    for (int i = 0; i < 4; ++i) {
        if (iequals_ascii(v, kVibrationStrengthFileNames[i])) return i;
    }
    return parse_int_clamped(v, 0, 3, 3);
}

int parse_fps_counter_size(std::string_view v) {
    v = strip_inline_comment(v);
    for (int i = 0; i < 3; ++i) {
        if (iequals_ascii(v, kFpsCounterSizeFileNames[i])) return i;
    }
    return parse_int_clamped(v, 0, 2, 2);
}

bool is_control_section_key(std::string_view key) {
    return iequals_ascii(key, "ButtonIcons") ||
           iequals_ascii(key, "ControlsKey") ||
           istarts_with_ascii(key, "Bind.");
}

struct KeyValue {
    const char* name;
    std::string value;
};

std::vector<KeyValue> serialize_known_keys(const GameSettings& s) {
    const int up = std::clamp(s.upscaler, 0, 2);
    const int um = std::clamp(s.upscale_mode, 0, 4);
    const int cp = std::clamp(s.control_preset, 0, 4);
    const int vs = std::clamp(s.vibration_strength, 0, 3);
    return {
        {"Fullscreen", s.fullscreen ? "1" : "0"},
        {"TextureFilter", std::to_string(std::clamp(s.texture_filter, 0, 2))},
        {"Vibration", s.vibration ? "1" : "0"},
        {"BackgroundAudio", s.background_audio ? "1" : "0"},
        {"WindowWidth", std::to_string(std::clamp(s.window_width, 320, 7680))},
        {"WindowHeight", std::to_string(std::clamp(s.window_height, 240, 4320))},
        {"UnlockedFPS", s.unlocked_fps ? "1" : "0"},
        {"MaxFPS", std::to_string(std::clamp(s.max_fps, 0, 1000))},
        {"RenderScale", std::to_string(std::clamp(s.render_scale, 1, 3))},
        {"VSync", s.vsync ? "1" : "0"},
        {"AntiAliasing", s.anti_aliasing ? "1" : "0"},
        {"Upscaler", kUpscalerFileNames[up]},
        {"UpscaleMode", kUpscaleModeFileNames[um]},
        {"Sharpness", std::to_string(std::clamp(s.sharpness, 0, 10))},
        {"ShowFPS", s.show_fps ? "1" : "0"},
        {"FPSCounterSize", kFpsCounterSizeFileNames[std::clamp(s.fps_counter_size, 0, 2)]},
        {"RenderHeight", std::to_string(std::clamp(s.render_height, 0, 4320))},
        {"CameraFov", std::to_string(std::clamp(s.camera_fov, 75, 150))},
        {"CameraDistance", std::to_string(std::clamp(s.camera_distance, 80, 130))},
        {"PhotoMode", s.photo_mode ? "1" : "0"},
        {"ExperimentalCameraWarned", s.experimental_warned ? "1" : "0"},
        {"ControlPreset", kControlPresetFileNames[cp]},
        {"VibrationStrength", kVibrationStrengthFileNames[vs]},
        {"ButtonIcons", std::to_string(std::clamp(s.button_icons, 0, 3))},
    };
}

bool has_file_ci(const fs::path& dir, std::string_view target_name) {
    std::error_code ec;
    if (fs::is_regular_file(dir / target_name, ec)) return true;
    for (auto it = fs::directory_iterator(dir, fs::directory_options::skip_permission_denied, ec);
         !ec && it != fs::directory_iterator();
         it.increment(ec)) {
        std::error_code st_ec;
        if (!it->is_regular_file(st_ec)) continue;
        if (iequals_ascii(it->path().filename().string(), target_name)) return true;
    }
    return false;
}

bool detect_nvidia_gpu() {
#ifdef _WIN32
    DISPLAY_DEVICEW dd{};
    dd.cb = sizeof(dd);
    for (DWORD i = 0; EnumDisplayDevicesW(nullptr, i, &dd, 0); ++i) {
        std::wstring id(dd.DeviceID);
        for (wchar_t& ch : id) ch = static_cast<wchar_t>(std::towupper(ch));
        if (id.find(L"VEN_10DE") != std::wstring::npos) return true;
    }
    return false;
#else
    std::error_code ec;
    const fs::path drm_dir("/sys/class/drm");
    if (fs::is_directory(drm_dir, ec)) {
        for (auto it = fs::directory_iterator(drm_dir, fs::directory_options::skip_permission_denied, ec);
             !ec && it != fs::directory_iterator();
             it.increment(ec)) {
            std::string name = it->path().filename().string();
            // Match card0, card1, ... (skip connector entries like card0-DP-1)
            if (!name.starts_with("card") || name.find('-') != std::string::npos) continue;
            std::ifstream vf(it->path() / "device" / "vendor");
            if (!vf) continue;
            std::string vendor;
            std::getline(vf, vendor);
            std::string_view v = trim_sv(vendor);
            if (iequals_ascii(v, "0x10de")) return true;
        }
    }
    if (fs::is_regular_file("/proc/driver/nvidia/version", ec)) return true;
    return false;
#endif
}

}  // namespace

UpscalerAvailability detect_upscaler_availability(
    const fs::path& game_dir,
    std::optional<bool> has_nvidia_gpu_override) {
    UpscalerAvailability avail;
    std::error_code ec;
    if (!fs::is_directory(game_dir, ec)) return avail;

    const bool has_fsr_dlls =
        has_file_ci(game_dir, "amd_fidelityfx_loader_dx12.dll") &&
        has_file_ci(game_dir, "amd_fidelityfx_upscaler_dx12.dll");
    avail.fsr = has_fsr_dlls;

    const bool has_dlss_dlls =
        has_file_ci(game_dir, "gowc_ngx.dll") &&
        has_file_ci(game_dir, "nvngx_dlss.dll");
    if (has_dlss_dlls) {
        avail.dlss = has_nvidia_gpu_override.has_value() ? *has_nvidia_gpu_override : detect_nvidia_gpu();
    }
    return avail;
}

int effective_upscaler(int saved_upscaler, const UpscalerAvailability& avail) {
    if (saved_upscaler == 1 && avail.dlss) return 1;
    if (saved_upscaler == 2 && avail.fsr) return 2;
    return 0;
}

std::vector<int> available_upscalers(const UpscalerAvailability& avail) {
    std::vector<int> out = {0};
    if (avail.dlss) out.push_back(1);
    if (avail.fsr) out.push_back(2);
    return out;
}

GameSettings load_game_settings(const fs::path& game_dir) {
    GameSettings s;
    fs::path ini_path = game_dir / "settings.ini";
    std::ifstream in(ini_path, std::ios::binary);
    if (!in) return s;

    std::string line;
    bool first = true;
    while (std::getline(in, line)) {
        if (first) {
            first = false;
            if (line.size() >= 3 && static_cast<uint8_t>(line[0]) == 0xEF &&
                static_cast<uint8_t>(line[1]) == 0xBB && static_cast<uint8_t>(line[2]) == 0xBF) {
                line.erase(0, 3);
            }
        }
        std::string_view sv = trim_sv(line);
        if (sv.empty() || sv.front() == ';' || sv.front() == '#') continue;
        auto eq = sv.find('=');
        if (eq == std::string_view::npos) continue;
        std::string_view k = trim_sv(sv.substr(0, eq));
        std::string_view v = sv.substr(eq + 1);

        if (iequals_ascii(k, "Fullscreen"))            s.fullscreen = parse_int_clamped(v, 0, 1, 0) != 0;
        else if (iequals_ascii(k, "TextureFilter"))    s.texture_filter = parse_int_clamped(v, 0, 2, 2);
        else if (iequals_ascii(k, "Vibration"))        s.vibration = parse_int_clamped(v, 0, 1, 1) != 0;
        else if (iequals_ascii(k, "VibrationStrength")) s.vibration_strength = parse_vibration_strength(v);
        else if (iequals_ascii(k, "BackgroundAudio"))  s.background_audio = parse_int_clamped(v, 0, 1, 1) != 0;
        else if (iequals_ascii(k, "WindowWidth"))      s.window_width = parse_int_clamped(v, 320, 7680, 1280);
        else if (iequals_ascii(k, "WindowHeight"))     s.window_height = parse_int_clamped(v, 240, 4320, 720);
        else if (iequals_ascii(k, "UnlockedFPS"))      s.unlocked_fps = parse_int_clamped(v, 0, 1, 0) != 0;
        else if (iequals_ascii(k, "MaxFPS"))           s.max_fps = parse_int_clamped(v, 0, 1000, 0);
        else if (iequals_ascii(k, "RenderScale"))      s.render_scale = parse_int_clamped(v, 1, 3, 1);
        else if (iequals_ascii(k, "RenderHeight"))     s.render_height = parse_int_clamped(v, 0, 4320, 0);
        else if (iequals_ascii(k, "VSync"))            s.vsync = parse_int_clamped(v, 0, 1, 1) != 0;
        else if (iequals_ascii(k, "AntiAliasing"))     s.anti_aliasing = parse_int_clamped(v, 0, 1, 0) != 0;
        else if (iequals_ascii(k, "Upscaler"))         s.upscaler = parse_upscaler(v);
        else if (iequals_ascii(k, "UpscaleMode"))      s.upscale_mode = parse_upscale_mode(v);
        else if (iequals_ascii(k, "Sharpness"))        s.sharpness = parse_int_clamped(v, 0, 10, 3);
        else if (iequals_ascii(k, "ShowFPS"))          s.show_fps = parse_int_clamped(v, 0, 1, 0) != 0;
        else if (iequals_ascii(k, "FPSCounterSize"))   s.fps_counter_size = parse_fps_counter_size(v);
        else if (iequals_ascii(k, "CameraFov"))        s.camera_fov = parse_int_clamped(v, 75, 150, 100);
        else if (iequals_ascii(k, "CameraDistance"))   s.camera_distance = parse_int_clamped(v, 80, 130, 100);
        else if (iequals_ascii(k, "PhotoMode"))        s.photo_mode = parse_int_clamped(v, 0, 1, 0) != 0;
        else if (iequals_ascii(k, "ExperimentalCameraWarned")) s.experimental_warned = parse_int_clamped(v, 0, 1, 0) != 0;
        else if (iequals_ascii(k, "ControlPreset"))    s.control_preset = parse_control_preset(v);
        else if (iequals_ascii(k, "ButtonIcons")) {
            int bi = parse_int_clamped(v, -1, 1000, 0);
            // Match upstream input_bindings.cpp: out-of-range values reset to 0 (Auto), not clamped to 3.
            s.button_icons = (bi < 0 || bi > 3) ? 0 : bi;
        }
    }
    return s;
}

bool apply_settings_patch_impl(
    const fs::path& game_dir,
    const std::vector<std::pair<std::string, std::string>>& updates) {
    std::error_code ec;
    fs::create_directories(game_dir, ec);
    if (ec) return false;
    fs::path ini_path = game_dir / "settings.ini";

    std::error_code ex_ec;
    const bool existed = fs::exists(ini_path, ex_ec);
    if (ex_ec) return false;  // Unable to stat existing path; do not risk clobbering.

    std::vector<bool> written(updates.size(), false);
    std::vector<std::string> out_lines;

    if (existed) {
        std::ifstream in(ini_path, std::ios::binary);
        if (!in.is_open()) return false;  // Unreadable existing file; abort instead of overwriting!
        std::string line;
        bool first = true;
        while (std::getline(in, line)) {
            if (first) {
                first = false;
                if (line.size() >= 3 && static_cast<uint8_t>(line[0]) == 0xEF &&
                    static_cast<uint8_t>(line[1]) == 0xBB && static_cast<uint8_t>(line[2]) == 0xBF) {
                    line.erase(0, 3);
                }
            }
            if (!line.empty() && line.back() == '\r') line.pop_back();
            std::string_view sv = trim_sv(line);
            bool replaced = false;
            if (!sv.empty() && sv.front() != ';' && sv.front() != '#') {
                auto eq = sv.find('=');
                if (eq != std::string_view::npos) {
                    std::string_view key = trim_sv(sv.substr(0, eq));
                    for (size_t i = 0; i < updates.size(); ++i) {
                        if (iequals_ascii(key, updates[i].first)) {
                            if (!written[i]) {
                                out_lines.push_back(updates[i].first + "=" + updates[i].second);
                                written[i] = true;
                            }
                            replaced = true;
                            break;
                        }
                    }
                }
            }
            if (!replaced) {
                out_lines.push_back(std::move(line));
            }
        }
        if (in.bad() || (!in.eof() && in.fail())) return false;  // Stream I/O error mid-read
    } else {
        out_lines.emplace_back("; God of War Collection PC settings");
    }

    // Insert missing non-control settings right before "; controls (PC)" if present,
    // and append missing control keys (ButtonIcons, ControlsKey, Bind.*) at the end.
    size_t insert_pos = out_lines.size();
    for (size_t i = 0; i < out_lines.size(); ++i) {
        std::string_view sv = trim_sv(out_lines[i]);
        if (sv.starts_with("; controls") || sv.starts_with("ControlsKey=") || sv.starts_with("Bind.")) {
            insert_pos = i;
            break;
        }
    }
    std::vector<std::string> missing_settings;
    std::vector<std::string> missing_controls;
    for (size_t i = 0; i < updates.size(); ++i) {
        if (!written[i]) {
            std::string entry = updates[i].first + "=" + updates[i].second;
            if (is_control_section_key(updates[i].first)) {
                missing_controls.push_back(std::move(entry));
            } else {
                missing_settings.push_back(std::move(entry));
            }
        }
    }
    if (!missing_settings.empty()) {
        out_lines.insert(out_lines.begin() + static_cast<std::ptrdiff_t>(insert_pos),
                         missing_settings.begin(), missing_settings.end());
    }
    if (!missing_controls.empty()) {
        out_lines.insert(out_lines.end(), missing_controls.begin(), missing_controls.end());
    }

    std::string payload;
    payload.reserve(out_lines.size() * 28);
    for (const auto& l : out_lines) {
        payload.append(l);
        payload.append("\r\n");
    }
    return atomic_write_bytes(ini_path, payload.data(), payload.size());
}

bool save_game_settings(const fs::path& game_dir, const GameSettings& settings) {
    const auto kvs = serialize_known_keys(settings);
    std::vector<std::pair<std::string, std::string>> updates;
    updates.reserve(kvs.size());
    for (const auto& kv : kvs) updates.emplace_back(kv.name, kv.value);
    return apply_settings_patch_impl(game_dir, updates);
}

bool save_game_setting_patch(const fs::path& game_dir,
                             const std::vector<std::pair<std::string, std::string>>& updates) {
    if (updates.empty()) return true;
    return apply_settings_patch_impl(game_dir, updates);
}

std::vector<std::pair<std::string, std::string>> serialize_setting_row(const std::string& row_id, const GameSettings& s) {
    if (row_id == "gs_fullscreen")         return {{"Fullscreen", s.fullscreen ? "1" : "0"}};
    if (row_id == "gs_window_size")        return {
        {"WindowWidth", std::to_string(std::clamp(s.window_width, 320, 7680))},
        {"WindowHeight", std::to_string(std::clamp(s.window_height, 240, 4320))},
    };
    if (row_id == "gs_render_scale")       return {
        {"RenderScale", std::to_string(std::clamp(s.render_scale, 1, 3))},
        {"RenderHeight", std::to_string(std::clamp(s.render_height, 0, 4320))},
    };
    if (row_id == "gs_upscaler")           return {{"Upscaler", kUpscalerFileNames[std::clamp(s.upscaler, 0, 2)]}};
    if (row_id == "gs_upscale_mode")       return {{"UpscaleMode", kUpscaleModeFileNames[std::clamp(s.upscale_mode, 0, 4)]}};
    if (row_id == "gs_sharpness")          return {{"Sharpness", std::to_string(std::clamp(s.sharpness, 0, 10))}};
    if (row_id == "gs_vsync")              return {{"VSync", s.vsync ? "1" : "0"}};
    if (row_id == "gs_unlocked_fps")       return {{"UnlockedFPS", s.unlocked_fps ? "1" : "0"}};
    if (row_id == "gs_max_fps")            return {{"MaxFPS", std::to_string(std::clamp(s.max_fps, 0, 1000))}};
    if (row_id == "gs_show_fps")           return {
        {"ShowFPS", s.show_fps ? "1" : "0"},
        {"FPSCounterSize", kFpsCounterSizeFileNames[std::clamp(s.fps_counter_size, 0, 2)]},
    };
    if (row_id == "gs_aa")                 return {{"AntiAliasing", s.anti_aliasing ? "1" : "0"}};
    if (row_id == "gs_tex_filter")         return {{"TextureFilter", std::to_string(std::clamp(s.texture_filter, 0, 2))}};
    if (row_id == "gs_camera_fov")         return {{"CameraFov", std::to_string(std::clamp(s.camera_fov, 75, 150))}};
    if (row_id == "gs_camera_distance")    return {{"CameraDistance", std::to_string(std::clamp(s.camera_distance, 80, 130))}};
    if (row_id == "gs_photo_mode")         return {{"PhotoMode", s.photo_mode ? "1" : "0"}};
    if (row_id == "gs_experimental_warned") return {{"ExperimentalCameraWarned", s.experimental_warned ? "1" : "0"}};
    if (row_id == "gs_control_preset")     return {{"ControlPreset", kControlPresetFileNames[std::clamp(s.control_preset, 0, 4)]}};
    if (row_id == "gs_button_icons")       return {{"ButtonIcons", std::to_string(std::clamp(s.button_icons, 0, 3))}};
    if (row_id == "gs_vibration")          return {{"Vibration", s.vibration ? "1" : "0"}};
    if (row_id == "gs_vibration_strength") return {{"VibrationStrength", kVibrationStrengthFileNames[std::clamp(s.vibration_strength, 0, 3)]}};
    if (row_id == "gs_bg_audio")           return {{"BackgroundAudio", s.background_audio ? "1" : "0"}};
    return {};
}

std::string format_window_size(int w, int h) {
    return std::to_string(w) + "x" + std::to_string(h);
}

std::string format_render_scale(int scale) {
    switch (scale) {
        case 1: return "720p (1x)";
        case 2: return "1440p (2x)";
        case 3: return "2160p (3x)";
        default: return "720p (1x)";
    }
}

std::string format_render_resolution(int scale, int render_height) {
    if (render_height == 1080) return "1080p (1.5x)";
    if (render_height > 0) return std::to_string(render_height) + "p";
    return format_render_scale(scale);
}

std::string format_camera_percent(int pct) {
    return std::to_string(pct) + "%";
}

std::string format_control_preset(int preset) {
    switch (preset) {
        case 0: return "Classic";
        case 1: return "Classic+";
        case 2: return "Modern";
        case 3: return "Southpaw";
        case 4: return "Custom";
        default: return "Classic";
    }
}

std::string format_vibration_strength(int strength) {
    switch (strength) {
        case 0: return "Light";
        case 1: return "Original";
        case 2: return "Strong";
        case 3: return "Max";
        default: return "Max";
    }
}

std::string format_max_fps(int max_fps) {
    if (max_fps <= 0) return "Auto (Refresh)";
    return std::to_string(max_fps) + " FPS";
}

std::string format_upscaler(int upscaler) {
    switch (upscaler) {
        case 1: return "NVIDIA DLSS";
        case 2: return "AMD FSR";
        default: return "Off";
    }
}

std::string format_upscale_mode(int upscaler, int mode) {
    switch (mode) {
        case 0: return upscaler == 1 ? "DLAA (Native)" : (upscaler == 2 ? "FSR Native AA" : "Native");
        case 1: return "Quality";
        case 2: return "Balanced";
        case 3: return "Performance";
        case 4: return "Ultra Performance";
        default: return "Quality";
    }
}

std::string format_texture_filter(int tf) {
    switch (tf) {
        case 0: return "Game Default";
        case 1: return "Anisotropic 8x";
        case 2: return "Anisotropic 16x";
        default: return "Anisotropic 16x";
    }
}

std::string format_button_icons(int icons) {
    switch (icons) {
        case 1: return "Xbox";
        case 2: return "Keyboard";
        case 3: return "PlayStation";
        default: return "Auto";
    }
}

void step_window_size(GameSettings& s, int delta) {
    constexpr int count = static_cast<int>(std::size(kResPresets));
    int idx = -1;
    for (int i = 0; i < count; ++i) {
        if (kResPresets[i].w == s.window_width && kResPresets[i].h == s.window_height) {
            idx = i;
            break;
        }
    }
    if (idx < 0) {
        // Snap from custom resolution to the next larger/smaller preset by pixel area (tie-break by width).
        const int64_t cur_area = int64_t(s.window_width) * int64_t(s.window_height);
        if (delta >= 0) {
            idx = 0;
            for (int i = 0; i < count; ++i) {
                const int64_t pa = int64_t(kResPresets[i].w) * int64_t(kResPresets[i].h);
                if (pa > cur_area || (pa == cur_area && kResPresets[i].w > s.window_width)) {
                    idx = i;
                    break;
                }
            }
        } else {
            idx = count - 1;
            for (int i = count - 1; i >= 0; --i) {
                const int64_t pa = int64_t(kResPresets[i].w) * int64_t(kResPresets[i].h);
                if (pa < cur_area || (pa == cur_area && kResPresets[i].w < s.window_width)) {
                    idx = i;
                    break;
                }
            }
        }
    } else {
        idx = (idx + delta + count) % count;
    }
    s.window_width = kResPresets[idx].w;
    s.window_height = kResPresets[idx].h;
}

void step_render_resolution(GameSettings& s, int delta) {
    constexpr int count = static_cast<int>(std::size(kRenderHeightPresets));
    const int cur_h = (s.render_height > 0)
                          ? s.render_height
                          : (720 * std::clamp(s.render_scale, 1, 3));
    int idx = -1;
    for (int i = 0; i < count; ++i) {
        if (kRenderHeightPresets[i] == cur_h) {
            idx = i;
            break;
        }
    }
    if (idx < 0) {
        if (delta >= 0) {
            idx = 0;
            for (int i = 0; i < count; ++i) {
                if (kRenderHeightPresets[i] > cur_h) {
                    idx = i;
                    break;
                }
            }
        } else {
            idx = count - 1;
            for (int i = count - 1; i >= 0; --i) {
                if (kRenderHeightPresets[i] < cur_h) {
                    idx = i;
                    break;
                }
            }
        }
    } else {
        idx = (idx + delta + count) % count;
    }

    const int target_h = kRenderHeightPresets[idx];
    if (target_h == 1080) {
        s.render_height = 1080;
        s.render_scale = 1;
    } else {
        s.render_height = 0;
        s.render_scale = target_h / 720;
    }
}

void step_camera_fov(GameSettings& s, int delta) {
    s.camera_fov = std::clamp(s.camera_fov + delta * 5, 75, 150);
}

void step_camera_distance(GameSettings& s, int delta) {
    s.camera_distance = std::clamp(s.camera_distance + delta * 5, 80, 130);
}

void step_max_fps(GameSettings& s, int delta) {
    constexpr int count = static_cast<int>(std::size(kMaxFpsPresets));
    int idx = -1;
    for (int i = 0; i < count; ++i) {
        if (kMaxFpsPresets[i] == s.max_fps) {
            idx = i;
            break;
        }
    }
    if (idx < 0) {
        idx = (delta >= 0) ? 0 : (count - 1);
        for (int i = 0; i < count; ++i) {
            if (kMaxFpsPresets[i] > s.max_fps) {
                idx = (delta >= 0) ? i : std::max(0, i - 1);
                break;
            }
        }
    } else {
        idx = (idx + delta + count) % count;
    }
    s.max_fps = kMaxFpsPresets[idx];
}

std::optional<std::pair<int, int>> parse_custom_window_size(std::string_view input) {
    input = trim_sv(input);
    if (input.empty()) return std::nullopt;

    auto read_uint = [](std::string_view sv, size_t& pos) -> std::optional<long> {
        while (pos < sv.size() && std::isspace(static_cast<unsigned char>(sv[pos]))) ++pos;
        if (pos >= sv.size() || !std::isdigit(static_cast<unsigned char>(sv[pos]))) return std::nullopt;
        long val = 0;
        while (pos < sv.size() && std::isdigit(static_cast<unsigned char>(sv[pos]))) {
            if (val < 100000L) val = val * 10L + (sv[pos] - '0');
            ++pos;
        }
        return val;
    };

    size_t pos = 0;
    auto w = read_uint(input, pos);
    if (!w) return std::nullopt;

    size_t sep_start = pos;
    while (pos < input.size() && std::isspace(static_cast<unsigned char>(input[pos]))) ++pos;
    bool has_sep = (pos > sep_start);
    if (pos < input.size()) {
        char c = input[pos];
        if (c == 'x' || c == 'X' || c == '*' || c == ',' || c == ':') {
            has_sep = true;
            ++pos;
        }
    }
    if (!has_sep) return std::nullopt;

    auto h = read_uint(input, pos);
    if (!h) return std::nullopt;

    while (pos < input.size() && std::isspace(static_cast<unsigned char>(input[pos]))) ++pos;
    if (pos != input.size()) return std::nullopt;

    return std::pair<int, int>{
        static_cast<int>(std::clamp<long>(*w, 320, 7680)),
        static_cast<int>(std::clamp<long>(*h, 240, 4320)),
    };
}

std::optional<int> parse_custom_max_fps(std::string_view input) {
    input = trim_sv(input);
    if (input.empty()) return std::nullopt;
    if (iequals_ascii(input, "auto") || iequals_ascii(input, "refresh") ||
        iequals_ascii(input, "auto (refresh)")) {
        return 0;
    }

    size_t pos = 0;
    if (!std::isdigit(static_cast<unsigned char>(input[pos]))) return std::nullopt;
    long val = 0;
    while (pos < input.size() && std::isdigit(static_cast<unsigned char>(input[pos]))) {
        if (val < 100000L) val = val * 10L + (input[pos] - '0');
        ++pos;
    }
    std::string_view rest = trim_sv(input.substr(pos));
    if (!rest.empty() && !iequals_ascii(rest, "fps")) return std::nullopt;

    return static_cast<int>(std::clamp<long>(val, 0, 1000));
}

std::string summarize_game_settings(const GameSettings& s, const UpscalerAvailability& avail) {
    std::string out = s.fullscreen ? "Fullscreen" : ("Windowed " + format_window_size(s.window_width, s.window_height));
    const int eff = effective_upscaler(s.upscaler, avail);
    if (eff == 1) {
        out += " / DLSS " + format_upscale_mode(1, s.upscale_mode);
    } else if (eff == 2) {
        out += " / FSR " + format_upscale_mode(2, s.upscale_mode);
    } else if (s.render_height > 0) {
        out += " / " + std::to_string(s.render_height) + "p";
    } else {
        out += (s.render_scale == 2 ? " / 1440p" : (s.render_scale == 3 ? " / 2160p" : " / 720p"));
    }
    out += s.unlocked_fps ? " / Unlocked FPS" : " / 60 FPS";
    return out;
}

}  // namespace gowc
