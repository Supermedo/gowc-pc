// SuperMedo God of War Collection PC - PC feature (no PS3 counterpart): the PC button icons (pc_ui.h pad_icon,
// key_icon, action_icon), generated art in the games' look.
//
// Each icon is rendered once per pixel size into a cached sprite: drawn at 4-8x supersampling (every sample shaded:
// a top-left key light, bevel normals, specular), box-filtered down, then given a soft drop shadow and a faint warm
// outer glow, like the games' own HUD icons. The look follows the games' PS icons (a dark stone disc with a black
// rim and a lit top-left, the symbol in one muted colour) and their bronze / gold menu art:
//   - Xbox face buttons: a bevelled bronze rim round a gem-like face in muted GOW colours (deep green A, blood red B,
//     bronze-blue X, amber Y), the letter raised in gilded Palatino with a dark outline and edge shading;
//   - LB / RB / LT / RT: bronze-bevelled dark stone shoulder plates and triggers, gilded labels;
//   - View / Menu, sticks, d-pad: the same disc and plate language with simple gilded glyphs;
//   - keyboard keys: carved pale stone caps (stone grain), a gold-leaf edge, a chiselled bevel and the key's name
//     engraved; wide keys are drawn at their width (the shape is analytic, nothing is stretched).
// No image files; the only outside input is the Windows "Palatino Linotype" font for letters.
#include "platform/pc_ui.h"

#ifdef _WIN32
#include <windows.h>
#else
#include "platform/linux_compat.h"
#include "platform/linux_font.h"
#endif

#include <algorithm>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "platform/input_bindings.h"

namespace gowc::platform::ui {
namespace {

namespace bd = gowc::platform::bindings;

inline float sat(float v) { return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v; }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
inline float smooth(float e0, float e1, float x) {
    const float t = sat((x - e0) / (e1 - e0));
    return t * t * (3.0f - 2.0f * t);
}

struct C3 { float r, g, b; };
inline C3 operator*(C3 a, float k) { return {a.r * k, a.g * k, a.b * k}; }
inline C3 operator+(C3 a, C3 b) { return {a.r + b.r, a.g + b.g, a.b + b.b}; }
inline C3 mixc(C3 a, C3 b, float t) { return {lerpf(a.r, b.r, t), lerpf(a.g, b.g, t), lerpf(a.b, b.b, t)}; }

struct V3 { float x, y, z; };
inline V3 nrm(V3 v) {
    const float l = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
    return {v.x / l, v.y / l, v.z / l};
}
inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
// the key light: from the top left, in front (y is down)
const V3 kL = nrm({-0.55f, -0.75f, 1.0f});
const V3 kHalf = nrm({kL.x, kL.y, kL.z + 1.0f});
const V3 kUp{0.0f, 0.0f, 1.0f};

C3 shade(C3 base, V3 n, float amb, float dif, C3 spec, float shin, float ks) {
    const float d = std::max(0.0f, dot(n, kL));
    const float s = std::pow(std::max(0.0f, dot(n, kHalf)), shin) * ks;
    return base * (amb + dif * d) + spec * s;
}

// stable value noise (stone grain), in final pixels
float hash2(int x, int y) {
    uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return float((h ^ (h >> 16)) & 0xffff) / 65535.0f;
}
float vnoise(float x, float y) {
    const int xi = int(std::floor(x)), yi = int(std::floor(y));
    float fx = x - float(xi), fy = y - float(yi);
    fx = fx * fx * (3 - 2 * fx);
    fy = fy * fy * (3 - 2 * fy);
    const float a = hash2(xi, yi), b = hash2(xi + 1, yi), c = hash2(xi, yi + 1), d = hash2(xi + 1, yi + 1);
    return lerpf(lerpf(a, b, fx), lerpf(c, d, fx), fy);
}
float grain(float x, float y) {
    return 0.5f * vnoise(x * 0.35f, y * 0.35f) + 0.3f * vnoise(x * 0.9f + 17.0f, y * 0.9f) +
           0.2f * vnoise(x * 2.1f, y * 2.1f + 31.0f);
}

// signed distances (icon units; negative inside)
inline float sd_circle(float x, float y, float r) { return std::sqrt(x * x + y * y) - r; }
// a box with one radius per corner: tl, tr, br, bl
inline float sd_rbox4(float x, float y, float hw, float hh, float tl, float tr, float br, float bl) {
    const float r = x < 0 ? (y < 0 ? tl : bl) : (y < 0 ? tr : br);
    const float qx = std::fabs(x) - hw + r, qy = std::fabs(y) - hh + r;
    const float ox = std::max(qx, 0.0f), oy = std::max(qy, 0.0f);
    return std::sqrt(ox * ox + oy * oy) + std::min(std::max(qx, qy), 0.0f) - r;
}
inline float sd_rbox(float x, float y, float hw, float hh, float r) { return sd_rbox4(x, y, hw, hh, r, r, r, r); }
// a triangle pointing in `dir` (0 up, 1 down, 2 left, 3 right), centred, `s` its height
float sd_arrow(float x, float y, float s, int dir) {
    if (dir == 1) y = -y;
    if (dir == 2) std::swap(x, y);
    if (dir == 3) { std::swap(x, y); y = -y; }
    // up: apex (0, -s/2), base y = s/2, half width 0.6 s at the base
    const float k = 0.6f;
    const float nlen = std::sqrt(1.0f + k * k);
    const float d_side = (std::fabs(x) - k * (y + s * 0.5f)) / nlen;
    const float d_base = y - s * 0.5f;
    return std::max(d_side, d_base);
}

// ---- premultiplied float picture
struct Img {
    int w = 0, h = 0;
    std::vector<float> p;   // r g b a
    void init(int W, int H) {
        w = W;
        h = H;
        p.assign(size_t(W) * size_t(H) * 4, 0.0f);
    }
    void over(int x, int y, C3 c, float a) {
        if (a <= 0.0f) return;
        a = sat(a);
        float* d = &p[(size_t(y) * w + x) * 4];
        const float k = 1.0f - a;
        d[0] = sat(c.r) * a + d[0] * k;
        d[1] = sat(c.g) * a + d[1] * k;
        d[2] = sat(c.b) * a + d[2] * k;
        d[3] = a + d[3] * k;
    }
};

// a drawing at S x S supersampling; icon units: 1 = the icon's height, (0, 0) its centre
struct Ctx {
    Img hi;
    int S = 4;
    float H = 1;         // icon height in samples
    float cx = 0, cy = 0;   // the centre in samples
    float px = 0.02f;    // one final pixel in icon units
    float u(float x) const { return (x + 0.5f - cx) / H; }
    float v(float y) const { return (y + 0.5f - cy) / H; }
    float aa() const { return 1.0f / H; }
    float cov(float d) const { return sat(0.5f - d * H); }
    // final-pixel coordinates of a sample (for the grain)
    float fx(int x) const { return float(x) / float(S); }
    float fy(int y) const { return float(y) / float(S); }
};

// one layer: f(x, y, u, v, colour&) -> coverage
template <class F>
void layer(Ctx& c, F f) {
    for (int y = 0; y < c.hi.h; ++y)
        for (int x = 0; x < c.hi.w; ++x) {
            C3 col{0, 0, 0};
            const float a = f(x, y, c.u(float(x)), c.v(float(y)), col);
            if (a > 0.0f) c.hi.over(x, y, col, a);
        }
}

// ---- letters: a coverage mask of a text in Palatino Linotype bold, rendered by GDI at the sample size
struct Mask {
    int w = 0, h = 0;
    float x0 = 0, y0 = 0;   // where its (0, 0) sits, in samples
    float inkw = 0, inkh = 0;   // the ink's size in samples
    std::vector<float> a;
    float at(float x, float y) const {   // bilinear, x / y in samples
        x -= x0 + 0.5f;
        y -= y0 + 0.5f;
        const int ix = int(std::floor(x)), iy = int(std::floor(y));
        const float fx = x - float(ix), fy = y - float(iy);
        auto g = [&](int u, int v) -> float {
            if (u < 0 || v < 0 || u >= w || v >= h) return 0.0f;
            return a[size_t(v) * w + u];
        };
        return lerpf(lerpf(g(ix, iy), g(ix + 1, iy), fx), lerpf(g(ix, iy + 1), g(ix + 1, iy + 1), fx), fy);
    }
};

std::mutex g_gdi_lock;

// the text with its capitals `cap` samples high, its ink centred on (cx, cy) (samples)
Mask text_mask(const std::string& s, float cap, float cx, float cy) {
    Mask m;
    if (s.empty()) return m;
#ifdef _WIN32
    std::lock_guard lk(g_gdi_lock);
    std::wstring ws(s.begin(), s.end());
    const int em = std::max(8, int(cap / 0.69f + 0.5f));
    HDC dc = CreateCompatibleDC(nullptr);
    HFONT f = CreateFontW(-em, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                          ANTIALIASED_QUALITY, VARIABLE_PITCH, L"Palatino Linotype");
    HGDIOBJ old = SelectObject(dc, f);
    SIZE sz{};
    GetTextExtentPoint32W(dc, ws.c_str(), int(ws.size()), &sz);
    const int pad = em / 3 + 4;
    const int W = sz.cx + pad * 2, Hh = sz.cy + pad * 2;
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = W;
    bi.bmiHeader.biHeight = -Hh;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    HBITMAP bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (bm && bits) {
        HGDIOBJ oldbm = SelectObject(dc, bm);
        std::memset(bits, 0, size_t(W) * Hh * 4);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(255, 255, 255));
        TextOutW(dc, pad, pad, ws.c_str(), int(ws.size()));
        GdiFlush();
        const uint8_t* p = static_cast<const uint8_t*>(bits);
        int x0 = W, y0 = Hh, x1 = -1, y1 = -1;
        for (int y = 0; y < Hh; ++y)
            for (int x = 0; x < W; ++x)
                if (p[(size_t(y) * W + x) * 4 + 1] > 24) {
                    x0 = std::min(x0, x);
                    y0 = std::min(y0, y);
                    x1 = std::max(x1, x);
                    y1 = std::max(y1, y);
                }
        if (x1 >= x0) {
            m.w = W;
            m.h = Hh;
            m.a.resize(size_t(W) * Hh);
            for (size_t i = 0; i < m.a.size(); ++i) m.a[i] = float(p[i * 4 + 1]) / 255.0f;
            m.inkw = float(x1 - x0 + 1);
            m.inkh = float(y1 - y0 + 1);
            m.x0 = cx - (float(x0) + m.inkw * 0.5f);
            m.y0 = cy - (float(y0) + m.inkh * 0.5f);
        }
        SelectObject(dc, oldbm);
        DeleteObject(bm);
    }
    SelectObject(dc, old);
    DeleteObject(f);
    DeleteDC(dc);
#else
    int W = 0, Hh = 0, x0 = 0, y0 = 0, x1 = -1, y1 = -1;
    std::vector<uint8_t> cov;
    if (gowc::platform::linux_font::rasterize_text(s, cap, W, Hh, x0, y0, x1, y1, cov)) {
        m.w = W;
        m.h = Hh;
        m.a.resize(cov.size());
        for (size_t i = 0; i < cov.size(); ++i) m.a[i] = float(cov[i]) / 255.0f;
        m.inkw = float(x1 - x0 + 1);
        m.inkh = float(y1 - y0 + 1);
        m.x0 = cx - (float(x0) + m.inkw * 0.5f);
        m.y0 = cy - (float(y0) + m.inkh * 0.5f);
    }
#endif
    return m;
}

using CovFn = std::function<float(float, float)>;   // coverage at a sample position

// a glyph's coverage sampled once over the picture (and its bounds), so the effects below read it cheaply
struct Field {
    int w = 0, h = 0, x0 = 0, y0 = 0, x1 = -1, y1 = -1;   // bounds of the ink (samples)
    std::vector<float> a;
    float at(int x, int y) const {
        if (x < 0 || y < 0 || x >= w || y >= h) return 0.0f;
        return a[size_t(y) * w + x];
    }
};
Field field(const Ctx& c, const CovFn& m) {
    Field f;
    f.w = c.hi.w;
    f.h = c.hi.h;
    f.a.assign(size_t(f.w) * f.h, 0.0f);
    f.x0 = f.w;
    f.y0 = f.h;
    for (int y = 0; y < f.h; ++y)
        for (int x = 0; x < f.w; ++x) {
            const float v = m(float(x), float(y));
            if (v <= 0.0f) continue;
            f.a[size_t(y) * f.w + x] = v;
            f.x0 = std::min(f.x0, x);
            f.y0 = std::min(f.y0, y);
            f.x1 = std::max(f.x1, x);
            f.y1 = std::max(f.y1, y);
        }
    return f;
}
// the field grown by a disc of radius r (samples): each sample the largest value of the samples within r of it
// (offsets dx*dx + dy*dy <= r*r). (taken row by row, each row offset dy as a running maximum over its
// span |dx| <= w(dy) (van Herk / Gil-Werman), which is the same maximum over the same samples as the direct
// disc scan it replaces, at a fraction of the cost for the large icons.)
Field grow(const Field& f, int r) {
    Field g = f;
    if (r <= 0 || f.x1 < f.x0) return g;
    g.x0 = std::max(0, f.x0 - r);
    g.y0 = std::max(0, f.y0 - r);
    g.x1 = std::min(f.w - 1, f.x1 + r);
    g.y1 = std::min(f.h - 1, f.y1 + r);
    // the disc's half width at each row offset
    std::vector<int> half(size_t(2 * r + 1));
    for (int dy = -r; dy <= r; ++dy) {
        int w = 0;
        while ((w + 1) * (w + 1) + dy * dy <= r * r) ++w;
        half[size_t(dy + r)] = w;
    }
    const int n = g.x1 - g.x0 + 1;
    // a source row's values over [g.x0 - r, g.x1 + r] (0 outside the field and outside its ink box)
    const int span = n + 2 * r;
    std::vector<float> row(static_cast<size_t>(span)), pre(static_cast<size_t>(span)), suf(static_cast<size_t>(span)),
        out(static_cast<size_t>(n));
    for (int y = g.y0; y <= g.y1; ++y) {
        std::fill(out.begin(), out.end(), 0.0f);
        for (int dy = -r; dy <= r; ++dy) {
            const int sy = y + dy;
            if (sy < f.y0 || sy > f.y1) continue;   // (no ink in that row)
            const int w = half[size_t(dy + r)];
            for (int i = 0; i < span; ++i) {
                const int sx = g.x0 - r + i;
                row[size_t(i)] = (sx < f.x0 || sx > f.x1) ? 0.0f : f.a[size_t(sy) * f.w + sx];
            }
            // the maximum over row[i - w .. i + w] for the output i + r: blocks of k = 2w + 1, prefix maxima
            // within each block and suffix maxima within each block; a window is one block's suffix + the next's
            // prefix
            const int k = 2 * w + 1;
            for (int i = 0; i < span; ++i) pre[size_t(i)] = (i % k == 0) ? row[size_t(i)] : std::max(pre[size_t(i - 1)], row[size_t(i)]);
            for (int i = span - 1; i >= 0; --i)
                suf[size_t(i)] = (i == span - 1 || (i + 1) % k == 0) ? row[size_t(i)] : std::max(suf[size_t(i + 1)], row[size_t(i)]);
            for (int x = 0; x < n; ++x) {
                const int lo = x + r - w, hi = x + r + w;
                const float m = std::max(suf[size_t(lo)], pre[size_t(hi)]);
                if (m > out[size_t(x)]) out[size_t(x)] = m;
            }
        }
        std::copy(out.begin(), out.end(), g.a.begin() + std::ptrdiff_t(size_t(y) * g.w + g.x0));
    }
    return g;
}
// one layer over a box of the picture
template <class F>
void layer_box(Ctx& c, int x0, int y0, int x1, int y1, F f) {
    x0 = std::max(0, x0);
    y0 = std::max(0, y0);
    x1 = std::min(c.hi.w - 1, x1);
    y1 = std::min(c.hi.h - 1, y1);
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) {
            C3 col{0, 0, 0};
            const float a = f(x, y, c.u(float(x)), c.v(float(y)), col);
            if (a > 0.0f) c.hi.over(x, y, col, a);
        }
}

