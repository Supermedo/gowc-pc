#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <optional>
#include <string>
#include <vector>

namespace gowc {

inline constexpr const char* kRequiredWindowsBinaries[] = {
    "gamesel.exe",
    "gow1.exe",
    "gow2.exe",
};

inline constexpr const char* kRequiredNativeBinaries[] = {
    "gow1",
    "gow2",
};

struct AppPaths {
    std::filesystem::path data_dir;
    std::filesystem::path config_dir;
    std::filesystem::path cache_dir;
    std::filesystem::path game_dir;
    std::filesystem::path prefix_dir;
    std::filesystem::path icons_dir;
    std::filesystem::path umu_dir;
    std::optional<std::filesystem::path> bundled_win_dir;
    std::optional<std::filesystem::path> bundled_native_dir;
    std::optional<std::filesystem::path> bundled_icons_dir;
    std::optional<std::filesystem::path> bundled_umu_dir;
    std::optional<std::filesystem::path> appimage_path;
    std::optional<std::filesystem::path> appdir;
    std::optional<std::filesystem::path> assets_dir;
    std::filesystem::path exe_dir;
};

struct SyncResult {
    bool ok = true;
    bool synced = false;
    bool native_synced = false;
    std::vector<std::string> files_copied;
    std::optional<std::string> bundled_version;
    std::optional<std::string> installed_version;
    std::optional<std::string> bundled_native_version;
    std::optional<std::string> installed_native_version;
    std::filesystem::path game_dir;
    bool has_binaries = false;
    bool has_native_binaries = false;
    std::string message;
};

std::filesystem::path get_executable_path();
std::filesystem::path get_home_dir();
AppPaths get_paths();

// Started by RecompLauncher (RECOMPLAUNCHER is set): it does the updates and the shortcuts, and only the bundled native
// games are used (no Proton).
bool under_recomplauncher();
// Where gow1 / gow2 are started from: game_dir, or the bundled folder itself under RecompLauncher (nothing is copied).
std::filesystem::path native_binary_dir(const AppPaths& paths);

// Linux <-> Wine Z:\ path conversion (pass-through on Windows or existing drive paths).
std::string linux_to_wine_path(const std::filesystem::path& p);
std::filesystem::path wine_to_linux_path(const std::string& raw);

// Platform-aware disc= formatting/parsing for gowc.ini.
std::string format_disc_path_for_ini(const std::filesystem::path& p);
std::filesystem::path parse_disc_path_from_ini(const std::string& raw, const std::filesystem::path& game_dir);

struct LauncherPrefs {
    bool native_migration_prompted = false;
    std::string preferred_runtime;  // "", "native", "proton", or compat_tool_id
};

bool has_windows_binaries(const std::filesystem::path& game_dir);
bool has_native_binaries(const std::filesystem::path& game_dir);
LauncherPrefs load_launcher_prefs(const std::filesystem::path& config_dir);
bool save_launcher_prefs(const std::filesystem::path& config_dir, const LauncherPrefs& prefs);
bool should_prompt_native_migration(const AppPaths& paths, const LauncherPrefs& prefs);
std::optional<std::filesystem::path> get_icon_path(const std::string& name, const AppPaths& paths);
std::optional<std::filesystem::path> get_asset_path(const std::string& rel_path, const AppPaths& paths);
std::string shorten_home_path(const std::filesystem::path& p);

// Fast low-level file I/O helpers (POSIX open/read/write/rename, Win32 CreateFileW/MoveFileExW).
bool read_file_to_string(
    const std::filesystem::path& src,
    std::string& out,
    size_t max_bytes = std::numeric_limits<size_t>::max());
bool read_file_to_bytes(
    const std::filesystem::path& src,
    std::vector<uint8_t>& out,
    size_t max_bytes = std::numeric_limits<size_t>::max());
bool write_file_bytes_direct(const std::filesystem::path& dst, const void* data, size_t size);

bool atomic_write_bytes(const std::filesystem::path& dst, const void* data, size_t size);
bool atomic_copy_file(const std::filesystem::path& src, const std::filesystem::path& dst);
SyncResult sync_bundled_files(const AppPaths& paths, bool force = false);

}  // namespace gowc
