#include "ui.hpp"
#include "embedded_assets.hpp"
#include "util.hpp"
#include "version.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#if defined(__GLIBC__)
#include <malloc.h>
#endif

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commdlg.h>
#include <objbase.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <SDL_syswm.h>
#endif

#ifndef _WIN32
#include <cerrno>
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace gowc {
namespace {

inline void trim_heap() {
#if defined(__GLIBC__)
    ::malloc_trim(0);
#endif
}

inline bool is_native_xrgb32(const SDL_Surface* surf) {
    if (!surf || !surf->format) return false;
    return surf->format->BitsPerPixel == 32 &&
           surf->format->Rmask == 0x00FF0000u &&
           surf->format->Gmask == 0x0000FF00u &&
           surf->format->Bmask == 0x000000FFu;
}

void copy_argb_to_surface(const Image& src, SDL_Surface* dst) {
    if (src.empty() || !dst || !dst->format) return;
    bool locked = false;
    if (SDL_MUSTLOCK(dst)) {
        if (SDL_LockSurface(dst) != 0) return;
        locked = true;
    }
    const SDL_PixelFormat* fmt = dst->format;
    const int cw = std::min(src.w, dst->w);
    const int ch = std::min(src.h, dst->h);
    const uint8_t bpp = fmt->BytesPerPixel;

    for (int y = 0; y < ch; ++y) {
        const uint32_t* srow = src.pixels.data() + size_t(y) * size_t(src.w);
        uint8_t* drow = static_cast<uint8_t*>(dst->pixels) + size_t(y) * size_t(dst->pitch);
        if (bpp == 4) {
            uint32_t* d32 = reinterpret_cast<uint32_t*>(drow);
            for (int x = 0; x < cw; ++x) {
                uint32_t p = srow[x];
                uint32_t b = p & 0xFFu;
                uint32_t g = (p >> 8) & 0xFFu;
                uint32_t r = (p >> 16) & 0xFFu;
                d32[x] = ((r >> fmt->Rloss) << fmt->Rshift) |
                         ((g >> fmt->Gloss) << fmt->Gshift) |
                         ((b >> fmt->Bloss) << fmt->Bshift) |
                         fmt->Amask;
            }
        } else if (bpp == 2) {
            uint16_t* d16 = reinterpret_cast<uint16_t*>(drow);
            for (int x = 0; x < cw; ++x) {
                uint32_t p = srow[x];
                uint32_t b = p & 0xFFu;
                uint32_t g = (p >> 8) & 0xFFu;
                uint32_t r = (p >> 16) & 0xFFu;
                d16[x] = static_cast<uint16_t>(
                    ((r >> fmt->Rloss) << fmt->Rshift) |
                    ((g >> fmt->Gloss) << fmt->Gshift) |
                    ((b >> fmt->Bloss) << fmt->Bshift));
            }
        } else if (bpp == 3) {
            for (int x = 0; x < cw; ++x) {
                uint32_t p = srow[x];
                uint32_t b = p & 0xFFu;
                uint32_t g = (p >> 8) & 0xFFu;
                uint32_t r = (p >> 16) & 0xFFu;
                uint32_t v = ((r >> fmt->Rloss) << fmt->Rshift) |
                             ((g >> fmt->Gloss) << fmt->Gshift) |
                             ((b >> fmt->Bloss) << fmt->Bshift);
                drow[x * 3 + 0] = static_cast<uint8_t>(v & 0xFFu);
                drow[x * 3 + 1] = static_cast<uint8_t>((v >> 8) & 0xFFu);
                drow[x * 3 + 2] = static_cast<uint8_t>((v >> 16) & 0xFFu);
            }
        }
    }

    if (locked) SDL_UnlockSurface(dst);
}

Image decode_backdrop_image(const AppPaths& paths) {
    auto emb = embedded_backdrop_png();
    if (!emb.empty()) {
        Image img = decode_png_memory(emb.data, emb.size);
        if (!img.empty()) return img;
    }
    if (auto bg_p = get_asset_path("backdrop.png", paths)) {
        return load_png_file(*bg_p);
    }
    return {};
}

Image decode_crest_image(const AppPaths& paths) {
    auto emb = embedded_gamesel_icon_png();
    if (!emb.empty()) {
        Image img = decode_png_memory(emb.data, emb.size);
        if (!img.empty()) return img;
    }
    if (auto icon_p = get_icon_path("gamesel", paths)) {
        return load_png_file(*icon_p);
    }
    return {};
}

enum class PickerStatus { Selected, Cancelled, Unavailable };

struct PickerResult {
    PickerStatus status = PickerStatus::Cancelled;
    std::filesystem::path path;
};

#ifndef _WIN32
std::optional<std::string> find_host_command(const char* name) {
    auto env = clean_host_env();
    auto it = env.find("PATH");
    std::string_view pv = (it != env.end() && !it->second.empty())
                              ? std::string_view(it->second)
                              : std::string_view("/usr/bin:/bin");
    size_t pos = 0;
    while (pos <= pv.size()) {
        size_t colon = pv.find(':', pos);
        std::string_view dir = (colon == std::string_view::npos) ? pv.substr(pos) : pv.substr(pos, colon - pos);
        if (!dir.empty()) {
            std::string cand(dir);
            if (cand.back() != '/') cand.push_back('/');
            cand.append(name);
            if (::access(cand.c_str(), X_OK) == 0 && util::fast_is_file_cstr(cand.c_str())) {
                return cand;
            }
        }
        if (colon == std::string_view::npos) break;
        pos = colon + 1;
    }
    return std::nullopt;
}

PickerResult run_posix_picker(const std::string& bin_path, std::vector<std::string> args) {
    int pipefd[2] = {-1, -1};
    if (::pipe(pipefd) != 0) return {PickerStatus::Unavailable, {}};
    (void)::fcntl(pipefd[0], F_SETFD, FD_CLOEXEC);
    (void)::fcntl(pipefd[1], F_SETFD, FD_CLOEXEC);

    posix_spawn_file_actions_t actions;
    if (posix_spawn_file_actions_init(&actions) != 0) {
        ::close(pipefd[0]);
        ::close(pipefd[1]);
        return {PickerStatus::Unavailable, {}};
    }
    posix_spawn_file_actions_addclose(&actions, pipefd[0]);
    posix_spawn_file_actions_adddup2(&actions, pipefd[1], STDOUT_FILENO);
    posix_spawn_file_actions_addclose(&actions, pipefd[1]);
    posix_spawn_file_actions_addopen(&actions, STDERR_FILENO, "/dev/null", O_WRONLY, 0);

    std::vector<char*> argv_ptrs;
    argv_ptrs.reserve(args.size() + 1);
    for (auto& a : args) argv_ptrs.push_back(a.data());
    argv_ptrs.push_back(nullptr);

    auto env_map = clean_host_env();
    std::vector<std::string> owned_env;
    owned_env.reserve(env_map.size());
    std::vector<char*> env_ptrs;
    env_ptrs.reserve(env_map.size() + 1);
    for (const auto& [k, v] : env_map) {
        owned_env.push_back(k + "=" + v);
        env_ptrs.push_back(owned_env.back().data());
    }
    env_ptrs.push_back(nullptr);

    pid_t pid = -1;
    int sp_rc = ::posix_spawn(&pid, bin_path.c_str(), &actions, nullptr, argv_ptrs.data(), env_ptrs.data());
    posix_spawn_file_actions_destroy(&actions);
    ::close(pipefd[1]);

    if (sp_rc != 0) {
        ::close(pipefd[0]);
        return {PickerStatus::Unavailable, {}};
    }

    std::string out;
    char buf[4096];
    for (;;) {
        ssize_t n = ::read(pipefd[0], buf, sizeof(buf));
        if (n < 0) {
            if (errno == EINTR) continue;
            break;
        }
        if (n == 0) break;
        out.append(buf, static_cast<size_t>(n));
        if (out.size() > 65536) break;
    }
    ::close(pipefd[0]);

    int status = 0;
    pid_t w = -1;
    do {
        w = ::waitpid(pid, &status, 0);
    } while (w < 0 && errno == EINTR);
    if (w < 0) return {PickerStatus::Unavailable, {}};
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) return {PickerStatus::Cancelled, {}};
    while (!out.empty() && (out.back() == '\n' || out.back() == '\r')) out.pop_back();
    if (out.empty()) return {PickerStatus::Cancelled, {}};
    return {PickerStatus::Selected, fs::path(out)};
}
#endif

#ifdef _WIN32
HWND win32_window_hwnd(SDL_Window* win) {
    if (!win) return nullptr;
    SDL_SysWMinfo info{};
    SDL_VERSION(&info.version);
    if (SDL_GetWindowWMInfo(win, &info) && info.subsystem == SDL_SYSWM_WINDOWS) {
        return info.info.win.window;
    }
    return nullptr;
}
#endif

PickerResult native_pick_folder(const std::string& title, SDL_Window* parent) {
#ifdef _WIN32
    HWND hwnd = win32_window_hwnd(parent);
    std::wstring wtitle(title.begin(), title.end());

    HRESULT co_hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    bool need_uninit = (co_hr == S_OK || co_hr == S_FALSE);
    IFileOpenDialog* dlg = nullptr;
    HRESULT dlg_hr = CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                                      IID_IFileOpenDialog, reinterpret_cast<void**>(&dlg));
    if (SUCCEEDED(dlg_hr) && dlg) {
        DWORD opts = 0;
        if (SUCCEEDED(dlg->GetOptions(&opts))) {
            dlg->SetOptions(opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | FOS_NOCHANGEDIR);
        }
        dlg->SetTitle(wtitle.c_str());
        HRESULT show_hr = dlg->Show(hwnd);
        PickerResult result{PickerStatus::Cancelled, {}};
        if (SUCCEEDED(show_hr)) {
            IShellItem* item = nullptr;
            if (SUCCEEDED(dlg->GetResult(&item)) && item) {
                PWSTR path_ptr = nullptr;
                if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path_ptr)) && path_ptr) {
                    result = {PickerStatus::Selected, fs::path(path_ptr)};
                    CoTaskMemFree(path_ptr);
                }
                item->Release();
            }
        }
        dlg->Release();
        if (need_uninit) CoUninitialize();
        return result;
    }

    BROWSEINFOW bi{};
    bi.hwndOwner = hwnd;
    bi.lpszTitle = wtitle.c_str();
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
    if (!pidl) {
        if (need_uninit) CoUninitialize();
        return {PickerStatus::Cancelled, {}};
    }
    wchar_t path[MAX_PATH];
    bool ok = SHGetPathFromIDListW(pidl, path) != FALSE;
    CoTaskMemFree(pidl);
    if (need_uninit) CoUninitialize();
    if (!ok) return {PickerStatus::Cancelled, {}};
    return {PickerStatus::Selected, fs::path(path)};
#else
    (void)parent;
    if (auto bin = find_host_command("zenity")) {
        return run_posix_picker(*bin, {"zenity", "--file-selection", "--directory", "--title=" + title});
    }
    if (auto bin = find_host_command("kdialog")) {
        return run_posix_picker(*bin, {"kdialog", "--getexistingdirectory", get_home_dir().string(), "--title", title});
    }
    return {PickerStatus::Unavailable, {}};
#endif
}

PickerResult native_pick_iso(const std::string& title, SDL_Window* parent) {
#ifdef _WIN32
    wchar_t file[MAX_PATH * 4]{};
    std::wstring wtitle(title.begin(), title.end());
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = win32_window_hwnd(parent);
    ofn.lpstrFilter = L"PS3 Disc Image (*.iso)\0*.iso\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = static_cast<DWORD>(std::size(file));
    ofn.lpstrTitle = wtitle.c_str();
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (!GetOpenFileNameW(&ofn)) return {PickerStatus::Cancelled, {}};
    return {PickerStatus::Selected, fs::path(file)};
#else
    (void)parent;
    if (auto bin = find_host_command("zenity")) {
        return run_posix_picker(*bin, {
            "zenity", "--file-selection", "--title=" + title,
            "--file-filter=PS3 ISO Images (*.iso) | *.iso *.ISO",
        });
    }
    if (auto bin = find_host_command("kdialog")) {
        return run_posix_picker(*bin, {
            "kdialog", "--getopenfilename", get_home_dir().string(),
            "*.iso *.ISO|PS3 ISO Images", "--title", title,
        });
    }
    return {PickerStatus::Unavailable, {}};
#endif
}

std::string steam_mode_label(const std::string& mode) {
    if (mode == "appimage") return "This Launcher (AppImage)";
    if (mode == "self") return "This Launcher";
    if (mode == "separate") return "GoW I & II Separate";
    if (mode == "launcher") return "Collection (gamesel.exe)";
    return mode;
}

}  // namespace

LauncherUI::LauncherUI(AppPaths paths, GuiOptions opts)
    : paths_(std::move(paths)), opts_(std::move(opts)) {}

LauncherUI::~LauncherUI() { shutdown_sdl(); }

bool LauncherUI::requires_compat_layer() const {
#ifdef _WIN32
    return false;
#else
    return true;
#endif
}

bool LauncherUI::using_native_linux() const {
#ifdef _WIN32
    return false;
#else
    if (const auto* r = selected_runner()) return r->kind == "native";
    return has_native_binaries_;
#endif
}

bool LauncherUI::has_proton_runner() const {
    return std::any_of(runners_.begin(), runners_.end(), [](const ProtonRunner& r) {
        return r.kind != "native";
    });
}

bool LauncherUI::can_launch_gamesel() const {
    if (opts_.demo_ready) return true;
#ifdef _WIN32
    return has_binaries_;
#else
    if (!using_native_linux()) return has_binaries_;
    return has_binaries_ && (!runners_loaded_ || has_proton_runner());
#endif
}

bool LauncherUI::supports_steam_shortcuts() const {
#ifdef _WIN32
    return !steam_installs_.empty();
#else
    return true;
#endif
}

bool LauncherUI::binaries_ready() const {
    if (opts_.demo_ready) return true;
#ifdef _WIN32
    return has_binaries_;
#else
    if (const auto* r = selected_runner()) {
        return (r->kind == "native") ? has_native_binaries_ : has_binaries_;
    }
    return has_native_binaries_ || has_binaries_;
#endif
}
bool LauncherUI::disc_ready() const { return opts_.demo_ready || (disc_validation_ && disc_validation_->ok); }
bool LauncherUI::runner_ready() const {
    if (opts_.demo_ready || !requires_compat_layer()) return true;
    if (has_native_binaries_) return true;
    return !runners_loaded_ || selected_runner() != nullptr;
}
bool LauncherUI::can_launch() const { return binaries_ready() && disc_ready() && runner_ready(); }

const ProtonRunner* LauncherUI::selected_runner() const {
    if (runners_.empty()) return nullptr;
    int idx = std::clamp(runner_idx_, 0, int(runners_.size()) - 1);
    return &runners_[size_t(idx)];
}

std::string LauncherUI::runner_display_label() const {
    if (const auto* r = selected_runner()) {
        return r->recommended ? (r->name + " *") : r->name;
    }
    return "None Detected";
}

LauncherUI::LayoutMetrics LauncherUI::compute_layout(int w, int h) const {
    LayoutMetrics L;
    L.w = std::max(1, w);
    L.h = std::max(1, h);
    // Scale proportionally on 1080p/1440p/HiDPI displays while keeping 1.0x at default 960x600.
    const float sx = float(L.w) / 960.0f;
    const float sy = float(L.h) / 600.0f;
    L.s = std::clamp(std::min(sx, sy), 1.0f, 2.0f);
    L.pillar_w = std::max(28, int(std::lround(28.0f * L.s)));
    const float avail_w = std::max(320.0f, float(L.w) - 2.0f * float(L.pillar_w));
    // Constrain UI content inside a balanced centered safe-frame on ultrawide monitors (21:9 / 32:9).
    L.frame_w = std::min(avail_w, 980.0f * L.s);
    L.frame_x = float(L.pillar_w) + (avail_w - L.frame_w) * 0.5f;
    L.frame_r = L.frame_x + L.frame_w;
    return L;
}

std::pair<float, float> LauncherUI::to_surface_coords(int logical_x, int logical_y) const {
    if (!window_) return {float(logical_x), float(logical_y)};
    int lw = 0, lh = 0;
    SDL_GetWindowSize(window_, &lw, &lh);
    if (lw <= 0 || lh <= 0) return {float(logical_x), float(logical_y)};
    return {
        float(logical_x) * (float(win_w_) / float(lw)),
        float(logical_y) * (float(win_h_) / float(lh)),
    };
}

bool LauncherUI::game_is_running() const {
    return active_game_proc_.has_value() && active_game_proc_->valid();
}

void LauncherUI::poll_active_game() {
    if (!active_game_proc_ || !active_game_proc_->valid()) return;
    int exit_code = 0;
    if (poll_process(*active_game_proc_, &exit_code)) {
        const std::string title = active_game_title_;
        const bool was_native = active_game_is_native_;
        active_game_proc_.reset();
        active_game_title_.clear();
        active_game_is_umu_ = false;
        active_game_is_native_ = false;
        running_steady_drawn_ = false;
        if (exit_code != 0) {
            status_whisper_ = diagnose_launch_failure(title, exit_code, paths_.cache_dir / "last-launch.log", was_native);
            status_is_error_ = true;
        } else {
            status_whisper_.clear();
            status_is_error_ = false;
        }
        dirty_ = true;
    }
}

bool is_gamescope_session() {
#ifdef _WIN32
    return false;
#else
    const char* gs = std::getenv("GAMESCOPE_WAYLAND_DISPLAY");
    return (gs && *gs);
#endif
}

bool is_launched_from_steam() {
    const char* sg = std::getenv("SteamGameId");
    return (sg && *sg && std::strcmp(sg, "0") != 0);
}

bool is_steam_gaming_mode() {
    return is_gamescope_session() || is_launched_from_steam();
}

bool LauncherUI::init_sdl_video() {
#ifdef _WIN32
#ifdef SDL_HINT_WINDOWS_DPI_AWARENESS
    SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");
#endif
#else
    // Match the desktop/AppStream ID so Wayland/X11 docks & taskbars show our icon and group windows properly.
    ::setenv("SDL_VIDEO_X11_WMCLASS", kAppId, 0);
#endif
#ifdef SDL_HINT_APP_ID
    SDL_SetHint(SDL_HINT_APP_ID, kAppId);
#endif
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "0");
    SDL_SetHint(SDL_HINT_VIDEO_X11_NET_WM_BYPASS_COMPOSITOR, "0");
    // Render directly into the X11/Wayland/GDI window framebuffer without probing OpenGL/GLX/Mesa/D3D.
    SDL_SetHint(SDL_HINT_FRAMEBUFFER_ACCELERATION, "0");
    SDL_SetHint(SDL_HINT_VIDEO_ALLOW_SCREENSAVER, "1");

    // Initialize ONLY video (+ implicit events). GameController is deferred until after first frame!
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        std::fprintf(stderr, "SDL_Init(SDL_INIT_VIDEO) failed: %s\n", SDL_GetError());
        return false;
    }

    Uint32 win_flags = SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI;
    const int init_w = std::max(kMinWindowWidth, opts_.initial_width);
    const int init_h = std::max(kMinWindowHeight, opts_.initial_height);
    window_ = SDL_CreateWindow(
        kAppTitle,
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        init_w, init_h,
        win_flags);
    if (!window_) {
        std::fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        return false;
    }
    SDL_SetWindowMinimumSize(window_, kMinWindowWidth, kMinWindowHeight);
    SDL_StopTextInput();

    load_fonts();
    return true;
}

void LauncherUI::init_deferred_subsystems() {
    if (deferred_init_done_) return;
    deferred_init_done_ = true;

    apply_window_icon();

    if (SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) == 0) {
        gamepad_inited_ = true;
        open_controllers();
    }
    trim_heap();
}

void LauncherUI::shutdown_sdl() {
    if (!editing_setting_id_.empty()) {
        SDL_StopTextInput();
        editing_setting_id_.clear();
    }
    if (active_game_proc_) {
        close_process_handle(*active_game_proc_);
        active_game_proc_.reset();
    }
    join_async_discovery();
    if (gamepad_inited_) {
        close_controllers();
        gamepad_inited_ = false;
    }
    fonts_.clear();
    bg_cache_.clear();
    fallback_canvas_.clear();
    crest_img_.clear();
    gow1_icon_img_.clear();
    gow2_icon_img_.clear();
    if (window_) {
        SDL_DestroyWindow(window_);
        window_ = nullptr;
    }
    if (SDL_WasInit(0) != 0) {
        SDL_Quit();
    }
}

void LauncherUI::load_fonts() {
    if (fonts_.load_embedded_default()) return;
    if (auto font_p = get_asset_path("fonts/Cinzel.ttf", paths_)) {
        fonts_.load_from_file(*font_p);
    }
}

void LauncherUI::ensure_crest_loaded() {
    if (!crest_img_.empty()) return;
    crest_img_ = decode_crest_image(paths_);
}

