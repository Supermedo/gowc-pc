#include "steam_art.hpp"
#include "embedded_assets.hpp"
#include "paths.hpp"
#include "theme.hpp"
#include "util.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace fs = std::filesystem;

namespace gowc {
namespace {
using namespace gowc::util;

// Lazy process-wide cache ONLY populated when generate_steam_grid_artwork is called
// (zero memory overhead during normal GUI startup).
struct CachedIconEntry {
    Image decoded;
    std::vector<uint8_t> raw_png;  // Empty when backed by embedded asset
    const uint8_t* embedded_ptr = nullptr;
    size_t embedded_size = 0;

    const uint8_t* png_data() const { return embedded_ptr ? embedded_ptr : raw_png.data(); }
    size_t png_size() const { return embedded_ptr ? embedded_size : raw_png.size(); }
};

struct ArtAssetCache {
    std::mutex mtx;
    std::unordered_map<std::string, std::shared_ptr<const Image>> backdrops;
    std::unordered_map<std::string, std::shared_ptr<const CachedIconEntry>> icons;
    std::unordered_map<std::string, std::shared_ptr<FontCache>> fonts;

    std::shared_ptr<const Image> get_backdrop(const std::optional<fs::path>& path) {
        std::string key;
        bool use_file = false;
        if (path && !path->empty()) {
            std::error_code ec;
            if (fs::is_regular_file(*path, ec)) {
                key = path->string();
                use_file = true;
            }
        }
        {
            std::lock_guard<std::mutex> lk(mtx);
            if (auto it = backdrops.find(key); it != backdrops.end()) return it->second;
        }

        auto img = std::make_shared<Image>();
        if (use_file) {
            *img = load_png_file(*path);
        }
        if (img->empty()) {
            auto emb = embedded_backdrop_png();
            if (!emb.empty()) *img = decode_png_memory(emb.data, emb.size);
        }

        std::lock_guard<std::mutex> lk(mtx);
        auto [it, _] = backdrops.emplace(key, std::move(img));
        return it->second;
    }

    std::shared_ptr<const CachedIconEntry> get_icon(const std::optional<fs::path>& path, const std::string& app_name) {
        std::string key;
        bool use_file = false;
        if (path && !path->empty()) {
            std::error_code ec;
            if (fs::is_regular_file(*path, ec)) {
                key = "file:" + path->string();
                use_file = true;
            }
        }
        if (!use_file) {
            key = "emb:" + to_lower_ascii(app_name);
        }
        {
            std::lock_guard<std::mutex> lk(mtx);
            if (auto it = icons.find(key); it != icons.end()) return it->second;
        }

        auto entry = std::make_shared<CachedIconEntry>();
        if (use_file) {
            if (read_file_to_bytes(*path, entry->raw_png) && !entry->raw_png.empty()) {
                entry->decoded = decode_png_memory(entry->raw_png.data(), entry->raw_png.size());
            }
        }
        if (entry->decoded.empty()) {
            auto emb = embedded_icon_for_name(app_name.c_str());
            if (!emb.empty()) {
                entry->embedded_ptr = emb.data;
                entry->embedded_size = emb.size;
                entry->decoded = decode_png_memory(emb.data, emb.size);
            }
        }

        std::lock_guard<std::mutex> lk(mtx);
        auto [it, _] = icons.emplace(key, std::move(entry));
        return it->second;
    }

