// SuperMedo God of War Collection PC - decompiled GOW2: the camera curve's sampled search.
#include <cmath>

#include "gowc/types.h"
#include "gow1/engine/object.h"
#include "gow2/game/follow_cam2.h"

namespace gowc::game {
void cam_curve_view2(engine::Vec4* out, CamCurveState2* s, f32 t, f32 yaw, f32 pitch, engine::Vec4 look);   // 0x5b14c
engine::Vec4* cam_curve_state_cost2(engine::Vec4* out, const CamCurveState2* cs, f32 t);                   // 0x5bc4c

// @gow2 0039f718  the 0x1800000 sampled search (cam_curve_start2): t = i x total / n for i = 0..n, the state's view
// at t (angles a / b toward `look`) and its cost (0x5bc4c, w); with `now` plus 100 x how far the direction from the
// cost's point to the view's camera points along `back`. The t of the least cost (the first on ties) back; none
// (n < 0): 0.
f32 cam_curve_search_c12(CamCurveState2* s, f32 total, f32 a, f32 b, s32 n, engine::Vec4 look, engine::Vec4 back,
                         u8 now) {
    f32 best_t = 0.0f;
    if (n < 0) return best_t;
    const f32 nbx = -back.x, nby = -back.y, nbz = -back.z;
    const f32 fn = f32(f64(n));
    f32 best = 0.0f;
    s32 at = -1;
    for (s32 i = 0; i <= n; ++i) {
        const f32 t = (f32(f64(i)) * total) / fn;
        engine::Vec4 v, c;
        cam_curve_view2(&v, s, t, a, b, look);
        cam_curve_state_cost2(&c, s, t);
        f32 cost = c.w;
        if (now) {
            f32 dy = v.y - c.y, dx = v.x - c.x, dz = v.z - c.z;
            const f32 l = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
            if (l != 0.0f) {
                const f32 k = 1.0f / l;
                dz *= k;
                dx *= k;
                dy *= k;
            }
            const f32 d = std::fmaf(dz, nbz, std::fmaf(dx, nbx, dy * nby));
            cost = std::fmaf(d, 100.0f, c.w);
        }
        if (at < 0 || !(cost >= best)) {
            best = cost;
            at = i;
            best_t = t;
        }
    }
    return best_t;
}

}  // namespace gowc::game
