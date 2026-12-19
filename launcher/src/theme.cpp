#include "theme.hpp"
#include "embedded_assets.hpp"
#include "paths.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <shared_mutex>
#include <unordered_map>
#include <vector>

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wall"
#pragma GCC diagnostic ignored "-Wextra"
#pragma GCC diagnostic ignored "-Wpedantic"
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wunused-value"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#pragma GCC diagnostic ignored "-Wimplicit-fallthrough"
#endif

#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STBI_NO_LINEAR
#define STBI_NO_HDR
#define STBI_NO_FAILURE_STRINGS
#define STB_IMAGE_IMPLEMENTATION
#include "../third_party/stb_image.h"

#define STB_TRUETYPE_IMPLEMENTATION
#include "../third_party/stb_truetype.h"

#include "../third_party/fpng.h"

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif

namespace gowc {
namespace {

constexpr float kPi = 3.14159265358979323846f;

std::once_flag g_fpng_init_once;
inline void ensure_fpng_init() {
    std::call_once(g_fpng_init_once, []() { fpng::fpng_init(); });
}

inline float clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

inline uint8_t f_to_u8(float v) {
    if (v <= 0.0f) return 0;
    if (v >= 1.0f) return 255;
    return static_cast<uint8_t>(v * 255.0f + 0.5f);
}

inline Rgba mix(const Rgba& a, const Rgba& b, float t) {
    t = clamp01(t);
    return {
        a.r + (b.r - a.r) * t,
        a.g + (b.g - a.g) * t,
        a.b + (b.b - a.b) * t,
        a.a + (b.a - a.a) * t,
    };
}

inline Rgba grad3(const Rgba& c0, const Rgba& c1, const Rgba& c2, float t, float mid = 0.46f) {
    t = clamp01(t);
    if (t <= mid) return mix(c0, c1, mid > 0.0f ? t / mid : 0.0f);
    return mix(c1, c2, mid < 1.0f ? (t - mid) / (1.0f - mid) : 1.0f);
}

// Fast exact division by 255 for x in [0..65025]: round(x / 255.0).
inline uint32_t div255(uint32_t x) {
    return ((x + 128u) * 257u) >> 16;
}

// Porter-Duff source-over onto ARGB8888 (0xAARRGGBB in native endian) with integer math.
inline void blend_px_u8(uint32_t& px, uint32_t sr, uint32_t sg, uint32_t sb, uint32_t sa) {
    if (sa == 0) return;
    if (sa >= 255u) {
        px = 0xFF000000u | (sr << 16) | (sg << 8) | sb;
        return;
    }
    const uint32_t inv = 255u - sa;
    const uint32_t d = px;
    const uint32_t db = d & 0xFFu;
    const uint32_t dg = (d >> 8) & 0xFFu;
    const uint32_t dr = (d >> 16) & 0xFFu;
    const uint32_t da = (d >> 24) & 0xFFu;

    const uint32_t nr = div255(sr * sa + dr * inv);
    const uint32_t ng = div255(sg * sa + dg * inv);
    const uint32_t nb = div255(sb * sa + db * inv);
    const uint32_t na = div255(255u * sa + da * inv);
    px = (na << 24) | (nr << 16) | (ng << 8) | nb;
}

inline void put_px_u8(CanvasView dst, int x, int y, uint32_t sr, uint32_t sg, uint32_t sb, uint32_t sa) {
    if (x < 0 || y < 0 || x >= dst.w || y >= dst.h || sa == 0) return;
    blend_px_u8(dst.row(y)[x], sr, sg, sb, sa);
}

inline void put_px(CanvasView dst, int x, int y, const Rgba& col, float cov = 1.0f) {
    if (x < 0 || y < 0 || x >= dst.w || y >= dst.h) return;
    const uint32_t sa = f_to_u8(col.a * cov);
    if (sa == 0) return;
    blend_px_u8(dst.row(y)[x], f_to_u8(col.r), f_to_u8(col.g), f_to_u8(col.b), sa);
}

inline void fill_rect_alpha(CanvasView dst, float x0, float y0, float w, float h, const Rgba& col) {
    const int ix0 = std::max(0, int(std::floor(x0)));
    const int iy0 = std::max(0, int(std::floor(y0)));
    const int ix1 = std::min(dst.w, int(std::ceil(x0 + w)));
    const int iy1 = std::min(dst.h, int(std::ceil(y0 + h)));
    const uint32_t sr = f_to_u8(col.r);
    const uint32_t sg = f_to_u8(col.g);
    const uint32_t sb = f_to_u8(col.b);
    const uint32_t sa = f_to_u8(col.a);
    if (sa == 0 || ix0 >= ix1 || iy0 >= iy1) return;
    for (int y = iy0; y < iy1; ++y) {
        uint32_t* row = dst.row(y);
        for (int x = ix0; x < ix1; ++x) {
            blend_px_u8(row[x], sr, sg, sb, sa);
        }
    }
}

inline float sd_rbox(float x, float y, float hw, float hh, float r) {
    float qx = std::fabs(x) - hw + r;
    float qy = std::fabs(y) - hh + r;
    float ox = std::max(qx, 0.0f);
    float oy = std::max(qy, 0.0f);
    return std::sqrt(ox * ox + oy * oy) + std::min(std::max(qx, qy), 0.0f) - r;
}

inline float sd_segment(float px, float py, float ax, float ay, float bx, float by) {
    float pax = px - ax, pay = py - ay;
    float bax = bx - ax, bay = by - ay;
    float denom = bax * bax + bay * bay;
    float h = denom > 1e-6f ? clamp01((pax * bax + pay * bay) / denom) : 0.0f;
    float dx = pax - bax * h;
    float dy = pay - bay * h;
    return std::sqrt(dx * dx + dy * dy);
}

inline float sd_triangle(float px, float py, float x0, float y0, float x1, float y1, float x2, float y2) {
    float e0x = x1 - x0, e0y = y1 - y0;
    float e1x = x2 - x1, e1y = y2 - y1;
    float e2x = x0 - x2, e2y = y0 - y2;

    float d0 = sd_segment(px, py, x0, y0, x1, y1);
    float d1 = sd_segment(px, py, x1, y1, x2, y2);
    float d2 = sd_segment(px, py, x2, y2, x0, y0);
    float dist = std::min({d0, d1, d2});

    float c0 = e0x * (py - y0) - e0y * (px - x0);
    float c1 = e1x * (py - y1) - e1y * (px - x1);
    float c2 = e2x * (py - y2) - e2y * (px - x2);
    bool inside = (c0 >= 0 && c1 >= 0 && c2 >= 0) || (c0 <= 0 && c1 <= 0 && c2 <= 0);
    return inside ? -dist : dist;
}

bool read_file_bytes(const std::filesystem::path& path, std::vector<uint8_t>& out) {
    out.clear();
#ifdef _WIN32
    std::FILE* fp = ::_wfopen(path.c_str(), L"rb");
#else
    std::FILE* fp = std::fopen(path.c_str(), "rb");
#endif
    if (!fp) return false;
    if (std::fseek(fp, 0, SEEK_END) != 0) {
        std::fclose(fp);
        return false;
    }
    long sz = std::ftell(fp);
    if (sz <= 0) {
        std::fclose(fp);
        return false;
    }
    std::rewind(fp);
    out.resize(static_cast<size_t>(sz));
    size_t got = std::fread(out.data(), 1, out.size(), fp);
    std::fclose(fp);
    if (got != out.size()) {
        out.clear();
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------
// Glyph cache & UTF-8 text shaping
// ---------------------------------------------------------------------------
struct CachedGlyph {
    int w = 0;
    int h = 0;
    int xoff = 0;
    int yoff = 0;
    float advance = 0.0f;
    std::vector<uint8_t> bitmap;
};

struct FontFace {
    bool valid = false;
    stbtt_fontinfo info{};
    int ascent = 0;
    int descent = 0;
    int line_gap = 0;
};

inline uint32_t utf8_decode_next(const std::string& s, size_t& idx) {
    unsigned char c0 = static_cast<unsigned char>(s[idx]);
    if (c0 < 0x80u) {
        ++idx;
        return c0;
    }
    if ((c0 & 0xE0u) == 0xC0u && idx + 1 < s.size()) {
        uint32_t cp = ((c0 & 0x1Fu) << 6) | (static_cast<unsigned char>(s[idx + 1]) & 0x3Fu);
        idx += 2;
        return cp;
    }
    if ((c0 & 0xF0u) == 0xE0u && idx + 2 < s.size()) {
        uint32_t cp = ((c0 & 0x0Fu) << 12) |
                      ((static_cast<unsigned char>(s[idx + 1]) & 0x3Fu) << 6) |
                      (static_cast<unsigned char>(s[idx + 2]) & 0x3Fu);
        idx += 3;
        return cp;
    }
    if ((c0 & 0xF8u) == 0xF0u && idx + 3 < s.size()) {
        uint32_t cp = ((c0 & 0x07u) << 18) |
                      ((static_cast<unsigned char>(s[idx + 1]) & 0x3Fu) << 12) |
                      ((static_cast<unsigned char>(s[idx + 2]) & 0x3Fu) << 6) |
                      (static_cast<unsigned char>(s[idx + 3]) & 0x3Fu);
        idx += 4;
        return cp;
    }
    ++idx;
    return '?';
}

inline uint64_t make_glyph_key(uint32_t cp, int px, bool bold, bool body) {
    return (static_cast<uint64_t>(cp) << 20) |
           (static_cast<uint64_t>(static_cast<uint32_t>(px) & 0xFFFFu) << 4) |
           (bold ? 1u : 0u) | (body ? 2u : 0u);
}

}  // namespace

struct FontCache::Impl {
    std::vector<uint8_t> owned_display;
    std::vector<uint8_t> owned_body;
    FontFace display;
    FontFace body;

    mutable std::shared_mutex mtx;
    std::unordered_map<uint64_t, std::shared_ptr<const CachedGlyph>> glyphs;

    const FontFace* face_for(bool use_body) const {
        if (use_body && body.valid) return &body;
        if (display.valid) return &display;
        return nullptr;
    }

    static float scale_for_px(const FontFace& f, int px) {
        // Match FreeType/SDL2_ttf em-size scaling so Cinzel metrics match pixel-for-pixel.
        return stbtt_ScaleForMappingEmToPixels(&f.info, static_cast<float>(std::max(6, px)));
    }

    std::shared_ptr<const CachedGlyph> get_glyph(uint32_t cp, int px, bool bold, bool use_body) {
        const FontFace* face = face_for(use_body);
        if (!face) return nullptr;

        const bool actual_body = use_body && body.valid;
        const uint64_t key = make_glyph_key(cp, px, bold, actual_body);

        {
            std::shared_lock<std::shared_mutex> lk(mtx);
            if (auto it = glyphs.find(key); it != glyphs.end()) {
                return it->second;
            }
        }

        // Rasterize outside lock (stbtt_fontinfo is immutable & thread-safe).
        const float scale = scale_for_px(*face, px);
        int adv_unscaled = 0, lsb_unscaled = 0;
        stbtt_GetCodepointHMetrics(&face->info, static_cast<int>(cp), &adv_unscaled, &lsb_unscaled);

        auto g = std::make_shared<CachedGlyph>();
        const int bold_extra = bold ? (px >= 42 ? 2 : 1) : 0;
        g->advance = static_cast<float>(adv_unscaled) * scale + static_cast<float>(bold_extra) * 0.65f;

        int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        stbtt_GetCodepointBitmapBox(&face->info, static_cast<int>(cp), scale, scale, &x0, &y0, &x1, &y1);
        const int bw = x1 - x0;
        const int bh = y1 - y0;

        if (bw > 0 && bh > 0) {
            // Gamma-corrected stem boost LUT: sharpens light-on-dark serif strokes on sRGB displays
            // without thickening or muddying thin serifs.
            static const std::array<uint8_t, 256> kGammaLut = []() {
                std::array<uint8_t, 256> lut{};
                for (int i = 0; i < 256; ++i) {
                    float a = static_cast<float>(i) / 255.0f;
                    float g = std::pow(a, 0.78f);
                    int v = static_cast<int>(std::lround(g * 255.0f));
                    lut[static_cast<size_t>(i)] = static_cast<uint8_t>(std::clamp(v, 0, 255));
                }
                return lut;
            }();

            if (bold_extra == 0) {
                g->w = bw;
                g->h = bh;
                g->xoff = x0;
                g->yoff = y0;
                g->bitmap.resize(static_cast<size_t>(bw) * static_cast<size_t>(bh), 0);
                stbtt_MakeCodepointBitmap(&face->info, g->bitmap.data(), bw, bh, bw, scale, scale, static_cast<int>(cp));
                for (uint8_t& v : g->bitmap) v = kGammaLut[v];
            } else {
                // Crisp subpixel-weighted embolden (avoids blunt 2px box smearing on small/medium serifs).
                std::vector<uint8_t> raw(static_cast<size_t>(bw) * static_cast<size_t>(bh), 0);
                stbtt_MakeCodepointBitmap(&face->info, raw.data(), bw, bh, bw, scale, scale, static_cast<int>(cp));
                const int ew = bw + 1;
                g->w = ew;
                g->h = bh;
                g->xoff = x0;
                g->yoff = y0;
                g->bitmap.assign(static_cast<size_t>(ew) * static_cast<size_t>(bh), 0);
                const uint32_t w_shift = (px >= 36) ? 190u : 155u;  // 0.61..0.74x secondary stem weight
                for (int y = 0; y < bh; ++y) {
                    const uint8_t* srow = raw.data() + static_cast<size_t>(y) * static_cast<size_t>(bw);
                    uint8_t* drow = g->bitmap.data() + static_cast<size_t>(y) * static_cast<size_t>(ew);
                    for (int x = 0; x < ew; ++x) {
                        uint32_t c0 = (x < bw) ? srow[x] : 0u;
                        uint32_t c1 = (x > 0) ? ((static_cast<uint32_t>(srow[x - 1]) * w_shift) >> 8) : 0u;
                        uint32_t merged = c0 + c1 - ((c0 * c1) / 255u);
                        if (merged > 255u) merged = 255u;
                        drow[x] = kGammaLut[merged];
                    }
                }
            }
        }

        {
            std::unique_lock<std::shared_mutex> lk(mtx);
            auto [it, inserted] = glyphs.emplace(key, g);
            return it->second;
        }
    }

    float kern_advance(const FontFace& face, int px, uint32_t cp1, uint32_t cp2) const {
        if (cp1 == 0 || cp2 == 0) return 0.0f;
        int k = stbtt_GetCodepointKernAdvance(&face.info, static_cast<int>(cp1), static_cast<int>(cp2));
        return k ? static_cast<float>(k) * scale_for_px(face, px) : 0.0f;
    }
};

namespace {

struct ShapedItem {
    uint32_t cp = 0;
    int px = 16;
    bool is_big = true;
};

void shape_small_caps_codepoints(const std::string& text, float base_px, bool small_caps, std::vector<ShapedItem>& out) {
    out.clear();
    out.reserve(text.size());
    const int big_px = std::max(6, int(std::round(base_px)));
    const int small_px = std::max(6, int(std::round(base_px * 0.79f)));

    size_t idx = 0;
    while (idx < text.size()) {
        uint32_t cp = utf8_decode_next(text, idx);
        if (small_caps && cp >= 'a' && cp <= 'z') {
            out.push_back({cp - 32u, small_px, false});
        } else {
            out.push_back({cp, big_px, true});
        }
    }
}

struct AlphaMask {
    int w = 0;
    int h = 0;
    int ascent = 0;
    std::vector<uint8_t> cov;
};

AlphaMask render_text_mask(
    FontCache& fonts, const std::string& text, float px,
    bool small_caps, bool bold, float tracking, bool body) {
    AlphaMask out;
    auto* impl = fonts.impl();
    if (!impl || text.empty()) return out;
    const FontFace* face = impl->face_for(body);
    if (!face) return out;

    std::vector<ShapedItem> items;
    shape_small_caps_codepoints(text, px, small_caps, items);
    if (items.empty()) return out;

    const float extra_gap = px * tracking;
    const int big_px = std::max(6, int(std::round(px)));
    const float big_scale = FontCache::Impl::scale_for_px(*face, big_px);
    const int max_ascent = std::max(1, int(std::ceil(static_cast<float>(face->ascent) * big_scale)));
    const int max_descent = std::max(0, int(std::ceil(static_cast<float>(-face->descent) * big_scale)));

    struct PlacedGlyph {
        std::shared_ptr<const CachedGlyph> g;
        int x = 0;
    };
    std::vector<PlacedGlyph> placed;
    placed.reserve(items.size());

    float pen_x = 0.0f;
    int min_x = 0;
    int max_x = 0;
    uint32_t prev_cp = 0;
    int prev_px = 0;

    for (size_t i = 0; i < items.size(); ++i) {
        const auto& it = items[i];
        if (prev_cp != 0 && prev_px == it.px) {
            pen_x += impl->kern_advance(*face, it.px, prev_cp, it.cp);
        }
        auto g = impl->get_glyph(it.cp, it.px, bold, body);
        if (g) {
            const int gx = int(std::round(pen_x));
            if (g->w > 0 && g->h > 0) {
                min_x = std::min(min_x, gx + g->xoff);
                max_x = std::max(max_x, gx + g->xoff + g->w);
                placed.push_back({g, gx});
            }
            pen_x += g->advance;
            if (i + 1 < items.size()) pen_x += extra_gap;
        }
        prev_cp = it.cp;
        prev_px = it.px;
    }

    const int shift_x = (min_x < 0) ? -min_x : 0;
    const int total_w = std::max(1, std::max(int(std::ceil(pen_x)) + shift_x, max_x + shift_x));
    const int total_h = std::max(1, max_ascent + max_descent + 2);
    out.w = total_w;
    out.h = total_h;
    out.ascent = max_ascent;
    out.cov.assign(static_cast<size_t>(total_w) * static_cast<size_t>(total_h), 0);

    for (const auto& pg : placed) {
        const CachedGlyph& g = *pg.g;
        const int bx = pg.x + shift_x + g.xoff;
        const int by = max_ascent + g.yoff;
        for (int y = 0; y < g.h; ++y) {
            const int ty = by + y;
            if (ty < 0 || ty >= total_h) continue;
            const uint8_t* srow = g.bitmap.data() + static_cast<size_t>(y) * static_cast<size_t>(g.w);
            uint8_t* drow = out.cov.data() + static_cast<size_t>(ty) * static_cast<size_t>(total_w);
            for (int x = 0; x < g.w; ++x) {
                const int tx = bx + x;
                if (tx < 0 || tx >= total_w) continue;
                if (srow[x] > drow[tx]) drow[tx] = srow[x];
            }
        }
    }
    return out;
}

// Fast uint8_t dilation on padded mask (no floats, no inner bounds checks).
std::vector<uint8_t> dilate_mask_u8(const AlphaMask& m, int radius, int pad) {
    const int rw = m.w + pad * 2;
    const int rh = m.h + pad * 2;
    std::vector<uint8_t> out(static_cast<size_t>(rw) * static_cast<size_t>(rh), 0);
    if (m.w <= 0 || m.h <= 0) return out;

    if (radius <= 0) {
        for (int y = 0; y < m.h; ++y) {
            std::memcpy(out.data() + static_cast<size_t>(y + pad) * static_cast<size_t>(rw) + static_cast<size_t>(pad),
                        m.cov.data() + static_cast<size_t>(y) * static_cast<size_t>(m.w),
                        static_cast<size_t>(m.w));
        }
        return out;
    }

    if (radius == 1) {
        // Separable 3x3 max filter: exact match for dx*dx + dy*dy <= 2!
        std::vector<uint8_t> tmp(static_cast<size_t>(rw) * static_cast<size_t>(rh), 0);
        for (int y = 0; y < m.h; ++y) {
            const uint8_t* src = m.cov.data() + static_cast<size_t>(y) * static_cast<size_t>(m.w);
            uint8_t* dst = tmp.data() + static_cast<size_t>(y + pad) * static_cast<size_t>(rw) + static_cast<size_t>(pad);
            for (int x = 0; x < m.w; ++x) {
                const uint8_t v = src[x];
                if (v == 0) continue;
                if (v > dst[x - 1]) dst[x - 1] = v;
                if (v > dst[x])     dst[x]     = v;
                if (v > dst[x + 1]) dst[x + 1] = v;
            }
        }
        for (int y = pad - 1; y < pad + m.h + 1; ++y) {
            const uint8_t* r0 = tmp.data() + static_cast<size_t>(y - 1) * static_cast<size_t>(rw);
            const uint8_t* r1 = tmp.data() + static_cast<size_t>(y)     * static_cast<size_t>(rw);
            const uint8_t* r2 = tmp.data() + static_cast<size_t>(y + 1) * static_cast<size_t>(rw);
            uint8_t* drow = out.data() + static_cast<size_t>(y) * static_cast<size_t>(rw);
            const int x_end = pad + m.w + 1;
            for (int x = pad - 1; x < x_end; ++x) {
                drow[x] = std::max(r1[x], std::max(r0[x], r2[x]));
            }
        }
        return out;
    }

    // Circular disk dilation for radius 2..3 using row spans (zero per-pixel bounds checks since pad >= radius).
    struct RowSpan { int dy; int dx_max; };
    RowSpan spans[9];
    int nspans = 0;
    const int r2 = radius * radius + 1;
    for (int dy = -radius; dy <= radius; ++dy) {
        int dxm = 0;
        while ((dxm + 1) * (dxm + 1) + dy * dy <= r2) ++dxm;
        spans[nspans++] = {dy, dxm};
    }

    for (int y = 0; y < m.h; ++y) {
        const uint8_t* srow = m.cov.data() + static_cast<size_t>(y) * static_cast<size_t>(m.w);
        const int by = y + pad;
        for (int x = 0; x < m.w; ++x) {
            const uint8_t v = srow[x];
            if (v == 0) continue;
            const int bx = x + pad;
            for (int s = 0; s < nspans; ++s) {
                uint8_t* drow = out.data() + static_cast<size_t>(by + spans[s].dy) * static_cast<size_t>(rw);
                const int dxm = spans[s].dx_max;
                for (int dx = -dxm; dx <= dxm; ++dx) {
                    if (v > drow[bx + dx]) drow[bx + dx] = v;
                }
            }
        }
    }
    return out;
}

// Fast O(W*H) separable integer box blur outputting uint8_t mask.
std::vector<uint8_t> blur_mask_u8(const AlphaMask& m, int radius, int pad) {
    const int rw = m.w + pad * 2;
    const int rh = m.h + pad * 2;
    std::vector<uint8_t> out(static_cast<size_t>(rw) * static_cast<size_t>(rh), 0);
    if (radius <= 0 || m.w <= 0 || m.h <= 0) return out;

    std::vector<uint8_t> tmp(static_cast<size_t>(rw) * static_cast<size_t>(rh), 0);
    const uint32_t span = static_cast<uint32_t>(2 * radius + 1);
    const uint32_t inv_fp = (65536u + span / 2u) / span;

    // Horizontal pass
    for (int y = 0; y < m.h; ++y) {
        const uint8_t* srow = m.cov.data() + static_cast<size_t>(y) * static_cast<size_t>(m.w);
        uint8_t* drow = tmp.data() + static_cast<size_t>(y + pad) * static_cast<size_t>(rw);
        uint32_t sum = 0;
        for (int x = -pad; x < m.w + pad; ++x) {
            const int add_x = x + radius;
            const int rem_x = x - radius - 1;
            if (add_x >= 0 && add_x < m.w) sum += srow[add_x];
            if (rem_x >= 0 && rem_x < m.w) sum -= srow[rem_x];
            const int tx = x + pad;
            drow[tx] = static_cast<uint8_t>((sum * inv_fp + 32768u) >> 16);
        }
    }

    // Vertical pass (row-major traversal with column running sums for cache locality!)
    std::vector<uint32_t> col_sum(static_cast<size_t>(rw), 0);
    for (int y = 0; y <= std::min(radius, rh - 1); ++y) {
        const uint8_t* row = tmp.data() + static_cast<size_t>(y) * static_cast<size_t>(rw);
        for (int x = 0; x < rw; ++x) col_sum[static_cast<size_t>(x)] += row[x];
    }
    for (int y = 0; y < rh; ++y) {
        uint8_t* drow = out.data() + static_cast<size_t>(y) * static_cast<size_t>(rw);
        for (int x = 0; x < rw; ++x) {
            drow[x] = static_cast<uint8_t>((col_sum[static_cast<size_t>(x)] * inv_fp + 32768u) >> 16);
        }
        const int add_y = y + radius + 1;
        const int rem_y = y - radius;
        if (add_y < rh) {
            const uint8_t* arow = tmp.data() + static_cast<size_t>(add_y) * static_cast<size_t>(rw);
            for (int x = 0; x < rw; ++x) col_sum[static_cast<size_t>(x)] += arow[x];
        }
        if (rem_y >= 0) {
            const uint8_t* rrow = tmp.data() + static_cast<size_t>(rem_y) * static_cast<size_t>(rw);
            for (int x = 0; x < rw; ++x) col_sum[static_cast<size_t>(x)] -= rrow[x];
        }
    }
    return out;
}

void draw_rounded_box(CanvasView dst, float x, float y, float w, float h, float r,
                      const Rgba& top_col, const Rgba& bot_col) {
    float cx = x + w * 0.5f;
    float cy = y + h * 0.5f;
    float hw = w * 0.5f;
    float hh = h * 0.5f;
    r = std::min({r, hw, hh});
    int ix0 = std::max(0, int(std::floor(x - 1.5f)));
    int iy0 = std::max(0, int(std::floor(y - 1.5f)));
    int ix1 = std::min(dst.w, int(std::ceil(x + w + 1.5f)));
    int iy1 = std::min(dst.h, int(std::ceil(y + h + 1.5f)));
    for (int py = iy0; py < iy1; ++py) {
        float t = h > 0.0f ? clamp01((float(py) + 0.5f - y) / h) : 0.0f;
        Rgba col = mix(top_col, bot_col, t);
        const uint32_t sr = f_to_u8(col.r);
        const uint32_t sg = f_to_u8(col.g);
        const uint32_t sb = f_to_u8(col.b);
        const float dy = float(py) + 0.5f - cy;
        uint32_t* row = dst.row(py);
        for (int px = ix0; px < ix1; ++px) {
            float d = sd_rbox(float(px) + 0.5f - cx, dy, hw, hh, r);
            float cov = clamp01(0.5f - d);
            if (cov > 0.0f) {
                blend_px_u8(row[px], sr, sg, sb, f_to_u8(col.a * cov));
            }
        }
    }
}

void draw_circle_solid(CanvasView dst, float cx, float cy, float r, const Rgba& col) {
    int ix0 = std::max(0, int(std::floor(cx - r - 1.5f)));
    int iy0 = std::max(0, int(std::floor(cy - r - 1.5f)));
    int ix1 = std::min(dst.w, int(std::ceil(cx + r + 1.5f)));
    int iy1 = std::min(dst.h, int(std::ceil(cy + r + 1.5f)));
    const uint32_t sr = f_to_u8(col.r);
    const uint32_t sg = f_to_u8(col.g);
    const uint32_t sb = f_to_u8(col.b);
    const float r_out2 = (r + 1.0f) * (r + 1.0f);
    for (int py = iy0; py < iy1; ++py) {
        float dy = float(py) + 0.5f - cy;
        float dy2 = dy * dy;
        uint32_t* row = dst.row(py);
        for (int px = ix0; px < ix1; ++px) {
            float dx = float(px) + 0.5f - cx;
            float d2 = dx * dx + dy2;
            if (d2 > r_out2) continue;
            float cov = clamp01(0.5f - (std::sqrt(d2) - r));
            if (cov > 0.0f) blend_px_u8(row[px], sr, sg, sb, f_to_u8(col.a * cov));
        }
    }
}

void draw_circle_radial(CanvasView dst, float cx, float cy, float r,
                        float fx, float fy, const Rgba& inner, const Rgba& outer) {
    int ix0 = std::max(0, int(std::floor(cx - r - 1.5f)));
    int iy0 = std::max(0, int(std::floor(cy - r - 1.5f)));
    int ix1 = std::min(dst.w, int(std::ceil(cx + r + 1.5f)));
    int iy1 = std::min(dst.h, int(std::ceil(cy + r + 1.5f)));
    const float r_out2 = (r + 1.0f) * (r + 1.0f);
    const float inv_r = 1.0f / std::max(1.0f, r);
    const bool centered = (fx == cx && fy == cy);
    for (int py = iy0; py < iy1; ++py) {
        float dy = float(py) + 0.5f - cy;
        float dy2 = dy * dy;
        float fdy = float(py) + 0.5f - fy;
        float fdy2 = fdy * fdy;
        uint32_t* row = dst.row(py);
        for (int px = ix0; px < ix1; ++px) {
            float dx = float(px) + 0.5f - cx;
            float d2 = dx * dx + dy2;
            if (d2 > r_out2) continue;
            float dist = std::sqrt(d2);
            float cov = clamp01(0.5f - (dist - r));
            if (cov <= 0.0f) continue;
            float fdist = centered ? dist : std::sqrt((float(px) + 0.5f - fx) * (float(px) + 0.5f - fx) + fdy2);
            float t = clamp01(fdist * inv_r);
            Rgba c = mix(inner, outer, t);
            blend_px_u8(row[px], f_to_u8(c.r), f_to_u8(c.g), f_to_u8(c.b), f_to_u8(c.a * cov));
        }
    }
}

void draw_segment_aa(CanvasView dst, float x0, float y0, float x1, float y1, float half_w, const Rgba& col) {
    int ix0 = std::max(0, int(std::floor(std::min(x0, x1) - half_w - 2.0f)));
    int iy0 = std::max(0, int(std::floor(std::min(y0, y1) - half_w - 2.0f)));
    int ix1 = std::min(dst.w, int(std::ceil(std::max(x0, x1) + half_w + 2.0f)));
    int iy1 = std::min(dst.h, int(std::ceil(std::max(y0, y1) + half_w + 2.0f)));
    const uint32_t sr = f_to_u8(col.r);
    const uint32_t sg = f_to_u8(col.g);
    const uint32_t sb = f_to_u8(col.b);
    for (int py = iy0; py < iy1; ++py) {
        uint32_t* row = dst.row(py);
        const float fy = float(py) + 0.5f;
        for (int px = ix0; px < ix1; ++px) {
            float d = sd_segment(float(px) + 0.5f, fy, x0, y0, x1, y1) - half_w;
            float cov = clamp01(0.5f - d);
            if (cov > 0.0f) blend_px_u8(row[px], sr, sg, sb, f_to_u8(col.a * cov));
        }
    }
}

// Fast fixed-point bilinear blit (integer math in inner X loop).
void blit_bilinear(CanvasView dst, CanvasView src, float ox, float oy, float dw, float dh, float alpha = 1.0f) {
    if (!dst.valid() || !src.valid() || dw <= 0.0f || dh <= 0.0f) return;
    const int ix0 = std::max(0, int(std::floor(ox)));
    const int iy0 = std::max(0, int(std::floor(oy)));
    const int ix1 = std::min(dst.w, int(std::ceil(ox + dw)));
    const int iy1 = std::min(dst.h, int(std::ceil(oy + dh)));
    if (ix0 >= ix1 || iy0 >= iy1) return;

    const int sw = src.w;
    const int sh = src.h;
    const int sw1 = sw - 1;
    const int sh1 = sh - 1;
    const uint32_t alpha_u8 = f_to_u8(alpha);

    const double step_u = static_cast<double>(sw) / static_cast<double>(dw);
    const double step_v = static_cast<double>(sh) / static_cast<double>(dh);
    const int64_t du_fp = static_cast<int64_t>(std::llround(step_u * 65536.0));
    const int64_t u_start_fp = static_cast<int64_t>(
        std::llround(((static_cast<double>(ix0) + 0.5 - static_cast<double>(ox)) * step_u - 0.5) * 65536.0));

    for (int y = iy0; y < iy1; ++y) {
        const double v = (static_cast<double>(y) + 0.5 - static_cast<double>(oy)) * step_v - 0.5;
        int sy0 = static_cast<int>(std::floor(v));
        const uint32_t wy1 = static_cast<uint32_t>(std::clamp(static_cast<int>((v - static_cast<double>(sy0)) * 256.0 + 0.5), 0, 256));
        const uint32_t wy0 = 256u - wy1;
        const int sy1 = std::clamp(sy0 + 1, 0, sh1);
        sy0 = std::clamp(sy0, 0, sh1);

        const uint32_t* srow0 = src.row(sy0);
        const uint32_t* srow1 = src.row(sy1);
        uint32_t* drow = dst.row(y);

        int64_t u_fp = u_start_fp;
        for (int x = ix0; x < ix1; ++x, u_fp += du_fp) {
            int sx0 = static_cast<int>(u_fp >> 16);
            uint32_t wx1 = static_cast<uint32_t>((u_fp >> 8) & 0xFF);
            int sx1 = sx0 + 1;
            if (sx0 < 0) { sx0 = 0; sx1 = 0; wx1 = 0; }
            else if (sx0 >= sw1) { sx0 = sw1; sx1 = sw1; wx1 = 0; }
            const uint32_t wx0 = 256u - wx1;

            const uint32_t c00 = srow0[sx0];
            const uint32_t c10 = srow0[sx1];
            const uint32_t c01 = srow1[sx0];
            const uint32_t c11 = srow1[sx1];

            const uint32_t w00 = wx0 * wy0;
            const uint32_t w10 = wx1 * wy0;
            const uint32_t w01 = wx0 * wy1;
            const uint32_t w11 = wx1 * wy1;

            // Exact per-channel 16-bit weighted sum (zero overflow: 255 * 65536 = 16.7M < 2^32):
            const uint32_t sr = (((c00 >> 16) & 0xFFu) * w00 + ((c10 >> 16) & 0xFFu) * w10 +
                                 ((c01 >> 16) & 0xFFu) * w01 + ((c11 >> 16) & 0xFFu) * w11 + 32768u) >> 16;
            const uint32_t sg = (((c00 >> 8) & 0xFFu) * w00 + ((c10 >> 8) & 0xFFu) * w10 +
                                 ((c01 >> 8) & 0xFFu) * w01 + ((c11 >> 8) & 0xFFu) * w11 + 32768u) >> 16;
            const uint32_t sb = ((c00 & 0xFFu) * w00 + (c10 & 0xFFu) * w10 +
                                 (c01 & 0xFFu) * w01 + (c11 & 0xFFu) * w11 + 32768u) >> 16;
            uint32_t sa = (((c00 >> 24) & 0xFFu) * w00 + ((c10 >> 24) & 0xFFu) * w10 +
                           ((c01 >> 24) & 0xFFu) * w01 + ((c11 >> 24) & 0xFFu) * w11 + 32768u) >> 16;
            if (alpha_u8 < 255u) sa = div255(sa * alpha_u8);
            blend_px_u8(drow[x], sr, sg, sb, sa);
        }
    }
}

// Signed distance for the forged bronze Omega-spear cursor in local coordinates (22px nominal).
float sd_omega_spear(float x, float y) {
    float dx = x - 9.0f;
    float dy = y + 1.2f;
    float r = std::sqrt(dx * dx + dy * dy);
    float d_ring = std::max(r - 8.1f, 4.9f - r);
    // Cut a clean vertical opening at the bottom of the Omega arch (x in [6.5, 11.5], y >= 1.6)
    float d_gap = sd_rbox(x - 9.0f, y - 6.2f, 2.5f, 4.6f, 0.0f);
    float d_arch = std::max({d_ring, y - 6.6f, -d_gap});
    float d_left_foot = sd_rbox(x - 3.25f, y - 6.6f, 3.25f, 1.55f, 0.3f);
    float d_right_foot = sd_rbox(x - 16.5f, y - 6.6f, 5.0f, 1.55f, 0.3f);
    float d_spear = sd_triangle(x, y, 18.6f, 2.4f, 29.0f, 6.6f, 18.6f, 10.4f);
    return std::min({d_arch, d_left_foot, d_right_foot, d_spear});
}

}  // namespace

// ---------------------------------------------------------------------------
// FontCache
// ---------------------------------------------------------------------------
FontCache::FontCache() : impl_(std::make_unique<Impl>()) {}
FontCache::~FontCache() = default;

bool FontCache::load_embedded_default() {
    auto ttf = embedded_cinzel_ttf();
    if (ttf.empty()) return false;
    return load_from_memory(ttf.data, ttf.size);
}

bool FontCache::load_from_memory(const uint8_t* display_data, size_t display_size,
                                 const uint8_t* body_data, size_t body_size) {
    clear();
    if (!display_data || display_size == 0) return false;
    int offset = stbtt_GetFontOffsetForIndex(display_data, 0);
    if (offset < 0 || !stbtt_InitFont(&impl_->display.info, display_data, offset)) {
        return false;
    }
    stbtt_GetFontVMetrics(&impl_->display.info, &impl_->display.ascent,
                          &impl_->display.descent, &impl_->display.line_gap);
    impl_->display.valid = true;

    if (body_data && body_size > 0 && body_data != display_data) {
        int boff = stbtt_GetFontOffsetForIndex(body_data, 0);
        if (boff >= 0 && stbtt_InitFont(&impl_->body.info, body_data, boff)) {
            stbtt_GetFontVMetrics(&impl_->body.info, &impl_->body.ascent,
                                  &impl_->body.descent, &impl_->body.line_gap);
            impl_->body.valid = true;
        }
    }
    return true;
}

bool FontCache::load_from_file(const std::filesystem::path& display_font,
                               const std::filesystem::path& body_font) {
    std::vector<uint8_t> disp_bytes;
    if (!display_font.empty() && read_file_bytes(display_font, disp_bytes)) {
        std::vector<uint8_t> body_bytes;
        if (!body_font.empty() && body_font != display_font) {
            read_file_bytes(body_font, body_bytes);
        }
        clear();
        impl_->owned_display = std::move(disp_bytes);
        impl_->owned_body = std::move(body_bytes);

        int offset = stbtt_GetFontOffsetForIndex(impl_->owned_display.data(), 0);
        if (offset >= 0 && stbtt_InitFont(&impl_->display.info, impl_->owned_display.data(), offset)) {
            stbtt_GetFontVMetrics(&impl_->display.info, &impl_->display.ascent,
                                  &impl_->display.descent, &impl_->display.line_gap);
            impl_->display.valid = true;
            if (!impl_->owned_body.empty()) {
                int boff = stbtt_GetFontOffsetForIndex(impl_->owned_body.data(), 0);
                if (boff >= 0 && stbtt_InitFont(&impl_->body.info, impl_->owned_body.data(), boff)) {
                    stbtt_GetFontVMetrics(&impl_->body.info, &impl_->body.ascent,
                                          &impl_->body.descent, &impl_->body.line_gap);
                    impl_->body.valid = true;
                }
            }
            return true;
        }
    }
    return load_embedded_default();
}

void FontCache::clear() {
    std::unique_lock<std::shared_mutex> lk(impl_->mtx);
    impl_->glyphs.clear();
    impl_->display = {};
    impl_->body = {};
    impl_->owned_display.clear();
    impl_->owned_display.shrink_to_fit();
    impl_->owned_body.clear();
    impl_->owned_body.shrink_to_fit();
}

bool FontCache::ready() const { return impl_ && impl_->display.valid; }

// ---------------------------------------------------------------------------
// Image decode / encode / buffer utilities
// ---------------------------------------------------------------------------
Image decode_png_memory(const uint8_t* data, size_t size) {
    Image img;
    if (!data || size == 0) return img;
    int w = 0, h = 0, ch = 0;
    stbi_uc* rgba = stbi_load_from_memory(data, static_cast<int>(size), &w, &h, &ch, 4);
    if (!rgba || w <= 0 || h <= 0) {
        if (rgba) stbi_image_free(rgba);
        return img;
    }
    img.w = w;
    img.h = h;
    const size_t n = static_cast<size_t>(w) * static_cast<size_t>(h);
    img.pixels.resize(n);
    uint32_t* dst = img.pixels.data();
    const uint8_t* src = rgba;
    for (size_t i = 0; i < n; ++i) {
        const uint32_t r = src[0];
        const uint32_t g = src[1];
        const uint32_t b = src[2];
        const uint32_t a = src[3];
        dst[i] = (a << 24) | (r << 16) | (g << 8) | b;
        src += 4;
    }
    stbi_image_free(rgba);
    return img;
}

Image load_png_file(const std::filesystem::path& path) {
    if (path.empty()) return {};
    std::vector<uint8_t> raw;
    if (!read_file_bytes(path, raw)) return {};
    return decode_png_memory(raw.data(), raw.size());
}

bool encode_png_memory(CanvasView src, std::vector<uint8_t>& out_png, bool opaque) {
    if (!src.valid()) return false;
    ensure_fpng_init();

    const int w = src.w;
    const int h = src.h;
    if (opaque) {
        std::vector<uint8_t> rgb(static_cast<size_t>(w) * static_cast<size_t>(h) * 3u);
        uint8_t* dst = rgb.data();
        for (int y = 0; y < h; ++y) {
            const uint32_t* row = src.row(y);
            for (int x = 0; x < w; ++x) {
                const uint32_t px = row[x];
                dst[0] = static_cast<uint8_t>((px >> 16) & 0xFFu);
                dst[1] = static_cast<uint8_t>((px >> 8) & 0xFFu);
                dst[2] = static_cast<uint8_t>(px & 0xFFu);
                dst += 3;
            }
        }
        return fpng::fpng_encode_image_to_memory(rgb.data(), static_cast<uint32_t>(w),
                                                 static_cast<uint32_t>(h), 3, out_png, 0);
    } else {
        // Un-premultiply RGB where 0 < a < 255 so transparent PNGs store exact straight RGBA.
        uint32_t inv_a[256];
        inv_a[0] = 0;
        for (uint32_t a = 1; a < 255; ++a) inv_a[a] = (255u * 65536u + a / 2u) / a;
        inv_a[255] = 65536u;

        std::vector<uint8_t> rgba(static_cast<size_t>(w) * static_cast<size_t>(h) * 4u);
        uint8_t* dst = rgba.data();
        for (int y = 0; y < h; ++y) {
            const uint32_t* row = src.row(y);
            for (int x = 0; x < w; ++x) {
                const uint32_t px = row[x];
                const uint32_t a = (px >> 24) & 0xFFu;
                if (a == 0) {
                    dst[0] = 0; dst[1] = 0; dst[2] = 0; dst[3] = 0;
                } else if (a == 255u) {
                    dst[0] = static_cast<uint8_t>((px >> 16) & 0xFFu);
                    dst[1] = static_cast<uint8_t>((px >> 8) & 0xFFu);
                    dst[2] = static_cast<uint8_t>(px & 0xFFu);
                    dst[3] = 255u;
                } else {
                    const uint32_t k = inv_a[a];
                    const uint32_t r = std::min(255u, ((((px >> 16) & 0xFFu) * k) + 32768u) >> 16);
                    const uint32_t g = std::min(255u, ((((px >> 8) & 0xFFu) * k) + 32768u) >> 16);
                    const uint32_t b = std::min(255u, (((px & 0xFFu) * k) + 32768u) >> 16);
                    dst[0] = static_cast<uint8_t>(r);
                    dst[1] = static_cast<uint8_t>(g);
                    dst[2] = static_cast<uint8_t>(b);
                    dst[3] = static_cast<uint8_t>(a);
                }
                dst += 4;
            }
        }
        return fpng::fpng_encode_image_to_memory(rgba.data(), static_cast<uint32_t>(w),
                                                 static_cast<uint32_t>(h), 4, out_png, 0);
    }
}

bool save_png_file(CanvasView src, const std::filesystem::path& path, bool opaque) {
    if (!src.valid()) return false;
    std::error_code ec;
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path(), ec);
    }
    std::vector<uint8_t> png;
    if (!encode_png_memory(src, png, opaque)) return false;
    return write_file_bytes_direct(path, png.data(), png.size());
}

void blit_copy(CanvasView dst, CanvasView src) {
    if (!dst.valid() || !src.valid()) return;
    const int cw = std::min(dst.w, src.w);
    const int ch = std::min(dst.h, src.h);
    const size_t row_bytes = static_cast<size_t>(cw) * 4u;
    if (cw == dst.w && cw == src.w && dst.pitch_bytes == src.pitch_bytes && dst.pitch_bytes == static_cast<int>(row_bytes)) {
        std::memcpy(dst.pixels, src.pixels, row_bytes * static_cast<size_t>(ch));
        return;
    }
    for (int y = 0; y < ch; ++y) {
        std::memcpy(dst.row(y), src.row(y), row_bytes);
    }
}

// ---------------------------------------------------------------------------
// Fused single-pass backdrop + readability scrim + atmospheric vignette
// ---------------------------------------------------------------------------
void draw_backdrop(CanvasView dst, CanvasView backdrop_img, float bias_x, float bias_y) {
    if (!dst.valid()) return;
    const int w = dst.w;
    const int h = dst.h;

    // Precompute 1D horizontal readability scrim LUT (scrim color = RGB(8, 7, 5)).
    std::vector<uint16_t> scrim_inv_lut(static_cast<size_t>(w));
    std::vector<uint16_t> scrim_r_lut(static_cast<size_t>(w));
    std::vector<uint16_t> scrim_g_lut(static_cast<size_t>(w));
    std::vector<uint16_t> scrim_b_lut(static_cast<size_t>(w));
    const float inv_w1 = 1.0f / static_cast<float>(std::max(1, w - 1));
    for (int x = 0; x < w; ++x) {
        const float tx = static_cast<float>(x) * inv_w1;
        float la = 0.20f;
        if (tx < 0.48f) {
            la = 0.62f + (0.52f - 0.62f) * (tx / 0.48f);
        } else if (tx < 0.74f) {
            la = 0.52f + (0.30f - 0.52f) * ((tx - 0.48f) / 0.26f);
        } else {
            la = 0.30f + (0.20f - 0.30f) * ((tx - 0.74f) / 0.26f);
        }
        const uint32_t a = f_to_u8(la);
        scrim_inv_lut[static_cast<size_t>(x)] = static_cast<uint16_t>(255u - a);
        scrim_r_lut[static_cast<size_t>(x)] = static_cast<uint16_t>(8u * a);
        scrim_g_lut[static_cast<size_t>(x)] = static_cast<uint16_t>(7u * a);
        scrim_b_lut[static_cast<size_t>(x)] = static_cast<uint16_t>(5u * a);
    }

    const float inv_h1 = 1.0f / static_cast<float>(std::max(1, h - 1));

    if (!backdrop_img.valid()) {
        for (int y = 0; y < h; ++y) {
            const float ty = static_cast<float>(y) * inv_h1;
            float va = 0.14f;
            if (ty < 0.18f) va = 0.68f + (0.14f - 0.68f) * (ty / 0.18f);
            else if (ty > 0.80f && ty <= 0.93f) va = 0.14f + (0.66f - 0.14f) * ((ty - 0.80f) / 0.13f);
            else if (ty > 0.93f) va = 0.66f + (0.84f - 0.66f) * ((ty - 0.93f) / 0.07f);
            const uint32_t v_a = f_to_u8(va);
            const uint32_t v_inv = 255u - v_a;
            const uint32_t vr_add = 5u * v_a;
            const uint32_t vg_add = 4u * v_a;
            const uint32_t vb_add = 3u * v_a;
            uint32_t* drow = dst.row(y);
            for (int x = 0; x < w; ++x) {
                const uint32_t si = scrim_inv_lut[static_cast<size_t>(x)];
                const uint32_t r1 = div255(11u * si + scrim_r_lut[static_cast<size_t>(x)]);
                const uint32_t g1 = div255(9u  * si + scrim_g_lut[static_cast<size_t>(x)]);
                const uint32_t b1 = div255(8u  * si + scrim_b_lut[static_cast<size_t>(x)]);
                const uint32_t r2 = div255(r1 * v_inv + vr_add);
                const uint32_t g2 = div255(g1 * v_inv + vg_add);
                const uint32_t b2 = div255(b1 * v_inv + vb_add);
                drow[x] = 0xFF000000u | (r2 << 16) | (g2 << 8) | b2;
            }
        }
        return;
    }

    const int sw = backdrop_img.w;
    const int sh = backdrop_img.h;
    const int sw1 = sw - 1;
    const int sh1 = sh - 1;

    const double scale = std::max(static_cast<double>(w) / static_cast<double>(sw),
                                  static_cast<double>(h) / static_cast<double>(sh));
    const double dw = static_cast<double>(sw) * scale;
    const double dh = static_cast<double>(sh) * scale;
    const double ox = (static_cast<double>(w) - dw) * static_cast<double>(bias_x);
    const double oy = (static_cast<double>(h) - dh) * static_cast<double>(bias_y);

    const double inv_scale = 1.0 / scale;
    const int64_t du_fp = static_cast<int64_t>(std::llround(inv_scale * 65536.0));
    const int64_t u_start_fp = static_cast<int64_t>(std::llround(((0.5 - ox) * inv_scale - 0.5) * 65536.0));

    // Precompute X source indices & fractional weights ONCE for all rows!
    std::vector<int> sx0_lut(static_cast<size_t>(w));
    std::vector<int> sx1_lut(static_cast<size_t>(w));
    std::vector<uint16_t> wx1_lut(static_cast<size_t>(w));
    {
        int64_t u_fp = u_start_fp;
        for (int x = 0; x < w; ++x, u_fp += du_fp) {
            int sx0 = static_cast<int>(u_fp >> 16);
            uint32_t wx1 = static_cast<uint32_t>((u_fp >> 8) & 0xFF);
            int sx1 = sx0 + 1;
            if (sx0 < 0) { sx0 = 0; sx1 = 0; wx1 = 0; }
            else if (sx0 >= sw1) { sx0 = sw1; sx1 = sw1; wx1 = 0; }
            sx0_lut[static_cast<size_t>(x)] = sx0;
            sx1_lut[static_cast<size_t>(x)] = sx1;
            wx1_lut[static_cast<size_t>(x)] = static_cast<uint16_t>(wx1);
        }
    }

    for (int y = 0; y < h; ++y) {
        const float ty = static_cast<float>(y) * inv_h1;
        float va = 0.14f;
        if (ty < 0.18f) va = 0.68f + (0.14f - 0.68f) * (ty / 0.18f);
        else if (ty > 0.80f && ty <= 0.93f) va = 0.14f + (0.66f - 0.14f) * ((ty - 0.80f) / 0.13f);
        else if (ty > 0.93f) va = 0.66f + (0.84f - 0.66f) * ((ty - 0.93f) / 0.07f);

        const uint32_t v_a = f_to_u8(va);
        const uint32_t v_inv = 255u - v_a;
        const uint32_t vr_add = 5u * v_a;
        const uint32_t vg_add = 4u * v_a;
        const uint32_t vb_add = 3u * v_a;

        const double v = (static_cast<double>(y) + 0.5 - oy) * inv_scale - 0.5;
        int sy0 = static_cast<int>(std::floor(v));
        const uint32_t wy1 = static_cast<uint32_t>(std::clamp(static_cast<int>((v - static_cast<double>(sy0)) * 256.0 + 0.5), 0, 256));
        const uint32_t wy0 = 256u - wy1;
        const int sy1 = std::clamp(sy0 + 1, 0, sh1);
        sy0 = std::clamp(sy0, 0, sh1);

        const uint32_t* srow0 = backdrop_img.row(sy0);
        const uint32_t* srow1 = backdrop_img.row(sy1);
        uint32_t* drow = dst.row(y);

        for (int x = 0; x < w; ++x) {
            const int sx0 = sx0_lut[static_cast<size_t>(x)];
            const int sx1 = sx1_lut[static_cast<size_t>(x)];
            const uint32_t wx1 = wx1_lut[static_cast<size_t>(x)];
            const uint32_t wx0 = 256u - wx1;

            const uint32_t c00 = srow0[sx0];
            const uint32_t c10 = srow0[sx1];
            const uint32_t c01 = srow1[sx0];
            const uint32_t c11 = srow1[sx1];

            const uint32_t w00 = wx0 * wy0;
            const uint32_t w10 = wx1 * wy0;
            const uint32_t w01 = wx0 * wy1;
            const uint32_t w11 = wx1 * wy1;

            const uint32_t br = (((c00 >> 16) & 0xFFu) * w00 + ((c10 >> 16) & 0xFFu) * w10 +
                                 ((c01 >> 16) & 0xFFu) * w01 + ((c11 >> 16) & 0xFFu) * w11 + 32768u) >> 16;
            const uint32_t bg = (((c00 >> 8) & 0xFFu) * w00 + ((c10 >> 8) & 0xFFu) * w10 +
                                 ((c01 >> 8) & 0xFFu) * w01 + ((c11 >> 8) & 0xFFu) * w11 + 32768u) >> 16;
            const uint32_t bb = ((c00 & 0xFFu) * w00 + (c10 & 0xFFu) * w10 +
                                 (c01 & 0xFFu) * w01 + (c11 & 0xFFu) * w11 + 32768u) >> 16;

            // Fused readability scrim + atmospheric vignette
            const uint32_t si = scrim_inv_lut[static_cast<size_t>(x)];
            const uint32_t r1 = div255(br * si + scrim_r_lut[static_cast<size_t>(x)]);
            const uint32_t g1 = div255(bg * si + scrim_g_lut[static_cast<size_t>(x)]);
            const uint32_t b1 = div255(bb * si + scrim_b_lut[static_cast<size_t>(x)]);

            const uint32_t r2 = div255(r1 * v_inv + vr_add);
            const uint32_t g2 = div255(g1 * v_inv + vg_add);
            const uint32_t b2 = div255(b1 * v_inv + vb_add);
            drow[x] = 0xFF000000u | (r2 << 16) | (g2 << 8) | b2;
        }
    }
}

void draw_content_scrim(CanvasView dst, float center_alpha) {
    if (!dst.valid() || center_alpha <= 0.0f) return;
    const int w = dst.w;
    const int h = dst.h;

    std::vector<uint8_t> inv_lut(static_cast<size_t>(w));
    std::vector<uint16_t> r_lut(static_cast<size_t>(w));
    std::vector<uint16_t> g_lut(static_cast<size_t>(w));
    std::vector<uint16_t> b_lut(static_cast<size_t>(w));
    const float inv_w1 = 1.0f / static_cast<float>(std::max(1, w - 1));

    for (int x = 0; x < w; ++x) {
        const float tx = static_cast<float>(x) * inv_w1;
        const float a = tx < 0.5f
                            ? center_alpha * (0.85f + 0.15f * (tx * 2.0f))
                            : center_alpha * (1.0f - 0.35f * ((tx - 0.5f) * 2.0f));
        const uint32_t au = f_to_u8(a);
        inv_lut[static_cast<size_t>(x)] = static_cast<uint8_t>(255u - au);
        r_lut[static_cast<size_t>(x)] = static_cast<uint16_t>(5u * au);
        g_lut[static_cast<size_t>(x)] = static_cast<uint16_t>(4u * au);
        b_lut[static_cast<size_t>(x)] = static_cast<uint16_t>(4u * au);
    }

    for (int y = 0; y < h; ++y) {
        uint32_t* row = dst.row(y);
        for (int x = 0; x < w; ++x) {
            const uint32_t d = row[x];
            const uint32_t inv = inv_lut[static_cast<size_t>(x)];
            const uint32_t nr = div255(((d >> 16) & 0xFFu) * inv + r_lut[static_cast<size_t>(x)]);
            const uint32_t ng = div255(((d >> 8) & 0xFFu) * inv + g_lut[static_cast<size_t>(x)]);
            const uint32_t nb = div255((d & 0xFFu) * inv + b_lut[static_cast<size_t>(x)]);
            row[x] = 0xFF000000u | (nr << 16) | (ng << 8) | nb;
        }
    }
}

Image build_meander_pillar_image(int h, int strip_w) {
    Image img(std::max(1, strip_w), std::max(1, h), 0);
    CanvasView surf = img.view();

    // Dark carved basalt stone strip
    for (int x = 0; x < strip_w; ++x) {
        float tx = float(x) / float(std::max(1, strip_w - 1));
        float mid_w = 1.0f - std::fabs(tx - 0.5f) * 2.0f;
        Rgba col = mix({0.035f, 0.028f, 0.022f, 0.92f}, {0.075f, 0.058f, 0.044f, 0.86f}, mid_w);
        const uint32_t sr = f_to_u8(col.r), sg = f_to_u8(col.g), sb = f_to_u8(col.b), sa = f_to_u8(col.a);
        const uint32_t packed = (sa << 24) | (sr << 16) | (sg << 8) | sb;
        for (int y = 0; y < h; ++y) {
            surf.row(y)[x] = packed;
        }
    }

    // Interlocking Greek key meander motif repeated vertically
    const float cell = 28.0f;
    const float m_x = 6.0f;
    const float m_w = float(strip_w) - 12.0f;
    const float u = m_w / 4.0f;

    auto draw_meander_pass = [&](float ox, float oy, const Rgba& col) {
        for (float y = -cell; y < float(h) + cell; y += cell) {
            const float pts[][2] = {
                {ox + m_x, oy + y},
                {ox + m_x + m_w, oy + y},
                {ox + m_x + m_w, oy + y + 4 * u},
                {ox + m_x + u, oy + y + 4 * u},
                {ox + m_x + u, oy + y + 2 * u},
                {ox + m_x + 3 * u, oy + y + 2 * u},
                {ox + m_x + 3 * u, oy + y + 3 * u},
                {ox + m_x + 2 * u, oy + y + 3 * u},
            };
            for (int i = 0; i < 7; ++i) {
                draw_segment_aa(surf, pts[i][0], pts[i][1], pts[i + 1][0], pts[i + 1][1], 0.8f, col);
            }
            draw_segment_aa(surf, ox + m_x, oy + y + 5 * u, ox + m_x, oy + y + 7 * u, 0.8f, col);
            draw_segment_aa(surf, ox + m_x, oy + y + 7 * u, ox + m_x + m_w, oy + y + 7 * u, 0.8f, col);
        }
    };

    draw_meander_pass(1.0f, 1.0f, {0.01f, 0.008f, 0.006f, 0.85f});
    draw_meander_pass(0.0f, 0.0f, {0.64f, 0.47f, 0.24f, 0.26f});

    // Vertical bronze molding lines
    draw_segment_aa(surf, 2.5f, 0.0f, 2.5f, float(h), 0.5f, {0.72f, 0.54f, 0.26f, 0.18f});
    draw_segment_aa(surf, float(strip_w) - 2.5f, 0.0f, float(strip_w) - 2.5f, float(h), 0.5f, {0.72f, 0.54f, 0.26f, 0.30f});

    // Soft dark fade at top & bottom
    for (int y = 0; y < h; ++y) {
        float ty = float(y) / float(std::max(1, h - 1));
        float fa = 0.0f;
        if (ty < 0.14f) fa = 0.72f * (1.0f - ty / 0.14f);
        else if (ty > 0.86f) fa = 0.72f * ((ty - 0.86f) / 0.14f);
        if (fa > 0.0f) {
            const uint32_t sa = f_to_u8(fa);
            uint32_t* row = surf.row(y);
            for (int x = 0; x < strip_w; ++x) blend_px_u8(row[x], 5u, 4u, 3u, sa);
        }
    }
    return img;
}

void draw_meander_pillars(CanvasView dst, CanvasView pillar_img) {
    if (!dst.valid() || !pillar_img.valid()) return;
    const int sw = std::min(pillar_img.w, dst.w);
    const int h = std::min(dst.h, pillar_img.h);

    uint8_t sh_lut[18];
    for (int i = 0; i < 18; ++i) {
        sh_lut[i] = f_to_u8(0.65f * (1.0f - float(i) / 18.0f));
    }

    for (int y = 0; y < h; ++y) {
        const uint32_t* srow = pillar_img.row(y);
        uint32_t* drow = dst.row(y);
        for (int x = 0; x < sw; ++x) {
            const uint32_t c = srow[x];
            const uint32_t sr = (c >> 16) & 0xFFu;
            const uint32_t sg = (c >> 8) & 0xFFu;
            const uint32_t sb = c & 0xFFu;
            const uint32_t sa = (c >> 24) & 0xFFu;
            blend_px_u8(drow[x], sr, sg, sb, sa);
            blend_px_u8(drow[dst.w - 1 - x], sr, sg, sb, sa);
        }
        for (int i = 0; i < 18; ++i) {
            const int lx = sw + i;
            const int rx = dst.w - sw - 1 - i;
            if (lx < dst.w) blend_px_u8(drow[lx], 0u, 0u, 0u, sh_lut[i]);
            if (rx >= 0)    blend_px_u8(drow[rx], 0u, 0u, 0u, sh_lut[i]);
        }
    }
}

void draw_active_row_aura(CanvasView dst, float x0, float x1, float cy, float half_h) {
    if (!dst.valid()) return;
    float x_start = std::max(30.0f, x0 - 24.0f);
    int ix0 = std::max(0, int(std::floor(x_start)));
    int ix1 = std::min(dst.w, int(std::ceil(x1)));
    int iy0 = std::max(0, int(std::floor(cy - half_h)));
    int iy1 = std::min(dst.h, int(std::ceil(cy + half_h)));
    if (ix0 >= ix1 || iy0 >= iy1) return;
    float span_x = std::max(1.0f, x1 - x_start);

    std::vector<float> ha_lut(static_cast<size_t>(ix1 - ix0));
    for (int x = ix0; x < ix1; ++x) {
        float tx = clamp01((float(x) + 0.5f - x_start) / span_x);
        float ha = 0.0f;
        if (tx < 0.16f) ha = 0.13f * (tx / 0.16f);
        else if (tx < 0.55f) ha = 0.13f + (0.07f - 0.13f) * ((tx - 0.16f) / 0.39f);
        else ha = 0.07f * (1.0f - (tx - 0.55f) / 0.45f);
        ha_lut[static_cast<size_t>(x - ix0)] = ha;
    }

    const uint32_t sr = f_to_u8(0.56f), sg = f_to_u8(0.72f), sb = f_to_u8(0.96f);
    const float inv_h = 1.0f / std::max(1.0f, half_h * 2.0f);
    for (int y = iy0; y < iy1; ++y) {
        float ty = (float(y) + 0.5f - (cy - half_h)) * inv_h;
        float vm = 1.0f;
        if (ty < 0.28f) vm = clamp01(ty / 0.28f);
        else if (ty > 0.72f) vm = clamp01((1.0f - ty) / 0.28f);
        uint32_t* row = dst.row(y);
        for (int x = ix0; x < ix1; ++x) {
            blend_px_u8(row[x], sr, sg, sb, f_to_u8(ha_lut[static_cast<size_t>(x - ix0)] * vm));
        }
    }
}

void draw_diamond_rule(CanvasView dst, float x0, float x1, float y,
                       bool diamond, bool crimson_tint, float alpha) {
    if (!dst.valid()) return;
    float cx = (x0 + x1) * 0.5f;
    float span = std::max(1.0f, x1 - x0);
    Rgba c_edge = crimson_tint ? Rgba{0.58f, 0.19f, 0.11f, 1.0f} : Rgba{0.64f, 0.46f, 0.18f, 1.0f};
    Rgba c_mid  = crimson_tint ? Rgba{0.78f, 0.44f, 0.22f, 1.0f} : Rgba{0.86f, 0.68f, 0.34f, 1.0f};
    Rgba c_hi   = crimson_tint ? Rgba{0.94f, 0.72f, 0.40f, 1.0f} : Rgba{0.98f, 0.87f, 0.58f, 1.0f};

    int ix0 = std::max(0, int(std::floor(x0)));
    int ix1 = std::min(dst.w, int(std::ceil(x1)));
    int iy0 = std::max(0, int(std::floor(y - 3.0f)));
    int iy1 = std::min(dst.h, int(std::ceil(y + 4.5f)));

    if (ix0 < ix1 && iy0 < iy1) {
        const size_t n = static_cast<size_t>(ix1 - ix0);
        std::vector<float> fade_lut(n);
        std::vector<uint32_t> rgb_lut(n);
        for (int px = ix0; px < ix1; ++px) {
            float tx = clamp01((float(px) + 0.5f - x0) / span);
            float fade = 1.0f;
            if (tx < 0.10f) fade = tx / 0.10f;
            else if (tx > 0.90f) fade = (1.0f - tx) / 0.10f;
            fade_lut[static_cast<size_t>(px - ix0)] = fade;

            float dist_mid = std::fabs(tx - 0.5f) * 2.0f;
            Rgba col = dist_mid < 0.16f ? mix(c_hi, c_mid, dist_mid / 0.16f)
                                        : mix(c_mid, c_edge, clamp01((dist_mid - 0.16f) / 0.84f));
            rgb_lut[static_cast<size_t>(px - ix0)] =
                (uint32_t(f_to_u8(col.r)) << 16) | (uint32_t(f_to_u8(col.g)) << 8) | uint32_t(f_to_u8(col.b));
        }

        for (int py = iy0; py < iy1; ++py) {
            float dy = float(py) + 0.5f - y;
            float sh_cov = clamp01(1.1f - std::fabs(dy - 1.5f));
            float ln_cov = clamp01(0.95f - std::fabs(dy));
            if (sh_cov <= 0.0f && ln_cov <= 0.0f) continue;
            uint32_t* row = dst.row(py);
            for (int px = ix0; px < ix1; ++px) {
                const size_t i = static_cast<size_t>(px - ix0);
                const float fade = fade_lut[i];
                if (sh_cov > 0.0f) {
                    blend_px_u8(row[px], 0u, 0u, 0u, f_to_u8(0.65f * alpha * fade * sh_cov));
                }
                if (ln_cov > 0.0f) {
                    const uint32_t c = rgb_lut[i];
                    blend_px_u8(row[px], (c >> 16) & 0xFFu, (c >> 8) & 0xFFu, c & 0xFFu,
                                f_to_u8(alpha * fade * ln_cov));
                }
            }
        }
    }

    if (!diamond) return;

    const float rx = 6.5f;
    const float ry = 5.2f;
    int dx0 = std::max(0, int(std::floor(cx - rx - 3.0f)));
    int dx1 = std::min(dst.w, int(std::ceil(cx + rx + 4.0f)));
    int dy0 = std::max(0, int(std::floor(y - ry - 3.0f)));
    int dy1 = std::min(dst.h, int(std::ceil(y + ry + 4.5f)));

    for (int py = dy0; py < dy1; ++py) {
        float fy = float(py) + 0.5f;
        uint32_t* row = dst.row(py);
        float t = clamp01((fy - (y - ry)) / (2.0f * ry));
        Rgba dcol = grad3({1.0f, 0.94f, 0.72f, alpha}, {c_mid.r, c_mid.g, c_mid.b, alpha},
                          {0.48f, 0.30f, 0.10f, alpha}, t, 0.5f);
        const uint32_t dr = f_to_u8(dcol.r), dg = f_to_u8(dcol.g), db = f_to_u8(dcol.b);
        for (int px = dx0; px < dx1; ++px) {
            float fx = float(px) + 0.5f;
            float ds = std::fabs(fx - (cx + 1.0f)) / rx + std::fabs(fy - (y + 1.4f)) / ry - 1.0f;
            float scov = clamp01(0.5f - ds * 5.0f);
            if (scov > 0.0f) blend_px_u8(row[px], 0u, 0u, 0u, f_to_u8(0.75f * alpha * scov));

            float dd = std::fabs(fx - cx) / rx + std::fabs(fy - y) / ry - 1.0f;
            float out_cov = clamp01(0.5f - (dd - 0.18f) * 5.0f);
            float in_cov = clamp01(0.5f - dd * 5.0f);
            if (out_cov > 0.0f) {
                blend_px_u8(row[px], 23u, 13u, 5u, f_to_u8(alpha * out_cov));
            }
            if (in_cov > 0.0f) {
                blend_px_u8(row[px], dr, dg, db, f_to_u8(alpha * in_cov));
                if (fx <= cx && fy <= y) {
                    blend_px_u8(row[px], 255u, 250u, 224u, f_to_u8(0.40f * alpha * in_cov));
                }
            }
        }
    }
}

void draw_omega_cursor(CanvasView dst, float x, float cy, float size, float alpha) {
    if (!dst.valid()) return;
    float s = size / 22.0f;
    draw_circle_radial(dst, x + 11.0f * s, cy, 22.0f * s, x + 11.0f * s, cy,
                       {0.96f, 0.68f, 0.24f, 0.24f * alpha}, {0.96f, 0.68f, 0.24f, 0.0f});

    int ix0 = std::max(0, int(std::floor(x - 4.0f * s)));
    int ix1 = std::min(dst.w, int(std::ceil(x + 33.0f * s)));
    int iy0 = std::max(0, int(std::floor(cy - 13.0f * s)));
    int iy1 = std::min(dst.h, int(std::ceil(cy + 15.0f * s)));

    for (int py = iy0; py < iy1; ++py) {
        float ly = (float(py) + 0.5f - cy) / s;
        uint32_t* row = dst.row(py);
        float t = clamp01((ly + 9.5f) / 19.5f);
        Rgba base_gcol = grad3({1.00f, 0.93f, 0.64f, alpha},
                               {0.91f, 0.66f, 0.27f, alpha},
                               {0.62f, 0.37f, 0.12f, alpha}, t, 0.45f);
        for (int px = ix0; px < ix1; ++px) {
            float lx = (float(px) + 0.5f - x) / s;
            float ds = sd_omega_spear(lx - 1.4f, ly - 2.0f) * s;
            float sh_cov = clamp01(0.5f - (ds - 0.8f));
            if (sh_cov > 0.0f) {
                blend_px_u8(row[px], 0u, 0u, 0u, f_to_u8(0.78f * alpha * sh_cov));
            }

            float d = sd_omega_spear(lx, ly) * s;
            float out_cov = clamp01(0.5f - (d - 1.2f * s));
            float in_cov = clamp01(0.5f - d);
            if (out_cov > 0.0f) {
                blend_px_u8(row[px], 15u, 8u, 3u, f_to_u8(0.98f * alpha * out_cov));
            }
            if (in_cov > 0.0f) {
                Rgba gcol = base_gcol;
                if (lx > 13.0f && lx < 27.5f && std::fabs(ly - 6.4f) < 0.85f) {
                    gcol = mix(gcol, {1.00f, 0.96f, 0.82f, alpha}, 0.55f);
                }
                blend_px_u8(row[px], f_to_u8(gcol.r), f_to_u8(gcol.g), f_to_u8(gcol.b),
                            f_to_u8(gcol.a * in_cov));
            }
        }
    }
}

void draw_option_arrow(CanvasView dst, float cx, float cy, bool left,
                       float size, bool active, bool hovered, bool enabled) {
    if (!dst.valid()) return;
    float hw = size * 0.46f;
    float hh = size * 0.54f;
    float sign = left ? -1.0f : 1.0f;
    float alpha = enabled ? 1.0f : 0.30f;

    float x0 = cx + sign * hw, y0 = cy;
    float x1 = cx - sign * hw, y1 = cy - hh;
    float x2 = cx - sign * hw, y2 = cy + hh;

    int ix0 = std::max(0, int(std::floor(cx - hw - 5.0f)));
    int ix1 = std::min(dst.w, int(std::ceil(cx + hw + 5.0f)));
    int iy0 = std::max(0, int(std::floor(cy - hh - 5.0f)));
    int iy1 = std::min(dst.h, int(std::ceil(cy + hh + 5.0f)));

    Rgba top_c, bot_c;
    if (!enabled) {
        top_c = {0.56f, 0.53f, 0.49f, alpha};
        bot_c = {0.32f, 0.30f, 0.28f, alpha};
    } else if (hovered) {
        top_c = {1.00f, 1.00f, 1.00f, 1.0f};
        bot_c = {0.54f, 0.70f, 0.96f, 1.0f};
    } else if (active) {
        top_c = {0.98f, 0.99f, 1.00f, 1.0f};
        bot_c = {0.58f, 0.69f, 0.89f, 1.0f};
    } else {
        top_c = {0.84f, 0.86f, 0.92f, 0.85f};
        bot_c = {0.48f, 0.53f, 0.65f, 0.85f};
    }

    for (int py = iy0; py < iy1; ++py) {
        float fy = float(py) + 0.5f;
        uint32_t* row = dst.row(py);
        float t = clamp01((fy - (cy - hh)) / (2.0f * hh));
        Rgba col = mix(top_c, bot_c, t);
        const uint32_t cr = f_to_u8(col.r), cg = f_to_u8(col.g), cb = f_to_u8(col.b);
        for (int px = ix0; px < ix1; ++px) {
            float fx = float(px) + 0.5f;
            float ds = sd_triangle(fx - 1.2f, fy - 1.6f, x0, y0, x1, y1, x2, y2);
            if (float scov = clamp01(0.5f - ds); scov > 0.0f) {
                blend_px_u8(row[px], 0u, 0u, 0u, f_to_u8(0.72f * alpha * scov));
            }
            float d = sd_triangle(fx, fy, x0, y0, x1, y1, x2, y2);
            if (enabled && (hovered || active)) {
                float glow = clamp01(1.0f - std::max(0.0f, d) / (hovered ? 4.0f : 2.8f));
                if (glow > 0.0f && d > 0.0f) {
                    blend_px_u8(row[px], 158u, 204u, 255u, f_to_u8((hovered ? 0.30f : 0.16f) * glow));
                }
            }
            if (float ocov = clamp01(0.5f - (d - 1.1f)); ocov > 0.0f) {
                blend_px_u8(row[px], 8u, 13u, 31u, f_to_u8(0.96f * alpha * ocov));
            }
            if (float icov = clamp01(0.5f - d); icov > 0.0f) {
                blend_px_u8(row[px], cr, cg, cb, f_to_u8(col.a * icov));
            }
        }
    }
}

void draw_medallion_icon(CanvasView dst, CanvasView icon_img, float x, float y, float size, float alpha) {
    if (!dst.valid() || !icon_img.valid()) return;
    float cx = x + size * 0.5f;
    float cy = y + size * 0.5f;
    draw_circle_radial(dst, cx, cy, size * 0.72f, cx, cy,
                       {0.90f, 0.62f, 0.22f, 0.28f * alpha}, {0.90f, 0.62f, 0.22f, 0.0f});
    draw_rounded_box(dst, x + 2.5f, y + 3.5f, size, size, size * 0.18f,
                     {0.0f, 0.0f, 0.0f, 0.50f * alpha}, {0.0f, 0.0f, 0.0f, 0.50f * alpha});
    blit_bilinear(dst, icon_img, x, y, size, size, alpha);
}

void draw_launch_progress_bar(CanvasView dst, float x0, float x1, float y, float height,
                              float phase, bool running_state) {
    if (!dst.valid() || x1 <= x0 + 4.0f || height <= 1.0f) return;
    const float w = x1 - x0;
    const float r = height * 0.5f;

    // Dark forged-iron recessed track
    draw_rounded_box(dst, x0, y, w, height, r,
                     Rgba{0.05f, 0.04f, 0.03f, 0.88f},
                     Rgba{0.11f, 0.08f, 0.05f, 0.92f});

    // Subtle burnished bronze border along top/bottom edges
    const int ix0 = std::max(0, int(std::floor(x0 + r)));
    const int ix1 = std::min(dst.w, int(std::ceil(x1 - r)));
    const int yt = int(std::round(y));
    const int yb = int(std::round(y + height - 1.0f));
    if (ix0 < ix1) {
        if (yt >= 0 && yt < dst.h) {
            uint32_t* row = dst.row(yt);
            for (int px = ix0; px < ix1; ++px) blend_px_u8(row[px], 178u, 134u, 62u, 110u);
        }
        if (yb >= 0 && yb < dst.h && yb != yt) {
            uint32_t* row = dst.row(yb);
            for (int px = ix0; px < ix1; ++px) blend_px_u8(row[px], 122u, 82u, 32u, 120u);
        }
    }

    // Animated molten-gold ember shimmer (launching) or steady breathing ember glow (running)
    const int by0 = std::max(0, int(std::floor(y + 1.0f)));
    const int by1 = std::min(dst.h, int(std::ceil(y + height - 1.0f)));
    const int bx0 = std::max(0, int(std::floor(x0 + 1.0f)));
    const int bx1 = std::min(dst.w, int(std::ceil(x1 - 1.0f)));
    if (bx0 >= bx1 || by0 >= by1) return;

    const float p = phase - std::floor(phase);
    if (running_state) {
        const float pulse = 0.68f + 0.32f * std::sin(p * 6.2831853f);
        for (int py = by0; py < by1; ++py) {
            uint32_t* row = dst.row(py);
            float vt = (by1 > by0 + 1) ? float(py - by0) / float(by1 - by0 - 1) : 0.5f;
            Rgba c = mix(Rgba{0.96f, 0.80f, 0.42f, 1.0f}, Rgba{0.68f, 0.41f, 0.14f, 1.0f}, vt);
            uint32_t sr = f_to_u8(c.r), sg = f_to_u8(c.g), sb = f_to_u8(c.b);
            for (int px = bx0; px < bx1; ++px) {
                float u = (float(px) - x0) / w;
                float edge = std::min(1.0f, std::min(u, 1.0f - u) * 8.0f);
                blend_px_u8(row[px], sr, sg, sb, f_to_u8(0.62f * pulse * edge));
            }
        }
    } else {
        // Smooth sweeping highlight traveling left -> right across the forged bronze bar
        const float sweep_center = -0.22f + p * 1.44f;
        const float half_beam = 0.22f;
        for (int py = by0; py < by1; ++py) {
            uint32_t* row = dst.row(py);
            float vt = (by1 > by0 + 1) ? float(py - by0) / float(by1 - by0 - 1) : 0.5f;
            Rgba base_c = mix(Rgba{0.98f, 0.88f, 0.58f, 1.0f}, Rgba{0.82f, 0.50f, 0.16f, 1.0f}, vt);
            Rgba hot_c  = Rgba{1.00f, 0.96f, 0.84f, 1.0f};
            for (int px = bx0; px < bx1; ++px) {
                float u = (float(px) - x0) / w;
                float d = std::fabs(u - sweep_center) / half_beam;
                if (d >= 1.0f) continue;
                float intensity = (1.0f - d * d);
                intensity *= intensity;
                Rgba c = mix(base_c, hot_c, intensity * 0.55f);
                blend_px_u8(row[px], f_to_u8(c.r), f_to_u8(c.g), f_to_u8(c.b), f_to_u8(0.92f * intensity));
            }
        }
    }
}

// Fast metrics-only measurement (zero bitmap rasterization!).
std::pair<float, float> measure_gow_text(
    FontCache& fonts, const std::string& text, float px,
    bool small_caps, bool bold, float tracking, bool body) {
    if (text.empty()) return {0.0f, px};
    auto* impl = fonts.impl();
    if (!impl) return {float(text.size()) * px * 0.6f, px};
    const FontFace* face = impl->face_for(body);
    if (!face) return {float(text.size()) * px * 0.6f, px};

    std::vector<ShapedItem> items;
    shape_small_caps_codepoints(text, px, small_caps, items);

    const float extra_gap = px * tracking;
    const int big_px = std::max(6, int(std::round(px)));
    const float big_scale = FontCache::Impl::scale_for_px(*face, big_px);
    const float small_scale = FontCache::Impl::scale_for_px(*face, std::max(6, int(std::round(px * 0.79f))));
    const int total_h = std::max(1, int(std::ceil(static_cast<float>(face->ascent - face->descent) * big_scale)) + 2);

    float pen_x = 0.0f;
    uint32_t prev_cp = 0;
    int prev_px = 0;
    for (size_t i = 0; i < items.size(); ++i) {
        const auto& it = items[i];
        if (prev_cp != 0 && prev_px == it.px) {
            pen_x += impl->kern_advance(*face, it.px, prev_cp, it.cp);
        }
        int adv = 0, lsb = 0;
        stbtt_GetCodepointHMetrics(&face->info, static_cast<int>(it.cp), &adv, &lsb);
        const float sc = it.is_big ? big_scale : small_scale;
        const int bold_extra = bold ? (it.px >= 42 ? 2 : 1) : 0;
        pen_x += static_cast<float>(adv) * sc + static_cast<float>(bold_extra) * 0.65f;
        if (i + 1 < items.size()) pen_x += extra_gap;
        prev_cp = it.cp;
        prev_px = it.px;
    }
    return {std::ceil(pen_x), float(total_h)};
}

std::string ellipsize_to_width(
    FontCache& fonts, const std::string& text, float px, float max_width,
    bool small_caps, bool bold, float tracking, bool body) {
    if (text.empty() || max_width <= 20.0f) return text;
    auto [w, h] = measure_gow_text(fonts, text, px, small_caps, bold, tracking, body);
    if (w <= max_width) return text;

    // Collect valid UTF-8 codepoint boundaries so truncation never splits a multi-byte character.
    std::vector<size_t> cuts;
    cuts.reserve(text.size());
    for (size_t i = 0; i < text.size();) {
        unsigned char c = static_cast<unsigned char>(text[i]);
        size_t step = 1;
        if ((c & 0xE0u) == 0xC0u) step = 2;
        else if ((c & 0xF0u) == 0xE0u) step = 3;
        else if ((c & 0xF8u) == 0xF0u) step = 4;
        i = std::min(text.size(), i + step);
        cuts.push_back(i);
    }

    size_t lo = 0, hi = cuts.size();
    std::string best = "...";
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        std::string cand = text.substr(0, cuts[mid]);
        while (!cand.empty() && cand.back() == ' ') cand.pop_back();
        cand += "...";
        auto [cw, ch] = measure_gow_text(fonts, cand, px, small_caps, bold, tracking, body);
        if (cw <= max_width) {
            best = std::move(cand);
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return best;
}

RectF draw_gow_text(
    CanvasView dst, FontCache& fonts, float x, float cy,
    const std::string& text, float px, const TextPalette& palette,
    TextAlign align, bool small_caps, bool bold, float tracking,
    float alpha, float glow_boost, bool body) {
    if (!dst.valid() || text.empty() || alpha <= 0.0f) return {x, cy - px * 0.5f, 0.0f, px};

    AlphaMask m = render_text_mask(fonts, text, px, small_caps, bold, tracking, body);
    float total_w = float(m.w);
    float total_h = float(m.h);

    float start_x = x;
    if (align == TextAlign::Center) start_x = x - total_w * 0.5f;
    else if (align == TextAlign::Right) start_x = x - total_w;

    float cap_visual_h = float(m.ascent) * 0.74f;
    float top_y = cy - (float(m.ascent) - cap_visual_h * 0.5f);
    float grad_top = top_y + (float(m.ascent) - cap_visual_h);
    float grad_bot = top_y + float(m.ascent) + px * 0.06f;

    int ix = int(std::round(start_x));
    int iy = int(std::round(top_y));

    auto composite_u8_mask = [&](const uint8_t* mask, int mw, int mh, int ox, int oy,
                                 uint32_t sr, uint32_t sg, uint32_t sb, uint32_t base_a) {
        if (base_a == 0) return;
        const int y0 = std::max(0, -oy);
        const int y1 = std::min(mh, dst.h - oy);
        const int x0 = std::max(0, -ox);
        const int x1 = std::min(mw, dst.w - ox);
        if (x0 >= x1 || y0 >= y1) return;
        for (int y = y0; y < y1; ++y) {
            const uint8_t* mrow = mask + static_cast<size_t>(y) * static_cast<size_t>(mw);
            uint32_t* drow = dst.row(oy + y);
            for (int x0_i = x0; x0_i < x1; ++x0_i) {
                const uint8_t cv = mrow[x0_i];
                if (cv > 2u) {
                    blend_px_u8(drow[ox + x0_i], sr, sg, sb, div255(base_a * cv));
                }
            }
        }
    };

    // 1. Optional atmospheric bloom
    if (palette.has_glow && glow_boost > 0.0f) {
        int rad = std::clamp(int(std::round(px * 0.20f)), 2, 7);
        int pad = rad + 2;
        auto glow_m = blur_mask_u8(m, rad, pad);
        const uint32_t ga = f_to_u8(std::min(1.0f, palette.glow.a * alpha * glow_boost * 1.45f));
        composite_u8_mask(glow_m.data(), m.w + pad * 2, m.h + pad * 2, ix - pad, iy - pad,
                          f_to_u8(palette.glow.r), f_to_u8(palette.glow.g), f_to_u8(palette.glow.b), ga);
    }

    // 2. Grounded drop shadow + crisp dark carved outline
    int ow = std::clamp(int(std::round(px * 0.075f)), 1, 3);
    int pad = ow + 2;
    auto outline = dilate_mask_u8(m, ow, pad);
    int rw = m.w + pad * 2;
    int rh = m.h + pad * 2;
    int sdx = std::max(1, int(std::round(px * 0.075f)));
    int sdy = std::max(1, int(std::round(px * 0.105f)));

    composite_u8_mask(outline.data(), rw, rh, ix - pad + sdx, iy - pad + sdy,
                      0u, 0u, 0u, f_to_u8(0.72f * alpha));
    composite_u8_mask(outline.data(), rw, rh, ix - pad, iy - pad,
                      f_to_u8(palette.edge.r), f_to_u8(palette.edge.g), f_to_u8(palette.edge.b),
                      f_to_u8(0.96f * alpha));

    // 3. Vertical 3-stop metallic gradient fill
    float gspan = std::max(1.0f, grad_bot - grad_top);
    const uint32_t alpha_u8 = f_to_u8(alpha);
    const int y0 = std::max(0, -iy);
    const int y1 = std::min(m.h, dst.h - iy);
    const int x0 = std::max(0, -ix);
    const int x1 = std::min(m.w, dst.w - ix);
    for (int y = y0; y < y1; ++y) {
        float t = clamp01((float(iy + y) - grad_top) / gspan);
        Rgba c = grad3(palette.top, palette.mid, palette.bottom, t, 0.46f);
        const uint32_t sr = f_to_u8(c.r), sg = f_to_u8(c.g), sb = f_to_u8(c.b);
        const uint8_t* mrow = m.cov.data() + static_cast<size_t>(y) * static_cast<size_t>(m.w);
        uint32_t* drow = dst.row(iy + y);
        for (int xi = x0; xi < x1; ++xi) {
            const uint8_t cv = mrow[xi];
            if (cv > 0) {
                const uint32_t sa = (alpha_u8 == 255u) ? uint32_t(cv) : div255(alpha_u8 * cv);
                blend_px_u8(drow[ix + xi], sr, sg, sb, sa);
            }
        }
    }

    return {start_x, cy - total_h * 0.5f, total_w, total_h};
}

float draw_wrapped_text(
    CanvasView dst, FontCache& fonts, float x, float y, float max_width,
    const std::string& text, float px, const Rgba& color, bool bold, float line_spacing) {
    if (text.empty()) return 0.0f;
    std::vector<std::string> lines;
    std::string cur;

    size_t pos = 0;
    const size_t n = text.size();
    while (pos < n) {
        while (pos < n && std::isspace(static_cast<unsigned char>(text[pos]))) ++pos;
        if (pos >= n) break;
        const size_t start = pos;
        while (pos < n && !std::isspace(static_cast<unsigned char>(text[pos]))) ++pos;
        std::string word = text.substr(start, pos - start);
        std::string cand = cur.empty() ? word : (cur + " " + word);
        auto [cw, ch] = measure_gow_text(fonts, cand, px, false, bold, 0.01f, true);
        if (!cur.empty() && cw > max_width) {
            lines.push_back(std::move(cur));
            cur = std::move(word);
        } else {
            cur = std::move(cand);
        }
    }
    if (!cur.empty()) lines.push_back(std::move(cur));

    float step = px * (1.0f + line_spacing);
    float cur_y = y + px * 0.5f;
    TextPalette pal{color, color, color, {0.02f, 0.015f, 0.01f, 0.65f}, false, {}};
    for (const auto& ln : lines) {
        draw_gow_text(dst, fonts, x, cur_y, ln, px, pal, TextAlign::Left,
                      false, bold, 0.01f, color.a, 0.0f, true);
        cur_y += step;
    }
    return float(lines.size()) * step;
}

float sd_action_icon(ActionIcon icon, float u, float v) {
    switch (icon) {
        case ActionIcon::Folder: {
            float body = sd_rbox(u, v - 0.14f, 0.84f, 0.52f, 0.12f);
            float tab = sd_rbox(u + 0.38f, v + 0.44f, 0.42f, 0.22f, 0.09f);
            float seam = sd_rbox(u, v + 0.21f, 0.66f, 0.075f, 0.03f);
            return std::max(std::min(body, tab), -seam);
        }
        case ActionIcon::Disc: {
            float r = std::hypot(u, v);
            float disc = std::max(r - 0.86f, 0.22f - r);
            float hub_groove = std::abs(r - 0.40f) - 0.065f;
            return std::max(disc, -hub_groove);
        }
        case ActionIcon::Refresh:
        case ActionIcon::Reset: {
            float mu = (icon == ActionIcon::Reset) ? -u : u;
            float r = std::hypot(mu, v);
            float a = std::atan2(v, mu);
            const float gap_a = 0.52f;
            float d_arc = 1e6f;
            if (a >= -gap_a && a <= gap_a) {
                float ex = std::cos(gap_a) * 0.64f;
                float ey = std::sin(gap_a) * 0.64f;
                float d1 = std::hypot(mu - ex, v - ey) - 0.145f;
                float d2 = std::hypot(mu - ex, v + ey) - 0.145f;
                d_arc = std::min(d1, d2);
            } else {
                d_arc = std::abs(r - 0.64f) - 0.145f;
            }
            float d_head = sd_triangle(mu, v, 0.86f, -0.58f, 0.26f, -0.32f, 0.78f, -0.02f);
            return std::min(d_arc, d_head);
        }
        case ActionIcon::Steam: {
            float r = std::hypot(u, v);
            float outer_ring = std::abs(r - 0.78f) - 0.105f;
            float d_hi = std::hypot(u - 0.24f, v + 0.18f);
            float d_lo = std::hypot(u + 0.16f, v - 0.34f);
            float joint_hi = d_hi - 0.29f;
            float joint_lo = d_lo - 0.22f;
            float rod = sd_segment(u, v, 0.24f, -0.18f, -0.16f, 0.34f) - 0.115f;
            float entry_arm = sd_segment(u, v, -0.78f, 0.10f, -0.16f, 0.34f) - 0.095f;
            float solid = std::min({outer_ring, joint_hi, joint_lo, rod, entry_arm});
            float hole_hi = 0.125f - d_hi;
            float hole_lo = 0.085f - d_lo;
            return std::max({solid, hole_hi, hole_lo});
        }
        case ActionIcon::Launch: {
            float sw = 0.105f;
            float b_bot = sd_segment(u, v, -0.70f, 0.70f, 0.46f, 0.70f) - sw;
            float b_left = sd_segment(u, v, -0.70f, -0.46f, -0.70f, 0.70f) - sw;
            float b_top = sd_segment(u, v, -0.70f, -0.46f, -0.08f, -0.46f) - sw;
            float b_right = sd_segment(u, v, 0.46f, 0.08f, 0.46f, 0.70f) - sw;
            float shaft = sd_segment(u, v, -0.10f, 0.10f, 0.70f, -0.70f) - sw;
            float tip_h = sd_segment(u, v, 0.18f, -0.72f, 0.72f, -0.72f) - sw;
            float tip_v = sd_segment(u, v, 0.72f, -0.72f, 0.72f, -0.18f) - sw;
            return std::min({b_bot, b_left, b_top, b_right, shaft, tip_h, tip_v});
        }
        case ActionIcon::Settings: {
            float r = std::hypot(u, v);
            float a = std::atan2(v, u);
            const float sector = kPi * 0.25f;  // 8 teeth
            float a_fold = std::fmod(a + 2.0f * kPi + sector * 0.5f, sector) - sector * 0.5f;
            float ru = r * std::cos(a_fold);
            float rv = r * std::sin(a_fold);
            float teeth = sd_rbox(ru - 0.66f, rv, 0.20f, 0.135f, 0.05f);
            float body = r - 0.58f;
            float hole = 0.26f - r;
            return std::max(std::min(body, teeth), hole);
        }
        case ActionIcon::None:
        default:
            return 1e6f;
    }
}

void draw_action_icon(
    CanvasView dst, float cx, float cy, float size,
    ActionIcon icon, const TextPalette& palette, float alpha, float glow_boost) {
    if (!dst.valid() || icon == ActionIcon::None || size <= 2.0f || alpha <= 0.0f) return;
    const float half = size * 0.5f;
    const float inv_half = 1.0f / half;
    const float aa = 1.15f * inv_half;
    const int pad = (palette.has_glow && glow_boost > 0.0f) ? 4 : 2;
    const int ix0 = std::max(0, int(std::floor(cx - half - float(pad))));
    const int iy0 = std::max(0, int(std::floor(cy - half - float(pad))));
    const int ix1 = std::min(dst.w, int(std::ceil(cx + half + float(pad) + 1.0f)));
    const int iy1 = std::min(dst.h, int(std::ceil(cy + half + float(pad) + 1.5f)));
    if (ix0 >= ix1 || iy0 >= iy1) return;

    const float sh_off = std::max(1.0f, size * 0.07f);
    const uint32_t shr = f_to_u8(palette.edge.r);
    const uint32_t shg = f_to_u8(palette.edge.g);
    const uint32_t shb = f_to_u8(palette.edge.b);
    const float sh_a = 0.78f * palette.edge.a * alpha;

    const bool do_glow = palette.has_glow && glow_boost > 0.0f;
    const uint32_t glr = f_to_u8(palette.glow.r);
    const uint32_t glg = f_to_u8(palette.glow.g);
    const uint32_t glb = f_to_u8(palette.glow.b);
    const float gl_a = palette.glow.a * std::min(1.0f, glow_boost * 0.72f) * alpha;

    for (int py = iy0; py < iy1; ++py) {
        const float fy = float(py) + 0.5f;
        const float v = (fy - cy) * inv_half;
        const float v_sh = (fy - sh_off - cy) * inv_half;
        const float t = clamp01((v + 0.88f) / 1.76f);
        Rgba col = (t < 0.5f) ? mix(palette.top, palette.mid, t * 2.0f)
                              : mix(palette.mid, palette.bottom, (t - 0.5f) * 2.0f);
        const uint32_t fr = f_to_u8(col.r);
        const uint32_t fg = f_to_u8(col.g);
        const uint32_t fb = f_to_u8(col.b);
        uint32_t* row = dst.row(py);
        for (int px = ix0; px < ix1; ++px) {
            const float fx = float(px) + 0.5f;
            const float u = (fx - cx) * inv_half;
            const float d = sd_action_icon(icon, u, v);
            if (do_glow && d < 0.45f) {
                float gcov = clamp01(1.0f - std::max(0.0f, d) / 0.45f);
                gcov *= gcov;
                if (gcov > 0.01f) blend_px_u8(row[px], glr, glg, glb, f_to_u8(gl_a * gcov));
            }
            const float d_sh = sd_action_icon(icon, (fx - sh_off * 0.75f - cx) * inv_half, v_sh);
            const float sh_cov = clamp01(0.5f - d_sh / aa);
            if (sh_cov > 0.0f) {
                blend_px_u8(row[px], shr, shg, shb, f_to_u8(sh_a * sh_cov));
            }
            const float cov = clamp01(0.5f - d / aa);
            if (cov > 0.0f) {
                blend_px_u8(row[px], fr, fg, fb, f_to_u8(alpha * cov));
            }
        }
    }
}

RectF draw_engraved_action(
    CanvasView dst, FontCache& fonts, float x, float cy,
    const std::string& label, float px, bool hovered, bool emphasized, bool enabled, TextAlign align,
    ActionIcon icon) {
    const TextPalette& pal = !enabled ? kPaletteDisabled
                           : hovered  ? kPaletteSelected
                           : emphasized ? kPaletteGold
                                        : kPaletteAction;

    auto [tw, th] = measure_gow_text(fonts, label, px, true, true, 0.06f, false);
    const bool has_icon = (icon != ActionIcon::None);
    const float icon_sz = has_icon ? std::max(11.0f, px * 1.04f) : 0.0f;
    const float icon_gap = has_icon ? std::max(5.0f, px * 0.44f) : 0.0f;
    const float content_w = tw + (has_icon ? (icon_sz + icon_gap) : 0.0f);

    float tx = x;
    if (align == TextAlign::Right) tx = x - content_w;
    else if (align == TextAlign::Center) tx = x - content_w * 0.5f;

    float pad_x = 8.0f, pad_y = 5.0f;
    float bx = tx - pad_x;
    float by = cy - th * 0.5f - pad_y;
    float bw = content_w + pad_x * 2.0f;
    float bh = th + pad_y * 2.0f;

    int ix0 = std::max(0, int(std::floor(bx)));
    int ix1 = std::min(dst.w, int(std::ceil(bx + bw)));
    int iy0 = std::max(0, int(std::floor(by + 1.0f)));
    int iy1 = std::min(dst.h, int(std::ceil(by + bh - 1.0f)));
    if (ix0 < ix1 && iy0 < iy1) {
        std::vector<uint8_t> veil_a(static_cast<size_t>(ix1 - ix0));
        std::vector<uint8_t> wash_a(static_cast<size_t>(ix1 - ix0), 0);
        for (int px_i = ix0; px_i < ix1; ++px_i) {
            float t = clamp01((float(px_i) - bx) / std::max(1.0f, bw));
            float env = t < 0.18f ? (t / 0.18f) : (t > 0.82f ? (1.0f - t) / 0.18f : 1.0f);
            veil_a[static_cast<size_t>(px_i - ix0)] = f_to_u8(0.42f * env);
            if (enabled && hovered) wash_a[static_cast<size_t>(px_i - ix0)] = f_to_u8(0.16f * env);
            else if (enabled && emphasized) wash_a[static_cast<size_t>(px_i - ix0)] = f_to_u8(0.12f * env);
        }
        const uint32_t wr = hovered ? 143u : 199u;
        const uint32_t wg = hovered ? 184u : 138u;
        const uint32_t wb = hovered ? 245u : 51u;
        for (int py_i = iy0; py_i < iy1; ++py_i) {
            uint32_t* row = dst.row(py_i);
            for (int px_i = ix0; px_i < ix1; ++px_i) {
                const size_t i = static_cast<size_t>(px_i - ix0);
                blend_px_u8(row[px_i], 5u, 4u, 3u, veil_a[i]);
                if (wash_a[i] > 0) blend_px_u8(row[px_i], wr, wg, wb, wash_a[i]);
            }
        }
    }

    const float act_alpha = enabled ? 1.0f : 0.70f;
    const float act_glow = hovered ? 1.15f : (emphasized ? 0.9f : 0.0f);
    float text_x = tx;
    if (has_icon) {
        draw_action_icon(dst, tx + icon_sz * 0.5f, cy, icon_sz, icon, pal, act_alpha, act_glow);
        text_x = tx + icon_sz + icon_gap;
    }

    draw_gow_text(dst, fonts, text_x, cy, label, px, pal, TextAlign::Left,
                  true, true, 0.06f, act_alpha, act_glow, false);

    float uy = cy + th * 0.44f + 2.0f;
    Rgba uc = !enabled   ? Rgba{0.45f, 0.40f, 0.35f, 0.22f}
            : hovered    ? Rgba{0.84f, 0.92f, 1.00f, 0.92f}
            : emphasized ? Rgba{0.94f, 0.76f, 0.38f, 0.78f}
                         : Rgba{0.76f, 0.56f, 0.26f, 0.42f};
    int ux0 = std::max(0, int(std::floor(bx + 2.0f)));
    int ux1 = std::min(dst.w, int(std::ceil(bx + bw - 2.0f)));
    int iuy = int(std::round(uy));
    if (iuy >= 0 && iuy < dst.h) {
        uint32_t* row = dst.row(iuy);
        const uint32_t ur = f_to_u8(uc.r), ug = f_to_u8(uc.g), ub = f_to_u8(uc.b);
        for (int px_i = ux0; px_i < ux1; ++px_i) {
            float t = clamp01((float(px_i) - (bx + 2.0f)) / std::max(1.0f, bw - 4.0f));
            float env = t < 0.18f ? (t / 0.18f) : (t > 0.82f ? (1.0f - t) / 0.18f : 1.0f);
            blend_px_u8(row[px_i], ur, ug, ub, f_to_u8(uc.a * env));
        }
    }

    return {bx, by, bw, bh};
}

RectF draw_inline_input_box(
    CanvasView dst, FontCache& fonts, float cx, float cy,
    float width, float height, const std::string& text, float font_px,
    bool select_all, bool show_caret, bool has_error) {
    const float bx = cx - width * 0.5f;
    const float by = cy - height * 0.5f;
    const float r = std::max(3.0f, height * 0.20f);

    // Subtle outer glow (steel-blue when active, crimson when validation failed)
    const Rgba glow = has_error ? Rgba{0.92f, 0.36f, 0.26f, 0.28f} : Rgba{0.68f, 0.82f, 1.00f, 0.26f};
    draw_rounded_box(dst, bx - 2.0f, by - 2.0f, width + 4.0f, height + 4.0f, r + 2.0f, glow, glow);

    // Outer engraved border
    const Rgba rim_top = has_error ? Rgba{0.96f, 0.54f, 0.44f, 0.96f} : Rgba{0.84f, 0.91f, 1.00f, 0.96f};
    const Rgba rim_bot = has_error ? Rgba{0.62f, 0.24f, 0.18f, 0.96f} : Rgba{0.50f, 0.62f, 0.84f, 0.96f};
    draw_rounded_box(dst, bx, by, width, height, r, rim_top, rim_bot);

    // Recessed obsidian interior
    const float inset = 1.6f;
    draw_rounded_box(dst, bx + inset, by + inset, width - inset * 2.0f, height - inset * 2.0f,
                     std::max(1.5f, r - 1.2f),
                     {0.04f, 0.045f, 0.06f, 0.94f}, {0.07f, 0.065f, 0.075f, 0.94f});

    // Centered typed text (with optional select-all highlight + blinking caret)
    std::string disp = ellipsize_to_width(fonts, text, font_px, std::max(24.0f, width - 22.0f),
                                          false, false, 0.02f, false);
    auto [tw, th] = measure_gow_text(fonts, disp, font_px, false, false, 0.02f, false);
    if (select_all && !disp.empty()) {
        const float hl_w = std::min(width - 12.0f, tw + 8.0f);
        const float hl_h = std::min(height - 8.0f, std::max(font_px + 4.0f, th + 4.0f));
        fill_rect_alpha(dst, cx - hl_w * 0.5f, cy - hl_h * 0.5f, hl_w, hl_h,
                        {0.46f, 0.64f, 0.92f, 0.34f});
    }
    if (!disp.empty()) {
        draw_gow_text(dst, fonts, cx, cy, disp, font_px, kPaletteSelected,
                      TextAlign::Center, false, false, 0.02f, 1.0f, 0.55f, false);
    }
    if (show_caret && !select_all) {
        const float caret_x = disp.empty() ? cx : (cx + tw * 0.5f + 2.5f);
        const float caret_h = std::min(height - 9.0f, font_px * 1.12f);
        fill_rect_alpha(dst, std::min(bx + width - 6.0f, caret_x), cy - caret_h * 0.5f,
                        1.8f, caret_h, {0.96f, 0.97f, 1.00f, 0.95f});
    }
    return {bx, by, width, height};
}

float measure_stone_keycap_width(FontCache& fonts, const std::string& key_label, float height) {
    std::string up = key_label;
    for (char& c : up) {
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 32);
    }
    float font_px = height * (up.size() <= 2 ? 0.46f : 0.39f);
    AlphaMask lm = render_text_mask(fonts, up, font_px, false, true, 0.04f, false);
    return std::max(height * 1.04f, float(lm.w) + height * 0.62f);
}

float draw_stone_keycap(
    CanvasView dst, FontCache& fonts, float x, float cy,
    const std::string& key_label, float height, bool hovered, bool enabled) {
    std::string up = key_label;
    for (char& c : up) {
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 32);
    }
    float font_px = height * (up.size() <= 2 ? 0.46f : 0.39f);
    AlphaMask lm = render_text_mask(fonts, up, font_px, false, true, 0.04f, false);
    float cap_w = std::max(height * 1.04f, float(lm.w) + height * 0.62f);
    float cap_h = height;
    float y = cy - cap_h * 0.5f;
    float r = cap_h * 0.22f;
    float alpha = enabled ? 1.0f : 0.45f;