void LauncherUI::ensure_game_icons_loaded() {
    if (gow1_icon_img_.empty()) {
        auto asset = embedded_gow1_icon_png();
        if (!asset.empty()) gow1_icon_img_ = decode_png_memory(asset.data, asset.size);
        if (gow1_icon_img_.empty()) {
            if (auto p = get_icon_path("gow1", paths_)) gow1_icon_img_ = load_png_file(*p);
        }
    }
    if (gow2_icon_img_.empty()) {
        auto asset = embedded_gow2_icon_png();
        if (!asset.empty()) gow2_icon_img_ = decode_png_memory(asset.data, asset.size);
        if (gow2_icon_img_.empty()) {
            if (auto p = get_icon_path("gow2", paths_)) gow2_icon_img_ = load_png_file(*p);
        }
    }
}

void LauncherUI::apply_window_icon() {
    if (!window_) return;
    ensure_crest_loaded();
    if (!crest_img_.empty()) {
        SDL_Surface* icon_surf = SDL_CreateRGBSurfaceWithFormatFrom(
            crest_img_.pixels.data(),
            crest_img_.w,
            crest_img_.h,
            32,
            crest_img_.w * 4,
            SDL_PIXELFORMAT_ARGB8888);
        if (icon_surf) {
            SDL_SetWindowIcon(window_, icon_surf);
            SDL_FreeSurface(icon_surf);
        }
        // Keep full 256x256 crest so header medallion stays razor-sharp on 1440p/4K HiDPI.
    }
}

void LauncherUI::ensure_bg_cache(int w, int h, int pillar_w) {
    if (bg_cache_.w == w && bg_cache_.h == h && bg_pillar_w_ == pillar_w && !bg_cache_.empty()) return;
    bg_cache_.clear();
    bg_cache_.w = w;
    bg_cache_.h = h;
    bg_pillar_w_ = pillar_w;
    bg_cache_.pixels.assign(size_t(w) * size_t(h), 0xFF000000u);

    CanvasView bg_view = bg_cache_.view();
    {
        Image raw_backdrop = decode_backdrop_image(paths_);
        draw_backdrop(bg_view, raw_backdrop.view());
        raw_backdrop.clear();  // Immediately free decoded backdrop buffer
    }
    {
        Image pillar = build_meander_pillar_image(h, pillar_w);
        draw_meander_pillars(bg_view, pillar.view());
        pillar.clear();
    }
    trim_heap();
}

void LauncherUI::paint_background_direct(CanvasView dst, int pillar_w) {
    {
        Image raw_backdrop = decode_backdrop_image(paths_);
        draw_backdrop(dst, raw_backdrop.view());
        raw_backdrop.clear();  // Immediately free decoded backdrop before allocating anything else
    }
    {
        Image pillar = build_meander_pillar_image(dst.h, pillar_w);
        draw_meander_pillars(dst, pillar.view());
        pillar.clear();
    }
}

void LauncherUI::open_controllers() {
    int count = SDL_NumJoysticks();
    for (int i = 0; i < count; ++i) {
        if (SDL_IsGameController(i)) {
            SDL_JoystickID jid = SDL_JoystickGetDeviceInstanceID(i);
            bool already_open = std::any_of(controllers_.begin(), controllers_.end(), [jid](SDL_GameController* existing) {
                return existing && SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(existing)) == jid;
            });
            if (already_open) continue;
            if (SDL_GameController* c = SDL_GameControllerOpen(i)) {
                controllers_.push_back(c);
            }
        }
    }
}

void LauncherUI::close_controllers() {
    for (auto* c : controllers_) SDL_GameControllerClose(c);
    controllers_.clear();
}

std::string LauncherUI::controller_kind_from_sdl(SDL_GameController* ctrl) const {
    if (!ctrl) return "xbox";
    SDL_GameControllerType t = SDL_GameControllerGetType(ctrl);
    if (t == SDL_CONTROLLER_TYPE_PS3 || t == SDL_CONTROLLER_TYPE_PS4 || t == SDL_CONTROLLER_TYPE_PS5) {
        return "playstation";
    }
    return "xbox";
}

void LauncherUI::refresh_disc_state() {
    has_binaries_ = has_windows_binaries(paths_.game_dir);
    has_native_binaries_ = has_native_binaries(paths_.game_dir);
    configured_disc_ = get_configured_disc(paths_.game_dir);
    game_settings_ = load_game_settings(paths_.game_dir);
    upscaler_avail_ = detect_upscaler_availability(paths_.game_dir);
    std::error_code ec;
    disc_exists_ = configured_disc_ && fs::exists(*configured_disc_, ec);
    disc_validation_ = configured_disc_ ? std::optional<ValidationResult>(validate_pick(*configured_disc_)) : std::nullopt;

    disc_warning_.clear();
    disc_warning_is_error_ = false;
    if (disc_validation_) {
        if (!disc_validation_->ok) {
            disc_warning_ = disc_validation_->problem;
            disc_warning_is_error_ = true;
        } else if (!disc_validation_->is_expected_region) {
            disc_warning_ = "Warning: Non-US disc detected (" + disc_validation_->title_id +
                            "). Expected US disc BCUS98229.";
            disc_warning_is_error_ = false;
        }
    }
}

void LauncherUI::apply_preferred_runtime() {
    if (runners_.empty()) {
        runner_idx_ = 0;
        return;
    }
    if (prefs_.preferred_runtime.empty()) {
        runner_idx_ = std::clamp(runner_idx_, 0, int(runners_.size()) - 1);
        return;
    }
    if (prefs_.preferred_runtime == "native") {
        for (size_t i = 0; i < runners_.size(); ++i) {
            if (runners_[i].kind == "native") {
                runner_idx_ = int(i);
                return;
            }
        }
    } else if (prefs_.preferred_runtime == "proton") {
        for (size_t i = 0; i < runners_.size(); ++i) {
            if (runners_[i].kind != "native") {
                runner_idx_ = int(i);
                return;
            }
        }
    } else {
        for (size_t i = 0; i < runners_.size(); ++i) {
            if (runners_[i].compat_tool_id == prefs_.preferred_runtime ||
                runners_[i].name == prefs_.preferred_runtime) {
                runner_idx_ = int(i);
                return;
            }
        }
    }
    runner_idx_ = std::clamp(runner_idx_, 0, int(runners_.size()) - 1);
}

void LauncherUI::apply_discovery_result(AsyncDiscoveryResult&& res) {
    runners_ = std::move(res.runners);
    runners_loaded_ = true;
    apply_preferred_runtime();
    protonplus_ = std::move(res.protonplus);

    steam_installs_ = std::move(res.steam_installs);
    steam_user_entries_.clear();
    for (size_t i = 0; i < steam_installs_.size(); ++i) {
        for (size_t u = 0; u < steam_installs_[i].users.size(); ++u) {
            steam_user_entries_.emplace_back(i, u);
        }
    }
    if (steam_user_idx_ >= int(steam_user_entries_.size())) steam_user_idx_ = 0;

    auto modes = available_steam_modes();
    if (std::find(modes.begin(), modes.end(), steam_mode_) == modes.end() && !modes.empty()) {
        steam_mode_ = modes.front();
    }

    auto rows = focusable_rows();
    if (!rows.empty() && std::find(rows.begin(), rows.end(), focus_id_) == rows.end()) {
        focus_id_ = rows.front();
    }
}

void LauncherUI::refresh_discovery_sync() {
    AsyncDiscoveryResult res;
    res.runners = detect_runtime_runners(paths_.game_dir);
    res.protonplus = detect_protonplus();
    res.steam_installs = detect_steam_installations();
    apply_discovery_result(std::move(res));
}

void LauncherUI::refresh_state() {
    join_async_discovery();
    refresh_disc_state();
    refresh_discovery_sync();
}

void LauncherUI::start_async_discovery() {
    join_async_discovery();
    discovery_ready_.store(false, std::memory_order_release);
    const Uint32 ev_type = discovery_event_type_;
    const fs::path game_dir = paths_.game_dir;
    discovery_thread_ = std::thread([this, ev_type, game_dir]() {
        AsyncDiscoveryResult res;
        res.runners = detect_runtime_runners(game_dir);
        res.protonplus = detect_protonplus();
        res.steam_installs = detect_steam_installations();
        {
            std::lock_guard<std::mutex> lk(discovery_mtx_);
            discovery_pending_ = std::move(res);
        }
        discovery_ready_.store(true, std::memory_order_release);
        if (ev_type != 0 && ev_type != static_cast<Uint32>(-1)) {
            SDL_Event ev{};
            ev.type = ev_type;
            SDL_PushEvent(&ev);
        }
    });
}

void LauncherUI::join_async_discovery() {
    if (discovery_thread_.joinable()) {
        discovery_thread_.join();
    }
}

bool LauncherUI::consume_async_discovery() {
    if (!discovery_ready_.load(std::memory_order_acquire)) return false;
    std::optional<AsyncDiscoveryResult> pending;
    {
        std::lock_guard<std::mutex> lk(discovery_mtx_);
        pending = std::move(discovery_pending_);
        discovery_pending_.reset();
    }
    discovery_ready_.store(false, std::memory_order_release);
    join_async_discovery();
    if (!pending) return false;
    apply_discovery_result(std::move(*pending));
    dirty_ = true;
    return true;
}

std::vector<std::string> LauncherUI::available_steam_modes() const {
    std::vector<std::string> modes;
#ifdef _WIN32
    modes.push_back("self");
#else
    bool selected_is_flatpak = false;
    if (!steam_user_entries_.empty()) {
        auto [inst_i, _] = steam_user_entries_[size_t(std::clamp(steam_user_idx_, 0, int(steam_user_entries_.size()) - 1))];
        if (inst_i < steam_installs_.size()) selected_is_flatpak = steam_installs_[inst_i].is_flatpak;
    }
    if (paths_.appimage_path && !selected_is_flatpak) modes.push_back("appimage");
#endif
    modes.push_back("separate");
#ifdef _WIN32
    modes.push_back("launcher");
#else
    if (has_binaries_ || opts_.demo_ready || !has_native_binaries_) {
        modes.push_back("launcher");
    }
#endif
    return modes;
}

namespace {

constexpr const char* kGameSettingRowIds[] = {
    "gs_fullscreen",
    "gs_window_size",
    "gs_render_scale",
    "gs_upscaler",
    "gs_upscale_mode",
    "gs_sharpness",
    "gs_aa",
    "gs_tex_filter",
    "gs_vsync",
    "gs_unlocked_fps",
    "gs_max_fps",
    "gs_show_fps",
    "gs_camera_fov",
    "gs_camera_distance",
    "gs_photo_mode",
    "gs_control_preset",
    "gs_button_icons",
    "gs_vibration",
    "gs_vibration_strength",
    "gs_bg_audio",
};
constexpr int kGameSettingCount = static_cast<int>(std::size(kGameSettingRowIds));
constexpr int kGameSettingsVisible = 7;
constexpr int kControlRowCount = kControlActionCount + 1;  // 24 Bind.* actions + ControlsKey
constexpr int kControlsVisible = 7;

int game_setting_row_index(const std::string& row_id) {
    for (int i = 0; i < kGameSettingCount; ++i) {
        if (row_id == kGameSettingRowIds[i]) return i;
    }
    return -1;
}

std::string control_row_id(int idx) {
    if (idx == kControlActionCount) return "ctrl_menu_key";
    return "ctrl_" + std::to_string(idx);
}

int control_row_index(const std::string& row_id) {
    if (row_id == "ctrl_menu_key") return kControlActionCount;
    if (row_id.rfind("ctrl_", 0) == 0 && row_id.size() > 5) {
        const char* p = row_id.c_str() + 5;
        char* end = nullptr;
        long v = std::strtol(p, &end, 10);
        if (end && *end == '\0' && v >= 0 && v < kControlActionCount) return static_cast<int>(v);
    }
    return -1;
}

uint16_t sdl_keycode_to_vk(SDL_Keycode k) {
    if (k >= SDLK_a && k <= SDLK_z) return static_cast<uint16_t>('A' + (k - SDLK_a));
    if (k >= SDLK_0 && k <= SDLK_9) return static_cast<uint16_t>('0' + (k - SDLK_0));
    if (k >= SDLK_F1 && k <= SDLK_F12) return static_cast<uint16_t>(0x70 + (k - SDLK_F1));
    if (k >= SDLK_F13 && k <= SDLK_F24) return static_cast<uint16_t>(0x7C + (k - SDLK_F13));
    if (k >= SDLK_KP_1 && k <= SDLK_KP_9) return static_cast<uint16_t>(0x61 + (k - SDLK_KP_1));
    switch (k) {
        case SDLK_KP_0:        return 0x60;
        case SDLK_KP_MULTIPLY: return 0x6A;
        case SDLK_KP_PLUS:     return 0x6B;
        case SDLK_KP_MINUS:    return 0x6D;
        case SDLK_KP_PERIOD:   return 0x6E;
        case SDLK_KP_DIVIDE:   return 0x6F;
        case SDLK_SPACE:       return 0x20;
        case SDLK_RETURN:
        case SDLK_KP_ENTER:    return 0x0D;
        case SDLK_BACKSPACE:   return 0x08;
        case SDLK_TAB:         return 0x09;
        case SDLK_UP:          return 0x26;
        case SDLK_DOWN:        return 0x28;
        case SDLK_LEFT:        return 0x25;
        case SDLK_RIGHT:       return 0x27;
        case SDLK_LSHIFT:      return 0xA0;
        case SDLK_RSHIFT:      return 0xA1;
        case SDLK_LCTRL:       return 0xA2;
        case SDLK_RCTRL:       return 0xA3;
        case SDLK_LALT:        return 0xA4;
        case SDLK_RALT:        return 0xA5;
        case SDLK_CAPSLOCK:    return 0x14;
        case SDLK_INSERT:      return 0x2D;
        case SDLK_DELETE:      return 0x2E;
        case SDLK_HOME:        return 0x24;
        case SDLK_END:         return 0x23;
        case SDLK_PAGEUP:      return 0x21;
        case SDLK_PAGEDOWN:    return 0x22;
        case SDLK_SEMICOLON:   return 0xBA;
        case SDLK_EQUALS:      return 0xBB;
        case SDLK_COMMA:       return 0xBC;
        case SDLK_MINUS:       return 0xBD;
        case SDLK_PERIOD:      return 0xBE;
        case SDLK_SLASH:       return 0xBF;
        case SDLK_BACKQUOTE:   return 0xC0;
        case SDLK_LEFTBRACKET: return 0xDB;
        case SDLK_BACKSLASH:   return 0xDC;
        case SDLK_RIGHTBRACKET:return 0xDD;
        case SDLK_QUOTE:       return 0xDE;
        default:               return 0;
    }
}

PadInput sdl_button_to_pad_input(Uint8 btn) {
    switch (btn) {
        case SDL_CONTROLLER_BUTTON_A:             return PadInput::A;
        case SDL_CONTROLLER_BUTTON_B:             return PadInput::B;
        case SDL_CONTROLLER_BUTTON_X:             return PadInput::X;
        case SDL_CONTROLLER_BUTTON_Y:             return PadInput::Y;
        case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:  return PadInput::LB;
        case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return PadInput::RB;
        case SDL_CONTROLLER_BUTTON_LEFTSTICK:     return PadInput::LS;
        case SDL_CONTROLLER_BUTTON_RIGHTSTICK:    return PadInput::RS;
        case SDL_CONTROLLER_BUTTON_START:         return PadInput::Menu;
        case SDL_CONTROLLER_BUTTON_BACK:          return PadInput::View;
        case SDL_CONTROLLER_BUTTON_DPAD_UP:       return PadInput::Up;
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN:     return PadInput::Down;
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT:     return PadInput::Left;
        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:    return PadInput::Right;
        default:                                  return PadInput::None;
    }
}

PadInput sdl_axis_to_pad_input(Uint8 axis, Sint16 value) {
    constexpr int kAxisCaptureThresh = 20000;
    if (axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT && value > kAxisCaptureThresh) return PadInput::LT;
    if (axis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT && value > kAxisCaptureThresh) return PadInput::RT;
    if (axis == SDL_CONTROLLER_AXIS_LEFTY) {
        if (value < -kAxisCaptureThresh) return PadInput::LsUp;
        if (value > kAxisCaptureThresh) return PadInput::LsDown;
    }
    if (axis == SDL_CONTROLLER_AXIS_LEFTX) {
        if (value < -kAxisCaptureThresh) return PadInput::LsLeft;
        if (value > kAxisCaptureThresh) return PadInput::LsRight;
    }
    if (axis == SDL_CONTROLLER_AXIS_RIGHTY) {
        if (value < -kAxisCaptureThresh) return PadInput::RsUp;
        if (value > kAxisCaptureThresh) return PadInput::RsDown;
    }
    if (axis == SDL_CONTROLLER_AXIS_RIGHTX) {
        if (value < -kAxisCaptureThresh) return PadInput::RsLeft;
        if (value > kAxisCaptureThresh) return PadInput::RsRight;
    }
    return PadInput::None;
}

}  // namespace

void LauncherUI::set_screen(Screen s) {
    Screen prev = screen_;
    screen_ = s;
    hover_hit_id_.clear();
    if (!editing_setting_id_.empty()) {
        editing_setting_id_.clear();
        editing_setting_buf_.clear();
        editing_select_all_ = false;
        SDL_StopTextInput();
    }
    capturing_bind_ = false;
    capture_row_idx_ = -1;
    dragging_scrollbar_ = false;
    dragging_controls_scrollbar_ = false;

    if (s == Screen::Options || s == Screen::GameSettings) {
        game_settings_ = load_game_settings(paths_.game_dir);
        upscaler_avail_ = detect_upscaler_availability(paths_.game_dir);
    }
    if (s == Screen::Options || s == Screen::Controls) {
        controls_ = load_controls_config(paths_.game_dir);
    }
    if (s == Screen::GameSettings) {
        settings_scroll_ = 0;
        settings_status_.clear();
        settings_status_is_error_ = false;
    } else if (s == Screen::Controls) {
        controls_scroll_ = 0;
        controls_slot_ = 0;
        controls_status_.clear();
        controls_status_is_error_ = false;
    }
    auto rows = focusable_rows();
    if (s == Screen::Options && prev == Screen::GameSettings) {
        focus_id_ = "opt_game_settings";
    } else if (s == Screen::Options && prev == Screen::Controls) {
        focus_id_ = "opt_controls";
    } else {
        focus_id_ = rows.empty() ? "" : rows.front();
    }
    dirty_ = true;
}

std::vector<std::string> LauncherUI::focusable_rows() const {
    if (screen_ == Screen::Main) {
        std::vector<std::string> rows = {"play_gow1", "play_gow2"};
        if (can_launch_gamesel()) rows.push_back("play_gamesel");
        rows.push_back("open_options");
        if (!available_update_version_.empty()) rows.push_back("update_now");
        return rows;
    }
    if (screen_ == Screen::Onboarding) {
        return {"onb_choose_folder", "onb_choose_iso", "onb_options"};
    }
    if (screen_ == Screen::OnboardingProton) {
        return {"onb_open_protonplus", "onb_refresh_proton", "onb_continue_main"};
    }
    if (screen_ == Screen::NativeMigration) {
        return {"mig_switch_native", "mig_stay_proton"};
    }
    if (screen_ == Screen::GameSettings) {
        std::vector<std::string> rows;
        rows.reserve(kGameSettingCount + 2);
        for (const char* id : kGameSettingRowIds) rows.emplace_back(id);
        rows.emplace_back("gs_reset");
        rows.emplace_back("gs_back");
        return rows;
    }
    if (screen_ == Screen::Controls) {
        std::vector<std::string> rows;
        rows.reserve(kControlRowCount + 2);
        for (int i = 0; i < kControlRowCount; ++i) rows.push_back(control_row_id(i));
        rows.emplace_back("ctrl_reset");
        rows.emplace_back("ctrl_back");
        return rows;
    }
    std::vector<std::string> rows = {"opt_game_copy"};
    if (requires_compat_layer()) rows.push_back("opt_proton");
    if (supports_steam_shortcuts()) {
        rows.push_back("opt_steam_mode");
        if (steam_user_entries_.size() > 1) rows.push_back("opt_steam_account");
    }
    rows.push_back("opt_game_folder");
    rows.push_back("opt_game_settings");
    rows.push_back("opt_controls");
    rows.push_back("opt_back");
    return rows;
}

void LauncherUI::ensure_settings_focus_visible() {
    if (screen_ != Screen::GameSettings) return;
    int idx = game_setting_row_index(focus_id_);
    if (idx < 0) return;
    if (idx < settings_scroll_) settings_scroll_ = idx;
    else if (idx >= settings_scroll_ + kGameSettingsVisible) {
        settings_scroll_ = idx - kGameSettingsVisible + 1;
    }
    settings_scroll_ = std::clamp(settings_scroll_, 0, std::max(0, kGameSettingCount - kGameSettingsVisible));
}

void LauncherUI::sync_focus_to_settings_scroll() {
    if (screen_ != Screen::GameSettings) return;
    int idx = game_setting_row_index(focus_id_);
    if (idx < 0) return;
    const int first = std::clamp(settings_scroll_, 0, std::max(0, kGameSettingCount - kGameSettingsVisible));
    const int last = std::min(kGameSettingCount - 1, first + kGameSettingsVisible - 1);
    if (idx < first) focus_id_ = kGameSettingRowIds[first];
    else if (idx > last) focus_id_ = kGameSettingRowIds[last];
}

