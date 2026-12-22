#include "game_copy.hpp"
#include "paths.hpp"
#include "proton.hpp"
#include "steam.hpp"
#include "ui.hpp"
#include "version.hpp"

#include <SDL.h>

#include <cstdio>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

std::string json_escape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (char c : s) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:   out.push_back(c); break;
        }
    }
    return out;
}

void print_help() {
    std::printf(
        "God of War Collection Launcher (C++20 / SDL2) v%s\n"
        "Usage: gowc-launcher [OPTIONS]\n\n"
        "Options:\n"
        "  --version                 Print launcher version and exit\n"
        "  --status [--json]         Show binaries, game copy, runtime, and Steam status\n"
        "  --sync [--force]          Sync bundled Native Linux / Windows binaries and icons\n"
        "  --setup <path>            Validate and configure a PS3 folder or .iso in gowc.ini\n"
        "  --launch [target]         Launch gow1, gow2, or gamesel (default: gow1 if native, else gamesel)\n"
        "  --native                  Force Native Linux runtime when launching\n"
        "  --proton <name>           Force Proton runner name or compat tool ID\n"
        "  --add-steam <mode>        Add Steam shortcuts (separate | launcher | appimage | self)\n"
        "  --smoke-test-gui          Render one GUI frame and exit 0\n"
        "  --screenshot <path>       Save rendered GUI frame to PNG\n"
        "  --screen <name>           Start on screen (main | onboarding | native-migration | options | settings | controls)\n"
        "  --size <WxH>              Initial window size (e.g. 960x600 or 3440x1440)\n"
        "  --demo-ready              Render Main Menu with enabled launch items\n"
        "  -h, --help                Show this help text\n",
        gowc::kAppVersion);
}

int cmd_status(const gowc::AppPaths& paths, bool as_json) {
    bool has_bins = gowc::has_windows_binaries(paths.game_dir);
    bool has_native = gowc::has_native_binaries(paths.game_dir);
    auto disc = gowc::get_configured_disc(paths.game_dir);
    std::optional<gowc::ValidationResult> val;
    if (disc) val = gowc::validate_pick(*disc);
    auto runners = gowc::detect_proton_runners();
    auto pp = gowc::detect_protonplus();
    auto umu = gowc::detect_umu_run();
    auto steam_installs = gowc::detect_steam_installations();
    bool steam_run = gowc::is_steam_running();
    const char* active_runtime = has_native ? "native" : (has_bins ? "proton" : "none");

    if (as_json) {
        std::string gdir = json_escape(paths.game_dir.string());
        std::string pdir = json_escape(paths.prefix_dir.string());
        std::string disc_json = disc ? ("\"" + json_escape(disc->string()) + "\"") : "null";
        std::string tid = json_escape(val ? val->title_id : "");
        std::string title = json_escape(val ? val->title : "");
        std::string umu_json = umu ? ("\"" + json_escape(umu->string()) + "\"") : "null";
        std::string bnative_json = paths.bundled_native_dir
                                       ? ("\"" + json_escape(paths.bundled_native_dir->string()) + "\"")
                                       : "null";

        std::printf(
            "{\n"
            "  \"version\": \"%s\",\n"
            "  \"game_dir\": \"%s\",\n"
            "  \"prefix_dir\": \"%s\",\n"
            "  \"has_native_binaries\": %s,\n"
            "  \"has_windows_binaries\": %s,\n"
            "  \"active_runtime\": \"%s\",\n"
            "  \"bundled_native_dir\": %s,\n"
            "  \"game_copy\": {\n"
            "    \"configured_path\": %s,\n"
            "    \"valid\": %s,\n"
            "    \"title_id\": \"%s\",\n"
            "    \"title\": \"%s\"\n"
            "  },\n"
            "  \"proton_runners_count\": %zu,\n"
            "  \"umu_run\": %s,\n"
            "  \"protonplus_installed\": %s,\n"
            "  \"steam_running\": %s,\n"
            "  \"steam_installations_count\": %zu\n"
            "}\n",
            gowc::kAppVersion,
            gdir.c_str(),
            pdir.c_str(),
            has_native ? "true" : "false",
            has_bins ? "true" : "false",
            active_runtime,
            bnative_json.c_str(),
            disc_json.c_str(),
            (val && val->ok) ? "true" : "false",
            tid.c_str(),
            title.c_str(),
            runners.size(),
            umu_json.c_str(),
            pp.installed ? "true" : "false",
            steam_run ? "true" : "false",
            steam_installs.size());
        return 0;
    }

    std::string appimg = paths.appimage_path ? paths.appimage_path->string() : "Not running from AppImage";
    std::string gdir = paths.game_dir.string();
    std::string pdir = paths.prefix_dir.string();
    std::printf(
        "God of War Collection v%s\n"
        "  AppImage:         %s\n"
        "  Game directory:   %s\n"
        "  Proton prefix:    %s\n"
        "  Native binaries:  %s\n"
        "  Windows binaries: %s\n",
        gowc::kAppVersion,
        appimg.c_str(),
        gdir.c_str(),
        pdir.c_str(),
        has_native ? "Ready" : "Missing",
        has_bins ? "Ready" : "Missing");

    if (!disc) {
        std::printf("  Game copy:        Not configured (run --setup <path>)\n");
    } else if (val && val->ok) {
        std::string ds = disc->string();
        std::string desc = val->title_id.empty() ? "Valid" : (val->title + " (" + val->title_id + ")");
        std::printf("  Game copy:        %s - %s\n", ds.c_str(), desc.c_str());
    } else {
        std::string ds = disc->string();
        const char* prob = val ? val->problem.c_str() : "unknown";
        std::printf("  Game copy:        %s - INVALID (%s)\n", ds.c_str(), prob);
    }

    if (has_native) {
        std::printf("  Default runtime:  Native Linux [Recommended]\n");
    }
    if (runners.empty()) {
        std::printf("  Proton runners:   None detected\n");
    } else {
        std::printf("  Proton runners:   %zu detected\n", runners.size());
        for (const auto& r : runners) {
            std::printf("    - %s%s (compat=%s, %s)\n",
                        r.name.c_str(),
                        r.recommended ? " [Recommended]" : "",
                        r.compat_tool_id.c_str(),
                        r.source.c_str());
        }
    }

    if (pp.installed) {
        std::printf("  ProtonPlus:       Installed (%s)\n", pp.method.c_str());
    } else {
        std::printf("  ProtonPlus:       Not installed\n");
    }

    if (steam_installs.empty()) {
        std::printf("  Steam:            Not detected\n");
    } else {
        std::printf("  Steam:            %zu installation(s), %s\n",
                    steam_installs.size(),
                    steam_run ? "running" : "not running");
        for (const auto& inst : steam_installs) {
            std::string root = inst.root.string();
            std::printf("    - [%s] %s — %zu user(s)\n",
                        inst.is_flatpak ? "Flatpak" : "Native",
                        root.c_str(),
                        inst.users.size());
        }
    }
    return 0;
}

}  // namespace

