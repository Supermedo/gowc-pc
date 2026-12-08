// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: how a particle system's blocks move
// in the render frame begin (GOW1 c13_server_frame_begin in src/gow1/engine/c13_frame.cpp, GOW2 c13_frame_begin2
// in src/gow2/engine/c13_frame2.cpp): the plain motion of old and new particles, the force entries made from class
// 30's (GOW2 25's) force objects, and the bounding spheres. Moved from src/gow1/engine/c13_frame.cpp so gow2 builds them.
#pragma once
#include <cmath>

#include "gow1/engine/object.h"

namespace gowc::engine {

// what a force entry's functions are (the fieldtest table's handlers, GOW1 0x6d1608: native addresses, bfn)
// move n particles, return the sphere around them
using ForceSphereFn = void(f32 t, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst,
                           s32 pos_qw, s32 vel_qw, s32 n);
// one force of a chain over all the block's particles
using ForceChainFn = void(Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n);
// the chain's last force: moves n particles and returns their sphere
using ForceChainEndFn = void(f32 t, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst,
                             u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n);

// one force (0x38 bytes), from force_entry_make
struct ForceEntry {
    Vec4 a;                               // 0x00 its parameters
    Vec4 b;                               // 0x10
    bfn<ForceSphereFn> old_fn;            // 0x20 alone: the particles of earlier frames (by the step)
    bfn<ForceSphereFn> new_fn;            // 0x24 alone: the particles born since (by their age)
    bfn<ForceChainFn> chain_first;        // 0x28 first of several
    bfn<ForceChainFn> chain_mid;          // 0x2c between the first and the last
    bfn<ForceChainEndFn> end_old;         // 0x30 last of several: earlier particles
    bfn<ForceChainEndFn> end_new;         // 0x34 last of several: new particles
};
GOWC_SIZE(ForceEntry, 0x38);

// a force object (GOW1 class 30, GOW2 class 25, subtype 12) as one entry; returns 1
s32 force_entry_make(u8* f, ForceEntry* out);   // GOW1 0x1d60e0, GOW2 0x235584

// the n particles born since the last frame placed at the block's time t / the n older ones moved one step
void particles_place_new(f32 t, Vec4* out, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, s32 pos_qw,
                         s32 vel_qw, s32 n);   // GOW1 0x1d65dc, GOW2 0x235a80
void particles_move(f32 step, Vec4* out, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, s32 pos_qw,
                    s32 vel_qw, s32 n);        // GOW1 0x1d676c, GOW2 0x235c10

struct Sphere {
    f32 x, y, z, r;
};

inline Sphere sphere_of(const Vec4& v) { return {v.x, v.y, v.z, v.w}; }

// the sphere around both (one of them when it holds the other); inlined in both games' frame begins
inline Sphere sphere_merge(const Sphere& a, const Sphere& b) {
    const f32 dy = a.y - b.y, dx = a.x - b.x, dz = a.z - b.z;
    const f32 d = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
    if (a.r + d <= b.r) return b;
    if (d + b.r <= a.r) return a;
    f32 nx = dx, ny = dy, nz = dz;
    if (d != 0.0f) {
        const f32 inv = 1.0f / d;
        nz = dz * inv;
        nx = dx * inv;
        ny = dy * inv;
    }
    const f32 t = ((a.r - b.r) + d) * 0.5f;
    const f32 r = (d + (a.r + b.r)) * 0.5f;
    return {std::fmaf(nx, t, b.x), std::fmaf(ny, t, b.y), std::fmaf(nz, t, b.z), r};
}

// the count of qwords a format byte's field has per particle (0 for the scratch base)
inline s32 field_stride(const u8* fmt, u8 code) { return (code & 3) < 2 ? fmt[9 + (code & 3)] : 0; }

}  // namespace gowc::engine