// a raised gilded glyph (letters, arrows, bars): a soft shadow, a dark outline, a gold-to-ivory fill (top to
// bottom between v0 and v1), the top-left edges lit and the bottom-right edges shaded; `tint` mixed in a little
void gilded(Ctx& c, const CovFn& m, float v0, float v1, float outline, C3 tint, float tint_k) {
    const Field f = field(c, m);
    if (f.x1 < f.x0) return;
    const int ro = std::max(1, int(std::lround(outline * c.H)));
    const int e = std::max(1, int(std::lround(0.022f * c.H)));
    const Field g = grow(f, ro);
    const int sx = int(std::lround(e * 1.3f)), sy = int(std::lround(e * 1.6f));
    layer_box(c, g.x0, g.y0, g.x1 + sx, g.y1 + sy, [&](int x, int y, float, float, C3& col) {
        col = {0.0f, 0.0f, 0.0f};
        return g.at(x - sx, y - sy) * 0.45f;
    });
    layer_box(c, g.x0, g.y0, g.x1, g.y1, [&](int x, int y, float, float, C3& col) {
        col = {0.035f, 0.026f, 0.018f};
        return g.at(x, y) * 0.95f;
    });
    layer_box(c, f.x0, f.y0, f.x1, f.y1, [&](int x, int y, float, float v, C3& col) {
        const float a = f.at(x, y);
        if (a <= 0.0f) return 0.0f;
        const float t = sat((v - v0) / (v1 - v0));
        C3 base = mixc(C3{1.0f, 0.95f, 0.80f}, C3{0.80f, 0.60f, 0.30f}, t);
        base = mixc(base, tint, tint_k);
        const float lit = a * (1.0f - f.at(x - e, y - e));     // top-left edge
        const float dark = a * (1.0f - f.at(x + e, y + e));    // bottom-right edge
        col = base * (1.0f + 0.25f * lit - 0.42f * dark);
        return a;
    });
}

// an engraved glyph (carved into a light surface): a dark cut with its top-left inner edge in shadow and a light
// lip on its bottom-right outer edge
void engraved(Ctx& c, const CovFn& m) {
    const Field f = field(c, m);
    if (f.x1 < f.x0) return;
    const int e = std::max(1, int(std::lround(0.022f * c.H)));
    layer_box(c, f.x0, f.y0, f.x1 + e, f.y1 + e, [&](int x, int y, float, float, C3& col) {   // the lit lip
        const float a = f.at(x - e, y - e) * (1.0f - f.at(x, y));
        col = {0.97f, 0.93f, 0.84f};
        return a * 0.55f;
    });
    layer_box(c, f.x0, f.y0, f.x1, f.y1, [&](int x, int y, float, float, C3& col) {
        const float a = f.at(x, y);
        if (a <= 0.0f) return 0.0f;
        const float sh = a * (1.0f - f.at(x - e, y - e));   // the cut's top-left wall
        col = mixc(C3{0.20f, 0.15f, 0.10f}, C3{0.05f, 0.035f, 0.02f}, sat(sh * 1.2f));
        return a;
    });
}