void LauncherUI::ensure_controls_focus_visible() {
    if (screen_ != Screen::Controls) return;
    int idx = control_row_index(focus_id_);
    if (idx < 0) return;
    if (idx < controls_scroll_) controls_scroll_ = idx;
    else if (idx >= controls_scroll_ + kControlsVisible) {
        controls_scroll_ = idx - kControlsVisible + 1;
    }
    controls_scroll_ = std::clamp(controls_scroll_, 0, std::max(0, kControlRowCount - kControlsVisible));
    if (idx == kControlActionCount) controls_slot_ = 0;
}

void LauncherUI::sync_focus_to_controls_scroll() {
    if (screen_ != Screen::Controls) return;
    int idx = control_row_index(focus_id_);
    if (idx < 0) return;
    const int first = std::clamp(controls_scroll_, 0, std::max(0, kControlRowCount - kControlsVisible));
    const int last = std::min(kControlRowCount - 1, first + kControlsVisible - 1);
    if (idx < first) focus_id_ = control_row_id(first);
    else if (idx > last) focus_id_ = control_row_id(last);
    if (control_row_index(focus_id_) == kControlActionCount) controls_slot_ = 0;
}

void LauncherUI::move_focus(int delta) {
    auto rows = focusable_rows();
    if (rows.empty()) return;
    int idx = 0;
    for (size_t i = 0; i < rows.size(); ++i) {
        if (rows[i] == focus_id_) { idx = int(i); break; }
    }
    idx = (idx + delta + int(rows.size())) % int(rows.size());
    focus_id_ = rows[size_t(idx)];
    ensure_settings_focus_visible();
    ensure_controls_focus_visible();
    dirty_ = true;
}

void LauncherUI::handle_nav(const std::string& action, const std::string& mode) {
    input_mode_ = mode;
    if (exp_warn_open_) {
        if (action == "left" || action == "right" || action == "up" || action == "down") {
            exp_warn_btn_ = 1 - exp_warn_btn_;
            dirty_ = true;
        } else if (action == "confirm") {
            on_confirm_experimental_warning(exp_warn_btn_ == 0);
        } else if (action == "back") {
            on_confirm_experimental_warning(false);
        }
        return;
    }
    if (action == "up") { move_focus(-1); return; }
    if (action == "down") { move_focus(1); return; }

    if (action == "left" || action == "right") {
        int dir = (action == "right") ? 1 : -1;
        if (screen_ == Screen::Options) {
            if (focus_id_ == "opt_game_copy") {
                disc_sub_focus_ = (disc_sub_focus_ + 1) % 2;
                dirty_ = true;
            } else if (focus_id_ == "opt_proton") {
                cycle_runner(dir);
            } else if (focus_id_ == "opt_steam_mode") {
                cycle_steam_mode(dir);
            } else if (focus_id_ == "opt_steam_account") {
                cycle_steam_user(dir);
            }
        } else if (screen_ == Screen::GameSettings) {
            if (game_setting_row_index(focus_id_) >= 0) {
                step_game_setting(focus_id_, dir);
            }
        } else if (screen_ == Screen::Controls) {
            int ridx = control_row_index(focus_id_);
            if (ridx >= 0 && ridx < kControlActionCount) {
                controls_slot_ = (controls_slot_ + dir + 3) % 3;
                dirty_ = true;
            }
        }
        return;
    }

    if (action == "back") {
        if (screen_ == Screen::GameSettings || screen_ == Screen::Controls) {
            set_screen(Screen::Options);
        } else if (screen_ == Screen::NativeMigration) {
            on_choose_native_migration(false);
        } else if (screen_ == Screen::Options || screen_ == Screen::OnboardingProton) {
            set_screen(Screen::Main);
        } else if (screen_ == Screen::Onboarding && disc_ready()) {
            set_screen(Screen::Main);
        }
        return;
    }

    if (action == "action_x") {
        if (screen_ == Screen::Main || screen_ == Screen::Onboarding) {
            on_choose_folder();
        } else if (screen_ == Screen::Controls) {
            clear_focused_control_slot();
        }
        return;
    }
    if (action == "action_y") {
        if (screen_ != Screen::Options) set_screen(Screen::Options);
        return;
    }

    if (action == "confirm") {
        if (screen_ == Screen::Main) {
            auto try_launch = [this](const std::string& target) {
                if (can_launch()) on_launch(target);
                else if (!disc_ready()) set_screen(Screen::Onboarding);
                else if (!runner_ready() && requires_compat_layer()) set_screen(Screen::OnboardingProton);
            };
            if (focus_id_ == "play_gow1") try_launch("gow1");
            else if (focus_id_ == "play_gow2") try_launch("gow2");
            else if (focus_id_ == "play_gamesel") try_launch("gamesel");
            else if (focus_id_ == "open_options") set_screen(Screen::Options);
            else if (focus_id_ == "update_now") on_install_update();
        } else if (screen_ == Screen::Onboarding) {
            if (focus_id_ == "onb_choose_folder") on_choose_folder();
            else if (focus_id_ == "onb_choose_iso") on_choose_iso();
            else if (focus_id_ == "onb_options") set_screen(Screen::Options);
        } else if (screen_ == Screen::OnboardingProton) {
            if (focus_id_ == "onb_open_protonplus") on_open_protonplus();
            else if (focus_id_ == "onb_refresh_proton") on_refresh_runners();
            else if (focus_id_ == "onb_continue_main") set_screen(Screen::Main);
        } else if (screen_ == Screen::NativeMigration) {
            if (focus_id_ == "mig_switch_native") on_choose_native_migration(true);
            else if (focus_id_ == "mig_stay_proton") on_choose_native_migration(false);
        } else if (screen_ == Screen::Options) {
            if (focus_id_ == "opt_game_copy") {
                if (disc_sub_focus_ == 0) on_choose_folder();
                else on_choose_iso();
            } else if (focus_id_ == "opt_proton") {
                cycle_runner(1);
            } else if (focus_id_ == "opt_steam_mode") {
                on_add_to_steam();
            } else if (focus_id_ == "opt_steam_account") {
                cycle_steam_user(1);
            } else if (focus_id_ == "opt_game_folder") {
                on_open_game_folder();
            } else if (focus_id_ == "opt_game_settings") {
                on_open_game_settings();
            } else if (focus_id_ == "opt_controls") {
                on_open_controls();
            } else if (focus_id_ == "opt_back") {
                set_screen(Screen::Main);
            }
        } else if (screen_ == Screen::GameSettings) {
            if (focus_id_ == "gs_back") {
                set_screen(Screen::Options);
            } else if (focus_id_ == "gs_reset") {
                on_reset_game_settings();
            } else if (game_setting_row_index(focus_id_) >= 0) {
                step_game_setting(focus_id_, 1);
            }
        } else if (screen_ == Screen::Controls) {
            if (focus_id_ == "ctrl_back") {
                set_screen(Screen::Options);
            } else if (focus_id_ == "ctrl_reset") {
                on_reset_controls();
            } else {
                int ridx = control_row_index(focus_id_);
                if (ridx >= 0) {
                    int slot = (ridx == kControlActionCount) ? 0 : controls_slot_;
                    begin_control_capture(ridx, slot);
                }
            }
        }
    }
}

void LauncherUI::on_launch(const std::string& target) {
    if (game_is_running()) return;
    join_async_discovery();
    consume_async_discovery();

    std::string game_title = (target == "gow1") ? "God of War"
                           : (target == "gow2") ? "God of War II"
                                                : "God of War Collection";
    const ProtonRunner* r = selected_runner();
    if (!r && requires_compat_layer() && !has_native_binaries_) {
        status_whisper_ = "No Proton runner detected.";
        status_is_error_ = true;
        dirty_ = true;
        return;
    }
    const bool want_gamesel = (target != "gow1" && target != "gow2");
#ifdef _WIN32
    ProtonRunner fallback{"Native Windows", "native", fs::path("."), "native", true, "Windows", std::nullopt, false};
    ProtonRunner chosen = r ? *r : fallback;
    bool is_native_linux = false;
#else
    ProtonRunner fallback = make_native_linux_runner(paths_.game_dir);
    ProtonRunner chosen = r ? *r : fallback;
    bool is_native_linux = (chosen.kind == "native");
    if (is_native_linux && want_gamesel) {
        const ProtonRunner* proton_fb = nullptr;
        for (const auto& cand : runners_) {
            if (cand.kind != "native") {
                proton_fb = &cand;
                break;
            }
        }
        if (!has_binaries_ || !proton_fb) {
            status_whisper_ = "Collection Menu (gamesel.exe) requires Windows binaries and Proton.";
            status_is_error_ = true;
            dirty_ = true;
            return;
        }
        chosen = *proton_fb;
        is_native_linux = false;
    }
#endif
    std::string exe_name;
    if (is_native_linux) {
        exe_name = (target == "gow2") ? "gow2" : "gow1";
    } else {
        exe_name = (target == "gow1") ? "gow1.exe" : (target == "gow2" ? "gow2.exe" : "gamesel.exe");
    }
    fs::path exe_path = paths_.game_dir / exe_name;
    std::error_code exe_ec;
    if (!fs::is_regular_file(exe_path, exe_ec)) {
        status_whisper_ = exe_name + " not found in " + shorten_home_path(paths_.game_dir);
        status_is_error_ = true;
        dirty_ = true;
        return;
    }
    SpawnedProcess proc = spawn_exe(exe_path, chosen, paths_.prefix_dir,
                                    configured_disc_, paths_.cache_dir / "last-launch.log");
    if (!proc.valid()) {
        status_whisper_ = "Could not start " + game_title + ".";
        status_is_error_ = true;
    } else {
        active_game_proc_ = proc;
        active_game_title_ = game_title;
        active_game_started_ms_ = SDL_GetTicks64();
        active_game_is_umu_ = (chosen.kind == "umu");
        active_game_is_native_ = is_native_linux;
        running_steady_drawn_ = false;
        status_whisper_.clear();
        status_is_error_ = false;
    }
    dirty_ = true;
}

void flush_input_events_only() {
    SDL_PumpEvents();
    SDL_FlushEvents(SDL_KEYDOWN, SDL_KEYUP);
    SDL_FlushEvents(SDL_MOUSEMOTION, SDL_MOUSEWHEEL);
    SDL_FlushEvents(SDL_CONTROLLERAXISMOTION, SDL_CONTROLLERBUTTONUP);
}

void LauncherUI::handle_disc_pick(int status, const fs::path& path) {
    auto st = static_cast<PickerStatus>(status);
    if (st == PickerStatus::Unavailable) {
#ifdef _WIN32
        disc_warning_ = "Could not open file picker (run with --setup <path>).";
#else
        disc_warning_ = "No file picker found (install zenity or kdialog, or run with --setup <path>).";
#endif
        disc_warning_is_error_ = true;
        dirty_ = true;
        return;
    }
    if (st != PickerStatus::Selected) return;
    auto res = validate_pick(path);
    if (res.ok && res.location) {
#ifdef _WIN32
        constexpr bool disable_updates = false;
#else
        constexpr bool disable_updates = true;
#endif
        if (!save_gowc_ini(paths_.game_dir, res.location->root, disable_updates)) {
            disc_warning_ = "Could not save gowc.ini (check game folder permissions).";
            disc_warning_is_error_ = true;
            dirty_ = true;
            return;
        }
        refresh_state();
        if (screen_ == Screen::Onboarding) {
#ifndef _WIN32
            if (has_native_binaries_ && !prefs_.native_migration_prompted) {
                prefs_.native_migration_prompted = true;
                if (prefs_.preferred_runtime.empty()) prefs_.preferred_runtime = "native";
                save_launcher_prefs(paths_.config_dir, prefs_);
            }
#endif
            set_screen((requires_compat_layer() && !runner_ready()) ? Screen::OnboardingProton : Screen::Main);
        }
    } else {
        disc_warning_ = res.problem;
        disc_warning_is_error_ = true;
    }
    dirty_ = true;
}

void LauncherUI::on_choose_folder() {
    if (game_is_running()) return;
    modal_open_ = true;
    auto picked = native_pick_folder("Select PS3 God of War Collection Folder", window_);
    flush_input_events_only();
    modal_open_ = false;
    handle_disc_pick(static_cast<int>(picked.status), picked.path);
}

void LauncherUI::on_choose_iso() {
    if (game_is_running()) return;
    modal_open_ = true;
    auto picked = native_pick_iso("Select Decrypted PS3 God of War Collection ISO", window_);
    flush_input_events_only();
    modal_open_ = false;
    handle_disc_pick(static_cast<int>(picked.status), picked.path);
}

void LauncherUI::on_refresh_runners() {
    refresh_state();
    if (screen_ == Screen::OnboardingProton && runner_ready()) {
        set_screen(Screen::Main);
    }
    dirty_ = true;
}

void LauncherUI::on_open_protonplus() {
    join_async_discovery();
    consume_async_discovery();
    open_protonplus(protonplus_);
}

void LauncherUI::on_choose_native_migration(bool switch_to_native) {
    prefs_.native_migration_prompted = true;
    prefs_.preferred_runtime = switch_to_native ? "native" : "proton";
    save_launcher_prefs(paths_.config_dir, prefs_);
    apply_preferred_runtime();
    if (switch_to_native) {
        status_whisper_ = "Switched to Native Linux. Your saves and settings are preserved.";
    } else {
        status_whisper_ = "Keeping Proton runtime. You can switch anytime in Options -> Runtime.";
    }
    status_is_error_ = false;
    set_screen(Screen::Main);
}

void LauncherUI::on_add_to_steam() {
    if (game_is_running()) return;
    if (is_steam_gaming_mode()) {
        steam_status_ = is_gamescope_session()
                            ? "Switch to Desktop Mode to add Steam shortcuts."
                            : "Close Steam before adding Steam shortcuts.";
        steam_status_is_error_ = true;
        dirty_ = true;
        return;
    }
    join_async_discovery();
    consume_async_discovery();

    if (steam_user_entries_.empty()) {
        steam_status_ = "No Steam installation or user found.";
        steam_status_is_error_ = true;
        dirty_ = true;
        return;
    }
    auto [inst_i, user_i] = steam_user_entries_[size_t(std::clamp(steam_user_idx_, 0, int(steam_user_entries_.size()) - 1))];
    const auto& inst = steam_installs_[inst_i];
    const auto& user = inst.users[user_i];
    std::optional<std::string> compat;
#ifndef _WIN32
    auto steam_visible = filter_runners_for_steam(runners_, inst.root, inst.is_flatpak);
    if (const auto* r = selected_runner(); r && r->kind != "umu" && r->kind != "native") {
        auto it = std::find_if(steam_visible.begin(), steam_visible.end(), [r](const ProtonRunner& vr) {
            return vr.compat_tool_id == r->compat_tool_id;
        });
        if (it != steam_visible.end()) {
            compat = it->compat_tool_id;
        }
    }
    if (!compat && !steam_visible.empty()) {
        compat = steam_visible.front().compat_tool_id;
    }
#endif
    std::optional<fs::path> self_or_appimage = (steam_mode_ == "self")
                                                   ? std::optional<fs::path>(get_executable_path())
                                                   : paths_.appimage_path;
    auto res = add_gow_shortcuts(inst, user, paths_.game_dir, steam_mode_, compat,
                                 paths_.icons_dir, configured_disc_, false, self_or_appimage, true,
                                 using_native_linux());
    if (res.ok) {
        if (!res.compat_tool_error.empty()) {
            steam_status_ = res.compat_tool_error;
            steam_status_is_error_ = true;
        } else {
            steam_status_ = "Added to Steam (" + user.persona_name + "). Restart Steam to see changes.";
            steam_status_is_error_ = false;
        }
    } else {
        steam_status_ = res.error;
        steam_status_is_error_ = true;
    }
    dirty_ = true;
}

void LauncherUI::on_open_game_folder() {
    open_folder_in_file_manager(paths_.game_dir);
}

void LauncherUI::on_open_game_settings() {
    set_screen(Screen::GameSettings);
}

void LauncherUI::on_open_controls() {
    set_screen(Screen::Controls);
}

void LauncherUI::on_install_update() {
    if (game_is_running() || available_update_version_.empty()) return;
    modal_open_ = true;
#ifdef _WIN32
    void* owner = win32_window_hwnd(window_);
#else
    void* owner = nullptr;
#endif
    std::string err;
    bool ok = updater::install(paths_.game_dir, owner, &err);
    flush_input_events_only();
    modal_open_ = false;
    if (!ok && !err.empty() && err != "cancelled") {
        status_whisper_ = "Update failed: " + err;
        status_is_error_ = true;
    }
    dirty_ = true;
}

void LauncherUI::begin_control_capture(int row_idx, int slot) {
    if (row_idx < 0 || row_idx >= kControlRowCount) return;
    capturing_bind_ = true;
    capture_row_idx_ = row_idx;
    capture_slot_ = (row_idx == kControlActionCount) ? 0 : std::clamp(slot, 0, 2);
    controls_slot_ = capture_slot_;
    focus_id_ = control_row_id(row_idx);
    ensure_controls_focus_visible();
    if (capture_slot_ == 2 && row_idx < kControlActionCount) {
        controls_status_ = "Press controller input... (Esc cancel, Del clear)";
    } else {
        controls_status_ = "Press a key... (Esc cancel, Del clear)";
    }
    controls_status_is_error_ = false;
    dirty_ = true;
}

void LauncherUI::apply_captured_vk(uint16_t vk) {
    if (!capturing_bind_ || capture_row_idx_ < 0 || capture_row_idx_ >= kControlRowCount) return;
    if (capture_row_idx_ == kControlActionCount) {
        uint16_t eff = vk ? vk : uint16_t(0x70);  // VK_F1 default
        controls_.menu_key = eff;
        if (save_controls_menu_key_patch(paths_.game_dir, eff)) {
            controls_status_ = "Saved ControlsKey to settings.ini";
            controls_status_is_error_ = false;
        } else {
            controls_status_ = "Failed to save settings.ini";
            controls_status_is_error_ = true;
        }
    } else if (capture_slot_ == 0 || capture_slot_ == 1) {
        auto act = static_cast<ControlAction>(capture_row_idx_);
        ControlBinding& b = controls_.bindings[static_cast<size_t>(capture_row_idx_)];
        b.key[capture_slot_] = vk;
        if (save_control_binding_patch(paths_.game_dir, act, b)) {
            controls_status_ = "Saved to settings.ini";
            controls_status_is_error_ = false;
        } else {
            controls_status_ = "Failed to save settings.ini";
            controls_status_is_error_ = true;
        }
    }
    capturing_bind_ = false;
    capture_row_idx_ = -1;
    dirty_ = true;
}

void LauncherUI::apply_captured_pad(PadInput pad) {
    if (!capturing_bind_ || capture_row_idx_ < 0 || capture_row_idx_ >= kControlActionCount || capture_slot_ != 2) return;
    auto act = static_cast<ControlAction>(capture_row_idx_);
    ControlBinding& b = controls_.bindings[static_cast<size_t>(capture_row_idx_)];
    b.pad = pad;
    if (save_control_binding_patch(paths_.game_dir, act, b)) {
        controls_status_ = "Saved to settings.ini";
        controls_status_is_error_ = false;
    } else {
        controls_status_ = "Failed to save settings.ini";
        controls_status_is_error_ = true;
    }
    capturing_bind_ = false;
    capture_row_idx_ = -1;
    dirty_ = true;
}

void LauncherUI::clear_focused_control_slot() {
    int ridx = control_row_index(focus_id_);
    if (ridx < 0) return;
    if (ridx == kControlActionCount) {
        controls_.menu_key = 0x70;
        if (save_controls_menu_key_patch(paths_.game_dir, controls_.menu_key)) {
            controls_status_ = "Reset ControlsKey to F1";
            controls_status_is_error_ = false;
        } else {
            controls_status_ = "Failed to save settings.ini";
            controls_status_is_error_ = true;
        }
    } else {
        auto act = static_cast<ControlAction>(ridx);
        ControlBinding& b = controls_.bindings[static_cast<size_t>(ridx)];
        if (controls_slot_ == 0) b.key[0] = 0;
        else if (controls_slot_ == 1) b.key[1] = 0;
        else b.pad = PadInput::None;
        if (save_control_binding_patch(paths_.game_dir, act, b)) {
            controls_status_ = "Cleared binding in settings.ini";
            controls_status_is_error_ = false;
        } else {
            controls_status_ = "Failed to save settings.ini";
            controls_status_is_error_ = true;
        }
    }
    capturing_bind_ = false;
    capture_row_idx_ = -1;
    dirty_ = true;
}

void LauncherUI::on_reset_controls() {
    if (reset_controls_to_defaults(paths_.game_dir, controls_)) {
        controls_status_ = "Reset controls to defaults";
        controls_status_is_error_ = false;
    } else {
        controls_status_ = "Failed to save settings.ini";
        controls_status_is_error_ = true;
    }
    capturing_bind_ = false;
    capture_row_idx_ = -1;
    dirty_ = true;
}

