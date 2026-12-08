// SuperMedo God of War Collection PC - decompiled GOW2: the lead point a shot aims at.
// Checked against the asm (the Vec4 arguments in GPR pairs, the two floats in f1 / f2 with their own slots).
#include "gowc/types.h"
#include <cmath>
#include "gow1/engine/object.h"

namespace gowc::game {

// @gow2 000bcd08  where a target at `to` moving with `to_vel` is met by a shot from `from` (moving with `from_vel`)
// at `speed`: d = |to - from|; above 0.01 the speed becomes |(to_vel - from_vel) - (to - from) x speed / d| (when
// that is above 0.01). out = to + to_vel x (d / speed - lead) (w too)
engine::Vec4* aim_lead_point_b177(engine::Vec4* out, engine::Vec4 from, engine::Vec4 from_vel, f32 speed,
                                  engine::Vec4 to, engine::Vec4 to_vel, f32 lead) {
    f32 dy = f32(to.y) - f32(from.y);
    f32 dx = f32(to.x) - f32(from.x);
    f32 dz = f32(to.z) - f32(from.z);
    const f32 d = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
    if (d > 0.01f) {
        const f32 ry = f32(to_vel.y) - f32(from_vel.y);
        const f32 rx = f32(to_vel.x) - f32(from_vel.x);
        const f32 rz = f32(to_vel.z) - f32(from_vel.z);
        const f32 k = speed / d;
        dy = dy * k;
        dx = dx * k;
        dz = dz * k;
        const f32 vy = ry - dy, vx = rx - dx, vz = rz - dz;
        const f32 v = std::sqrt(std::fmaf(vz, vz, std::fmaf(vx, vx, vy * vy)));
        if (v > 0.01f) speed = v;
    }
    const f32 t = d / speed - lead;
    out->x = std::fmaf(t, to_vel.x, to.x);
    out->y = std::fmaf(t, to_vel.y, to.y);
    out->w = std::fmaf(t, to_vel.w, to.w);
    out->z = std::fmaf(t, to_vel.z, to.z);
    return out;
}

}  // namespace gowc::game
