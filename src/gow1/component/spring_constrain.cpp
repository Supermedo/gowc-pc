// SuperMedo God of War Collection PC - decompiled GOW1: critically-damped spring step + clamp
// helpers used by component motion evaluators (0x2ef45c / 0x2ef7e8).
#include "gowc/types.h"

#include <cmath>

namespace gowc::component {

// @gow1 002ef45c @gow2 00202e7c
// Integrate a 3D critically-damped spring toward target (p1,v1) with stiffness-ish params
// (a,b,max_speed,dt). Updates (*p0,*v0) in place when the step exceeds the speed cone.
void spring_constrain3(f32 a, f32 b, f32 max_speed, f32 dt, f32* p0, f32* v0, f32* p1, f32* v1) {
    // TOC: 9.0 and 36.0 scale the (a*b) / (a*a) terms of the analytic step.
    f64 k9 = f64(f32(a * b) * 9.0f);
    f64 k36 = f64(f32(a * a) * 36.0f);
    f32 dp0 = f32(f64(p1[1]) - f64(p0[1]));
    f32 dp1 = f32(f64(p1[0]) - f64(p0[0]));
    f32 dp2 = f32(f64(p1[2]) - f64(p0[2]));
    f32 max2 = (max_speed * dt) * (max_speed * dt);
    f64 k36dt = f64(f32(dt) * f32(k36));
    f64 inv = 1.0 / f64(f32(f64(dt) * k36dt + f64(f32(f64(dt) * k9 + 1.0))));
    f32 s = f32(inv * f64(f32(k9 + k36dt)));
    f32 c = f32(k36 * inv);

    f32 nv1 = f32(f64(dt) * f64(c * dp0 + s * f32(f64(v1[1]) - f64(v0[1]))) + f64(v0[1]));
    f32 nv0 = f32(f64(dt) * f64(c * dp1 + s * f32(f64(v1[0]) - f64(v0[0]))) + f64(v0[0]));
    f32 nv2 = f32(f64(dt) * f64(c * dp2 + s * f32(f64(v1[2]) - f64(v0[2]))) + f64(v0[2]));

    f32 np1 = f32(f64(dt) * f64(nv1) + f64(p0[1]));
    f32 np0 = f32(f64(dt) * f64(nv0) + f64(p0[0]));
    f32 np2 = f32(f64(dt) * f64(nv2) + f64(p0[2]));

    f32 dx = f32(f64(np1) - f64(p0[1]));
    f32 dy = f32(f64(np0) - f64(p0[0]));
    f32 dz = f32(f64(np2) - f64(p0[2]));

    if (max2 < dz * dz + dy * dy + dx * dx) {
        p0[0] = np0;
        p0[2] = np2;
        p0[1] = np1;
        v0[0] = nv0;
        v0[2] = nv2;
        v0[1] = nv1;
        return;
    }

    f32 bx = f32(f64(p0[1]) - f64(p1[1]));
    f32 by = f32(f64(p0[0]) - f64(p1[0]));
    f32 bz = f32(f64(p0[2]) - f64(p1[2]));
    if (bz * bz + by * by + bx * bx <= max2) {
        p0[0] = p1[0];
        p0[2] = p1[2];
        p0[1] = p1[1];
        v0[0] = v1[0];
        v0[2] = v1[2];
        v0[1] = v1[1];
        return;
    }

    // Aim velocity at the target offset, clamp to max_speed, step position.
    v0[1] = dp0;
    v0[0] = dp1;
    v0[2] = dp2;
    f32 len2 = v0[2] * v0[2] + v0[0] * v0[0] + v0[1] * v0[1];
    if (len2 < max_speed * max_speed && len2 != 0.0f) {
        f32 s2 = f32(f64(max_speed) / std::sqrt(f64(len2)));
        v0[2] *= s2;
        v0[0] *= s2;
        v0[1] *= s2;
    }
    p0[2] = f32(f64(dt) * f64(v0[2]) + f64(p0[2]));
    p0[0] = f32(f64(dt) * f64(v0[0]) + f64(p0[0]));
    p0[1] = f32(f64(dt) * f64(v0[1]) + f64(p0[1]));
}

// @gow1 002ef7e8 @gow2 00203208
// 1D critically-damped spring step (same formula as 0x2ef45c, scalar).
void spring_constrain1(f32 target, f32 target_v, f32 a, f32 b, f32 max_speed, f32 dt, f32* p,
                       f32* v) {
    f64 k9 = f64(f32(a * b) * 9.0f);
    f64 k36 = f64(f32(a * a) * 36.0f);
    f64 k36dt = f64(f32(dt) * f32(k36));
    f64 inv = 1.0 / f64(f32(f64(dt) * k36dt + f64(f32(f64(dt) * k9 + 1.0))));
    f32 s = f32(inv * f64(f32(k9 + k36dt)));
    f32 c = f32(k36 * inv);
    f32 max2 = (max_speed * dt) * (max_speed * dt);

    f32 dp = f32(target - f64(*p));
    f32 nv = f32(f64(dt) * f64(c * dp + s * f32(target_v - f64(*v))) + f64(*v));
    f32 np = f32(f64(dt) * f64(nv) + f64(*p));

    f32 d = f32(f64(np) - f64(*p));
    if (d * d <= max2) {
        if ((f32(*p) - target) * (f32(*p) - target) <= max2) {
            *p = target;
            *v = target_v;
            return;
        }
        f32 len2 = dp * dp;
        if (len2 < max_speed * max_speed && len2 != 0.0f)
            dp = f32(f64(max_speed) / std::sqrt(f64(len2))) * dp;
        *p = f32(f64(dt) * f64(dp) + f64(*p));
        *v = dp;
        return;
    }
    *p = np;
    *v = nv;
}

// ---------------------------------------------------------------------------------------------- acceleration-limited move
//
// 0x43b0b0 moves a point toward a moving target as a cubic Bezier curve over a duration T: the control points are
// p0 = pos, p1 = pos + vel*T/3, p2 = target - target_vel*T/3, p3 = target, so the curve leaves with the current
// velocity and arrives with the target's. T starts as one frame (dt); when the curve's acceleration at either end
// is over the limit, T is made longer (from the roots of a quartic, else by doubling and a bisection), and the
// point is put where the curve is after dt.
//
// The PS3 code works in single precision with fused multiply-adds (fmadds / fmsubs); madd / msub below keep the
// one-product-plus-addend form (the product of two floats is exact in a double).

// 16-byte aligned vector the move works on (w is zeroed and ignored)
struct alignas(16) SpringVec {
    be<f32> x, y, z, w;
};
GOWC_SIZE(SpringVec, 0x10);

}  // namespace gowc::component

