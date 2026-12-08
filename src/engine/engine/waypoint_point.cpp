// SuperMedo God of War Collection PC - a waypoint's point as a world position, shared by GOW1 and GOW2 (moved from
// src/gow1/engine/level_sets.cpp; GOW2's 0x2bd934 is the same code over GOW2's Model layout).
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/model.h"
#include "gow1/engine/object.h"

namespace gowc::engine {
// @gow1 001d14e4 @gow2 002bd934  a waypoint's point (0x18-byte entries at +0x24, xyz) as a world position (w 1): for a
// moving waypoint (its def's +0x20 +8 set) on an instance with a model, through the model's root (its
// root joint's matrix when the skeleton's +0x18 is negative) and then the instance's world matrix (its
// local one when it follows no joint)
Vec4* waypoint_point(Vec4* out, const u8* wp, u16 i) {
    auto word = [](const u8* p, u32 off) { return u32(*reinterpret_cast<const be<u32>*>(p + off)); };
    const auto* pt = reinterpret_cast<const be<f32>*>(ptr<u8>(word(wp, 0x24)) + u32(i) * 0x18);
    const f32 x = pt[0], y = pt[1], z = pt[2];
    out->z = z;
    out->w = 1.0f;
    out->x = x;
    out->y = y;
    if (word(ptr<u8>(word(wp, 0x20)), 8) == 0) return out;
    auto* in = ptr<Instance>(word(wp, 0x18));
    if (!in) return out;
    Model* m = in->model.get();
    if (!m) return out;
    const be<f32>* r = m->root.m;
    if (s32(*reinterpret_cast<const be<s32>*>(m->skel.get() + 0x18)) < 0)
        r = m->local_joints.get()[u16(m->root_joint)].m;
    const f32 w0 = z * r[11] + x * r[3] + y * r[7] + r[15];
    const f32 a0 = z * r[8] + x * r[0] + y * r[4] + r[12];
    const f32 a1 = z * r[9] + x * r[1] + y * r[5] + r[13];
    const f32 a2 = z * r[10] + x * r[2] + y * r[6] + r[14];
    const be<f32>* n = in->local.m;
    if (s16(in->joint) != -1) {
        if (u64(in->stamp) != u64(g_xform_stamp)) node_update_world(in, g_xform_stamp);
        n = in->world.m;
    }
    out->x = w0 * n[12] + (a2 * n[8] + (a0 * n[0] + a1 * n[4]));
    out->y = w0 * n[13] + (a2 * n[9] + (a0 * n[1] + a1 * n[5]));
    out->z = w0 * n[14] + (a2 * n[10] + (a0 * n[2] + a1 * n[6]));
    out->w = w0 * n[15] + (a2 * n[11] + (a0 * n[3] + a1 * n[7]));
    return out;
}
}  // namespace gowc::engine
