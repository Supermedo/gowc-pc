// SuperMedo God of War Collection PC - decompiled GOW2: the frames of the aura's effects (blades2.cpp has their layout and
// constructors). The tHand frame 0xd1d1c puts the attachment on the joint its mode picks (or hands the joint's matrix
// back) and sweeps the attachment against the world while its owner's moves hurt; the tChained frame 0xdc370 (GOW1
// blade_fx_frame 0xc7d0c reworked) turns the blade toward that matrix, tests it against the world, carries the
// attachment there and draws the chain (src/engine/game/blade_chain.cpp, shared with GOW1).
//
// tChained fields this file adds to blades2.cpp's map: +0x84..+0xc3 the matrix the blade turns toward, +0xc4..+0xd0 the
// chain's end direction (kept while flag 0x80000), +0xd4..+0xe0 how far the level pushed the blade back, +0xe4 the
// ground plane (normal, d), +0xf4 where the chain's shadow is cast from, +0x10c / +0x110 the turn / move rates (1: all
// of it in a 60th of a second), +0x114 seconds since the blade last struck. tHand: +0x34 the spark's object handle,
// +0x38 its sound, +0x3c the spark's effect (name hash), +0x40 the frame it last sparked.
// Flags (+0x1c): bit 0 the look being changed (no chain), 4 keep the mode, 0x10 running this frame, 0x10000 swung
// (d5004), 0x20000 the chain drawn, 0x40000 its shadow, 0x80000 easing in (cleared at the end of the frame).
#include <bit>
#include <cmath>
#include <cstring>
#include <initializer_list>

#include "engine/game/blade_chain.h"
#include "gow1/core/quat.h"
#include "gow1/engine/light.h"
#include "gow1/engine/model.h"
#include "gow1/engine/model_obj.h"
#include "gow1/engine/object.h"
#include "gow1/engine/trail.h"
#include "gow1/render/video.h"
#include "gow1/render/view.h"
#include "gow1/render/vu_batch.h"
#include "gow2/engine/coll2.h"
#include "gow2/game/follow_cam2.h"

extern "C" {
extern gowc::be<gowc::u32> g_00576790;   // the "GBL_Global" block (+0x90 the swing rate, +0x9c.. the chain tweaks)
extern gowc::be<gowc::u32> g_00577968;   // the player (nonzero: the god blades may be worn)
extern gowc::be<gowc::u32> g_00577658;   // the hero state flags (0x200: the god blades)
extern gowc::be<gowc::u32> g_00576730;   // a tweak block (+4: the hero level row)
extern gowc::be<gowc::u32> g_00577518;   // the object handle table (GOW1 0x53a6b4)
extern gowc::be<gowc::u32> g_006b9ce8;   // the default (collision) level
extern gowc::be<gowc::u32> g_0057685c;   // a material's effect value's offset
extern gowc::be<gowc::u32> g_007eec74[]; // the instances' child-list slots by class
extern gowc::u8 g_005775b8[0x3b4];       // the hero state (+0x89 the blades' level, +0x8a magic)
extern gowc::u8 g_0056bc90[0x30];        // the player vars (+0x28 a distance)
extern gowc::u8 g_0058b9e4[0x40];        // two matrices the chain starts from (identity; blades2.cpp)
extern gowc::u8 g_0058ba24[0x40];
}

namespace gowc::engine {
void* find_named_hash2(u32 hash, u8* level);                 // 0x232f44 (named_find.cpp)
void c26_obj_stop_sound2(void* emitter, u32 sound);          // 0x2a35b0 (c26_server2.cpp)
f32 obj_time_rate2(ObjHdr* o, s32 group);                    // 0x24be88 (class3_track2.cpp)
void class3_pose_joint_matrix2(Mat4* out, u8* e, s32 j);     // 0x21fa9c (class3_track2.cpp)
void trail_set_color2(Trail* t, f32 r, f32 g, f32 b, f32 a);   // 0x23be78 (trail2.cpp)
}  // namespace gowc::engine
namespace gowc::math {
void quat_slerp2(f32 t, f32 spins, be<f32>* out, const be<f32>* a, be<f32>* b);   // 0x2b77e0 (core/quat.cpp)
}

