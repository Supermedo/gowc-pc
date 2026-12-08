// SuperMedo God of War Collection PC - decompiled GOW1: the quaternion / small-vector library
// (0x1000c0..0x1027fc, 0x10f95c). See quat_lib.h for the conventions.
#include "gow1/component/quat_lib.h"

#include <bit>
#include <cmath>
#include <cstring>

#include "gow1/core/reader.h"
#include "gow1/core/stream.h"
#include "gow1/core/trig.h"
#include "gow1/libm/libm.h"

extern "C" gowc::u8 g_00562688[];   // the identity 3x4 (data_static_init.cpp)

namespace gowc::component {

namespace {

constexpr f32 kEpsilon = std::bit_cast<f32>(0x34000000u);      // FLT_EPSILON
constexpr f32 kFltMax = std::bit_cast<f32>(0x7f7fffffu);
constexpr f32 kNormalizeMin = std::bit_cast<f32>(0x3a9c4000u);   // 0.0011920929

// fsqrts, and the libm square root when the instruction gives a NaN (the PS3 code's pattern)
f32 sqrt_checked(f32 x) {
    const f32 r = std::sqrt(x);
    return r == r ? r : libm::sqrtf(x);
}

f32 sin_f(f32 a) { return math::sin_cos(a, 0); }
f32 cos_f(f32 a) { return math::sin_cos(a, 1); }

// x . y over 4 floats, in the PS3 order (y first, then x, z, w)
f32 dot4(const f32* a, const f32* b) {
    return std::fmaf(a[3], b[3], std::fmaf(a[2], b[2], std::fmaf(a[0], b[0], a[1] * b[1])));
}
// |v|^2 over 3 / 4 floats in the same order
f32 len2_3(f32 x, f32 y, f32 z) { return std::fmaf(z, z, std::fmaf(x, x, y * y)); }
f32 len2_4(f32 x, f32 y, f32 z, f32 w) { return std::fmaf(w, w, std::fmaf(z, z, std::fmaf(x, x, y * y))); }

// a * b (Hamilton product), with the PS3's operation order
void quat_mul(f32* out, const f32* a, const f32* b) {
    const f32 x = std::fmaf(a[3], b[0], b[3] * a[0]) + std::fmaf(a[1], b[2], -(b[1] * a[2]));
    const f32 y = std::fmaf(a[3], b[1], b[3] * a[1]) + std::fmaf(b[0], a[2], -(a[0] * b[2]));
    const f32 z = std::fmaf(a[3], b[2], b[3] * a[2]) + std::fmaf(a[0], b[1], -(b[0] * a[1]));
    const f32 w = std::fmaf(a[3], b[3], -std::fmaf(a[2], b[2], std::fmaf(a[0], b[0], a[1] * b[1])));
    out[0] = x;
    out[1] = y;
    out[2] = z;
    out[3] = w;
}

// the vector part of log(q): acos(min(w, 1)) / sin(that) * xyz (xyz as is for a zero angle; no scale when
// the division would overflow)
void quat_log_vec(f32* out, const f32* q) {
    const f32 w = !(q[3] <= 1.0f) ? 1.0f : q[3];   // a NaN becomes 1 (ble)
    const f32 a = libm::acosf(w);
    if (a == 0.0f) {
        out[0] = q[0];
        out[1] = q[1];
        out[2] = q[2];
        return;
    }
    const f32 s = sin_f(a);
    f32 k = 0.0f;
    if (!(std::fabs(s) < 1.0f) || !(std::fabs(a) >= std::fabs(s) * kFltMax)) k = a / s;
    out[0] = k * q[0];
    out[1] = k * q[1];
    out[2] = k * q[2];
}

// sin(x) / x, 1 near zero (x^2 under FLT_EPSILON)
f32 sinc(f32 x) { return !(x * x < kEpsilon) ? sin_f(x) / x : 1.0f; }

// a rotation quaternion's 3x3 matrix (rows of 3) into m[0..8]
template <class T>
void quat_to_mat3(T* m, const f32* q) {
    const f32 x = q[0], y = q[1], z = q[2], w = q[3];
    const f32 y2 = y + y, x2 = x + x, z2 = z + z;
    const f32 yy = y * y2, xx = x * x2, zz = z * z2;
    const f32 yz = y2 * z, wx = w * x2, wz = w * z2, wy = w * y2, xy = x2 * y, xz = x2 * z;
    const f32 one_yy = 1.0f - yy, one_xx = 1.0f - xx;
    m[7] = yz - wx;
    m[5] = wx + yz;
    m[3] = xy - wz;
    m[6] = wy + xz;
    m[1] = wz + xy;
    m[0] = one_yy - zz;
    m[8] = one_xx - yy;
    m[2] = xz - wy;
    m[4] = one_xx - zz;
}

}  // namespace

// @gow1 001000c0 @gow2 00190628  between two Mat34s: the rotations slerped (shortest way; nearly equal ones (dot above 0.87)
// lerped), both renormalised, the positions lerped
be<f32>* mat34_blend(f32 t, be<f32>* out, const be<f32>* a, const be<f32>* b) {
    const f32 u = 1.0f - t;
    const f32 ax = a[9], ay = a[10], az = a[11];
    const f32 bx = b[9], by = b[10], bz = b[11];
    f32 qa[4], qb[4];
    mat34_to_quat(qa, a);
    mat34_to_quat(qb, b);
    f32 d = std::fmaf(qb[3], qa[3], std::fmaf(qb[2], qa[2], std::fmaf(qb[0], qa[0], qb[1] * qa[1])));
    if (d < 0.0f) {
        d = -d;
        for (f32& c : qb) c = -c;
    }
    f32 x, y, z, w;
    if (d > std::bit_cast<f32>(0x3f5eb852u)) {   // 0.87
        y = std::fmaf(t, qb[1] - qa[1], qa[1]);
        x = std::fmaf(t, qb[0] - qa[0], qa[0]);
        z = std::fmaf(t, qb[2] - qa[2], qa[2]);
        w = std::fmaf(t, qb[3] - qa[3], qa[3]);
    } else {
        const f32 ang = libm::acosf(d);
        const f32 sa = sin_f(u * ang);
        const f32 sb = sin_f(t * ang);
        y = std::fmaf(qa[1], sa, sb * qb[1]);
        x = std::fmaf(qa[0], sa, sb * qb[0]);
        z = std::fmaf(qa[2], sa, sb * qb[2]);
        w = std::fmaf(qa[3], sa, sb * qb[3]);
    }
    const f32 len = std::sqrt(len2_4(x, y, z, w));
    const f32 q[4] = {x / len, y / len, z / len, w / len};
    out[9] = std::fmaf(ax, u, bx * t);
    out[11] = std::fmaf(az, u, bz * t);
    out[10] = std::fmaf(ay, u, by * t);
    quat_to_mat3(out, q);
    return out;
}

// @gow1 001003d0 @gow1 00100564 @gow2 00190938 @gow2 00190acc  a Mat34 from the reader (12 big-endian floats)
void mat34_read(be<f32>* m, core::Reader* r) {
    for (int i = 0; i < 12; ++i) {
        be<f32> v;
        core::reader_read(r, &v, 4);
        m[i] = v;
    }
}

// @gow1 001006f8 @gow2 00191000
s32 quat_same_hemisphere(const f32* a, const f32* b) { return dot4(a, b) >= 0.0f ? 1 : 0; }

// @gow1 00100748 @gow2 00191050
void quat_align(f32* a, const f32* b) {
    if (dot4(a, b) >= 0.0f) return;
    const f32 w = -a[3];
    a[3] = w;
    a[2] = -a[2];
    a[0] = -a[0];
    a[1] = -a[1];
}

// @gow1 001007bc @gow2 001910c4
f32 quat_angle_acos(const f32* a, const f32* b) {
    const f32 r = libm::acosf(dot4(a, b));
    return r + r;
}

// @gow1 00100814 @gow2 0019111c  the quaternion of a 3x3 rotation (rows of 3): from the trace when trace + 1 > 1, else from
// the largest diagonal element
f32* mat3_to_quat(f32* q, const f32* m) {
    const f32 m00 = m[0], m01 = m[1], m02 = m[2];
    const f32 m10 = m[3], m11 = m[4], m12 = m[5];
    const f32 m20 = m[6], m21 = m[7], m22 = m[8];
    const f32 tr = m22 + (m11 + (m00 + 1.0f));
    if (tr > 1.0f) {
        const f32 w = sqrt_checked(tr) * 0.5f;
        q[3] = w;
        const f32 k = 0.25f / w;
        q[2] = k * (m01 - m10);
        q[0] = k * (m12 - m21);
        q[1] = k * (m20 - m02);
        return q;
    }
    bool z_case;
    if (m00 < m11) {
        if (!(m11 < m22)) {   // y the largest
            const f32 s2 = sqrt_checked(((m11 - m22) - m00) + 1.0f);
            const f32 d = s2 + s2;
            q[1] = d * 0.25f;
            q[0] = (m10 + m01) / d;
            q[3] = (m20 - m02) / d;
            q[2] = (m21 + m12) / d;
            return q;
        }
        z_case = true;
    } else {
        z_case = m00 < m22;
    }
    if (z_case) {
        const f32 s2 = sqrt_checked(((m22 - m00) - m11) + 1.0f);
        const f32 d = s2 + s2;
        q[2] = d * 0.25f;
        q[0] = (m20 + m02) / d;
        q[3] = (m01 - m10) / d;
        q[1] = (m21 + m12) / d;
        return q;
    }
    const f32 s2 = sqrt_checked(((m00 - m11) - m22) + 1.0f);
    const f32 d = s2 + s2;
    q[0] = d * 0.25f;
    q[1] = (m10 + m01) / d;
    q[3] = (m12 - m21) / d;
    q[2] = (m20 + m02) / d;
    return q;
}

// @gow1 00100a60 @gow2 00191368  the rotation of a matrix with rows of 4 floats
f32* mat4_rows_to_quat(f32* q, const be<f32>* m) {
    const f32 r[9] = {m[0], m[1], m[2], m[4], m[5], m[6], m[8], m[9], m[10]};
    return mat3_to_quat(q, r);
}

// @gow1 00100ae4 @gow2 001913ec  the rotation of a Mat34 (copied first)
f32* mat34_to_quat(f32* q, const be<f32>* m) {
    const f32 r[9] = {m[0], m[1], m[2], m[3], m[4], m[5], m[6], m[7], m[8]};
    return mat3_to_quat(q, r);
}

// @gow1 00100b68 @gow2 00191470  the rotation by |v| radians about v (identity under FLT_EPSILON)
f32* quat_from_rotvec(f32* q, const f32* v) {
    f32 len;
    vec3_length_to(&len, v);
    const f32 half = len * 0.5f;
    if (std::fabs(0.0f - half) < kEpsilon) {
        q[2] = 0.0f;
        q[3] = 1.0f;
        q[0] = 0.0f;
        q[1] = 0.0f;
        return q;
    }
    const f32 s = sin_f(half);
    const f32 c = cos_f(half);
    q[3] = c;
    const f32 k = 1.0f / std::sqrt(len2_3(v[0], v[1], v[2]));
    q[0] = s * (k * v[0]);
    q[1] = s * (k * v[1]);
    q[2] = s * (k * v[2]);
    return q;
}

// @gow1 0010f880 @gow2 001f9c48  the other way: the rotation vector of a unit quaternion, 2 acos(w) times its axis (zero
// under FLT_EPSILON; no callers in the game)
f32* quat_to_rotvec(f32* v, const f32* q) {
    const f32 a = libm::acosf(q[3]);
    const f32 angle = a + a;
    if (!(std::fabs(0.0f - angle) >= kEpsilon)) {
        v[0] = 0.0f;
        v[2] = 0.0f;
        v[1] = 0.0f;
        return v;
    }
    const f32 k = 1.0f / std::sqrt(1.0f - q[3] * q[3]);
    const f32 x = k * q[0], y = k * q[1], z = k * q[2];
    v[0] = angle * x;
    v[1] = angle * y;
    v[2] = angle * z;
    return v;
}

// @gow1 00100c8c @gow2 00191594  exp of the pure quaternion v: (sin|v| / |v| * v, cos|v|) (no scale when that would
// overflow)
f32* quat_exp(f32* q, const f32* v) {
    const f32 len = std::sqrt(len2_3(v[0], v[1], v[2]));
    const f32 s = sin_f(len);
    f32 k = 0.0f;
    if (!(std::fabs(len) < 1.0f) || !(std::fabs(s) >= std::fabs(len) * kFltMax)) k = s / len;
    q[3] = cos_f(len);
    q[0] = k * v[0];
    q[1] = k * v[1];
    q[2] = k * v[2];
    return q;
}

// @gow1 00100d6c @gow2 00191674  log of a unit quaternion: (angle / sin(angle) * xyz, 0)
f32* quat_log(f32* out, const f32* q) {
    f32 v[3];
    quat_log_vec(v, q);
    out[0] = v[0];
    out[1] = v[1];
    out[2] = v[2];
    out[3] = 0.0f;
    return out;
}

// @gow1 00100eac @gow2 001917b4  the rotation by angle radians about the (unit) axis; identity under FLT_EPSILON
f32* quat_from_axis_angle(f32 angle, f32* q, const f32* axis) {
    const f32 half = angle * 0.5f;
    if (std::fabs(0.0f - half) < kEpsilon) {
        q[2] = 0.0f;
        q[0] = 0.0f;
        q[1] = 0.0f;
        q[3] = 1.0f;
        return q;
    }
    const f32 s = sin_f(half);
    const f32 c = cos_f(half);
    q[3] = c;
    q[0] = s * axis[0];
    q[1] = s * axis[1];
    q[2] = s * axis[2];
    return q;
}

// @gow1 00100f98 @gow2 001918a0  the angle between two unit quaternions, 2 atan2(|a - b|, |a + b|)
f32 quat_angle(const f32* a, const f32* b) {
    const f32 plus = std::sqrt(len2_4(a[0] + b[0], a[1] + b[1], a[2] + b[2], a[3] + b[3]));
    const f32 minus = std::sqrt(len2_4(a[0] - b[0], a[1] - b[1], a[2] - b[2], a[3] - b[3]));
    const f32 r = libm::atan2f(minus, plus);
    return r + r;
}

// @gow1 00101028 @gow2 00191930  spherical interpolation with sin(x)/x factors (stable near 0), renormalised
f32* quat_slerp(f32 t, f32* out, const f32* a, const f32* b) {
    const f32 ang = quat_angle(a, b);
    const f32 u = 1.0f - t;
    const f32 ka = sinc(ang * u);
    const f32 inv = !(ang * ang < kEpsilon) ? 1.0f / (sin_f(ang) / ang) : 1.0f;
    const f32 kb = sinc(ang * t);
    f32 r[4];
    for (int i = 0; i < 4; ++i) r[i] = std::fmaf(u, (ka * a[i]) * inv, t * ((kb * b[i]) * inv));
    out[1] = r[1];
    out[0] = r[0];
    out[2] = r[2];
    out[3] = r[3];
    const f32 len = std::sqrt(len2_4(r[0], r[1], r[2], r[3]));
    if (len != 0.0f) {
        const f32 k = 1.0f / len;
        out[3] = r[3] * k;
        out[0] = r[0] * k;
        out[1] = r[1] * k;
        out[2] = r[2] * k;
    }
    return out;
}

// @gow1 001012cc @gow2 00191bd4  squad: slerp(2t(1-t), slerp(t, q0, q1), slerp(t, a, b))
f32* quat_squad(f32 t, f32* out, const f32* q0, const f32* a, const f32* b, const f32* q1) {
    f32 s0[4], s1[4];
    quat_slerp(t, s0, q0, q1);
    quat_slerp(t, s1, a, b);
    return quat_slerp((t + t) * (1.0f - t), out, s0, s1);
}

// @gow1 0010137c @gow2 00191c84  slerp the short way round (b negated when a.b < 0)
f32* quat_slerp_short(f32 t, f32* out, const f32* a, const f32* b) {
    f32 c[4] = {b[0], b[1], b[2], b[3]};
    const f32 d = std::fmaf(c[3], a[3], std::fmaf(c[2], a[2], std::fmaf(c[0], a[0], c[1] * a[1])));
    if (!(d >= 0.0f)) {
        const f32 w = -c[3];
        c[2] = -c[2];
        c[0] = -c[0];
        c[1] = -c[1];
        c[3] = w;
    }
    quat_slerp(t, out, a, c);
    return out;
}

// @gow1 00101438 @gow2 00191d40  the squad control point at q: q * exp(-(log(q^-1 next) + log(q^-1 prev)) / 4), renormalised
f32* quat_squad_tangent(f32* out, const f32* prev, const f32* q, const f32* next) {
    const f32 inv[4] = {-q[0], -q[1], -q[2], q[3]};
    f32 pn[4], pp[4], ln[3], lp[3];
    quat_mul(pn, inv, next);
    quat_mul(pp, inv, prev);
    quat_log_vec(ln, pn);
    quat_log_vec(lp, pp);
    const f32 k = std::bit_cast<f32>(0xbe800000u);   // -0.25
    const f32 v[4] = {(lp[0] + ln[0]) * k, (lp[1] + ln[1]) * k, (ln[2] + lp[2]) * k,
                      std::bit_cast<f32>(0x80000000u)};
    f32 e[4], r[4];
    quat_exp(e, v);
    quat_mul(r, q, e);
    out[1] = r[1];
    out[0] = r[0];
    out[2] = r[2];
    out[3] = r[3];
    const f32 len = std::sqrt(len2_4(r[0], r[1], r[2], r[3]));
    if (len != 0.0f) {
        const f32 s = 1.0f / len;
        out[3] = r[3] * s;
        out[0] = r[0] * s;
        out[1] = r[1] * s;
        out[2] = r[2] * s;
    }
    return out;
}

// @gow1 00101878 @gow2 00192180  squad between q1 and q2 with the control points from their neighbours q0 / q3
f32* quat_squad4(f32 t, f32* out, const f32* q0, const f32* q1, const f32* q2, const f32* q3) {
    f32 a[4], b[4], s0[4], s1[4];
    quat_squad_tangent(a, q0, q1, q2);
    quat_squad_tangent(b, q1, q2, q3);
    quat_slerp(t, s0, q1, q2);
    quat_slerp(t, s1, a, b);
    return quat_slerp((t + t) * (1.0f - t), out, s0, s1);
}

namespace {

// the angle difference wrapped into [-pi, pi] (the PS3 keeps pi in a guarded function-local static,
// 0x5626b8 guard / 0x5626c0 value)
f32 wrap_pi(f32 d) {
    static const f32 pi = std::bit_cast<f32>(0x40490fdbu);
    if (d > pi) return std::fmaf(pi, -2.0f, d);
    if (!(-pi <= d)) return d + (pi + pi);
    return d;
}

// v rotated by q: q * (v, 0) * conj(q), xyz only
void quat_rotate(f32* out, const f32* q, const f32* v) {
    const f32 pv[4] = {v[0], v[1], v[2], 0.0f};
    const f32 conj[4] = {-q[0], -q[1], -q[2], q[3]};
    f32 t[4], r[4];
    quat_mul(t, q, pv);
    quat_mul(r, t, conj);
    out[0] = r[0];
    out[1] = r[1];
    out[2] = r[2];
}

}  // namespace

// @gow1 00101970 @gow2 00192278  the rotation turning direction a towards direction b, as a turn about one axis then a
// tilt. When either has a part in the XY plane: the turn is about Z by atan2(b.x, b.y) - atan2(a.x, a.y)
// (only when both have one), the tilt by acos(b.z) - acos(a.z) about cross(v, Z), v = the turned unit XY
// part of a (or the unit XY part of whichever has one). Otherwise the same in the XZ plane about Y
// (atan2(x, z), acos(y), axis cross(v, Y)); identity when neither has an XZ part either. The angles are
// wrapped to [-pi, pi] and negated. Its only caller 0x2683d0 is never called.
f32* quat_turn_tilt(f32* out, const f32* a, const f32* b) {
    const f32 eps = 0.0001f;
    f32 pa[3] = {a[0], a[1], 0.0f};   // the XY parts
    f32 pb[3] = {b[0], b[1], 0.0f};
    f32 la = len2_3(pa[0], pa[1], pa[2]);
    f32 lb = len2_3(pb[0], pb[1], pb[2]);
    if (la > eps || lb > eps) {
        f32 turn[4] = {0.0f, 0.0f, 0.0f, 1.0f};
        f32 v[3];
        if (la > eps && lb > eps) {
            const f32 ka = 1.0f / sqrt_checked(la);
            pa[0] *= ka;
            pa[1] *= ka;
            pa[2] *= ka;
            const f32 kb = 1.0f / std::sqrt(len2_3(pb[0], pb[1], pb[2]));
            pb[2] *= kb;
            pb[0] *= kb;
            pb[1] *= kb;
            const f32 from = libm::atan2f(pa[0], pa[1]);
            const f32 n = -wrap_pi(libm::atan2f(pb[0], pb[1]) - from);
            const f32 rv[3] = {n * 0.0f, n * 0.0f, n};
            quat_from_rotvec(turn, rv);
            quat_rotate(v, turn, pa);
        } else {
            const f32* p = la > eps ? pa : pb;
            const f32 k = 1.0f / sqrt_checked(la > eps ? la : lb);
            v[0] = k * p[0];
            v[1] = k * p[1];
            v[2] = k * p[2];
        }
        const f32 from = libm::acosf(b[2]);
        const f32 s = -wrap_pi(from - libm::acosf(a[2]));
        const f32 z0 = v[2] * 0.0f;
        const f32 rv[3] = {(v[1] - z0) * s, (z0 - v[0]) * s, std::fmaf(v[0], 0.0f, -(v[1] * 0.0f)) * s};
        f32 tilt[4];
        quat_from_rotvec(tilt, rv);
        quat_mul(out, tilt, turn);
        return out;
    }

    f32 qa[3] = {a[0], 0.0f, a[2]};   // the XZ parts
    f32 qb[3] = {b[0], 0.0f, b[2]};
    la = len2_3(qa[0], qa[1], qa[2]);
    lb = len2_3(qb[0], qb[1], qb[2]);
    if (!(la > eps) && !(lb > eps)) {
        out[2] = 0.0f;
        out[3] = 1.0f;
        out[0] = 0.0f;
        out[1] = 0.0f;
        return out;
    }
    f32 turn[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    f32 v[3];
    if (la > eps && lb > eps) {
        const f32 ka = 1.0f / sqrt_checked(la);
        qa[2] *= ka;
        qa[0] *= ka;
        qa[1] *= ka;
        const f32 kb = 1.0f / std::sqrt(len2_3(qb[0], qb[1], qb[2]));
        qb[2] *= kb;
        qb[0] *= kb;
        qb[1] *= kb;
        const f32 from = libm::atan2f(qa[0], qa[2]);
        const f32 n = -wrap_pi(libm::atan2f(qb[0], qb[2]) - from);
        const f32 rv[3] = {n * 0.0f, n, n * 0.0f};
        quat_from_rotvec(turn, rv);
        quat_rotate(v, turn, qa);
    } else {
        const f32* p = la > eps ? qa : qb;
        const f32 k = 1.0f / sqrt_checked(la > eps ? la : lb);
        v[2] = k * p[2];
        v[0] = k * p[0];
        v[1] = k * p[1];
    }
    const f32 from = libm::acosf(b[1]);
    const f32 half = -wrap_pi(from - libm::acosf(a[1])) * 0.5f;
    f32 tilt[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    if (!(std::fabs(0.0f - half) < kEpsilon)) {
        const f32 y0 = v[1] * 0.0f;
        const f32 s = sin_f(half);
        const f32 c = cos_f(half);
        tilt[2] = (v[0] - y0) * s;
        tilt[0] = (y0 - v[2]) * s;
        tilt[1] = std::fmaf(v[2], 0.0f, -(v[0] * 0.0f)) * s;
        tilt[3] = c;
    }
    quat_mul(out, tilt, turn);
    return out;
}

// @gow1 00102488 @gow2 00192f04  the axis of the largest magnitude (0 x, 1 y, 2 z; literal PS3 tests: |x| >= |y| gives 2
// when |x| < |z|, else 0; otherwise 1 when |y| >= |z|, else 2)
s32 vec3_max_axis(const f32* v) {
    const f32 a = std::fabs(v[0]), b = std::fabs(v[1]), c = std::fabs(v[2]);
    if (!(a < b)) return a < c ? 2 : 0;
    return !(b < c) ? 1 : 2;
}

// @gow1 000ffc64 @gow2 001901cc  a 3x4 basis at eye looking at target: row 2 the unit eye -> target, row 0 up x forward,
// row 1 forward x row 0 (both renormalised), the translation eye. A forward under FLT_EPSILON becomes +y
// (or +z when up's largest axis is y); an up (nearly) along forward becomes +y / +z / +x by up's largest
// axis (x / y / z)
be<f32>* look_at(be<f32>* out, const be<f32>* eye, const be<f32>* target, const be<f32>* up_in) {
    f32 dy = f32(target[1]) - f32(eye[1]);
    f32 dx = f32(target[0]) - f32(eye[0]);
    f32 dz = f32(target[2]) - f32(eye[2]);
    f32 up[3] = {up_in[0], up_in[1], up_in[2]};
    const f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
    if (len < kEpsilon) {
        if (vec3_max_axis(up) == 1) {
            dx = 0.0f, dy = 0.0f, dz = 1.0f;
        } else {
            dx = 0.0f, dy = 1.0f, dz = 0.0f;
        }
    } else {
        const f32 inv = 1.0f / len;
        dz *= inv;
        dx *= inv;
        dy *= inv;
    }
    const f32 d = std::fabs(std::fmaf(dz, up[2], std::fmaf(dx, up[0], dy * up[1])));
    if (std::fabs(1.0f - d) < kEpsilon) {
        switch (vec3_max_axis(up)) {
        case 0: up[0] = 0.0f, up[1] = 1.0f, up[2] = 0.0f; break;
        case 1: up[0] = 0.0f, up[1] = 0.0f, up[2] = 1.0f; break;
        default: up[0] = 1.0f, up[1] = 0.0f, up[2] = 0.0f; break;
        }
    }
    const f32 ux = up[0], uy = up[1], uz = up[2];
    out[6] = dx;
    out[7] = dy;
    out[8] = dz;
    f32 ry = std::fmaf(dx, uz, -(dz * ux));
    f32 rx = std::fmaf(dz, uy, -(dy * uz));
    f32 rz = std::fmaf(dy, ux, -(dx * uy));
    f32 inv = 1.0f / std::sqrt(std::fmaf(rz, rz, std::fmaf(rx, rx, ry * ry)));
    rz *= inv;
    ry *= inv;
    rx *= inv;
    out[2] = rz;
    out[1] = ry;
    out[0] = rx;
    f32 by = std::fmaf(dz, rx, -(dx * rz));
    f32 bx = std::fmaf(dy, rz, -(dz * ry));
    f32 bz = std::fmaf(dx, ry, -(dy * rx));
    inv = 1.0f / std::sqrt(std::fmaf(bz, bz, std::fmaf(bx, bx, by * by)));
    bx *= inv;
    bz *= inv;
    by *= inv;
    out[3] = bx;
    out[5] = bz;
    out[4] = by;
    out[9] = eye[0];
    out[10] = eye[1];
    out[11] = eye[2];
    return out;
}

// @gow1 001024d0 @gow2 00192f4c  an axis index from the magnitudes (literal PS3 tests: |x| >= |y| gives 1 when |x| < |z|,
// else 2; otherwise 2 when |y| >= |z|, else 0)
s32 vec3_axis_pick(const f32* v) {
    const f32 a = std::fabs(v[0]), b = std::fabs(v[1]), c = std::fabs(v[2]);
    if (!(a < b)) return a < c ? 1 : 2;
    return !(b < c) ? 2 : 0;
}

// @gow1 0010251c @gow2 00192f98  (|x| >= |y|: |x| >= |z|; otherwise |y| < |z|) as 0/1
s32 vec3_axis_test(const f32* v) {
    const f32 a = std::fabs(v[0]), b = std::fabs(v[1]), c = std::fabs(v[2]);
    if (!(a < b)) return !(a < c) ? 1 : 0;
    return !(b < c) ? 0 : 1;
}

// @gow1 00102588 @gow2 00193004  normalises v in place, returns its length; under 0.0012 v is kept and 0 returned
f32 vec3_normalize(f32* v) {
    const f32 len = std::sqrt(len2_3(v[0], v[1], v[2]));
    if (len < kNormalizeMin) return 0.0f;
    const f32 k = 1.0f / len;
    v[2] = k * v[2];
    v[0] = k * v[0];
    v[1] = k * v[1];
    return len;
}

// @gow1 001026b0 @gow2 0019312c  the same with FLT_EPSILON as the limit
f32 vec3_normalize_eps(f32* v) {
    const f32 len = std::sqrt(len2_3(v[0], v[1], v[2]));
    if (len < kEpsilon) return 0.0f;
    const f32 k = 1.0f / len;
    v[2] = k * v[2];
    v[0] = k * v[0];
    v[1] = k * v[1];
    return len;
}

// @gow1 00102764 @gow2 001931e0  a vec3 into the stream (three big-endian floats)
void vec3_write(const be<f32>* v, core::Stream* s) {
    for (int i = 0; i < 3; ++i) {
        const be<f32> t = v[i];
        core::stream_write(s, &t, 4);
    }
}

// @gow1 0010f95c @gow2 001f9d24  |v| into out (0 when |v|^2 is under FLT_EPSILON)
f32* vec3_length_to(f32* out, const f32* v) {
    const f32 l2 = len2_3(v[0], v[1], v[2]);
    if (std::fabs(0.0f - l2) < kEpsilon) {
        *out = 0.0f;
        return out;
    }
    *out = sqrt_checked(l2);
    return out;
}

// ---- Mat34 / 3x3 helpers (0xff190..0xff810, 0xfff2c; no callers in the game except mat34_write). Matrices
// are big-endian rows of 3 floats; a Mat34's translation is at +0x24. The fused multiply-adds are the PS3's.

namespace {
f32 fms(f32 a, f32 c, f32 b) { return std::fmaf(a, c, -b); }       // fmsubs: a*c - b
f32 fnms(f32 a, f32 c, f32 b) { return -std::fmaf(a, c, -b); }     // fnmsubs: -(a*c - b)
}  // namespace

// @gow1 000ff190 @gow2 0018f6f8  the inverse of a Mat34 (cofactors over the determinant; no singular check)
be<f32>* mat34_inverse(be<f32>* out, const be<f32>* m) {
    const f32 m0 = m[0], m1 = m[1], m2 = m[2], m3 = m[3], m4 = m[4], m5 = m[5];
    const f32 m6 = m[6], m7 = m[7], m8 = m[8], m9 = m[9], m10 = m[10], m11 = m[11];
    const f32 p56 = m5 * m6, p83 = m8 * m3, p57 = m5 * m7, p46 = m4 * m6, p32 = m3 * m2;
    const f32 p42 = m4 * m2, p51 = m5 * m1, p13 = m1 * m3, p04 = m0 * m4;
    const f32 c0 = fms(m4, m8, p57);                       // m4 m8 - m5 m7
    const f32 c6 = fms(m7, m3, p46);                       // m7 m3 - m4 m6
    const f32 c5 = fms(m0, m5, p32);                       // m0 m5 - m3 m2
    const f32 t31 = fms(m6, m11, m8 * m9);
    const f32 t29 = fms(m0, m11, m2 * m9);
    const f32 t26 = fms(m8, m10, m7 * m11);
    const f32 t30 = fms(m2, m10, m1 * m11);
    const f32 t25 = fms(m1, m9, m0 * m10);
    f32 det = m1 * (p56 - p83);
    det = std::fmaf(m0, c0, det);
    det = std::fmaf(m2, c6, det);
    const f32 t24 = std::fmaf(m9, p42 - p51, m10 * c5);
    const f32 t3 = std::fmaf(m3, t26, m4 * t31);
    const f32 t9 = fms(m7, m9, m6 * m10);
    const f32 t30b = std::fmaf(m6, t30, m7 * t29);
    const f32 c1 = fnms(m8, m1, m7 * m2);                  // -(m8 m1 - m7 m2)
    const f32 c4 = fms(m0, m8, m6 * m2);
    const f32 c9 = std::fmaf(m5, t9, t3);
    const f32 c10 = std::fmaf(m8, t25, t30b);
    const f32 c11 = std::fmaf(m11, p13 - p04, t24);
    const f32 c7 = fnms(m0, m7, m1 * m6);                  // -(m0 m7 - m1 m6)
    const f32 inv = 1.0f / det;
    out[0] = c0 * inv;
    out[2] = inv * (p51 - p42);
    out[3] = inv * -(p83 - p56);
    out[1] = inv * c1;
    out[4] = inv * c4;
    out[5] = inv * -c5;
    out[6] = c6 * inv;
    out[9] = inv * c9;
    out[7] = inv * c7;
    out[8] = inv * (p04 - p13);
    out[10] = inv * c10;
    out[11] = inv * c11;
    return out;
}

// @gow1 000ff374 @gow2 0018f8dc @gow1 000ff3c0 @gow2 0018f928  a 3x3 copied (two copies of the code, loads in another order)
void mat3_copy(be<f32>* out, const be<f32>* m) {
    be<u32> t[9];
    std::memcpy(t, m, sizeof(t));
    std::memcpy(out, t, sizeof(t));
}

// @gow1 000ff40c @gow2 0018f974  the 3x3 of a matrix with rows of 4 floats
void mat3_from_rows4(be<f32>* out, const be<f32>* m) {
    const be<u32>* s = reinterpret_cast<const be<u32>*>(m);
    be<u32>* d = reinterpret_cast<be<u32>*>(out);
    d[0] = s[0];
    d[1] = s[1];
    d[2] = s[2];
    d[3] = s[4];
    d[4] = s[5];
    d[5] = s[6];
    d[6] = s[8];
    d[7] = s[9];
    d[8] = s[10];
}

// @gow1 000ff458 @gow2 0018f9c0  two Mat34s byte for byte equal
bool mat34_equal(const be<f32>* a, const be<f32>* b) { return std::memcmp(a, b, 0x30) == 0; }

// @gow1 000ff498 @gow2 0018fa00  row 0 normalised, row 1 = row 2 x row 0 normalised (the old row 1 is not read), row 2 =
// row 0 x row 1 (no zero checks)
void mat3_orthonormalize(be<f32>* m) {
    f32 ay = m[1], ax = m[0], az = m[2];
    const f32 c0 = m[6], c2 = m[8], c1 = m[7];
    f32 l = std::fmaf(az, az, std::fmaf(ax, ax, ay * ay));
    f32 inv = 1.0f / std::sqrt(l);
    az *= inv;
    ay *= inv;
    ax *= inv;
    m[2] = az;
    m[1] = ay;
    m[0] = ax;
    f32 by = fms(ax, c2, az * c0);
    f32 bx = fms(az, c1, ay * c2);
    f32 bz = fms(ay, c0, ax * c1);
    l = std::fmaf(bz, bz, std::fmaf(bx, bx, by * by));
    inv = 1.0f / std::sqrt(l);
    bz *= inv;
    by *= inv;
    bx *= inv;
    m[5] = bz;
    m[4] = by;
    m[3] = bx;
    m[7] = fms(az, bx, ax * bz);
    m[6] = fms(ay, bz, az * by);
    m[8] = fms(ax, by, ay * bx);
}

// @gow1 000ff54c @gow2 0018fab4  a Mat34 copied, its rotation orthonormalised
be<f32>* mat34_copy_orthonormal(be<f32>* out, const be<f32>* m) {
    std::memmove(out, m, 0x30);   // @lib gow1 0031c5ec memmove
    mat3_orthonormalize(out);
    return out;
}

// @gow1 000ff5f8 @gow2 0018fb60  out = b a (row r of out: row r of b through a); translation zero
be<f32>* mat3_mul(be<f32>* out, const be<f32>* a, const be<f32>* b) {
    const be<u32> zero = 0u;
    for (u32 k = 9; k < 12; ++k) reinterpret_cast<be<u32>*>(out)[k] = zero;
    f32 o[9];
    for (u32 r = 0; r < 3; ++r)
        for (u32 c = 0; c < 3; ++c)
            o[r * 3 + c] = std::fmaf(f32(a[6 + c]), f32(b[r * 3 + 2]),
                                     std::fmaf(f32(a[c]), f32(b[r * 3]), f32(a[3 + c]) * f32(b[r * 3 + 1])));
    for (u32 i = 0; i < 9; ++i) out[i] = o[i];
    return out;
}

// @gow1 000ff6f4 @gow2 0018fc5c  a Mat34 from a 3x3 transposed, translation zero
be<f32>* mat34_from_mat3_transposed(be<f32>* out, const be<f32>* m) {
    const be<u32>* s = reinterpret_cast<const be<u32>*>(m);
    be<u32> t[9];
    for (u32 r = 0; r < 3; ++r)
        for (u32 c = 0; c < 3; ++c) t[r * 3 + c] = s[c * 3 + r];
    be<u32>* d = reinterpret_cast<be<u32>*>(out);
    for (u32 i = 0; i < 9; ++i) d[i] = t[i];
    d[11] = 0u;
    d[9] = 0u;
    d[10] = 0u;
    return out;
}

// @gow1 000ff758 @gow2 0018fcc0  the inverse of a rigid Mat34: the rotation transposed, the translation -(R t)
be<f32>* mat34_rigid_inverse(be<f32>* out, const be<f32>* m) {
    const f32 m0 = m[0], m1 = m[1], m2 = m[2], m3 = m[3], m4 = m[4], m5 = m[5];
    const f32 m6 = m[6], m7 = m[7], m8 = m[8], m9 = m[9], m10 = m[10], m11 = m[11];
    const f32 tx = -std::fmaf(m11, m2, std::fmaf(m9, m0, m10 * m1));
    const f32 tz = -std::fmaf(m11, m8, std::fmaf(m9, m6, m10 * m7));
    const f32 ty = -std::fmaf(m11, m5, std::fmaf(m9, m3, m10 * m4));
    out[11] = tz;
    out[0] = m0;
    out[1] = m3;
    out[2] = m6;
    out[3] = m1;
    out[4] = m4;
    out[5] = m7;
    out[6] = m2;
    out[7] = m5;
    out[8] = m8;
    out[9] = tx;
    out[10] = ty;
    return out;
}

// @gow1 000fff2c @gow2 00190494  a Mat34 into the stream (twelve big-endian floats)
void mat34_write(const be<f32>* m, core::Stream* s) {
    for (int i = 0; i < 12; ++i) {
        const be<f32> t = m[i];
        core::stream_write(s, &t, 4);
    }
}

// @gow1 000ff810 @gow2 0018fd78  the 3x4 rotation turning direction `from` into direction `to` (both normalised first; the
// translation 0). Either under FLT_EPSILON: the identity (0x562688). Not (nearly) parallel: built from
// v = from x to and h = 1 / (1 + from.to); else from the two reflections through p - from and p - to, p the
// unit axis vec3_axis_pick chooses from |from|. Rows of 3: out[i*3+j] (the transpose of the column form).
be<f32>* mat34_rotate_from_to(be<f32>* out, const be<f32>* from_in, const be<f32>* to_in) {
    f32 a[3] = {from_in[0], from_in[1], from_in[2]};
    f32 b[3] = {to_in[0], to_in[1], to_in[2]};
    if (!(vec3_normalize_eps(a) > 0.0f) || !(vec3_normalize_eps(b) > 0.0f)) {
        std::memcpy(out, g_00562688, 0x30);
        return out;
    }
    const f32 e = std::fmaf(a[2], b[2], std::fmaf(a[0], b[0], a[1] * b[1]));
    if (!(std::fabs(e) >= 0.99999988f)) {   // (bge: a NaN takes this branch)
        const f32 vx = std::fmaf(a[1], b[2], -(b[1] * a[2]));
        const f32 vy = std::fmaf(b[0], a[2], -(a[0] * b[2]));
        const f32 vz = std::fmaf(a[0], b[1], -(b[0] * a[1]));
        const f32 h = 1.0f / (e + 1.0f);
        const f32 hvx = vx * h, hvy = h * vy, hvz = h * vz;
        const f32 hvxz = hvx * vz, hvxy = hvx * vy, hvyz = hvz * vy;
        out[11] = 0.0f, out[9] = 0.0f, out[10] = 0.0f;
        out[0] = std::fmaf(vx, hvx, e);
        out[4] = std::fmaf(vy, hvy, e);
        out[8] = std::fmaf(vz, hvz, e);
        out[6] = vy + hvxz;
        out[3] = hvxy - vz;
        out[2] = hvxz - vy;
        out[7] = hvyz - vx;
        out[1] = vz + hvxy;
        out[5] = vx + hvyz;
        return out;
    }
    f32 ab[3] = {std::fabs(a[0]), std::fabs(a[1]), std::fabs(a[2])};
    f32 p[3] = {0.0f, 0.0f, 0.0f};
    p[vec3_axis_pick(ab)] = 1.0f;
    const f32 u[3] = {p[0] - a[0], p[1] - a[1], p[2] - a[2]};
    const f32 v[3] = {p[0] - b[0], p[1] - b[1], p[2] - b[2]};
    const f32 uu = std::fmaf(u[2], u[2], std::fmaf(u[0], u[0], u[1] * u[1]));
    const f32 vv = std::fmaf(v[2], v[2], std::fmaf(v[0], v[0], v[1] * v[1]));
    const f32 uv = std::fmaf(u[2], v[2], std::fmaf(u[0], v[0], u[1] * v[1]));
    const f32 c1 = 2.0f / uu;
    const f32 c2 = 2.0f / vv;
    const f32 c3 = (c1 * c2) * uv;
    for (s32 i = 0; i < 3; i++) {
        for (s32 j = 0; j < 3; j++) {
            f32 m;
            if (i == j)
                m = (1.0f - u[i] * (u[i] * c1)) - v[i] * (v[i] * c2);
            else
                m = std::fmaf(u[i], -c1 * u[j], -(v[i] * (c2 * v[j])));
            out[i * 3 + j] = std::fmaf(u[i], c3 * v[j], m);
        }
    }
    out[11] = 0.0f, out[9] = 0.0f, out[10] = 0.0f;
    return out;
}

}  // namespace gowc::component