// ---- materials
const C3 kBronze{0.54f, 0.39f, 0.21f};
const C3 kBronzeSpec{1.0f, 0.86f, 0.60f};
const C3 kOutline{0.03f, 0.025f, 0.02f};
const C3 kStoneDark{0.17f, 0.155f, 0.14f};

// the outward direction of an sdf (numerical gradient)
template <class D>
void grad(D d, float u, float v, float& gx, float& gy) {
    const float e = 0.002f;
    gx = d(u + e, v) - d(u - e, v);
    gy = d(u, v + e) - d(u, v - e);
    const float l = std::sqrt(gx * gx + gy * gy);
    if (l > 1e-9f) { gx /= l; gy /= l; } else { gx = 0; gy = 0; }
}

// a plate (any sdf shape): dark outline, a chamfered bronze bevel `bev` wide, a dark stone face (convex: >0
// domed a little, <0 dished)
template <class D>
void plate(Ctx& c, D d, float bev, float dome) {
    const float o = 1.25f * c.px;
    layer(c, [&](int x, int y, float u, float v, C3& col) {
        const float dist = d(u, v);
        const float cv = c.cov(dist);
        if (cv <= 0.0f) return 0.0f;
        const float in = -dist;
        float gx, gy;
        grad(d, u, v, gx, gy);
        if (in < o) {
            col = kOutline;
        } else if (in < o + bev) {
            // the chamfer: rounded over its width (steep at the outside)
            const float t = (in - o) / bev;
            const float k = 1.35f * (1.0f - t * 0.6f);
            const V3 n = nrm({gx * k, gy * k, 1.0f});
            col = shade(kBronze, n, 0.22f, 0.95f, kBronzeSpec, 22.0f, 0.75f);
            col = col * (0.94f + 0.12f * grain(c.fx(x) * 1.7f, c.fy(y) * 1.7f));
            // a dark seam where the bevel meets the face
            col = col * (1.0f - 0.55f * smooth(0.82f, 1.0f, t));
        } else {
            const V3 n = nrm({gx * dome * 0.6f, gy * dome * 0.6f, 1.0f});
            const float g = grain(c.fx(x), c.fy(y));
            C3 base = kStoneDark * (0.86f + 0.28f * g);
            base = base * (1.12f - 0.30f * sat(v + 0.5f));
            col = shade(base, n, 0.62f, 0.55f, C3{0.9f, 0.8f, 0.6f}, 30.0f, 0.10f);
        }
        return cv;
    });
}

// a disc of diameter `dia`: dark outline, a rounded bronze rim, a groove and a face: a gem of colour `gem`
// (gem_face true) or dark stone (concave when `dish`)
void disc(Ctx& c, float dia, bool gem_face, C3 gem, bool dish) {
    const float R = dia * 0.5f, o = 1.25f * c.px;
    const float rim_in = R * 0.76f, face_r = R * 0.71f;
    layer(c, [&](int x, int y, float u, float v, C3& col) {
        const float r = std::sqrt(u * u + v * v);
        const float cv = c.cov(r - R);
        if (cv <= 0.0f) return 0.0f;
        const float dx = r > 1e-6f ? u / r : 0.0f, dy = r > 1e-6f ? v / r : 0.0f;
        if (r > R - o) {
            col = kOutline;
        } else if (r > rim_in) {
            const float t = (r - rim_in) / (R - o - rim_in);   // 0 inside .. 1 outside
            const float s = 1.25f * std::cos(t * 3.14159f);     // the torus slope
            const V3 n = nrm({-dx * s, -dy * s, 1.0f});
            col = shade(kBronze, n, 0.20f, 0.95f, kBronzeSpec, 26.0f, 0.85f);
            col = col * (0.94f + 0.12f * grain(c.fx(x) * 1.7f, c.fy(y) * 1.7f));
        } else if (r > face_r) {
            col = C3{0.05f, 0.04f, 0.03f};
        } else {
            const float q = r / face_r;
            // the rim's shadow on the face (the side toward the light)
            const float toward = sat(-(dx * kL.x + dy * kL.y) / std::sqrt(kL.x * kL.x + kL.y * kL.y));
            const float shadow = smooth(0.62f, 1.0f, q) * (0.25f + 0.55f * toward);
            if (gem_face) {
                const V3 n = nrm({u / face_r * 0.75f, v / face_r * 0.75f, 1.0f});
                const float lq = std::sqrt((u + 0.18f * R) * (u + 0.18f * R) + (v + 0.22f * R) * (v + 0.22f * R)) / face_r;
                C3 base = mixc(gem * 1.45f + C3{0.03f, 0.03f, 0.03f}, gem * 0.38f, sat(lq * 0.85f));
                col = shade(base, n, 0.55f, 0.60f, C3{1.0f, 0.97f, 0.9f}, 40.0f, 0.55f);
                // a soft glassy sheen top left
                const float hx = (u + 0.30f * R) / (0.36f * R), hy = (v + 0.36f * R) / (0.22f * R);
                const float sheen = sat(1.0f - (hx * hx + hy * hy)) * 0.22f;
                col = col + C3{sheen, sheen, sheen * 0.95f};
            } else {
                const float k = dish ? -0.55f : 0.35f;
                const V3 n = nrm({u / face_r * k, v / face_r * k, 1.0f});
                const float g = grain(c.fx(x), c.fy(y));
                col = shade(kStoneDark * (0.86f + 0.28f * g), n, 0.60f, 0.62f, C3{0.9f, 0.8f, 0.6f}, 30.0f, 0.12f);
            }
            col = col * (1.0f - 0.6f * shadow);
        }
        return cv;
    });
}

// a key cap: dark outline, a gold-leaf edge, a chiselled stone bevel, a pale carved stone top
void key_cap(Ctx& c, float cu, float cv0, float hw, float hh) {
    const float r = std::min(hw, hh) * 0.34f, o = 1.25f * c.px;
    const float leaf = std::max(0.042f * hh * 2.0f, 1.2f * c.px), bevel = 0.13f * hh * 2.0f;
    auto d = [&](float u, float v) { return sd_rbox(u - cu, v - cv0, hw, hh, r); };
    layer(c, [&](int x, int y, float u, float v, C3& col) {
        const float dist = d(u, v);
        const float cv = c.cov(dist);
        if (cv <= 0.0f) return 0.0f;
        const float in = -dist;
        float gx, gy;
        grad(d, u, v, gx, gy);
        const float g = grain(c.fx(x), c.fy(y));
        if (in < o) {
            col = kOutline;
        } else if (in < o + leaf) {
            const V3 n = nrm({gx * 1.1f, gy * 1.1f, 1.0f});
            col = shade(C3{0.80f, 0.60f, 0.28f}, n, 0.30f, 0.95f, C3{1.0f, 0.92f, 0.70f}, 18.0f, 0.9f);
        } else if (in < o + leaf + bevel) {
            const V3 n = nrm({gx * 0.95f, gy * 0.95f, 1.0f});
            const C3 stone = C3{0.50f, 0.46f, 0.40f} * (0.88f + 0.24f * g);
            col = shade(stone, n, 0.42f, 0.70f, C3{1.0f, 0.95f, 0.85f}, 20.0f, 0.15f);
        } else {
            // the top: slightly dished, lighter at the top, stone grain and faint veins
            const float t = sat((v - (cv0 - hh)) / (2.0f * hh));
            C3 stone = mixc(C3{0.66f, 0.62f, 0.55f}, C3{0.52f, 0.48f, 0.42f}, t);
            const float vein = std::fabs(std::sin((c.fx(x) * 0.21f + c.fy(y) * 0.13f) + g * 5.0f));
            stone = stone * (0.90f + 0.18f * g - 0.07f * smooth(0.0f, 0.09f, 0.09f - vein));
            const V3 n = nrm({-gx * 0.12f, -gy * 0.12f, 1.0f});
            col = shade(stone, n, 0.62f, 0.45f, C3{1.0f, 0.95f, 0.85f}, 24.0f, 0.06f);
        }
        return cv;
    });
}

// ---- sprites (cached per kind, label and pixel size)
struct Sprite {
    int w = 0, h = 0;
    float cx = 0, cy = 0;   // the icon's centre in the sprite's pixels
    float width = 0;        // the icon's own width in pixels (no shadow margin)
    std::vector<uint32_t> px;   // premultiplied BGRA
};

