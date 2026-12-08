// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: the look-at joint turn. Moved here from src/gow1/rope/bar_soldier.cpp (the body of creature_aim_joint 0x87d5c after the target lookup); GOW2's
// 0x6ce10 (src/gow2/game/creature_aim2.cpp) is the same code with its own fields (blend +0x288, joint +0x27c, the tilt /
// turn limit in radians at +0x280 / +0x284, the target's point in slot 32) and its own vec_turn_within 0x6cb24. The Model
// layout differences are in gow1/engine/model.h (GOWC_PICK).
#include "engine/game/aim_joint.h"

#include <cmath>

#include "gow1/core/quat.h"
#include "gow1/engine/model_obj.h"
#include "gow1/engine/object.h"
#include "gow1/render/view.h"

namespace gowc::engine {

// inline in GOW1 creature_aim_joint 0x87d5c and GOW2 0x6ce10: the joint's world frame (row 0's scale taken off),
// tilted back by `tilt_angle` about x, turns its forward row towards the target by at most `max_turn`; the local matrix
// becomes the slerp (by `blend`) from the current orientation to that one, scaled again and put back under the parent.
// The model's world joints go stale (stamp 0, a new transform stamp).
void aim_joint_turn(Model* m, s32 jb, void* target, u32 point_slot, f32 tilt_angle, f32 max_turn, f32 blend,
                    AimTurnFn turn) {
    const s32 parent = s16(m->joints.get()[jb].parent);
    Mat4 pw;
    if (u64(m->stamp) == u64(g_xform_stamp)) pw = m->world_joints.get()[parent];
    else model_joint_world(&pw, m, parent);
    Mat4& local = m->local_joints.get()[jb];
    Mat4 w;
    render::mat4_mul(&w, &local, &pw);
    const f32 scale = std::sqrt(std::fmaf(f32(w.m[2]), w.m[2], std::fmaf(f32(w.m[0]), w.m[0], f32(w.m[1]) * f32(w.m[1]))));
    {
        Mat4 o;
        mat4_orthonormalize(&o, &w);
        w = o;
    }
    Mat4 tilt;
    mat_from_angles(tilt_angle, 0.0f, 0.0f, &tilt);
    Vec4 tp;
    using AimFn = Vec4* (*)(Vec4*, void*, u32);
    reinterpret_cast<AimFn>(static_cast<bep<void* const>*>(target)->get()[point_slot])(&tp, target, 0);
    Mat4 itilt;
    render::mat4_inverse_affine(&itilt, &tilt);
    Mat4 aw;
    render::mat4_mul(&aw, &itilt, &w);
    const f32 dy = f32(w.m[13]) - f32(tp.y);
    const f32 dx = f32(w.m[12]) - f32(tp.x);
    const f32 dz = f32(w.m[14]) - f32(tp.z);
    const f32 ux = aw.m[4], uy = aw.m[5], uz = aw.m[6];
    f32 nx = dx, ny = dy, nz = dz;
    const f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
    if (len != 0.0f) {
        const f32 inv = 1.0f / len;
        nz = dz * inv;
        nx = dx * inv;
        ny = dy * inv;
    }
    Vec4 f;
    turn(max_turn, &f,
                    Vec4{aw.m[8], aw.m[9], aw.m[10], aw.m[11]}, Vec4{nx, ny, nz, f32(w.m[15]) - f32(tp.w)});
    const f32 fx = f.x, fy = f.y, fz = f.z;
    // the frame: right = forward x the tilted up row, up = forward x right
    const f32 c10 = std::fmaf(fx, uz, -(fz * ux));
    const f32 c11 = std::fmaf(fz, uy, -(fy * uz));
    const f32 c12 = std::fmaf(fy, ux, -(fx * uy));
    f32 ry = c10, rx = c11, rz = c12;
    const f32 rl = std::sqrt(std::fmaf(c12, c12, std::fmaf(c11, c11, c10 * c10)));
    if (rl != 0.0f) {
        const f32 inv = 1.0f / rl;
        rz = c12 * inv;
        rx = c11 * inv;
        ry = c10 * inv;
    }
    Mat4 frame;
    frame.m[0] = rx;
    frame.m[1] = ry;
    frame.m[2] = rz;
    frame.m[3] = 0.0f;
    frame.m[4] = std::fmaf(fy, rz, -(fz * ry));
    frame.m[5] = std::fmaf(fz, rx, -(fx * rz));
    frame.m[6] = std::fmaf(fx, ry, -(fy * rx));
    frame.m[7] = 0.0f;
    frame.m[8] = f.x;
    frame.m[9] = f.y;
    frame.m[10] = f.z;
    frame.m[11] = f.w;
    frame.m[12] = 0.0f;
    frame.m[13] = 0.0f;
    frame.m[14] = 0.0f;
    frame.m[15] = 1.0f;
    Mat4 b;
    render::mat4_mul(&b, &tilt, &frame);
    be<f32> q2[4], q1[4], q[4];
    math::mat3_to_quat(q2, b.m);
    math::mat3_to_quat(q1, w.m);
    math::quat_slerp(blend, 0.0f, q, q1, q2);
    const f32 x = q[0], y = q[1], z = q[2], qw = q[3];
    const f32 x2 = x + x, y2 = y + y, z2 = z + z;
    const f32 xx = x2 * x, yy = y2 * y, zz = z2 * z;
    const f32 xw = x2 * qw, zw = z2 * qw, zx = z2 * x, yw = y2 * qw, zy = z2 * y, yx = y2 * x;
    Mat4 r;
    r.m[0] = (1.0f - (zz + yy)) * scale;
    r.m[1] = scale * (zw + yx);
    r.m[2] = scale * (zx - yw);
    r.m[3] = 0.0f;
    r.m[4] = (yx - zw) * scale;
    r.m[5] = scale * (1.0f - (zz + xx));
    r.m[6] = scale * (zy + xw);
    r.m[7] = 0.0f;
    r.m[8] = (zx + yw) * scale;
    r.m[9] = scale * (zy - xw);
    r.m[10] = scale * (1.0f - (yy + xx));
    r.m[11] = 0.0f;
    r.m[12] = w.m[12];
    r.m[13] = w.m[13];
    r.m[14] = w.m[14];
    r.m[15] = w.m[15];
    Mat4 ipw;
    render::mat4_inverse_affine(&ipw, &pw);
    Mat4 l;
    render::mat4_mul(&l, &r, &ipw);
    local = l;
    g_xform_stamp = u64(g_xform_stamp) + 1;
    m->stamp = 0;
}

}  // namespace gowc::engine