    std::shared_ptr<FontCache> get_font(const std::optional<fs::path>& path) {
        std::string key;
        bool use_file = false;
        if (path && !path->empty()) {
            std::error_code ec;
            if (fs::is_regular_file(*path, ec)) {
                key = path->string();
                use_file = true;
            }
        }
        {
            std::lock_guard<std::mutex> lk(mtx);
            if (auto it = fonts.find(key); it != fonts.end()) return it->second;
        }

        auto fc = std::make_shared<FontCache>();
        if (use_file) {
            fc->load_from_file(*path);
        } else {
            fc->load_embedded_default();
        }

        std::lock_guard<std::mutex> lk(mtx);
        auto [it, _] = fonts.emplace(key, std::move(fc));
        return it->second;
    }
};

ArtAssetCache& art_cache() {
    static ArtAssetCache cache;
    return cache;
}

}  // namespace

std::vector<fs::path> generate_steam_grid_artwork(
    const fs::path& grid_dir,
    uint32_t app_id,
    const std::string& app_name,
    const std::optional<fs::path>& icon_path,
    const std::optional<fs::path>& backdrop_path,
    const std::optional<fs::path>& font_path) {
    std::error_code ec;
    fs::create_directories(grid_dir, ec);

    auto& cache = art_cache();
    auto backdrop_img = cache.get_backdrop(backdrop_path);
    auto icon_entry = cache.get_icon(icon_path, app_name);
    auto fonts = cache.get_font(font_path);

    const CanvasView backdrop_view = (backdrop_img && !backdrop_img->empty()) ? backdrop_img->view() : CanvasView{};
    const CanvasView icon_view = (icon_entry && !icon_entry->decoded.empty()) ? icon_entry->decoded.view() : CanvasView{};

    const std::string low = to_lower_ascii(app_name);
    const bool crimson = (low == "god of war");
    const std::string primary = (low == "god of war collection") ? "God of War" : app_name;
    const std::string subtitle = (low == "god of war collection") ? "COLLECTION" : "";
    const std::string id_str = std::to_string(app_id);

    const fs::path p_portrait = grid_dir / (id_str + "p.png");
    const fs::path p_wide     = grid_dir / (id_str + ".png");
    const fs::path p_hero     = grid_dir / (id_str + "_hero.png");
    const fs::path p_logo     = grid_dir / (id_str + "_logo.png");
    const fs::path p_icon     = grid_dir / (id_str + "_icon.png");

    // Preserve user-customized Steam artwork in any image format (png/jpg/jpeg/webp).
    auto slot_exists = [&](const std::string& stem) -> bool {
        static constexpr const char* kExts[] = {".png", ".jpg", ".jpeg", ".webp"};
        std::error_code st_ec;
        for (const char* ext : kExts) {
            if (fs::is_regular_file(grid_dir / (stem + ext), st_ec)) return true;
        }
        return false;
    };

    const bool need_portrait = !slot_exists(id_str + "p");
    const bool need_wide     = !slot_exists(id_str);
    const bool need_hero     = !slot_exists(id_str + "_hero");
    const bool need_logo     = !slot_exists(id_str + "_logo");
    const bool need_icon     = !slot_exists(id_str + "_icon");

    if (!need_portrait && !need_wide && !need_hero && !need_logo && !need_icon) {
        return {};
    }

    bool ok_portrait = false;
    bool ok_wide = false;
    bool ok_hero = false;
    bool ok_logo = false;
    bool ok_icon = false;

    // 1. Hero Banner (1920x620, opaque RGB) — largest canvas launched first on worker thread
    std::thread t_hero;
    if (need_hero) {
        t_hero = std::thread([&]() {
            Image canvas(1920, 620, 0xFF0B0908u);
            CanvasView v = canvas.view();
            draw_backdrop(v, backdrop_view, 0.65f, 0.45f);
            draw_diamond_rule(v, 80.0f, 1840.0f, 578.0f, true, crimson, 0.70f);
            ok_hero = save_png_file(v, p_hero, true);
        });
    }

    // 2. Portrait Capsule (600x900, opaque RGB)
    std::thread t_portrait;
    if (need_portrait) {
        t_portrait = std::thread([&]() {
            Image canvas(600, 900, 0xFF0B0908u);
            CanvasView v = canvas.view();
            draw_backdrop(v, backdrop_view, 0.58f, 0.50f);
            draw_content_scrim(v, 0.25f);
            if (icon_view.valid()) draw_medallion_icon(v, icon_view, 190.0f, 160.0f, 220.0f, 1.0f);
            draw_diamond_rule(v, 64.0f, 536.0f, 470.0f, true, crimson, 0.92f);
            draw_gow_text(v, *fonts, 300.0f, 540.0f, primary, 46.0f, kPaletteTitle,
                          TextAlign::Center, true, true, 0.05f);
            if (!subtitle.empty()) {
                draw_gow_text(v, *fonts, 300.0f, 606.0f, subtitle, 24.0f, kPaletteGold,
                              TextAlign::Center, true, true, 0.14f);
            }
            draw_diamond_rule(v, 110.0f, 490.0f, 670.0f, false, crimson, 0.72f);
            ok_portrait = save_png_file(v, p_portrait, true);
        });
    }

    // 3. Wide Capsule (920x430, opaque RGB)
    std::thread t_wide;
    if (need_wide) {
        t_wide = std::thread([&]() {
            Image canvas(920, 430, 0xFF0B0908u);
            CanvasView v = canvas.view();
            draw_backdrop(v, backdrop_view, 0.65f, 0.50f);
            draw_content_scrim(v, 0.30f);
            if (icon_view.valid()) draw_medallion_icon(v, icon_view, 72.0f, 130.0f, 170.0f, 1.0f);
            const float tx = icon_view.valid() ? 276.0f : 84.0f;
            draw_gow_text(v, *fonts, tx, subtitle.empty() ? 205.0f : 185.0f, primary, 48.0f, kPaletteTitle,
                          TextAlign::Left, true, true, 0.05f);
            if (!subtitle.empty()) {
                draw_gow_text(v, *fonts, tx + 4.0f, 245.0f, subtitle, 24.0f, kPaletteGold,
                              TextAlign::Left, true, true, 0.14f);
            }
            draw_diamond_rule(v, tx, 840.0f, 290.0f, true, crimson, 0.88f);
            ok_wide = save_png_file(v, p_wide, true);
        });
    }

    // 4. Transparent Logo (800x260, RGBA) + 5. Icon copy (256x256) on calling thread
    if (need_logo) {
        Image canvas(800, 260, 0x00000000u);
        CanvasView v = canvas.view();
        draw_gow_text(v, *fonts, 400.0f, subtitle.empty() ? 120.0f : 96.0f, primary, 58.0f, kPaletteTitle,
                      TextAlign::Center, true, true, 0.06f);
        if (!subtitle.empty()) {
            draw_diamond_rule(v, 140.0f, 660.0f, 152.0f, true, crimson, 0.90f);
            draw_gow_text(v, *fonts, 400.0f, 198.0f, subtitle, 28.0f, kPaletteGold,
                          TextAlign::Center, true, true, 0.16f);
        }
        ok_logo = save_png_file(v, p_logo, false);
    }

    if (need_icon && icon_entry && icon_entry->png_data() && icon_entry->png_size() > 0) {
        ok_icon = write_file_bytes_direct(p_icon, icon_entry->png_data(), icon_entry->png_size());
    }

    if (t_hero.joinable()) t_hero.join();
    if (t_portrait.joinable()) t_portrait.join();
    if (t_wide.joinable()) t_wide.join();

    std::vector<fs::path> written;
    written.reserve(5);
    if (ok_portrait) written.push_back(p_portrait);
    if (ok_wide)     written.push_back(p_wide);
    if (ok_hero)     written.push_back(p_hero);
    if (ok_logo)     written.push_back(p_logo);
    if (ok_icon)     written.push_back(p_icon);
    return written;
}

}  // namespace gowc