// draw(ctx) paints an icon `wu` icon-heights wide; the sprite gets the shadow / glow margins
template <class F>
std::shared_ptr<Sprite> render(int hpx, float wu, F draw) {
    hpx = std::clamp(hpx, 8, 256);
    const int S = hpx < 24 ? 8 : hpx < 48 ? 6 : 4;
    const int marg = std::max(3, int(std::ceil(float(hpx) * 0.16f)));
    const int fw = int(std::ceil(wu * float(hpx))) + marg * 2, fh = hpx + marg * 2;
    Ctx c;
    c.S = S;
    c.H = float(hpx * S);
    c.px = 1.0f / float(hpx);
    c.cx = float(fw * S) * 0.5f;
    c.cy = float(fh * S) * 0.5f;
    c.hi.init(fw * S, fh * S);
    draw(c);
    // down to pixels (box filter over the S x S samples)
    std::vector<float> lo(size_t(fw) * fh * 4, 0.0f);
    const float k = 1.0f / float(S * S);
    for (int y = 0; y < fh; ++y)
        for (int x = 0; x < fw; ++x) {
            float acc[4] = {0, 0, 0, 0};
            for (int sy = 0; sy < S; ++sy)
                for (int sx = 0; sx < S; ++sx) {
                    const float* s = &c.hi.p[(size_t(y * S + sy) * c.hi.w + size_t(x * S + sx)) * 4];
                    acc[0] += s[0]; acc[1] += s[1]; acc[2] += s[2]; acc[3] += s[3];
                }
            float* d = &lo[(size_t(y) * fw + x) * 4];
            for (int i = 0; i < 4; ++i) d[i] = acc[i] * k;
        }
    // the soft drop shadow (down right) and a faint warm glow, from the alpha
    auto blur = [&](std::vector<float>& a, int r) {
        std::vector<float> t(a.size());
        for (int pass = 0; pass < 3; ++pass) {
            for (int y = 0; y < fh; ++y)
                for (int x = 0; x < fw; ++x) {
                    float s = 0;
                    for (int i = -r; i <= r; ++i) s += a[size_t(y) * fw + std::clamp(x + i, 0, fw - 1)];
                    t[size_t(y) * fw + x] = s / float(2 * r + 1);
                }
            for (int y = 0; y < fh; ++y)
                for (int x = 0; x < fw; ++x) {
                    float s = 0;
                    for (int i = -r; i <= r; ++i) s += t[size_t(std::clamp(y + i, 0, fh - 1)) * fw + x];
                    a[size_t(y) * fw + x] = s / float(2 * r + 1);
                }
        }
    };
    std::vector<float> sh(size_t(fw) * fh, 0.0f), gl(size_t(fw) * fh, 0.0f);
    const int ox = std::max(1, int(std::lround(hpx * 0.035f))), oy = std::max(1, int(std::lround(hpx * 0.055f)));
    for (int y = 0; y < fh; ++y)
        for (int x = 0; x < fw; ++x) {
            const int sx = x - ox, sy = y - oy;
            sh[size_t(y) * fw + x] = (sx >= 0 && sy >= 0) ? lo[(size_t(sy) * fw + sx) * 4 + 3] : 0.0f;
            gl[size_t(y) * fw + x] = lo[(size_t(y) * fw + x) * 4 + 3];
        }
    blur(sh, std::max(1, int(std::lround(hpx * 0.03f))));
    blur(gl, std::max(1, int(std::lround(hpx * 0.05f))));
    auto sp = std::make_shared<Sprite>();
    sp->w = fw;
    sp->h = fh;
    sp->cx = float(fw) * 0.5f;
    sp->cy = float(fh) * 0.5f;
    sp->width = wu * float(hpx);
    sp->px.resize(size_t(fw) * fh);
    const C3 glow{1.0f, 0.72f, 0.36f};
    for (size_t i = 0; i < sp->px.size(); ++i) {
        // glow, then the shadow over it, then the icon over both
        const float ga = sat(gl[i] * 0.16f);
        float r = glow.r * ga, g = glow.g * ga, b = glow.b * ga, a = ga;
        const float sa = sat(sh[i] * 0.62f);
        r *= 1 - sa; g *= 1 - sa; b *= 1 - sa; a = sa + a * (1 - sa);
        const float* s = &lo[i * 4];
        const float ia = sat(s[3]);
        r = s[0] + r * (1 - ia); g = s[1] + g * (1 - ia); b = s[2] + b * (1 - ia); a = ia + a * (1 - ia);
        auto q = [](float v) { return uint32_t(std::lround(sat(v) * 255.0f)); };
        sp->px[i] = q(b) | q(g) << 8 | q(r) << 16 | q(a) << 24;
    }
    return sp;
}

std::mutex g_cache_lock;
std::unordered_map<std::string, std::shared_ptr<Sprite>> g_cache;

template <class F>
std::shared_ptr<Sprite> cached(const std::string& key, F make) {
    {
        std::lock_guard lk(g_cache_lock);
        auto it = g_cache.find(key);
        if (it != g_cache.end()) return it->second;
    }
    std::shared_ptr<Sprite> s = make();
    std::lock_guard lk(g_cache_lock);
    if (g_cache.size() > 600) g_cache.clear();
    g_cache[key] = s;
    return s;
}

// `tint` (null: none): r g b multipliers 0..1 on the colour (the games' colour transform of the art the
// icon stands for, e.g. a dimmed menu layer)
void blit(Canvas& cv, const Sprite& s, float cx, float cy, float alpha, const float* tint = nullptr) {
    if (alpha <= 0.0f) return;
    const int x0 = int(std::lround(cx - s.cx)), y0 = int(std::lround(cy - s.cy));
    const uint32_t ka = uint32_t(std::lround(sat(alpha) * 256.0f));
    uint32_t kt[3] = {256, 256, 256};
    if (tint)
        for (int i = 0; i < 3; ++i) kt[i] = uint32_t(std::lround(sat(tint[i]) * 256.0f));
    const bool tinted = kt[0] < 256 || kt[1] < 256 || kt[2] < 256;
    for (int y = 0; y < s.h; ++y) {
        const int dy = y0 + y;
        if (dy < 0 || dy >= cv.h) continue;
        for (int x = 0; x < s.w; ++x) {
            const int dx = x0 + x;
            if (dx < 0 || dx >= cv.w) continue;
            uint32_t p = s.px[size_t(y) * s.w + x];
            if (!p) continue;
            uint32_t sb = p & 0xff, sg = (p >> 8) & 0xff, sr = (p >> 16) & 0xff, sa = p >> 24;
            if (ka < 256) { sb = sb * ka >> 8; sg = sg * ka >> 8; sr = sr * ka >> 8; sa = sa * ka >> 8; }
            if (tinted) { sr = sr * kt[0] >> 8; sg = sg * kt[1] >> 8; sb = sb * kt[2] >> 8; }
            uint32_t& d = cv.px[size_t(dy) * cv.stride + dx];
            const uint32_t k = 255 - sa;
            const uint32_t db = d & 0xff, dg = (d >> 8) & 0xff, dr = (d >> 16) & 0xff, da = d >> 24;
            d = std::min(255u, sb + (db * k + 127) / 255) | std::min(255u, sg + (dg * k + 127) / 255) << 8 |
                std::min(255u, sr + (dr * k + 127) / 255) << 16 | std::min(255u, sa + (da * k + 127) / 255) << 24;
        }
    }
}

// ---- the icons

CovFn mask_fn(const Mask& m) { return [&m](float x, float y) { return m.at(x, y); }; }
template <class D>
CovFn sdf_fn(const Ctx& c, D d) {
    return [&c, d](float x, float y) { return c.cov(d(c.u(x), c.v(y))); };
}

// the face buttons' gems (muted, graded toward the games' warm palette)
C3 gem_of(uint8_t in) {
    switch (in) {
        case bd::kPadA: return {0.17f, 0.40f, 0.14f};
        case bd::kPadB: return {0.55f, 0.08f, 0.06f};
        case bd::kPadX: return {0.15f, 0.29f, 0.47f};
        default: return {0.76f, 0.50f, 0.11f};
    }
}

void draw_face(Ctx& c, uint8_t in) {
    const C3 gem = gem_of(in);
    disc(c, 0.96f, true, gem, false);
    const char* l = in == bd::kPadA ? "A" : in == bd::kPadB ? "B" : in == bd::kPadX ? "X" : "Y";
    const Mask m = text_mask(l, 0.39f * c.H, c.cx, c.cy + 0.005f * c.H);
    gilded(c, mask_fn(m), -0.2f, 0.2f, 0.03f, gem * 1.4f, 0.16f);
}

void draw_label_gilded(Ctx& c, const char* s, float cap, float du, float dv) {
    const Mask m = text_mask(s, cap * c.H, c.cx + du * c.H, c.cy + dv * c.H);
    gilded(c, mask_fn(m), dv - cap * 0.5f, dv + cap * 0.5f, 0.026f, C3{1, 1, 1}, 0.0f);
}

void draw_bumper(Ctx& c, bool right, const char* label = nullptr) {
    const float hw = 0.74f, hh = 0.30f;
    auto d = [&](float u, float v) {
        // the outer top corner rounder (the controller's shoulder)
        return right ? sd_rbox4(u, v, hw, hh, 0.13f, 0.27f, 0.11f, 0.11f) : sd_rbox4(u, v, hw, hh, 0.27f, 0.13f, 0.11f, 0.11f);
    };
    plate(c, d, 0.075f, 0.25f);
    draw_label_gilded(c, label ? label : right ? "RB" : "LB", 0.27f, 0.0f, 0.0f);
}

void draw_trigger(Ctx& c, bool right, const char* label = nullptr) {
    const float hw = 0.40f, hh = 0.48f;
    auto d = [&](float u, float v) {
        return right ? sd_rbox4(u, v, hw, hh, 0.16f, 0.36f, 0.10f, 0.10f) : sd_rbox4(u, v, hw, hh, 0.36f, 0.16f, 0.10f, 0.10f);
    };
    plate(c, d, 0.075f, 0.25f);
    draw_label_gilded(c, label ? label : right ? "RT" : "LT", 0.25f, 0.0f, 0.06f);
}

