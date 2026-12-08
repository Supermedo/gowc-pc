// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: the arrow's aim (moved from
// src/gow1/orb/arrow.cpp; GOW2 0xbdb84 is the same code with pi/4 rounded up: 0x3f490fdb).
#include <cmath>

#include "gowc/game.h"
#include "gow1/core/trig.h"
#include "gow1/orb/arrow.h"

namespace gowc::orb {

using engine::Vec4;

// @gow1 000ab30c @gow2 000bdb84  the elevation that lands an arrow at `to`: 8 halving steps from 0 (quarter turn steps) on the
// height reached over the horizontal distance (past 45 degrees also the slope at arrival); the result is the
// direction of the last angle tried (the horizontal part along the distance), w the w difference / 16
be<f32>* arrow_aim(be<f32>* out, Vec4 from, Vec4 to, f32 speed, f32 gravity) {
    const f32 dx = (f32(to.x) - f32(from.x)) * 0.0625f;
    const f32 dy = (f32(to.y) - f32(from.y)) * 0.0625f;
    const f32 dz = (f32(to.z) - f32(from.z)) * 0.0625f;
    const f32 g = gravity * -0.5f;
    const f32 dist2 = std::fma(dz, dz, std::fma(dx, dx, 0.0f));
    const f32 dist = std::sqrt(dist2);
    constexpr f32 kQuarter = GOWC_PICK(0.785398006439209f, 0.7853981852531433f);   // GOW1 0x3f490fd8, GOW2 0x3f490fdb
    f32 angle = 0.0f, step = kQuarter, c, s;
    for (s32 i = 0;; ++i) {
        c = math::sin_cos(angle, 1);
        s = math::sin_cos(angle, 0);
        const f32 t = dist / (c * speed);
        const f32 vs = s * speed;
        const f32 y = g * (t * t) + vs * t;
        bool lower;
        if (angle <= kQuarter) lower = y > dy;
        else lower = y > dy || std::fabs(t * gravity) > std::fabs(vs);
        angle = lower ? angle - step : angle + step;
        if (i == 7) break;
        step *= 0.5f;
    }
    f32 hx = dx, hz = dz;
    const f32 len = std::sqrt(dist2);
    if (len != 0.0f) {
        const f32 inv = 1.0f / len;
        hz *= inv;
        hx *= inv;
    }
    out[1] = s;
    out[0] = hx * c;
    out[2] = hz * c;
    out[3] = (f32(to.w) - f32(from.w)) * 0.0625f * c;
    return out;
}

}  // namespace gowc::orb