    draw_rounded_box(dst, x + 1.2f, y + 2.0f, cap_w, cap_h, r,
                     {0.0f, 0.0f, 0.0f, 0.72f * alpha}, {0.0f, 0.0f, 0.0f, 0.72f * alpha});
    if (hovered && enabled) {
        draw_rounded_box(dst, x - 1.5f, y - 1.5f, cap_w + 3.0f, cap_h + 3.0f, r + 1.5f,
                         {0.84f, 0.90f, 1.0f, 0.26f}, {0.84f, 0.90f, 1.0f, 0.26f});
    }
    draw_rounded_box(dst, x, y, cap_w, cap_h, r,
                     {0.04f, 0.03f, 0.02f, 0.96f * alpha}, {0.04f, 0.03f, 0.02f, 0.96f * alpha});
    Rgba g_top = (hovered && enabled) ? Rgba{1.00f, 0.94f, 0.72f, alpha} : Rgba{0.88f, 0.68f, 0.34f, alpha};
    Rgba g_bot = (hovered && enabled) ? Rgba{0.62f, 0.44f, 0.18f, alpha} : Rgba{0.46f, 0.32f, 0.14f, alpha};
    draw_rounded_box(dst, x + 1.2f, y + 1.2f, cap_w - 2.4f, cap_h - 2.4f, std::max(1.0f, r - 1.0f), g_top, g_bot);
    draw_rounded_box(dst, x + 2.4f, y + 2.4f, cap_w - 4.8f, cap_h - 4.8f, std::max(1.0f, r - 1.8f),
                     {0.70f, 0.66f, 0.58f, alpha}, {0.29f, 0.26f, 0.22f, alpha});
    float inset = 4.0f;
    Rgba f_top = (hovered && enabled) ? Rgba{0.76f, 0.72f, 0.65f, alpha} : Rgba{0.66f, 0.62f, 0.55f, alpha};
    Rgba f_bot = (hovered && enabled) ? Rgba{0.56f, 0.52f, 0.45f, alpha} : Rgba{0.48f, 0.44f, 0.38f, alpha};
    draw_rounded_box(dst, x + inset, y + inset, cap_w - inset * 2.0f, cap_h - inset * 2.0f,
                     std::max(1.0f, r - 2.6f), f_top, f_bot);