void draw_small_disc_glyph(Ctx& c, bool menu) {
    disc(c, 0.84f, false, C3{}, false);
    if (menu) {
        auto bars = [](float u, float v) {
            float d = 1e9f;
            for (int i = -1; i <= 1; ++i) d = std::min(d, sd_rbox(u, v - float(i) * 0.105f, 0.15f, 0.028f, 0.02f));
            return d;
        };
        gilded(c, sdf_fn(c, bars), -0.14f, 0.14f, 0.024f, C3{1, 1, 1}, 0.0f);
    } else {
        auto boxes = [](float u, float v) {
            const float a = std::fabs(sd_rbox(u + 0.05f, v + 0.05f, 0.095f, 0.075f, 0.02f)) - 0.018f;
            const float b = std::fabs(sd_rbox(u - 0.05f, v - 0.05f, 0.095f, 0.075f, 0.02f)) - 0.018f;
            return std::min(a, b);
        };
        gilded(c, sdf_fn(c, boxes), -0.14f, 0.14f, 0.022f, C3{1, 1, 1}, 0.0f);
    }
}

void draw_dpad(Ctx& c, int dir) {
    const float a = 0.165f, l = 0.47f;
    auto cross = [=](float u, float v) {
        return std::min(sd_rbox(u, v, l, a, 0.05f), sd_rbox(u, v, a, l, 0.05f));
    };
    plate(c, cross, 0.06f, 0.0f);
    for (int i = 0; i < 4; ++i) {
        const float o = l * 0.62f;
        const float ou = i == 2 ? -o : i == 3 ? o : 0.0f, ov = i == 0 ? -o : i == 1 ? o : 0.0f;
        auto tri = [=](float u, float v) { return sd_arrow(u - ou, v - ov, i == dir ? 0.17f : 0.12f, i); };
        if (i == dir) {
            gilded(c, sdf_fn(c, tri), ov - 0.09f, ov + 0.09f, 0.022f, C3{1, 1, 1}, 0.0f);
        } else {
            layer(c, [&](int, int, float u, float v, C3& col) {
                col = C3{0.06f, 0.05f, 0.04f};
                return c.cov(tri(u, v)) * 0.85f;
            });
        }
    }
}

// a stick: dir -1 the whole stick, 0..3 a direction, 4 pressed in
void draw_stick(Ctx& c, bool right, int dir) {
    disc(c, 0.96f, false, C3{}, true);
    if (dir == 4) {
        draw_label_gilded(c, right ? "R3" : "L3", 0.27f, 0.0f, 0.0f);
        return;
    }
    draw_label_gilded(c, right ? "R" : "L", 0.30f, 0.0f, 0.0f);
    for (int i = 0; i < 4; ++i) {
        if (dir >= 0 && i != dir) continue;
        const float o = 0.40f;
        const float ou = i == 2 ? -o : i == 3 ? o : 0.0f, ov = i == 0 ? -o : i == 1 ? o : 0.0f;
        const float s = dir >= 0 ? 0.17f : 0.11f;
        auto tri = [=](float u, float v) { return sd_arrow(u - ou, v - ov, s, i); };
        gilded(c, sdf_fn(c, tri), ov - s * 0.5f, ov + s * 0.5f, 0.02f, C3{1, 1, 1}, 0.0f);
    }
}

// the key caps: an upper-case label, or an arrow for the arrow keys
int arrow_of(const std::string& lab) {
    if (lab == "Up") return 0;
    if (lab == "Down") return 1;
    if (lab == "Left") return 2;
    if (lab == "Right") return 3;
    return -1;
}
std::string upper(const std::string& s) {
    std::string r = s;
    for (char& ch : r)
        if (ch >= 'a' && ch <= 'z') ch = char(ch - 32);
    return r;
}
float label_cap(const std::string& lab) { return lab.size() <= 2 ? 0.36f : 0.27f; }

// the keys drawn with a symbol in the compact caps (a game's prompt leaves room for one button): 0 none, 1 Space,
// 2 Enter, 3 Shift, 4 Backspace, 5 Tab
int glyph_of(const std::string& lab) {
    if (lab == "Space") return 1;
    if (lab == "Enter") return 2;
    if (lab == "Shift" || lab == "LShift" || lab == "RShift") return 3;
    if (lab == "Bksp") return 4;
    if (lab == "Tab") return 5;
    return 0;
}

// the symbol (icon units around the cap's centre): an engraved key-top sign
float sd_glyph(int g, float u, float v) {
    switch (g) {
        case 1: {   // a space bar bracket
            const float bar = sd_rbox(u, v - 0.07f, 0.18f, 0.024f, 0.012f);
            const float l = sd_rbox(u + 0.156f, v, 0.024f, 0.07f, 0.012f);
            const float r = sd_rbox(u - 0.156f, v, 0.024f, 0.07f, 0.012f);
            return std::min(bar, std::min(l, r));
        }
        case 2: {   // a return arrow
            const float down = sd_rbox(u - 0.13f, v + 0.05f, 0.026f, 0.11f, 0.01f);
            const float across = sd_rbox(u - 0.02f, v - 0.06f, 0.13f, 0.026f, 0.01f);
            const float head = sd_arrow(u + 0.15f, v - 0.06f, 0.13f, 2);
            return std::min(std::min(down, across), head);
        }
        case 3: {   // a hollow up arrow
            const float head = sd_arrow(u, v + 0.06f, 0.17f, 0);
            const float stem = sd_rbox(u, v - 0.07f, 0.055f, 0.065f, 0.0f);
            return std::fabs(std::min(head, stem)) - 0.02f;
        }
        case 4: {   // a left arrow with a long shaft
            const float head = sd_arrow(u + 0.13f, v, 0.14f, 2);
            const float shaft = sd_rbox(u - 0.04f, v, 0.14f, 0.026f, 0.01f);
            return std::min(head, shaft);
        }
        default: {   // a right arrow to a bar
            const float head = sd_arrow(u - 0.08f, v, 0.13f, 3);
            const float shaft = sd_rbox(u + 0.06f, v, 0.10f, 0.026f, 0.01f);
            const float bar = sd_rbox(u - 0.17f, v, 0.022f, 0.1f, 0.01f);
            return std::min(std::min(head, shaft), bar);
        }
    }
}

// a key cap's label size and width (icon units). `compact`: the cap stays about one button wide (the games'
// prompts): Space / Enter / Shift / Backspace / Tab show their key-top sign, other long names get smaller letters
struct KeyFit { float cap, width; int glyph; };
KeyFit key_fit(const std::string& lab, float hpx, bool compact) {
    if (lab.empty() || arrow_of(lab) >= 0) return {0.0f, 0.92f, 0};
    if (compact && glyph_of(lab)) return {0.0f, 0.96f, glyph_of(lab)};
    float cap = label_cap(lab);
    const Mask m = text_mask(upper(lab), cap * hpx * 2.0f, 0, 0);   // measured at 2 samples a pixel
    float tw = m.inkw / (hpx * 2.0f);
    if (compact && tw + 0.46f > 1.12f) {
        const float k = std::max(0.62f, (1.12f - 0.46f) / tw);
        cap *= k;
        tw *= k;
    }
    return {cap, std::max(0.92f, tw + 0.46f), 0};
}

void draw_key(Ctx& c, float cu, float cv0, float hw, float hh, const std::string& lab, float scale,
              const KeyFit* fit = nullptr) {
    key_cap(c, cu, cv0, hw, hh);
    const int ar = arrow_of(lab);
    if (ar >= 0) {
        auto tri = [=](float u, float v) { return sd_arrow(u - cu, v - cv0 + 0.02f * scale, 0.30f * scale, ar); };
        engraved(c, sdf_fn(c, tri));
        return;
    }
    if (fit && fit->glyph) {
        const int g = fit->glyph;
        auto sign = [=](float u, float v) { return sd_glyph(g, (u - cu) / scale, (v - cv0 + 0.02f * scale) / scale) * scale; };
        engraved(c, sdf_fn(c, sign));
        return;
    }
    if (lab.empty()) return;
    const float cap = (fit ? fit->cap : label_cap(lab)) * scale;
    const Mask m = text_mask(upper(lab), cap * c.H, c.cx + cu * c.H, c.cy + (cv0 - 0.035f * scale) * c.H);
    engraved(c, mask_fn(m));
}

// the sizes the sprites are made at: whole pixels up to 32, even above (an icon scaling in over a few frames then
// makes a few sprites, not one a frame), at most 256
int size_px(float h) {
    int p = int(std::lround(h));
    if (p > 32) p = (p + 1) & ~1;
    return std::clamp(p, 8, 256);
}

// the sprites themselves (apart from the cache below, so the atlas bakes the same pixels)
std::shared_ptr<Sprite> make_pad(uint8_t in, int hpx) {
    float wu = 1.0f;
    if (in == bd::kPadLB || in == bd::kPadRB) wu = 1.52f;
    return render(hpx, wu, [&](Ctx& c) {
        switch (in) {
            case bd::kPadA: case bd::kPadB: case bd::kPadX: case bd::kPadY: draw_face(c, in); break;
            case bd::kPadLB: case bd::kPadRB: draw_bumper(c, in == bd::kPadRB); break;
            case bd::kPadLT: case bd::kPadRT: draw_trigger(c, in == bd::kPadRT); break;
            case bd::kPadMenu: case bd::kPadView: draw_small_disc_glyph(c, in == bd::kPadMenu); break;
            case bd::kPadUp: case bd::kPadDown: case bd::kPadLeft: case bd::kPadRight: draw_dpad(c, in - bd::kPadUp); break;
            case bd::kPadLS: case bd::kPadRS: draw_stick(c, in == bd::kPadRS, -1); break;
            case bd::kPadLsUp: case bd::kPadLsDown: case bd::kPadLsLeft: case bd::kPadLsRight:
                draw_stick(c, false, in - bd::kPadLsUp); break;
            case bd::kPadRsUp: case bd::kPadRsDown: case bd::kPadRsLeft: case bd::kPadRsRight:
                draw_stick(c, true, in - bd::kPadRsUp); break;
            case 0xfe: draw_stick(c, false, 4); break;   // (L3 / R3: see pad_icon)
            case 0xff: draw_stick(c, true, 4); break;
            default: disc(c, 0.84f, false, C3{}, false); draw_label_gilded(c, "-", 0.3f, 0, 0); break;
        }
    });
}

