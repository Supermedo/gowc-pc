// SuperMedo God of War Collection PC - PC feature (no PS3 counterpart): CREDITS becomes SETTINGS on the launcher's
// menu pictures (see settings_item.h).
//
// Each of the disc's four pictures is the whole menu over its own art, with one item lit. So every unlit letter
// is seen over three different backgrounds: where the three agree, the pixel is the letter (or its dark outline),
// opaque; where they differ, it is the art behind. That gives each letter's colour and coverage exactly, without
// the art. SETTINGS is built from S T I of CREDITS and E N G of the bonus line (GOD OF WAR II BONUS CONTENT, the
// same letters), set with the lines' own spacing. CREDITS is first filled in from the art around it.
// The lit item is drawn in another style (a clean gradient with a bright rim and a yellow glow): its letters are
// taken from the lit pictures (3 for CREDITS' letters, 2 for the bonus line's) inside each letter's shape, and the
// dark rim and the glow around them are drawn here.
#include "gamesel/settings_item.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

#include "gowc/arena.h"

namespace gowc::gamesel {
namespace {

constexpr int kW = 1280, kH = 720;
constexpr int kCredTop = 498, kBonTop = 422;               // the first row of the lines' letter fill
constexpr int kCredUnlit[3] = {0, 1, 2}, kBonUnlit[3] = {0, 1, 3};
constexpr int kCredLit = 3, kBonLit = 2;
constexpr int kMx = 4, kUp = 5, kDown = 31;                // a letter's box: columns each side of its fill, rows
constexpr int kGap = 3;                                    // between two letters' fills
constexpr int kStartX = 129;                               // CREDITS' first fill column
// the working box (the word, its glow, the old word filled in)
constexpr int kBx0 = 90, kBx1 = 380, kBy0 = 455, kBy1 = 565, kBw = kBx1 - kBx0, kBh = kBy1 - kBy0;

struct Letter { char ch; bool cred; int fx0, fx1; };       // fx0..fx1: the letter's fill columns on its line
constexpr Letter kLetters[] = {
    {'S', true, 272, 291}, {'T', true, 248, 270}, {'I', true, 233, 245},
    {'E', false, 712, 733}, {'N', false, 515, 541}, {'G', false, 129, 153},
};
constexpr const char* kWord = "SETTINGS";

struct Pics {
    uint8_t* p[4];
    uint32_t pitch;
    float at(int i, int x, int y, int c) const { return p[i][size_t(y) * pitch + size_t(x) * 4 + 1 + c]; }
    void put(int i, int x, int y, int c, float v) const {
        p[i][size_t(y) * pitch + size_t(x) * 4 + 1 + c] = uint8_t(std::clamp(v, 0.0f, 255.0f));
    }
};

// mean and spread (per channel, then averaged) of a pixel over three pictures
void stats(const Pics& P, const int (&pics)[3], int x, int y, float mean[3], float& sd) {
    sd = 0;
    for (int c = 0; c < 3; ++c) {
        const float a = P.at(pics[0], x, y, c), b = P.at(pics[1], x, y, c), d = P.at(pics[2], x, y, c);
        const float m = (a + b + d) / 3;
        mean[c] = m;
        sd += std::sqrt(((a - m) * (a - m) + (b - m) * (b - m) + (d - m) * (d - m)) / 3);
    }
    sd /= 3;
}

// a w x h mask grown by a disc of radius r
std::vector<uint8_t> dilate(const std::vector<uint8_t>& m, int w, int h, int r) {
    std::vector<uint8_t> out(m.size(), 0);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            if (!m[size_t(y) * w + x]) continue;
            for (int dy = -r; dy <= r; ++dy)
                for (int dx = -r; dx <= r; ++dx) {
                    const int X = x + dx, Y = y + dy;
                    if (dx * dx + dy * dy > r * r || X < 0 || Y < 0 || X >= w || Y >= h) continue;
                    out[size_t(Y) * w + X] = 1;
                }
        }
    return out;
}

// one letter: coverage and colour unlit, the lit picture's colour and the lit coverage (its shape less one pixel,
// half on the edge)
struct Glyph {
    int w = 0, h = 0, fill_w = 0, fill_px = 0;
    std::vector<float> a, la, col, lit;
};

Glyph glyph(const Pics& P, const Letter& L) {
    const int top = L.cred ? kCredTop : kBonTop;
    const int(&unlit)[3] = L.cred ? kCredUnlit : kBonUnlit;
    const int litpic = L.cred ? kCredLit : kBonLit;
    Glyph g;
    g.fill_w = L.fx1 - L.fx0 + 1;
    g.w = g.fill_w + 2 * kMx;
    g.h = kUp + kDown;
    const int x0 = L.fx0 - kMx, y0 = top - kUp;
    const size_t n = size_t(g.w) * g.h;
    std::vector<float> sd(n), mean(n * 3);
    std::vector<uint8_t> own(n, 0), other(n, 0);
    for (int y = 0; y < g.h; ++y)
        for (int x = 0; x < g.w; ++x) {
            const size_t i = size_t(y) * g.w + x;
            stats(P, unlit, x0 + x, y0 + y, &mean[i * 3], sd[i]);
            const bool fill = mean[i * 3] > 140 && sd[i] < 6;
            const bool mine = x >= kMx && x < g.w - kMx;
            own[i] = fill && mine;
            other[i] = fill && !mine;
            g.fill_px += own[i];
        }
    const std::vector<uint8_t> near = dilate(own, g.w, g.h, 4);
    g.a.assign(n, 0);
    g.col.assign(n * 3, 0);
    g.lit.assign(n * 3, 0);
    for (size_t i = 0; i < n; ++i) {
        float a = std::clamp((20.0f - sd[i]) / 15.0f, 0.0f, 1.0f) * float(near[i]);
        if (other[i]) a = 0;
        g.a[i] = a;
        static const float kDark[3] = {20, 12, 6};
        for (int c = 0; c < 3; ++c) g.col[i * 3 + c] = a < 0.5f ? kDark[c] : mean[i * 3 + c];
        const int x = int(i % size_t(g.w)), y = int(i / size_t(g.w));
        for (int c = 0; c < 3; ++c) g.lit[i * 3 + c] = P.at(litpic, x0 + x, y0 + y, c);
    }
    g.la.assign(n, 0);
    auto core = [&](int x, int y) { return x >= 0 && y >= 0 && x < g.w && y < g.h && g.a[size_t(y) * g.w + x] >= 0.95f; };
    for (int y = 0; y < g.h; ++y)
        for (int x = 0; x < g.w; ++x) {
            if (!core(x, y)) continue;
            const bool inner = core(x - 1, y) && core(x + 1, y) && core(x, y - 1) && core(x, y + 1);
            g.la[size_t(y) * g.w + x] = inner ? 1.0f : 0.5f;
        }
    return g;
}

// separable Gaussian blur of a kBw x kBh plane (zero outside)
std::vector<float> blur(const std::vector<float>& src, float s) {
    const int r = int(3 * s);
    std::vector<float> k(size_t(2 * r + 1));
    float sum = 0;
    for (int i = -r; i <= r; ++i) sum += k[size_t(i + r)] = std::exp(-float(i * i) / (2 * s * s));
    for (float& v : k) v /= sum;
    std::vector<float> t(src.size(), 0), out(src.size(), 0);
    for (int y = 0; y < kBh; ++y)
        for (int x = 0; x < kBw; ++x) {
            float acc = 0;
            for (int i = -r; i <= r; ++i)
                if (y + i >= 0 && y + i < kBh) acc += src[size_t(y + i) * kBw + x] * k[size_t(i + r)];
            t[size_t(y) * kBw + x] = acc;
        }
    for (int y = 0; y < kBh; ++y)
        for (int x = 0; x < kBw; ++x) {
            float acc = 0;
            for (int i = -r; i <= r; ++i)
                if (x + i >= 0 && x + i < kBw) acc += t[size_t(y) * kBw + x + i] * k[size_t(i + r)];
            out[size_t(y) * kBw + x] = acc;
        }
    return out;
}

// fill the masked pixels of the box (a picture's channels, kBw x kBh x 3) from the art around them: down each
// column between the nearest clear rows, then smoothed (900 rounds of the four neighbours' mean), with a little grain
void fill_in(std::vector<float>& img, const std::vector<uint8_t>& mask, uint32_t seed) {
    for (int x = 0; x < kBw; ++x)
        for (int y = 0; y < kBh; ++y) {
            if (!mask[size_t(y) * kBw + x]) continue;
            int a = y, b = y;
            while (a > 0 && mask[size_t(a) * kBw + x]) --a;
            while (b < kBh - 1 && mask[size_t(b) * kBw + x]) ++b;
            const float t = float(y - a) / float(std::max(b - a, 1));
            for (int c = 0; c < 3; ++c)
                img[(size_t(y) * kBw + x) * 3 + c] = img[(size_t(a) * kBw + x) * 3 + c] * (1 - t) + img[(size_t(b) * kBw + x) * 3 + c] * t;
        }
    std::vector<size_t> idx;
    for (size_t i = 0; i < mask.size(); ++i)
        if (mask[i]) idx.push_back(i);
    std::vector<float> next(idx.size() * 3);
    for (int it = 0; it < 900; ++it) {
        for (size_t j = 0; j < idx.size(); ++j) {
            const int x = int(idx[j] % kBw), y = int(idx[j] / kBw);
            const size_t l = size_t(y) * kBw + std::max(x - 1, 0), r = size_t(y) * kBw + std::min(x + 1, kBw - 1);
            const size_t u = size_t(std::max(y - 1, 0)) * kBw + x, d = size_t(std::min(y + 1, kBh - 1)) * kBw + x;
            for (int c = 0; c < 3; ++c)
                next[j * 3 + c] = (img[l * 3 + c] + img[r * 3 + c] + img[u * 3 + c] + img[d * 3 + c]) * 0.25f;
        }
        for (size_t j = 0; j < idx.size(); ++j)
            for (int c = 0; c < 3; ++c) img[idx[j] * 3 + c] = next[j * 3 + c];
    }
    for (size_t i : idx) {
        seed = seed * 1664525u + 1013904223u;
        const float grain = 1.0f + (float(seed >> 8 & 0xffff) / 65535.0f - 0.5f) * 0.06f;
        for (int c = 0; c < 3; ++c) img[i * 3 + c] *= grain;
    }
}

}  // namespace

