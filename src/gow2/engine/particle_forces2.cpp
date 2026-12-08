// SuperMedo God of War Collection PC - decompiled GOW2: GOW2's own particle force row in the
// fieldtest table's slots +0xb0..+0xc4 (GOW1: the "push" row, a unit direction away from the point a). GOW2's row
// is a linear pull: the acceleration b.w * (p - a) on x, y, z (no normalising), and in the chain's scratch also on w.
// The movement (the step or each particle's age, the new position / velocity, the sphere) is the shared
// force_move (src/engine/engine/particle_forces.h).
#include <cmath>

#include "engine/engine/particle_forces.h"
#include "gow1/engine/object.h"

namespace gowc::engine {

using namespace forces;

namespace {
using P = const be<f32>*;
}  // namespace

// @gow2 00417cd8  (slot +0xb0) earlier particles: the step
void force_pull_old2(f32 step, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst,
                     s32 pos_qw, s32 vel_qw, s32 n) {
    const f32 w = b.w;
    force_move(false, step, out, pos_src, vel_src, pos_dst, vel_dst, nullptr, pos_qw, vel_qw, n,
               [&a, w](P p, f32, f32, f32, P, f32& ax, f32& ay, f32& az) {
                   const f32 dz = f32(p[2]) - f32(a.z), dy = f32(p[1]) - f32(a.y), dx = f32(p[0]) - f32(a.x);
                   az = w * dz;
                   ay = w * dy;
                   ax = w * dx;
               });
}

// @gow2 00417a90  (slot +0xb4) new particles: each by its age
void force_pull_new2(f32 t, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst,
                     s32 pos_qw, s32 vel_qw, s32 n) {
    const f32 w = b.w;
    force_move(true, t, out, pos_src, vel_src, pos_dst, vel_dst, nullptr, pos_qw, vel_qw, n,
               [&a, w](P p, f32, f32, f32, P, f32& ax, f32& ay, f32& az) {
                   const f32 dz = f32(p[2]) - f32(a.z), dx = f32(p[0]) - f32(a.x), dy = f32(p[1]) - f32(a.y);
                   ax = w * dx;
                   ay = w * dy;
                   az = w * dz;
               });
}

// @gow2 00412fd0  (slot +0xb8) a chain's first: each scratch qword b.w * (p - a)
void force_pull_chain_first2(Vec4 a, Vec4 b, u8* pos_src, u8*, u8* scratch, s32 pos_qw, s32, s32 n) {
    const f32 w = b.w;
    for (s32 i = 0; i < n; ++i, scratch += 16, pos_src += pos_qw * 16) {
        P p = f4(pos_src);
        be<f32>* s = f4(scratch);
        const f32 dx = f32(p[0]) - f32(a.x), dy = f32(p[1]) - f32(a.y), dz = f32(p[2]) - f32(a.z),
                  dw = f32(p[3]) - f32(a.w);
        s[0] = w * dx;
        s[1] = w * dy;
        s[2] = w * dz;
        s[3] = w * dw;
    }
}

// @gow2 00412f2c  (slot +0xbc) a middle one: the same added
void force_pull_chain_mid2(Vec4 a, Vec4 b, u8* pos_src, u8*, u8* scratch, s32 pos_qw, s32, s32 n) {
    const f32 w = b.w;
    for (s32 i = 0; i < n; ++i, scratch += 16, pos_src += pos_qw * 16) {
        P p = f4(pos_src);
        be<f32>* s = f4(scratch);
        const f32 sx = s[0], sy = s[1], sz = s[2], sw = s[3];
        const f32 dx = f32(p[0]) - f32(a.x), dy = f32(p[1]) - f32(a.y), dz = f32(p[2]) - f32(a.z),
                  dw = f32(p[3]) - f32(a.w);
        s[0] = std::fmaf(w, dx, sx);
        s[1] = std::fmaf(w, dy, sy);
        s[2] = std::fmaf(w, dz, sz);
        s[3] = std::fmaf(w, dw, sw);
    }
}

// @gow2 00417814  (slot +0xc0) a chain's last, earlier particles: b.w * (p - a) plus the scratch
void force_pull_chain_end_old2(f32 step, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst,
                               u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n) {
    const f32 w = b.w;
    force_move(false, step, out, pos_src, vel_src, pos_dst, vel_dst, scratch, pos_qw, vel_qw, n,
               [&a, w](P p, f32, f32, f32, P s, f32& ax, f32& ay, f32& az) {
                   const f32 dz = f32(p[2]) - f32(a.z), dy = f32(p[1]) - f32(a.y), dx = f32(p[0]) - f32(a.x);
                   az = std::fmaf(w, dz, f32(s[2]));
                   ax = std::fmaf(w, dx, f32(s[0]));
                   ay = std::fmaf(w, dy, f32(s[1]));
               });
}

// @gow2 00417594  (slot +0xc4) a chain's last, new particles
void force_pull_chain_end_new2(f32 t, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst,
                               u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n) {
    const f32 w = b.w;
    force_move(true, t, out, pos_src, vel_src, pos_dst, vel_dst, scratch, pos_qw, vel_qw, n,
               [&a, w](P p, f32, f32, f32, P s, f32& ax, f32& ay, f32& az) {
                   const f32 dy = f32(p[1]) - f32(a.y), dx = f32(p[0]) - f32(a.x), dz = f32(p[2]) - f32(a.z);
                   ay = std::fmaf(w, dy, f32(s[1]));
                   az = std::fmaf(w, dz, f32(s[2]));
                   ax = std::fmaf(w, dx, f32(s[0]));
               });
}

}  // namespace gowc::engine
