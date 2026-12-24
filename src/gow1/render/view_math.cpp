// SuperMedo God of War Collection PC - decompiled GOW1: the renderer's matrix helpers and the view's screen /
// GS projection / planes (split from view.cpp; GOW2 has these as they are, so the file is shared).
#include "gow1/render/view.h"
#include "gow1/render/video.h"

#include <bit>
#include <cmath>

#include "gow1/core/trig.h"
#include "gow1/render/gfx.h"
#include "platform/rsx/gcm_state.h"

namespace gowc::render {

using engine::Mat4;
using engine::Vec4;

namespace {

inline f32 fmadd(f32 a, f32 b, f32 c) { return std::fma(a, b, c); }   // PPU fmadds: one rounding

void set_vec(Vec4& v, f32 x, f32 y, f32 z, f32 w) {
    v.x = x;
    v.y = y;
    v.z = z;
    v.w = w;
}

const f32 kZScaleA = std::bit_cast<f32>(0x83000000u);      // -2^-121
const f32 kZBiasA = std::bit_cast<f32>(0x0d000000u);       // 2^-101
const f32 kEpsW = std::bit_cast<f32>(0x33000000u);         // 2^-25

}  // namespace

// ---------------------------------------------------------------------------------------------------------
// matrices

// out = a * b, each element (a1*b1j + a0*b0j + a2*b2j + a3*b3j) in fused steps; a is reread per element
// @gow1 001cbe10 @gow2 002b7cc0
void mat4_mul(Mat4* out, const Mat4* a, const Mat4* b) {
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4; j++) {
            f32 t = f32(a->m[i * 4 + 1]) * f32(b->m[4 + j]);
            t = fmadd(a->m[i * 4 + 0], b->m[j], t);
            t = fmadd(a->m[i * 4 + 2], b->m[8 + j], t);
            t = fmadd(a->m[i * 4 + 3], b->m[12 + j], t);
            out->m[i * 4 + j] = t;
        }
    }
}

// @gow1 001cc278 @gow2 002b8294  the inverse of an affine matrix (3x3 by cofactors over the determinant, then the
// translation through it; the last column 0, 0, 0, 1)
void mat4_inverse_affine(Mat4* out, const Mat4* in) {
    const f32 a = in->m[0], b = in->m[1], c = in->m[2];
    const f32 d = in->m[4], e = in->m[5], f = in->m[6];
    const f32 g = in->m[8], h = in->m[9], k = in->m[10];
    const f32 tx = in->m[12], ty = in->m[13], tz = in->m[14];
    auto fmsub = [](f32 x, f32 y, f32 z) { return std::fma(x, y, -z); };   // PPU fmsubs
    // cofactors (the transposed adjugate)
    f32 r00 = fmsub(k, e, h * f), r01 = fmsub(h, c, k * b), r02 = fmsub(f, b, e * c);
    f32 r10 = fmsub(g, f, k * d), r11 = fmsub(k, a, g * c), r12 = fmsub(d, c, f * a);
    f32 r20 = fmsub(h, d, g * e), r21 = fmsub(g, b, h * a), r22 = fmsub(e, a, d * b);
    out->m[15] = 1.0f;
    const f32 det = fmadd(r20, c, fmadd(r00, a, r10 * b));
    const f32 inv = 1.0f / det;
    r00 *= inv, r01 *= inv, r02 *= inv;
    r10 *= inv, r11 *= inv, r12 *= inv;
    r20 *= inv, r21 *= inv, r22 *= inv;
    const f32 zero = inv * 0.0f;   // (NaN for a singular matrix, as on the PS3)
    out->m[4] = r10, out->m[5] = r11, out->m[6] = r12;
    out->m[0] = r00, out->m[1] = r01, out->m[2] = r02;
    out->m[8] = r20, out->m[9] = r21;
    out->m[11] = zero, out->m[3] = zero, out->m[7] = zero;
    out->m[10] = r22;
    out->m[12] = -fmadd(tz, r20, fmadd(tx, r00, ty * r10));
    out->m[13] = -fmadd(tz, r21, fmadd(tx, r01, ty * r11));
    out->m[14] = -fmadd(tz, r22, fmadd(tx, r02, ty * r12));
}

