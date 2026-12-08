// SuperMedo God of War Collection PC - decompiled GOW1: 1D/2D/3D/4D Perlin and periodic Perlin noise
// (permutation table 0x52b958), RandomScope stack (0x8106a4), and PRNG vector helpers (0x2e63a8–0x2ea9ff).
#include "gowc/types.h"

#include <cmath>

namespace gowc::component {

// 512-byte Perlin permutation table at 0x0052b958 (256 entries repeated twice)
extern const u8 g_perlin_perm[512];   // @gow1 0052b958 @gow2 0056b690
const u8 g_perlin_perm[512] = {       // @gow1 0052b958 @gow2 0056b690
    151, 160, 137,  91,  90,  15, 131,  13, 201,  95,  96,  53, 194, 233,   7, 225,
    140,  36, 103,  30,  69, 142,   8,  99,  37, 240,  21,  10,  23, 190,   6, 148,
    247, 120, 234,  75,   0,  26, 197,  62,  94, 252, 219, 203, 117,  35,  11,  32,
     57, 177,  33,  88, 237, 149,  56,  87, 174,  20, 125, 136, 171, 168,  68, 175,
     74, 165,  71, 134, 139,  48,  27, 166,  77, 146, 158, 231,  83, 111, 229, 122,
     60, 211, 133, 230, 220, 105,  92,  41,  55,  46, 245,  40, 244, 102, 143,  54,
     65,  25,  63, 161,   1, 216,  80,  73, 209,  76, 132, 187, 208,  89,  18, 169,
    200, 196, 135, 130, 116, 188, 159,  86, 164, 100, 109, 198, 173, 186,   3,  64,
     52, 217, 226, 250, 124, 123,   5, 202,  38, 147, 118, 126, 255,  82,  85, 212,
    207, 206,  59, 227,  47,  16,  58,  17, 182, 189,  28,  42, 223, 183, 170, 213,
    119, 248, 152,   2,  44, 154, 163,  70, 221, 153, 101, 155, 167,  43, 172,   9,
    129,  22,  39, 253,  19,  98, 108, 110,  79, 113, 224, 232, 178, 185, 112, 104,
    218, 246,  97, 228, 251,  34, 242, 193, 238, 210, 144,  12, 191, 179, 162, 241,
     81,  51, 145, 235, 249,  14, 239, 107,  49, 192, 214,  31, 181, 199, 106, 157,
    184,  84, 204, 176, 115, 121,  50,  45, 127,   4, 150, 254, 138, 236, 205,  93,
    222, 114,  67,  29,  24,  72, 243, 141, 128, 195,  78,  66, 215,  61, 156, 180,
    151, 160, 137,  91,  90,  15, 131,  13, 201,  95,  96,  53, 194, 233,   7, 225,
    140,  36, 103,  30,  69, 142,   8,  99,  37, 240,  21,  10,  23, 190,   6, 148,
    247, 120, 234,  75,   0,  26, 197,  62,  94, 252, 219, 203, 117,  35,  11,  32,
     57, 177,  33,  88, 237, 149,  56,  87, 174,  20, 125, 136, 171, 168,  68, 175,
     74, 165,  71, 134, 139,  48,  27, 166,  77, 146, 158, 231,  83, 111, 229, 122,
     60, 211, 133, 230, 220, 105,  92,  41,  55,  46, 245,  40, 244, 102, 143,  54,
     65,  25,  63, 161,   1, 216,  80,  73, 209,  76, 132, 187, 208,  89,  18, 169,
    200, 196, 135, 130, 116, 188, 159,  86, 164, 100, 109, 198, 173, 186,   3,  64,
     52, 217, 226, 250, 124, 123,   5, 202,  38, 147, 118, 126, 255,  82,  85, 212,
    207, 206,  59, 227,  47,  16,  58,  17, 182, 189,  28,  42, 223, 183, 170, 213,
    119, 248, 152,   2,  44, 154, 163,  70, 221, 153, 101, 155, 167,  43, 172,   9,
    129,  22,  39, 253,  19,  98, 108, 110,  79, 113, 224, 232, 178, 185, 112, 104,
    218, 246,  97, 228, 251,  34, 242, 193, 238, 210, 144,  12, 191, 179, 162, 241,
     81,  51, 145, 235, 249,  14, 239, 107,  49, 192, 214,  31, 181, 199, 106, 157,
    184,  84, 204, 176, 115, 121,  50,  45, 127,   4, 150, 254, 138, 236, 205,  93,
    222, 114,  67,  29,  24,  72, 243, 141, 128, 195,  78,  66, 215,  61, 156, 180,
};

static inline f32 fade(f32 t) {
    return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}

static inline f32 lerp(f32 t, f32 a, f32 b) {
    return a + t * (b - a);
}

static inline s32 fast_floor(f32 x) {
    s32 xi = static_cast<s32>(x);
    return (x < f32(xi)) ? (xi - 1) : xi;
}

static inline s32 pos_mod(s32 x, s32 p) {
    if (p <= 0) return x & 255;
    s32 r = x % p;
    return (r < 0) ? (r + p) : r;
}

// ---------------------------------------------------------------------------------------------- gradients

// @gow1 002e63a8 @gow2 001f9dc8
f32 grad1d(s32 hash, f32 x) {
    s32 h = hash & 15;
    f32 grad = 1.0f + f32(h & 7);
    if (h & 8) grad = -grad;
    return grad * x;
}

// @gow1 002e63dc @gow2 001f9dfc
f32 grad2d(s32 hash, f32 x, f32 y) {
    s32 h = hash & 7;
    f32 u = (h < 4) ? x : y;
    f32 v = (h < 4) ? y : x;
    return ((h & 1) ? -u : u) + ((h & 2) ? -2.0f * v : 2.0f * v);
}

// @gow1 002e6434 @gow2 001f9e54
f32 grad3d(s32 hash, f32 x, f32 y, f32 z) {
    s32 h = hash & 15;
    f32 u = (h < 8) ? x : y;
    f32 v = (h < 4) ? y : ((h == 12 || h == 14) ? x : z);
    return ((h & 1) ? -u : u) + ((h & 2) ? -v : v);
}

// @gow1 002e6498 @gow2 001f9eb8
f32 grad4d(s32 hash, f32 x, f32 y, f32 z, f32 t) {
    s32 h = hash & 31;
    f32 u = (h < 24) ? x : y;
    f32 v = (h < 16) ? y : z;
    f32 w = (h < 8) ? z : t;
    return ((h & 1) ? -u : u) + ((h & 2) ? -v : v) + ((h & 4) ? -w : w);
}

// ---------------------------------------------------------------------------------------------- signed Perlin noise

// @gow1 002e650c @gow2 001f9f2c
f32 snoise1d(f32 x) {
    s32 ix0 = fast_floor(x);
    f32 fx0 = x - f32(ix0);
    f32 fx1 = fx0 - 1.0f;
    s32 i0 = ix0 & 255;
    s32 i1 = (ix0 + 1) & 255;
    f32 s = fade(fx0);
    f32 n0 = grad1d(g_perlin_perm[i0], fx0);
    f32 n1 = grad1d(g_perlin_perm[i1], fx1);
    return 0.395f * lerp(s, n0, n1);
}

// @gow1 002e6608 @gow2 001fa028
f32 spnoise1d(f32 x, s32 px) {
    s32 ix0 = fast_floor(x);
    f32 fx0 = x - f32(ix0);
    f32 fx1 = fx0 - 1.0f;
    s32 i0 = pos_mod(ix0, px) & 255;
    s32 i1 = pos_mod(ix0 + 1, px) & 255;
    f32 s = fade(fx0);
    f32 n0 = grad1d(g_perlin_perm[i0], fx0);
    f32 n1 = grad1d(g_perlin_perm[i1], fx1);
    return 0.395f * lerp(s, n0, n1);
}

// @gow1 002e671c @gow2 001fa13c
f32 snoise2d(f32 x, f32 y) {
    s32 ix0 = fast_floor(x);
    s32 iy0 = fast_floor(y);
    f32 fx0 = x - f32(ix0), fy0 = y - f32(iy0);
    f32 fx1 = fx0 - 1.0f,   fy1 = fy0 - 1.0f;
    s32 X0 = ix0 & 255, X1 = (ix0 + 1) & 255;
    s32 Y0 = iy0 & 255, Y1 = (iy0 + 1) & 255;
    f32 s = fade(fx0), t = fade(fy0);

    f32 nx0 = lerp(s, grad2d(g_perlin_perm[X0 + g_perlin_perm[Y0]], fx0, fy0),
                      grad2d(g_perlin_perm[X1 + g_perlin_perm[Y0]], fx1, fy0));
    f32 nx1 = lerp(s, grad2d(g_perlin_perm[X0 + g_perlin_perm[Y1]], fx0, fy1),
                      grad2d(g_perlin_perm[X1 + g_perlin_perm[Y1]], fx1, fy1));
    return 0.507f * lerp(t, nx0, nx1);
}

// @gow1 002e69dc @gow2 001fa3fc
f32 spnoise2d(f32 x, f32 y, s32 px, s32 py) {
    s32 ix0 = fast_floor(x);
    s32 iy0 = fast_floor(y);
    f32 fx0 = x - f32(ix0), fy0 = y - f32(iy0);
    f32 fx1 = fx0 - 1.0f,   fy1 = fy0 - 1.0f;
    s32 X0 = pos_mod(ix0, px) & 255,     X1 = pos_mod(ix0 + 1, px) & 255;
    s32 Y0 = pos_mod(iy0, py) & 255,     Y1 = pos_mod(iy0 + 1, py) & 255;
    f32 s = fade(fx0), t = fade(fy0);

    f32 nx0 = lerp(s, grad2d(g_perlin_perm[X0 + g_perlin_perm[Y0]], fx0, fy0),
                      grad2d(g_perlin_perm[X1 + g_perlin_perm[Y0]], fx1, fy0));
    f32 nx1 = lerp(s, grad2d(g_perlin_perm[X0 + g_perlin_perm[Y1]], fx0, fy1),
                      grad2d(g_perlin_perm[X1 + g_perlin_perm[Y1]], fx1, fy1));
    return 0.507f * lerp(t, nx0, nx1);
}

// @gow1 002e6ccc @gow2 001fa6ec
f32 snoise3d(f32 x, f32 y, f32 z) {
    s32 ix0 = fast_floor(x), iy0 = fast_floor(y), iz0 = fast_floor(z);
    f32 fx0 = x - f32(ix0), fy0 = y - f32(iy0), fz0 = z - f32(iz0);
    f32 fx1 = fx0 - 1.0f,   fy1 = fy0 - 1.0f,   fz1 = fz0 - 1.0f;
    s32 X0 = ix0 & 255, X1 = (ix0 + 1) & 255;
    s32 Y0 = iy0 & 255, Y1 = (iy0 + 1) & 255;
    s32 Z0 = iz0 & 255, Z1 = (iz0 + 1) & 255;
    f32 u = fade(fx0), v = fade(fy0), w = fade(fz0);

    s32 A0 = g_perlin_perm[X0] + Y0, A1 = g_perlin_perm[X0] + Y1;
    s32 B0 = g_perlin_perm[X1] + Y0, B1 = g_perlin_perm[X1] + Y1;

    f32 nz0 = lerp(v,
                   lerp(u, grad3d(g_perlin_perm[g_perlin_perm[A0] + Z0], fx0, fy0, fz0),
                           grad3d(g_perlin_perm[g_perlin_perm[B0] + Z0], fx1, fy0, fz0)),
                   lerp(u, grad3d(g_perlin_perm[g_perlin_perm[A1] + Z0], fx0, fy1, fz0),
                           grad3d(g_perlin_perm[g_perlin_perm[B1] + Z0], fx1, fy1, fz0)));
    f32 nz1 = lerp(v,
                   lerp(u, grad3d(g_perlin_perm[g_perlin_perm[A0] + Z1], fx0, fy0, fz1),
                           grad3d(g_perlin_perm[g_perlin_perm[B0] + Z1], fx1, fy0, fz1)),
                   lerp(u, grad3d(g_perlin_perm[g_perlin_perm[A1] + Z1], fx0, fy1, fz1),
                           grad3d(g_perlin_perm[g_perlin_perm[B1] + Z1], fx1, fy1, fz1)));
    return 0.936f * lerp(w, nz0, nz1);
}

// @gow1 002e7264 @gow2 001fac84
f32 spnoise3d(f32 x, f32 y, f32 z, s32 px, s32 py, s32 pz) {
    s32 ix0 = fast_floor(x), iy0 = fast_floor(y), iz0 = fast_floor(z);
    f32 fx0 = x - f32(ix0), fy0 = y - f32(iy0), fz0 = z - f32(iz0);
    f32 fx1 = fx0 - 1.0f,   fy1 = fy0 - 1.0f,   fz1 = fz0 - 1.0f;
    s32 X0 = pos_mod(ix0, px) & 255, X1 = pos_mod(ix0 + 1, px) & 255;
    s32 Y0 = pos_mod(iy0, py) & 255, Y1 = pos_mod(iy0 + 1, py) & 255;
    s32 Z0 = pos_mod(iz0, pz) & 255, Z1 = pos_mod(iz0 + 1, pz) & 255;
    f32 u = fade(fx0), v = fade(fy0), w = fade(fz0);

    s32 A0 = g_perlin_perm[X0] + Y0, A1 = g_perlin_perm[X0] + Y1;
    s32 B0 = g_perlin_perm[X1] + Y0, B1 = g_perlin_perm[X1] + Y1;

    f32 nz0 = lerp(v,
                   lerp(u, grad3d(g_perlin_perm[g_perlin_perm[A0] + Z0], fx0, fy0, fz0),
                           grad3d(g_perlin_perm[g_perlin_perm[B0] + Z0], fx1, fy0, fz0)),
                   lerp(u, grad3d(g_perlin_perm[g_perlin_perm[A1] + Z0], fx0, fy1, fz0),
                           grad3d(g_perlin_perm[g_perlin_perm[B1] + Z0], fx1, fy1, fz0)));
    f32 nz1 = lerp(v,
                   lerp(u, grad3d(g_perlin_perm[g_perlin_perm[A0] + Z1], fx0, fy0, fz1),
                           grad3d(g_perlin_perm[g_perlin_perm[B0] + Z1], fx1, fy0, fz1)),
                   lerp(u, grad3d(g_perlin_perm[g_perlin_perm[A1] + Z1], fx0, fy1, fz1),
                           grad3d(g_perlin_perm[g_perlin_perm[B1] + Z1], fx1, fy1, fz1)));
    return 0.936f * lerp(w, nz0, nz1);
}

// @gow1 002e7870 @gow2 001fb290
f32 snoise4d(f32 x, f32 y, f32 z, f32 t) {
    s32 ix0 = fast_floor(x), iy0 = fast_floor(y), iz0 = fast_floor(z), it0 = fast_floor(t);
    f32 fx0 = x - f32(ix0), fy0 = y - f32(iy0), fz0 = z - f32(iz0), ft0 = t - f32(it0);
    f32 fx1 = fx0 - 1.0f,   fy1 = fy0 - 1.0f,   fz1 = fz0 - 1.0f,   ft1 = ft0 - 1.0f;
    s32 X0 = ix0 & 255, X1 = (ix0 + 1) & 255;
    s32 Y0 = iy0 & 255, Y1 = (iy0 + 1) & 255;
    s32 Z0 = iz0 & 255, Z1 = (iz0 + 1) & 255;
    s32 T0 = it0 & 255, T1 = (it0 + 1) & 255;
    f32 u = fade(fx0), v = fade(fy0), w = fade(fz0), s = fade(ft0);

    auto eval_w = [&](s32 Ti, f32 fti) {
        s32 A0 = g_perlin_perm[X0] + Y0, A1 = g_perlin_perm[X0] + Y1;
        s32 B0 = g_perlin_perm[X1] + Y0, B1 = g_perlin_perm[X1] + Y1;
        f32 nz0 = lerp(v,
                       lerp(u, grad4d(g_perlin_perm[g_perlin_perm[g_perlin_perm[A0] + Z0] + Ti], fx0, fy0, fz0, fti),
                               grad4d(g_perlin_perm[g_perlin_perm[g_perlin_perm[B0] + Z0] + Ti], fx1, fy0, fz0, fti)),
                       lerp(u, grad4d(g_perlin_perm[g_perlin_perm[g_perlin_perm[A1] + Z0] + Ti], fx0, fy1, fz0, fti),
                               grad4d(g_perlin_perm[g_perlin_perm[g_perlin_perm[B1] + Z0] + Ti], fx1, fy1, fz0, fti)));
        f32 nz1 = lerp(v,
                       lerp(u, grad4d(g_perlin_perm[g_perlin_perm[g_perlin_perm[A0] + Z1] + Ti], fx0, fy0, fz1, fti),
                               grad4d(g_perlin_perm[g_perlin_perm[g_perlin_perm[B0] + Z1] + Ti], fx1, fy0, fz1, fti)),
                       lerp(u, grad4d(g_perlin_perm[g_perlin_perm[g_perlin_perm[A1] + Z1] + Ti], fx0, fy1, fz1, fti),
                               grad4d(g_perlin_perm[g_perlin_perm[g_perlin_perm[B1] + Z1] + Ti], fx1, fy1, fz1, fti)));
        return lerp(w, nz0, nz1);
    };
    return 0.83f * lerp(s, eval_w(T0, ft0), eval_w(T1, ft1));
}

// @gow1 002e83bc @gow2 001fbddc
f32 spnoise4d(f32 x, f32 y, f32 z, f32 t, s32 px, s32 py, s32 pz, s32 pt) {
    s32 ix0 = fast_floor(x), iy0 = fast_floor(y), iz0 = fast_floor(z), it0 = fast_floor(t);
    f32 fx0 = x - f32(ix0), fy0 = y - f32(iy0), fz0 = z - f32(iz0), ft0 = t - f32(it0);
    f32 fx1 = fx0 - 1.0f,   fy1 = fy0 - 1.0f,   fz1 = fz0 - 1.0f,   ft1 = ft0 - 1.0f;
    s32 X0 = pos_mod(ix0, px) & 255, X1 = pos_mod(ix0 + 1, px) & 255;
    s32 Y0 = pos_mod(iy0, py) & 255, Y1 = pos_mod(iy0 + 1, py) & 255;
    s32 Z0 = pos_mod(iz0, pz) & 255, Z1 = pos_mod(iz0 + 1, pz) & 255;
    s32 T0 = pos_mod(it0, pt) & 255, T1 = pos_mod(it0 + 1, pt) & 255;
    f32 u = fade(fx0), v = fade(fy0), w = fade(fz0), s = fade(ft0);

    auto eval_w = [&](s32 Ti, f32 fti) {
        s32 A0 = g_perlin_perm[X0] + Y0, A1 = g_perlin_perm[X0] + Y1;
        s32 B0 = g_perlin_perm[X1] + Y0, B1 = g_perlin_perm[X1] + Y1;
        f32 nz0 = lerp(v,
                       lerp(u, grad4d(g_perlin_perm[g_perlin_perm[g_perlin_perm[A0] + Z0] + Ti], fx0, fy0, fz0, fti),
                               grad4d(g_perlin_perm[g_perlin_perm[g_perlin_perm[B0] + Z0] + Ti], fx1, fy0, fz0, fti)),
                       lerp(u, grad4d(g_perlin_perm[g_perlin_perm[g_perlin_perm[A1] + Z0] + Ti], fx0, fy1, fz0, fti),
                               grad4d(g_perlin_perm[g_perlin_perm[g_perlin_perm[B1] + Z0] + Ti], fx1, fy1, fz0, fti)));
        f32 nz1 = lerp(v,
                       lerp(u, grad4d(g_perlin_perm[g_perlin_perm[g_perlin_perm[A0] + Z1] + Ti], fx0, fy0, fz1, fti),
                               grad4d(g_perlin_perm[g_perlin_perm[g_perlin_perm[B0] + Z1] + Ti], fx1, fy0, fz1, fti)),
                       lerp(u, grad4d(g_perlin_perm[g_perlin_perm[g_perlin_perm[A1] + Z1] + Ti], fx0, fy1, fz1, fti),
                               grad4d(g_perlin_perm[g_perlin_perm[g_perlin_perm[B1] + Z1] + Ti], fx1, fy1, fz1, fti)));
        return lerp(w, nz0, nz1);
    };
    return 0.83f * lerp(s, eval_w(T0, ft0), eval_w(T1, ft1));
}

// ---------------------------------------------------------------------------------------------- [0,1] & vector noise wrappers

static constexpr f32 kOffX1 = 19.34f;
static constexpr f32 kOffY1 = 7.66f;
static constexpr f32 kOffZ1 = 3.23f;
static constexpr f32 kOffW1 = 2.77f;

static constexpr f32 kOffX2 = 5.47f;
static constexpr f32 kOffY2 = 17.85f;
static constexpr f32 kOffZ2 = 11.04f;
static constexpr f32 kOffW2 = 13.19f;

// the nearest integer period: floor(p + 0.5) (truncation, one less at or below zero, as the PS3 code does)
static inline s32 round_period(f32 p) {
    f32 hp = p + 0.5f;
    return (hp > 0.0f) ? static_cast<s32>(hp) : static_cast<s32>(hp) - 1;
}

// @gow1 002e8fa4 @gow2 001fc9c4
f32 noise2d(f32 x, f32 y) {
    return 0.5f * snoise2d(x, y) + 0.5f;
}

// @gow1 002e8fcc @gow2 001fc9ec
f32 pnoise2d(f32 x, f32 y, f32 px, f32 py) {
    return 0.5f * spnoise2d(x, y, round_period(px), round_period(py)) + 0.5f;
}

// @gow1 002e90a0 @gow2 001fcac0
f32 noise3d(const be<f32>* v) {
    return 0.5f * snoise3d(v[0], v[1], v[2]) + 0.5f;
}

// @gow1 002e90d4 @gow2 001fcaf4
f32 pnoise3d(const be<f32>* v, const be<f32>* p) {
    return 0.5f * spnoise3d(v[0], v[1], v[2], round_period(p[0]), round_period(p[1]), round_period(p[2])) + 0.5f;
}

// @gow1 002e920c @gow2 001fcc2c
f32 noise4d(const be<f32>* v, f32 w) {
    return 0.5f * snoise4d(v[0], v[1], v[2], w) + 0.5f;
}

// @gow1 002e9244 @gow2 001fcc64
f32 pnoise4d(const be<f32>* v, f32 w, const be<f32>* p, f32 pw) {
    return 0.5f * spnoise4d(v[0], v[1], v[2], w,
                            round_period(p[0]), round_period(p[1]), round_period(p[2]), round_period(pw)) + 0.5f;
}

// @gow1 002e93d4 @gow2 001fcdf4
be<f32>* vpnoise4d(be<f32>* out, const be<f32>* v, f32 w, const be<f32>* p, f32 pw) {
    s32 px = round_period(p[0]), py = round_period(p[1]), pz = round_period(p[2]), pt = round_period(pw);
    f32 x = v[0], y = v[1], z = v[2];
    out[0] = spnoise4d(x, y, z, w, px, py, pz, pt);
    out[1] = spnoise4d(x + kOffX1, y + kOffY1, z + kOffZ1, w + kOffW1, px, py, pz, pt);
    out[2] = spnoise4d(x + kOffX2, y + kOffY2, z + kOffZ2, w + kOffW2, px, py, pz, pt);
    return out;
}

// @gow1 002e9620 @gow2 001fd040
be<f32>* vnoise4d(be<f32>* out, const be<f32>* v, f32 w) {
    f32 x = v[0], y = v[1], z = v[2];
    out[0] = snoise4d(x, y, z, w);
    out[1] = snoise4d(x + kOffX1, y + kOffY1, z + kOffZ1, w + kOffW1);
    out[2] = snoise4d(x + kOffX2, y + kOffY2, z + kOffZ2, w + kOffW2);
    return out;
}

// @gow1 002e96fc @gow2 001fd11c
be<f32>* vpnoise3d(be<f32>* out, const be<f32>* v, const be<f32>* p) {
    s32 px = round_period(p[0]), py = round_period(p[1]), pz = round_period(p[2]);
    f32 x = v[0], y = v[1], z = v[2];
    out[0] = spnoise3d(x, y, z, px, py, pz);
    out[1] = spnoise3d(x + kOffX1, y + kOffY1, z + kOffZ1, px, py, pz);
    out[2] = spnoise3d(x + kOffX2, y + kOffY2, z + kOffZ2, px, py, pz);
    return out;
}

// @gow1 002e98d0 @gow2 001fd2f0
be<f32>* vnoise3d(be<f32>* out, const be<f32>* v) {
    f32 x = v[0], y = v[1], z = v[2];
    out[0] = snoise3d(x, y, z);
    out[1] = snoise3d(x + kOffX1, y + kOffY1, z + kOffZ1);
    out[2] = snoise3d(x + kOffX2, y + kOffY2, z + kOffZ2);
    return out;
}

// @gow1 002e998c @gow2 001fd3ac
be<f32>* vpnoise2d(be<f32>* out, f32 x, f32 y, f32 px, f32 py) {
    s32 ipx = round_period(px), ipy = round_period(py);
    out[0] = spnoise2d(x, y, ipx, ipy);
    out[1] = spnoise2d(x + kOffX1, y + kOffY1, ipx, ipy);
    out[2] = spnoise2d(x + kOffX2, y + kOffY2, ipx, ipy);
    return out;
}

// @gow1 002e9ad8 @gow2 001fd4f8
be<f32>* vnoise2d(be<f32>* out, f32 x, f32 y) {
    out[0] = snoise2d(x, y);
    out[1] = snoise2d(x + kOffX1, y + kOffY1);
    out[2] = snoise2d(x + kOffX2, y + kOffY2);
    return out;
}

// @gow1 002e9b6c @gow2 001fd58c
f32 noise1d(f32 x) {
    return 0.5f * snoise1d(x) + 0.5f;
}

// @gow1 002e9c70 @gow2 001fd690
be<f32>* vnoise1d(be<f32>* out, f32 x) {
    out[0] = snoise1d(x);
    out[1] = snoise1d(x + kOffX1);
    out[2] = snoise1d(x + kOffX2);
    return out;
}

// @gow1 002e9f84 @gow2 001fd9a4
be<f32>* vpnoise1d(be<f32>* out, f32 x, f32 px) {
    s32 ipx = round_period(px);
    out[0] = spnoise1d(x, ipx);
    out[1] = spnoise1d(x + kOffX1, ipx);
    out[2] = spnoise1d(x + kOffX2, ipx);
    return out;
}

// @gow1 002ea324 @gow2 001fdd44
f32 pnoise1d(f32 x, f32 px) {
    return 0.5f * spnoise1d(x, round_period(px)) + 0.5f;
}

// ---------------------------------------------------------------------------------------------- RandomScope & PRNG

struct RandomScope {
    bep<RandomScope> prev;   // 0x00
    bep<RandomScope> next;   // 0x04
    bep<be<u32>> seed_ptr;   // 0x08 (non-null when external seed is supplied)
    be<u32> inline_seed;     // 0x0c (used when seed_ptr == nullptr)
};
GOWC_SIZE(RandomScope, 0x10);

extern bep<RandomScope> g_random_scope_top;   // @gow1 008106a4 @gow2 006b9ac8
bep<RandomScope> g_random_scope_top;          // @gow1 008106a4 @gow2 006b9ac8

static inline u32 lcg_step(be<u32>* state) {
    u32 s = u32(*state) * 1103515245u + 12345u;
    *state = s;
    return s;
}

// @gow1 002ea488 @gow2 001fdea8 @gow1 002ea4b8 @gow2 001fded8
void random_scope_destruct(RandomScope* self) {
    RandomScope* prev = self->prev.get();
    if (prev) prev->next = self->next;
    if (!self->next) g_random_scope_top = prev;
}

// @gow1 002ea4e8 @gow2 001fdf08
void random_scope_push(RandomScope* self) {
    self->next = nullptr;
    self->prev = g_random_scope_top;
    g_random_scope_top = self;
}

// @gow1 002ea504 @gow2 001fdf24
be<u32>* random_get_active_seed() {
    RandomScope* top = g_random_scope_top.get();
    if (be<u32>* p = top->seed_ptr.get()) return p;
    return &top->inline_seed;
}

// Sum of eight LCG outputs (each zero-extended into a 64-bit sum), >> 4, as a float: about 8 * 2^28 for a
// uniform seed, so sum * 2^-28 * span - 4 * span + mean is mean + span * (0..8 - 4) (Irwin-Hall bell).
// Single precision fmadds / fadds as in the code: (f32(sum >> 4) * (span * 2^-28) + span * -4) + mean.
// @gow1 002ea530 @gow2 001fdf50
f32 random_gaussian(be<u32>* seed, f32 mean, f32 stddev) {
    u64 sum = 0;
    for (int i = 0; i < 8; ++i) {
        sum += lcg_step(seed);
    }
    static constexpr f32 kScale = 3.7252903e-9f;   // 0x31800000 = 2^-28
    f32 scaled = f32(s64(sum) >> 4);
    return (scaled * (stddev * kScale) + stddev * -4.0f) + mean;
}

// @gow1 002ea5f0 @gow2 001fe010 @gow1 002ea614 @gow2 001fe034
void random_scope_construct_ptr(RandomScope* self, be<u32>* seed_ptr) {
    self->seed_ptr = seed_ptr;
    self->inline_seed = 0;
    self->next = nullptr;
    self->prev = g_random_scope_top;
    g_random_scope_top = self;
}

// @gow1 002ea638 @gow2 001fe058 @gow1 002ea65c @gow2 001fe07c
void random_scope_construct_val(RandomScope* self, u32 seed_val) {
    self->inline_seed = seed_val;
    self->seed_ptr = nullptr;
    self->next = nullptr;
    self->prev = g_random_scope_top;
    g_random_scope_top = self;
}

// @gow1 002ea680 @gow2 001fe0a0
be<f32>* random_sphere_vec(be<f32>* out, be<u32>* seed, f32 radius) {
    static constexpr f32 kU28ToUnit = 3.7252903e-9f;
    static constexpr f32 kTwoPi = 6.28318530717958647692f;
    u32 r0 = lcg_step(seed) >> 4;
    u32 r1 = lcg_step(seed) >> 4;
    f32 u = f32(r0) * kU28ToUnit;
    f32 v = f32(r1) * kU28ToUnit;
    f32 z = 1.0f - 2.0f * u;
    f32 r_xy = std::sqrt(1.0f - z * z > 0.0f ? 1.0f - z * z : 0.0f);
    f32 phi = v * kTwoPi;
    out[0] = radius * r_xy * std::cos(phi);
    out[1] = radius * r_xy * std::sin(phi);
    out[2] = radius * z;
    return out;
}

// @gow1 002ea79c @gow2 001fe1bc
be<f32>* random_spherical_cone_vec(be<f32>* out, be<u32>* seed, f32 radius, f32 half_angle_y, f32 half_angle_z) {
    static constexpr f32 kU28ToUnit = 3.7252903e-9f;
    u32 r0 = lcg_step(seed) >> 4;
    u32 r1 = lcg_step(seed) >> 4;
    f32 u = f32(r0) * kU28ToUnit * 2.0f - 1.0f;
    f32 v = f32(r1) * kU28ToUnit * 2.0f - 1.0f;
    f32 ay = u * half_angle_y;
    f32 az = v * half_angle_z;
    f32 cy = std::cos(ay), sy = std::sin(ay);
    f32 cz = std::cos(az), sz = std::sin(az);
    out[0] = radius * cy * cz;
    out[1] = radius * sz;
    out[2] = radius * sy * cz;
    return out;
}

// @gow1 002ea8d4 @gow2 001fe2f4
be<f32>* random_cone_dir(be<f32>* out, be<u32>* seed, f32 span_y, f32 span_z) {
    return random_spherical_cone_vec(out, seed, 1.0f, 0.5f * span_y, 0.5f * span_z);
}

}  // namespace gowc::component
