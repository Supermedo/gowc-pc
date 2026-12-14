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

// Runtime Windows self-updater (no-ops on Linux, where Gear Lever + zsync handles updates)
void clean_old(const std::filesystem::path& game_dir);
void start_check(const std::filesystem::path& game_dir);
std::string newer_version();
// Downloads and installs the newer release over a native progress dialog; restarts on success.
// Returns true only if installation succeeded (process will usually ExitProcess(0) first).
bool install(const std::filesystem::path& game_dir, void* owner_hwnd, std::string* out_status = nullptr);

}  // namespace gowc::updater
