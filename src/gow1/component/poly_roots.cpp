// SuperMedo God of War Collection PC - decompiled GOW1: real-root finder for a small polynomial
// on a closed interval (used by cubic spline segment evaluation).
#include "gowc/types.h"

#include <cmath>

namespace gowc::component {

f64 brent_refine(f64 a, f64 b, f64 fa, f64 fb, f64 tip);   // gap_misc.cpp 0x2eab28

// Find real roots of P(x)=c[0]+c[1]x+...+c[deg]x^deg on [lo,hi].
// Returns the number of roots written to `roots`, or -1 if the polynomial is ~0.
// @gow1 002eb7dc @gow2 001ff1fc
// (PS3 arguments: r3 coeffs, r4 deg, f1 lo, r6 include_lo, f2 hi, r8 include_hi, r9 roots; the floats take
// the r5 / r7 slots, which earlier read as two unused pointer arguments)
s32 poly_roots_interval(f32* coeffs, s32 deg, f32 lo_f, s32 include_lo, f32 hi_f, s32 include_hi, f32* roots) {
    const f64 lo = lo_f;
    const f64 hi = hi_f;
    if (deg + 1 < 1) return 0;

    // Sum |c_i| - reject near-zero polynomials.
    f64 abs_sum = 0.0;
    for (s32 i = 0; i <= deg; ++i) abs_sum += std::fabs(f64(coeffs[i]));
    constexpr f64 kEps = 1.192092895507813e-07;
    f64 tol = f64(f32((std::fabs(lo) + std::fabs(hi)) * f32(deg + 1) * 1.192093e-07f));
    if (abs_sum <= tol) return -1;

    // Normalize.
    f32 norm[32];
    f32 inv = f32(1.0 / abs_sum);
    for (s32 i = 0; i <= deg; ++i) norm[i] = coeffs[i] * inv;

    // Drop trailing near-zero leading coeffs.
    while (deg > 0 && std::fabs(f64(norm[deg])) < tol) --deg;

    if (deg == 0) return 0;

    if (deg == 1) {
        // Linear: c0 + c1 x = 0 → x = -c0/c1
        f64 x = f64(-norm[0] / norm[1]);
        roots[0] = f32(x);
        f64 lo_b = include_lo ? x - tol : x + tol;
        f64 hi_b = include_hi ? x - tol : x + tol;
        // Match PS3 bracketing: accept if lo < adjusted bounds < hi.
        f64 a = include_lo ? x + kEps : x - kEps;
        f64 b = include_hi ? x - kEps : x + kEps;
        (void)lo_b;
        (void)hi_b;
        if (lo < a && b < hi) {
            if (include_lo && x < lo) {
                roots[0] = f32(lo);
                return 1;
            }
            if (include_hi && hi < x) {
                roots[0] = f32(hi);
                return 1;
            }
            return 1;
        }
        return 0;
    }

    // Build derivative coeffs: d[i] = (i+1)*c[i+1]
    f32 deriv[32];
    for (s32 i = 0; i < deg; ++i) deriv[i] = f32(i + 1) * norm[i + 1];

    f32 sub_roots[32];
    s32 nsub = poly_roots_interval(deriv, deg - 1, lo_f, 0, hi_f, 0, sub_roots);
    if (nsub == -1 || nsub < 0) return 0;

    auto eval = [&](f64 x) -> f64 {
        f64 y = f64(norm[deg]);
        for (s32 i = deg - 1; i >= 0; --i) y = x * y + f64(norm[i]);
        return y;
    };

    s32 nout = 0;
    f64 prev_x = lo;
    f64 prev_y = eval(lo);
    if (std::fabs(prev_y) <= tol && include_lo) {
        roots[nout++] = f32(lo);
        prev_x = lo;
    }

    for (s32 i = 0; i <= nsub; ++i) {
        f64 x1 = (i < nsub) ? f64(sub_roots[i]) : hi;
        f64 y1 = eval(x1);
        if (std::fabs(y1) <= tol) {
            if (i == nsub && !include_hi) {
                // skip
            } else {
                roots[nout++] = f32(x1);
            }
        } else if ((prev_y < 0.0 && y1 > 0.0) || (prev_y > 0.0 && y1 < 0.0)) {
            f64 yL = eval(prev_x);
            f64 root = prev_x;
            if (std::fabs(yL) >= kEps) {
                f64 yR = eval(x1);
                if (std::fabs(yR) >= kEps)
                    root = brent_refine(prev_x, x1, yL, yR, 0.0);
                else
                    root = x1;
            }
            roots[nout++] = f32(root);
            if (nout > 1) {
                f64 prev = f64(roots[nout - 2]);
                if (prev >= f64(roots[nout - 1]) - tol) {
                    roots[nout - 2] = f32((prev + f64(roots[nout - 1])) * 0.5);
                    --nout;
                }
            }
        }
        prev_x = x1;
        prev_y = y1;
        if (nout > deg) return nout;
    }
    return nout;
}

}  // namespace gowc::component
