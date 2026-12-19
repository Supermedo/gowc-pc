#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace gowc {

struct UpscalerAvailability {
    bool dlss = false;  // Requires NVIDIA GPU + gowc_ngx.dll + nvngx_dlss.dll in game_dir
    bool fsr = false;   // Requires amd_fidelityfx_loader_dx12.dll + amd_fidelityfx_upscaler_dx12.dll in game_dir
};

// Mirrors Supermedo/gowc-pc src/platform/settings.cpp & input_bindings.cpp defaults and bounds.
struct GameSettings {
    bool fullscreen = false;        // Fullscreen=0|1 (0 windowed, 1 borderless fullscreen)
    int texture_filter = 2;         // TextureFilter=0..2 (0 game default, 1 8x AF, 2 16x AF)
    bool vibration = true;          // Vibration=0|1
    int vibration_strength = 3;     // VibrationStrength=Light|Original|Strong|Max (0..3, default 3/Max)
    bool background_audio = true;   // BackgroundAudio=0|1
    int window_width = 1280;        // WindowWidth=320..7680
    int window_height = 720;        // WindowHeight=240..4320
    bool unlocked_fps = false;      // UnlockedFPS=0|1
    int max_fps = 0;                // MaxFPS=0..1000 (0 = monitor refresh)
    int render_scale = 1;           // RenderScale=1..3 (1=720p, 2=1440p, 3=2160p)
    int render_height = 0;          // RenderHeight=0..4320 (0 = use RenderScale; e.g. 1080 = 1080p)
    bool vsync = true;              // VSync=0|1
    bool anti_aliasing = false;     // AntiAliasing=0|1 (FXAA; bypassed when Upscaler != Off)
    int upscaler = 0;               // Upscaler=Off|DLSS|FSR (0..2)
    int upscale_mode = 1;           // UpscaleMode=Native|Quality|Balanced|Performance|UltraPerformance (0..4)
    int sharpness = 3;              // Sharpness=0..10
    bool show_fps = false;          // ShowFPS=0|1 (F3 toggles)
    int fps_counter_size = 2;       // FPSCounterSize=Small|Medium|Large (0..2, default 2/Large)
    int camera_fov = 100;           // CameraFov=75..150 (percent; 100 = PS3 default)
    int camera_distance = 100;      // CameraDistance=80..130 (percent; 100 = PS3 default)
    bool photo_mode = false;        // PhotoMode=0|1 (R3/F2 free camera)
    bool experimental_warned = false;   // ExperimentalCameraWarned=0|1 (acknowledged pop-up)
    int control_preset = 0;         // ControlPreset=Classic|ClassicPlus|Modern|Southpaw|Custom (0..4)
    int button_icons = 0;           // ButtonIcons=0..3 (0 Auto, 1 Xbox, 2 Keyboard, 3 PlayStation)

    bool operator==(const GameSettings&) const = default;
};

// Read <game_dir>/settings.ini (falls back to upstream defaults when missing).
GameSettings load_game_settings(const std::filesystem::path& game_dir);

// Atomically write <game_dir>/settings.ini while preserving comments, ControlsKey, Bind.*, and unknown keys.
bool save_game_settings(const std::filesystem::path& game_dir, const GameSettings& settings);

// Atomically update only the specified key(s) in <game_dir>/settings.ini without overwriting concurrent edits to other keys.
bool save_game_setting_patch(const std::filesystem::path& game_dir,
                             const std::vector<std::pair<std::string, std::string>>& updates);

// Serialize a single logical setting row (e.g. "gs_fullscreen", "gs_window_size") into settings.ini key=value pairs.
std::vector<std::pair<std::string, std::string>> serialize_setting_row(const std::string& row_id, const GameSettings& s);

// Detect which upscalers can actually run on this machine + game_dir (matches upstream rsx/upscale.h).
UpscalerAvailability detect_upscaler_availability(
    const std::filesystem::path& game_dir,
    std::optional<bool> has_nvidia_gpu_override = std::nullopt);

// Effective upscaler value (falls back to 0/Off if the saved upscaler is unavailable here).
int effective_upscaler(int saved_upscaler, const UpscalerAvailability& avail);

// Ordered list of selectable upscaler IDs (always contains 0/Off; adds 1/DLSS and 2/FSR only when available).
std::vector<int> available_upscalers(const UpscalerAvailability& avail);

// Short summary line for the Options screen (e.g. "Fullscreen / 1440p / FSR Quality").
std::string summarize_game_settings(const GameSettings& s, const UpscalerAvailability& avail = {true, true});

// Display helpers & step helpers for UI cyclers
std::string format_window_size(int w, int h);
std::string format_render_scale(int scale);
std::string format_render_resolution(int scale, int render_height);
std::string format_max_fps(int max_fps);
std::string format_upscaler(int upscaler);
std::string format_upscale_mode(int upscaler, int mode);
std::string format_texture_filter(int tf);
std::string format_button_icons(int icons);
std::string format_camera_percent(int pct);
std::string format_control_preset(int preset);
std::string format_vibration_strength(int strength);

void step_window_size(GameSettings& s, int delta);
void step_render_resolution(GameSettings& s, int delta);
void step_max_fps(GameSettings& s, int delta);
void step_camera_fov(GameSettings& s, int delta);
void step_camera_distance(GameSettings& s, int delta);

// Parse user-typed custom values (clamped to upstream bounds; nullopt on invalid syntax).
std::optional<std::pair<int, int>> parse_custom_window_size(std::string_view input);
std::optional<int> parse_custom_max_fps(std::string_view input);

}  // namespace gowc