void LauncherUI::on_confirm_experimental_warning(bool accept) {
    const std::string row_id = exp_warn_row_id_;
    const int delta = exp_warn_delta_;
    exp_warn_open_ = false;
    exp_warn_row_id_.clear();
    exp_warn_delta_ = 0;
    exp_warn_btn_ = 0;
    if (accept) {
        game_settings_.experimental_warned = true;
        save_game_setting_patch(paths_.game_dir, serialize_setting_row("gs_experimental_warned", game_settings_));
        if (!row_id.empty()) step_game_setting(row_id, delta);
    }
    dirty_ = true;
}

void LauncherUI::step_game_setting(const std::string& row_id, int delta) {
    if ((row_id == "gs_camera_fov" || row_id == "gs_camera_distance" || row_id == "gs_photo_mode") &&
        !game_settings_.experimental_warned) {
        exp_warn_open_ = true;
        exp_warn_row_id_ = row_id;
        exp_warn_delta_ = delta;
        exp_warn_btn_ = 0;
        dirty_ = true;
        return;
    }
    if (row_id == "gs_fullscreen") {
        game_settings_.fullscreen = !game_settings_.fullscreen;
    } else if (row_id == "gs_window_size") {
        step_window_size(game_settings_, delta);
    } else if (row_id == "gs_render_scale") {
        step_render_resolution(game_settings_, delta);
    } else if (row_id == "gs_upscaler") {
        auto opts = available_upscalers(upscaler_avail_);
        if (opts.size() <= 1) {
            return;  // Preserve any saved upscaler setting in settings.ini when unavailable on this machine.
        }
        int cur = effective_upscaler(game_settings_.upscaler, upscaler_avail_);
        int idx = 0;
        for (size_t i = 0; i < opts.size(); ++i) {
            if (opts[i] == cur) { idx = int(i); break; }
        }
        idx = (idx + delta + int(opts.size())) % int(opts.size());
        game_settings_.upscaler = opts[size_t(idx)];
    } else if (row_id == "gs_upscale_mode") {
        if (effective_upscaler(game_settings_.upscaler, upscaler_avail_) == 0) return;
        game_settings_.upscale_mode = (game_settings_.upscale_mode + delta + 5) % 5;
    } else if (row_id == "gs_sharpness") {
        if (effective_upscaler(game_settings_.upscaler, upscaler_avail_) == 0) return;
        game_settings_.sharpness = std::clamp(game_settings_.sharpness + delta, 0, 10);
    } else if (row_id == "gs_vsync") {
        game_settings_.vsync = !game_settings_.vsync;
    } else if (row_id == "gs_unlocked_fps") {
        game_settings_.unlocked_fps = !game_settings_.unlocked_fps;
    } else if (row_id == "gs_max_fps") {
        step_max_fps(game_settings_, delta);
    } else if (row_id == "gs_show_fps") {
        const int cur = game_settings_.show_fps ? 1 + std::clamp(game_settings_.fps_counter_size, 0, 2) : 0;
        const int next = (cur + delta + 4) % 4;
        game_settings_.show_fps = next > 0;
        if (next > 0) game_settings_.fps_counter_size = next - 1;
    } else if (row_id == "gs_aa") {
        game_settings_.anti_aliasing = !game_settings_.anti_aliasing;
    } else if (row_id == "gs_tex_filter") {
        game_settings_.texture_filter = (game_settings_.texture_filter + delta + 3) % 3;
    } else if (row_id == "gs_camera_fov") {
        step_camera_fov(game_settings_, delta);
    } else if (row_id == "gs_camera_distance") {
        step_camera_distance(game_settings_, delta);
    } else if (row_id == "gs_photo_mode") {
        game_settings_.photo_mode = !game_settings_.photo_mode;
    } else if (row_id == "gs_control_preset") {
        game_settings_.control_preset = (game_settings_.control_preset + delta + 5) % 5;
    } else if (row_id == "gs_button_icons") {
        game_settings_.button_icons = (game_settings_.button_icons + delta + 4) % 4;
    } else if (row_id == "gs_vibration") {
        game_settings_.vibration = !game_settings_.vibration;
    } else if (row_id == "gs_vibration_strength") {
        if (!game_settings_.vibration) return;
        game_settings_.vibration_strength = (game_settings_.vibration_strength + delta + 4) % 4;
    } else if (row_id == "gs_bg_audio") {
        game_settings_.background_audio = !game_settings_.background_audio;
    } else {
        return;
    }

    if (save_game_setting_patch(paths_.game_dir, serialize_setting_row(row_id, game_settings_))) {
        settings_status_ = "Saved to settings.ini";
        settings_status_is_error_ = false;
    } else {
        settings_status_ = "Failed to save settings.ini";
        settings_status_is_error_ = true;
    }
    dirty_ = true;
}

void LauncherUI::begin_setting_edit(const std::string& row_id) {
    if (screen_ != Screen::GameSettings) return;
    if (row_id != "gs_window_size" && row_id != "gs_max_fps") return;
    focus_id_ = row_id;
    editing_setting_id_ = row_id;
    if (row_id == "gs_window_size") {
        editing_setting_buf_ = format_window_size(game_settings_.window_width, game_settings_.window_height);
        settings_status_ = "Type custom resolution (e.g. 1600x900)";
    } else {
        editing_setting_buf_ = std::to_string(game_settings_.max_fps);
        settings_status_ = "Type custom FPS cap (0 = Auto, max 1000)";
    }
    settings_status_is_error_ = false;
    editing_select_all_ = true;
    editing_caret_visible_ = true;
    editing_started_ms_ = SDL_GetTicks64();
    SDL_StartTextInput();
    dirty_ = true;
}

void LauncherUI::cancel_setting_edit() {
    if (editing_setting_id_.empty()) return;
    editing_setting_id_.clear();
    editing_setting_buf_.clear();
    editing_select_all_ = false;
    settings_status_.clear();
    settings_status_is_error_ = false;
    SDL_StopTextInput();
    dirty_ = true;
}

bool LauncherUI::commit_setting_edit() {
    if (editing_setting_id_.empty()) return true;
    const std::string row_id = editing_setting_id_;
    if (row_id == "gs_window_size") {
        auto parsed = parse_custom_window_size(editing_setting_buf_);
        if (!parsed) {
            settings_status_ = "Invalid resolution - use WxH (e.g. 1600x900)";
            settings_status_is_error_ = true;
            dirty_ = true;
            return false;
        }
        game_settings_.window_width = parsed->first;
        game_settings_.window_height = parsed->second;
    } else if (row_id == "gs_max_fps") {
        auto parsed = parse_custom_max_fps(editing_setting_buf_);
        if (!parsed) {
            settings_status_ = "Invalid FPS - enter 0 to 1000 (0 = Auto)";
            settings_status_is_error_ = true;
            dirty_ = true;
            return false;
        }
        game_settings_.max_fps = *parsed;
    } else {
        cancel_setting_edit();
        return true;
    }

    editing_setting_id_.clear();
    editing_setting_buf_.clear();
    editing_select_all_ = false;
    SDL_StopTextInput();

    if (save_game_setting_patch(paths_.game_dir, serialize_setting_row(row_id, game_settings_))) {
        settings_status_ = "Saved to settings.ini";
        settings_status_is_error_ = false;
    } else {
        settings_status_ = "Failed to save settings.ini";
        settings_status_is_error_ = true;
    }
    dirty_ = true;
    return true;
}

void LauncherUI::append_setting_edit_text(const char* utf8) {
    if (editing_setting_id_.empty() || !utf8) return;
    const bool is_res = (editing_setting_id_ == "gs_window_size");
    const size_t max_len = is_res ? 15u : 10u;
    bool changed = false;
    for (const unsigned char* p = reinterpret_cast<const unsigned char*>(utf8); *p != 0; ++p) {
        const char ch = static_cast<char>(*p);
        bool allowed = false;
        if (is_res) {
            allowed = (ch >= '0' && ch <= '9') || ch == 'x' || ch == 'X' ||
                      ch == '*' || ch == ',' || ch == ':' || ch == ' ';
        } else {
            allowed = (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'z') ||
                      (ch >= 'A' && ch <= 'Z') || ch == ' ';
        }
        if (!allowed) continue;
        if (editing_select_all_) {
            editing_setting_buf_.clear();
            editing_select_all_ = false;
            changed = true;
        }
        if (editing_setting_buf_.size() < max_len) {
            editing_setting_buf_.push_back(ch);
            changed = true;
        }
    }
    if (changed) {
        editing_started_ms_ = SDL_GetTicks64();
        editing_caret_visible_ = true;
        if (settings_status_is_error_) {
            settings_status_is_error_ = false;
            settings_status_ = is_res ? "Type custom resolution (e.g. 1600x900)"
                                      : "Type custom FPS cap (0 = Auto, max 1000)";
        }
        dirty_ = true;
    }
}

void LauncherUI::on_reset_game_settings() {
    game_settings_ = GameSettings{};
    if (save_game_settings(paths_.game_dir, game_settings_)) {
        settings_status_ = "Reset to defaults (controls preserved)";
        settings_status_is_error_ = false;
    } else {
        settings_status_ = "Failed to save settings.ini";
        settings_status_is_error_ = true;
    }
    dirty_ = true;
}

void LauncherUI::cycle_runner(int delta) {
    if (runners_.size() <= 1) return;
    runner_idx_ = (runner_idx_ + delta + int(runners_.size())) % int(runners_.size());
    if (const auto* r = selected_runner()) {
        prefs_.native_migration_prompted = true;
        prefs_.preferred_runtime = (r->kind == "native") ? "native" : r->compat_tool_id;
        save_launcher_prefs(paths_.config_dir, prefs_);
    }
    dirty_ = true;
}

void LauncherUI::cycle_steam_mode(int delta) {
    auto modes = available_steam_modes();
    if (modes.size() <= 1) return;
    int idx = 0;
    for (size_t i = 0; i < modes.size(); ++i) {
        if (modes[i] == steam_mode_) { idx = int(i); break; }
    }
    idx = (idx + delta + int(modes.size())) % int(modes.size());
    steam_mode_ = modes[size_t(idx)];
    dirty_ = true;
}

void LauncherUI::cycle_steam_user(int delta) {
    if (steam_user_entries_.size() <= 1) return;
    steam_user_idx_ = (steam_user_idx_ + delta + int(steam_user_entries_.size())) % int(steam_user_entries_.size());
    auto modes = available_steam_modes();
    if (std::find(modes.begin(), modes.end(), steam_mode_) == modes.end() && !modes.empty()) {
        steam_mode_ = modes.front();
    }
    dirty_ = true;
}

float LauncherUI::draw_header(CanvasView dst, const LayoutMetrics& L) {
    const float s = L.s;
    const float left_pad = L.frame_x + 36.0f * s;
    const float right_pad = L.frame_r - 36.0f * s;
    const float crest_size = 54.0f * s;
    const float header_cy = 56.0f * s;

    ensure_crest_loaded();
    float title_x = left_pad;
    if (!crest_img_.empty()) {
        draw_medallion_icon(dst, crest_img_.view(), left_pad, header_cy - crest_size * 0.5f, crest_size, 1.0f);
        title_x = left_pad + crest_size + 18.0f * s;
    }

    draw_gow_text(dst, fonts_, title_x, header_cy + 1.0f * s, kAppTitle, 32.0f * s, kPaletteTitle,
                  TextAlign::Left, true, true, 0.06f, 1.0f, 1.0f, false);

    float rule_y = 100.0f * s;
    draw_diamond_rule(dst, left_pad - 6.0f * s, right_pad + 6.0f * s, rule_y, true, false, 0.92f);
    return rule_y;
}

void LauncherUI::paint_main_menu(CanvasView dst, const LayoutMetrics& L) {
    const float s = L.s;
    const float cursor_x = L.frame_x + 44.0f * s;
    const float menu_x = L.frame_x + 94.0f * s;
    const float aura_right = std::min(L.frame_r - 32.0f * s, L.frame_x + 540.0f * s);
    draw_header(dst, L);

    const bool running_game = game_is_running();
    bool launch_ok = can_launch() && !running_game;
    bool bins_ok = binaries_ready();
    bool disc_ok = disc_ready();
    bool run_ok = runner_ready();

    struct Item {
        std::string id;
        std::string label;
        std::string subtitle;
        float cy;
        float px;
        bool enabled;
        const Image* icon;
        std::function<void()> cb;
    };
    ensure_game_icons_loaded();
    auto activate_game = [this, launch_ok, bins_ok, disc_ok, run_ok, running_game](const std::string& target) {
        if (running_game) return;
        if (launch_ok) on_launch(target);
        else if (bins_ok && !disc_ok) set_screen(Screen::Onboarding);
        else if (bins_ok && !run_ok && requires_compat_layer()) set_screen(Screen::OnboardingProton);
    };

    const Image* g1_icon = gow1_icon_img_.empty() ? nullptr : &gow1_icon_img_;
    const Image* g2_icon = gow2_icon_img_.empty() ? nullptr : &gow2_icon_img_;
    const bool show_gamesel = can_launch_gamesel();
    const std::string gamesel_sub = using_native_linux()
                                        ? "Bonus Content & Credits (via Proton)"
                                        : "Bonus Content & Credits";
    std::vector<Item> items = {
        {"play_gow1", "God of War", "", 162.0f * s, 27.0f * s, launch_ok, g1_icon, [activate_game]() { activate_game("gow1"); }},
        {"play_gow2", "God of War II", "", 218.0f * s, 27.0f * s, launch_ok, g2_icon, [activate_game]() { activate_game("gow2"); }},
    };
    if (show_gamesel) {
        items.push_back({"play_gamesel", "Collection Menu", gamesel_sub, 276.0f * s, 22.5f * s, launch_ok, nullptr, [activate_game]() { activate_game("gamesel"); }});
    }
    const float options_y = show_gamesel ? (348.0f * s) : (290.0f * s);
    items.push_back({"open_options", "Options", "", options_y, 22.5f * s, !running_game, nullptr, [this, running_game]() { if (!running_game) set_screen(Screen::Options); }});
    if (!available_update_version_.empty()) {
        items.push_back({"update_now", "Update to v" + available_update_version_, "", options_y + 50.0f * s, 19.5f * s,
                         !running_game, nullptr, [this, running_game]() { if (!running_game) on_install_update(); }});
    }

    const float icon_sz = 34.0f * s;
    for (const auto& it : items) {
        bool is_focused = (focus_id_ == it.id);
        bool is_hovered = (hover_hit_id_ == it.id);
        const TextPalette& pal = !it.enabled ? kPaletteDisabled
                               : (is_focused || is_hovered) ? kPaletteSelected
                                                            : kPaletteGold;
        float alpha = it.enabled ? 1.0f : 0.72f;

        if (is_focused) {
            draw_active_row_aura(dst, cursor_x - 6.0f * s, aura_right, it.cy, it.px * 0.92f);
            draw_omega_cursor(dst, cursor_x, it.cy + 1.5f * s, 22.0f * s, it.enabled ? 1.0f : 0.55f);
        }

        float text_x = menu_x;
        if (it.icon) {
            draw_medallion_icon(dst, it.icon->view(), menu_x, it.cy - icon_sz * 0.5f, icon_sz,
                                it.enabled ? 1.0f : 0.62f);
            text_x = menu_x + icon_sz + 14.0f * s;
        }

        RectF r = draw_gow_text(dst, fonts_, text_x, it.cy, it.label, it.px, pal,
                                TextAlign::Left, true, true, 0.05f, alpha,
                                (is_focused && it.enabled) ? 1.25f : (it.enabled ? 0.55f : 0.0f), false);

        float extra_h = 0.0f;
        if (!it.subtitle.empty()) {
            const float sub_y = it.cy + 20.5f * s;
            const float sub_alpha = !it.enabled ? 0.50f : ((is_focused || is_hovered) ? 0.92f : 0.72f);
            RectF sr = draw_gow_text(dst, fonts_, text_x + 1.0f * s, sub_y, it.subtitle, 12.5f * s,
                                     (is_focused || is_hovered) && it.enabled ? kPaletteOptionValue : kPaletteMuted,
                                     TextAlign::Left, false, false, 0.02f, sub_alpha, 0.0f, true);
            r.w = std::max(r.w, (sr.x + sr.w) - r.x);
            extra_h = 16.0f * s;
        }

        hitboxes_.push_back(HitBox{
            it.id, it.id,
            cursor_x - 8.0f * s, it.cy - it.px * 0.85f,
            std::max(260.0f * s, (r.x + r.w) - (cursor_x - 8.0f * s) + 28.0f * s), it.px * 1.70f + extra_h,
            it.enabled || (!running_game && bins_ok && (!disc_ok || !run_ok)),
            it.cb,
        });
    }

    // Polished animated launch / running status panel or status whisper zone
    float whisper_y = available_update_version_.empty() ? (426.0f * s) : (448.0f * s);
    const float bar_right = std::min(L.frame_r - 48.0f * s, menu_x + 420.0f * s);
    const float max_whisper_w = std::max(240.0f * s, L.frame_r - menu_x - 36.0f * s);
    if (running_game) {
        const uint64_t elapsed_ms = SDL_GetTicks64() - active_game_started_ms_;
        const bool is_running_steady = elapsed_ms >= 6000u;
        const float phase = float(elapsed_ms % (is_running_steady ? 2600u : 1500u)) /
                            float(is_running_steady ? 2600u : 1500u);

        std::string label;
        if (is_running_steady) {
            label = active_game_title_ + " — Running";
        } else if (active_game_is_native_) {
            label = "Launching " + active_game_title_ + " (Native Linux)";
        } else if (active_game_is_umu_) {
            label = "Preparing GE-Proton for " + active_game_title_;
        } else {
            label = "Launching " + active_game_title_;
        }

        draw_gow_text(dst, fonts_, menu_x, whisper_y, label, 16.5f * s,
                      is_running_steady ? kPaletteGold : kPaletteSelected,
                      TextAlign::Left, true, true, 0.05f, 1.0f, 0.85f, false);
        draw_launch_progress_bar(dst, menu_x, bar_right, whisper_y + 18.0f * s,
                                 std::max(6.0f, 7.0f * s), phase, is_running_steady);
        if (!is_running_steady && active_game_is_umu_) {
            draw_gow_text(dst, fonts_, menu_x, whisper_y + 40.0f * s,
                          "First launch downloads runtime automatically.",
                          12.5f * s, kPaletteMuted, TextAlign::Left, false, false, 0.02f, 0.88f, 0.0f, true);
        }
    } else if (!bins_ok) {
        draw_diamond_rule(dst, menu_x - 6.0f * s, bar_right, 396.0f * s, false, true, 0.65f);
#ifdef _WIN32
        const char* missing_msg = "Place this launcher in your GOWC-PC folder next to gow1.exe and gow2.exe.";
#else
        const char* missing_msg = "Game executables not installed in game folder.";
#endif
        draw_gow_text(dst, fonts_, menu_x, 420.0f * s, missing_msg,
                      14.0f * s, kPaletteWarn, TextAlign::Left, false, false, 0.02f, 1.0f, 0.0f, true);
    } else if (!status_whisper_.empty()) {
        std::string msg = ellipsize_to_width(fonts_, status_whisper_, 14.0f * s, max_whisper_w, false, false, 0.02f, true);
        draw_gow_text(dst, fonts_, menu_x, whisper_y, msg, 14.0f * s,
                      status_is_error_ ? kPaletteError : kPaletteSelected,
                      TextAlign::Left, false, false, 0.02f, 1.0f, 0.4f, true);
    } else if (!disc_warning_.empty()) {
        std::string msg = ellipsize_to_width(fonts_, disc_warning_, 13.5f * s, max_whisper_w, false, false, 0.02f, true);
        draw_gow_text(dst, fonts_, menu_x, whisper_y, msg, 13.5f * s,
                      disc_warning_is_error_ ? kPaletteError : kPaletteWarn,
                      TextAlign::Left, false, false, 0.02f, 1.0f, 0.0f, true);
    } else if (!disc_ok) {
        draw_gow_text(dst, fonts_, menu_x, whisper_y, "Select your PS3 game copy to play.",
                      14.0f * s, kPaletteMuted, TextAlign::Left, false, false, 0.02f, 1.0f, 0.0f, true);
    } else if (!run_ok && requires_compat_layer()) {
        draw_gow_text(dst, fonts_, menu_x, whisper_y, "Install Proton via ProtonPlus in Options to play.",
                      14.0f * s, kPaletteWarn, TextAlign::Left, false, false, 0.02f, 1.0f, 0.0f, true);
    }
}

