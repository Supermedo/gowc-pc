// SuperMedo God of War Collection PC - PC feature: CPU drawing, generated art and text (see pc_ui.h).
#include "platform/pc_ui.h"

#ifdef _WIN32
#include <windows.h>
#else
#include "platform/linux_compat.h"
#include "platform/linux_font.h"
#endif

#include <algorithm>
#include <cmath>
#include <cstring>
#include <mutex>
#include <unordered_map>
#include <vector>

#include "platform/input_bindings.h"

namespace gowc::platform::ui {
namespace {

namespace bd = gowc::platform::bindings;

inline float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
inline Rgba mix(Rgba a, Rgba b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t}; }
inline Rgba rgb(float r, float g, float b) { return {r, g, b, 1}; }

// "over" with a straight colour and a coverage
inline void put(Canvas& c, int x, int y, Rgba col, float cov) {
    if (x < 0 || y < 0 || x >= c.w || y >= c.h) return;
    const float a = clamp01(col.a * cov);
    if (a <= 0.0f) return;
    uint32_t& d = c.px[size_t(y) * c.stride + x];
    const float k = 1.0f - a;
    const float db = float(d & 0xff), dg = float((d >> 8) & 0xff), dr = float((d >> 16) & 0xff), da = float(d >> 24);
    const float nb = clamp01(col.b) * a * 255.0f + db * k, ng = clamp01(col.g) * a * 255.0f + dg * k;
    const float nr = clamp01(col.r) * a * 255.0f + dr * k, na = a * 255.0f + da * k;
    d = uint32_t(nb + 0.5f) | uint32_t(ng + 0.5f) << 8 | uint32_t(nr + 0.5f) << 16 | uint32_t(std::min(255.0f, na + 0.5f)) << 24;
}

// a little stable noise for the stone
inline float noise(int x, int y) {
    uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return float(h & 0xffff) / 65535.0f;
}

// signed distances (pixels)
inline float sd_circle(float x, float y, float r) { return std::sqrt(x * x + y * y) - r; }
inline float sd_rbox(float x, float y, float hw, float hh, float r) {
    const float qx = std::fabs(x) - hw + r, qy = std::fabs(y) - hh + r;
    const float ox = std::max(qx, 0.0f), oy = std::max(qy, 0.0f);
    return std::sqrt(ox * ox + oy * oy) + std::min(std::max(qx, qy), 0.0f) - r;
}

template <class F>
void each(Canvas& c, float x0, float y0, float x1, float y1, F f) {
    const int ix0 = std::max(0, int(std::floor(x0))), iy0 = std::max(0, int(std::floor(y0)));
    const int ix1 = std::min(c.w, int(std::ceil(x1)) + 1), iy1 = std::min(c.h, int(std::ceil(y1)) + 1);
    for (int y = iy0; y < iy1; ++y)
        for (int x = ix0; x < ix1; ++x) f(x, y, float(x) + 0.5f, float(y) + 0.5f);
}

// ---- text: Palatino Linotype bold glyphs rendered by GDI into coverage masks (cached)

struct Glyph {
    int w = 0, h = 0, ox = 0, base = 0;   // mask size, left pad, baseline row
    float adv = 0;
    std::vector<uint8_t> cov;
};
std::mutex g_font_lock;
std::unordered_map<uint64_t, Glyph> g_glyphs;

const Glyph& glyph(wchar_t ch, int em) {
    const uint64_t key = uint64_t(ch) | uint64_t(em) << 32;
    auto it = g_glyphs.find(key);
    if (it != g_glyphs.end()) return it->second;
    Glyph g;
#ifdef _WIN32
    HDC dc = CreateCompatibleDC(nullptr);
    HFONT f = CreateFontW(-em, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                          ANTIALIASED_QUALITY, VARIABLE_PITCH, L"Palatino Linotype");
    HGDIOBJ old = SelectObject(dc, f);
    TEXTMETRICW tm{};
    GetTextMetricsW(dc, &tm);
    SIZE sz{};
    GetTextExtentPoint32W(dc, &ch, 1, &sz);
    const int pad = em / 4 + 2;
    g.w = sz.cx + pad * 2;
    g.h = tm.tmHeight + pad * 2;
    g.ox = pad;
    g.base = pad + tm.tmAscent;
    g.adv = float(sz.cx);
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = g.w;
    bi.bmiHeader.biHeight = -g.h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    HBITMAP bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (bm && bits) {
        HGDIOBJ oldbm = SelectObject(dc, bm);
        std::memset(bits, 0, size_t(g.w) * g.h * 4);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(255, 255, 255));
        TextOutW(dc, pad, pad, &ch, 1);
        GdiFlush();
        g.cov.resize(size_t(g.w) * g.h);
        const uint8_t* p = static_cast<const uint8_t*>(bits);
        for (size_t i = 0; i < g.cov.size(); ++i) g.cov[i] = p[i * 4 + 1];
        SelectObject(dc, oldbm);
        DeleteObject(bm);
    }
    SelectObject(dc, old);
    DeleteObject(f);
    DeleteDC(dc);
#else
    if (!gowc::platform::linux_font::rasterize_glyph(int(ch), em, g.w, g.h, g.ox, g.base, g.adv, g.cov)) {
        g.w = std::max(4, em / 2);
        g.h = std::max(4, em);
        g.ox = 1;
        g.base = g.h - 2;
        g.adv = float(g.w);
        g.cov.assign(size_t(g.w) * g.h, 0);
    }
#endif
    return g_glyphs.emplace(key, std::move(g)).first->second;
}