namespace gowc::game {
be<u32>* creature_mfx_effect2(be<u32>* out, void* entry, engine::Vec4 pos, engine::Vec4 up, u32 set,
                              engine::Instance* parent, s32 joint);   // 0xb9ee0 (creature_fx2.cpp)
u32 creature_mfx_sound2(void* entry, u32 set, u32 emitter);          // 0xb9e4c (creature_fx2.cpp)
s32 combat_contact2(u8* victim, u32 material, u16 joint, u8* attacker, s32 kind, u16 attacker_joint, CollHit2* hit,
                    s32 tied);   // 0xedd40 (combat_contact2.cpp)
void chained_halt2(u8* e);   // 0xd5c9c (blades2.cpp)
void chained_stop2(u8* e);   // 0xd5db0 (blades2.cpp)

namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
be<f32>& f(void* base, u32 off) { return at<be<f32>>(base, off); }
be<s16>& h16(void* base, u32 off) { return at<be<s16>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }
u8* owner_of(u8* h) { return p8(w(p8(w(h, 8)), 0x10)); }
engine::Instance* owner_instance(u8* h) { return ptr<engine::Instance>(u32(w(owner_of(h), 4))); }
engine::Model* owner_model(u8* h) { return owner_instance(h)->model.get(); }
engine::ObjClass* class_of(const void* o) {
    return engine::class_by_type(u16(*reinterpret_cast<const be<u16>*>(static_cast<const u8*>(o) + 2)));
}
bool obj_active(const void* o) { return (u16(at<be<u16>>(const_cast<void*>(o), 4)) & engine::kObjStateActive) != 0; }
using V4 = engine::ChainV4;
engine::Vec4 vec(const V4& v) { return {v.x, v.y, v.z, v.w}; }
V4 row(const engine::Mat4* m, int r) { return {m->m[r * 4], m->m[r * 4 + 1], m->m[r * 4 + 2], m->m[r * 4 + 3]}; }
f32 len3(f32 x, f32 y, f32 z) { return engine::chain_len3(x, y, z); }
// the model brought up to date, then a joint's world matrix
const engine::Mat4* joint_world(engine::Model* m, s16 joint) {
    if (u64(m->stamp) != u64(engine::g_xform_stamp)) engine::model_update(m, engine::g_xform_stamp);
    return &m->world_joints.get()[joint];
}
// a node's world matrix (its local one when it hangs on nothing)
const engine::Mat4* node_matrix(engine::Instance* in) {
    auto* n = reinterpret_cast<engine::WorldNode*>(in);
    if (s16(n->joint) == engine::kJointNone) return &n->local;
    if (u64(n->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(n, engine::g_xform_stamp);
    return &n->world;
}
// a GBL table (its word holds the self-relative offset << 12; 0: address 0)
u8* gbl_table(u32 off) {
    const u32 field = u32(g_00576790) + off;
    const s32 v = s32(u32(w(p8(field), 0)));
    return v ? p8(u32(v >> 12) + field) : nullptr;
}
bool god_blades() { return u32(g_00577968) != 0 && (u32(g_00577658) & 0x200); }
// the blade's length past the chain's end: the hero level's row (0x24 a row) of GBL table +0xc0, +0x1c with the god
// blades, else +0x18
f32 blade_reach2() {
    u8* row = gbl_table(0xc0) + u32(w(p8(u32(g_00576730)), 4)) * 0x24;
    return f(row, god_blades() ? 0x1c : 0x18);
}
// the collision query's fields (GOW2 0x6b9cec)
void query_set(u32 head, u32 mask, u32 flags, u32 instance) {
    CollQuery2& q = coll_query2();
    q._00 = head;
    q.mask = mask;
    q.report = nullptr;
    q.flags = flags;
    q._10[0] = 0;
    q._10[1] = instance;
    q._10[2] = 0;
    q.data = 0;
    q._20 = 0;
}
// a half float as the PS3 widens it (hit_volume2.cpp's half2)
f32 half2(u16 h) {
    const u32 bits = (u32(h & 0x8000) << 16) | (u32(h & 0x7fff) << 13);
    return std::bit_cast<f32>(bits) / std::bit_cast<f32>(0x07800000u);
}
// fctiwz: toward zero, saturating (NaN the most negative)
s32 to_int(f32 v) {
    if (!(v == v)) return s32(0x80000000u);
    if (v >= 2147483648.0f) return 0x7fffffff;
    if (v <= -2147483648.0f) return s32(0x80000000u);
    return s32(v);
}
// x <= 0 (or NaN at the low test): lo; else at most 1
f32 clamp_up1(f32 x) { return x < 1.0f ? x : 1.0f; }
}  // namespace

// ---- the owner's moves (the hit volume set, +0x1c0 of a creature: hit_volume2.cpp)

// @gow2 000e600c  a move's hit entry at time t (+0 / +2 its start / end as half floats): the hit's index (1 + how far
// into the entry, of +0x1a steps) when the entry's type (+0x18) matches `kind`: types up to 0x1f are a kind
// themselves (only with `tied` 0); 0x20 / 0x23 kinds 2-3, 0x21 / 0x24 kinds 4-5, 0x22 / 0x25 kinds 6-7, 0x26 kind 1
// (0x20..0x22 only with `tied` 0, 0x23..0x26 only with it); 0 otherwise
s32 move_entry_hit2(const u8* entry, f32 t, s32 kind, s32 tied) {
    const f32 s = half2(at<be<u16>>(const_cast<u8*>(entry), 0));
    if (!(s < t || s == t)) return 0;
    const f32 e = half2(at<be<u16>>(const_cast<u8*>(entry), 2));
    if (!(e > t || e == t)) return 0;
    const s32 cnt = s8(entry[0x1a]);
    s32 n = to_int(f32(cnt) * (t - s) / (e - s)) + 1;
    if (n > cnt) n = cnt;
    const u32 type = entry[0x18];
    if (tied != 0) {
        if (type <= 0x22) return 0;
    } else {
        if (type > 0x22) return 0;
        if (type <= 0x1f) return s32(type) == kind ? n : 0;
    }
    switch (type - 0x20) {
    case 0:
    case 3: return u32(kind - 2) <= 1 ? n : 0;
    case 1:
    case 4: return u32(kind - 4) <= 1 ? n : 0;
    case 2:
    case 5: return u32(kind - 6) <= 1 ? n : 0;
    case 6: return kind == 1 ? n : 0;
    default: return 0;
    }
}

// @gow2 000e3b80  the set's animation rate: its creature's listener (+0x1b0) slot 2
f32 hv_anim_rate2(u8* hv) {
    u8* listener = p8(w(p8(w(hv, 0x30)), 0x1b0));
    return engine::vcall<f32>(listener, 2, 0u);
}

// @gow2 000e7e3c  does one of the set's active moves (+0xa8) hit as `kind` now: each move's time (its animation's
// +0xc over its clip's length, 0..1) against its entries (move data +0x14: a self-relative list << 12, the count in
// the low 12 bits); with `out` the hit's rate (entry +0x16, a half float) times the set's animation rate is put there
s32 hv_move_hits2(u8* hv, s32 kind, be<f32>* out) {
    u8* head = hv + 0xa8;
    for (u8* n = p8(w(head, 0)); n != head; n = p8(w(n, 0))) {
        u8* m = p8(w(n, 8));
        u8* ev = p8(w(m, 4));
        f32 len = 0.0f;
        if (const u32 clip = w(ev, 0x3c)) len = f(p8(clip), 0x14);
        f32 t = f32(f(ev, 0xc)) / len;
        t = t <= 0.0f ? 0.0f : clamp_up1(t);
        u8* data = p8(w(m, 0x6c));
        const u32 lw = addr_of(data) + 0x14;
        const s32 cnt = s32(u32(w(data, 0x14)) & 0xfff);
        for (s32 i = 0; i < cnt; ++i) {
            const s32 packed = s32(u32(w(p8(lw), 0)));
            const u32 list = packed != 0 ? u32(packed >> 12) + lw : 0u;
            const u32 e = list + u32(i) * 4;
            const u32 r = w(p8(e), 0);
            const u32 entry = r != 0 ? r + e : 0u;
            if (move_entry_hit2(p8(entry), t, kind, 0) == 0) continue;
            if (out) {
                const f32 rate = half2(at<be<u16>>(p8(entry), 0x16));
                *out = rate * hv_anim_rate2(hv);
            }
            return 1;
        }
    }
    return 0;
}

// ---- tHand

// @gow2 000d02b0  the mode by the joints' matrices (+0x10 / +0x12 / +0x14): kept while the move that owns the owner's
// animation has its data's flag 2 (+4) or the hand's flag 4 is set; otherwise 2 when joint 2 is the record's +0x10 x 16
// or more from both others, else the nearer of 0 / 1. Flag 4 is cleared.
s32 hand_pick_mode2(u8* h, const engine::Mat4* mats) {
    s32 mode = h16(h, 0x16);
    const u32 owning = w(p8(w(owner_of(h), 0x1c0)), 0xb0);
    const bool keep = (owning != 0 && (p8(w(p8(owning), 0x6c))[4] & 2)) || (u32(w(h, 0x1c)) & 4);
    if (!keep) {
        const engine::Mat4& m0 = mats[0];
        const engine::Mat4& m1 = mats[1];
        const engine::Mat4& m2 = mats[2];
        const f32 d1 = len3(f32(m2.m[12]) - f32(m1.m[12]), f32(m2.m[13]) - f32(m1.m[13]), f32(m2.m[14]) - f32(m1.m[14]));
        const f32 d0 = len3(f32(m2.m[12]) - f32(m0.m[12]), f32(m2.m[13]) - f32(m0.m[13]), f32(m2.m[14]) - f32(m0.m[14]));
        const f32 apart = f32(f(p8(w(h, 4)), 0x10)) * 16.0f;
        if (!(d1 >= d0)) mode = !(d1 >= apart) ? 1 : 2;
        else mode = d0 < apart ? 0 : 2;
    }
    w(h, 0x1c) = u32(w(h, 0x1c)) & ~4u;
    return mode;
}

// @gow2 000d0400  (GOW1 weapon_slot_release_extras 0xbd2d8) the spark's object let go (flagged 2) and its sound stopped
void hand_release_extras2(u8* h) {
    const u32 hd = w(h, 0x34);
    u8* e = p8(u32(g_00577518) + 8 + (hd & 0x1ff) * 12);
    if (u32(w(e, 0)) == hd) {
        if (u8* o = p8(w(e, 8))) {
            w(o, 4) = u32(w(o, 4)) | 2u;
            w(h, 0x34) = 0u;
        }
    }
    if (const u32 snd = w(h, 0x38)) {
        engine::c26_obj_stop_sound2(p8(w(owner_of(h), 0x1a0)), snd);
        w(h, 0x38) = 0u;
    }
}

// @gow2 000d04b0  (GOW1 weapon_slot_idle 0xbd384) ... once the spark has not been renewed for 2 frames
void hand_idle2(u8* h) {
    if (u32(render::g_video.frame) - u32(w(h, 0x40)) <= 1) return;
    hand_release_extras2(h);
}

// @gow2 000d1988  (GOW1 weapon_slot_spark 0xbd8b8, the effect named by hash) a spark where the attachment met the world:
// while the same effect is alive its instance is only turned (row 1 = dir, rows 0 / 2 square to it, row 3 = pos);
// otherwise the old one is let go and the effect `hash` started with its sound on the owner's body
void hand_spark2(u8* h, u32 hash, engine::Vec4 pos, engine::Vec4 dir, u32 group) {
    const u32 hd = w(h, 0x34);
    w(h, 0x40) = u32(render::g_video.frame);
    u8* e = p8(u32(g_00577518) + 8 + (hd & 0x1ff) * 12);
    u8* obj = u32(w(e, 0)) == hd ? p8(w(e, 8)) : nullptr;
    if (!obj || u32(w(h, 0x3c)) != hash) {
        void* fx = engine::find_named_hash2(hash, nullptr);
        hand_release_extras2(h);
        if (fx) {
            be<u32> handle;
            creature_mfx_effect2(&handle, fx, pos, dir, group, nullptr, -1);
            w(h, 0x34) = u32(handle);
            w(h, 0x38) = creature_mfx_sound2(fx, group, w(owner_of(h), 0x1a0));
        }
        w(h, 0x3c) = hash;
        return;
    }
    const f32 dx = dir.x, dy = dir.y, dz = dir.z;
    const f32 z5 = dz * 0.0f, x2 = dx * 0.0f, y4 = dy * 0.0f;
    // row 0 = dir x (0,0,1)
    f32 a0 = dy - z5, a1 = z5 - dx, a2 = x2 - y4;
    f32 len2 = std::fmaf(a2, a2, std::fmaf(a0, a0, a1 * a1));
    if (std::sqrt(len2) != 0.0f) {
        const f32 inv = 1.0f / std::sqrt(len2);
        a0 *= inv;
        a1 *= inv;
        a2 *= inv;
        len2 = std::fmaf(a2, a2, std::fmaf(a1, a1, a0 * a0));
    }
    if (len2 < 0.5f) {
        // dir x (0,1,0)
        f32 b0 = y4 - dz, b1 = z5 - x2, b2 = dx - y4;
        const f32 bl = std::sqrt(std::fmaf(b2, b2, std::fmaf(b0, b0, b1 * b1)));
        if (bl != 0.0f) {
            const f32 inv = 1.0f / bl;
            b2 *= inv;
            b0 *= inv;
            b1 *= inv;
        }
        a0 = b0;
        a1 = b1;
        a2 = b2;
    }
    // row 2 = row 0 x dir
    f32 c0 = std::fmaf(dz, a1, -(dy * a2));
    f32 c1 = std::fmaf(dx, a2, -(dz * a0));
    f32 c2 = std::fmaf(dy, a0, -(dx * a1));
    const f32 cl = std::sqrt(std::fmaf(c2, c2, std::fmaf(c0, c0, c1 * c1)));
    if (cl != 0.0f) {
        const f32 inv = 1.0f / cl;
        c2 *= inv;
        c0 *= inv;
        c1 *= inv;
    }
    auto* in = ptr<engine::Instance>(u32(w(obj, 0x10)));
    engine::Mat4& m = in->local;
    m.m[0] = a0;
    m.m[1] = a1;
    m.m[2] = a2;
    m.m[3] = 0.0f;
    m.m[4] = dir.x;
    m.m[5] = dir.y;
    m.m[6] = dir.z;
    m.m[7] = dir.w;
    m.m[8] = c0;
    m.m[9] = c1;
    m.m[10] = c2;
    m.m[11] = 0.0f;
    m.m[12] = pos.x;
    m.m[13] = pos.y;
    m.m[14] = pos.z;
    m.m[15] = pos.w;
    engine::node_touch(reinterpret_cast<engine::Node*>(in));
}

// @gow2 00221758  a joint's matrix in an animation eval's pose: the pose matrices of the joint and its parents
// (skeleton +0x6c, 16 bytes a joint, +8 the parent) multiplied up from identity
engine::Mat4* eval_joint_matrix2(engine::Mat4* out, u8* ev, s32 joint) {
    for (u32 k = 0; k < 16; ++k) out->m[k] = (k % 5 == 0) ? 1.0f : 0.0f;
    for (s32 j = joint; j >= 0; j = s16(h16(p8(u32(w(ev, 0x6c)) + u32(j) * 16), 8))) {
        engine::Mat4 jm, t;
        engine::class3_pose_joint_matrix2(&jm, ev, j);
        render::mat4_mul(&t, out, &jm);
        *out = t;
    }
    return out;
}

namespace {
// a joint's matrix for the mode pick (no joint: identity at (s, s, s, 0), s half the player vars' +0x28)
void hand_joint_mats(u8* h, engine::Mat4* mats, const engine::Mat4* (*of)(void*, s16), void* ctx) {
    for (int i = 0; i < 3; ++i) {
        const s16 j = h16(h, 0x10 + 2 * i);
        engine::Mat4& m = mats[i];
        if (j == -1) {
            for (u32 k = 0; k < 16; ++k) m.m[k] = (k % 5 == 0) ? 1.0f : 0.0f;
            const f32 s = f32(*reinterpret_cast<be<f32>*>(g_0056bc90 + 0x28)) * 0.5f;
            m.m[12] = s;
            m.m[13] = s;
            m.m[14] = s;
            m.m[15] = 0.0f;
        } else {
            m = *of(ctx, j);
        }
    }
}
}  // namespace

// @gow2 000d1d1c  (tHand slot 2) the hand's frame: the mode from the joints' world matrices; the matrix of its joint put
// in `out`, or (none) the attachment hung on that joint; the spark let go when idle; then, unless the record's kind
// (+0x15) is 8, with the attachment shown and an owner's move hitting as that kind, the attachment's row 2 from
// record +0x1c x 16 ahead to +0x18 x 16 behind its point is tested against the level, a contact sparks
void hand_frame2(u8* h, engine::Mat4* out) {
    engine::Model* model = owner_model(h);
    engine::Mat4 mats[3];
    hand_joint_mats(h, mats, [](void* m, s16 j) { return joint_world(static_cast<engine::Model*>(m), j); }, model);
    const s32 mode = hand_pick_mode2(h, mats);
    h16(h, 0x16) = s16(mode);
    if (out) {
        *out = mats[s16(mode)];
    } else {
        auto* in = ptr<engine::Instance>(u32(w(h, 0xc)));
        at<be<s16>>(in, 0x60) = h16(h, 0x10 + 2 * s16(mode));
        engine::node_touch(reinterpret_cast<engine::Node*>(in));
    }
    hand_idle2(h);
    u8* rec = p8(w(h, 4));
    auto* in = ptr<engine::Instance>(u32(w(h, 0xc)));
    const u8 kind = rec[0x15];
    if (kind == 8 || !obj_active(in)) return;
    u8* owner = owner_of(h);
    if (!hv_move_hits2(p8(w(owner, 0x1c0)), s32(s8(kind)), nullptr)) return;
    query_set(0xff9ce00fu, 0x4b130000u, 2, w(owner, 4));
    const f32 ahead = f(rec, 0x1c), behind = f(rec, 0x18);
    if (behind == 0.0f && ahead == 0.0f) return;
    const engine::Mat4 m = *node_matrix(in);
    const engine::Vec4 a{std::fmaf(ahead * f32(m.m[8]), 16.0f, f32(m.m[12])), std::fmaf(ahead * f32(m.m[9]), 16.0f, f32(m.m[13])),
                         std::fmaf(ahead * f32(m.m[10]), 16.0f, f32(m.m[14])),
                         std::fmaf(ahead * f32(m.m[11]), 16.0f, f32(m.m[15]))};
    const engine::Vec4 b{f32(m.m[12]) - behind * f32(m.m[8]) * 16.0f, f32(m.m[13]) - behind * f32(m.m[9]) * 16.0f,
                         f32(m.m[14]) - behind * f32(m.m[10]) * 16.0f, f32(m.m[15]) - behind * f32(m.m[11]) * 16.0f};
    if (!level_hit_segment2(u32(g_006b9ce8), a, b)) return;
    const CollHit2& hit = coll_hit2();
    const u32 sfx = w(p8(u32(hit.material) + u32(g_0057685c)), 0);
    const u32 group = u32(hit.shape) ? u32(w(p8(hit.shape), 0x48)) : 0u;
    hand_spark2(h, sfx, hit.point, hit.normal, group);
}

// (the vtable's slot 2: the aura passes its creature's scale, then 0)
void hand_frame_vt2(u8* h, f32 /*scale*/, u32 out) { hand_frame2(h, ptr<engine::Mat4>(out)); }

// @gow2 000d11e8  (GOW1 aura_ring_alpha 0xbdf84) ring k: each node's object takes alpha a (+0xac)
void hand_ring_alpha2(f32 a, u8* h, s32 k) {
    u8* head = p8(w(h, u32(0x20 + k * 4)));
    if (!head) return;
    for (u8* n = p8(w(head, 0)); n != head; n = p8(w(n, 0))) f(p8(w(n, 8)), 0xac) = a;
}

// ---- tChained

// @gow2 000d4fc0  a rate eased in: r / (1 - r * k), 1 once r * k reaches 1 or the result does
f32 rate_ease2(f32 r, f32 k) {
    const f32 p = r * k;
    if (p > 1.0f || p == 1.0f) return 1.0f;
    const f32 v = r / (1.0f - p);
    return v < 1.0f ? v : 1.0f;
}

// @gow2 000d5004  flag 0x10000 (swung) set
void chained_swing2(u8* e) { w(e, 0x1c) = u32(w(e, 0x1c)) | 0x10000u; }

namespace {
be<u32> g_blade_struck2;   // @gow2 0058b9cc  the sweep's report saw a contact
}

// @gow2 000d5048  (GOW1 blade_sweep_report 0xc1690) the blade's sweep met something: the contact handed to the combat
// (the query's kind, +0x1c) and noted
s32 chained_sweep_report2() {
    const CollQuery2& q = coll_query2();
    CollHit2& hit = coll_hit2();
    const u32 victim = u32(hit.shape) ? u32(w(p8(hit.shape), 0x18)) : 0u;
    combat_contact2(p8(victim), hit.material, u16(hit._30), p8(q._10[1]), s32(u32(q.data)), u16(u32(q._20)), &hit, 0);
    g_blade_struck2 = 1;
    return 0xb;
}

// @gow2 000d5324  (GOW1 blade_collide 0xc172c, the tests swapped) the blade against the world (the attachment shown): its
// light at the blade's middle, pointed from the owner; swung out (mode 2) the line from the owner to the blade's middle
// is tested, a wall on it sparks and (unless what was hit has a handle, then tested again with another filter) pulls the
// blade back (+0xd4 how far); then, while an owner's move hits as kind 2 / 3 (by the slot), the way from the attachment
// to the blade is swept in steps of at most 6.4 (contacts to the combat through 0xd5048; one resets +0x114)
void chained_collide2(u8* e, engine::Mat4* m) {
    auto* att = ptr<engine::Instance>(u32(w(e, 0xc)));
    for (u32 k = 0; k < 4; ++k) f(e, 0xd4 + 4 * k) = 0.0f;
    if (!obj_active(att)) return;
    u8* owner = owner_of(e);
    // half the blade back along its row 2 (in the PS3's x16 units)
    const V4 d{-f32(m->m[8]) * 0.5f * 16.0f, -f32(m->m[9]) * 0.5f * 16.0f, -f32(m->m[10]) * 0.5f * 16.0f,
               -f32(m->m[11]) * 0.5f * 16.0f};
    engine::Model* model = ptr<engine::Instance>(u32(w(owner, 4)))->model.get();
    const s16 pelvis = h16(e, 0x108);
    f32 pelvis_y;
    if (u64(model->stamp) == u64(engine::g_xform_stamp)) {
        pelvis_y = model->world_joints.get()[pelvis].m[13];
    } else {
        engine::Mat4 jw;
        engine::model_joint_world(&jw, model, pelvis);
        pelvis_y = jw.m[13];
    }
    const engine::Mat4* om = node_matrix(ptr<engine::Instance>(u32(w(owner, 4))));
    const V4 mid{d.x + f32(m->m[12]), d.y + f32(m->m[13]), d.z + f32(m->m[14]), d.w + f32(m->m[15])};
    const V4 from{om->m[12], pelvis_y, om->m[14], om->m[15]};
    if (auto* l = ptr<engine::Light>(u32(w(e, 0x118)))) {
        engine::light_set_pos(l, vec(mid));
        engine::light_set_dir(ptr<engine::Light>(u32(w(e, 0x118))), from.x - mid.x, from.y - mid.y, from.z - mid.z, 0.0f,
                              0.0f);
    }
    const s32 mode = h16(e, 0x16);
    if (mode != 2) return;
    const s32 kind = 2 + (h16(e, 0x18) != 0 ? 1 : 0);
    u8* hv = p8(w(owner, 0x1c0));
    const u32 level = g_006b9ce8;
    auto pull_back = [&](const engine::Vec4& p) {
        f(e, 0xd4) = f32(p.x) - mid.x;
        f(e, 0xd8) = f32(p.y) - mid.y;
        f(e, 0xdc) = f32(p.z) - mid.z;
        f(e, 0xe0) = f32(p.w) - mid.w;
        m->m[12] = f32(p.x) - d.x;
        m->m[13] = f32(p.y) - d.y;
        m->m[14] = f32(p.z) - d.z;
        m->m[15] = f32(p.w) - d.w;
    };
    query_set(0xff9ce00fu, 0x4b130000u, 2, w(owner, 4));
    if (level_hit_segment2(level, vec(from), vec(mid))) {
        const CollHit2& hit = coll_hit2();
        const u32 shape = hit.shape;
        const u32 group = shape ? u32(w(p8(shape), 0x48)) : 0u;
        const u32 sfx = w(p8(u32(hit.material) + u32(g_0057685c)), 0);
        const u32 held = shape ? u32(w(p8(shape), 0x18)) : 0u;
        if (!held || s32(u32(w(p8(held), 0xec))) < 0) {
            const engine::Vec4 p = hit.point, n = hit.normal;
            pull_back(p);
            hand_spark2(e, sfx, p, n, group);
        } else {
            // something with a handle: a spark, then the wall test again with another filter
            hand_spark2(e, sfx, hit.point, hit.normal, group);
            query_set(0x80000000u, 0x4b130000u, u32(mode), w(owner, 4));
            if (level_hit_segment2(level, vec(from), vec(mid))) pull_back(coll_hit2().point);
        }
    }
    if (!hv_move_hits2(hv, kind, nullptr)) return;
    CollQuery2& q = coll_query2();
    q._00 = 0x100003u;
    q.report = chained_sweep_report2;
    q._10[1] = w(owner, 4);
    q.data = u32(kind);
    q._20 = u32(s32(h16(e, 0x106)));
    q.mask = 0;
    q.flags = 0;
    q._10[0] = 0;
    q._10[2] = 0;
    const V4 q0{d.x + f32(att->local.m[12]), d.y + f32(att->local.m[13]), d.z + f32(att->local.m[14]),
                d.w + f32(att->local.m[15])};
    const V4 to_mid{d.x + f32(m->m[12]), d.y + f32(m->m[13]), d.z + f32(m->m[14]), d.w + f32(m->m[15])};
    const V4 dv{to_mid.x - q0.x, to_mid.y - q0.y, to_mid.z - q0.z, to_mid.w - q0.w};
    const f32 len = len3(dv.x, dv.y, dv.z);
    f32 step = 1.0f, next = 0.0f;
    g_blade_struck2 = 0;
    if (len > 6.4f) {
        step = 6.4f / len;
        next = 1.0f - step;
        if (!(next >= 0.0f)) return;
    }
    // t = 1, 1 - step, ... while the next one stays >= 0
    f32 t = 1.0f;
    for (;;) {
        const engine::Vec4 to{std::fmaf(t, dv.x, q0.x), std::fmaf(t, dv.y, q0.y), std::fmaf(t, dv.z, q0.z),
                              std::fmaf(t, dv.w, q0.w)};
        level_hit_segment2(level, vec(from), to);
        const f32 after = next - step;
        t = next;
        next = after;
        if (!(after >= 0.0f)) break;
    }
    if (u32(g_blade_struck2)) f(e, 0x114) = 0.0f;
}

// @gow2 000d5b34  (GOW1 blade_chain_show 0xc1f78) (not while the look changes) the chain's links, glow and stencil shown
void chained_show2(u8* e) {
    if (u32(w(e, 0x1c)) & 1) return;
    for (u32 off : {0x12cu, 0x134u, 0x144u}) {
        u8* b = p8(w(e, off));
        if (!obj_active(b)) {
            engine::ObjClass* c = class_of(b);
            c->vt->activate(c, reinterpret_cast<engine::ObjHdr*>(b));
        }
    }
}

// @gow2 000db234  the chain's strip: src/engine/game/blade_chain.cpp blade_chain_build on the tChained's sword trail
// batch (+0x124), shown while the trail (+0x120) is on
void chained_strip2(u8* e, const engine::BladeCurve& c, const V4& tip) {
    engine::blade_chain_build(ptr<render::VuBatch>(u32(w(e, 0x124))), (u32(w(e, 0x1c)) & 1) != 0,
                              u32(w(p8(w(e, 0x120)), 0x144)) != 0, blade_reach2(), c, tip);
}

// @gow2 000d953c  the chain's links, glow and shadow: src/engine/game/blade_chain.cpp blade_chain_draw on the tChained's
// batches, the GBL block's chain tweaks (+0x9c the segment length, +0xa0 / +0xa4 / +0xa8 the link / glow / shadow
// diameters) and the follow camera
void chained_chain_draw2(u8* e, const V4& p0, const V4& d0, const V4& p1, const V4& d1) {
    u8* gbl = p8(u32(g_00576790));
    const u32 cs = g_follow_vols2.state;   // the follow camera's state (+8 its node)
    auto* cam = ptr<engine::WorldNode>(cs ? u32(w(p8(cs), 8)) : 0u);
    const engine::BladeChainDraw draw{ptr<render::VuBatch>(u32(w(e, 0x12c))), ptr<render::VuBatch>(u32(w(e, 0x134))),
                                      ptr<render::VuBatch>(u32(w(e, 0x144))), s32(u32(w(e, 0x13c))),
                                      s32(u32(w(e, 0x140))), s32(u32(w(e, 0x14c))), s32(u32(w(e, 0x150))),
                                      &f(e, 0xe4), &f(e, 0xf4), (u32(w(e, 0x1c)) & 0x40000) != 0, cam, f(gbl, 0xa0),
                                      f(gbl, 0xa4), f(gbl, 0xa8), f(gbl, 0x9c), chained_halt2, e};
    engine::blade_chain_draw(draw, p0, d0, p1, d1);
}

namespace {
// 0xdc370's quaternion matrix (GOW1 blade_fx_frame's): rows 0..2 from q, row 3 given
void quat_rows(engine::Mat4* m, const be<f32>* q) {
    const f32 x = q[0], y = q[1], z = q[2], qw = q[3];
    const f32 x2 = x + x, y2 = y + y, z2 = z + z;
    m->m[0] = 1.0f - (z2 * z + y2 * y);
    m->m[1] = z2 * qw + y2 * x;
    m->m[2] = z2 * x - y2 * qw;
    m->m[3] = 0.0f;
    m->m[4] = y2 * x - z2 * qw;
    m->m[5] = 1.0f - (z2 * z + x2 * x);
    m->m[6] = z2 * y + x2 * qw;
    m->m[7] = 0.0f;
    m->m[8] = z2 * x + y2 * qw;
    m->m[9] = z2 * y - x2 * qw;
    m->m[10] = 1.0f - (y2 * y + x2 * x);
    m->m[11] = 0.0f;
}
// a rate under 0.99 scaled by k and kept in 0..1
f32 rate_step(f32 r, f32 k) {
    if (!(r < 0.99f)) return r;
    const f32 v = r * k;
    if (v <= 0.0f) return 0.0f;
    return v < 1.0f ? v : 1.0f;
}
}  // namespace

// @gow2 000dc370  (tChained slot 2; GOW1 blade_fx_frame 0xc7d0c) a frame of the Blades: the tHand frame picks the mode
// and its joint's matrix (when the mode changed, from the joints in the pose of the owner's strongest animation and then
// the new joint's world matrix); the sword trail batch off; the two fading rings; the colours by the blades' level (the
// god blades' set when worn, with the attachment's tint); the matrix to turn toward stored with the mode's rates and
// flags (eased in while 0x80000); the blade slerped / moved toward it, tested against the world and stored at +0x44; the
// attachment put there scaled by `scale`; then the chain from the wrist (+0x104) to the blade: the trail's shape, its
// strip and, while running, its links and glow. Flag 0x80000 is cleared.
void chained_frame2(u8* e, f32 scale, u32) {
    const s16 was = h16(e, 0x16);
    engine::Mat4 target;
    hand_frame2(e, &target);
    if (h16(e, 0x16) != was) {
        u8* ctl = engine::vcall<u8*>(owner_of(e), 13);
        if (u8* ev = p8(w(ctl, 0xac))) {
            const s32 n = h16(ctl, 0xcc);
            if (n > 1) {
                f32 best = f32(f(ev, 0x1c)) * f32(f(ev, 0x20)) * f32(f(ev, 0x28));
                for (s32 i = 0; i < n - 1; ++i) {
                    u8* o = p8(w(ctl, 0xb0 + 4 * u32(i)));
                    const f32 v = f32(f(o, 0x1c)) * f32(f(o, 0x20)) * f32(f(o, 0x28));
                    if (best < v || best == v) {
                        best = v;
                        ev = o;
                    }
                }
            }
            engine::Mat4 mats[3];
            hand_joint_mats(
                e, mats,
                [](void* x, s16 j) -> const engine::Mat4* {
                    static thread_local engine::Mat4 t;
                    return eval_joint_matrix2(&t, static_cast<u8*>(x), j);
                },
                ev);
            const s32 mode = hand_pick_mode2(e, mats);
            h16(e, 0x16) = s16(mode);
            target = *joint_world(owner_model(e), h16(e, 0x10 + 2 * s16(mode)));
        }
    }
    auto* att = ptr<engine::Instance>(u32(w(e, 0xc)));
    if (u8* b = p8(w(e, 0x124)); obj_active(b)) {
        engine::ObjClass* c = class_of(b);
        c->vt->deactivate(c, reinterpret_cast<engine::ObjHdr*>(b));
    }
    auto* oin = reinterpret_cast<engine::ObjHdr*>(owner_instance(e));
    const f32 since = f32(f(e, 0x114)) + engine::obj_time_rate2(oin, 0);
    f(e, 0x114) = since;
    const f32 left = 4.0f - since;
    hand_ring_alpha2(left > 0.0f ? clamp_up1(left) : 0.0f, e, 1);
    const f32 g = f32(f(e, 0x114)) / -0.100000001f + 1.0f;
    const f32 g2 = g + g;
    hand_ring_alpha2(g2 > 0.0f ? clamp_up1(g2) : 0.0f, e, 2);

    // the colours: the blades' level row (0x20 a row) of GBL table +0xb8; with the god blades the magic row (0x50 a
    // row) of table +0xbc and the attachment's tint from it
    f32 cr, cg, cb, ca, tr = 1.0f, tg = 1.0f, tb = 1.0f;
    if (god_blades()) {
        u8* r = gbl_table(0xbc) + u32(g_005775b8[0x8a]) * 0x50;
        cr = f(r, 0);
        cg = f(r, 4);
        cb = f(r, 8);
        ca = f(r, 0xc);
        tr = f(r, 0x10);
        tg = f(r, 0x14);
        tb = f(r, 0x18);
    } else {
        u8* r = gbl_table(0xb8) + u32(g_005775b8[0x89]) * 0x20;
        cr = f(r, 0);
        cg = f(r, 4);
        cb = f(r, 8);
        ca = f(r, 0xc);
    }
    const f32 rate = engine::obj_time_rate2(oin, 0);
    engine::trail_set_color2(ptr<engine::Trail>(u32(w(e, 0x120))), cr, cg, cb, ca);
    u8* sb = p8(w(e, 0x124));
    f(sb, 0xb0) = cr;
    f(sb, 0xbc) = f32(f(sb, 0xbc));
    f(sb, 0xb4) = cg;
    f(sb, 0xb8) = cb;
    f(p8(w(e, 0x124)), 0xbc) = ca;
    u8* trail = p8(w(e, 0x120));
    f(trail, 0x15c) = rate;
    w(trail, 0x140) = u32(w(trail, 0x140)) | 4u;
    auto* tb_node = ptr<engine::Instance>(u32(w(p8(w(e, 0x120)), 0x178)));
    std::memcpy(&tb_node->local, g_0058b9e4, 0x40);
    engine::node_touch(reinterpret_cast<engine::Node*>(tb_node));
    for (u8* link = p8(w(att, 0xb8 + u32(g_007eec74[15]) * 4)); link; link = p8(w(link, 0))) {
        f(link, 0x9c) = tr;
        f(link, 0xa8) = f32(f(link, 0xa8));
        f(link, 0xa0) = tg;
        f(link, 0xa4) = tb;
    }

    // where the blade is: its matrix (+0x44) under the start matrix, as a quaternion
    engine::Mat4 e_rot, a_m;
    engine::mat4_orthonormalize(&e_rot, ptr<engine::Mat4>(addr_of(e) + 0x44));
    render::mat4_mul(&a_m, &e_rot, reinterpret_cast<const engine::Mat4*>(g_0058ba24));
    be<f32> qa[4];
    math::mat3_to_quat(qa, a_m.m);
    const f32 k = rate * 60.0f;
    const u32 fl = u32(w(e, 0x1c)) | 0x10u;
    w(e, 0x1c) = fl;
    if (fl & 0x80000) {
        f(e, 0x10c) = rate_ease2(f(e, 0x10c), k);
        f(e, 0x110) = rate_ease2(f(e, 0x110), k);
    } else {
        std::memcpy(e + 0x84, &target, 0x40);
        switch (h16(e, 0x16)) {
        case 1:
            f(e, 0x10c) = 1.0f;
            f(e, 0x110) = 1.0f;
            chained_swing2(e);
            break;
        case 2: {
            const f32 r = f(p8(u32(g_00576790)), 0x90);
            f(e, 0x10c) = r;
            f(e, 0x110) = f(p8(u32(g_00576790)), 0x90);
            chained_swing2(e);
            break;
        }
        case 0:
            f(e, 0x10c) = 1.0f;
            f(e, 0x110) = 1.0f;
            chained_stop2(e);
            w(e, 0x1c) = u32(w(e, 0x1c)) & ~0x10u;
            break;
        default: break;
        }
    }
    // where it goes: the stored matrix, as a quaternion
    engine::Mat4 t_rot;
    engine::mat4_orthonormalize(&t_rot, ptr<engine::Mat4>(addr_of(e) + 0x84));
    be<f32> qb[4];
    math::mat3_to_quat(qb, t_rot.m);
    const f32 tq = rate_step(f(e, 0x10c), k);
    const f32 tp = rate_step(f(e, 0x110), k);
    be<f32> q[4];
    math::quat_slerp2(tq, 0.0f, q, qa, qb);
    engine::Mat4 m;
    quat_rows(&m, q);
    for (int i = 12; i < 16; ++i) m.m[i] = std::fmaf(tp, f32(t_rot.m[i]) - f32(a_m.m[i]), f32(a_m.m[i]));
    chained_collide2(e, &m);
    std::memcpy(e + 0x44, &m, 0x40);

    // the attachment follows, scaled
    att->joint = s16(-1);
    engine::node_touch(reinterpret_cast<engine::Node*>(att));
    for (int i = 0; i < 12; ++i) att->local.m[i] = scale * f32(m.m[i]);
    for (int i = 12; i < 16; ++i) att->local.m[i] = m.m[i];
    engine::node_touch(reinterpret_cast<engine::Node*>(att));

    // the chain: from the wrist (+0x104, along its -row 2) to the blade (along row 2 of joint +0x106's turn from joint
    // +0x14, carried by the blade; kept while easing in); the controls a third of the way out
    engine::Model* model = owner_model(e);
    const engine::Mat4* jout = joint_world(model, h16(e, 0x14));
    const engine::Mat4* jw = joint_world(model, h16(e, 0x104));
    const engine::Mat4* j106 = joint_world(model, h16(e, 0x106));
    if (!(u32(w(e, 0x1c)) & 0x80000)) {
        engine::Mat4 inv, rel, end_rot;
        render::mat4_inverse_rigid(&inv, jout);
        render::mat4_mul(&rel, j106, &inv);
        render::mat4_mul(&end_rot, &rel, &m);
        const f32 x = end_rot.m[8], y = end_rot.m[9], z = end_rot.m[10];
        const f32 l = len3(x, y, z);
        if (l == 0.0f) {
            f(e, 0xc4) = x;
            f(e, 0xc8) = y;
            f(e, 0xcc) = z;
        } else {
            const f32 kk = 1.0f / l;
            f(e, 0xc4) = kk * x;
            f(e, 0xc8) = kk * y;
            f(e, 0xcc) = kk * z;
        }
        f(e, 0xd0) = end_rot.m[11];
    }
    engine::BladeCurve c;
    c.p0 = row(jw, 3);
    V4 d0{-f32(jw->m[8]), -f32(jw->m[9]), -f32(jw->m[10]), -f32(jw->m[11])};
    if (const f32 l = len3(d0.x, d0.y, d0.z); l != 0.0f) {
        const f32 kk = 1.0f / l;
        d0.x *= kk;
        d0.y *= kk;
        d0.z *= kk;
    }
    const V4 d1{f(e, 0xc4), f(e, 0xc8), f(e, 0xcc), f(e, 0xd0)};
    c.p1 = row(&m, 3);
    const f32 kc = len3(c.p1.x - c.p0.x, c.p1.y - c.p0.y, c.p1.z - c.p0.z) * 0.330000013f;
    c.c1 = {std::fmaf(kc, d1.x, c.p1.x), std::fmaf(kc, d1.y, c.p1.y), std::fmaf(d1.z, kc, c.p1.z),
            std::fmaf(d1.w, kc, c.p1.w)};
    c.c0 = {std::fmaf(kc, d0.x, c.p0.x), std::fmaf(kc, d0.y, c.p0.y), std::fmaf(d0.z, kc, c.p0.z),
            std::fmaf(d0.w, kc, c.p0.w)};

    // the trail's shape, in the blade's space (the trail definition +0x11c: +0x24 its matrix, +0x20 the shape)
    engine::Mat4 minv;
    render::mat4_inverse_rigid(&minv, &m);
    u8* td = p8(w(e, 0x11c));
    std::memcpy(td + 0x24, &m, 0x40);
    auto* shape = ptr<be<f32>>(u32(w(td, 0x20)));
    engine::chain_shape_point(shape, &minv, engine::chain_at(c, engine::kChainT020));
    engine::chain_shape_point(ptr<be<f32>>(u32(w(p8(w(e, 0x11c)), 0x20))) + 4, &minv,
                              engine::chain_at(c, engine::kChainT070));
    const f32 reach = blade_reach2();
    const V4 tip{c.p1.x - reach * f32(m.m[8]) * 16.0f, c.p1.y - reach * f32(m.m[9]) * 16.0f,
                 c.p1.z - reach * f32(m.m[10]) * 16.0f, c.p1.w - reach * f32(m.m[11]) * 16.0f};
    engine::chain_shape_point(ptr<be<f32>>(u32(w(p8(w(e, 0x11c)), 0x20))) + 8, &minv, tip);

    chained_strip2(e, c, tip);
    const u32 fl2 = w(e, 0x1c);
    if ((fl2 & 0x90000) && (fl2 & 0x20000)) {
        chained_show2(e);
        chained_chain_draw2(e, c.p0, d0, c.p1, d1);
    }
    w(e, 0x1c) = u32(w(e, 0x1c)) & ~0x80000u;
}

}  // namespace gowc::game
