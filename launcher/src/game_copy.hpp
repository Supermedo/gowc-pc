#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace gowc {

inline constexpr const char* kExpectedTitleId = "BCUS98229";

struct GameCopyLocation {
    std::filesystem::path root;
    bool is_iso = false;
    bool is_flat = false;
};

struct ValidationResult {
    bool ok = false;
    std::optional<GameCopyLocation> location;
    std::string problem;
    std::string title_id;
    std::string title;
    bool is_expected_region = true;
};

struct IsoExtent {
    uint64_t offset = 0;
    uint64_t size = 0;
};

struct IsoEntry {
    std::string name;
    bool is_dir = false;
    uint64_t size = 0;
    std::vector<IsoExtent> extents;
};

class IsoImage {
public:
    explicit IsoImage(std::filesystem::path file_path);
    ~IsoImage();

    IsoImage(IsoImage&& other) noexcept;
    IsoImage& operator=(IsoImage&& other) noexcept;
    IsoImage(const IsoImage&) = delete;
    IsoImage& operator=(const IsoImage&) = delete;

    std::pair<bool, std::string> open();
#ifndef _WIN32
    // Adopt an already-opened POSIX file descriptor (takes ownership).
    std::pair<bool, std::string> open_adopted_fd(int fd);
#endif
    const IsoEntry* find(const std::string& rel_path) const;
    const IsoEntry* find_sv(std::string_view rel_path) const;
    int64_t read_into(const IsoEntry& entry, uint8_t* dst, size_t max_bytes, uint64_t offset = 0) const;
    const std::string& last_error() const { return last_error_; }

private:
    struct DirCache {
        uint64_t extent_offset = 0;
        std::vector<IsoEntry> children;
    };

    void close_handle() noexcept;
    std::pair<bool, std::string> parse_open_handle();
    int64_t pread_raw(uint64_t offset, uint8_t* dst, size_t len) const;
    int64_t pread_bytes(uint64_t offset, uint8_t* dst, size_t len) const;
    const DirCache* load_dir(const IsoExtent& ex) const;

    std::filesystem::path file_path_;
#ifdef _WIN32
    void* fp_ = nullptr;
#else
    int fd_ = -1;
#endif
    uint64_t block_size_ = 2048;
    bool joliet_ = false;
    IsoEntry root_entry_;
    mutable uint64_t window_off_ = 0;
    mutable size_t window_len_ = 0;
    mutable uint8_t window_[32768];
    mutable std::vector<std::unique_ptr<DirCache>> dir_caches_;
    mutable size_t total_entries_ = 0;
    mutable std::string last_error_;
};

// Parse TITLE_ID and TITLE strings from a PS3 PARAM.SFO buffer.
std::pair<std::string, std::string> parse_sfo(const std::vector<uint8_t>& data);

// Check gow_i1080.gtf header: decrypted 1280x720 A8R8G8B8 texture (pitch 5120).
bool gtf_ok(const std::vector<uint8_t>& data);

// Validate a user-selected folder or .iso file against upstream game-copy rules.
ValidationResult validate_pick(const std::filesystem::path& pick);

// gowc.ini reading & atomic writing.
std::map<std::string, std::string> read_gowc_ini(const std::filesystem::path& game_dir);

std::optional<std::filesystem::path> get_configured_disc(
    const std::filesystem::path& game_dir,
    const std::function<std::filesystem::path(const std::string&)>& path_parser = nullptr);

std::optional<std::filesystem::path> save_gowc_ini(
    const std::filesystem::path& game_dir,
    const std::filesystem::path& disc_path,
    bool disable_builtin_updater = true,
    const std::function<std::string(const std::filesystem::path&)>& path_formatter = nullptr);

}  // namespace gowc