// ---- the PlayStation set (icon set 3): the PS3 buttons themselves, for the PC's own screens (the games draw their
// own PS icons in play). Like the games' PS icons: a dark stone disc, the symbol in one muted colour.
void draw_ps_face(Ctx& c, int action) {
    disc(c, 0.96f, false, C3{}, false);
    C3 col;
    std::function<float(float, float)> d;
    switch (action) {
        case bd::kCross:
            col = {0.42f, 0.58f, 0.86f};
            d = [](float u, float v) {
                const float a = (u + v) * 0.70710678f, b = (v - u) * 0.70710678f;
                return std::min(sd_rbox(a, b, 0.20f, 0.034f, 0.02f), sd_rbox(a, b, 0.034f, 0.20f, 0.02f));
            };
            break;
        case bd::kCircle:
            col = {0.86f, 0.30f, 0.26f};
            d = [](float u, float v) { return std::fabs(sd_circle(u, v, 0.175f)) - 0.036f; };
            break;
        case bd::kSquare:
            col = {0.86f, 0.50f, 0.74f};
            d = [](float u, float v) { return std::fabs(sd_rbox(u, v, 0.155f, 0.155f, 0.015f)) - 0.034f; };
            break;
        default:   // triangle
            col = {0.36f, 0.78f, 0.62f};
            d = [](float u, float v) { return std::fabs(sd_arrow(u, v + 0.03f, 0.34f, 0)) - 0.034f; };
            break;
    }
    layer(c, [&](int, int, float u, float v, C3& out) {
        out = col;
        return c.cov(d(u, v));
    });
}

std::shared_ptr<Sprite> make_ps(int action, int hpx) {
    const bool wide = action == bd::kL1 || action == bd::kR1 || action == bd::kStart || action == bd::kSelect;
    return render(hpx, wide ? 1.52f : 1.0f, [&](Ctx& c) {
        switch (action) {
            case bd::kCross: case bd::kCircle: case bd::kSquare: case bd::kTriangle: draw_ps_face(c, action); break;
            case bd::kL1: case bd::kR1: draw_bumper(c, action == bd::kR1, action == bd::kR1 ? "R1" : "L1"); break;
            case bd::kL2: case bd::kR2: draw_trigger(c, action == bd::kR2, action == bd::kR2 ? "R2" : "L2"); break;
            case bd::kStart: case bd::kSelect: draw_bumper(c, false, action == bd::kStart ? "START" : "SELECT"); break;
            case bd::kL3: case bd::kR3: draw_stick(c, action == bd::kR3, 4); break;
            case bd::kUp: case bd::kDown: case bd::kLeft: case bd::kRight: draw_dpad(c, action - bd::kUp); break;
            case -1: case -2: draw_stick(c, action == -2, -1); break;
            default:
                if (action >= bd::kLsUp && action <= bd::kLsRight) draw_stick(c, false, action - bd::kLsUp);
                else if (action >= bd::kRsUp && action <= bd::kRsRight) draw_stick(c, true, action - bd::kRsUp);
                else disc(c, 0.84f, false, C3{}, false), draw_label_gilded(c, "-", 0.3f, 0, 0);
                break;
        }
    });
}

std::shared_ptr<Sprite> make_key(const std::string& lab, int hpx, bool compact) {
    const KeyFit fit = key_fit(lab, float(hpx), compact);
    return render(hpx, fit.width, [&](Ctx& c) { draw_key(c, 0.0f, 0.0f, fit.width * 0.5f, 0.45f, lab, 1.0f, &fit); });
}

// a whole stick on four keys (W A S D): a small cluster, the upper key over the middle of the lower row
std::shared_ptr<Sprite> make_cluster(const std::string& u, const std::string& l, const std::string& d,
                                     const std::string& r, int hpx) {
    const float k = 0.47f, gap = 0.035f;
    const float wu = 3.0f * k + 2.0f * gap;
    return render(hpx, wu, [&](Ctx& c) {
        const float vy0 = -0.5f + k * 0.5f, vy1 = 0.5f - k * 0.5f;
        draw_key(c, 0.0f, vy0, k * 0.5f, k * 0.5f, u, k * 1.05f);
        draw_key(c, -(k + gap), vy1, k * 0.5f, k * 0.5f, l, k * 1.05f);
        draw_key(c, 0.0f, vy1, k * 0.5f, k * 0.5f, d, k * 1.05f);
        draw_key(c, k + gap, vy1, k * 0.5f, k * 0.5f, r, k * 1.05f);
    });
}

std::shared_ptr<Sprite> pad_sprite(uint8_t in, int hpx) {
    return cached("p" + std::to_string(in) + "/" + std::to_string(hpx), [&] { return make_pad(in, hpx); });
}

std::shared_ptr<Sprite> key_sprite(const std::string& lab, int hpx, bool compact = false) {
    return cached(std::string(compact ? "kc" : "k") + lab + "/" + std::to_string(hpx),
                  [&] { return make_key(lab, hpx, compact); });
}

std::shared_ptr<Sprite> cluster_sprite(const std::string& u, const std::string& l, const std::string& d,
                                       const std::string& r, int hpx) {
    return cached("c" + u + l + d + r + "/" + std::to_string(hpx), [&] { return make_cluster(u, l, d, r, hpx); });
}

// the key cap label of an action ("" when no key is bound)
std::string key_label(int action, int which = 0) {
    const bd::Binding b = bd::get(bd::Action(action));
    const uint16_t k = which == 0 ? (b.key[0] ? b.key[0] : b.key[1]) : b.key[1];
    return k ? bd::key_name(k) : "";
}
uint8_t pad_of(int action) {
    if (action == -1) return bd::kPadLS;
    if (action == -2) return bd::kPadRS;
    return bd::get(bd::Action(action)).pad;
}
// the four keys of a whole stick, when they all are single characters
bool stick_keys(int action, std::string k[4]) {
    const int base = action == -1 ? bd::kLsUp : bd::kRsUp;   // up, down, left, right
    for (int i = 0; i < 4; ++i) {
        k[i] = key_label(base + i);
        if (k[i].size() != 1 && arrow_of(k[i]) < 0) return false;
    }
    return true;
}

std::shared_ptr<Sprite> action_sprite(int action, int set, int hpx, bool compact = false) {
    if (set == 3)   // (the PlayStation set: the PS3 button itself, whatever it is bound to)
        return cached("ps" + std::to_string(action) + "/" + std::to_string(hpx), [&] { return make_ps(action, hpx); });
    if (set == 2) {
        if (action == -1 || action == -2) {
            std::string k[4];
            if (stick_keys(action, k)) return cluster_sprite(k[0], k[2], k[1], k[3], hpx);
            return key_sprite(key_label(action == -1 ? bd::kLsUp : bd::kRsUp), hpx, compact);
        }
        const std::string l = key_label(action);
        return key_sprite(l.empty() ? "-" : l, hpx, compact);
    }
    uint8_t p = pad_of(action);
    // L3 / R3 bound to the stick buttons: the pressed-in stick
    if (p == bd::kPadLS && action == bd::kL3) p = 0xfe;
    if (p == bd::kPadRS && action == bd::kR3) p = 0xff;
    return pad_sprite(p, hpx);
}

using BakedSprite = Sprite;   // (the atlas below has its own Sprite)

// arrow_of without a std::string (the atlas's frame path)
int arrow_of_c(const char* l) {
    if (!std::strcmp(l, "Up")) return 0;
    if (!std::strcmp(l, "Down")) return 1;
    if (!std::strcmp(l, "Left")) return 2;
    if (!std::strcmp(l, "Right")) return 3;
    return -1;
}

}  // namespace

// (issue #28: a recording canvas, pc_ui.h Canvas::sig, takes what would be drawn and draws nothing)
void pad_icon(Canvas& c, float cx, float cy, float h, uint8_t in, float alpha) {
    if (c.sig) {
        for (float v : {cx, cy, h, alpha}) sig_mix(c, v);
        sig_mix(c, uint64_t(0x500 | in));
        return;
    }
    const auto s = pad_sprite(in, size_px(h));
    blit(c, *s, cx, cy, alpha);
}

float key_icon_width(const char* lab, float h) { return key_sprite(lab, size_px(h))->width; }

void key_icon(Canvas& c, float cx, float cy, float h, const char* lab, float alpha) {
    if (c.sig) {
        for (float v : {cx, cy, h, alpha}) sig_mix(c, v);
        sig_mix(c, uint64_t(0x600));
        sig_mix(c, lab);
        return;
    }
    const auto s = key_sprite(lab, size_px(h));
    blit(c, *s, cx, cy, alpha);
}

float action_icon_width(int action, int set, float h, bool compact) {
    return action_sprite(action, set, size_px(h), compact)->width;
}

