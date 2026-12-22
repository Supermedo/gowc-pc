#pragma once

#include "controls.hpp"
#include "game_copy.hpp"
#include "game_settings.hpp"
#include "paths.hpp"
#include "proton.hpp"
#include "steam.hpp"
#include "theme.hpp"
#include "updater.hpp"

#include <SDL.h>

#include <atomic>
#include <filesystem>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace gowc {

inline constexpr int kWindowWidth = 960;
inline constexpr int kWindowHeight = 600;
inline constexpr int kMinWindowWidth = 800;
inline constexpr int kMinWindowHeight = 600;

enum class Screen {
    Main,
    Onboarding,
    OnboardingProton,
    NativeMigration,
    Options,
    GameSettings,
    Controls,
};

struct GuiOptions {
    bool smoke_test = false;
    std::optional<std::filesystem::path> screenshot_path;
    std::optional<Screen> initial_screen;
    bool demo_ready = false;  // Force enabled Main Menu preview when requested
    int initial_width = kWindowWidth;
    int initial_height = kWindowHeight;
};

struct HitBox {
    std::string hit_id;
    std::string row_id;
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;
    bool enabled = true;
    std::function<void()> on_click = nullptr;
    std::function<void()> on_double_click = nullptr;

    bool contains(float px, float py) const {
        return px >= x && px <= x + w && py >= y && py <= y + h;
    }
};

class LauncherUI {
public:
    LauncherUI(AppPaths paths, GuiOptions opts);
    ~LauncherUI();

    int run();

private:
    struct AsyncDiscoveryResult {
        std::vector<ProtonRunner> runners;
        ProtonPlusInfo protonplus;
        std::vector<SteamInstallation> steam_installs;
    };

    struct LayoutMetrics {
        int w = kWindowWidth;
        int h = kWindowHeight;
        float s = 1.0f;         // Responsive UI scale (1.0 at 960x600 .. 2.0 at 1440p+)
        int pillar_w = 28;      // Scaled Greek meander pillar width
        float frame_x = 28.0f;  // Centered safe-frame left edge (eliminates ultrawide stretching)
        float frame_w = 904.0f; // Centered safe-frame width
        float frame_r = 932.0f; // Centered safe-frame right edge
    };

    LayoutMetrics compute_layout(int w, int h) const;
    std::pair<float, float> to_surface_coords(int logical_x, int logical_y) const;
    bool game_is_running() const;
    void poll_active_game();

    bool init_sdl_video();
    void init_deferred_subsystems();
    void shutdown_sdl();
    void load_fonts();
    void ensure_crest_loaded();
    void ensure_game_icons_loaded();
    void apply_window_icon();
    void ensure_bg_cache(int w, int h, int pillar_w);
    void paint_background_direct(CanvasView dst, int pillar_w);

    void refresh_disc_state();
    void refresh_discovery_sync();
    void refresh_state();
    void start_async_discovery();
    void join_async_discovery();
    bool consume_async_discovery();
    void apply_discovery_result(AsyncDiscoveryResult&& res);

    void open_controllers();
    void close_controllers();
    std::string controller_kind_from_sdl(SDL_GameController* ctrl) const;

    void set_screen(Screen s);
    std::vector<std::string> focusable_rows() const;
    void move_focus(int delta);
    void handle_nav(const std::string& action, const std::string& mode);

    void on_launch(const std::string& target);
    void handle_disc_pick(int status, const std::filesystem::path& path);
    void on_choose_folder();
    void on_choose_iso();
    void on_refresh_runners();
    void on_open_protonplus();
    void on_choose_native_migration(bool switch_to_native);
    void apply_preferred_runtime();
    void on_add_to_steam();
    void on_open_game_folder();
    void on_open_game_settings();
    void on_open_controls();
    void on_install_update();
    void step_game_setting(const std::string& row_id, int delta);
    void begin_setting_edit(const std::string& row_id);
    bool commit_setting_edit();
    void cancel_setting_edit();
    void append_setting_edit_text(const char* utf8);
    void on_reset_game_settings();
    void on_confirm_experimental_warning(bool accept);
    void on_reset_controls();
    void begin_control_capture(int row_idx, int slot);
    void apply_captured_vk(uint16_t vk);
    void apply_captured_pad(PadInput pad);
    void clear_focused_control_slot();
    void ensure_settings_focus_visible();
    void sync_focus_to_settings_scroll();
    void ensure_controls_focus_visible();
    void sync_focus_to_controls_scroll();
    void cycle_runner(int delta);
    void cycle_steam_mode(int delta);
    void cycle_steam_user(int delta);
    std::vector<std::string> available_steam_modes() const;