// capital height of Palatino Linotype is about 0.69 em
inline int em_for(float cap_px) { return std::max(6, int(cap_px / 0.69f + 0.5f)); }

struct Run { wchar_t ch; int em; };
void runs(const char* s, float px, std::vector<Run>& out) {
    bool word_start = true;
    for (const char* p = s; *p; ++p) {
        unsigned char ch = static_cast<unsigned char>(*p);
        const bool lower = ch >= 'a' && ch <= 'z';
        const bool big = !lower || word_start;
        word_start = ch == ' ' || ch == '(' || ch == '-' || ch == '/';
        (void)big;
        out.push_back({wchar_t(lower ? ch - 32 : ch), em_for(lower ? px * 0.80f : px)});
    }
}

struct Palette { Rgba top, bottom, edge; };
Palette palette(TextStyle st) {
    switch (st) {
        case kTitle: return {rgb(0.98f, 0.92f, 0.78f), rgb(0.70f, 0.52f, 0.30f), rgb(0.10f, 0.05f, 0.02f)};
        case kItem: return {rgb(0.62f, 0.20f, 0.12f), rgb(0.34f, 0.07f, 0.04f), rgb(0.08f, 0.02f, 0.01f)};
        case kSelected: return {rgb(0.97f, 0.98f, 1.0f), rgb(0.62f, 0.70f, 0.88f), rgb(0.04f, 0.05f, 0.12f)};
        case kGold: return {rgb(1.0f, 0.90f, 0.58f), rgb(0.74f, 0.53f, 0.20f), rgb(0.12f, 0.07f, 0.01f)};
        default: return {rgb(0.78f, 0.76f, 0.72f), rgb(0.52f, 0.50f, 0.47f), rgb(0.05f, 0.05f, 0.05f)};
    }
}

// ---- (issue #28) layers: a panel or a line of text drawn once into its own premultiplied pixels and kept, then
// put over the canvas ("over" is associative, so the picture is the one drawing it straight onto the canvas made).
// The controls screen drew every outline sample of every letter each frame: ~590 ms a frame at 3840x2160.
struct Layer {
    int x0 = 0, y0 = 0, w = 0, h = 0;   // where it goes (canvas pixels) and its size
    std::vector<uint32_t> px;
};

