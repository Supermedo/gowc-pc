// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: the closest points of two segments
// (GOW1 0x14ce60, GOW2 0x23f658, the same code). Moved here from src/gow1/engine/coll_query.cpp
// (GOW2's body push report 0x709f8 calls it).
#include <cmath>

#include "gow1/engine/coll_query.h"

namespace gowc::engine {

// @gow1 0014ce60 @gow2 0023f658  (the closest points of two segments, clamped to both; zero-length segments are points)
f32 segment_closest_points(Vec4 a0, Vec4 a1, Vec4 b0, Vec4 b1, f32* s_out, f32* t_out, Vec4* on_a, Vec4* on_b) {
    const f32 ax = a0.x, ay = a0.y, az = a0.z, aw = a0.w;
    const f32 bx = b0.x, by = b0.y, bz = b0.z, bw = b0.w;
    const f32 d1x = f32(a1.x) - ax, d1y = f32(a1.y) - ay, d1z = f32(a1.z) - az;
    const f32 d2x = f32(b1.x) - bx, d2y = f32(b1.y) - by, d2z = f32(b1.z) - bz;
    const f32 rx = ax - bx, ry = ay - by, rz = az - bz;
    const f32 a = std::fmaf(d1z, d1z, std::fmaf(d1x, d1x, d1y * d1y));   // |d1|^2
    const f32 e = std::fmaf(d2z, d2z, std::fmaf(d2x, d2x, d2y * d2y));   // |d2|^2
    const f32 f = std::fmaf(d2z, rz, std::fmaf(d2x, rx, d2y * ry));      // d2.r
    // x <= 0 -> 0, x < 1 -> x, else 1 (NaN -> 1)
    auto clamp01 = [](f32 x) { return x <= 0.0f ? 0.0f : (x < 1.0f ? x : 1.0f); };
    f32 s, t;
    if (a <= 0.0f) {
        if (e <= 0.0f) {
            // both are points
            *t_out = 0.0f;
            *s_out = 0.0f;
            *on_a = a0;
            *on_b = b0;
            return std::sqrt(std::fmaf(rz, rz, std::fmaf(rx, rx, ry * ry)));
        }
        s = 0.0f;
        t = clamp01(f / e);
    } else {
        const f32 c = std::fmaf(d1z, rz, std::fmaf(d1x, rx, d1y * ry));   // d1.r
        bool t_low = false;
        if (e <= 0.0f) {
            t_low = true;
        } else {
            const f32 b = std::fmaf(d1z, d2z, std::fmaf(d1x, d2x, d1y * d2y));   // d1.d2
            const f32 denom = std::fmaf(a, e, -(b * b));
            s = 0.0f;
            if (denom != 0.0f) s = clamp01(std::fmaf(f, b, -(e * c)) / denom);
            t = std::fmaf(s, b, f) / e;
            if (t < 0.0f) {
                t_low = true;
            } else if (!(t <= 1.0f)) {
                t = 1.0f;
                s = clamp01((b - c) / a);
            }
        }
        if (t_low) {
            t = 0.0f;
            s = clamp01(-c / a);
        }
    }
    const f32 pay = std::fmaf(s, d1y, ay);
    const f32 pby = std::fmaf(t, d2y, by);
    const f32 pax = std::fmaf(s, d1x, ax);
    const f32 pbx = std::fmaf(t, d2x, bx);
    const f32 paz = std::fmaf(s, d1z, az);
    const f32 pbz = std::fmaf(t, d2z, bz);
    const f32 paw = std::fmaf(s, f32(a1.w) - aw, aw);
    const f32 pbw = std::fmaf(t, f32(b1.w) - bw, bw);
    *s_out = s;
    *t_out = t;
    on_a->y = pay;
    on_a->x = pax;
    on_a->z = paz;
    on_a->w = paw;
    on_b->w = pbw;
    on_b->x = pbx;
    on_b->y = pby;
    on_b->z = pbz;
    const f32 ey = pay - pby, ex = pax - pbx, ez = paz - pbz;
    return std::sqrt(std::fmaf(ez, ez, std::fmaf(ex, ex, ey * ey)));
}

}  // namespace gowc::engine
