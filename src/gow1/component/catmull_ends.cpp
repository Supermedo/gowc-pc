// SuperMedo God of War Collection PC - decompiled GOW1: Catmull-Rom evaluate / derivative /
// arc-length helpers that synthesize missing endpoints (null a / null b) like 0x2ef264.
#include "gowc/types.h"
#include "gow1/component/quat_lib.h"

#include <cmath>

namespace gowc::component {


f32* catmull_eval3(f32 t, f32* out, f32* p0, f32* p1, f32* p2, f32* p3);
f32* catmull_deriv3(f32 t, f32* out, f32* p0, f32* p1, f32* p2, f32* p3);
f32* catmull_deriv2_3(f32 t, f32* out, f32* p0, f32* p1, f32* p2, f32* p3);
f32 catmull_arclen_newton(f32 target, f32 t0, f32* p0, f32* p1, f32* p2, f32* p3, void*, void*,
                          f32*, u32 iters);
f32 catmull_arclen_sample(f32* p0, f32* p1, f32* p2, f32* p3, s32 n);
f32 catmull_arclen_gauss(f32 lo, f32 hi, f32* p0, f32* p1, f32* p2, f32* p3);

// Resolve optional endpoints into stack temps (as 0x2ef264: p0 - n / p1 - n, n the unit p0 -> p1).
static void resolve_ends(f32* a, f32* p0, f32* p1, f32* b, f32* tmp_a, f32* tmp_b, f32** oa,
                         f32** ob) {
    *oa = a;
    *ob = b;
    if (a && b) return;
    f32 n[3] = {p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2]};
    vec3_normalize(n);
    if (!a) {
        for (int i = 0; i < 3; ++i) tmp_a[i] = p0[i] - n[i];
        *oa = tmp_a;
    }
    if (!b) {
        for (int i = 0; i < 3; ++i) tmp_b[i] = p1[i] - n[i];
        *ob = tmp_b;
    }
}

// @gow1 002f10f8 @gow2 00204b18
f32* catmull_eval3_ends(f32 t, f32* out, f32* a, f32* p0, f32* p1, f32* b) {
    f32 ta[3], tb[3], *pa, *pb;
    resolve_ends(a, p0, p1, b, ta, tb, &pa, &pb);
    return catmull_eval3(t, out, pa, p0, p1, pb);
}

// @gow1 002f15c8 @gow2 00204fe8
f32* catmull_deriv3_ends(f32 t, f32* out, f32* a, f32* p0, f32* p1, f32* b) {
    f32 ta[3], tb[3], *pa, *pb;
    resolve_ends(a, p0, p1, b, ta, tb, &pa, &pb);
    return catmull_deriv3(t, out, pa, p0, p1, pb);
}

// @gow1 002f136c @gow2 00204d8c
f32* catmull_deriv2_3_ends(f32 t, f32* out, f32* a, f32* p0, f32* p1, f32* b) {
    f32 ta[3], tb[3], *pa, *pb;
    resolve_ends(a, p0, p1, b, ta, tb, &pa, &pb);
    return catmull_deriv2_3(t, out, pa, p0, p1, pb);
}

// @gow1 002f1834 @gow2 00205254
f32 catmull_arclen_newton_ends(f32 target, f32 t0, f32* a, f32* p0, f32* p1, f32* b, void* u0,
                               void* u1, f32* u2, u32 iters) {
    f32 ta[3], tb[3], *pa, *pb;
    resolve_ends(a, p0, p1, b, ta, tb, &pa, &pb);
    return catmull_arclen_newton(target, t0, pa, p0, p1, pb, u0, u1, u2, iters);
}

// @gow1 002f1c20 @gow2 00205640
f32 catmull_arclen_sample_ends(f32* a, f32* p0, f32* p1, f32* b, s32 n) {
    f32 ta[3], tb[3], *pa, *pb;
    resolve_ends(a, p0, p1, b, ta, tb, &pa, &pb);
    return catmull_arclen_sample(pa, p0, p1, pb, n);
}

// @gow1 002f1f58 @gow2 00205978
f32 catmull_arclen_gauss_ends(f32 lo, f32 hi, f32* a, f32* p0, f32* p1, f32* b) {
    f32 ta[3], tb[3], *pa, *pb;
    resolve_ends(a, p0, p1, b, ta, tb, &pa, &pb);
    return catmull_arclen_gauss(lo, hi, pa, p0, p1, pb);
}

}  // namespace gowc::component
