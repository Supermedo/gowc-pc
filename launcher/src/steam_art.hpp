#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace gowc {

// Steam grid artwork PNG generator (600x900, 920x430, 1920x620, 800x260, 256x256).
// Renders canvases in parallel using cached decoded assets & fast fpng compression.
std::vector<std::filesystem::path> generate_steam_grid_artwork(
    const std::filesystem::path& grid_dir,
    uint32_t app_id,
    const std::string& app_name,
    const std::optional<std::filesystem::path>& icon_path = std::nullopt,
    const std::optional<std::filesystem::path>& backdrop_path = std::nullopt,
    const std::optional<std::filesystem::path>& font_path = std::nullopt);

}  // namespace gowc