bool credits_to_settings(uint8_t* pics[4], uint32_t pitch) {
    const Pics P{{pics[0], pics[1], pics[2], pics[3]}, pitch};

    // the letters, each checked to be where the US disc has it
    Glyph g[sizeof kLetters / sizeof kLetters[0]];
    for (size_t i = 0; i < sizeof kLetters / sizeof kLetters[0]; ++i) {
        g[i] = glyph(P, kLetters[i]);
        if (g[i].fill_px < 60) {
            gowc::log("[gamesel] the menu letter %c was not found (%d px): CREDITS kept\n", kLetters[i].ch, g[i].fill_px);
            return false;
        }
    }

    // the word, set in the box: unlit coverage / colour, lit coverage / colour
    const size_t bn = size_t(kBw) * kBh;
    std::vector<float> A(bn, 0), LA(bn, 0), C(bn * 3, 0), Lc(bn * 3, 0);
    int cx = kStartX;
    for (const char* ch = kWord; *ch; ++ch) {
        const Glyph* gl = nullptr;
        for (size_t i = 0; i < sizeof kLetters / sizeof kLetters[0]; ++i)
            if (kLetters[i].ch == *ch) gl = &g[i];
        const int x0 = cx - kMx - kBx0, y0 = kCredTop - kUp - kBy0;
        for (int y = 0; y < gl->h; ++y)
            for (int x = 0; x < gl->w; ++x) {
                const size_t s = size_t(y) * gl->w + x, d = size_t(y0 + y) * kBw + (x0 + x);
                const float a = gl->a[s], la = gl->la[s];
                for (int c = 0; c < 3; ++c) {
                    C[d * 3 + c] = gl->col[s * 3 + c] * a + C[d * 3 + c] * (1 - a);
                    Lc[d * 3 + c] = gl->lit[s * 3 + c] * la + Lc[d * 3 + c] * (1 - la);
                }
                A[d] = a + A[d] * (1 - a);
                LA[d] = la + LA[d] * (1 - la);
            }
        cx += gl->fill_w + kGap;
    }

    // CREDITS' own letters (with their outline), from the three pictures where it is unlit
    std::vector<uint8_t> fill(bn, 0);
    std::vector<float> cov(bn, 0);
    for (int y = kCredTop - kUp; y < kCredTop + kDown; ++y)
        for (int x = 120; x < 300; ++x) {
            float mean[3], sd;
            stats(P, kCredUnlit, x, y, mean, sd);
            const size_t i = size_t(y - kBy0) * kBw + (x - kBx0);
            fill[i] = mean[0] > 140 && sd < 6;
            cov[i] = std::clamp((20.0f - sd) / 15.0f, 0.0f, 1.0f);
        }
    const std::vector<uint8_t> near = dilate(fill, kBw, kBh, 4);
    std::vector<uint8_t> old(bn, 0);
    for (size_t i = 0; i < bn; ++i) old[i] = cov[i] * near[i] > 0.02f;

    std::vector<float> rim, glow;
    for (int p = 0; p < 4; ++p) {
        const bool lit = p == kCredLit;
        std::vector<float> img(bn * 3);
        for (int y = 0; y < kBh; ++y)
            for (int x = 0; x < kBw; ++x)
                for (int c = 0; c < 3; ++c) img[(size_t(y) * kBw + x) * 3 + c] = P.at(p, kBx0 + x, kBy0 + y, c);
        fill_in(img, dilate(old, kBw, kBh, lit ? 9 : 1), 12345u + uint32_t(p));
        if (lit) {
            // a dark rim hugging the letters, then the yellow glow over it, then the lit letters
            if (rim.empty()) {
                rim = blur(LA, 1.3f);
                const std::vector<float> g1 = blur(LA, 2.5f), g2 = blur(LA, 7.0f);
                glow.resize(bn);
                for (size_t i = 0; i < bn; ++i) {
                    rim[i] = std::clamp(rim[i] * 1.6f, 0.0f, 1.0f) * 0.85f;
                    glow[i] = std::clamp(g1[i] * 0.55f + g2[i] * 0.55f, 0.0f, 0.8f) * (1 - 0.6f * rim[i]);
                }
            }
            static const float kGlow[3] = {215, 205, 60};
            for (size_t i = 0; i < bn; ++i)
                for (int c = 0; c < 3; ++c) {
                    float v = img[i * 3 + c] * (1 - rim[i]);
                    v += (kGlow[c] - v) * glow[i];
                    img[i * 3 + c] = Lc[i * 3 + c] * LA[i] + v * (1 - LA[i]);
                }
        } else {
            for (size_t i = 0; i < bn; ++i)
                for (int c = 0; c < 3; ++c) img[i * 3 + c] = C[i * 3 + c] * A[i] + img[i * 3 + c] * (1 - A[i]);
        }
        for (int y = 0; y < kBh; ++y)
            for (int x = 0; x < kBw; ++x)
                for (int c = 0; c < 3; ++c) P.put(p, kBx0 + x, kBy0 + y, c, img[(size_t(y) * kBw + x) * 3 + c]);
    }
    gowc::log("[gamesel] the menu's CREDITS is SETTINGS\n");
    return true;
}

}  // namespace gowc::gamesel