// @gow1 001cc3d8 @gow2 002b86a0
// Inverse of a rotation + translation: the transposed 3x3, then the translation row -t * R^T.
void mat4_inverse_rigid(Mat4* out, const Mat4* in) {
    f32 a[12];
    for (int i = 0; i < 12; i++) a[i] = in->m[i];
    for (int r = 0; r < 3; r++) {
        for (int c = 0; c < 3; c++) out->m[r * 4 + c] = a[c * 4 + r];
        out->m[r * 4 + 3] = 0.0f;
    }
    out->m[12] = a[3];
    out->m[13] = a[7];
    out->m[14] = a[11];
    out->m[15] = 1.0f;
    // the translation is read after the stores above (they alias only if out == in)
    f32 tx = -f32(in->m[12]), ty = -f32(in->m[13]), tz = -f32(in->m[14]), tw = -f32(in->m[15]);
    f32 w = ty * 0.0f;
    w = fmadd(tx, 0.0f, w);
    w = fmadd(tz, 0.0f, w);
    w = tw + w;
    f32 x = fmadd(tw, a[3], fmadd(tz, a[2], fmadd(tx, a[0], ty * a[1])));
    f32 y = fmadd(tw, a[7], fmadd(tz, a[6], fmadd(tx, a[4], ty * a[5])));
    f32 z = fmadd(tw, a[11], fmadd(tz, a[10], fmadd(tx, a[8], ty * a[9])));
    out->m[12] = x;
    out->m[13] = y;
    out->m[14] = z;
    out->m[15] = -w;
}

// @gow1 001cc638 @gow2 002b887c  the 3x3 of `out` set to the rotation by `angle` about the unit `axis` (Rodrigues' form:
// c + t*a*a on the diagonal, t = 1 - c); the fourth row and column are left as they were
void mat4_axis_rotation(f32 angle, Mat4* out, Vec4 axis) {
    const f32 x = axis.x, y = axis.y, z = axis.z;
    const f32 c = math::sin_cos(angle, 1);
    const f32 s = math::sin_cos(angle, 0);
    const f32 t = 1.0f - c;
    const f32 yz = t * (y * z), xy = t * (x * y), xz = t * (x * z);
    const f32 sx = s * x, sy = s * y, sz = s * z;
    out->m[0] = fmadd(t, x * x, c);
    out->m[5] = fmadd(t, y * y, c);
    out->m[10] = fmadd(t, z * z, c);
    out->m[4] = xy + sz;
    out->m[1] = xy - sz;
    out->m[8] = xz - sy;
    out->m[2] = xz + sy;
    out->m[9] = yz + sx;
    out->m[6] = yz - sx;
}

// @gow1 001cb504 @gow2 002b73a4  the cube root of x >= 0: a start from sqrt(x) / 16 + x^(1/4), one Newton-like step
// (x / r^2 + 2r), then four of r = (2r + 9x / r^2) / 3 written as r * 2/3 + 9x / r^2, the last one scaled
// by 1/3 (the iteration carries a factor 3)
f32 cube_root(f32 x) {
    const f32 sq = std::sqrt(x);
    f32 r = fmadd(sq, 0.0625f, std::sqrt(sq));
    const f32 x9 = x * 9.0f;
    r = x / (r * r) + (r + r);
    r = fmadd(r, 0.6666667f, x9 / (r * r));
    r = fmadd(r, 0.6666667f, x9 / (r * r));
    r = fmadd(r, 0.6666667f, x9 / (r * r));
    r = fmadd(r, 0.6666667f, x9 / (r * r));
    return r * 0.33333334f;
}

// @gow1 001f000c @gow2 0014964c
f32 gfx_aspect(const Gfx* g) {
    const f32 window_aspect = f32(rsx::g.window_aspect.load());
    return window_aspect > 0.0f ? window_aspect : f32(g->layout.aspect);
}

// ---------------------------------------------------------------------------------------------------------
// the view