    int tx = int(std::round(x + (cap_w - float(lm.w)) * 0.5f));
    int ty = int(std::round(cy - float(lm.h) * 0.5f));
    const uint32_t hi_a = f_to_u8(0.58f * alpha);
    const uint32_t lo_a = f_to_u8(0.96f * alpha);
    for (int py = 0; py < lm.h; ++py) {
        for (int px = 0; px < lm.w; ++px) {
            uint8_t cv = lm.cov[static_cast<size_t>(py) * static_cast<size_t>(lm.w) + static_cast<size_t>(px)];
            if (cv == 0) continue;
            put_px_u8(dst, tx + px + 1, ty + py + 1, 245u, 235u, 212u, div255(hi_a * cv));
            put_px_u8(dst, tx + px, ty + py, 28u, 20u, 13u, div255(lo_a * cv));
        }
    }
    return cap_w;
}

float draw_pad_button(
    CanvasView dst, FontCache& fonts, float x, float cy,
    const std::string& button, const std::string& controller_type,
    float diameter, bool hovered, bool enabled) {
    float r = diameter * 0.5f;
    float cx = x + r;
    float alpha = enabled ? 1.0f : 0.45f;

    draw_circle_solid(dst, cx + 1.2f, cy + 2.0f, r, {0.0f, 0.0f, 0.0f, 0.72f * alpha});
    if (hovered && enabled) {
        draw_circle_solid(dst, cx, cy, r + 2.0f, {0.84f, 0.90f, 1.0f, 0.28f});
    }
    draw_circle_solid(dst, cx, cy, r, {0.03f, 0.025f, 0.02f, 0.98f * alpha});

    float rim_r = r - 1.2f;
    draw_circle_radial(dst, cx, cy, rim_r, cx - rim_r * 0.4f, cy - rim_r * 0.4f,
                       hovered ? Rgba{1.00f, 0.92f, 0.68f, alpha} : Rgba{0.88f, 0.68f, 0.36f, alpha},
                       {0.26f, 0.18f, 0.09f, alpha});
    draw_circle_solid(dst, cx, cy, r * 0.78f, {0.05f, 0.04f, 0.03f, 0.96f * alpha});

    float face_r = r * 0.72f;
    bool is_xbox_face = (controller_type == "xbox") &&
                        (button == "confirm" || button == "back" || button == "action_x" || button == "action_y");
    if (is_xbox_face) {
        Rgba gem{0.17f, 0.44f, 0.15f, alpha};
        std::string letter = "A";
        if (button == "back") { gem = {0.58f, 0.10f, 0.08f, alpha}; letter = "B"; }
        else if (button == "action_x") { gem = {0.16f, 0.32f, 0.52f, alpha}; letter = "X"; }
        else if (button == "action_y") { gem = {0.76f, 0.50f, 0.12f, alpha}; letter = "Y"; }

        Rgba hi{std::min(1.0f, gem.r * 1.6f + 0.08f), std::min(1.0f, gem.g * 1.6f + 0.08f),
                std::min(1.0f, gem.b * 1.6f + 0.08f), alpha};
        Rgba lo{gem.r * 0.42f, gem.g * 0.42f, gem.b * 0.42f, alpha};
        draw_circle_radial(dst, cx, cy, face_r, cx - face_r * 0.28f, cy - face_r * 0.30f, hi, lo);
        draw_circle_solid(dst, cx - face_r * 0.24f, cy - face_r * 0.28f, face_r * 0.28f,
                          {1.0f, 0.98f, 0.92f, 0.20f * alpha});
        draw_gow_text(dst, fonts, cx, cy + 0.5f, letter, diameter * 0.45f, kPaletteTitle,
                      TextAlign::Center, false, true, 0.0f, alpha, 0.0f, false);
    } else {
        draw_circle_radial(dst, cx, cy, face_r, cx - face_r * 0.25f, cy - face_r * 0.28f,
                           {0.26f, 0.24f, 0.21f, alpha}, {0.12f, 0.11f, 0.10f, alpha});
        float sr = face_r * 0.48f;
        if (button == "dpad_lr") {
            draw_option_arrow(dst, cx - face_r * 0.36f, cy, true, 6.0f, true, false, enabled);
            draw_option_arrow(dst, cx + face_r * 0.36f, cy, false, 6.0f, true, false, enabled);
        } else if (button == "confirm") {
            Rgba c{0.56f, 0.74f, 0.98f, alpha};
            draw_segment_aa(dst, cx - sr, cy - sr, cx + sr, cy + sr, 1.0f, c);
            draw_segment_aa(dst, cx + sr, cy - sr, cx - sr, cy + sr, 1.0f, c);
        } else if (button == "back") {
            Rgba c{0.94f, 0.48f, 0.44f, alpha};
            for (int i = 0; i < 24; ++i) {
                float a0 = (2.0f * kPi * i) / 24.0f;
                float a1 = (2.0f * kPi * (i + 1)) / 24.0f;
                draw_segment_aa(dst, cx + std::cos(a0) * sr, cy + std::sin(a0) * sr,
                                cx + std::cos(a1) * sr, cy + std::sin(a1) * sr, 0.95f, c);
            }
        } else if (button == "action_x") {
            Rgba c{0.88f, 0.62f, 0.78f, alpha};
            float q = sr * 0.92f;
            draw_segment_aa(dst, cx - q, cy - q, cx + q, cy - q, 0.9f, c);
            draw_segment_aa(dst, cx + q, cy - q, cx + q, cy + q, 0.9f, c);
            draw_segment_aa(dst, cx + q, cy + q, cx - q, cy + q, 0.9f, c);
            draw_segment_aa(dst, cx - q, cy + q, cx - q, cy - q, 0.9f, c);
        } else if (button == "action_y") {
            Rgba c{0.46f, 0.84f, 0.68f, alpha};
            float x0 = cx, y0 = cy - sr * 1.08f;
            float x1 = cx + sr * 1.04f, y1 = cy + sr * 0.82f;
            float x2 = cx - sr * 1.04f, y2 = cy + sr * 0.82f;
            draw_segment_aa(dst, x0, y0, x1, y1, 0.9f, c);
            draw_segment_aa(dst, x1, y1, x2, y2, 0.9f, c);
            draw_segment_aa(dst, x2, y2, x0, y0, 0.9f, c);
        }
    }
    return diameter;
}

