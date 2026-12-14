#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace gowc {

struct Rgba {
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    float a = 1.0f;
};

struct TextPalette {
    Rgba top;
    Rgba mid;
    Rgba bottom;
    Rgba edge;
    bool has_glow = false;
    Rgba glow{0, 0, 0, 0};
};

// Palettes harmonized with reference theme.py and src/platform/pc_ui.cpp
inline constexpr TextPalette kPaletteTitle{
    {0.99f, 0.96f, 0.85f, 1.0f},
    {0.89f, 0.74f, 0.45f, 1.0f},
    {0.62f, 0.43f, 0.19f, 1.0f},
    {0.08f, 0.04f, 0.01f, 1.0f},
    true,
    {0.96f, 0.76f, 0.36f, 0.18f},
};

inline constexpr TextPalette kPaletteGold{
    {0.98f, 0.88f, 0.60f, 1.0f},
    {0.84f, 0.61f, 0.27f, 1.0f},
    {0.56f, 0.34f, 0.12f, 1.0f},
    {0.09f, 0.04f, 0.01f, 1.0f},
    true,
    {0.92f, 0.64f, 0.24f, 0.12f},
};

inline constexpr TextPalette kPaletteSelected{
    {1.00f, 1.00f, 1.00f, 1.0f},
    {0.86f, 0.91f, 1.00f, 1.0f},
    {0.56f, 0.67f, 0.88f, 1.0f},
    {0.03f, 0.05f, 0.12f, 1.0f},
    true,
    {0.62f, 0.78f, 1.00f, 0.26f},
};

inline constexpr TextPalette kPaletteOptionLabel{
    {0.92f, 0.79f, 0.50f, 1.0f},
    {0.74f, 0.54f, 0.27f, 1.0f},
    {0.49f, 0.32f, 0.13f, 1.0f},
    {0.08f, 0.04f, 0.01f, 1.0f},
    false,
    {},
};

inline constexpr TextPalette kPaletteOptionValue{
    {0.90f, 0.91f, 0.94f, 1.0f},
    {0.74f, 0.77f, 0.84f, 1.0f},
    {0.52f, 0.57f, 0.67f, 1.0f},
    {0.04f, 0.05f, 0.09f, 1.0f},
    false,
    {},
};

inline constexpr TextPalette kPaletteAction{
    {0.96f, 0.86f, 0.60f, 1.0f},
    {0.79f, 0.58f, 0.28f, 1.0f},
    {0.54f, 0.35f, 0.14f, 1.0f},
    {0.08f, 0.04f, 0.01f, 1.0f},
    false,
    {},
};

inline constexpr TextPalette kPaletteKeyHint{
    {0.96f, 0.97f, 1.00f, 1.0f},
    {0.79f, 0.85f, 0.94f, 1.0f},
    {0.56f, 0.64f, 0.78f, 1.0f},
    {0.03f, 0.04f, 0.09f, 1.0f},
    false,
    {},
};

inline constexpr TextPalette kPaletteMuted{
    {0.80f, 0.76f, 0.69f, 1.0f},
    {0.66f, 0.61f, 0.54f, 1.0f},
    {0.50f, 0.46f, 0.40f, 1.0f},
    {0.04f, 0.03f, 0.02f, 1.0f},
    false,
    {},
};

inline constexpr TextPalette kPaletteDisabled{
    {0.64f, 0.58f, 0.50f, 1.0f},
    {0.48f, 0.43f, 0.37f, 1.0f},
    {0.33f, 0.29f, 0.25f, 1.0f},
    {0.04f, 0.03f, 0.02f, 1.0f},
    false,
    {},
};

inline constexpr TextPalette kPaletteWarn{
    {1.00f, 0.88f, 0.54f, 1.0f},
    {0.90f, 0.67f, 0.28f, 1.0f},
    {0.72f, 0.44f, 0.14f, 1.0f},
    {0.08f, 0.04f, 0.01f, 1.0f},
    false,
    {},
};