void LauncherUI::paint_onboarding(CanvasView dst, const LayoutMetrics& L) {
    const float s = L.s;
    draw_content_scrim(dst, 0.44f);
    draw_header(dst, L);

    const float cursor_x = L.frame_x + 44.0f * s;
    const float content_x = L.frame_x + 94.0f * s;
    const float right_edge = L.frame_r - 36.0f * s;
    const float max_body_w = std::min(680.0f * s, right_edge - content_x - 8.0f * s);
    bool has_saved = configured_disc_.has_value();

    std::string heading = !has_saved ? "Game Copy Required"
                        : !disc_exists_ ? "Game Copy Not Found"
                                        : "Game Copy Invalid";
    draw_gow_text(dst, fonts_, content_x, 148.0f * s, heading, 22.5f * s, kPaletteGold,
                  TextAlign::Left, true, true, 0.07f, 1.0f, 0.95f, false);

    float body_y = 178.0f * s;
    Rgba parchment{0.91f, 0.86f, 0.77f, 0.94f};
    Rgba crimson_amber{0.96f, 0.56f, 0.42f, 0.96f};
    Rgba path_ivory{0.86f, 0.79f, 0.66f, 0.94f};
    float cursor_y = body_y;

    if (!has_saved) {
        std::string explanation =
            "God of War Collection plays from your own PS3 disc copy (US disc, BCUS98229). "
            "Select the dumped folder containing PS3_GAME, or a decrypted .iso image. "
            "Your files are only read and never modified.";
        cursor_y += draw_wrapped_text(dst, fonts_, content_x, body_y, max_body_w, explanation, 15.5f * s, parchment);
    } else {
        std::string lead = !disc_exists_
                               ? "Your previously selected PS3 game copy could not be found:"
                               : "Your previously selected PS3 game copy could not be verified:";
        cursor_y += draw_wrapped_text(dst, fonts_, content_x, cursor_y, max_body_w, lead, 15.0f * s, parchment) + 8.0f * s;
        std::string sp = ellipsize_to_width(fonts_, shorten_home_path(*configured_disc_), 14.0f * s, max_body_w, false, false, 0.01f, true);
        cursor_y += draw_wrapped_text(dst, fonts_, content_x, cursor_y, max_body_w, sp, 14.0f * s, path_ivory, true) + 7.0f * s;
        std::string prob = (disc_validation_ && !disc_validation_->problem.empty())
                               ? disc_validation_->problem
                               : "The configured path is no longer available. Select a valid game copy below.";
        cursor_y += draw_wrapped_text(dst, fonts_, content_x, cursor_y, max_body_w, prob, 14.5f * s, crimson_amber);
    }

    float sep_y = std::min(std::max(cursor_y + 22.0f * s, 272.0f * s), float(L.h) - 246.0f * s);
    draw_diamond_rule(dst, content_x - 10.0f * s, std::min(right_edge, content_x + 640.0f * s),
                      sep_y, false, true, 0.52f);

    struct ActionItem {
        std::string id, label, caption;
        float px;
        std::function<void()> cb;
    };
    std::string opt_cap = has_native_binaries_
                              ? "Runtime, Steam shortcuts & game folder"
                              : (requires_compat_layer() ? "Proton, Steam shortcuts & game folder" : "Game folder & settings");
    std::vector<ActionItem> actions = {
        {"onb_choose_folder", "Choose Game Folder", "Folder containing PS3_GAME", 22.0f * s, [this]() { on_choose_folder(); }},
        {"onb_choose_iso", "Choose Disc Image (.iso)", "Decrypted PS3 .iso file", 22.0f * s, [this]() { on_choose_iso(); }},
        {"onb_options", "Options", opt_cap, 19.5f * s, [this]() { set_screen(Screen::Options); }},
    };

    float max_lw = 0.0f;
    for (const auto& a : actions) {
        max_lw = std::max(max_lw, measure_gow_text(fonts_, a.label, a.px, true, true, 0.05f, false).first);
    }
    float cap_x = content_x + max_lw + 26.0f * s;
    float max_cap_w = std::max(0.0f, right_edge - cap_x);
    float cur_y = sep_y + 42.0f * s;

    for (size_t i = 0; i < actions.size(); ++i) {
        if (i == actions.size() - 1) cur_y += 10.0f * s;
        const auto& a = actions[i];
        bool is_f = (focus_id_ == a.id);
        bool is_h = (hover_hit_id_ == a.id);
        bool act = is_f || is_h;
        if (is_f) {
            draw_active_row_aura(dst, cursor_x - 6.0f * s, std::min(right_edge + 6.0f * s, content_x + 640.0f * s), cur_y, a.px * 0.94f);
            draw_omega_cursor(dst, cursor_x, cur_y + 1.5f * s, 21.0f * s, 1.0f);
        }
        draw_gow_text(dst, fonts_, content_x, cur_y, a.label, a.px,
                      act ? kPaletteSelected : kPaletteGold, TextAlign::Left, true, true, 0.05f,
                      1.0f, is_f ? 1.22f : (is_h ? 0.95f : 0.45f), false);
        if (max_cap_w >= 130.0f * s) {
            std::string cd = ellipsize_to_width(fonts_, a.caption, 13.5f * s, max_cap_w, false, false, 0.015f, true);
            draw_gow_text(dst, fonts_, cap_x, cur_y + 1.0f * s, cd, 13.5f * s, kPaletteMuted,
                          TextAlign::Left, false, false, 0.015f, act ? 0.92f : 0.72f, 0.0f, true);
        }
        hitboxes_.push_back(HitBox{
            a.id, a.id, cursor_x - 8.0f * s, cur_y - a.px * 0.88f,
            std::max(280.0f * s, right_edge - (cursor_x - 8.0f * s)), a.px * 1.76f, true, a.cb,
        });
        cur_y += (a.px >= 21.0f * s) ? 54.0f * s : 48.0f * s;
    }
}

void LauncherUI::paint_onboarding_proton(CanvasView dst, const LayoutMetrics& L) {
    const float s = L.s;
    draw_content_scrim(dst, 0.44f);
    draw_header(dst, L);

    const float cursor_x = L.frame_x + 44.0f * s;
    const float content_x = L.frame_x + 94.0f * s;
    const float right_edge = L.frame_r - 36.0f * s;
    const float max_body_w = std::min(680.0f * s, right_edge - content_x - 8.0f * s);

    draw_gow_text(dst, fonts_, content_x, 148.0f * s, "Proton Required", 22.5f * s, kPaletteGold,
                  TextAlign::Left, true, true, 0.07f, 1.0f, 0.95f, false);
    float cy = 178.0f * s + draw_wrapped_text(
        dst, fonts_, content_x, 178.0f * s, max_body_w,
        "Proton is needed to run God of War Collection on Linux. "
        "Install Proton-GE or Proton-CachyOS using ProtonPlus, then refresh.",
        15.5f * s, {0.91f, 0.86f, 0.77f, 0.94f});

    float sep_y = std::min(std::max(cy + 22.0f * s, 272.0f * s), float(L.h) - 246.0f * s);
    draw_diamond_rule(dst, content_x - 10.0f * s, std::min(right_edge, content_x + 640.0f * s), sep_y, false, true, 0.52f);

    struct ActionItem { std::string id, label, caption; float px; std::function<void()> cb; };
    std::vector<ActionItem> actions = {
        {"onb_open_protonplus", "Open ProtonPlus", protonplus_.installed ? "Launch ProtonPlus" : "Get ProtonPlus on Flathub", 22.0f * s, [this]() { on_open_protonplus(); }},
        {"onb_refresh_proton", "Refresh Proton", "Rescan installed Proton builds", 22.0f * s, [this]() { on_refresh_runners(); }},
        {"onb_continue_main", "Continue to Main Menu", "Configure Proton later in Options", 19.5f * s, [this]() { set_screen(Screen::Main); }},
    };

    float cur_y = sep_y + 42.0f * s;
    for (size_t i = 0; i < actions.size(); ++i) {
        if (i == actions.size() - 1) cur_y += 10.0f * s;
        const auto& a = actions[i];
        bool is_f = (focus_id_ == a.id);
        bool is_h = (hover_hit_id_ == a.id);
        if (is_f) {
            draw_active_row_aura(dst, cursor_x - 6.0f * s, right_edge, cur_y, a.px * 0.94f);
            draw_omega_cursor(dst, cursor_x, cur_y + 1.5f * s, 21.0f * s, 1.0f);
        }
        draw_gow_text(dst, fonts_, content_x, cur_y, a.label, a.px,
                      (is_f || is_h) ? kPaletteSelected : kPaletteGold, TextAlign::Left, true, true, 0.05f, 1.0f,
                      is_f ? 1.2f : 0.45f, false);
        hitboxes_.push_back(HitBox{a.id, a.id, cursor_x - 8.0f * s, cur_y - a.px * 0.88f, right_edge - cursor_x, a.px * 1.76f, true, a.cb});
        cur_y += 52.0f * s;
    }
}

void LauncherUI::paint_native_migration(CanvasView dst, const LayoutMetrics& L) {
    const float s = L.s;
    draw_content_scrim(dst, 0.46f);
    draw_header(dst, L);

    const float cursor_x = L.frame_x + 44.0f * s;
    const float content_x = L.frame_x + 94.0f * s;
    const float right_edge = L.frame_r - 36.0f * s;
    const float max_body_w = std::min(700.0f * s, right_edge - content_x - 8.0f * s);

    draw_gow_text(dst, fonts_, content_x, 148.0f * s, "Linux Native Version Available", 22.5f * s, kPaletteGold,
                  TextAlign::Left, true, true, 0.07f, 1.0f, 0.95f, false);

    const Rgba parchment{0.91f, 0.86f, 0.77f, 0.95f};
    const Rgba subtle_gold{0.84f, 0.76f, 0.60f, 0.88f};
    float cy = 180.0f * s;
    cy += draw_wrapped_text(
        dst, fonts_, content_x, cy, max_body_w,
        "It seems you are on the Proton version. Introduced in version 0.1.6, would you like to switch "
        "to the Linux native version? This can improve performance anywhere from 18-85% depending on the device.",
        15.5f * s, parchment) + 12.0f * s;
    cy += draw_wrapped_text(
        dst, fonts_, content_x, cy, max_body_w,
        "Your saves, settings, and game copy are preserved, and you can switch back anytime in Options.",
        14.0f * s, subtle_gold);

    float sep_y = std::min(std::max(cy + 24.0f * s, 296.0f * s), float(L.h) - 220.0f * s);
    draw_diamond_rule(dst, content_x - 10.0f * s, std::min(right_edge, content_x + 660.0f * s), sep_y, false, true, 0.56f);

    struct ActionItem {
        std::string id, label, caption;
        float px;
        std::function<void()> cb;
    };
    std::vector<ActionItem> actions = {
        {"mig_switch_native", "Yes, Switch to Linux Native", "Native Linux (Recommended, 18-85% faster)", 21.5f * s, [this]() { on_choose_native_migration(true); }},
        {"mig_stay_proton",   "No, Stay on Proton",          "Keep using Proton (switch anytime in Options)",  20.5f * s, [this]() { on_choose_native_migration(false); }},
    };

    float max_lw = 0.0f;
    for (const auto& a : actions) {
        max_lw = std::max(max_lw, measure_gow_text(fonts_, a.label, a.px, true, true, 0.05f, false).first);
    }
    float cap_x = content_x + max_lw + 24.0f * s;
    float max_cap_w = std::max(0.0f, right_edge - cap_x);
    float cur_y = sep_y + 46.0f * s;

    for (const auto& a : actions) {
        bool is_f = (focus_id_ == a.id);
        bool is_h = (hover_hit_id_ == a.id);
        bool act = is_f || is_h;
        if (is_f) {
            draw_active_row_aura(dst, cursor_x - 6.0f * s, std::min(right_edge + 6.0f * s, content_x + 680.0f * s), cur_y, a.px * 0.94f);
            draw_omega_cursor(dst, cursor_x, cur_y + 1.5f * s, 21.0f * s, 1.0f);
        }
        draw_gow_text(dst, fonts_, content_x, cur_y, a.label, a.px,
                      act ? kPaletteSelected : kPaletteGold, TextAlign::Left, true, true, 0.05f,
                      1.0f, is_f ? 1.22f : (is_h ? 0.95f : 0.45f), false);
        if (max_cap_w >= 130.0f * s) {
            std::string cd = ellipsize_to_width(fonts_, a.caption, 13.0f * s, max_cap_w, false, false, 0.015f, true);
            draw_gow_text(dst, fonts_, cap_x, cur_y + 1.0f * s, cd, 13.0f * s, kPaletteMuted,
                          TextAlign::Left, false, false, 0.015f, act ? 0.92f : 0.72f, 0.0f, true);
        }
        hitboxes_.push_back(HitBox{
            a.id, a.id, cursor_x - 8.0f * s, cur_y - a.px * 0.88f,
            std::max(280.0f * s, right_edge - (cursor_x - 8.0f * s)), a.px * 1.76f, true, a.cb,
        });
        cur_y += 58.0f * s;
    }
}

void LauncherUI::paint_options(CanvasView dst, const LayoutMetrics& L) {
    const float s = L.s;
    draw_content_scrim(dst, 0.42f);

    const float left_pad = L.frame_x + 30.0f * s;
    const float right_pad = L.frame_r - 30.0f * s;
    const float cursor_x = L.frame_x + 30.0f * s;
    const float label_x = L.frame_x + 76.0f * s;
    const float val_x = L.frame_x + 280.0f * s;
    const float action_right_x = L.frame_r - 38.0f * s;

    const float cycle_left_x = val_x + 8.0f * s;
    const float cycle_right_x = std::max(
        cycle_left_x + 180.0f * s,
        action_right_x - (requires_compat_layer() ? 242.0f : 186.0f) * s);
    const float cycle_max_w = std::max(120.0f * s, cycle_right_x - cycle_left_x - 32.0f * s);
    const float center_x = (L.frame_x + L.frame_r) * 0.5f;

    draw_gow_text(dst, fonts_, center_x, 48.0f * s, "Options", 32.0f * s, kPaletteTitle,
                  TextAlign::Center, true, true, 0.08f, 1.0f, 1.0f, false);
    draw_diamond_rule(dst, left_pad, right_pad, 84.0f * s, true, false, 0.92f);

    auto draw_row_hdr = [&](const std::string& row_id, const std::string& label, float cur_y) -> bool {
        bool active = (focus_id_ == row_id);
        if (active) {
            draw_active_row_aura(dst, cursor_x - 8.0f * s, action_right_x + 10.0f * s, cur_y, 21.0f * s);
            draw_omega_cursor(dst, cursor_x, cur_y, 20.0f * s, 1.0f);
        }
        draw_gow_text(dst, fonts_, label_x, cur_y, label, 17.5f * s,
                      active ? kPaletteSelected : kPaletteOptionLabel,
                      TextAlign::Left, true, true, 0.05f, 1.0f, active ? 1.0f : 0.0f, false);
        return active;
    };

    auto draw_cycler = [&](const std::string& row_id, const std::string& prev_id, const std::string& next_id,
                           const std::string& value, const TextPalette& pal, float cur_y,
                           bool is_active, bool can_cycle, std::function<void(int)> on_cycle) {
        float cx = (cycle_left_x + cycle_right_x) * 0.5f;
        std::string disp = ellipsize_to_width(fonts_, value, 15.0f * s, cycle_max_w, false, false, 0.02f, false);
        draw_option_arrow(dst, cycle_left_x, cur_y, true, 12.0f * s, is_active, hover_hit_id_ == prev_id, can_cycle);
        draw_option_arrow(dst, cycle_right_x, cur_y, false, 12.0f * s, is_active, hover_hit_id_ == next_id, can_cycle);
        draw_gow_text(dst, fonts_, cx, cur_y, disp, 15.0f * s, pal,
                      TextAlign::Center, false, false, 0.02f, 1.0f, is_active ? 0.65f : 0.0f, false);
        hitboxes_.push_back(HitBox{prev_id, row_id, cycle_left_x - 16.0f * s, cur_y - 18.0f * s, 32.0f * s, 36.0f * s, can_cycle, [on_cycle]() { on_cycle(-1); }});
        hitboxes_.push_back(HitBox{next_id, row_id, cycle_right_x - 16.0f * s, cur_y - 18.0f * s, 32.0f * s, 36.0f * s, can_cycle, [on_cycle]() { on_cycle(1); }});
    };

    float cur_y = 118.0f * s;
    const int opt_row_count = static_cast<int>(focusable_rows().size()) - 1;  // exclude opt_back
    const float base_step = (opt_row_count >= 6 ? 46.0f : 52.0f) * s;

    // Row 1: Game Copy
    {
        bool active = draw_row_hdr("opt_game_copy", "Game Copy:", cur_y);
        RectF ir = draw_engraved_action(dst, fonts_, action_right_x, cur_y, "ISO", 13.0f * s,
                                        hover_hit_id_ == "opt_iso" || (active && disc_sub_focus_ == 1),
                                        !configured_disc_.has_value(), true, TextAlign::Right, ActionIcon::Disc);
        RectF fr = draw_engraved_action(dst, fonts_, ir.x - 14.0f * s, cur_y, "Folder", 13.0f * s,
                                        hover_hit_id_ == "opt_folder" || (active && disc_sub_focus_ == 0),
                                        !configured_disc_.has_value(), true, TextAlign::Right, ActionIcon::Folder);

        float max_dw = std::max(120.0f * s, fr.x - val_x - 18.0f * s);
        std::string disc_disp = configured_disc_
                                    ? ellipsize_to_width(fonts_, configured_disc_->filename().string(), 15.0f * s, max_dw, false, false, 0.02f, true)
                                    : "Not Selected";
        const TextPalette& dpal = configured_disc_ ? (active ? kPaletteSelected : kPaletteOptionValue)
                                                   : (active ? kPaletteWarn : kPaletteMuted);
        draw_gow_text(dst, fonts_, val_x, cur_y, disc_disp, 15.0f * s, dpal,
                      TextAlign::Left, false, false, 0.02f, 1.0f, active ? 0.6f : 0.0f, true);
        hitboxes_.push_back(HitBox{"opt_folder", "opt_game_copy", fr.x, fr.y, fr.w, fr.h, true, [this]() { on_choose_folder(); }});
        hitboxes_.push_back(HitBox{"opt_iso", "opt_game_copy", ir.x, ir.y, ir.w, ir.h, true, [this]() { on_choose_iso(); }});
        if (!disc_warning_.empty()) {
            std::string wdisp = ellipsize_to_width(fonts_, disc_warning_, 12.0f * s,
                                                   std::max(160.0f * s, action_right_x - val_x), false, false, 0.01f, true);
            draw_gow_text(dst, fonts_, val_x, cur_y + 24.0f * s, wdisp, 12.0f * s,
                          disc_warning_is_error_ ? kPaletteError : kPaletteWarn, TextAlign::Left, false, false, 0.01f, 1.0f, 0.0f, true);
            cur_y += 22.0f * s;
        }
        cur_y += base_step;
    }

    // Row 2: Runtime / Proton (hidden on Windows)
    if (requires_compat_layer()) {
        bool active = draw_row_hdr("opt_proton", has_native_binaries_ ? "Runtime:" : "Proton:", cur_y);
        bool has_rec = std::any_of(runners_.begin(), runners_.end(), [](const auto& r) { return r.recommended; });
        RectF pr = draw_engraved_action(dst, fonts_, action_right_x, cur_y, "ProtonPlus", 13.0f * s,
                                        hover_hit_id_ == "opt_protonplus", !has_rec, true, TextAlign::Right, ActionIcon::Launch);
        RectF rr = draw_engraved_action(dst, fonts_, pr.x - 14.0f * s, cur_y, "Refresh", 13.0f * s,
                                        hover_hit_id_ == "opt_refresh_proton", false, true, TextAlign::Right, ActionIcon::Refresh);
        draw_cycler("opt_proton", "proton_prev", "proton_next", runner_display_label(),
                    runners_.empty() ? kPaletteWarn : (active ? kPaletteSelected : kPaletteOptionValue),
                    cur_y, active, runners_.size() > 1, [this](int d) { cycle_runner(d); });
        hitboxes_.push_back(HitBox{"opt_protonplus", "opt_proton", pr.x, pr.y, pr.w, pr.h, true, [this]() { on_open_protonplus(); }});
        hitboxes_.push_back(HitBox{"opt_refresh_proton", "opt_proton", rr.x, rr.y, rr.w, rr.h, true, [this]() { on_refresh_runners(); }});
        cur_y += base_step;
    }

    // Row 3: Steam Shortcut
    if (supports_steam_shortcuts()) {
        bool active = draw_row_hdr("opt_steam_mode", "Steam Shortcut:", cur_y);
        const bool gaming_mode = is_steam_gaming_mode();
        bool can_add = !steam_user_entries_.empty() && !gaming_mode;
        RectF sr = draw_engraved_action(dst, fonts_, action_right_x, cur_y, "Add to Steam", 13.0f * s,
                                        hover_hit_id_ == "opt_add_steam", can_add, can_add, TextAlign::Right,
                                        ActionIcon::Steam);
        draw_cycler("opt_steam_mode", "steam_mode_prev", "steam_mode_next",
                    steam_mode_label(steam_mode_),
                    active ? kPaletteSelected : kPaletteOptionValue, cur_y, active,
                    available_steam_modes().size() > 1, [this](int d) { cycle_steam_mode(d); });
        hitboxes_.push_back(HitBox{"opt_add_steam", "opt_steam_mode", sr.x, sr.y, sr.w, sr.h, can_add, [this]() { on_add_to_steam(); }});
        if (gaming_mode && steam_status_.empty()) {
            const char* gm_msg = is_gamescope_session()
                                     ? "Add Steam shortcuts from Desktop Mode."
                                     : "Close Steam before adding Steam shortcuts.";
            draw_gow_text(dst, fonts_, val_x, cur_y + 24.0f * s, gm_msg, 12.0f * s,
                          kPaletteMuted, TextAlign::Left, false, false, 0.01f, 1.0f, 0.0f, true);
            cur_y += 22.0f * s;
        } else if (!steam_status_.empty()) {
            std::string sdisp = ellipsize_to_width(fonts_, steam_status_, 12.0f * s,
                                                   std::max(160.0f * s, action_right_x - val_x), false, false, 0.01f, true);
            draw_gow_text(dst, fonts_, val_x, cur_y + 24.0f * s, sdisp, 12.0f * s,
                          steam_status_is_error_ ? kPaletteError : kPaletteGold, TextAlign::Left, false, false, 0.01f, 1.0f, 0.0f, true);
            cur_y += 22.0f * s;
        }
        cur_y += base_step;

        if (steam_user_entries_.size() > 1) {
            bool acct_active = draw_row_hdr("opt_steam_account", "Steam Account:", cur_y);
            auto [ii, ui] = steam_user_entries_[size_t(steam_user_idx_)];
            std::string ulabel = steam_installs_[ii].users[ui].persona_name;
            draw_cycler("opt_steam_account", "steam_acct_prev", "steam_acct_next", ulabel,
                        acct_active ? kPaletteSelected : kPaletteOptionValue, cur_y, acct_active,
                        true, [this](int d) { cycle_steam_user(d); });
            cur_y += base_step;
        }
    }

    // Row 4: Game Folder
    {
        bool active = draw_row_hdr("opt_game_folder", "Game Folder:", cur_y);
        RectF orr = draw_engraved_action(dst, fonts_, action_right_x, cur_y, "Open", 13.0f * s,
                                         hover_hit_id_ == "opt_open_folder" || active, false, true, TextAlign::Right,
                                         ActionIcon::Launch);
        std::string fdisp = ellipsize_to_width(fonts_, shorten_home_path(paths_.game_dir), 14.0f * s,
                                               std::max(120.0f * s, orr.x - val_x - 18.0f * s), false, false, 0.01f, true);
        draw_gow_text(dst, fonts_, val_x, cur_y, fdisp, 14.0f * s,
                      active ? kPaletteSelected : kPaletteMuted, TextAlign::Left, false, false, 0.01f, 1.0f, 0.0f, true);
        hitboxes_.push_back(HitBox{"opt_open_folder", "opt_game_folder", orr.x, orr.y, orr.w, orr.h, true, [this]() { on_open_game_folder(); }});
        cur_y += base_step;
    }

    // Row 5: Game Settings (settings.ini)
    {
        bool active = draw_row_hdr("opt_game_settings", "Game Settings:", cur_y);
        RectF gr = draw_engraved_action(dst, fonts_, action_right_x, cur_y, "Configure", 13.0f * s,
                                        hover_hit_id_ == "opt_configure_settings" || active, active, true, TextAlign::Right,
                                        ActionIcon::Settings);
        std::string sdisp = ellipsize_to_width(fonts_, summarize_game_settings(game_settings_, upscaler_avail_), 14.0f * s,
                                               std::max(120.0f * s, gr.x - val_x - 18.0f * s), false, false, 0.01f, true);
        draw_gow_text(dst, fonts_, val_x, cur_y, sdisp, 14.0f * s,
                      active ? kPaletteSelected : kPaletteOptionValue, TextAlign::Left, false, false, 0.01f, 1.0f,
                      active ? 0.5f : 0.0f, true);
        hitboxes_.push_back(HitBox{"opt_configure_settings", "opt_game_settings",
                                   cursor_x - 8.0f * s, cur_y - 20.0f * s,
                                   (action_right_x + 10.0f * s) - (cursor_x - 8.0f * s), 40.0f * s, true,
                                   [this]() { on_open_game_settings(); }});
        cur_y += base_step;
    }

    // Row 6: Controls (Bind.* + ControlsKey in settings.ini)
    {
        bool active = draw_row_hdr("opt_controls", "Controls:", cur_y);
        RectF cr = draw_engraved_action(dst, fonts_, action_right_x, cur_y, "Configure", 13.0f * s,
                                        hover_hit_id_ == "opt_configure_controls" || active, active, true, TextAlign::Right, ActionIcon::Settings);
        std::string csummary = "In-Game Menu: " + vk_display_name(controls_.menu_key);
        std::string cdisp = ellipsize_to_width(fonts_, csummary, 14.0f * s,
                                               std::max(120.0f * s, cr.x - val_x - 18.0f * s), false, false, 0.01f, true);
        draw_gow_text(dst, fonts_, val_x, cur_y, cdisp, 14.0f * s,
                      active ? kPaletteSelected : kPaletteOptionValue, TextAlign::Left, false, false, 0.01f, 1.0f,
                      active ? 0.5f : 0.0f, true);
        hitboxes_.push_back(HitBox{"opt_configure_controls", "opt_controls",
                                   cursor_x - 8.0f * s, cur_y - 20.0f * s,
                                   (action_right_x + 10.0f * s) - (cursor_x - 8.0f * s), 40.0f * s, true,
                                   [this]() { on_open_controls(); }});
    }

    // Return to Main Menu
    float back_y = std::max(cur_y + 58.0f * s, float(L.h) - 96.0f * s);
    bool back_active = (focus_id_ == "opt_back");
    std::string back_lbl = "Return to Main Menu";
    float bw_est = measure_gow_text(fonts_, back_lbl, 19.5f * s, true, true, 0.06f, false).first;
    if (back_active) {
        draw_active_row_aura(dst, center_x - bw_est * 0.5f - 52.0f * s, center_x + bw_est * 0.5f + 32.0f * s, back_y, 20.0f * s);
        draw_omega_cursor(dst, center_x - bw_est * 0.5f - 44.0f * s, back_y, 20.0f * s, 1.0f);
    }
    RectF br = draw_gow_text(dst, fonts_, center_x, back_y, back_lbl, 19.5f * s,
                             back_active ? kPaletteSelected : kPaletteGold, TextAlign::Center, true, true, 0.06f,
                             1.0f, back_active ? 1.15f : 0.35f, false);
    hitboxes_.push_back(HitBox{"opt_back", "opt_back", br.x - 24.0f * s, back_y - 20.0f * s, br.w + 48.0f * s, 40.0f * s, true,
                               [this]() { set_screen(Screen::Main); }});
}