namespace {

void draw_dir_triangle(CanvasView dst, float cx, float cy, float size, int dir, const Rgba& col) {
    // dir: 0=up, 1=down, 2=left, 3=right
    float half = size * 0.5f;
    float w = size * 0.58f;
    float x0, y0, x1, y1, x2, y2;
    if (dir == 0) {        // up
        x0 = cx; y0 = cy - half;
        x1 = cx - w; y1 = cy + half;
        x2 = cx + w; y2 = cy + half;
    } else if (dir == 1) { // down
        x0 = cx; y0 = cy + half;
        x1 = cx - w; y1 = cy - half;
        x2 = cx + w; y2 = cy - half;
    } else if (dir == 2) { // left
        x0 = cx - half; y0 = cy;
        x1 = cx + half; y1 = cy - w;
        x2 = cx + half; y2 = cy + w;
    } else {               // right
        x0 = cx + half; y0 = cy;
        x1 = cx - half; y1 = cy - w;
        x2 = cx - half; y2 = cy + w;
    }
    int ix0 = std::max(0, int(std::floor(std::min({x0, x1, x2}) - 1.0f)));
    int ix1 = std::min(dst.w, int(std::ceil(std::max({x0, x1, x2}) + 1.0f)));
    int iy0 = std::max(0, int(std::floor(std::min({y0, y1, y2}) - 1.0f)));
    int iy1 = std::min(dst.h, int(std::ceil(std::max({y0, y1, y2}) + 1.0f)));
    auto edge = [](float ax, float ay, float bx, float by, float px, float py) {
        return (px - ax) * (by - ay) - (py - ay) * (bx - ax);
    };
    float area = edge(x0, y0, x1, y1, x2, y2);
    float sgn = (area >= 0.0f) ? 1.0f : -1.0f;
    const uint32_t cr = f_to_u8(col.r), cg = f_to_u8(col.g), cb = f_to_u8(col.b);
    for (int py = iy0; py < iy1; ++py) {
        uint32_t* row = dst.row(py);
        float fy = float(py) + 0.5f;
        for (int px = ix0; px < ix1; ++px) {
            float fx = float(px) + 0.5f;
            float e0 = edge(x0, y0, x1, y1, fx, fy) * sgn;
            float e1 = edge(x1, y1, x2, y2, fx, fy) * sgn;
            float e2 = edge(x2, y2, x0, y0, fx, fy) * sgn;
            float m = std::min({e0, e1, e2});
            if (m > -1.0f) {
                float cov = clamp01(0.5f + m * 0.65f);
                blend_px_u8(row[px], cr, cg, cb, f_to_u8(col.a * cov));
            }
        }
    }
}

RectF draw_bronze_plate(CanvasView dst, FontCache& fonts, float cx, float cy,
                        float w, float h, float radius, const std::string& label,
                        float font_px, bool hovered, bool enabled) {
    float x = cx - w * 0.5f;
    float y = cy - h * 0.5f;
    float alpha = enabled ? 1.0f : 0.45f;

    draw_rounded_box(dst, x + 1.2f, y + 2.0f, w, h, radius,
                     {0.0f, 0.0f, 0.0f, 0.72f * alpha}, {0.0f, 0.0f, 0.0f, 0.72f * alpha});
    if (hovered && enabled) {
        draw_rounded_box(dst, x - 1.8f, y - 1.8f, w + 3.6f, h + 3.6f, radius + 1.5f,
                         {0.84f, 0.90f, 1.0f, 0.28f}, {0.84f, 0.90f, 1.0f, 0.28f});
    }
    draw_rounded_box(dst, x, y, w, h, radius,
                     {0.03f, 0.025f, 0.02f, 0.98f * alpha}, {0.03f, 0.025f, 0.02f, 0.98f * alpha});
    Rgba rim_top = (hovered && enabled) ? Rgba{1.00f, 0.92f, 0.68f, alpha} : Rgba{0.88f, 0.68f, 0.36f, alpha};
    Rgba rim_bot = (hovered && enabled) ? Rgba{0.56f, 0.40f, 0.16f, alpha} : Rgba{0.34f, 0.23f, 0.11f, alpha};
    draw_rounded_box(dst, x + 1.1f, y + 1.1f, w - 2.2f, h - 2.2f, std::max(1.0f, radius - 0.9f), rim_top, rim_bot);
    draw_rounded_box(dst, x + 2.4f, y + 2.4f, w - 4.8f, h - 4.8f, std::max(1.0f, radius - 1.8f),
                     {0.24f, 0.22f, 0.19f, alpha}, {0.11f, 0.10f, 0.09f, alpha});
    if (!label.empty()) {
        draw_gow_text(dst, fonts, cx, cy + 0.5f, label, font_px,
                      hovered ? kPaletteSelected : kPaletteTitle,
                      TextAlign::Center, false, true, 0.04f, alpha, hovered ? 0.55f : 0.0f, false);
    }
    return {x, y, w, h};
}

RectF draw_stone_disc_base(CanvasView dst, float cx, float cy, float diameter, bool hovered, bool enabled) {
    float r = diameter * 0.5f;
    float alpha = enabled ? 1.0f : 0.45f;
    draw_circle_solid(dst, cx + 1.2f, cy + 2.0f, r, {0.0f, 0.0f, 0.0f, 0.72f * alpha});
    if (hovered && enabled) {
        draw_circle_solid(dst, cx, cy, r + 2.0f, {0.84f, 0.90f, 1.0f, 0.28f});
    }
    draw_circle_solid(dst, cx, cy, r, {0.03f, 0.025f, 0.02f, 0.98f * alpha});
    float rim_r = r - 1.2f;
    draw_circle_radial(dst, cx, cy, rim_r, cx - rim_r * 0.4f, cy - rim_r * 0.4f,
                       hovered ? Rgba{1.00f, 0.92f, 0.68f, alpha} : Rgba{0.88f, 0.68f, 0.36f, alpha},
                       {0.26f, 0.18f, 0.09f, alpha});
    draw_circle_solid(dst, cx, cy, r * 0.78f, {0.05f, 0.04f, 0.03f, 0.96f * alpha});
    float face_r = r * 0.72f;
    draw_circle_radial(dst, cx, cy, face_r, cx - face_r * 0.25f, cy - face_r * 0.28f,
                       {0.26f, 0.24f, 0.21f, alpha}, {0.12f, 0.11f, 0.10f, alpha});
    return {cx - r, cy - r, diameter, diameter};
}

}  // namespace

