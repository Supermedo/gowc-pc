// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: camera curves (moved from
// src/gow1/engine/camera.cpp).
#include <cmath>
#include <cstring>

#include "gow1/engine/camera.h"
#include "gow1/engine/frame_registry.h"

namespace gowc::engine {

namespace {
inline u32 bswap32(u32 v) { return (v >> 24) | ((v >> 8) & 0xff00) | ((v & 0xff00) << 8) | (v << 24); }
inline void swap32(u8* p) {
    u32 v;
    std::memcpy(&v, p, 4);
    v = bswap32(v);
    std::memcpy(p, &v, 4);
}
}  // namespace

// an empty function at the start of the file
// @gow1 0016e01c
void camera_curve_nop() {}

// @gow1 0016e020 @gow2 0026386c
void camera_curve_swap(CameraCurve* c) {
    u8* p = reinterpret_cast<u8*>(c);
    swap32(p);
    swap32(p + 4);
    u32 n = c->count;
    for (u32 i = n * 16, o = 0x10; i != 0; --i, o += 4) swap32(p + o);   // the matrices
    for (u32 i = n, o = 0x10 + n * 0x40; i != 0; --i, o += 4) swap32(p + o);   // the knots
}

// @gow1 0016e10c @gow2 00263958
CameraCurve* camera_curve_find(const char* name) {
    if (!name || !*name) return nullptr;
    auto* c = static_cast<CameraCurve*>(find_named(name));
    if (!c) return nullptr;
    u32 n = c->count;
    if (n > 0x10000) {   // still little-endian
        camera_curve_swap(c);
        n = c->count;
    }
    u8* base = reinterpret_cast<u8*>(c);
    c->segments = reinterpret_cast<Mat4*>(base + 0x10);
    c->knots = reinterpret_cast<be<f32>*>(base + 0x10 + n * 0x40);
    return c;
}

// Samples every segment 16 times (the last one 17, to reach its end) and returns the point closest to p
// (w = 1) with its curve parameter in out->w; out->w = -1 and the rest untouched when the curve is empty.
// @gow1 0016e1b0 @gow2 002639fc
void camera_curve_closest(Vec4* out, const CameraCurve* c, Vec4 p) {
    const f32 px = p.x, py = p.y, pz = p.z;
    f32 best_t = -1.0f;
    s32 n = s32(u32(c->count));
    if (n > 0) {
        f32 best = -1.0f;
        f32 t0 = 0.0f;
        for (s32 i = 0;; ++i) {
            const f32 t1 = c->knots[i];
            s32 left = 16 + (i == n - 1 ? 1 : 0);
            const f32 step = (t1 - t0) * 0.0625f;
            const be<f32>* m = c->segments[i].m;
            for (f32 t = t0;; t = t + step) {
                const f32 t2 = t * t;
                const f32 t3 = t2 * t;
                const f32 w = t * m[11] + (t3 * m[3] + t2 * m[7]) + m[15];
                const f32 x0 = t * m[8] + (t3 * m[0] + t2 * m[4]) + m[12];
                const f32 y0 = t * m[9] + (t3 * m[1] + t2 * m[5]) + m[13];
                const f32 z0 = t * m[10] + (t3 * m[2] + t2 * m[6]) + m[14];
                const f32 inv = 1.0f / w;
                const f32 y = y0 * inv;
                const f32 x = x0 * inv;
                const f32 z = z0 * inv;
                const f32 dy = py - y;
                const f32 dx = px - x;
                const f32 dz = pz - z;
                const f32 d = std::sqrt(dz * dz + (dx * dx + dy * dy));
                if (best > d || best < 0.0f) {
                    out->x = x;
                    out->y = y;
                    out->z = z;
                    out->w = w * inv;
                    best = d;
                    best_t = t;
                }
                if (--left == 0) break;
            }
            if (i + 1 >= s32(u32(c->count))) break;
            t0 = t1;
        }
    }
    out->w = best_t;
}

}  // namespace gowc::engine