void LauncherUI::paint_game_settings(CanvasView dst, const LayoutMetrics& L) {
    const float s = L.s;
    draw_content_scrim(dst, 0.46f);

    const float left_pad = L.frame_x + 30.0f * s;
    const float right_pad = L.frame_r - 30.0f * s;
    const float cursor_x = L.frame_x + 30.0f * s;
    const float label_x = L.frame_x + 76.0f * s;
    const float cycle_left_x = L.frame_x + 380.0f * s;
    const float cycle_right_x = L.frame_r - 68.0f * s;
    const float cycle_max_w = std::max(160.0f * s, cycle_right_x - cycle_left_x - 36.0f * s);
    const float center_x = (L.frame_x + L.frame_r) * 0.5f;

    draw_gow_text(dst, fonts_, center_x, 48.0f * s, "Game Settings", 32.0f * s, kPaletteTitle,
                  TextAlign::Center, true, true, 0.08f, 1.0f, 1.0f, false);
    draw_diamond_rule(dst, left_pad, right_pad, 84.0f * s, true, false, 0.92f);

    // Subtle settings.ini status line
    const int first_vis = std::clamp(settings_scroll_, 0, std::max(0, kGameSettingCount - kGameSettingsVisible));
    const int last_vis = std::min(kGameSettingCount, first_vis + kGameSettingsVisible);
    const bool focus_editable = (focus_id_ == "gs_window_size" || focus_id_ == "gs_max_fps");
    const std::string status_left = !settings_status_.empty()
                                        ? settings_status_
                                        : ((focus_editable && input_mode_ == "keyboard")
                                               ? "Double-click or press F2 to enter a custom value"
                                               : "settings.ini");
    const TextPalette& status_pal = settings_status_.empty()
                                        ? kPaletteMuted
                                        : (settings_status_is_error_ ? kPaletteError : kPaletteGold);
    draw_gow_text(dst, fonts_, label_x, 104.0f * s, status_left, 12.5f * s, status_pal,
                  TextAlign::Left, false, false, 0.02f, 0.92f, 0.0f, true);

    struct SettingRow {
        const char* id;
        const char* label;
        std::string value;
        bool dimmed;
        bool can_cycle;
    };
    const int eff_up = effective_upscaler(game_settings_.upscaler, upscaler_avail_);
    const bool upscaler_on = (eff_up != 0);
    const bool any_upscaler = available_upscalers(upscaler_avail_).size() > 1;
    static const char* const kFpsSizeLabels[3] = {"Small", "Medium", "Large"};
    const char* show_fps_lbl = game_settings_.show_fps
        ? kFpsSizeLabels[std::clamp(game_settings_.fps_counter_size, 0, 2)]
        : "Off";
    std::vector<SettingRow> rows = {
        {"gs_fullscreen",         "Display Mode:",       game_settings_.fullscreen ? "Fullscreen" : "Windowed", false, true},
        {"gs_window_size",        "Window Size:",        format_window_size(game_settings_.window_width, game_settings_.window_height), false, true},
        {"gs_render_scale",       "Resolution:",         format_render_resolution(game_settings_.render_scale, game_settings_.render_height), upscaler_on, true},
        {"gs_upscaler",           "Upscaler:",           any_upscaler ? format_upscaler(eff_up) : "Unavailable", !any_upscaler, any_upscaler},
        {"gs_upscale_mode",       "Upscale Mode:",       format_upscale_mode(eff_up, game_settings_.upscale_mode), !upscaler_on, upscaler_on},
        {"gs_sharpness",          "Sharpness:",          std::to_string(game_settings_.sharpness), !upscaler_on, upscaler_on},
        {"gs_aa",                 "Anti-Aliasing:",      game_settings_.anti_aliasing ? "FXAA" : "Off", upscaler_on, true},
        {"gs_tex_filter",         "Texture Filtering:",  format_texture_filter(game_settings_.texture_filter), false, true},
        {"gs_vsync",              "VSync:",              game_settings_.vsync ? "On" : "Off", false, true},
        {"gs_unlocked_fps",       "Frame Rate:",         game_settings_.unlocked_fps ? "Unlocked" : "60 FPS", false, true},
        {"gs_max_fps",            "Max FPS:",            format_max_fps(game_settings_.max_fps), !game_settings_.unlocked_fps, true},
        {"gs_show_fps",           "FPS Counter:",        show_fps_lbl, false, true},
        {"gs_camera_fov",         "Camera FOV:",         format_camera_percent(game_settings_.camera_fov), false, true},
        {"gs_camera_distance",    "Camera Distance:",    format_camera_percent(game_settings_.camera_distance), false, true},
        {"gs_photo_mode",         "Photo Mode:",         game_settings_.photo_mode ? "On" : "Off", false, true},
        {"gs_control_preset",     "Control Preset:",     format_control_preset(game_settings_.control_preset), false, true},
        {"gs_button_icons",       "Button Icons:",       format_button_icons(game_settings_.button_icons), false, true},
        {"gs_vibration",          "Vibration:",          game_settings_.vibration ? "On" : "Off", false, true},
        {"gs_vibration_strength", "Vibration Strength:", format_vibration_strength(game_settings_.vibration_strength), !game_settings_.vibration, game_settings_.vibration},
        {"gs_bg_audio",           "Background Audio:",   game_settings_.background_audio ? "On" : "Muted", false, true},
    };
    const int row_limit = std::min(last_vis, static_cast<int>(rows.size()));

    float cur_y = 142.0f * s;
    const float row_step = 48.0f * s;
    const float cx = (cycle_left_x + cycle_right_x) * 0.5f;

    for (int i = first_vis; i < row_limit; ++i) {
        const auto& r = rows[size_t(i)];
        const std::string rid(r.id);
        const std::string prev_id = rid + "_prev";
        const std::string next_id = rid + "_next";
        const bool active = (focus_id_ == rid);

        if (active) {
            draw_active_row_aura(dst, cursor_x - 8.0f * s, cycle_right_x + 22.0f * s, cur_y, 19.0f * s);
            draw_omega_cursor(dst, cursor_x, cur_y, 19.0f * s, r.dimmed ? 0.65f : 1.0f);
        }

        const TextPalette& lpal = active ? kPaletteSelected : (r.dimmed ? kPaletteMuted : kPaletteOptionLabel);
        const TextPalette& vpal = active ? kPaletteSelected : (r.dimmed ? kPaletteMuted : kPaletteOptionValue);
        const float alpha = r.dimmed ? 0.72f : 1.0f;

        draw_gow_text(dst, fonts_, label_x, cur_y, r.label, 16.5f * s, lpal,
                      TextAlign::Left, true, true, 0.04f, alpha, active ? 0.9f : 0.0f, false);

        const bool is_editable = (rid == "gs_window_size" || rid == "gs_max_fps");
        const bool is_editing_this = (editing_setting_id_ == rid);

        draw_option_arrow(dst, cycle_left_x, cur_y, true, 12.0f * s, active && !is_editing_this,
                          hover_hit_id_ == prev_id, r.can_cycle && !is_editing_this);
        draw_option_arrow(dst, cycle_right_x, cur_y, false, 12.0f * s, active && !is_editing_this,
                          hover_hit_id_ == next_id, r.can_cycle && !is_editing_this);

        if (is_editing_this) {
            const float box_w = std::min(220.0f * s, cycle_max_w);
            const float box_h = 30.0f * s;
            draw_inline_input_box(dst, fonts_, cx, cur_y, box_w, box_h, editing_setting_buf_, 15.0f * s,
                                  editing_select_all_, editing_caret_visible_, settings_status_is_error_);
        } else {
            std::string disp = ellipsize_to_width(fonts_, r.value, 15.0f * s, cycle_max_w, false, false, 0.02f, false);
            draw_gow_text(dst, fonts_, cx, cur_y, disp, 15.0f * s, vpal,
                          TextAlign::Center, false, false, 0.02f, alpha, active ? 0.65f : 0.0f, false);
        }

        if (is_editable) {
            hitboxes_.push_back(HitBox{rid, rid, cursor_x - 8.0f * s, cur_y - 20.0f * s,
                                       (cycle_right_x + 22.0f * s) - (cursor_x - 8.0f * s), 40.0f * s, r.can_cycle,
                                       nullptr,
                                       [this, rid]() { begin_setting_edit(rid); }});
        } else {
            hitboxes_.push_back(HitBox{rid, rid, cursor_x - 8.0f * s, cur_y - 20.0f * s,
                                       (cycle_right_x + 22.0f * s) - (cursor_x - 8.0f * s), 40.0f * s, r.can_cycle,
                                       [this, rid]() { step_game_setting(rid, 1); }, nullptr});
        }
        hitboxes_.push_back(HitBox{prev_id, rid, cycle_left_x - 18.0f * s, cur_y - 18.0f * s, 36.0f * s, 36.0f * s, r.can_cycle,
                                   [this, rid]() { step_game_setting(rid, -1); }, nullptr});
        hitboxes_.push_back(HitBox{next_id, rid, cycle_right_x - 18.0f * s, cur_y - 18.0f * s, 36.0f * s, 36.0f * s, r.can_cycle,
                                   [this, rid]() { step_game_setting(rid, 1); }, nullptr});
        cur_y += row_step;
    }

    // Vertical bronze/gold scrollbar on right edge (mouse wheel, drag, click, or D-pad/arrow keys)
    const float list_top = 142.0f * s - 16.0f * s;
    const float list_bot = (142.0f * s + float(kGameSettingsVisible - 1) * row_step) + 16.0f * s;
    const float sb_w = std::max(6.0f, 7.0f * s);
    const float sb_x = L.frame_r - 36.0f * s;
    settings_scrollbar_rect_ = draw_vertical_scrollbar(
        dst, sb_x, list_top, list_bot, sb_w,
        kGameSettingCount, kGameSettingsVisible, first_vis,
        hover_hit_id_ == "gs_scrollbar", dragging_scrollbar_);
    hitboxes_.push_back(HitBox{
        "gs_scrollbar", "",
        sb_x - 8.0f * s, list_top, sb_w + 16.0f * s, list_bot - list_top, true, nullptr
    });

    // Bottom bar: Reset Defaults (right) + Return to Options (center)
    float back_y = float(L.h) - 96.0f * s;
    bool reset_active = (focus_id_ == "gs_reset");
    RectF rr = draw_engraved_action(dst, fonts_, right_pad, back_y, "Reset Defaults", 13.0f * s,
                                    hover_hit_id_ == "gs_reset" || reset_active, reset_active, true, TextAlign::Right,
                                    ActionIcon::Reset);
    hitboxes_.push_back(HitBox{"gs_reset", "gs_reset", rr.x, rr.y, rr.w, rr.h, true,
                               [this]() { on_reset_game_settings(); }});

    bool back_active = (focus_id_ == "gs_back");
    std::string back_lbl = "Return to Options";
    float bw_est = measure_gow_text(fonts_, back_lbl, 19.5f * s, true, true, 0.06f, false).first;
    if (back_active) {
        draw_active_row_aura(dst, center_x - bw_est * 0.5f - 52.0f * s, center_x + bw_est * 0.5f + 32.0f * s, back_y, 20.0f * s);
        draw_omega_cursor(dst, center_x - bw_est * 0.5f - 44.0f * s, back_y, 20.0f * s, 1.0f);
    }
    RectF br = draw_gow_text(dst, fonts_, center_x, back_y, back_lbl, 19.5f * s,
                             back_active ? kPaletteSelected : kPaletteGold, TextAlign::Center, true, true, 0.06f,
                             1.0f, back_active ? 1.15f : 0.35f, false);
    hitboxes_.push_back(HitBox{"gs_back", "gs_back", br.x - 24.0f * s, back_y - 20.0f * s, br.w + 48.0f * s, 40.0f * s, true,
                               [this]() { set_screen(Screen::Options); }});

    // Modal confirmation pop-up before changing experimental camera/FOV settings
    if (exp_warn_open_) {
        hitboxes_.clear();
        draw_content_scrim(dst, 0.72f);
        const float mw = std::min(620.0f * s, float(L.w) - 64.0f * s);
        const float mh = 300.0f * s;
        const float mx0 = center_x - mw * 0.5f;
        const float my0 = float(L.h) * 0.5f - mh * 0.5f;
        const float mx1 = mx0 + mw;
        const float my1 = my0 + mh;
        auto blend_box = [&](int rx, int ry, int rw, int rh, Rgba col) {
            const int x0 = std::clamp(rx, 0, dst.w);
            const int y0 = std::clamp(ry, 0, dst.h);
            const int x1 = std::clamp(rx + rw, 0, dst.w);
            const int y1 = std::clamp(ry + rh, 0, dst.h);
            const float sa = std::clamp(col.a, 0.0f, 1.0f);
            const float inv = 1.0f - sa;
            const float sr = col.r * 255.0f * sa, sg = col.g * 255.0f * sa, sb = col.b * 255.0f * sa;
            for (int y = y0; y < y1; ++y) {
                uint32_t* r = dst.row(y);
                for (int x = x0; x < x1; ++x) {
                    const uint32_t dp = r[x];
                    const uint32_t nr = uint32_t(std::clamp(sr + float((dp >> 16) & 0xff) * inv, 0.0f, 255.0f));
                    const uint32_t ng = uint32_t(std::clamp(sg + float((dp >> 8) & 0xff) * inv, 0.0f, 255.0f));
                    const uint32_t nb = uint32_t(std::clamp(sb + float(dp & 0xff) * inv, 0.0f, 255.0f));
                    r[x] = 0xff000000u | (nr << 16) | (ng << 8) | nb;
                }
            }
        };
        const int ix = int(mx0), iy = int(my0), iw = int(mw), ih = int(mh);
        const Rgba border{0.76f, 0.60f, 0.30f, 0.92f};
        blend_box(ix, iy, iw, ih, Rgba{0.09f, 0.07f, 0.06f, 0.96f});
        blend_box(ix, iy, iw, 2, border);
        blend_box(ix, iy + ih - 2, iw, 2, border);
        blend_box(ix, iy, 2, ih, border);
        blend_box(ix + iw - 2, iy, 2, ih, border);

        draw_gow_text(dst, fonts_, center_x, my0 + 34.0f * s, "Experimental Setting", 22.0f * s, kPaletteTitle,
                      TextAlign::Center, true, true, 0.07f, 1.0f, 0.9f, false);
        draw_diamond_rule(dst, mx0 + 32.0f * s, mx1 - 32.0f * s, my0 + 60.0f * s, false, true, 0.75f);

        const Rgba parchment{0.91f, 0.86f, 0.77f, 0.95f};
        const Rgba warn_gold{0.94f, 0.78f, 0.40f, 0.96f};
        const float body_x = mx0 + 36.0f * s;
        const float body_w = mw - 72.0f * s;
        float cy = my0 + 78.0f * s;
        cy += draw_wrapped_text(
            dst, fonts_, body_x, cy, body_w,
            "Camera, FOV, Photo Mode, and aspect overrides are experimental and alter the game's original look. "
            "Not every scene has been tested - visual bugs or clipping may occur. Consider yourself warned!",
            13.5f * s, parchment) + 10.0f * s;
        draw_wrapped_text(
            dst, fonts_, body_x, cy, body_w,
            "Please submit any issues you find on GitHub: github.com/Supermedo/gowc-pc/issues",
            13.0f * s, warn_gold);

        draw_diamond_rule(dst, mx0 + 32.0f * s, mx1 - 32.0f * s, my1 - 68.0f * s, false, false, 0.55f);
        const float btn_y = my1 - 34.0f * s;
        const float ok_x = center_x - 110.0f * s;
        const float can_x = center_x + 110.0f * s;
        const bool ok_act = (exp_warn_btn_ == 0 || hover_hit_id_ == "exp_warn_ok");
        const bool can_act = (exp_warn_btn_ == 1 || hover_hit_id_ == "exp_warn_cancel");
        RectF ok_r = draw_engraved_action(dst, fonts_, ok_x, btn_y, "I Understand", 14.5f * s,
                                          ok_act, exp_warn_btn_ == 0, true, TextAlign::Center, ActionIcon::None);
        RectF can_r = draw_engraved_action(dst, fonts_, can_x, btn_y, "Cancel", 14.5f * s,
                                           can_act, exp_warn_btn_ == 1, true, TextAlign::Center, ActionIcon::None);
        hitboxes_.push_back(HitBox{"exp_warn_ok", "exp_warn_ok", ok_r.x, ok_r.y, ok_r.w, ok_r.h, true,
                                   [this]() { on_confirm_experimental_warning(true); }});
        hitboxes_.push_back(HitBox{"exp_warn_cancel", "exp_warn_cancel", can_r.x, can_r.y, can_r.w, can_r.h, true,
                                   [this]() { on_confirm_experimental_warning(false); }});
    }
}

