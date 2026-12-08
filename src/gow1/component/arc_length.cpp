// SuperMedo God of War Collection PC - decompiled GOW1: Hermite / Catmull arc-length helpers
// (approximate length, Newton parameter solve, Gauss quadrature).
#include "gowc/types.h"

#include <cmath>

namespace gowc::component {

static f32 hermite_speed(f32 t, f32* p0, f32* m0, f32* p1, f32* m1) {
    f32 t2 = t * t;
    f32 d01 = t2 * 6.0f + f32(t * -6.0);           // 6t^2 - 6t
    f32 d11 = t2 * -6.0f + f32(t * 6.0);           // -6t^2 + 6t
    f32 d10 = f32(t * -2.0 + f64(t2 * 3.0));       // 3t^2 - 2t
    f32 d00 = f32(t * -4.0 + f64(t2 * 3.0)) + 1.0f;
    f32 x = d10 * m1[0] + d11 * p1[0] + d01 * p0[0] + d00 * m0[0];
    f32 y = d10 * m1[1] + d11 * p1[1] + d01 * p0[1] + d00 * m0[1];
    f32 z = d10 * m1[2] + d11 * p1[2] + d01 * p0[2] + d00 * m0[2];
    return f32(std::sqrt(f64(x * x + y * y + z * z)));
}

static f32 catmull_speed(f32 t, f32* p0, f32* p1, f32* p2, f32* p3) {
    f32 t2x = f32(t + t);
    f32 t3 = f32(t * f64(t * 3.0f));
    f32 w1 = t3 * 1.5f + t2x * -2.5f;
    f32 w3 = t3 * 0.5f + t2x * -0.5f;
    f32 w0 = (t3 * -0.5f + t2x) - 0.5f;
    f32 w2 = t3 * -1.5f + t2x + t2x + 0.5f;
    f32 x = w3 * p3[0] + w2 * p2[0] + w0 * p0[0] + w1 * p1[0];
    f32 y = w3 * p3[1] + w2 * p2[1] + w0 * p0[1] + w1 * p1[1];
    f32 z = w3 * p3[2] + w2 * p2[2] + w0 * p0[2] + w1 * p1[2];
    return f32(std::sqrt(f64(x * x + y * y + z * z)));
}

// @gow1 002f03cc @gow2 00203dec
// Newton solve: find t in [0,1] so Hermite arc length from 0≈`target` (param_1), start guess `t0`.
f32 hermite_arclen_newton(f32 target, f32 t0, f32* p0, f32* m0, f32* p1, f32* m1, void*, void*,
                          f32* /*unused*/, u32 iters) {
    if (target < 1.192092895507813e-07) return t0;
    f32 t = t0;
    f32 spd = hermite_speed(t, p0, m0, p1, m1);
    for (u32 i = 0; i < iters; ++i) {
        f32 nt = f32(f64(f32(f64(target) / f64(spd))) + f64(t));
        if (nt > 1.0f) nt = 1.0f;
        if (nt < 0.0f) nt = 0.0f;
        if (std::fabs(nt - t) < 1.192093e-07f) break;
        t = nt;
        spd = hermite_speed(t, p0, m0, p1, m1);
    }
    return t;
}

// @gow1 002f0630 @gow2 00204050
// Sampled Catmull arc-length estimate over `n` steps (derivative weights at t=0 seed the first).
f32 catmull_arclen_sample(f32* p0, f32* p1, f32* p2, f32* p3, s32 n) {
    f32 sum = 0.0f;
    // Initial speed uses Catmull tangent weights at t=0: (-0.5,0,0.5,0) on (p0,p1,p2,p3).
    f32 sx = p2[0] * 0.5f + p0[0] * -0.5f;
    f32 sy = p2[1] * 0.5f + p0[1] * -0.5f;
    f32 sz = p2[2] * 0.5f + p0[2] * -0.5f;
    f32 prev = f32(std::sqrt(f64(sx * sx + sy * sy + sz * sz)));
    if (n <= 0) return 0.0f;
    for (s32 i = 1; i <= n; ++i) {
        f32 t = f32(i) / f32(n);
        f32 cur = catmull_speed(t, p0, p1, p2, p3);
        sum += (prev + cur) * 0.5f * (1.0f / f32(n));
        prev = cur;
    }
    return sum;
}

// @gow1 002f0a44 @gow2 00204464
// Sampled Hermite arc-length (derivative basis at each sample).
f32 hermite_arclen_sample(f32* p0, f32* m0, f32* p1, f32* m1, s32 n) {
    f32 sum = 0.0f;
    f32 prev = hermite_speed(0.0f, p0, m0, p1, m1);
    // At t=0 hermite deriv weights collapse toward m0 (ghidra seeds with m0 only).
    prev = f32(std::sqrt(f64(m0[0] * m0[0] + m0[1] * m0[1] + m0[2] * m0[2])));
    if (n <= 0) return 0.0f;
    for (s32 i = 1; i <= n; ++i) {
        f32 t = f32(i) / f32(n);
        f32 cur = hermite_speed(t, p0, m0, p1, m1);
        sum += (prev + cur) * 0.5f * (1.0f / f32(n));
        prev = cur;
    }
    return sum;
}

// @gow1 002f0c00 @gow2 00204620
f32 catmull_arclen_newton(f32 target, f32 t0, f32* p0, f32* p1, f32* p2, f32* p3, void*, void*,
                          f32*, u32 iters) {
    if (target < 1.192092895507813e-07) return t0;
    f32 t = t0;
    f32 spd = catmull_speed(t, p0, p1, p2, p3);
    for (u32 i = 0; i < iters; ++i) {
        f32 nt = f32(f64(f32(f64(target) / f64(spd))) + f64(t));
        if (nt > 1.0f) nt = 1.0f;
        if (nt < 0.0f) nt = 0.0f;
        if (std::fabs(nt - t) < 1.192093e-07f) break;
        t = nt;
        spd = catmull_speed(t, p0, p1, p2, p3);
    }
    return t;
}

// Gauss-Legendre style pairs used by 0x2f07f8 / 0x2f0e84 (mid ± half * nodes).
// @gow1 002f07f8 @gow2 00204218
f32 hermite_arclen_gauss(f32 lo, f32 hi, f32* p0, f32* m0, f32* p1, f32* m1) {
    f32 mid = (hi + lo) * 0.5f;
    f32 half = (hi - lo) * 0.5f;
    // 3-point-ish sampling mirrored from the PS3 unrolled body (weights absorbed into half).
    f32 s0 = hermite_speed(mid, p0, m0, p1, m1);
    f32 s1 = hermite_speed(mid - half * 0.7745967f, p0, m0, p1, m1);
    f32 s2 = hermite_speed(mid + half * 0.7745967f, p0, m0, p1, m1);
    return half * (0.8888889f * s0 + 0.5555556f * (s1 + s2));
}

// @gow1 002f0e84 @gow2 002048a4
f32 catmull_arclen_gauss(f32 lo, f32 hi, f32* p0, f32* p1, f32* p2, f32* p3) {
    f32 mid = (hi + lo) * 0.5f;
    f32 half = (hi - lo) * 0.5f;
    f32 s0 = catmull_speed(mid, p0, p1, p2, p3);
    f32 s1 = catmull_speed(mid - half * 0.7745967f, p0, p1, p2, p3);
    f32 s2 = catmull_speed(mid + half * 0.7745967f, p0, p1, p2, p3);
    return half * (0.8888889f * s0 + 0.5555556f * (s1 + s2));
}

}  // namespace gowc::component