void put_layer(Canvas& c, const Layer& l, int ox, int oy, float alpha) {
    if (alpha <= 0.0f) return;
    const uint32_t ka = uint32_t(std::lround(clamp01(alpha) * 256.0f));
    const int xa = std::max(0, -ox), xb = std::min(l.w, c.w - ox);
    for (int y = 0; y < l.h; ++y) {
        const int dy = oy + y;
        if (dy < 0 || dy >= c.h) continue;
        const uint32_t* s = l.px.data() + size_t(y) * l.w;
        uint32_t* row = c.px + size_t(dy) * c.stride + ox;
        for (int x = xa; x < xb; ++x) {
            const uint32_t p = s[x];
            if (!p) continue;
            uint32_t sb = p & 0xff, sg = (p >> 8) & 0xff, sr = (p >> 16) & 0xff, sa = p >> 24;
            if (ka < 256) { sb = sb * ka >> 8; sg = sg * ka >> 8; sr = sr * ka >> 8; sa = sa * ka >> 8; }
            uint32_t& d = row[x];
            if (!d || sa == 255) { d = sb | sg << 8 | sr << 16 | sa << 24; continue; }
            const uint32_t k = 255 - sa;
            const uint32_t db = d & 0xff, dg = (d >> 8) & 0xff, dr = (d >> 16) & 0xff, da = d >> 24;
            d = std::min(255u, sb + (db * k + 127) / 255) | std::min(255u, sg + (dg * k + 127) / 255) << 8 |
                std::min(255u, sr + (dr * k + 127) / 255) << 16 | std::min(255u, sa + (da * k + 127) / 255) << 24;
        }
    }
}

// the layers kept (key: what was drawn); emptied when they grow past ~64 MB
std::mutex g_layer_lock;
std::unordered_map<std::string, Layer> g_layers;
size_t g_layer_px = 0;
Layer& keep_layer(const std::string& key, Layer&& l) {
    if (g_layers.size() > 400 || g_layer_px + l.px.size() > (16u << 20)) {
        g_layers.clear();
        g_layer_px = 0;
    }
    g_layer_px += l.px.size();
    return g_layers.emplace(key, std::move(l)).first->second;
}
std::string layer_key(char kind, std::initializer_list<float> vs, const char* s = nullptr) {
    std::string k(1, kind);
    for (float v : vs) k.append(reinterpret_cast<const char*>(&v), sizeof v);
    if (s) k += s;
    return k;
}

}  // namespace

void clear(Canvas& c) {
    if (c.sig) { sig_mix(c, uint64_t(0x100)); return; }
    for (int y = 0; y < c.h; ++y) std::memset(c.px + size_t(y) * c.stride, 0, size_t(c.w) * 4);
}

void fill(Canvas& c, float x0, float y0, float x1, float y1, Rgba col) {
    if (c.sig) {
        sig_mix(c, uint64_t(0x200));
        for (float v : {x0, y0, x1, y1, col.r, col.g, col.b, col.a}) sig_mix(c, v);
        return;
    }
    // (issue #28) over a clear pixel the result is the same for every pixel: worked out once
    uint32_t zero_px = 0;
    {
        Canvas one{&zero_px, 1, 1, 1};
        put(one, 0, 0, col, 1.0f);
    }
    each(c, x0, y0, x1, y1, [&](int x, int y, float, float) {
        uint32_t& d = c.px[size_t(y) * c.stride + x];
        if (!d) d = zero_px;
        else put(c, x, y, col, 1.0f);
    });
}

