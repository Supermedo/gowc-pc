#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace gowc::updater {

struct ReleaseAsset {
    std::string name;
    std::string download_url;
    uint64_t size = 0;
    std::string sha256;  // lowercase hex; empty if GitHub omitted digest
};

struct ReleaseInfo {
    std::string version;  // tag without leading 'v'/'V'
    std::string page_url;
    ReleaseAsset game_zip;
    std::optional<ReleaseAsset> launcher_exe;
    std::optional<ReleaseAsset> appimage;         // Linux: God_of_War_Collection-<ver>-x86_64.AppImage
    std::optional<ReleaseAsset> appimage_sha256;  // its "<sha256>  <name>" file, when GitHub gives no digest
};

struct ZipFileEntry {
    std::string rel_path;  // '/'-separated relative path inside game folder
    std::string data;
};

// Pure cross-platform helpers (unit-tested on both Linux and Windows)
bool is_newer_version(std::string_view tag, std::string_view current);
bool is_safe_zip_rel_path(std::string_view rel);
uint32_t crc32_ieee(const uint8_t* data, size_t len);
std::optional<ReleaseInfo> parse_github_release_json(std::string_view json_text, std::string_view current_version);
bool unzip_release_archive(std::string_view zip_bytes, std::vector<ZipFileEntry>& out_files, std::string& out_error);

// Linux AppImage updates (pure helpers, unit-tested)
std::string sha256_hex(std::string_view data);                  // lowercase hex
bool is_release_download_url(std::string_view url);             // https://github.com/Supermedo/gowc-pc/releases/download/...
bool looks_like_appimage(std::string_view head);                // ELF with the AppImage type 2 mark ("AI" 2 at byte 8)
std::string parse_sha256_text(std::string_view text);           // the first word if it is 64 hex digits (lowercased)
bool is_appimage_extract_dir(std::string_view path);            // /.../appimage_extracted_<hex> (an unpacked run)

// Linux: the AppImage updates itself from the same GitHub releases. start_check() offers the release's AppImage
// when this launcher runs from an AppImage ($APPIMAGE) in a folder it can write to; begin_install() downloads it
// next to the old one in the background (curl, else wget), checks its size, its SHA-256 (GitHub's digest or the
// release's .sha256 file) and its AppImage header, and renames it over the old file (same path, so desktop entries
// and Steam shortcuts keep working). The UI then closes and main() calls exec_restart(), which starts the new
// AppImage in this same process. Off with GOWC_NO_UPDATE=1 or "appimage_updates=off" in gowc.ini (not "updates=off",
// which the launcher writes itself for the game picker under Wine); GOWC_UPDATE_URL=<url>
// reads another release description (a test aid; its download links are then not limited to GitHub).
// Unpacked runs (APPIMAGE_EXTRACT_AND_RUN=1, as Flatpak Steam does it): the AppImage runtime leaves each version's
// files in <tmp>/appimage_extracted_<hash> and never deletes them, so exec_restart() names the old folder in
// GOWC_PREVIOUS_APPDIR and the new version's clean_old() removes it.
struct InstallProgress {
    int stage = 0;  // 0 idle, 1 downloading, 2 checking, 3 installed (restart), 4 failed
    uint64_t got = 0;
    uint64_t total = 0;
    std::string error;
};
bool begin_install(std::string* out_error);
InstallProgress install_progress();
bool restart_pending();
void exec_restart(int argc, char** argv);  // returns only when the new AppImage could not be started

// Runtime self-updater: Windows replaces the game files from the zip; Linux (start_check, newer_version) offers
// the AppImage, installed with begin_install() above
void clean_old(const std::filesystem::path& game_dir);
void start_check(const std::filesystem::path& game_dir);
std::string newer_version();
// Downloads and installs the newer release over a native progress dialog; restarts on success.
// Returns true only if installation succeeded (process will usually ExitProcess(0) first).
bool install(const std::filesystem::path& game_dir, void* owner_hwnd, std::string* out_status = nullptr);

}  // namespace gowc::updater
