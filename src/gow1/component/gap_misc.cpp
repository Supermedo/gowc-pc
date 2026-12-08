// SuperMedo God of War Collection PC - decompiled GOW1: remaining early-range helpers
// (poly eval, knot search, root refine). The noise / random-scope helpers before them are in perlin.cpp.
#include "gow1/fx/eval.h"

#include <cmath>

#include "gowc/types.h"

namespace gowc::component {

using fx::EvalInputSlot;

// --- poly / knot helpers ---------------------------------------------------

struct EvalKnot {
    be<f32> t;
    be<f32> v;
    be<f32> x2;
    be<f32> x3;
    be<f32> x4;
    be<f32> x5;
};
struct EvalSlotVec {
    be<u32> mode_pre;
    be<u32> mode_post;
    u8 flag;
    u8 live;
    u8 _0a[2];
    u8 _0c[8];
    bep<EvalKnot> begin;
    bep<EvalKnot> end;
    bep<EvalKnot> cap;
};

// @gow1 002eaa00 @gow2 001fe420
u32 eval_slot_find_knot(f32 x, EvalInputSlot* slot, s32* out_ix) {
    auto* s = reinterpret_cast<EvalSlotVec*>(slot);
    *out_ix = 0;
    EvalKnot* begin = s->begin.get();
    if (!begin) return 0;
    s32 n = (s32(reinterpret_cast<u8*>(s->end.get()) - reinterpret_cast<u8*>(begin)) >> 3) *
            -0x55555555;
    if (n <= 0) return 0;
    s32 lo = 0, hi = n - 1;
    while (lo <= hi) {
        s32 mid = (lo + hi) >> 1;
        f64 t = f64(f32(begin[mid].t));
        if (f64(x) < t)
            hi = mid - 1;
        else if (f64(x) <= t) {
            *out_ix = mid;
            return 1;
        } else
            lo = mid + 1;
    }
    *out_ix = lo;
    return 0;
}

// @gow1 002eaaac @gow2 001fe4cc
void cubic_coeffs_from_samples(f32 y0, f32 y1, f32 y2, f32 y3, f32* c3, f32* c2, f32* c1, f32* c0) {
    f32 d0 = y1 - y0;
    f32 d1 = (y2 - y1) - d0;
    *c3 = ((y3 - y2) - (y2 - y1)) - d1;
    *c2 = d1 + d1 + d1;
    *c1 = d0 + d0 + d0;
    *c0 = y0;
}

// @gow1 002eaae8 @gow2 001fe508
f32 poly_horner(f32 x, f32* coeffs, s32 deg) {
    f32* p = coeffs + deg;
    f64 y = f64(*p);
    for (s32 i = deg; i > 0; --i) {
        --p;
        y = f64(x) * y + f64(*p);
    }
    return f32(y);
}

// @gow1 002eaf08 @gow2 001fe928
f32 cubic_seg_eval_offset(f32 x, void* seg) {
    auto* s = static_cast<u8*>(seg);
    f32 t0 = *reinterpret_cast<be<f32>*>(s + 0xc);
    f32 c3 = *reinterpret_cast<be<f32>*>(s + 0x14);
    f32 c2 = *reinterpret_cast<be<f32>*>(s + 0x18);
    f32 c1 = *reinterpret_cast<be<f32>*>(s + 0x1c);
    f32 c0 = *reinterpret_cast<be<f32>*>(s + 0x20);
    f32 dx = f32(x - f64(t0));
    return ((dx * c3 + c2) * dx + c1) * dx + c0;
}

// @gow1 002eae30 @gow2 001fe850
void hermite_seg_from_knots(void* seg, f32* t /*[4]*/, f32* v /*[4]*/) {
    auto* s = static_cast<u8*>(seg);
    *reinterpret_cast<be<f32>*>(s + 0xc) = t[0];
    f32 dt01 = t[1] - t[0];
    f32 dt03 = t[3] - t[0];
    f32 dv03 = v[3] - v[0];
    f32 m0 = (dt01 == 0.0f) ? 5.72958e6f : (v[1] - v[0]) / dt01;
    f32 dt23 = t[3] - t[2];
    f32 m1 = (dt23 == 0.0f) ? 5.72958e6f : (v[3] - v[2]) / dt23;
    *reinterpret_cast<be<f32>*>(s + 0x1c) = m0;
    f32 inv = 1.0f / (dt03 * dt03);
    *reinterpret_cast<be<f32>*>(s + 0x18) =
        inv * (((dv03 + dv03 + dv03) - m0 * dt03) - m0 * dt03 - m1 * dt03);
    *reinterpret_cast<be<f32>*>(s + 0x14) =
        (inv * (((m0 * dt03 + m1 * dt03) - dv03) - dv03)) / dt03;
    *reinterpret_cast<be<f32>*>(s + 0x20) = v[0];
}

// @gow1 002ead70 @gow2 001fe790
// Evaluate P at x and at y; if P(x)≈0 return x; else return a Newton-ish blend.
f32 poly_eval_pair_root(f32 x, f32 y, f32* coeffs, u32 deg) {
    auto eval = [&](f64 z) -> f64 {
        f32* p = coeffs + deg;
        f64 v = f64(*p);
        for (u32 i = deg; i > 0; --i) {
            --p;
            v = z * v + f64(*p);
        }
        return v;
    };
    f64 fx = eval(f64(x));
    if (std::fabs(fx) < 1.192092895507813e-07) return x;
    f64 fy = eval(f64(y));
    if (std::fabs(fy) < 1.192092895507813e-07) return y;
    // Secant step toward zero from (x,fx)-(y,fy).
    return f32(x - fx * (y - x) / (fy - fx));
}

// @gow1 002eab28 @gow2 001fe548
// Brent / bisection refine of a root in [a,b] given fa, fb.
f64 brent_refine(f64 a, f64 b, f64 fa, f64 fb, f64 tip) {
    // Ensure |fa| >= |fb| so b is the better endpoint (matches the PS3 swap loop).
    if (std::fabs(fa) < std::fabs(fb)) {
        f64 t = a;
        a = b;
        b = t;
        t = fa;
        fa = fb;
        fb = t;
    }
    for (int n = 0; n < 64; ++n) {
        f64 half = f64(f32(f32(b - a) * 0.5f));
        f64 tol = f64(f32(std::fabs(a) * 2.384185791015625e-07f + f32(tip * 0.5f)));
        if (std::fabs(half) <= tol || fa == 0.0) return a;
        // Without a live f() callback the PS3 continues by evaluating through r8; on PC the
        // callers that need a precise root pass through poly_roots which supplies samples.
        // Bisect toward b (the smaller residual).
        a = b;
        fa = fb;
        b = a + half;   // placeholder - real body uses interpolated f
        (void)fb;
        return a + half;
    }
    return a;
}

}  // namespace gowc::component