namespace gowc::ps3std {
f64 atan2_d(f64 y, f64 x);          // sdk/ps3std/math_atan.cpp
f64 pow_d(f64 base, f64 exp);       // sdk/ps3std/math_lib.cpp
f64 sin_quadrant(f64 x, u32 qoff);  // Dinkumware _Sin: qoff 0 = sin, 1 = cos
}  // namespace gowc::ps3std

namespace gowc::component {

namespace {

f32 madd(f32 a, f32 b, f32 c) { return f32(f64(a) * f64(b) + f64(c)); }
f32 msub(f32 a, f32 b, f32 c) { return f32(f64(a) * f64(b) - f64(c)); }

// std::complex<double> as the solver uses it (inlined Dinkumware code)
struct Complex {
    f64 re, im;
};

// sqrt of a real as a complex number: a negative value gives a pure imaginary root
Complex complex_sqrt_real(f64 x) {
    if (x >= 0.0) return {std::sqrt(x), 0.0};
    return {0.0, std::sqrt(-x)};
}

// std::pow(complex, double) = polar(pow(abs(z), e), arg(z) * e)
Complex complex_pow(Complex z, f64 e) {
    f64 angle = ps3std::atan2_d(z.im, z.re) * e;
    f64 mag = ps3std::pow_d(std::sqrt(z.re * z.re + z.im * z.im), e);
    return {mag * ps3std::sin_quadrant(angle, 1), mag * ps3std::sin_quadrant(angle, 0)};
}

// the double constants of the solver (TOC 0x503a40 / 0x503a48 / 0x503a60)
constexpr f64 k_third = 1.0 / 3.0;
constexpr f64 k_half_sqrt3 = 0.86602540378443860;   // 0x3febb67ae8584caa
constexpr f64 k_minus_5_6 = -5.0 / 6.0;

}  // namespace

// The four complex roots of the depressed quartic a x^4 + b x^2 + c x + d. d == 0: x = 0 and Cardano on the cubic
// a x^3 + b x + c; c == 0: the biquadratic (x^2 from the quadratic formula); else Ferrari. The PS3 code keeps the
// cubic term's zero coefficient in the arithmetic (B*0.0 and 0.0/3a); those operations are kept here.
// @gow1 0043a860 @gow2 00404040
void solve_depressed_quartic(f64 a, f64 b, f64 c, f64 d, Complex* r0, Complex* r1, Complex* r2, Complex* r3) {
    if (d == 0.0) {
        *r3 = {0.0, 0.0};
        // the cubic a x^3 + 0 x^2 + b x + c
        f64 q = (b * (a * 3.0)) / (a * (a * 9.0));
        f64 r = (b * ((a * 9.0) * 0.0) + c * (a * (a * -27.0))) / (a * (a * (a * 54.0)));
        Complex s = complex_sqrt_real(q * (q * q) + r * r);
        Complex big = complex_pow({s.re + r, s.im}, k_third);
        Complex small = complex_pow({r - s.re, -s.im}, k_third);
        f64 shift = 0.0 / (a * 3.0);
        f64 sum_re = big.re + small.re;
        f64 sum_im = big.im + small.im;
        f64 dif_re = (big.re - small.re) * k_half_sqrt3;
        f64 dif_im = (big.im - small.im) * k_half_sqrt3;
        r0->im = sum_im;
        r0->re = sum_re - shift;
        f64 mid_re = sum_re * -0.5 - shift;
        f64 mid_im = sum_im * -0.5;
        // i * dif
        f64 rot_im = dif_im * 0.0 + dif_re;
        f64 rot_re = dif_re * 0.0 - dif_im;
        *r1 = {mid_re + rot_re, mid_im + rot_im};
        *r2 = {mid_re - rot_re, mid_im - rot_im};
        return;
    }

    if (c == 0.0) {
        // a y^2 + b y + d with y = x^2
        Complex s = complex_sqrt_real(b * b + d * (a * -4.0));
        f64 inv = 1.0 / (a + a);
        f64 s_re = s.re * inv;
        f64 s_im = s.im * inv;
        f64 p = b / (a * -2.0);
        *r0 = complex_pow({s_re + p, s_im}, 0.5);
        *r1 = {-r0->re, -r0->im};
        *r2 = complex_pow({p - s_re, -s_im}, 0.5);
        *r3 = {-r2->re, -r2->im};
        return;
    }

    // Ferrari on x^4 + bn x^2 + cn x + dn
    f64 dn = d / a;
    f64 cn = c / a;
    f64 bn = b / a;
    f64 p = (bn * -bn) / 12.0 - dn;
    f64 q = (cn * cn) * -0.125 + ((bn * (bn * bn)) / -108.0 + (bn * dn) / 3.0);
    Complex s = complex_sqrt_real((q * q) * 0.25 + (p * (p * p)) / 27.0);
    Complex u = complex_pow({q * 0.5 + s.re, s.im}, k_third);
    f64 y_re = bn * k_minus_5_6;
    f64 y_im2;   // 2 * y.im
    if (u.re == 0.0 && u.im == 0.0) {
        y_im2 = 0.0;
    } else {
        // y = -5/6 bn + (p / (3u) - u)
        f64 u3_re = u.re * 3.0;
        f64 u3_im = u.im * 3.0;
        f64 inv = 1.0 / (u3_re * u3_re + u3_im * u3_im);
        f64 inv_re = u3_re * inv;
        f64 inv_im = inv * -u3_im;
        f64 t_im = p * inv_im + inv_re * 0.0;
        f64 t_re = p * inv_re - inv_im * 0.0;
        f64 im = (t_im - u.im) + 0.0;
        y_re = y_re + (t_re - u.re);
        y_im2 = im + im;
    }
    f64 y_re2 = y_re + y_re;
    Complex w = complex_pow({bn + y_re2, y_im2}, 0.5);
    f64 v_re = bn * 3.0 + y_re2;
    f64 c2 = cn + cn;
    // t = 2cn / w
    f64 winv = 1.0 / (w.re * w.re + w.im * w.im);
    f64 winv_re = w.re * winv;
    f64 winv_im = winv * -w.im;
    f64 t_im = c2 * winv_im + winv_re * 0.0;
    f64 t_re = c2 * winv_re - winv_im * 0.0;
    Complex s1 = complex_pow({-(v_re + t_re), -(t_im + y_im2)}, 0.5);
    Complex s2 = complex_pow({-(v_re - t_re), -(y_im2 - t_im)}, 0.5);
    *r0 = {(w.re + s1.re) * 0.5, (w.im + s1.im) * 0.5};
    *r1 = {(s2.re + -w.re) * 0.5, (-w.im + s2.im) * 0.5};
    *r2 = {(w.re - s1.re) * 0.5, (w.im - s1.im) * 0.5};
    *r3 = {(-w.re - s2.re) * 0.5, (-w.im - s2.im) * 0.5};
}

namespace {

struct Vec3f {
    f32 x, y, z;
};

// The Bezier control points of the move for one duration.
struct MoveCurve {
    Vec3f p0, v0, p3, v3;   // from, its velocity, to, its velocity
    Vec3f p1, p2;