void action_icon(Canvas& c, float cx, float cy, float h, int action, int set, float alpha, bool compact,
                 const float* tint) {
    const auto s = action_sprite(action, set, size_px(h), compact);
    if (c.sig) {
        for (float v : {cx, cy, h, alpha}) sig_mix(c, v);
        sig_mix(c, uint64_t(reinterpret_cast<uintptr_t>(s.get())));   // (the art under the current bindings)
        for (int i = 0; i < 3 && tint; ++i) sig_mix(c, tint[i]);
        return;
    }
    blit(c, *s, cx, cy, alpha, tint);
}

// ---- the icon atlas: the icons the overlay draws over the games, baked off the frame path.
//
// Earlier versions made each icon on the RSX thread the first time it was drawn at a pixel size (4-8x supersampled: 1 to
// 360 ms an icon), and the overlay cleared, drew and uploaded a picture of the whole window every frame an icon was
// up. A prompt's first frames (and every frame of its zoom-in, each a new size) stalled the flip: frame drops.
// Now two baker threads (below normal priority) make the icons with the same code (make_pad / make_key /
// make_cluster: the same pixels), and the RSX thread only copies a finished icon once into a page of the atlas
// (atlas::take_uploads) and draws quads from it (atlas::find, pc_overlay.cpp icon_quads, d3d12.cpp draw_overlay):
//   - at the first frame every icon of the current bindings (both sets: Xbox and keys) is queued at the ladder
//     sizes kLadder, so an icon of any size has a near one baked before any prompt shows;
//   - an icon drawn at a size not baked yet is drawn from the nearest baked size (scaled on the GPU: a box filter
//     over each pixel's footprint), and once that size has been asked for in two frames it is baked too and drawn
//     1:1 from then on (the same pixels as before). A size seen in one frame only (a zoom-in step) is not baked;
//   - when the bindings change the new icons are queued again (the old ones stay);
//   - nothing on the frame path allocates, renders or calls GDI: find() reads fixed tables, take_uploads copies
//     what the bakers finished (a budget a frame).
namespace atlas {
namespace {

constexpr int kLadder[] = {64, 45, 90, 32, 128, 23, 181, 16, 12};   // the sizes baked up front, most used first

// an icon's art: kind << 56 | payload. 1 a controller input (its PadInput, 0xfe / 0xff L3 / R3), 2 a key cap (vk;
// bit 16: a blank cap when vk is 0, else "-"), 3 the compact cap of a key (the same payload), 4 four keys of a
// stick (vk up | left << 8 | down << 16 | right << 24, each below 256)
constexpr uint64_t kArtPad = 1, kArtKey = 2, kArtKeyCompact = 3, kArtCluster = 4;
uint64_t art(uint64_t kind, uint64_t payload) { return kind << 56 | payload; }

const char* vk_label(uint16_t vk, bool blank) { return vk ? bd::key_name(vk) : blank ? "" : "-"; }

// an action's icon art under the current bindings (action_sprite's choice, without making anything)
uint64_t art_of(int action, int set, bool compact) {
    if (set == 2) {
        uint16_t vk = 0;
        bool blank = false;
        if (action == -1 || action == -2) {
            const int base = action == -1 ? bd::kLsUp : bd::kRsUp;   // up, down, left, right
            uint16_t k[4];
            bool all = true;
            for (int i = 0; i < 4 && all; ++i) {
                const bd::Binding b = bd::get(bd::Action(base + i));
                k[i] = b.key[0] ? b.key[0] : b.key[1];
                const char* l = k[i] ? bd::key_name(k[i]) : "";
                all = k[i] < 256 && (std::strlen(l) == 1 || arrow_of_c(l) >= 0);
            }
            if (all) return art(kArtCluster, uint64_t(k[0]) | uint64_t(k[2]) << 8 | uint64_t(k[1]) << 16 | uint64_t(k[3]) << 24);
            const bd::Binding b = bd::get(bd::Action(base));
            vk = b.key[0] ? b.key[0] : b.key[1];
            blank = true;
        } else {
            const bd::Binding b = bd::get(bd::Action(action));
            vk = b.key[0] ? b.key[0] : b.key[1];
        }
        const uint64_t payload = uint64_t(vk) | (blank ? 1ull << 16 : 0ull);
        // a one-character cap (or an arrow, or none) is the same compact or not
        const char* l = vk_label(vk, blank);
        const bool same = !compact || std::strlen(l) <= 1 || arrow_of_c(l) >= 0;
        return art(same ? kArtKey : kArtKeyCompact, payload);
    }
    uint8_t p = pad_of(action);
    if (p == bd::kPadLS && action == bd::kL3) p = 0xfe;
    if (p == bd::kPadRS && action == bd::kR3) p = 0xff;
    return art(kArtPad, p);
}

// (a baker) the art's sprite at a size: the same code as the synchronous cache's
std::shared_ptr<BakedSprite> make_art(uint64_t a, int hpx) {
    const uint64_t kind = a >> 56, pl = a & ((1ull << 56) - 1);
    switch (kind) {
    case kArtPad: return make_pad(uint8_t(pl), hpx);
    case kArtKey: case kArtKeyCompact:
        return make_key(vk_label(uint16_t(pl), (pl >> 16) & 1), hpx, kind == kArtKeyCompact);
    case kArtCluster: {
        auto lab = [&](int i) { return std::string(vk_label(uint16_t((pl >> (8 * i)) & 0xff), true)); };
        return make_cluster(lab(0), lab(1), lab(2), lab(3), hpx);
    }
    }
    return nullptr;
}

struct Job {
    uint64_t art;
    int hpx;
    bool base;
};
struct Done {
    uint64_t art;
    int hpx;
    bool base;
    std::shared_ptr<BakedSprite> sprite;
};

// what the bakers and the RSX thread share (made once, never freed: the bakers outlive static destruction)
struct Shared {
    std::mutex lock;
    std::condition_variable cv;
    Job urgent[256];                  // the RSX thread's requests (a ring)
    unsigned urgent_head = 0, urgent_n = 0;
    std::vector<Job> base;            // the ladder jobs, in order
    size_t base_pos = 0;
    bool rescan = false;              // the bindings changed: queue the new icons' ladders
    std::atomic<bool> forget_dynamic{false};   // the RSX thread dropped the sizes baked on request
    std::vector<Done> done;           // finished, for take_uploads
    size_t done_bytes = 0;
};
Shared* g_sh = nullptr;

struct KeyHash {
    size_t operator()(const std::pair<uint64_t, int>& k) const { return std::hash<uint64_t>()(k.first * 0x9e3779b97f4a7c15ull ^ uint64_t(k.second)); }
};

// (a baker) every icon art the current bindings can show, both sets
void collect_arts(std::vector<uint64_t>& out) {
    const int first = bd::icon_set() == 2 ? 2 : 1;
    for (int pass = 0; pass < 2; ++pass) {
        const int set = pass == 0 ? first : 3 - first;
        for (int a = -2; a < bd::kActionCount; ++a)
            for (int compact = 0; compact < (set == 2 ? 2 : 1); ++compact) {
                const uint64_t x = art_of(a, set, compact != 0);
                if (std::find(out.begin(), out.end(), x) == out.end()) out.push_back(x);
            }
    }
}

void baker() {
#ifdef _WIN32
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
#endif
    Shared& sh = *g_sh;
    static std::mutex keys_lock;
    static std::unordered_set<std::pair<uint64_t, int>, KeyHash> base_keys, dyn_keys;   // made or being made
    for (;;) {
        Job j{};
        {
            std::unique_lock lk(sh.lock);
            sh.cv.wait(lk, [&] { return sh.urgent_n > 0 || sh.base_pos < sh.base.size() || sh.rescan; });
            if (sh.rescan) {
                sh.rescan = false;
                std::vector<uint64_t> arts;
                lk.unlock();
                collect_arts(arts);
                lk.lock();
                for (int hpx : kLadder)
                    for (uint64_t a : arts) sh.base.push_back({a, hpx, true});
                sh.cv.notify_all();
                continue;
            }
            if (sh.urgent_n > 0) {
                j = sh.urgent[sh.urgent_head];
                sh.urgent_head = (sh.urgent_head + 1) % 256;
                --sh.urgent_n;
            } else {
                j = sh.base[sh.base_pos++];
            }
        }
        {
            std::lock_guard lk(keys_lock);
            if (sh.forget_dynamic.exchange(false)) dyn_keys.clear();
            const auto k = std::make_pair(j.art, j.hpx);
            if (base_keys.count(k) || dyn_keys.count(k)) continue;
            (j.base ? base_keys : dyn_keys).insert(k);
        }
        std::shared_ptr<BakedSprite> sp = make_art(j.art, j.hpx);
        if (!sp) continue;
        std::lock_guard lk(sh.lock);
        sh.done_bytes += sp->px.size() * 4;
        sh.done.push_back({j.art, j.hpx, j.base, std::move(sp)});
    }
}

// ---- the RSX thread's side: fixed tables, no allocation

struct Ent {
    uint64_t art = 0;   // 0: empty
    int hpx = 0;
    bool dyn = false;
    atlas::Sprite s;
};
constexpr int kTab = 8192;
Ent g_tab[kTab];
int g_tab_n = 0;

struct ArtSizes {
    uint64_t art = 0;
    int n = 0;
    uint16_t sizes[48];   // ascending
};
constexpr int kArts = 1024;
ArtSizes g_arts[kArts];

struct Req {
    uint64_t art = 0;
    int hpx = 0;
    int frames = 0;         // frames it was asked for in
    unsigned last = 0;      // the frame it was last asked for in
    unsigned asked = 0;     // the frame it was sent to the bakers (0: not)
};
constexpr int kReqs = 1024;
Req g_reqs[kReqs];
int g_reqs_n = 0;
unsigned g_frame = 1;

size_t slot(uint64_t a, int hpx, int n) {
    uint64_t h = (a ^ uint64_t(hpx) * 0x9e3779b97f4a7c15ull) * 0xff51afd7ed558ccdull;
    return size_t((h ^ (h >> 29)) & uint64_t(n - 1));
}

Ent* tab_find(uint64_t a, int hpx) {
    for (size_t i = slot(a, hpx, kTab), k = 0; k < kTab; ++k, i = (i + 1) & (kTab - 1)) {
        if (!g_tab[i].art) return nullptr;
        if (g_tab[i].art == a && g_tab[i].hpx == hpx) return &g_tab[i];
    }
    return nullptr;
}
ArtSizes* art_find(uint64_t a, bool add) {
    for (size_t i = slot(a, 0, kArts), k = 0; k < kArts; ++k, i = (i + 1) & (kArts - 1)) {
        if (g_arts[i].art == a) return &g_arts[i];
        if (!g_arts[i].art) {
            if (!add) return nullptr;
            g_arts[i].art = a;
            g_arts[i].n = 0;
            return &g_arts[i];
        }
    }
    return nullptr;
}
void tab_add(uint64_t a, int hpx, bool dyn, const atlas::Sprite& s) {
    if (g_tab_n >= kTab * 3 / 4 || tab_find(a, hpx)) return;
    size_t i = slot(a, hpx, kTab);
    while (g_tab[i].art) i = (i + 1) & (kTab - 1);
    g_tab[i] = {a, hpx, dyn, s};
    ++g_tab_n;
    if (ArtSizes* z = art_find(a, true); z && z->n < 48) {
        int k = z->n++;
        while (k > 0 && z->sizes[k - 1] > hpx) {
            z->sizes[k] = z->sizes[k - 1];
            --k;
        }
        z->sizes[k] = uint16_t(hpx);
    }
}

// the pages: shelves of icons of about the same height
struct Shelf {
    int y, h, x;
};
struct Page {
    bool used = false, dyn = false;
    int next_y = 0, nshelves = 0;
    Shelf shelves[160];
};
Page g_pages[kMaxPages];

bool page_place(Page& p, int w, int h, int& x, int& y) {
    for (int i = 0; i < p.nshelves; ++i) {
        Shelf& s = p.shelves[i];
        if (s.h >= h && s.h <= h + h / 4 + 4 && s.x + w <= kPage) {
            x = s.x;
            y = s.y;
            s.x += w;
            return true;
        }
    }
    if (p.next_y + h > kPage || p.nshelves >= 160) return false;
    p.shelves[p.nshelves++] = {p.next_y, h, w};
    x = 0;
    y = p.next_y;
    p.next_y += h;
    return true;
}

// the icons baked on request dropped (their pages free again): the tables rebuilt from the up-front ones
void drop_dynamic() {
    for (Page& p : g_pages)
        if (p.used && p.dyn) p = Page{};
    static Ent keep[kTab];
    int n = 0;
    for (const Ent& e : g_tab)
        if (e.art && !e.dyn) keep[n++] = e;
    for (Ent& e : g_tab) e = Ent{};
    for (ArtSizes& a : g_arts) a = ArtSizes{};
    g_tab_n = 0;
    for (int i = 0; i < n; ++i) tab_add(keep[i].art, keep[i].hpx, false, keep[i].s);
    for (Req& r : g_reqs) r = Req{};
    g_reqs_n = 0;
    g_sh->forget_dynamic = true;
}

bool place(int w, int h, bool dyn, int& page, int& x, int& y) {
    w += 2;   // (a blank texel between icons)
    h += 2;
    for (int round = 0; round < 2; ++round) {
        for (int i = 0; i < kMaxPages; ++i)
            if (g_pages[i].used && g_pages[i].dyn == dyn && page_place(g_pages[i], w, h, x, y)) {
                page = i;
                return true;
            }
        for (int i = 0; i < kMaxPages; ++i)
            if (!g_pages[i].used) {
                g_pages[i].used = true;
                g_pages[i].dyn = dyn;
                if (page_place(g_pages[i], w, h, x, y)) {
                    page = i;
                    return true;
                }
            }
        // full: the icons baked on request go (they are baked again when asked for)
        bool any = false;
        for (const Page& p : g_pages) any |= p.used && p.dyn;
        if (!any) return false;
        drop_dynamic();
    }
    return false;
}

void ask(uint64_t a, int hpx) {
    std::lock_guard lk(g_sh->lock);
    if (g_sh->urgent_n >= 256) return;
    g_sh->urgent[(g_sh->urgent_head + g_sh->urgent_n) % 256] = {a, hpx, false};
    ++g_sh->urgent_n;
    g_sh->cv.notify_one();
}

// an exact size wanted: baked once it has been asked for in two frames (again after 10 s if it never came)
void want(uint64_t a, int hpx, bool first_of_art) {
    size_t i = slot(a, hpx, kReqs);
    for (int k = 0; k < kReqs; ++k, i = (i + 1) & (kReqs - 1))
        if (!g_reqs[i].art || (g_reqs[i].art == a && g_reqs[i].hpx == hpx)) break;
    Req& r = g_reqs[i];
    if (!r.art) {
        if (g_reqs_n >= kReqs * 3 / 4) {   // (full: start again)
            for (Req& q : g_reqs) q = Req{};
            g_reqs_n = 0;
            return want(a, hpx, first_of_art);
        }
        r = Req{a, hpx, 0, 0, 0};
        ++g_reqs_n;
    }
    if (r.last != g_frame) {
        r.last = g_frame;
        ++r.frames;
    }
    if ((r.frames >= 2 || first_of_art) && (!r.asked || g_frame - r.asked > 600)) {
        r.asked = g_frame;
        ask(a, hpx);
    }
}

uint32_t bindings_sum() {
    uint32_t h = 2166136261u;
    for (int a = 0; a < bd::kActionCount; ++a) {
        const bd::Binding b = bd::get(bd::Action(a));
        h = (h ^ b.key[0]) * 16777619u;
        h = (h ^ b.key[1]) * 16777619u;
        h = (h ^ b.pad) * 16777619u;
    }
    return h;
}

}  // namespace

void take_uploads(UploadFn fn, void* ctx) {
    static bool started = false;
    if (!started) {
        started = true;
        g_sh = new Shared;
        g_sh->rescan = true;
        for (int i = 0; i < 2; ++i) std::thread(baker).detach();
    }
    ++g_frame;
    // (the bindings changed: the new icons' ladders are queued)
    static uint32_t sum = bindings_sum();
    if (const uint32_t now = bindings_sum(); now != sum) {
        sum = now;
        std::lock_guard lk(g_sh->lock);
        g_sh->rescan = true;
        g_sh->cv.notify_one();
    }
    // the finished icons, up to a budget a frame (the rest next frame)
    static std::vector<Done> work;
    {
        std::lock_guard lk(g_sh->lock);
        if (g_sh->done.empty()) return;
        size_t n = 0, bytes = 0;
        while (n < g_sh->done.size() && n < 48 && bytes < (6u << 20)) bytes += g_sh->done[n++].sprite->px.size() * 4;
        work.assign(std::make_move_iterator(g_sh->done.begin()), std::make_move_iterator(g_sh->done.begin() + std::ptrdiff_t(n)));
        g_sh->done.erase(g_sh->done.begin(), g_sh->done.begin() + std::ptrdiff_t(n));
        g_sh->done_bytes -= bytes;
    }
    for (Done& d : work) {
        if (tab_find(d.art, d.hpx)) continue;
        const BakedSprite& sp = *d.sprite;
        atlas::Sprite s;
        if (!place(sp.w, sp.h, !d.base, s.page, s.x, s.y)) {
            static bool told = false;
            if (!told) std::fprintf(stderr, "[icons] atlas full: an icon of %d px left out\n", d.hpx);
            told = true;
            continue;
        }
        s.w = sp.w;
        s.h = sp.h;
        s.cx = sp.cx;
        s.cy = sp.cy;
        s.width = sp.width;
        s.hpx = d.hpx;
        fn(ctx, s.page, s.x, s.y, s.w, s.h, sp.px.data());
        tab_add(d.art, d.hpx, !d.base, s);
    }
    work.clear();   // (the pixels are on the GPU now)
}

bool find(int action, int set, float h, bool compact, Sprite& s, float& scale) {
    if (!g_sh) return false;
    const uint64_t a = art_of(action, set, compact);
    const int hpx = size_px(h);
    if (const Ent* e = tab_find(a, hpx)) {
        s = e->s;
        scale = 1.0f;
        return true;
    }
    const ArtSizes* z = art_find(a, false);
    want(a, hpx, !z || z->n == 0);
    if (!z || z->n == 0) return false;
    // the smallest baked size above (drawn smaller), else the largest
    int best = z->sizes[z->n - 1];
    for (int i = 0; i < z->n; ++i)
        if (z->sizes[i] >= hpx) {
            best = z->sizes[i];
            break;
        }
    const Ent* e = tab_find(a, best);
    if (!e) return false;
    s = e->s;
    scale = float(hpx) / float(best);
    return true;
}

}  // namespace atlas

}  // namespace gowc::platform::ui