void LauncherUI::paint_controls(CanvasView dst, const LayoutMetrics& L) {
    const float s = L.s;
    draw_content_scrim(dst, 0.46f);

    const float left_pad = L.frame_x + 30.0f * s;
    const float right_pad = L.frame_r - 30.0f * s;
    const float cursor_x = L.frame_x + 30.0f * s;
    const float glyph_cx = L.frame_x + 84.0f * s;
    const float label_x = L.frame_x + 118.0f * s;
    const float center_x = (L.frame_x + L.frame_r) * 0.5f;

    const float col1_cx = L.frame_x + 425.0f * s;
    const float col2_cx = L.frame_x + 575.0f * s;
    const float col3_cx = L.frame_x + 740.0f * s;
    const float slot_w = 128.0f * s;
    const float pad_slot_w = 154.0f * s;

    draw_gow_text(dst, fonts_, center_x, 48.0f * s, "Controls", 32.0f * s, kPaletteTitle,
                  TextAlign::Center, true, true, 0.08f, 1.0f, 1.0f, false);
    draw_diamond_rule(dst, left_pad, right_pad, 84.0f * s, true, false, 0.92f);

    // Column headers + status whisper
    const std::string status_left = controls_status_.empty() ? "settings.ini" : controls_status_;
    const TextPalette& status_pal = controls_status_.empty()
                                        ? kPaletteMuted
                                        : (controls_status_is_error_ ? kPaletteError : kPaletteGold);
    draw_gow_text(dst, fonts_, cursor_x + 40.0f * s, 104.0f * s, status_left, 12.5f * s, status_pal,
                  TextAlign::Left, false, false, 0.02f, 0.94f, 0.0f, true);
    draw_gow_text(dst, fonts_, col1_cx, 104.0f * s, "Key 1", 12.0f * s, kPaletteMuted,
                  TextAlign::Center, true, false, 0.05f, 0.85f, 0.0f, false);
    draw_gow_text(dst, fonts_, col2_cx, 104.0f * s, "Key 2", 12.0f * s, kPaletteMuted,
                  TextAlign::Center, true, false, 0.05f, 0.85f, 0.0f, false);
    draw_gow_text(dst, fonts_, col3_cx, 104.0f * s, "Controller", 12.0f * s, kPaletteMuted,
                  TextAlign::Center, true, false, 0.05f, 0.85f, 0.0f, false);

    const std::string pad_family =
        (game_settings_.button_icons == 3 || (game_settings_.button_icons == 0 && input_mode_ == "playstation"))
            ? "playstation"
            : "xbox";

    const int first_vis = std::clamp(controls_scroll_, 0, std::max(0, kControlRowCount - kControlsVisible));
    const int last_vis = std::min(kControlRowCount, first_vis + kControlsVisible);

    float cur_y = 142.0f * s;
    const float row_step = 48.0f * s;
    const float key_h = 25.0f * s;
    const float glyph_sz = 25.0f * s;

    for (int i = first_vis; i < last_vis; ++i) {
        const std::string rid = control_row_id(i);
        const bool row_active = (focus_id_ == rid);
        const bool is_menu_key = (i == kControlActionCount);

        if (row_active) {
            draw_active_row_aura(dst, cursor_x - 8.0f * s, L.frame_r - 52.0f * s, cur_y, 20.0f * s);
            draw_omega_cursor(dst, cursor_x, cur_y, 19.0f * s, 1.0f);
        }

        if (!is_menu_key) {
            auto act = static_cast<ControlAction>(i);
            draw_pad_glyph_centered(dst, fonts_, glyph_cx, cur_y, control_action_id(act),
                                    "playstation", glyph_sz, row_active, true);
            draw_gow_text(dst, fonts_, label_x, cur_y, control_action_name(act), 15.5f * s,
                          row_active ? kPaletteSelected : kPaletteOptionLabel,
                          TextAlign::Left, true, true, 0.04f, 1.0f, row_active ? 0.9f : 0.0f, false);
        } else {
            draw_gow_text(dst, fonts_, cursor_x + 40.0f * s, cur_y, "In-Game Menu:", 15.5f * s,
                          row_active ? kPaletteSelected : kPaletteOptionLabel,
                          TextAlign::Left, true, true, 0.04f, 1.0f, row_active ? 0.9f : 0.0f, false);
        }

        auto draw_key_slot = [&](int slot, float cx, uint16_t vk) {
            std::string hit_id = rid + "_s" + std::to_string(slot);
            const bool is_capturing_this = capturing_bind_ && capture_row_idx_ == i && capture_slot_ == slot;
            const bool is_selected = row_active && (is_menu_key ? (slot == 0) : (controls_slot_ == slot));
            const bool hovered = (hover_hit_id_ == hit_id);
            const bool lit = is_selected || hovered || is_capturing_this;
            RectF sr{};
            if (is_capturing_this || vk != 0) {
                std::string lbl = is_capturing_this ? "..." : vk_display_name(vk);
                float kw = measure_stone_keycap_width(fonts_, lbl, key_h);
                draw_stone_keycap(dst, fonts_, cx - kw * 0.5f, cur_y, lbl, key_h, lit, true);
                sr = {cx - kw * 0.5f, cur_y - key_h * 0.5f, kw, key_h};
            } else {
                sr = draw_engraved_action(dst, fonts_, cx, cur_y, "-", 13.0f * s, lit, false, true, TextAlign::Center);
            }
            float hx = std::min(sr.x, cx - slot_w * 0.44f);
            float hw = std::max(sr.w, slot_w * 0.88f);
            hitboxes_.push_back(HitBox{hit_id, rid, hx, cur_y - 18.0f * s, hw, 36.0f * s, true,
                                       [this, i, slot]() { begin_control_capture(i, slot); }});
        };

        auto draw_pad_slot = [&](PadInput pad) {
            std::string hit_id = rid + "_s2";
            const bool is_capturing_this = capturing_bind_ && capture_row_idx_ == i && capture_slot_ == 2;
            const bool is_selected = row_active && controls_slot_ == 2;
            const bool hovered = (hover_hit_id_ == hit_id);
            const bool lit = is_selected || hovered || is_capturing_this;
            RectF sr{};
            if (is_capturing_this) {
                sr = draw_pad_glyph_centered(dst, fonts_, col3_cx, cur_y, "...", pad_family, glyph_sz, true, true);
            } else if (pad != PadInput::None) {
                sr = draw_pad_glyph_centered(dst, fonts_, col3_cx, cur_y, pad_input_id(pad), pad_family, glyph_sz, lit, true);
            } else {
                sr = draw_engraved_action(dst, fonts_, col3_cx, cur_y, "-", 13.0f * s, lit, false, true, TextAlign::Center);
            }
            float hx = std::min(sr.x, col3_cx - pad_slot_w * 0.44f);
            float hw = std::max(sr.w, pad_slot_w * 0.88f);
            hitboxes_.push_back(HitBox{hit_id, rid, hx, cur_y - 18.0f * s, hw, 36.0f * s, true,
                                       [this, i]() { begin_control_capture(i, 2); }});
        };

        if (is_menu_key) {
            draw_key_slot(0, col1_cx, controls_.menu_key);
        } else {
            const ControlBinding& b = controls_.bindings[static_cast<size_t>(i)];
            draw_key_slot(0, col1_cx, b.key[0]);
            draw_key_slot(1, col2_cx, b.key[1]);
            draw_pad_slot(b.pad);
        }
        cur_y += row_step;
    }

    const float list_top = 142.0f * s - 16.0f * s;
    const float list_bot = (142.0f * s + float(kControlsVisible - 1) * row_step) + 16.0f * s;
    const float sb_w = std::max(6.0f, 7.0f * s);
    const float sb_x = L.frame_r - 36.0f * s;
    controls_scrollbar_rect_ = draw_vertical_scrollbar(
        dst, sb_x, list_top, list_bot, sb_w,
        kControlRowCount, kControlsVisible, first_vis,
        hover_hit_id_ == "ctrl_scrollbar", dragging_controls_scrollbar_);
    hitboxes_.push_back(HitBox{
        "ctrl_scrollbar", "",
        sb_x - 8.0f * s, list_top, sb_w + 16.0f * s, list_bot - list_top, true, nullptr
    });

    float back_y = float(L.h) - 96.0f * s;
    bool reset_active = (focus_id_ == "ctrl_reset");
    RectF rr = draw_engraved_action(dst, fonts_, right_pad, back_y, "Reset Defaults", 13.0f * s,
                                    hover_hit_id_ == "ctrl_reset" || reset_active, reset_active, true, TextAlign::Right, ActionIcon::Reset);
    hitboxes_.push_back(HitBox{"ctrl_reset", "ctrl_reset", rr.x, rr.y, rr.w, rr.h, true,
                               [this]() { on_reset_controls(); }});

    bool back_active = (focus_id_ == "ctrl_back");
    std::string back_lbl = "Return to Options";
    float bw_est = measure_gow_text(fonts_, back_lbl, 19.5f * s, true, true, 0.06f, false).first;
    if (back_active) {
        draw_active_row_aura(dst, center_x - bw_est * 0.5f - 52.0f * s, center_x + bw_est * 0.5f + 32.0f * s, back_y, 20.0f * s);
        draw_omega_cursor(dst, center_x - bw_est * 0.5f - 44.0f * s, back_y, 20.0f * s, 1.0f);
    }
    RectF br = draw_gow_text(dst, fonts_, center_x, back_y, back_lbl, 19.5f * s,
                             back_active ? kPaletteSelected : kPaletteGold, TextAlign::Center, true, true, 0.06f,
                             1.0f, back_active ? 1.15f : 0.35f, false);
    hitboxes_.push_back(HitBox{"ctrl_back", "ctrl_back", br.x - 24.0f * s, back_y - 20.0f * s, br.w + 48.0f * s, 40.0f * s, true,
                               [this]() { set_screen(Screen::Options); }});
}

void LauncherUI::paint_footer(CanvasView dst, const LayoutMetrics& L) {
    const float s = L.s;
    float rule_y = float(L.h) - 58.0f * s;
    float footer_cy = float(L.h) - 29.0f * s;
    draw_diamond_rule(dst, L.frame_x + 24.0f * s, L.frame_r - 24.0f * s, rule_y, false, true, 0.82f);

    struct Prompt {
        std::string hit_id, key_lbl, pad_btn, action_lbl;
        std::function<void()> cb;
    };
    std::vector<Prompt> prompts;
    if (screen_ == Screen::Onboarding) {
        prompts = {
            {"footer_select", "ENTER", "confirm", "SELECT", [this]() { handle_nav("confirm", input_mode_); }},
            {"footer_options", "I", "action_y", "OPTIONS", [this]() { set_screen(Screen::Options); }},
        };
    } else if (screen_ == Screen::OnboardingProton) {
        prompts = {
            {"footer_select", "ENTER", "confirm", "SELECT", [this]() { handle_nav("confirm", input_mode_); }},
            {"footer_back", "ESC", "back", "BACK", [this]() { handle_nav("back", input_mode_); }},
        };
    } else if (screen_ == Screen::NativeMigration) {
        prompts = {
            {"footer_select", "ENTER", "confirm", "SELECT", [this]() { handle_nav("confirm", input_mode_); }},
            {"footer_back", "ESC", "back", "STAY ON PROTON", [this]() { handle_nav("back", input_mode_); }},
        };
    } else if (screen_ == Screen::Main) {
        prompts = {
            {"footer_select", "ENTER", "confirm", "SELECT", [this]() { handle_nav("confirm", input_mode_); }},
            {"footer_gamecopy", "J", "action_x", "GAME COPY", [this]() { on_choose_folder(); }},
            {"footer_options", "I", "action_y", "OPTIONS", [this]() { set_screen(Screen::Options); }},
        };
        if (!available_update_version_.empty()) {
            prompts.push_back({"footer_update", "BKSP", "back", "UPDATE", [this]() { on_install_update(); }});
        }
    } else if (screen_ == Screen::Controls) {
        if (capturing_bind_) {
            prompts = {
                {"footer_clear", "DEL", "action_x", "CLEAR", [this]() { clear_focused_control_slot(); }},
                {"footer_cancel", "ESC", "back", "CANCEL", [this]() { capturing_bind_ = false; capture_row_idx_ = -1; controls_status_.clear(); dirty_ = true; }},
            };
        } else {
            prompts = {
                {"footer_bind", "ENTER", "confirm", "BIND", [this]() { handle_nav("confirm", input_mode_); }},
                {"footer_slot", "< >", "dpad_lr", "SLOT", [this]() { handle_nav("right", input_mode_); }},
                {"footer_clear", "DEL", "action_x", "CLEAR", [this]() { clear_focused_control_slot(); }},
                {"footer_back", "ESC", "back", "BACK", [this]() { handle_nav("back", input_mode_); }},
            };
        }
    } else if (screen_ == Screen::GameSettings && !editing_setting_id_.empty()) {
        prompts = {
            {"footer_save", "ENTER", "confirm", "SAVE", [this]() { commit_setting_edit(); }},
            {"footer_cancel", "ESC", "back", "CANCEL", [this]() { cancel_setting_edit(); }},
        };
    } else {
        prompts = {
            {"footer_select", "ENTER", "confirm", "SELECT", [this]() { handle_nav("confirm", input_mode_); }},
            {"footer_change", "< >", "dpad_lr", "CHANGE", [this]() { handle_nav("right", input_mode_); }},
            {"footer_back", "ESC", "back", "BACK", [this]() { handle_nav("back", input_mode_); }},
        };
    }

    float pen_x = L.frame_x + 36.0f * s;
    for (const auto& p : prompts) {
        bool hovered = (hover_hit_id_ == p.hit_id);
        float sx = pen_x;
        float cap_w = (input_mode_ == "keyboard")
                          ? draw_stone_keycap(dst, fonts_, pen_x, footer_cy, p.key_lbl, 24.0f * s, hovered, true)
                          : draw_pad_button(dst, fonts_, pen_x, footer_cy, p.pad_btn, input_mode_, 25.0f * s, hovered, true);
        pen_x += cap_w + 8.0f * s;
        std::string hint = "= " + p.action_lbl;
        RectF tr = draw_gow_text(dst, fonts_, pen_x, footer_cy + 1.0f * s, hint, 14.0f * s,
                                 hovered ? kPaletteSelected : kPaletteKeyHint, TextAlign::Left,
                                 true, true, 0.05f, 1.0f, hovered ? 1.0f : 0.0f, false);
        float ex = pen_x + tr.w;
        hitboxes_.push_back(HitBox{p.hit_id, "", sx - 4.0f * s, footer_cy - 16.0f * s, (ex - sx) + 8.0f * s, 32.0f * s, !game_is_running(), p.cb});
        pen_x = ex + 30.0f * s;
    }

    std::string ver = std::string("v") + kAppVersion;
    draw_gow_text(dst, fonts_, L.frame_r - 28.0f * s, footer_cy + 1.0f * s, ver, 13.0f * s,
                  kPaletteMuted, TextAlign::Right, false, false, 0.03f, 0.82f, 0.0f, true);
}

void LauncherUI::paint_scene(CanvasView dst, int w, int h) {
    hitboxes_.clear();
    LayoutMetrics L = compute_layout(w, h);
    if (opts_.smoke_test) {
        // Single-frame mode: draw background directly into the window framebuffer without allocating bg_cache_.
        paint_background_direct(dst, L.pillar_w);
    } else {
        ensure_bg_cache(w, h, L.pillar_w);
        blit_copy(dst, bg_cache_.view());
    }

    switch (screen_) {
        case Screen::Main:             paint_main_menu(dst, L); break;
        case Screen::Onboarding:       paint_onboarding(dst, L); break;
        case Screen::OnboardingProton: paint_onboarding_proton(dst, L); break;
        case Screen::NativeMigration:  paint_native_migration(dst, L); break;
        case Screen::Options:          paint_options(dst, L); break;
        case Screen::GameSettings:     paint_game_settings(dst, L); break;
        case Screen::Controls:         paint_controls(dst, L); break;
    }
    paint_footer(dst, L);
}

bool LauncherUI::render_frame(const std::optional<fs::path>& screenshot_out) {
    SDL_Surface* win_surf = SDL_GetWindowSurface(window_);
    if (!win_surf) {
        std::fprintf(stderr, "SDL_GetWindowSurface failed: %s\n", SDL_GetError());
        return false;
    }

    win_w_ = std::max(1, win_surf->w);
    win_h_ = std::max(1, win_surf->h);

    bool screenshot_ok = true;
    if (is_native_xrgb32(win_surf)) {
        // Zero-copy fast path: paint directly into the window's X11/Wayland/GDI 32-bit surface.
        bool locked = false;
        if (SDL_MUSTLOCK(win_surf)) {
            if (SDL_LockSurface(win_surf) != 0) {
                std::fprintf(stderr, "SDL_LockSurface failed: %s\n", SDL_GetError());
                return false;
            }
            locked = true;
        }
        CanvasView dst{
            static_cast<uint32_t*>(win_surf->pixels),
            win_surf->w,
            win_surf->h,
            win_surf->pitch,
        };
        paint_scene(dst, win_w_, win_h_);
        if (screenshot_out) {
            screenshot_ok = save_png_file(dst, *screenshot_out, true);
        }
        if (locked) SDL_UnlockSurface(win_surf);
    } else {
        // Fallback path for non-XRGB8888 displays (e.g. 16-bit or BGR888) without pulling in SDL_BlitSurface.
        if (fallback_canvas_.w != win_w_ || fallback_canvas_.h != win_h_) {
            fallback_canvas_.w = win_w_;
            fallback_canvas_.h = win_h_;
            fallback_canvas_.pixels.resize(size_t(win_w_) * size_t(win_h_));
        }
        CanvasView dst = fallback_canvas_.view();
        paint_scene(dst, win_w_, win_h_);
        if (screenshot_out) {
            screenshot_ok = save_png_file(dst, *screenshot_out, true);
        }
        copy_argb_to_surface(fallback_canvas_, win_surf);
    }

    bool presented = (SDL_UpdateWindowSurface(window_) == 0);
    dirty_ = false;

    if (opts_.smoke_test) {
        crest_img_.clear();
    }
    return screenshot_ok && presented;
}

