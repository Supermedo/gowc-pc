// SuperMedo God of War Collection PC - decompiled GOW1: model joints (see model.h).
#include "gow1/render/view.h"
#include "gow1/engine/model.h"
#include "gow1/engine/model_obj.h"
#include "gow1/engine/world_level.h"

#include <bit>
#include <cmath>

#include "gow1/mem/heap.h"

// not decompiled yet
extern "C" {
}

namespace gowc::engine {

namespace {
inline f32 fmadd(f32 a, f32 b, f32 c) { return std::fma(a, b, c); }   // PPU fmadds: one rounding
inline f32 fmsub(f32 a, f32 b, f32 c) { return std::fma(a, b, -c); }  // fmsubs
inline Vec4& row(Mat4& m, int r) { return reinterpret_cast<Vec4*>(m.m)[r]; }
inline const Vec4& row(const Mat4& m, int r) { return reinterpret_cast<const Vec4*>(m.m)[r]; }
}  // namespace

// @gow1 001622bc @gow1 001624dc
void model_construct(Model* m, Instance* owner, const ModelDef* def) {
    for (int i = 0; i < 16; i++) m->root.m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
    m->owner = owner;
    m->def = def;
    m->joints = def->joints;
    m->num_joints = u16(u32(def->num_joints));
    m->local_joints = static_cast<Mat4*>(
        mem::heap_alloc(mem::heap_current(), (u32(def->num_joints) & 0x3ffffff) << 6, 0x40));
    m->joint_flags = nullptr;
    u32 n = u16(m->num_joints);
    if (u32(m->def->flags) & 1) {
        m->joint_flags = static_cast<be<u32>*>(
            mem::heap_alloc(mem::heap_current(), (u32(m->def->num_joints) & 0x3fffffff) << 2, 8));
        n = u16(m->num_joints);
        for (u32 i = 0; i < u16(m->num_joints); i++) {
            m->joint_flags.get()[i] = 1;
            n = u16(m->num_joints);
        }
    }
    m->root_joint = u16(u32(m->def->root_joint));
    u8* skel = m->def->skel;
    m->skel = skel;
    m->angles = reinterpret_cast<Vec4*>(skel + u32(*reinterpret_cast<be<u32>*>(skel + 0x24)));
    m->scale = reinterpret_cast<Vec4*>(skel + u32(*reinterpret_cast<be<u32>*>(skel + 0x28)));
    m->pos = reinterpret_cast<Vec4*>(skel + u32(*reinterpret_cast<be<u32>*>(skel + 0x20)));
    m->stamp = 0;
    m->_9c = skel + u32(*reinterpret_cast<be<u32>*>(skel + 0x2c));
    if (n > 0x100) n = 0x100;
    u16 words = u16(((n - 1) >> 5) + 1);
    m->num_visible_words = words;
    for (u32 i = 0; i < words; i++) m->joint_visible[i] = 0xffffffff;
    m->flags = 0;
    m->anim = nullptr;
    m->world_joints = nullptr;
}

// Per-joint flags (all 1) from the owner's level heap.
// @gow1 001621dc
void model_alloc_joint_flags(Model* m) {
    ObjClass* c = g_006cffd0[kClassInstance];
    u8* level = static_cast<u8*>(c->vt->slot_50(c, m->owner));
    mem::heap_push(*reinterpret_cast<bep<mem::Heap>*>(reinterpret_cast<bep<u8>*>(level + 0x88)->get() + 0x74));
    u32 n = u32(m->def->num_joints);
    m->joint_flags = static_cast<be<u32>*>(mem::heap_alloc(mem::heap_current(), (n & 0x3fffffff) << 2, 8));
    mem::heap_pop();
    for (u32 i = 0; i < u16(m->num_joints); i++) m->joint_flags.get()[i] = 1;
}

// instance_joint_matrix 0x159708: moved to src/engine/engine/object.cpp (GOW2 0x24d900 is the same
// code with Model's GOW2 layout)

// @gow1 00161580 @gow1 001615f0
void model_free(Model* m) {
    if (m->world_joints) mem::free(m->world_joints);
    if (m->joint_flags) mem::free(m->joint_flags);
    if (m->local_joints) mem::free(m->local_joints);
}

// index of the joint with this id, -1 if none
// @gow1 00161660
s32 model_find_joint(Model* m, u32 id) {
    const be<u32>* ids = m->def->joint_ids;
    u32 n = u16(m->num_joints);
    for (u32 i = 0; i < n; i++)
        if (u32(ids[i]) == id) return s32(i);
    return -1;
}

// Back to the bind pose: from the skeleton, or for a single-joint model from its angles/pos/scale.
// model_reset_pose (0x1616c0) moved to src/engine/engine/model_pose.cpp (GOW2 0x2570fc is the same code with Model's GOW2 layout)
void model_reset_pose(Model* m);

// @gow1 00161ab0
void model_set_joint_flag(Model* m, u32 joint, u32 value) { m->joint_flags.get()[joint] = value; }

// The data of the first non-empty segment of an animation resource (frame 0); null for compressed ones.
// The resource lists its segments by offset (+0x18 ...); a segment holds `frames` frames (+0xc), its flags
// (+8) and per-frame data offsets (+0x30).
u8* anim_first_frame(u8* res) {
    u32 n = *reinterpret_cast<be<u16>*>(res + 0x12);
    const be<u32>* offsets = reinterpret_cast<be<u32>*>(res + 0x18);
    u32 frame = 0;
    for (u32 i = 0; i < n; i++) {
        u8* seg = res + u32(offsets[i]);
        u32 frames = *reinterpret_cast<be<u32>*>(seg + 0xc);
        if (frames > frame) {
            if (u32(*reinterpret_cast<be<u32>*>(seg + 8)) & 0x20000) return nullptr;
            return seg + u32(reinterpret_cast<be<u32>*>(seg + 0x30)[frame]);
        }
        frame -= frames;
    }
    return nullptr;
}

using C3Fn = void (*)();   // a class-3 channel/track vtable slot

// The pose channel (kind 0, vtable 0x4d4180) drives a Model's local joint matrices:
//   +0x60 the model's local joints   +0x64 joint count   +0x68 joint defs   +0x70 skeleton
//   +0x74 its own track, +0x78 that track's evaluator (slot 12)   +0x80 the model
//   +0x84 three u16[0x40] arrays (0x80 apart)   +0x204 joints / 4, rounded up
//   +0x208/+0x20c/+0x210 the model's angles / position / scale (single-joint models)
//   +0x220 three flags of the clip set (bits 12..14)   +0x224 the owner's class-15 model object
//   +0x228 per draw slot of that object (flag 0x20): its 0x14-byte entry   +0x230 0

// @gow1 00126c18  the model's slot 0 binding (model_bind_anim)
void class3_pose_channel_bind(u8* ch, Model* m) {
    auto w = [ch](u32 off) -> be<u32>& { return *reinterpret_cast<be<u32>*>(ch + off); };
    w(0x80) = addr_of(m);
    w(0x60) = addr_of(m->local_joints.get());
    const u32 n = u16(m->num_joints);
    w(0x64) = n;
    w(0x68) = addr_of(m->joints.get());
    w(0x70) = addr_of(m->skel.get());
    w(0x230) = 0;
    w(0x204) = (n * 4 >> 4) + ((n * 4 & 0xc) ? 1 : 0);
    const u32 link = addr_of(m->owner->children[child_slot(15)].get());
    w(0x224) = link ? link - 0x14 : 0;
    if (link && link != 0x14) {
        u8* mo = ptr<u8>(link - 0x14);
        const u32 count = *reinterpret_cast<be<u32>*>(mo + 0xe4);
        for (u32 i = 0; i < count; ++i) {
            u8* e = ptr<u8>(u32(ptr<be<u32>>(u32(*reinterpret_cast<be<u32>*>(mo + 0xe8)))[i]));
            if (u32(*reinterpret_cast<be<u32>*>(e + 0x20)) & 0x20) w(0x228 + i * 4) = addr_of(mo + 0x124 + i * 0x14);
        }
    }
    const u32 words = w(0x204);
    for (u32 k = 0; k < 3; ++k)
        for (u32 j = 0; j < words; ++j) *reinterpret_cast<be<u16>*>(ch + 0x84 + k * 0x80 + j * 2) = 0;
    w(0x208) = addr_of(m->angles.get());
    w(0x20c) = addr_of(m->pos.get());
    w(0x210) = addr_of(m->scale.get());
    w(0x214) = addr_of(m->_9c.get());
    const u32 f = *reinterpret_cast<be<u32>*>(ptr<u8>(u32(w(0xc))) + 8);
    w(0x220) = ((f >> 12) & 1) + ((f & 0x2000) ? 1 : 0) + ((f >> 14) & 1);
    reinterpret_cast<void (*)(u8*)>((*reinterpret_cast<bep<const C3Fn>*>(ch)).get()[3])(ch);
    if (u32(*reinterpret_cast<be<u32>*>(ptr<u8>(u32(w(0xc))) + 8)) & 1)
        reinterpret_cast<void (*)(u8*, u32)>((*reinterpret_cast<bep<const C3Fn>*>(ch)).get()[12])(ch, 1);
}

// class3_pose_channel_apply (0x127ba0) moved to src/engine/engine/class3_track.cpp (GOW2 shares it)
void class3_pose_channel_apply(u8* ch);

// @gow1 0037da44  slot 12: on (1) opens the channel's own track (slot 4) at frame 0 of its animation; off
// (0) destroys it
void class3_pose_channel_hold(u8* ch, u32 on) {
    auto& own_eval = *reinterpret_cast<be<u32>*>(ch + 0x78);
    if (!on) {
        if (u32(own_eval) == 0) return;
        own_eval = 0;
        u8* track = *reinterpret_cast<bep<u8>*>(ch + 0x74);
        reinterpret_cast<void (*)(u8*)>((*reinterpret_cast<bep<const C3Fn>*>(track)).get()[0])(track);
        class3_channel_free_track(ch, *reinterpret_cast<bep<u8>*>(ch + 0x74));
        return;
    }
    if (u32(own_eval) != 0) return;
    auto* track = reinterpret_cast<u8* (*)(u8*, u32)>((*reinterpret_cast<bep<const C3Fn>*>(ch)).get()[4])(ch, 0);
    *reinterpret_cast<bep<u8>*>(ch + 0x74) = track;
    u8* data = anim_first_frame(*reinterpret_cast<bep<u8>*>(ch + 0xc));
    own_eval = addr_of(class3_track_bind_frame(track, data, 0));
}

// Binds the animation player's channels to this model. Channels of kind 0 bind to the joints; kind 6
// channels (joint flags) get the flag array and start at frame 0.
// @gow1 00161ac8
void model_bind_anim(Model* m, Obj* anim) {
    m->anim = anim;
    u32 head = addr_of(anim) + 0x20;
    u32 link = *ptr<be<u32>>(head);
    if (link == head) {
        m->flags = u16(m->flags) | 1;
        return;
    }
    bool drives_pose = false;
    do {
        u8* ch = link ? ptr<u8>(link - 4) : nullptr;
        u32 kind = *reinterpret_cast<be<u32>*>(ch + 0x2c);
        if (kind == 0) {
            drives_pose = true;
            class3_pose_channel_bind(ch, m);
        } else if (kind == 6 && m->joint_flags) {
            u32 count = u16(m->num_joints);
            **reinterpret_cast<bep<be<u32>>*>(ch + 0x60) = addr_of(m->joint_flags.get());
            **reinterpret_cast<bep<be<u32>>*>(ch + 0x64) = count;
            u8* data = anim_first_frame(*reinterpret_cast<bep<u8>*>(ch + 0xc));
            void* track = class3_channel_open_track(ch, data, 2);
            vcall<void>(track, 3);
            u32 a = *reinterpret_cast<be<u32>*>(ch + 0x18);
            u8* t = a ? ptr<u8>(a - 4) : nullptr;
            u32 b = *reinterpret_cast<be<u32>*>(t + 0xc);
            void* clock = b ? ptr<u8>(b - 4) : nullptr;
            vcall<void>(clock, 2, -0.166667f, 0.0f);
        }
        link = *ptr<be<u32>>(link);
    } while (link != head);
    u16 f = m->flags;
    m->flags = f | 1;
    if (drives_pose) m->flags = f | 3;
}

// model_joint_world (0x161d3c): moved to src/engine/engine/model_pose.cpp

// joint_fix_scale (0x161f58 / GOW2 0x2577c0) moved to src/engine/engine/model_joints.cpp

// World joint matrices from the local ones, parents before children, starting below the root (out[0]).
// A joint is visible when there are no joint flags, or its parent is visible and its flag is set.
// @gow1 0016376c
void model_skin(Model* m, Mat4* out, const Mat4* root) {
    JointDef* joints = m->joints;
    Mat4* local = m->local_joints;
    be<u32>* jflags = m->joint_flags;
    out[0] = *root;
    s32 first = s16(joints[0].child);
    s32 n = u16(m->num_joints);
    if (first < 0 || first >= n) return;
    for (s32 j = first; j < n; j++) {
        s32 p = s16(joints[j].parent);
        const Mat4& P = out[p];
        const Mat4& L = local[j];
        Mat4 w;
        for (int r = 0; r < 4; r++) {
            f32 l0 = L.m[r * 4], l1 = L.m[r * 4 + 1], l2 = L.m[r * 4 + 2], l3 = L.m[r * 4 + 3];
            for (int c = 0; c < 4; c++) {
                f32 v = l1 * f32(P.m[4 + c]);
                v = fmadd(l0, P.m[c], v);
                v = fmadd(l2, P.m[8 + c], v);
                w.m[r * 4 + c] = fmadd(l3, P.m[12 + c], v);
            }
        }
        u32 f = joints[j].flags;
        if (f & (kJointFixOrtho | kJointFixUniform)) joint_fix_scale(&row(w, 0), &row(w, 1), &row(w, 2), &row(w, 3), f);
        out[j] = w;
        if (!jflags || (model_joint_is_visible(m, p) && u32(jflags[j]) != 0))
            m->joint_visible[j >> 5] = u32(m->joint_visible[j >> 5]) | (1u << (j & 31));
    }
}

// joint_mul, SkinBits and draw_joints (the four joint draws below) moved to src/engine/engine/model_joints.cpp
// (joint_mul is declared in model.h)

// model_world_joints_from (0x162cd4, GOW2 0x25ac38) moved to src/engine/engine/model_joints.cpp

// model_draw_joints / _flagged / _blend / _blend_flagged (0x1631bc / 0x1626fc / 0x164e40 / 0x164010; GOW2 0x25b120 /
// 0x25a660 / 0x259888 / 0x258a58) moved to src/engine/engine/model_joints.cpp

// @gow1 00163d48
void model_update(Model* m, u64 stamp) {
    Instance* owner = m->owner;
    if (!m->world_joints) {
        ObjClass* c = g_006cffd0[kClassInstance];
        u8* x = static_cast<u8*>(c->vt->slot_50(c, owner));
        mem::heap_push(*reinterpret_cast<bep<mem::Heap>*>(reinterpret_cast<bep<u8>*>(x + 0x88)->get() + 0x74));
        u32 n = u16(m->num_joints);
        m->world_joints = static_cast<Mat4*>(mem::heap_alloc(mem::heap_current(), n << 6, 0x10));
        mem::heap_pop();
    }
    const Mat4* parent = &owner->local;
    if (s16(owner->joint) != kJointNone) {
        if (u64(owner->stamp) != u64(g_xform_stamp)) node_update_world(owner, g_xform_stamp);
        parent = &owner->world;
    }
    if (u64(owner->stamp) <= u64(m->stamp)) return;
    Mat4 r;
    gowc::render::mat4_mul(&r, model_root_matrix(m), parent);
    if (u16(m->num_visible_words) != 0)
        for (u32 i = 0; i < u16(m->num_visible_words); i++) m->joint_visible[i] = 0;
    u32 rj = u16(m->root_joint);
    m->joint_visible[rj >> 5] = u32(m->joint_visible[rj >> 5]) | (1u << (rj & 31));
    if (s16(m->joints.get()[rj].child) < 0) {
        m->world_joints.get()[rj] = r;
        m->stamp = stamp;
    } else {
        model_skin(m, m->world_joints, &r);
        m->stamp = stamp;
    }
}

// model_bone_closest (GOW1 0x161230 / GOW2 0x256ccc), model_bones_closest_down (0x1613e0 / 0x256e7c) and
// model_bones_closest (0x1618f0 / 0x257344) moved to src/engine/engine/model_bones.cpp

}  // namespace gowc::engine