inline constexpr TextPalette kPaletteError{
    {1.00f, 0.66f, 0.58f, 1.0f},
    {0.92f, 0.40f, 0.34f, 1.0f},
    {0.68f, 0.20f, 0.16f, 1.0f},
    {0.09f, 0.02f, 0.02f, 1.0f},
    false,
    {},
};

struct RectF {
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;
};

enum class TextAlign {
    Left,
    Center,
    Right,
};

// Non-owning view over a 32-bit ARGB8888 / XRGB8888 pixel buffer (native uint32_t 0xAARRGGBB).
// Directly wraps SDL_GetWindowSurface() pixels with zero extra copy.
struct CanvasView {
    uint32_t* pixels = nullptr;
    int w = 0;
    int h = 0;
    int pitch_bytes = 0;

    bool valid() const { return pixels != nullptr && w > 0 && h > 0 && pitch_bytes >= w * 4; }
    uint32_t* row(int y) const {
        return reinterpret_cast<uint32_t*>(
            reinterpret_cast<uint8_t*>(pixels) + static_cast<size_t>(y) * static_cast<size_t>(pitch_bytes));
    }
};

// Owning 32-bit ARGB8888 image buffer (0xAARRGGBB in native endian).
struct Image {
    int w = 0;
    int h = 0;
    std::vector<uint32_t> pixels;

    Image() = default;
    Image(int width, int height, uint32_t fill = 0)
        : w(width > 0 ? width : 0),
          h(height > 0 ? height : 0),
          pixels(static_cast<size_t>(w) * static_cast<size_t>(h), fill) {}

    bool empty() const { return w <= 0 || h <= 0 || pixels.empty(); }
    void clear() {
        w = 0;
        h = 0;
        pixels.clear();
        pixels.shrink_to_fit();
    }

    CanvasView view() { return {pixels.data(), w, h, w * 4}; }
    CanvasView view() const { return {const_cast<uint32_t*>(pixels.data()), w, h, w * 4}; }
};

// Thread-safe TrueType font & rasterized glyph cache backed by stb_truetype (zero SDL2_ttf).
class FontCache {
public:
    FontCache();
    ~FontCache();

    FontCache(const FontCache&) = delete;
    FontCache& operator=(const FontCache&) = delete;

    // Zero-copy load of embedded Cinzel.ttf directly from .rodata.
    bool load_embedded_default();

    // Load TTF bytes from static/external memory (caller keeps memory alive).
    bool load_from_memory(const uint8_t* display_data, size_t display_size,
                          const uint8_t* body_data = nullptr, size_t body_size = 0);

    // Load TTF from disk (falls back to embedded Cinzel.ttf if missing).
    bool load_from_file(const std::filesystem::path& display_font,
                        const std::filesystem::path& body_font = {});

    void clear();
    bool ready() const;

    struct Impl;
    Impl* impl() const { return impl_.get(); }

private:
    std::unique_ptr<Impl> impl_;
};

// Image decode / encode / buffer helpers (zero SDL2_image; backed by stb_image + fpng).
Image decode_png_memory(const uint8_t* data, size_t size);
Image load_png_file(const std::filesystem::path& path);

// Fast PNG encoding via fpng.
// opaque == true writes 24-bit RGB PNG (ignores alpha byte — ideal for RGB888 window surfaces & opaque Steam art).
// opaque == false writes 32-bit RGBA PNG preserving alpha (e.g. transparent Steam logo).
bool encode_png_memory(CanvasView src, std::vector<uint8_t>& out_png, bool opaque = true);
bool save_png_file(CanvasView src, const std::filesystem::path& path, bool opaque = true);

void blit_copy(CanvasView dst, CanvasView src);