// The screen matrices: clip space to pixels around the GS centre (2048, 2048), depth into the 20-bit range.
// @gow1 001a2590 @gow2 00299214
void view_set_screen(View* v) {
    f32 hw = f32(u32(g_video.render_w)) * 0.5f * (f32(v->vp_x1) - f32(v->vp_x0));
    f32 hh = f32(u32(g_video.render_h)) * 0.5f * (f32(v->vp_y1) - f32(v->vp_y0));
    f32 zk = f32(v->zscale) * kZScaleA;
    set_vec(v->_330, hw, hh, zk, kEpsW);
    set_vec(v->_340, 2047.5f, 2047.5f, zk, kEpsW);
    set_vec(v->_350, 526336.0f, 526336.0f, kZBiasA - zk, 0.0f);
    set_vec(v->screen_scale, hw, hh, f32(v->zscale) * -0.5f, 0.0f);
    set_vec(v->gs_scale, 2047.5f, 2047.5f, f32(v->zscale) * -0.5f, 0.0f);
    set_vec(v->screen_offset, 2048.0f, 2048.0f, fmadd(v->zscale, 0.5f, 524288.0f), 0.0f);

    const Vec4& s = v->screen_scale;
    const Vec4& o = v->screen_offset;
    Mat4& m = v->screen;
    m.m[0] = f32(s.x); m.m[1] = 0.0f;     m.m[2] = 0.0f;      m.m[3] = 0.0f;
    m.m[4] = 0.0f;     m.m[5] = f32(s.y); m.m[6] = 0.0f;      m.m[7] = 0.0f;
    m.m[8] = 0.0f;     m.m[9] = 0.0f;     m.m[10] = f32(s.z); m.m[11] = 0.0f;
    m.m[12] = 2048.0f; m.m[13] = 2048.0f; m.m[14] = f32(o.z); m.m[15] = 1.0f;

    const Vec4& g = v->gs_scale;
    Mat4& k = v->gs_screen;
    k.m[0] = f32(g.x);  k.m[1] = 0.0f;      k.m[2] = 0.0f;       k.m[3] = 0.0f;
    k.m[4] = 0.0f;      k.m[5] = f32(g.y);  k.m[6] = 0.0f;       k.m[7] = 0.0f;
    k.m[8] = 0.0f;      k.m[9] = 0.0f;      k.m[10] = f32(g.z);  k.m[11] = 0.0f;
    k.m[12] = f32(o.x); k.m[13] = f32(o.y); k.m[14] = f32(o.z);  k.m[15] = 1.0f;
}

// The projection again with the tangents scaled to the GS half range (2047.5 / screen half size).
// @gow1 001a24cc @gow2 00299150
void view_set_gs_projection(View* v) {
    f32 n = v->near_plane, f = v->far_plane;
    f32 gx = f32(v->tan_x) * 2047.5f / f32(v->screen_scale.x);
    v->gs_tan_x = gx;
    v->gs_far = f;
    v->gs_near = n;
    f32 gy = f32(v->tan_y) * 2047.5f / f32(v->screen_scale.y);
    v->gs_tan_y = gy;
    Mat4& p = v->gs_proj;
    p.m[0] = 1.0f / gx;  p.m[1] = 0.0f;       p.m[2] = 0.0f;                    p.m[3] = 0.0f;
    p.m[4] = 0.0f;       p.m[5] = -1.0f / gy; p.m[6] = 0.0f;                    p.m[7] = 0.0f;
    p.m[8] = 0.0f;       p.m[9] = 0.0f;       p.m[10] = (f + n) / (n - f);      p.m[11] = -1.0f;
    p.m[12] = 0.0f;      p.m[13] = 0.0f;      p.m[14] = f * (n + n) / (f - n);  p.m[15] = 0.0f;
}

// Four side planes of the frustum through the eye, normalised: (-1, 0, -t) / sqrt(t*t + 1) and the like.
// @gow1 001a1dec @gow2 00298b5c
void view_set_planes(View* v) {
    f32 t = v->tan_x;
    f32 d = std::sqrt(fmadd(t, t, 1.0f));
    set_vec(v->planes[0], -1.0f / d, 0.0f, -(t / d), 0.0f);
    t = v->tan_y;
    d = std::sqrt(fmadd(t, t, 1.0f));
    set_vec(v->planes[1], 0.0f, -1.0f / d, -(t / d), 0.0f);
    t = v->gs_tan_x;
    d = std::sqrt(fmadd(t, t, 1.0f));
    set_vec(v->planes[2], -1.0f / d, 0.0f, -(t / d), 0.0f);
    t = v->gs_tan_y;
    d = std::sqrt(fmadd(t, t, 1.0f));
    set_vec(v->planes[3], 0.0f, -1.0f / d, -(t / d), 0.0f);
}

}  // namespace gowc::render