// the stone panel's pixels (the canvas's own coordinates, so the stone grain stays where it was), into `c` moved by
// (-ox, -oy)
static void panel_pixels(Canvas& c, int ox, int oy, float x0, float y0, float x1, float y1, float alpha) {
    const float cx = (x0 + x1) * 0.5f, cy = (y0 + y1) * 0.5f, hw = (x1 - x0) * 0.5f, hh = (y1 - y0) * 0.5f;
    const float r = std::min(hw, hh) * 0.06f + 4.0f;
    const int ix0 = int(std::floor(x0 - 2)), iy0 = int(std::floor(y0 - 2));
    const int ix1 = int(std::ceil(x1 + 2)) + 1, iy1 = int(std::ceil(y1 + 2)) + 1;
    for (int y = iy0; y < iy1; ++y)
        for (int x = ix0; x < ix1; ++x) {
            const float px = float(x) + 0.5f, py = float(y) + 0.5f;
            const float d = sd_rbox(px - cx, py - cy, hw, hh, r);
            const float cov = clamp01(0.5f - d);
            if (cov <= 0) continue;
            // carved stone: dark, lighter toward the top, a grain of noise
            const float t = clamp01((py - y0) / (y1 - y0));
            const float n = noise(x / 2, y / 2) * 0.5f + noise(x, y) * 0.5f;
            float v = 0.13f - 0.06f * t + (n - 0.5f) * 0.035f;
            Rgba col = rgb(v * 1.05f, v * 0.98f, v * 0.88f);
            col.a = 0.94f * alpha;
            // the trims: an outer gold line, a dark gap, an inner thin gold line
            const float in = -d;
            auto band = [&](float a, float b) { return clamp01(in - a + 0.5f) * clamp01(b - in + 0.5f); };
            const float g1 = band(1.0f, 3.5f), g2 = band(7.0f, 8.0f);
            const Rgba gold = mix(rgb(0.95f, 0.80f, 0.45f), rgb(0.55f, 0.38f, 0.14f), t);
            col = mix(col, Rgba{gold.r, gold.g, gold.b, alpha}, std::max(g1, g2 * 0.8f));
            put(c, x - ox, y - oy, col, cov);
        }
}

void panel(Canvas& c, float x0, float y0, float x1, float y1, float alpha) {
    if (c.sig) {
        sig_mix(c, uint64_t(0x300));
        for (float v : {x0, y0, x1, y1, alpha}) sig_mix(c, v);
        return;
    }
    // (issue #28) drawn once into a layer (kept while the panel stays put), then laid over the canvas
    std::lock_guard lk(g_layer_lock);
    const std::string key = layer_key('p', {x0, y0, x1, y1, alpha});
    auto it = g_layers.find(key);
    const Layer* l = it != g_layers.end() ? &it->second : nullptr;
    if (!l) {
        Layer n;
        n.x0 = int(std::floor(x0 - 2));
        n.y0 = int(std::floor(y0 - 2));
        n.w = int(std::ceil(x1 + 2)) + 1 - n.x0;
        n.h = int(std::ceil(y1 + 2)) + 1 - n.y0;
        if (n.w <= 0 || n.h <= 0) return;
        n.px.assign(size_t(n.w) * n.h, 0);
        Canvas lc{n.px.data(), n.w, n.h, n.w};
        panel_pixels(lc, n.x0, n.y0, x0, y0, x1, y1, alpha);
        l = &keep_layer(key, std::move(n));
    }
    put_layer(c, *l, l->x0, l->y0, 1.0f);
}

void rule(Canvas& c, float x0, float x1, float y, float alpha) {
    if (c.sig) {
        sig_mix(c, uint64_t(0x400));
        for (float v : {x0, x1, y, alpha}) sig_mix(c, v);
        return;
    }
    const float cx = (x0 + x1) * 0.5f;
    each(c, x0, y - 6, x1, y + 6, [&](int x, int yy, float px, float py) {
        const float fade = clamp01(std::min(px - x0, x1 - px) / 40.0f);
        float cov = clamp01(1.2f - std::fabs(py - y)) * fade;
        const float dd = std::fabs(px - cx) + std::fabs(py - y) - 5.0f;   // the diamond
        cov = std::max(cov, clamp01(0.5f - dd));
        put(c, x, yy, Rgba{0.86f, 0.68f, 0.34f, alpha}, cov);
    });
}