RectF draw_pad_glyph_centered(
    CanvasView dst, FontCache& fonts, float cx, float cy,
    const std::string& glyph_id, const std::string& controller_type,
    float size, bool hovered, bool enabled) {
    const bool is_ps = (controller_type == "playstation");
    const float alpha = enabled ? 1.0f : 0.45f;
    const Rgba gold_glyph = hovered ? Rgba{0.94f, 0.97f, 1.0f, alpha} : Rgba{0.93f, 0.78f, 0.44f, alpha};

    // Face buttons (Cross/A, Circle/B, Square/X, Triangle/Y)
    if (glyph_id == "Cross" || glyph_id == "A") {
        draw_pad_button(dst, fonts, cx - size * 0.5f, cy, "confirm", controller_type, size, hovered, enabled);
        return {cx - size * 0.5f, cy - size * 0.5f, size, size};
    }
    if (glyph_id == "Circle" || glyph_id == "B") {
        draw_pad_button(dst, fonts, cx - size * 0.5f, cy, "back", controller_type, size, hovered, enabled);
        return {cx - size * 0.5f, cy - size * 0.5f, size, size};
    }
    if (glyph_id == "Square" || glyph_id == "X") {
        draw_pad_button(dst, fonts, cx - size * 0.5f, cy, "action_x", controller_type, size, hovered, enabled);
        return {cx - size * 0.5f, cy - size * 0.5f, size, size};
    }
    if (glyph_id == "Triangle" || glyph_id == "Y") {
        draw_pad_button(dst, fonts, cx - size * 0.5f, cy, "action_y", controller_type, size, hovered, enabled);
        return {cx - size * 0.5f, cy - size * 0.5f, size, size};
    }

    // Shoulders (L1/R1 or LB/RB)
    if (glyph_id == "L1" || glyph_id == "LB") {
        return draw_bronze_plate(dst, fonts, cx, cy, size * 1.48f, size * 0.84f, size * 0.34f,
                                 is_ps ? "L1" : "LB", size * 0.40f, hovered, enabled);
    }
    if (glyph_id == "R1" || glyph_id == "RB") {
        return draw_bronze_plate(dst, fonts, cx, cy, size * 1.48f, size * 0.84f, size * 0.34f,
                                 is_ps ? "R1" : "RB", size * 0.40f, hovered, enabled);
    }

    // Triggers (L2/R2 or LT/RT)
    if (glyph_id == "L2" || glyph_id == "LT") {
        return draw_bronze_plate(dst, fonts, cx, cy, size * 1.32f, size * 0.98f, size * 0.28f,
                                 is_ps ? "L2" : "LT", size * 0.40f, hovered, enabled);
    }
    if (glyph_id == "R2" || glyph_id == "RT") {
        return draw_bronze_plate(dst, fonts, cx, cy, size * 1.32f, size * 0.98f, size * 0.28f,
                                 is_ps ? "R2" : "RT", size * 0.40f, hovered, enabled);
    }

    // Stick clicks (L3/R3 or LS/RS)
    if (glyph_id == "L3" || glyph_id == "LS" || glyph_id == "R3" || glyph_id == "RS") {
        RectF r = draw_stone_disc_base(dst, cx, cy, size, hovered, enabled);
        const char* lbl = (glyph_id == "L3" || glyph_id == "LS") ? (is_ps ? "L3" : "LS") : (is_ps ? "R3" : "RS");
        draw_gow_text(dst, fonts, cx, cy + 0.5f, lbl, size * 0.38f,
                      hovered ? kPaletteSelected : kPaletteTitle,
                      TextAlign::Center, false, true, 0.02f, alpha, 0.0f, false);
        return r;
    }

    // Start / Menu & Select / View
    if (glyph_id == "Start" || glyph_id == "Menu") {
        RectF r = draw_bronze_plate(dst, fonts, cx, cy, size * 1.42f, size * 0.82f, size * 0.38f,
                                    "", size * 0.38f, hovered, enabled);
        if (is_ps) {
            draw_dir_triangle(dst, cx + size * 0.04f, cy, size * 0.36f, 3, gold_glyph);
        } else {
            float lw = size * 0.46f;
            for (int k = -1; k <= 1; ++k) {
                float ly = cy + float(k) * size * 0.16f;
                draw_segment_aa(dst, cx - lw * 0.5f, ly, cx + lw * 0.5f, ly, 0.9f, gold_glyph);
            }
        }
        return r;
    }
    if (glyph_id == "Select" || glyph_id == "View") {
        RectF r = draw_bronze_plate(dst, fonts, cx, cy, size * 1.42f, size * 0.82f, size * 0.38f,
                                    "", size * 0.38f, hovered, enabled);
        float rw = size * 0.44f, rh = size * 0.24f;
        draw_segment_aa(dst, cx - rw * 0.5f, cy - rh * 0.5f, cx + rw * 0.5f, cy - rh * 0.5f, 0.8f, gold_glyph);
        draw_segment_aa(dst, cx + rw * 0.5f, cy - rh * 0.5f, cx + rw * 0.5f, cy + rh * 0.5f, 0.8f, gold_glyph);
        draw_segment_aa(dst, cx + rw * 0.5f, cy + rh * 0.5f, cx - rw * 0.5f, cy + rh * 0.5f, 0.8f, gold_glyph);
        draw_segment_aa(dst, cx - rw * 0.5f, cy + rh * 0.5f, cx - rw * 0.5f, cy - rh * 0.5f, 0.8f, gold_glyph);
        return r;
    }

    // D-pad directions
    int dpad_dir = -1;
    if (glyph_id == "Up" || glyph_id == "DUp") dpad_dir = 0;
    else if (glyph_id == "Down" || glyph_id == "DDown") dpad_dir = 1;
    else if (glyph_id == "Left" || glyph_id == "DLeft") dpad_dir = 2;
    else if (glyph_id == "Right" || glyph_id == "DRight") dpad_dir = 3;
    if (dpad_dir >= 0) {
        RectF r = draw_stone_disc_base(dst, cx, cy, size, hovered, enabled);
        draw_dir_triangle(dst, cx, cy, size * 0.38f, dpad_dir, gold_glyph);
        return r;
    }

    // Left / Right Stick directions (LsUp..RsRight)
    int stick_dir = -1;
    bool is_left_stick = (glyph_id.rfind("Ls", 0) == 0);
    bool is_right_stick = (glyph_id.rfind("Rs", 0) == 0);
    if (is_left_stick || is_right_stick) {
        std::string_view suffix(glyph_id.c_str() + 2);
        if (suffix == "Up") stick_dir = 0;
        else if (suffix == "Down") stick_dir = 1;
        else if (suffix == "Left") stick_dir = 2;
        else if (suffix == "Right") stick_dir = 3;
    }
    if (stick_dir >= 0) {
        float w = size * 1.56f;
        float h = size * 0.96f;
        RectF r = draw_bronze_plate(dst, fonts, cx, cy, w, h, h * 0.46f, "", size * 0.36f, hovered, enabled);
        draw_gow_text(dst, fonts, cx - size * 0.24f, cy + 0.5f, is_left_stick ? "L" : "R", size * 0.42f,
                      hovered ? kPaletteSelected : kPaletteTitle,
                      TextAlign::Center, false, true, 0.0f, alpha, 0.0f, false);
        draw_dir_triangle(dst, cx + size * 0.28f, cy, size * 0.34f, stick_dir, gold_glyph);
        return r;
    }

    // Fallback plate (e.g. "..." while capturing)
    return draw_bronze_plate(dst, fonts, cx, cy, size * 1.6f, size * 0.92f, size * 0.24f,
                             glyph_id, size * 0.40f, hovered, enabled);
}