int main(int argc, char* argv[]) {
    bool flag_version = false;
    bool flag_status = false;
    bool flag_json = false;
    bool flag_sync = false;
    bool flag_force = false;
    bool flag_smoke = false;
    bool flag_demo_ready = false;
    bool flag_native = false;
    std::optional<std::string> setup_path;
    std::optional<std::string> launch_target;
    bool launch_target_explicit = false;
    std::optional<std::string> proton_req;
    std::optional<std::string> steam_mode;
    std::optional<fs::path> screenshot_path;
    std::optional<gowc::Screen> initial_screen;
    int initial_w = gowc::kWindowWidth;
    int initial_h = gowc::kWindowHeight;

    for (int i = 1; i < argc; ++i) {
        std::string a(argv[i]);
        if (a == "-h" || a == "--help") { print_help(); return 0; }
        else if (a == "--version") flag_version = true;
        else if (a == "--status") flag_status = true;
        else if (a == "--json") flag_json = true;
        else if (a == "--sync") flag_sync = true;
        else if (a == "--force") flag_force = true;
        else if (a == "--smoke-test-gui") flag_smoke = true;
        else if (a == "--demo-ready") flag_demo_ready = true;
        else if (a == "--native") flag_native = true;
        else if (a == "--setup" && i + 1 < argc) setup_path = argv[++i];
        else if (a == "--proton" && i + 1 < argc) proton_req = argv[++i];
        else if (a == "--add-steam" && i + 1 < argc) steam_mode = argv[++i];
        else if (a == "--screenshot" && i + 1 < argc) screenshot_path = fs::path(argv[++i]);
        else if (a == "--size" && i + 1 < argc) {
            std::string sz = argv[++i];
            int w = 0, h = 0;
            if (std::sscanf(sz.c_str(), "%dx%d", &w, &h) == 2 && w >= gowc::kMinWindowWidth && h >= gowc::kMinWindowHeight &&
                w <= 8192 && h <= 4320) {
                initial_w = w;
                initial_h = h;
            } else {
                std::fprintf(stderr, "Invalid --size value (expected WxH, e.g. 960x600): %s\n", sz.c_str());
                return 2;
            }
        } else if (a == "--screen" && i + 1 < argc) {
            std::string s = argv[++i];
            if (s == "main") initial_screen = gowc::Screen::Main;
            else if (s == "onboarding") initial_screen = gowc::Screen::Onboarding;
            else if (s == "onboarding-proton") initial_screen = gowc::Screen::OnboardingProton;
            else if (s == "native-migration") initial_screen = gowc::Screen::NativeMigration;
            else if (s == "options") initial_screen = gowc::Screen::Options;
            else if (s == "settings") initial_screen = gowc::Screen::GameSettings;
            else if (s == "controls") initial_screen = gowc::Screen::Controls;
        } else if (a == "--launch") {
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                launch_target = argv[++i];
                launch_target_explicit = true;
            } else {
                launch_target = "gamesel";
            }
        } else {
            std::fprintf(stderr, "Unknown argument: %s\n", a.c_str());
            return 2;
        }
    }

    if (flag_version) {
        std::printf("gowc-launcher %s\n", gowc::kAppVersion);
        return 0;
    }

    gowc::AppPaths paths = gowc::get_paths();

    if (flag_status) {
        return cmd_status(paths, flag_json);
    }

    if (flag_sync) {
        auto r = gowc::sync_bundled_files(paths, flag_force);
        std::printf("%s\n", r.message.c_str());
        return r.ok ? 0 : 1;
    }

    if (setup_path) {
        auto res = gowc::validate_pick(fs::path(*setup_path));
        if (!res.ok || !res.location) {
            std::fprintf(stderr, "Error: %s\n", res.problem.c_str());
            return 1;
        }
#ifdef _WIN32
        constexpr bool disable_updates = false;
#else
        constexpr bool disable_updates = true;
#endif
        auto ini = gowc::save_gowc_ini(paths.game_dir, res.location->root, disable_updates);
        if (!ini) {
            std::fprintf(stderr, "Error: Could not write gowc.ini to %s\n", paths.game_dir.string().c_str());
            return 1;
        }
        std::string root_str = res.location->root.string();
        std::string ini_str = ini->string();
        std::printf("Configured game copy: %s\nSaved configuration to: %s\n",
                    root_str.c_str(), ini_str.c_str());
        return 0;
    }

    if (launch_target) {
        auto sr = gowc::sync_bundled_files(paths, false);
        if (!sr.ok) {
            std::fprintf(stderr, "Error: %s\n", sr.message.c_str());
            return 1;
        }
        const bool has_native = gowc::has_native_binaries(paths.game_dir);
        const bool has_win = gowc::has_windows_binaries(paths.game_dir);
        const auto prefs = gowc::load_launcher_prefs(paths.config_dir);
        const bool prefer_proton = (!flag_native && !proton_req && has_win &&
                                    !prefs.preferred_runtime.empty() && prefs.preferred_runtime != "native");

        std::string target = *launch_target;
        if (!launch_target_explicit &&
            (flag_native || (has_native && !proton_req && !prefer_proton))) {
            target = "gow1";
        }
        if (target != "gow1" && target != "gow2" && target != "gamesel") {
            std::fprintf(stderr, "Error: Unknown launch target '%s' (expected gow1, gow2, or gamesel).\n", target.c_str());
            return 2;
        }

        const bool target_supports_native = (target == "gow1" || target == "gow2");
        const bool use_native = flag_native || (has_native && !proton_req && !prefer_proton && target_supports_native);

        auto disc = gowc::get_configured_disc(paths.game_dir);
        const fs::path log_file = paths.cache_dir / "last-launch.log";
        if (use_native) {
            if (!target_supports_native) {
                std::fprintf(stderr, "Error: Native Linux runtime supports 'gow1' or 'gow2' (not '%s').\n", target.c_str());
                return 1;
            }
            fs::path bin = paths.game_dir / target;
            if (!fs::is_regular_file(bin)) {
                std::string gdir = paths.game_dir.string();
                std::fprintf(stderr, "Error: Native binary %s not found in %s\n", target.c_str(), gdir.c_str());
                return 1;
            }
            auto runner = gowc::make_native_linux_runner(paths.game_dir);
            std::printf("Launching %s with %s...\n", target.c_str(), runner.name.c_str());
            int rc = gowc::launch_exe(bin, runner, paths.prefix_dir, true, disc, log_file);
            if (rc != 0) {
                std::string diag = gowc::diagnose_launch_failure(target, rc, log_file, true);
                std::fprintf(stderr, "Error: %s\n", diag.c_str());
            }
            return rc;
        }

        std::string exe_name = (target == "gow1") ? "gow1.exe"
                             : (target == "gow2") ? "gow2.exe"
                                                  : "gamesel.exe";
        fs::path exe = paths.game_dir / exe_name;
        if (!fs::is_regular_file(exe)) {
            std::string gdir = paths.game_dir.string();
            std::fprintf(stderr, "Error: %s not found in %s\n", exe_name.c_str(), gdir.c_str());
            return 1;
        }
        auto runners = gowc::detect_proton_runners();
        std::string requested_proton = proton_req.value_or("");
        if (requested_proton.empty() && !prefs.preferred_runtime.empty() &&
            prefs.preferred_runtime != "native" && prefs.preferred_runtime != "proton") {
            requested_proton = prefs.preferred_runtime;
        }
        auto runner = gowc::select_proton_runner(runners, requested_proton);
        if (!runner) {
            std::fprintf(stderr, "Error: No matching Proton runner found.\n");
            return 1;
        }
        std::printf("Launching %s with %s...\n", exe_name.c_str(), runner->name.c_str());
        int rc = gowc::launch_exe(exe, *runner, paths.prefix_dir, true, disc, log_file);
        if (rc != 0) {
            std::string diag = gowc::diagnose_launch_failure(exe_name, rc, log_file, false);
            std::fprintf(stderr, "Error: %s\n", diag.c_str());
        }
        return rc;
    }

    if (steam_mode) {
        auto installs = gowc::detect_steam_installations();
        if (installs.empty() || installs[0].users.empty()) {
            std::fprintf(stderr, "Error: No Steam installation or user detected.\n");
            return 1;
        }
        const auto prefs = gowc::load_launcher_prefs(paths.config_dir);
        const bool has_native = gowc::has_native_binaries(paths.game_dir);
        const bool has_win = gowc::has_windows_binaries(paths.game_dir);
        const bool prefer_proton = (!flag_native && !proton_req && has_win &&
                                    !prefs.preferred_runtime.empty() && prefs.preferred_runtime != "native");
        const bool use_native_steam = (*steam_mode == "separate") &&
                                      (flag_native || (!proton_req && !prefer_proton && has_native));
        std::optional<std::string> compat;
        if (!use_native_steam) {
            auto runners = gowc::detect_proton_runners();
            auto visible = gowc::filter_runners_for_steam(runners, installs[0].root, installs[0].is_flatpak);
            std::string req_compat = proton_req.value_or("");
            if (req_compat.empty() && !prefs.preferred_runtime.empty() &&
                prefs.preferred_runtime != "native" && prefs.preferred_runtime != "proton") {
                req_compat = prefs.preferred_runtime;
            }
            if (auto chosen = gowc::select_proton_runner(visible, req_compat)) {
                compat = chosen->compat_tool_id;
            } else if (!visible.empty()) {
                compat = visible.front().compat_tool_id;
            }
        }
        auto disc = gowc::get_configured_disc(paths.game_dir);
        std::optional<fs::path> self_or_appimage = (*steam_mode == "self")
                                                       ? std::optional<fs::path>(gowc::get_executable_path())
                                                       : paths.appimage_path;
        auto res = gowc::add_gow_shortcuts(installs[0], installs[0].users[0], paths.game_dir,
                                           *steam_mode, compat, paths.icons_dir, disc, false, self_or_appimage, true,
                                           use_native_steam);
        if (!res.ok) {
            std::fprintf(stderr, "Error: %s\n", res.error.c_str());
            return 1;
        }
        std::printf("Added/updated %zu Steam shortcut(s).\n", res.added_or_updated.size());
        return 0;
    }

    if (!flag_smoke) {
        // Sync bundled Windows binaries, umu-run, and icons into user data dirs on normal GUI launch.
        gowc::sync_bundled_files(paths, false);
    }

    gowc::GuiOptions gopts;
    gopts.smoke_test = flag_smoke;
    gopts.screenshot_path = screenshot_path;
    gopts.initial_screen = initial_screen;
    gopts.demo_ready = flag_demo_ready;
    gopts.initial_width = initial_w;
    gopts.initial_height = initial_h;
    return gowc::run_gui(paths, gopts);
}
