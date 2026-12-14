#pragma once

#include "steam_art.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace gowc {

inline constexpr const char* kFlatpakSteamAppId = "com.valvesoftware.Steam";
inline constexpr const char* kGowTagName = "God of War Collection";
inline constexpr const char* kDefaultCompatTool = "proton_experimental";

// ---------------------------------------------------------------------------
// Lossless Binary VDF (shortcuts.vdf) data model
// ---------------------------------------------------------------------------
struct BvdfDict;

struct BvdfWString {
    std::u16string value;
};

struct BvdfColor {
    std::array<uint8_t, 4> rgba{0, 0, 0, 0};
};

using BvdfValue = std::variant<
    BvdfDict,
    std::string,
    int32_t,
    float,
    BvdfWString,
    BvdfColor,
    uint64_t,
    int64_t>;

struct BvdfDict {
    // Ordered vector of (key, value) preserves exact key order & lossless round-trip.
    std::vector<std::pair<std::string, BvdfValue>> entries;

    BvdfValue* find(const std::string& key);
    const BvdfValue* find(const std::string& key) const;
    BvdfValue* find_ci(const std::string& key);
    const BvdfValue* find_ci(const std::string& key) const;
    void set_canonical(const std::string& canonical_key, BvdfValue val);
};

// ---------------------------------------------------------------------------
// Lossless Text VDF (config.vdf / localconfig.vdf) data model
// ---------------------------------------------------------------------------
struct TvdfNode {
    std::string key;
    bool is_block = false;
    std::string scalar;
    std::vector<TvdfNode> children;
};

struct SteamUser {
    std::string account_id;
    std::string persona_name;
    std::filesystem::path userdata_dir;
    std::filesystem::path shortcuts_vdf;
};

struct SteamInstallation {
    std::filesystem::path root;
    bool is_flatpak = false;
    std::vector<SteamUser> users;
};

struct ShortcutResult {
    bool ok = false;
    std::string error;
    std::vector<std::string> added_or_updated;
    std::map<std::string, uint32_t> app_ids;
    std::filesystem::path shortcuts_vdf;
    std::optional<std::string> compat_tool_applied;
    std::string compat_tool_error;
    bool steam_running = false;
    std::vector<std::filesystem::path> artwork_files;
};

uint32_t compute_shortcut_appid(const std::string& exe, const std::string& app_name);

// Binary VDF codec (shortcuts.vdf)
std::optional<BvdfDict> parse_shortcuts_vdf(const std::vector<uint8_t>& data, std::string* err = nullptr);
std::vector<uint8_t> dump_shortcuts_vdf(const BvdfDict& root);

// Text VDF codec (config.vdf / loginusers.vdf / localconfig.vdf)
std::optional<std::vector<TvdfNode>> parse_text_vdf(const std::string& text, bool strict = false, std::string* err = nullptr);

// Steam discovery & process check
std::vector<SteamInstallation> detect_steam_installations(
    const std::optional<std::vector<std::pair<std::filesystem::path, bool>>>& search_roots = std::nullopt);
bool is_steam_running();

// CompatToolMapping updater in <steam_root>/config/config.vdf
bool set_compat_tools(const std::filesystem::path& steam_root, const std::map<uint32_t, std::string>& mappings);

// Create/update Non-Steam shortcuts, CompatToolMapping, and grid artwork.
ShortcutResult add_gow_shortcuts(
    const SteamInstallation& install,
    const SteamUser& user,
    const std::filesystem::path& game_dir,
    const std::string& mode,  // "separate", "launcher", "appimage", or "self"
    const std::optional<std::string>& compat_tool = std::nullopt,
    const std::optional<std::filesystem::path>& icons_dir = std::nullopt,
    const std::optional<std::filesystem::path>& disc_path = std::nullopt,
    bool allow_running = false,
    const std::optional<std::filesystem::path>& appimage_path = std::nullopt,
    bool install_artwork = true,
    bool native_linux = false);

}  // namespace gowc