// Rendering primitives operating directly on a CanvasView (ARGB8888 / XRGB8888).
void draw_backdrop(CanvasView dst, CanvasView backdrop_img, float bias_x = 0.65f, float bias_y = 0.50f);
void draw_content_scrim(CanvasView dst, float center_alpha = 0.42f);
Image build_meander_pillar_image(int h, int strip_w = 28);
void draw_meander_pillars(CanvasView dst, CanvasView pillar_img);
void draw_active_row_aura(CanvasView dst, float x0, float x1, float cy, float half_h);
void draw_diamond_rule(CanvasView dst, float x0, float x1, float y,
                       bool diamond = true, bool crimson_tint = false, float alpha = 0.92f);
void draw_omega_cursor(CanvasView dst, float x, float cy, float size = 22.0f, float alpha = 1.0f);
void draw_option_arrow(CanvasView dst, float cx, float cy, bool left,
                       float size = 12.0f, bool active = false, bool hovered = false, bool enabled = true);
void draw_medallion_icon(CanvasView dst, CanvasView icon_img, float x, float y, float size, float alpha = 1.0f);
void draw_launch_progress_bar(CanvasView dst, float x0, float x1, float y, float height,
                              float phase, bool running_state);
RectF draw_vertical_scrollbar(CanvasView dst, float x, float y0, float y1, float width,
                              int total_items, int visible_items, int scroll_pos,
                              bool hovered = false, bool dragging = false);

std::pair<float, float> measure_gow_text(
    FontCache& fonts, const std::string& text, float px,
    bool small_caps = true, bool bold = true, float tracking = 0.04f, bool body = false);

std::string ellipsize_to_width(
    FontCache& fonts, const std::string& text, float px, float max_width,
    bool small_caps = false, bool bold = false, float tracking = 0.02f, bool body = false);

RectF draw_gow_text(
    CanvasView dst, FontCache& fonts, float x, float cy,
    const std::string& text, float px, const TextPalette& palette,
    TextAlign align = TextAlign::Left, bool small_caps = true, bool bold = true,
    float tracking = 0.04f, float alpha = 1.0f, float glow_boost = 1.0f, bool body = false);

float draw_wrapped_text(
    CanvasView dst, FontCache& fonts, float x, float y, float max_width,
    const std::string& text, float px, const Rgba& color, bool bold = false, float line_spacing = 0.36f);

enum class ActionIcon {
    None,
    Folder,
    Disc,
    Refresh,
    Steam,
    Launch,
    Settings,
    Reset,
};

void draw_action_icon(
    CanvasView dst, float cx, float cy, float size,
    ActionIcon icon, const TextPalette& palette, float alpha = 1.0f, float glow_boost = 0.0f);

RectF draw_engraved_action(
    CanvasView dst, FontCache& fonts, float x, float cy,
    const std::string& label, float px = 12.5f, bool hovered = false,
    bool emphasized = false, bool enabled = true, TextAlign align = TextAlign::Left,
    ActionIcon icon = ActionIcon::None);

RectF draw_inline_input_box(
    CanvasView dst, FontCache& fonts, float cx, float cy,
    float width, float height, const std::string& text, float font_px,
    bool select_all = false, bool show_caret = true, bool has_error = false);

float measure_stone_keycap_width(
    FontCache& fonts, const std::string& key_label, float height = 24.0f);

float draw_stone_keycap(
    CanvasView dst, FontCache& fonts, float x, float cy,
    const std::string& key_label, float height = 24.0f, bool hovered = false, bool enabled = true);

float draw_pad_button(
    CanvasView dst, FontCache& fonts, float x, float cy,
    const std::string& button, const std::string& controller_type,
    float diameter = 24.0f, bool hovered = false, bool enabled = true);

// Draw any PS3/Xbox controller input glyph (Cross..RsRight / A..RsRight) centered at (cx, cy).
RectF draw_pad_glyph_centered(
    CanvasView dst, FontCache& fonts, float cx, float cy,
    const std::string& glyph_id, const std::string& controller_type,
    float size = 25.0f, bool hovered = false, bool enabled = true);

}  // namespace gowc