    bool render_frame(const std::optional<std::filesystem::path>& screenshot_out = std::nullopt);
    void paint_scene(CanvasView dst, int w, int h);
    float draw_header(CanvasView dst, const LayoutMetrics& L);
    void paint_main_menu(CanvasView dst, const LayoutMetrics& L);
    void paint_onboarding(CanvasView dst, const LayoutMetrics& L);
    void paint_onboarding_proton(CanvasView dst, const LayoutMetrics& L);
    void paint_native_migration(CanvasView dst, const LayoutMetrics& L);
    void paint_options(CanvasView dst, const LayoutMetrics& L);
    void paint_game_settings(CanvasView dst, const LayoutMetrics& L);
    void paint_controls(CanvasView dst, const LayoutMetrics& L);
    void paint_footer(CanvasView dst, const LayoutMetrics& L);

    bool requires_compat_layer() const;
    bool using_native_linux() const;
    bool has_proton_runner() const;
    bool can_launch_gamesel() const;
    bool supports_steam_shortcuts() const;
    bool binaries_ready() const;
    bool disc_ready() const;
    bool runner_ready() const;
    bool can_launch() const;
    const ProtonRunner* selected_runner() const;
    std::string runner_display_label() const;

    AppPaths paths_;
    GuiOptions opts_;

    SDL_Window* window_ = nullptr;
    Image bg_cache_;
    Image fallback_canvas_;
    Image crest_img_;
    Image gow1_icon_img_;
    Image gow2_icon_img_;
    bool gamepad_inited_ = false;
    bool deferred_init_done_ = false;
    Uint32 discovery_event_type_ = 0;

    FontCache fonts_;
    std::vector<SDL_GameController*> controllers_;

    std::thread discovery_thread_;
    std::mutex discovery_mtx_;
    std::optional<AsyncDiscoveryResult> discovery_pending_;
    std::atomic<bool> discovery_ready_{false};

    int win_w_ = kWindowWidth;
    int win_h_ = kWindowHeight;
    int bg_pillar_w_ = 0;
    bool window_focused_ = true;
    bool window_visible_ = true;
    bool modal_open_ = false;
    bool running_ = true;
    bool dirty_ = true;

    // Tracked launched game process & animated status state
    std::optional<SpawnedProcess> active_game_proc_;
    std::string active_game_title_;
    uint64_t active_game_started_ms_ = 0;
    bool active_game_is_umu_ = false;
    bool active_game_is_native_ = false;
    bool running_steady_drawn_ = false;

    Screen screen_ = Screen::Main;
    std::string focus_id_ = "play_gow1";
    std::string hover_hit_id_;
    std::string input_mode_ = "keyboard";  // "keyboard", "xbox", "playstation"
    int disc_sub_focus_ = 0;               // 0 = Folder, 1 = ISO

    // Launcher state
    LauncherPrefs prefs_;
    bool has_binaries_ = false;
    bool has_native_binaries_ = false;
    std::optional<std::filesystem::path> configured_disc_;
    bool disc_exists_ = false;
    std::optional<ValidationResult> disc_validation_;
    std::vector<ProtonRunner> runners_;
    bool runners_loaded_ = false;
    int runner_idx_ = 0;
    ProtonPlusInfo protonplus_;
    std::vector<SteamInstallation> steam_installs_;
    std::vector<std::pair<size_t, size_t>> steam_user_entries_;  // (install_idx, user_idx)
    int steam_user_idx_ = 0;
    std::string steam_mode_ = "separate";

    std::string status_whisper_;
    bool status_is_error_ = false;
    std::string disc_warning_;
    bool disc_warning_is_error_ = false;
    std::string steam_status_;
    bool steam_status_is_error_ = false;

    GameSettings game_settings_;
    UpscalerAvailability upscaler_avail_;
    int settings_scroll_ = 0;
    RectF settings_scrollbar_rect_{};
    bool dragging_scrollbar_ = false;
    float scrollbar_grab_offset_ = 0.0f;
    std::string settings_status_;
    bool settings_status_is_error_ = false;
    std::string editing_setting_id_;
    std::string editing_setting_buf_;
    bool editing_select_all_ = false;
    bool editing_caret_visible_ = true;
    uint64_t editing_started_ms_ = 0;
    bool exp_warn_open_ = false;
    std::string exp_warn_row_id_;
    int exp_warn_delta_ = 0;
    int exp_warn_btn_ = 0;  // 0 = I Understand, 1 = Cancel

    ControlsConfig controls_;
    int controls_scroll_ = 0;
    int controls_slot_ = 0;  // 0 = Key 1, 1 = Key 2, 2 = Controller
    RectF controls_scrollbar_rect_{};
    bool dragging_controls_scrollbar_ = false;
    bool capturing_bind_ = false;
    int capture_row_idx_ = -1;
    int capture_slot_ = 0;
    std::string controls_status_;
    bool controls_status_is_error_ = false;

    std::string available_update_version_;

    std::vector<HitBox> hitboxes_;
    int last_axis_y_ = 0;
    int last_axis_x_ = 0;
};

int run_gui(const AppPaths& paths, const GuiOptions& opts);

}  // namespace gowc