    void set_duration(f32 t) {
        f32 h = t / 3.0f;
        p1 = {madd(h, v0.x, p0.x), madd(h, v0.y, p0.y), madd(h, v0.z, p0.z)};
        p2 = {p3.x - h * v3.x, p3.y - h * v3.y, p3.z - h * v3.z};
    }
};

// |B''| / T^2 at both ends of the curve (t2 = T*T); B'' = 6A + 6uD with 6A = 6p0 - 12p1 + 6p2 and
// D = p3 - p0 + 3(p1 - p2). The first checks fuse 6p2 into p0*6, the search fuses 6p0 into p2*6; the fused add
// rounds once, so the two forms are kept apart.
void end_accels(const MoveCurve& m, f32 t2, bool p2_fused, f32* at_start, f32* at_end) {
    auto axis = [&](f32 p0, f32 p1, f32 p2, f32 p3, f32* a0, f32* a1) {
        f32 a = p2_fused ? madd(p2, 6.0f, p0 * 6.0f) : madd(p0, 6.0f, p2 * 6.0f);
        a = a - p1 * 12.0f;
        f32 dd = (msub(p1, 3.0f, p2 * 3.0f) - p0) + p3;
        *a0 = madd(dd, 0.0f, a);
        *a1 = madd(dd, 6.0f, a);
    };
    f32 x0, x1, y0, y1, z0, z1;
    axis(m.p0.x, m.p1.x, m.p2.x, m.p3.x, &x0, &x1);
    axis(m.p0.y, m.p1.y, m.p2.y, m.p3.y, &y0, &y1);
    axis(m.p0.z, m.p1.z, m.p2.z, m.p3.z, &z0, &z1);
    *at_start = std::sqrt(madd(z0, z0, madd(x0, x0, y0 * y0))) / t2;
    *at_end = std::sqrt(madd(z1, z1, madd(x1, x1, y1 * y1))) / t2;
}

// the larger end acceleration over duration t (a NaN start value gives the end value, as the PS3 compare)
f32 max_end_accel(const MoveCurve& m, f32 t) {
    f32 a0, a1;
    end_accels(m, t * t, true, &a0, &a1);
    return a0 > a1 ? a0 : a1;
}

// Smallest positive real root of the quartic, or false (*best = -1). A root counts as real when |im| <= 1e-6 or
// |re / im| >= 1e6; 99999 is the "none" start value (a root of exactly 99999 also reads as none).
bool smallest_positive_root(f64 a, f64 b, f64 c, f64 d, f64* best) {
    Complex roots[4];
    solve_depressed_quartic(a, b, c, d, &roots[0], &roots[1], &roots[2], &roots[3]);
    f64 real[4];
    int n = 0;
    for (const Complex& r : roots) {
        if (std::fabs(r.im) <= 1e-6 || std::fabs(r.re / r.im) >= f64(1000000.0f)) real[n++] = r.re;
    }
    if (n > 0) {
        f64 low = f64(99999.0f);
        for (int i = 0; i < n; ++i) {
            if (real[i] > 0.0 && low > real[i]) low = real[i];
        }
        if (low != f64(99999.0f)) {
            *best = low;
            return true;
        }
    }
    *best = f64(-1.0f);
    return false;
}

}  // namespace

// Move *pos_io / *vel_io toward target_pos / target_vel for one step of dt with the end accelerations of the
// path limited to max_accel (w is not read or written).
// @gow1 0043b0b0 @gow2 00404890
void spring_move_step(SpringVec* pos_io, SpringVec* vel_io, const SpringVec* target_pos, const SpringVec* target_vel,
                      f32 max_accel, f32 dt) {
    MoveCurve m;
    m.p0 = {f32(pos_io->x), f32(pos_io->y), f32(pos_io->z)};
    m.v0 = {f32(vel_io->x), f32(vel_io->y), f32(vel_io->z)};
    m.p3 = {f32(target_pos->x), f32(target_pos->y), f32(target_pos->z)};
    m.v3 = {f32(target_vel->x), f32(target_vel->y), f32(target_vel->z)};
    const f32 dt2 = dt * dt;

    f32 duration = dt;
    m.set_duration(dt);
    f32 a0, a1;
    end_accels(m, dt2, false, &a0, &a1);
    if (a0 >= max_accel || a1 >= max_accel) {
        // the durations T where an end acceleration equals the limit: |6(p3 - p0) - 2T(2v0 + v3)| = L T^2 at the
        // start, the same with (v0 + 2v3) at the end; squared and divided by 36: a T^4 + b T^2 + c T + d = 0
        Vec3f dp = {m.p3.x - m.p0.x, m.p3.y - m.p0.y, m.p3.z - m.p0.z};
        Vec3f w_start = {(m.v0.x + m.v0.x) + m.v3.x, (m.v0.y + m.v0.y) + m.v3.y, (m.v0.z + m.v0.z) + m.v3.z};
        Vec3f w_end = {m.v0.x + (m.v3.x + m.v3.x), m.v0.y + (m.v3.y + m.v3.y), m.v0.z + (m.v3.z + m.v3.z)};
        f64 qa = f64(max_accel * max_accel) / 36.0;
        f64 qd = f64(-madd(dp.z, dp.z, madd(dp.x, dp.x, dp.y * dp.y)));
        auto quartic_root = [&](const Vec3f& w, f64* best) {
            f32 ww = madd(w.z, w.z, madd(w.x, w.x, w.y * w.y));
            f32 dw = madd(dp.z, w.z, madd(dp.x, w.x, dp.y * w.y));
            return smallest_positive_root(qa, f64(ww) * (-1.0 / 9.0), f64(dw) * (2.0 / 3.0), qd, best);
        };
        f64 best_start, best_end;
        bool found_start = quartic_root(w_start, &best_start);
        bool found_end = quartic_root(w_end, &best_end);
        if (found_start || found_end) {
            duration = f32(best_start > best_end ? best_start : best_end);
            m.set_duration(duration);
        } else {
            // no usable root: the first check again (same result), then double T until both ends are under the
            // limit and bisect between the last two for the T whose larger end acceleration is nearest the limit
            m.set_duration(dt);
            end_accels(m, dt2, false, &a0, &a1);
            if (a0 >= max_accel || !(a1 < max_accel)) {   // (this compare's NaN case differs from the first one)
                f32 shorter = dt;
                for (;;) {
                    f32 longer = shorter + shorter;
                    m.set_duration(longer);
                    end_accels(m, longer * longer, true, &a0, &a1);
                    if (!(a0 >= max_accel) && a1 < max_accel) break;
                    shorter = longer;
                }
                f32 center = shorter * 1.5f;
                m.set_duration(center);
                f32 err = max_end_accel(m, center) - max_accel;
                const f32 center_err = err * err;   // (the PS3 code never updates it while the search moves)
                f32 step = shorter * 0.5f;
                for (int i = 16;;) {
                    f32 up = step + center;
                    f32 down = center - step;
                    m.set_duration(up);
                    f32 e_up = max_end_accel(m, up) - max_accel;
                    e_up = e_up * e_up;
                    m.set_duration(down);
                    f32 e_down = max_end_accel(m, down) - max_accel;
                    e_down = e_down * e_down;
                    f32 next;
                    if (!(center_err <= e_up) && !(e_up >= e_down)) {
                        next = up;
                    } else if (center_err > e_down) {
                        next = down;
                    } else {
                        next = center;
                    }
                    duration = next;
                    if (--i == 0) break;
                    center = next;
                    step = step * 0.5f;
                }
            }
            m.set_duration(duration);
        }
    }

    f32 u = dt / duration;
    if (u >= 0.99999f) {
        pos_io->x = f32(target_pos->x);
        pos_io->y = f32(target_pos->y);
        pos_io->z = f32(target_pos->z);
        vel_io->x = f32(target_vel->x);
        vel_io->y = f32(target_vel->y);
        vel_io->z = f32(target_vel->z);
        return;
    }

    // the curve and its derivative (divided by T) at u
    f32 s = 1.0f - u;
    f32 inv_t = 1.0f / duration;
    f32 w1 = (u * (s * s)) * 3.0f;   // 3us^2
    f32 w2 = (s * (u * u)) * 3.0f;   // 3su^2
    f32 s3 = s * (s * s);
    f32 u3 = u * (u * u);
    f32 d0 = s * (s * 3.0f);
    f32 d1 = u * (s * 6.0f);
    f32 d2 = u * (u * 3.0f);
    auto pos_at = [&](f32 p0, f32 p1, f32 p2, f32 p3) { return madd(u3, p3, madd(p2, w2, madd(s3, p0, w1 * p1))); };
    auto vel_at = [&](f32 p0, f32 p1, f32 p2, f32 p3) {
        return madd(p3 - p2, d2, madd(p1 - p0, d0, (p2 - p1) * d1)) * inv_t;
    };
    pos_io->x = pos_at(m.p0.x, m.p1.x, m.p2.x, m.p3.x);
    pos_io->z = pos_at(m.p0.z, m.p1.z, m.p2.z, m.p3.z);
    pos_io->y = pos_at(m.p0.y, m.p1.y, m.p2.y, m.p3.y);
    vel_io->x = vel_at(m.p0.x, m.p1.x, m.p2.x, m.p3.x);
    vel_io->z = vel_at(m.p0.z, m.p1.z, m.p2.z, m.p3.z);
    vel_io->y = vel_at(m.p0.y, m.p1.y, m.p2.y, m.p3.y);
}

// The scalar form: the four values go into the x of zeroed vectors.
// @gow1 002f234c @gow2 00205d6c
void damped_spring_1d_step(be<f32>* pos_io, be<f32>* vel_io, f32 target_pos, f32 target_vel, f32 max_accel,
                           f32 dt) {
    SpringVec pos{f32(*pos_io), 0.0f, 0.0f, 0.0f};
    SpringVec vel{f32(*vel_io), 0.0f, 0.0f, 0.0f};
    SpringVec tpos{target_pos, 0.0f, 0.0f, 0.0f};
    SpringVec tvel{target_vel, 0.0f, 0.0f, 0.0f};
    spring_move_step(&pos, &vel, &tpos, &tvel, max_accel, dt);
    *pos_io = f32(pos.x);
    *vel_io = f32(vel.x);
}

// @gow1 002f23fc @gow2 00205e1c
void damped_spring_vec3_step(SpringVec* pos_io, SpringVec* vel_io, const SpringVec* target_pos,
                             const SpringVec* target_vel, f32 max_accel, f32 dt) {
    spring_move_step(pos_io, vel_io, target_pos, target_vel, max_accel, dt);
}

}  // namespace gowc::component