RectF draw_vertical_scrollbar(CanvasView dst, float x, float y0, float y1, float width,
                              int total_items, int visible_items, int scroll_pos,
                              bool hovered, bool dragging) {
    RectF track{x, y0, width, std::max(0.0f, y1 - y0)};
    if (!dst.valid() || total_items <= visible_items || track.h < 12.0f || width < 2.0f) {
        return track;
    }

    const float r = width * 0.5f;
    // Recessed obsidian-bronze track
    draw_rounded_box(dst, x, y0, width, track.h, r,
                     Rgba{0.05f, 0.04f, 0.03f, 0.72f},
                     Rgba{0.08f, 0.06f, 0.04f, 0.72f});
    draw_segment_aa(dst, x + 0.5f, y0 + r, x + 0.5f, y1 - r, 0.5f, {0.46f, 0.34f, 0.17f, 0.38f});
    draw_segment_aa(dst, x + width - 0.5f, y0 + r, x + width - 0.5f, y1 - r, 0.5f, {0.46f, 0.34f, 0.17f, 0.38f});

    const int max_scroll = std::max(1, total_items - visible_items);
    const float clamped_pos = float(std::clamp(scroll_pos, 0, max_scroll));
    const float thumb_h = std::max(28.0f, track.h * (float(visible_items) / float(total_items)));
    const float travel = std::max(0.0f, track.h - thumb_h);
    const float thumb_y = y0 + (clamped_pos / float(max_scroll)) * travel;

    const bool lit = hovered || dragging;
    const Rgba thumb_top = lit ? Rgba{1.00f, 0.90f, 0.56f, 0.96f}
                               : Rgba{0.86f, 0.68f, 0.34f, 0.86f};
    const Rgba thumb_bot = lit ? Rgba{0.80f, 0.56f, 0.22f, 0.96f}
                               : Rgba{0.58f, 0.40f, 0.16f, 0.86f};
    const Rgba hi_col = lit ? Rgba{1.00f, 0.95f, 0.78f, 0.78f}
                            : Rgba{0.96f, 0.84f, 0.54f, 0.48f};

    draw_rounded_box(dst, x + 0.5f, thumb_y, std::max(2.0f, width - 1.0f), thumb_h,
                     std::max(1.0f, r - 0.5f), thumb_top, thumb_bot);
    draw_segment_aa(dst, x + width * 0.35f, thumb_y + r, x + width * 0.35f, thumb_y + thumb_h - r,
                    0.5f, hi_col);
    return track;
}

}  // namespace gowc