void image(Canvas& c, float x0, float y0, float x1, float y1, const uint32_t* src, int sw, int sh, float alpha,
           uint64_t key, float grey) {
    if (c.sig) {
        sig_mix(c, uint64_t(0x800));
        sig_mix(c, key);
        for (float v : {x0, y0, x1, y1, alpha, grey}) sig_mix(c, v);
        return;
    }
    if (!src || sw <= 0 || sh <= 0 || alpha <= 0.0f) return;
    const int ix0 = int(std::lround(x0)), iy0 = int(std::lround(y0));
    const int dw = int(std::lround(x1)) - ix0, dh = int(std::lround(y1)) - iy0;
    if (dw <= 0 || dh <= 0) return;
    const float sx = float(sw) / float(dw), sy = float(sh) / float(dh);
    const uint32_t ka = uint32_t(std::lround(clamp01(alpha) * 256.0f));
    const uint32_t kg = uint32_t(std::lround(clamp01(grey) * 256.0f));
    for (int y = 0; y < dh; ++y) {
        const int dy = iy0 + y;
        if (dy < 0 || dy >= c.h) continue;
        const int v0 = std::min(sh - 1, int(float(y) * sy)), v1 = std::max(v0 + 1, std::min(sh, int(float(y + 1) * sy)));
        uint32_t* row = c.px + size_t(dy) * c.stride;
        for (int x = 0; x < dw; ++x) {
            const int dx = ix0 + x;
            if (dx < 0 || dx >= c.w) continue;
            const int u0 = std::min(sw - 1, int(float(x) * sx)), u1 = std::max(u0 + 1, std::min(sw, int(float(x + 1) * sx)));
            uint32_t b = 0, g = 0, r = 0, a = 0, n = 0;
            for (int v = v0; v < v1; ++v) {
                const uint32_t* s = src + size_t(v) * sw;
                for (int u = u0; u < u1; ++u) {
                    const uint32_t p = s[u];
                    b += p & 0xff;
                    g += (p >> 8) & 0xff;
                    r += (p >> 16) & 0xff;
                    a += p >> 24;
                    ++n;
                }
            }
            b /= n; g /= n; r /= n; a /= n;
            if (kg) {
                const uint32_t l = (r * 77 + g * 150 + b * 29) >> 8;
                r = (r * (256 - kg) + l * kg) >> 8;
                g = (g * (256 - kg) + l * kg) >> 8;
                b = (b * (256 - kg) + l * kg) >> 8;
            }
            if (ka < 256) { b = b * ka >> 8; g = g * ka >> 8; r = r * ka >> 8; a = a * ka >> 8; }
            if (!a) continue;
            uint32_t& d = row[dx];
            const uint32_t k = 255 - a;
            const uint32_t nb = b + ((d & 0xff) * k + 127) / 255, ng = g + (((d >> 8) & 0xff) * k + 127) / 255;
            const uint32_t nr = r + (((d >> 16) & 0xff) * k + 127) / 255, na = a + ((d >> 24) * k + 127) / 255;
            d = std::min(255u, nb) | std::min(255u, ng) << 8 | std::min(255u, nr) << 16 | std::min(255u, na) << 24;
        }
    }
}

float text_width(const char* s, float px) {
    std::lock_guard lk(g_font_lock);
    std::vector<Run> rs;
    runs(s, px, rs);
    float w = 0;
    for (const Run& r : rs) w += glyph(r.ch, r.em).adv;
    return w + float(rs.size()) * px * 0.04f;
}