int LauncherUI::run() {
    if (!init_sdl_video()) return 1;

    // Fast local disc/binary check only (no slow Proton/Steam scans before frame 1!).
    if (!(opts_.smoke_test && opts_.demo_ready)) {
        refresh_disc_state();
        prefs_ = load_launcher_prefs(paths_.config_dir);
    }

    if (opts_.initial_screen) {
        set_screen(*opts_.initial_screen);
    } else if (!disc_ready() && !opts_.demo_ready && !opts_.smoke_test) {
        set_screen(Screen::Onboarding);
    } else if (!opts_.demo_ready && !opts_.smoke_test && should_prompt_native_migration(paths_, prefs_)) {
        set_screen(Screen::NativeMigration);
    } else {
        set_screen(Screen::Main);
    }

    if (opts_.smoke_test) {
        // Only run targeted discovery if the requested single smoke-test screen displays it.
        // On Main Menu, leave runners_loaded_ == false so Frame 1 renders crisp enabled items without
        // blocking startup on Proton directory scans or flashing a missing-Proton warning.
        if (screen_ == Screen::Options) {
            refresh_discovery_sync();
        } else if (screen_ == Screen::OnboardingProton) {
            protonplus_ = detect_protonplus();
        }

        bool ok = render_frame(opts_.screenshot_path);
        if (!ok) {
            if (opts_.screenshot_path) {
                std::string p = opts_.screenshot_path->string();
                std::fprintf(stderr, "Failed to save screenshot to %s\n", p.c_str());
            } else {
                std::fprintf(stderr, "Failed to render GUI smoke-test frame\n");
            }
            return 1;
        }
        return 0;
    }

    // Present the very first 960x600 frame IMMEDIATELY before gamepad init or Proton/Steam scans!
    bool ok = render_frame(opts_.screenshot_path);
    if (opts_.screenshot_path && !ok) {
        std::string p = opts_.screenshot_path->string();
        std::fprintf(stderr, "Failed to save screenshot to %s\n", p.c_str());
        return 1;
    }

    // Now launch Proton/Steam discovery asynchronously on a worker thread.
    // (No update check here: the game picker's updater (gamesel.exe, Supermedo/gowc-pc releases) is the only one;
    // on Linux the AppImage updates through zsync from the same releases.)
    discovery_event_type_ = SDL_RegisterEvents(1);
    start_async_discovery();

    while (running_) {
        SDL_Event ev;
        const bool running_game = game_is_running();
        const uint64_t game_elapsed_ms = running_game ? (SDL_GetTicks64() - active_game_started_ms_) : 0u;
        const bool launch_animating = running_game && (game_elapsed_ms < 6000u) && window_visible_ && window_focused_;
        const int wait_ms = !deferred_init_done_ ? 16
                          : launch_animating      ? 33
                          : running_game          ? 500
                                                  : 100;
        if (SDL_WaitEventTimeout(&ev, wait_ms)) {
            do {
                if (discovery_event_type_ != 0 && ev.type == discovery_event_type_) {
                    consume_async_discovery();
                    continue;
                }
                switch (ev.type) {
                    case SDL_QUIT:
                        running_ = false;
                        break;
                    case SDL_WINDOWEVENT:
                        if (ev.window.event == SDL_WINDOWEVENT_EXPOSED ||
                            ev.window.event == SDL_WINDOWEVENT_SIZE_CHANGED ||
                            ev.window.event == SDL_WINDOWEVENT_RESIZED) {
                            dirty_ = true;
                        } else if (ev.window.event == SDL_WINDOWEVENT_HIDDEN ||
                                   ev.window.event == SDL_WINDOWEVENT_MINIMIZED) {
                            window_visible_ = false;
                        } else if (ev.window.event == SDL_WINDOWEVENT_SHOWN ||
                                   ev.window.event == SDL_WINDOWEVENT_RESTORED) {
                            window_visible_ = true;
                            dirty_ = true;
                        } else if (ev.window.event == SDL_WINDOWEVENT_FOCUS_GAINED) {
                            window_focused_ = true;
                            if (game_is_running()) dirty_ = true;
                        } else if (ev.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
                            window_focused_ = false;
                        }
                        break;
                    case SDL_TEXTINPUT: {
                        if (game_is_running() || modal_open_) break;
                        if (!editing_setting_id_.empty() && screen_ == Screen::GameSettings) {
                            append_setting_edit_text(ev.text.text);
                        }
                        break;
                    }
                    case SDL_KEYDOWN: {
                        if (game_is_running() || modal_open_) break;
                        SDL_Keycode k = ev.key.keysym.sym;
                        if (!editing_setting_id_.empty() && screen_ == Screen::GameSettings) {
                            const bool ctrl = (ev.key.keysym.mod & KMOD_CTRL) != 0;
                            if (k == SDLK_RETURN || k == SDLK_KP_ENTER) {
                                commit_setting_edit();
                            } else if (k == SDLK_ESCAPE) {
                                cancel_setting_edit();
                            } else if (k == SDLK_BACKSPACE) {
                                if (editing_select_all_) {
                                    editing_setting_buf_.clear();
                                    editing_select_all_ = false;
                                } else if (!editing_setting_buf_.empty()) {
                                    editing_setting_buf_.pop_back();
                                }
                                editing_started_ms_ = SDL_GetTicks64();
                                editing_caret_visible_ = true;
                                dirty_ = true;
                            } else if (ctrl && k == SDLK_a) {
                                editing_select_all_ = true;
                                dirty_ = true;
                            } else if (ctrl && k == SDLK_v) {
                                if (char* clip = SDL_GetClipboardText()) {
                                    append_setting_edit_text(clip);
                                    SDL_free(clip);
                                }
                            }
                            break;
                        }
                        if (capturing_bind_ && screen_ == Screen::Controls) {
                            if (k == SDLK_ESCAPE) {
                                capturing_bind_ = false;
                                capture_row_idx_ = -1;
                                controls_status_.clear();
                                dirty_ = true;
                            } else if (k == SDLK_DELETE) {
                                clear_focused_control_slot();
                            } else if (capture_slot_ == 0 || capture_slot_ == 1 || capture_row_idx_ == kControlActionCount) {
                                if (uint16_t vk = sdl_keycode_to_vk(k)) {
                                    apply_captured_vk(vk);
                                }
                            }
                            break;
                        }
                        if (k == SDLK_UP || k == SDLK_w) handle_nav("up", "keyboard");
                        else if (k == SDLK_DOWN || k == SDLK_s) handle_nav("down", "keyboard");
                        else if (k == SDLK_LEFT || k == SDLK_a) handle_nav("left", "keyboard");
                        else if (k == SDLK_RIGHT || k == SDLK_d) handle_nav("right", "keyboard");
                        else if (k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_SPACE) handle_nav("confirm", "keyboard");
                        else if (k == SDLK_BACKSPACE && screen_ == Screen::Main && !available_update_version_.empty()) {
                            on_install_update();
                        } else if (k == SDLK_F2 && screen_ == Screen::GameSettings &&
                                   (focus_id_ == "gs_window_size" || focus_id_ == "gs_max_fps")) {
                            input_mode_ = "keyboard";
                            begin_setting_edit(focus_id_);
                        } else if (k == SDLK_DELETE && screen_ == Screen::Controls) {
                            clear_focused_control_slot();
                        } else if (k == SDLK_ESCAPE || k == SDLK_BACKSPACE) handle_nav("back", "keyboard");
                        else if (k == SDLK_j) handle_nav("action_x", "keyboard");
                        else if (k == SDLK_i) handle_nav("action_y", "keyboard");
                        else if (k == SDLK_PAGEUP && screen_ == Screen::GameSettings) {
                            settings_scroll_ = std::max(0, settings_scroll_ - kGameSettingsVisible);
                            sync_focus_to_settings_scroll();
                            dirty_ = true;
                        } else if (k == SDLK_PAGEDOWN && screen_ == Screen::GameSettings) {
                            settings_scroll_ = std::min(std::max(0, kGameSettingCount - kGameSettingsVisible),
                                                        settings_scroll_ + kGameSettingsVisible);
                            sync_focus_to_settings_scroll();
                            dirty_ = true;
                        } else if (k == SDLK_PAGEUP && screen_ == Screen::Controls) {
                            controls_scroll_ = std::max(0, controls_scroll_ - kControlsVisible);
                            sync_focus_to_controls_scroll();
                            dirty_ = true;
                        } else if (k == SDLK_PAGEDOWN && screen_ == Screen::Controls) {
                            controls_scroll_ = std::min(std::max(0, kControlRowCount - kControlsVisible),
                                                        controls_scroll_ + kControlsVisible);
                            sync_focus_to_controls_scroll();
                            dirty_ = true;
                        }
                        break;
                    }
                    case SDL_MOUSEMOTION: {
                        auto [mx, my] = to_surface_coords(ev.motion.x, ev.motion.y);
                        if (dragging_scrollbar_ && screen_ == Screen::GameSettings && settings_scrollbar_rect_.h > 1.0f) {
                            const int max_scroll = std::max(0, kGameSettingCount - kGameSettingsVisible);
                            const float thumb_h = std::max(28.0f, settings_scrollbar_rect_.h * (float(kGameSettingsVisible) / float(kGameSettingCount)));
                            const float travel = std::max(1.0f, settings_scrollbar_rect_.h - thumb_h);
                            float t = std::clamp((my - scrollbar_grab_offset_ - settings_scrollbar_rect_.y) / travel, 0.0f, 1.0f);
                            int next_scroll = int(std::lround(t * float(max_scroll)));
                            if (next_scroll != settings_scroll_) {
                                settings_scroll_ = next_scroll;
                                sync_focus_to_settings_scroll();
                                dirty_ = true;
                            }
                            break;
                        }
                        if (dragging_controls_scrollbar_ && screen_ == Screen::Controls && controls_scrollbar_rect_.h > 1.0f) {
                            const int max_scroll = std::max(0, kControlRowCount - kControlsVisible);
                            const float thumb_h = std::max(28.0f, controls_scrollbar_rect_.h * (float(kControlsVisible) / float(kControlRowCount)));
                            const float travel = std::max(1.0f, controls_scrollbar_rect_.h - thumb_h);
                            float t = std::clamp((my - scrollbar_grab_offset_ - controls_scrollbar_rect_.y) / travel, 0.0f, 1.0f);
                            int next_scroll = int(std::lround(t * float(max_scroll)));
                            if (next_scroll != controls_scroll_) {
                                controls_scroll_ = next_scroll;
                                sync_focus_to_controls_scroll();
                                dirty_ = true;
                            }
                            break;
                        }
                        std::string new_hover;
                        for (auto it = hitboxes_.rbegin(); it != hitboxes_.rend(); ++it) {
                            if (it->contains(mx, my)) {
                                new_hover = it->hit_id;
                                if (!capturing_bind_ && editing_setting_id_.empty() && !it->row_id.empty() && focus_id_ != it->row_id) {
                                    focus_id_ = it->row_id;
                                    dirty_ = true;
                                }
                                break;
                            }
                        }
                        if (new_hover != hover_hit_id_) {
                            hover_hit_id_ = new_hover;
                            dirty_ = true;
                        }
                        break;
                    }
                    case SDL_MOUSEWHEEL:
                        if (!modal_open_ && !game_is_running() && ev.wheel.y != 0) {
                            if (screen_ == Screen::GameSettings && editing_setting_id_.empty()) {
                                int max_scroll = std::max(0, kGameSettingCount - kGameSettingsVisible);
                                int next_scroll = std::clamp(settings_scroll_ - ev.wheel.y, 0, max_scroll);
                                if (next_scroll != settings_scroll_) {
                                    settings_scroll_ = next_scroll;
                                    sync_focus_to_settings_scroll();
                                    dirty_ = true;
                                }
                            } else if (screen_ == Screen::Controls && !capturing_bind_) {
                                int max_scroll = std::max(0, kControlRowCount - kControlsVisible);
                                int next_scroll = std::clamp(controls_scroll_ - ev.wheel.y, 0, max_scroll);
                                if (next_scroll != controls_scroll_) {
                                    controls_scroll_ = next_scroll;
                                    sync_focus_to_controls_scroll();
                                    dirty_ = true;
                                }
                            }
                        }
                        break;
                    case SDL_MOUSEBUTTONUP:
                        if (ev.button.button == SDL_BUTTON_LEFT && (dragging_scrollbar_ || dragging_controls_scrollbar_)) {
                            dragging_scrollbar_ = false;
                            dragging_controls_scrollbar_ = false;
                            dirty_ = true;
                        }
                        break;
                    case SDL_MOUSEBUTTONDOWN:
                        if (ev.button.button == SDL_BUTTON_LEFT && !modal_open_ && !game_is_running()) {
                            auto [mx, my] = to_surface_coords(ev.button.x, ev.button.y);
                            if (!editing_setting_id_.empty()) {
                                std::string hit_target;
                                for (auto it = hitboxes_.rbegin(); it != hitboxes_.rend(); ++it) {
                                    if (it->enabled && it->contains(mx, my)) {
                                        hit_target = it->hit_id;
                                        break;
                                    }
                                }
                                if (hit_target == editing_setting_id_) {
                                    editing_select_all_ = false;
                                    editing_started_ms_ = SDL_GetTicks64();
                                    editing_caret_visible_ = true;
                                    dirty_ = true;
                                    break;
                                }
                                if (hit_target != "footer_save" && hit_target != "footer_cancel") {
                                    if (!commit_setting_edit()) cancel_setting_edit();
                                }
                            }
                            bool handled_click = false;
                            for (auto it = hitboxes_.rbegin(); it != hitboxes_.rend(); ++it) {
                                if (it->enabled && it->contains(mx, my)) {
                                    handled_click = true;
                                    if (it->hit_id == "gs_scrollbar" && settings_scrollbar_rect_.h > 1.0f) {
                                        dragging_scrollbar_ = true;
                                        const int max_scroll = std::max(0, kGameSettingCount - kGameSettingsVisible);
                                        const float thumb_h = std::max(28.0f, settings_scrollbar_rect_.h * (float(kGameSettingsVisible) / float(kGameSettingCount)));
                                        const float travel = std::max(1.0f, settings_scrollbar_rect_.h - thumb_h);
                                        const float thumb_y = settings_scrollbar_rect_.y + (max_scroll > 0 ? (float(settings_scroll_) / float(max_scroll)) * travel : 0.0f);
                                        if (my >= thumb_y && my <= thumb_y + thumb_h) {
                                            scrollbar_grab_offset_ = my - thumb_y;
                                        } else {
                                            scrollbar_grab_offset_ = thumb_h * 0.5f;
                                            float t = std::clamp((my - scrollbar_grab_offset_ - settings_scrollbar_rect_.y) / travel, 0.0f, 1.0f);
                                            settings_scroll_ = int(std::lround(t * float(max_scroll)));
                                            sync_focus_to_settings_scroll();
                                        }
                                        dirty_ = true;
                                        break;
                                    }
                                    if (it->hit_id == "ctrl_scrollbar" && controls_scrollbar_rect_.h > 1.0f) {
                                        dragging_controls_scrollbar_ = true;
                                        const int max_scroll = std::max(0, kControlRowCount - kControlsVisible);
                                        const float thumb_h = std::max(28.0f, controls_scrollbar_rect_.h * (float(kControlsVisible) / float(kControlRowCount)));
                                        const float travel = std::max(1.0f, controls_scrollbar_rect_.h - thumb_h);
                                        const float thumb_y = controls_scrollbar_rect_.y + (max_scroll > 0 ? (float(controls_scroll_) / float(max_scroll)) * travel : 0.0f);
                                        if (my >= thumb_y && my <= thumb_y + thumb_h) {
                                            scrollbar_grab_offset_ = my - thumb_y;
                                        } else {
                                            scrollbar_grab_offset_ = thumb_h * 0.5f;
                                            float t = std::clamp((my - scrollbar_grab_offset_ - controls_scrollbar_rect_.y) / travel, 0.0f, 1.0f);
                                            controls_scroll_ = int(std::lround(t * float(max_scroll)));
                                            sync_focus_to_controls_scroll();
                                        }
                                        dirty_ = true;
                                        break;
                                    }
                                    if (!it->row_id.empty()) focus_id_ = it->row_id;
                                    if (ev.button.clicks >= 2 && it->on_double_click) {
                                        input_mode_ = "keyboard";
                                        it->on_double_click();
                                    } else if (it->on_click) {
                                        it->on_click();
                                    }
                                    dirty_ = true;
                                    break;
                                }
                            }
                            if (!handled_click && capturing_bind_) {
                                capturing_bind_ = false;
                                capture_row_idx_ = -1;
                                controls_status_.clear();
                                dirty_ = true;
                            }
                        }
                        break;
                    case SDL_CONTROLLERDEVICEADDED: {
                        SDL_JoystickID jid = SDL_JoystickGetDeviceInstanceID(ev.cdevice.which);
                        bool already_open = std::any_of(controllers_.begin(), controllers_.end(), [jid](SDL_GameController* existing) {
                            return existing && SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(existing)) == jid;
                        });
                        if (!already_open) {
                            if (SDL_GameController* c = SDL_GameControllerOpen(ev.cdevice.which)) {
                                controllers_.push_back(c);
                            }
                        }
                        break;
                    }
                    case SDL_CONTROLLERDEVICEREMOVED: {
                        SDL_JoystickID jid = ev.cdevice.which;
                        controllers_.erase(
                            std::remove_if(controllers_.begin(), controllers_.end(), [jid](SDL_GameController* c) {
                                if (SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(c)) == jid) {
                                    SDL_GameControllerClose(c);
                                    return true;
                                }
                                return false;
                            }),
                            controllers_.end());
                        break;
                    }
                    case SDL_CONTROLLERBUTTONDOWN: {
                        if (!window_focused_ || game_is_running() || modal_open_) break;
                        SDL_GameController* c = SDL_GameControllerFromInstanceID(ev.cbutton.which);
                        std::string mode = controller_kind_from_sdl(c);
                        if (!editing_setting_id_.empty() && screen_ == Screen::GameSettings) {
                            if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_A) commit_setting_edit();
                            else if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_B) cancel_setting_edit();
                            break;
                        }
                        if (capturing_bind_ && screen_ == Screen::Controls && capture_slot_ == 2) {
                            PadInput pi = sdl_button_to_pad_input(ev.cbutton.button);
                            if (pi != PadInput::None) apply_captured_pad(pi);
                            break;
                        }
                        switch (ev.cbutton.button) {
                            case SDL_CONTROLLER_BUTTON_DPAD_UP:    handle_nav("up", mode); break;
                            case SDL_CONTROLLER_BUTTON_DPAD_DOWN:  handle_nav("down", mode); break;
                            case SDL_CONTROLLER_BUTTON_DPAD_LEFT:  handle_nav("left", mode); break;
                            case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: handle_nav("right", mode); break;
                            case SDL_CONTROLLER_BUTTON_A:          handle_nav("confirm", mode); break;
                            case SDL_CONTROLLER_BUTTON_B:          handle_nav("back", mode); break;
                            case SDL_CONTROLLER_BUTTON_X:          handle_nav("action_x", mode); break;
                            case SDL_CONTROLLER_BUTTON_Y:          handle_nav("action_y", mode); break;
                            case SDL_CONTROLLER_BUTTON_BACK:
                                if (screen_ == Screen::Main && !available_update_version_.empty()) {
                                    input_mode_ = mode;
                                    on_install_update();
                                }
                                break;
                            default: break;
                        }
                        break;
                    }
                    case SDL_CONTROLLERAXISMOTION: {
                        if (!window_focused_ || game_is_running() || modal_open_) break;
                        SDL_GameController* c = SDL_GameControllerFromInstanceID(ev.caxis.which);
                        std::string mode = controller_kind_from_sdl(c);
                        if (!editing_setting_id_.empty() && screen_ == Screen::GameSettings) break;
                        if (capturing_bind_ && screen_ == Screen::Controls && capture_slot_ == 2) {
                            PadInput pi = sdl_axis_to_pad_input(ev.caxis.axis, ev.caxis.value);
                            if (pi != PadInput::None) apply_captured_pad(pi);
                            break;
                        }
                        constexpr int kDead = 16000;
                        if (ev.caxis.axis == SDL_CONTROLLER_AXIS_LEFTY) {
                            int dir = ev.caxis.value < -kDead ? -1 : (ev.caxis.value > kDead ? 1 : 0);
                            if (dir != 0 && dir != last_axis_y_) handle_nav(dir < 0 ? "up" : "down", mode);
                            last_axis_y_ = dir;
                        } else if (ev.caxis.axis == SDL_CONTROLLER_AXIS_LEFTX) {
                            int dir = ev.caxis.value < -kDead ? -1 : (ev.caxis.value > kDead ? 1 : 0);
                            if (dir != 0 && dir != last_axis_x_) handle_nav(dir < 0 ? "left" : "right", mode);
                            last_axis_x_ = dir;
                        }
                        break;
                    }
                    default:
                        break;
                }
            } while (SDL_PollEvent(&ev));
        }

        if (!deferred_init_done_) {
            init_deferred_subsystems();
        }
        consume_async_discovery();
#ifdef _WIN32
        if (available_update_version_.empty()) {
            std::string nv = updater::newer_version();
            if (!nv.empty()) {
                available_update_version_ = std::move(nv);
                dirty_ = true;
            }
        }
#endif
        poll_active_game();
        if (game_is_running()) {
            const uint64_t elapsed = SDL_GetTicks64() - active_game_started_ms_;
            if (elapsed < 6000u) {
                if (window_visible_ && window_focused_) dirty_ = true;
            } else if (!running_steady_drawn_) {
                running_steady_drawn_ = true;
                dirty_ = true;  // Draw static "Running" frame once, then stay idle while polling exit
            }
        }

        if (!editing_setting_id_.empty() && !editing_select_all_ && window_visible_ && window_focused_) {
            const bool vis = (((SDL_GetTicks64() - editing_started_ms_) / 530u) % 2u) == 0u;
            if (vis != editing_caret_visible_) {
                editing_caret_visible_ = vis;
                dirty_ = true;
            }
        }
        if (dirty_ && running_) {
            render_frame();
        }
    }

    return 0;
}

int run_gui(const AppPaths& paths, const GuiOptions& opts) {
    LauncherUI ui(paths, opts);
    return ui.run();
}

}  // namespace gowc
