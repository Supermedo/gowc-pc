// SuperMedo God of War Collection PC - decompiled GOW1 / GOW2: the bone of a model nearest a point (moved from
// src/gow1/engine/model.cpp). The same code in both games over the per-game Model layout
// (model.h).
#include "gow1/engine/model.h"

#include <cmath>

namespace gowc::engine {

namespace {
inline f32 fmadd(f32 a, f32 b, f32 c) { return std::fma(a, b, c); }   // PPU fmadds: one rounding
inline const Vec4& row(const Mat4& m, int r) { return reinterpret_cast<const Vec4*>(m.m)[r]; }
}  // namespace

// Point on the bone parent->joint closest to p (ends clamped, see below); keeps it in best (w = distance)
// if it is nearer than best. dir gets the bone direction.
// @gow1 00161230 @gow2 00256ccc
bool model_bone_closest(Model* m, Vec4 p, u32 joint, u32 parent, Vec4* best, Vec4* dir) {
    if (!model_joint_is_visible(m, joint)) return false;
    const Vec4& a = row(m->world_joints.get()[parent], 3);
    const Vec4& b = row(m->world_joints.get()[joint], 3);
    f32 ax = a.x, ay = a.y, az = a.z;
    f32 dy = f32(b.y) - ay, dx = f32(b.x) - ax, dz = f32(b.z) - az, dw = f32(b.w) - f32(a.w);
    f32 len = std::sqrt(fmadd(dz, dz, fmadd(dx, dx, dy * dy)));
    if (len > 0.0f) {
        f32 inv = 1.0f / len;
        dw *= inv;
        dx *= inv;
        dy *= inv;
        dz *= inv;
    }
    f32 px = p.x, py = p.y, pz = p.z;
    f32 t = fmadd(pz - az, dz, fmadd(px - ax, dx, (py - ay) * dy));
    f32 s;
    if (t > 0.0f)
        s = (t < 1.0f ? t : 1.0f) * len;   // quirk: t is a distance but is clamped to 1, then scaled by len
    else
        s = 0.0f * len;
    f32 cy = fmadd(s, dy, ay), cx = fmadd(s, dx, ax), cz = fmadd(s, dz, az);
    f32 ey = cy - py, ex = cx - px, ez = cz - pz;
    f32 dist = std::sqrt(fmadd(ez, ez, fmadd(ex, ex, ey * ey)));
    if (!(f32(best->w) > dist)) return false;
    best->w = dist;
    best->x = cx;
    best->y = cy;
    best->z = cz;
    dir->w = dw;
    dir->x = dx;
    dir->y = dy;
    dir->z = dz;
    return true;
}

// The bones below joint, depth levels deep; returns the parent joint of the closest bone found, -1 if none.
// @gow1 001613e0 @gow2 00256e7c
s32 model_bones_closest_down(Model* m, Vec4 p, u32 joint, s32 depth, Vec4* best, Vec4* dir) {
    JointDef* joints = m->joints;
    s32 child = s16(joints[joint].child);
    if (depth < 1 || child == -1) return -1;
    s32 found = -1;
    do {
        if (model_bone_closest(m, p, child, joint, best, dir)) found = s32(joint);
        s32 r = model_bones_closest_down(m, p, child, depth - 1, best, dir);
        if (r != -1) found = r;
        child = s16(m->joints.get()[child].sibling);
    } while (child != -1);
    return found;
}

// The bone nearest to p around joint: up to depth bones towards the root, then depth levels below it.
// @gow1 001618f0 @gow2 00257344
s32 model_bones_closest(Model* m, Vec4 p, u32 joint, s32 depth, Vec4* best, Vec4* dir) {
    best->w = 1e32f;
    best->x = p.x;
    best->y = p.y;
    best->z = p.z;
    s32 found = s32(joint);
    if (depth >= 0 && u16(m->root_joint) != joint) {
        s32 left = depth;
        u32 cur = joint;
        for (;;) {
            s32 par = s16(m->joints.get()[cur].parent);
            if (par == -1) break;
            if (model_bone_closest(m, p, cur, u32(par), best, dir)) found = par;
            bool last = left == 0;
            left--;
            if (last || u32(u16(m->root_joint)) == u32(par)) break;
            cur = u32(par);
        }
    }
    s32 r = model_bones_closest_down(m, p, joint, depth, best, dir);
    if (r != -1) found = r;
    return found;
}

}  // namespace gowc::engine
