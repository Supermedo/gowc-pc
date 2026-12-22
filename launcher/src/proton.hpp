#pragma once

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace gowc {

inline constexpr const char* kProtonPlusFlatpakId = "com.vysp3r.ProtonPlus";
inline constexpr const char* kProtonPlusFlathubUrl = "https://flathub.org/apps/com.vysp3r.ProtonPlus";
inline constexpr const char* kNativeLinuxCompatId = "native-linux";

struct ProtonRunner {
    std::string name;
    std::string compat_tool_id;
    std::filesystem::path path;
    std::string kind;  // "proton-ge", "proton-cachyos", "proton-custom", "proton-steam", "umu", "native"
    bool recommended = false;
    std::string source;
    std::optional<std::filesystem::path> steam_root;
    bool is_flatpak = false;
};

struct ProtonPlusInfo {
    bool installed = false;
    std::vector<std::string> launch_cmd;
    std::string flathub_url = kProtonPlusFlathubUrl;
    std::string method = "not-installed";  // "flatpak", "native", "not-installed"
};

struct LaunchCommand {
    std::vector<std::string> argv;
    std::map<std::string, std::string> env;
    std::filesystem::path cwd;
};

// Environment cleanup (restores GOWC_ORIG_* and strips AppImage runtime paths).
std::map<std::string, std::string> clean_host_env(
    const std::optional<std::map<std::string, std::string>>& base_env = std::nullopt);

// Returns host directory needing STEAM_COMPAT_MOUNTS, or nullopt if visible by default.
std::optional<std::filesystem::path> needs_compat_mount(const std::optional<std::filesystem::path>& path);

// Runner classification and compat ID helpers.
std::pair<std::string, bool> classify_runner(
    const std::string& name,
    const std::string& compat_tool_id,
    const std::string& folder_name,
    bool is_custom);

std::string steam_proton_compat_id(const std::string& folder_name);

// Construct the built-in Native Linux runtime runner descriptor.
ProtonRunner make_native_linux_runner(const std::filesystem::path& game_dir);

// Detect and rank Proton runners (on Windows returns a single synthetic "Native Windows" runner).
// If steam_roots is provided on Linux, scans only those roots (useful for unit tests).
std::vector<ProtonRunner> detect_proton_runners(
    const std::optional<std::vector<std::filesystem::path>>& steam_roots = std::nullopt);

// Detect all launchable runtimes for game_dir: prepends Native Linux when native
// Linux binaries are present, alongside Proton runners when Windows binaries are also installed.
std::vector<ProtonRunner> detect_runtime_runners(
    const std::filesystem::path& game_dir,
    const std::optional<std::vector<std::filesystem::path>>& steam_roots = std::nullopt);

std::vector<ProtonRunner> filter_runners_for_steam(
    const std::vector<ProtonRunner>& runners,
    const std::filesystem::path& steam_root,
    bool is_flatpak = false);

std::optional<ProtonRunner> select_proton_runner(
    const std::vector<ProtonRunner>& runners,
    const std::string& requested = "");

std::optional<std::filesystem::path> detect_umu_run();
ProtonPlusInfo detect_protonplus();

LaunchCommand build_launch_command(
    const std::filesystem::path& exe_path,
    const ProtonRunner& runner,
    const std::filesystem::path& prefix_dir,
    const std::optional<std::filesystem::path>& steam_root = std::nullopt,
    const std::optional<std::filesystem::path>& umu_path = std::nullopt,
    const std::optional<std::filesystem::path>& disc_path = std::nullopt);

struct SpawnedProcess {
#ifdef _WIN32
    void* handle = nullptr;
#else
    int pid = -1;
#endif
    bool valid() const {
#ifdef _WIN32
        return handle != nullptr;
#else
        return pid > 0;
#endif
    }
};

// Spawn a game executable asynchronously and return a trackable process handle.
SpawnedProcess spawn_exe(
    const std::filesystem::path& exe_path,
    const ProtonRunner& runner,
    const std::filesystem::path& prefix_dir,
    const std::optional<std::filesystem::path>& disc_path = std::nullopt,
    const std::optional<std::filesystem::path>& log_path = std::nullopt);

// Non-blocking check whether a spawned process has exited. Returns true if exited (and fills exit_code).
bool poll_process(SpawnedProcess& proc, int* exit_code = nullptr);

// Release any OS handle held by proc without terminating the child.
void close_process_handle(SpawnedProcess& proc);

// Format an actionable user-facing error message when a launched game exits non-zero or crashes by signal.
std::string diagnose_launch_failure(
    const std::string& title,
    int exit_code,
    const std::optional<std::filesystem::path>& log_path,
    bool is_native = false);

// Spawn a game executable asynchronously or synchronously. Returns 0 on success (or child exit code when wait=true), -1 on launch error.
int launch_exe(
    const std::filesystem::path& exe_path,
    const ProtonRunner& runner,
    const std::filesystem::path& prefix_dir,
    bool wait = false,
    const std::optional<std::filesystem::path>& disc_path = std::nullopt,
    const std::optional<std::filesystem::path>& log_path = std::nullopt);

bool open_folder_in_file_manager(const std::filesystem::path& dir);
bool open_protonplus(const ProtonPlusInfo& info);

}  // namespace gowc