// the letters of a line (shadow + outline first, then the fill) with the pen starting at `pen`, the baseline at
// `base_y` (g_font_lock held)
static void text_pixels(Canvas& c, const std::vector<Run>& rs, float pen, float base_y, float px, const Palette& pal,
                        float alpha) {
    const float top = base_y - px;
    const int ow = std::max(1, int(px / 12.0f + 0.5f));
    for (const Run& r : rs) {
        const Glyph& g = glyph(r.ch, r.em);
        const float gx = pen - float(g.ox), gy = base_y - float(g.base);
        const int ix = int(std::floor(gx)), iy = int(std::floor(gy));
        auto cov_at = [&](int u, int v) -> float {
            if (u < 0 || v < 0 || u >= g.w || v >= g.h) return 0.0f;
            return g.cov[size_t(v) * g.w + u] / 255.0f;
        };
        for (int v = -ow - 2; v < g.h + ow + 2; ++v)
            for (int u = -ow - 2; u < g.w + ow + 2; ++u) {
                float o = 0;
                for (int dy = -ow; dy <= ow; ++dy)
                    for (int dx = -ow; dx <= ow; ++dx)
                        if (dx * dx + dy * dy <= ow * ow + 1) o = std::max(o, cov_at(u + dx, v + dy));
                const float sh = cov_at(u - ow - 1, v - ow - 1) * 0.6f;
                if (sh > 0) put(c, ix + u, iy + v, Rgba{0, 0, 0, alpha * 0.8f}, sh);
                if (o > 0) put(c, ix + u, iy + v, Rgba{pal.edge.r, pal.edge.g, pal.edge.b, alpha}, o);
            }
        for (int v = 0; v < g.h; ++v)
            for (int u = 0; u < g.w; ++u) {
                const float cv = cov_at(u, v);
                if (cv <= 0) continue;
                const float t = clamp01((float(iy + v) + 0.5f - top) / px);
                Rgba col = mix(pal.top, pal.bottom, t);
                col.a = alpha;
                put(c, ix + u, iy + v, col, cv);
            }
        pen += g.adv + px * 0.04f;
    }
}

float text(Canvas& c, float x, float y, const char* s, float px, TextStyle st, int align, float alpha) {
    std::lock_guard lk(g_font_lock);
    std::vector<Run> rs;
    runs(s, px, rs);
    float w = 0;
    for (const Run& r : rs) w += glyph(r.ch, r.em).adv;
    w += float(rs.size()) * px * 0.04f;
    float pen = align == 1 ? x - w * 0.5f : align == 2 ? x - w : x;
    const float base_y = y + px * 0.5f;   // y is the middle of the capitals
    if (c.sig) {
        sig_mix(c, uint64_t(0x700 | st));
        for (float v : {pen, base_y, px, alpha}) sig_mix(c, v);
        sig_mix(c, s);
        return w;
    }
    // (issue #28) the line is drawn once into a layer at full strength (kept, whatever its place), then laid over the
    // canvas at its alpha; the pen and the baseline start on whole pixels
    const float pen0 = std::round(pen), base0 = std::round(base_y);
    std::lock_guard ll(g_layer_lock);
    const std::string key = layer_key('t', {px, float(st)}, s);
    auto it = g_layers.find(key);
    const Layer* l = it != g_layers.end() ? &it->second : nullptr;
    if (!l) {
        // its extent, relative to (pen0, base0) at (0, 0)
        const int ow = std::max(1, int(px / 12.0f + 0.5f));
        int lx0 = 0, ly0 = 0, lx1 = 0, ly1 = 0;
        bool any = false;
        float p = 0;
        for (const Run& r : rs) {
            const Glyph& g = glyph(r.ch, r.em);
            const int ix = int(std::floor(p - float(g.ox))), iy = -g.base;
            const int ax = ix - ow - 2, bx = ix + g.w + ow + 2, ay = iy - ow - 2, by = iy + g.h + ow + 2;
            if (!any) { lx0 = ax; lx1 = bx; ly0 = ay; ly1 = by; any = true; }
            lx0 = std::min(lx0, ax); lx1 = std::max(lx1, bx); ly0 = std::min(ly0, ay); ly1 = std::max(ly1, by);
            p += g.adv + px * 0.04f;
        }
        if (!any) return w;
        Layer n;
        n.x0 = lx0;
        n.y0 = ly0;
        n.w = lx1 - lx0;
        n.h = ly1 - ly0;
        n.px.assign(size_t(n.w) * n.h, 0);
        Canvas lc{n.px.data(), n.w, n.h, n.w};
        text_pixels(lc, rs, float(-lx0), float(-ly0), px, palette(st), 1.0f);
        l = &keep_layer(key, std::move(n));
    }
    put_layer(c, *l, int(pen0) + l->x0, int(base0) + l->y0, alpha);
    return w;
}

// the icons: pc_icons.cpp

}  // namespace gowc::platform::ui
