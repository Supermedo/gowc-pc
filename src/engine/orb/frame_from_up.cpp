// SuperMedo God of War Collection PC - shared by GOW1 and GOW2: an effect's frame from a position and an up
// direction (from src/gow1/orb/effect_handle.cpp; GOW1 inlines it in 0xb4368 / 0xb4218, GOW2 in 0xc9174)
#include "engine/orb/frame_from_up.h"

#include <cmath>

namespace gowc::orb {

using engine::Mat4;
using engine::Vec4;

// an orthonormal frame with `up` as row 1 (unnormalized) at `pos`: row 0 is up x (0, 0, 1) (up x (0, 1, 0)
// when that is short), row 2 is row 0 x up; the PS3 code multiplies the constant zeros out
Mat4 frame_from_up(Vec4 pos, Vec4 up) {
    const f32 x = up.x, y = up.y, z = up.z;
    const f32 zero = 0.0f;
    const f32 x0 = x * zero, y0 = y * zero, z0 = z * zero;
    f32 ax = y - z0, ay = z0 - x, az = x0 - y0;
    f32 len2 = std::fma(az, az, std::fma(ax, ax, ay * ay));
    const f32 len = std::sqrt(len2);
    if (len != zero) {
        const f32 inv = 1.0f / len;
        ay *= inv;
        ax *= inv;
        az *= inv;
        len2 = std::fma(az, az, std::fma(ax, ax, ay * ay));
    }
    if (len2 < 0.5f) {
        const f32 by = z0 - x0, bx = y0 - z, bz = x - y0;
        ay = by, ax = bx, az = bz;
        const f32 l = std::sqrt(std::fma(bz, bz, std::fma(bx, bx, by * by)));
        if (l != zero) {
            const f32 inv = 1.0f / l;
            az = bz * inv;
            ax = bx * inv;
            ay = by * inv;
        }
    }
    f32 cy = std::fma(x, az, -(z * ax));
    f32 cx = std::fma(z, ay, -(y * az));
    f32 cz = std::fma(y, ax, -(x * ay));
    const f32 l = std::sqrt(std::fma(cz, cz, std::fma(cx, cx, cy * cy)));
    if (l != zero) {
        const f32 inv = 1.0f / l;
        cz *= inv;
        cx *= inv;
        cy *= inv;
    }
    Mat4 m;
    const f32 v[16] = {ax, ay, az, 0.0f, x, y, z, up.w, cx, cy, cz, 0.0f, pos.x, pos.y, pos.z, 1.0f};
    for (int i = 0; i < 16; ++i) m.m[i] = v[i];
    return m;
}

}  // namespace gowc::orb
