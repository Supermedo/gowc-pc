// SuperMedo GoW Collection decomp: GOW2's SCR_FollowPlayer script run (0x13d6e4, registered in tmove2.cpp) and the
// handle it spawns (0x13d340).
//
// The run drops a segment 160 units down from the creature's joint (the template's +0x24 joint hash; or its
// instance's own matrix), on the ground there an effect (template +0x20) facing up, and a C4 handle that waits the
// template's delay (+0x14, in frames of time group 0) and then sets off the template's concussion burst (+0x1c
// sub-block) where the effect is, and ends the effect.

#include <cstring>
#include <bit>
#include <cmath>

#include "gow1/engine/c4_object.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/model.h"
#include "gow1/engine/object.h"
#include "gow1/engine/world_level.h"
#include "gow2/engine/coll2.h"
#include "gow2/game/c4_handle2.h"
#include "gow2/game/effect_handle2.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577518;      // the handle table
extern gowc::be<gowc::f32> g_0056bafc[3];   // the time-scale groups' rates
extern gowc::be<gowc::f32> g_0056baf0;      // the frame step (60ths)
extern gowc::be<gowc::u32> g_006b9ce8;      // the default collision level
}

namespace gowc::orb {
void fx_handle_construct_def_up2(FxHandle2* h, const engine::ObjDef* def, u32 flags, engine::Vec4 pos, engine::Vec4 up,
                                 engine::Instance* parent, s32 joint);   // 0xc8624 (effect_handle2.cpp)
}  // namespace gowc::orb

namespace gowc::game {
s32 model_find_joint2(engine::Model* m, u32 hash);   // 0x256c6c (creature2.cpp)
u8* wad_level_by_kind2(u32 kind, u8* dflt);          // 0x44960 (play_fx2.cpp)
engine::Instance* concussion_burst2(f32 damage, u32 owner_h, u8* inner, u8* level, const u8* t,
                                    const engine::Mat4* m);   // 0x104af8 (concussion2.cpp)

namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
u32 w(const void* base, u32 off) { return *reinterpret_cast<const be<u32>*>(static_cast<const u8*>(base) + off); }
u8* p8(u32 a) { return ptr<u8>(a); }
u8* rel(u8* at_) {
    const u32 v = w(at_, 0);
    return v ? ptr<u8>(addr_of(at_) + v) : nullptr;   // (32-bit wrap: offsets may be negative)
}
f32 half(u16 h) {
    const u32 bits = (u32(h & 0x8000) << 16) | (u32(h & 0x7fff) << 13);
    return std::bit_cast<f32>(bits) / std::bit_cast<f32>(0x07800000u);
}
// a handle's object (entry {handle, instance, object}; 0 for a stale or invalid handle)
u8* handle_obj(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
    return w(e, 0) == h ? p8(w(e, 8)) : nullptr;
}
}  // namespace

// @gow2 0013d340  the ground burst's handle: o = its creature (+0x64), fx = the effect (+0x7c); either gone: ended.
// Once its time (+0x74) reaches the template's delay (+0x14) the template's concussion burst (+0x1c sub-block, damage
// the half float +0x16 of its +0xc block) goes off at the effect's place in the creature's level, the effect and the
// handle end. The time runs at time group 0.
void ground_burst_handle2(engine::C4Obj* s) {
    u8* co = reinterpret_cast<u8*>(s);
    const u32 owner = w(co, 0x64);
    u8* o = handle_obj(owner);
    u8* fx = handle_obj(w(co, 0x7c));
    if (!o || !fx) {
        at<be<u16>>(co, 0x2a) = 0xffff;
        at<be<u16>>(co, 4) = u16(u32(at<be<u16>>(co, 4)) | 3);
        return;
    }
    u8* t = p8(w(co, 0x6c));
    const f32 time = at<be<f32>>(co, 0x74);
    if (f32(at<be<f32>>(t, 0x14)) <= time) {
        u8* in = p8(w(fx, 0x10));
        u8* src = in + 0x20;
        if (s16(u16(at<be<u16>>(in, 0x60))) != -1) {
            if (u64(at<be<u64>>(in, 0x68)) != u64(engine::g_xform_stamp))
                engine::node_update_world(reinterpret_cast<engine::WorldNode*>(in), engine::g_xform_stamp);
            src = in + 0x70;
        }
        engine::Mat4 m{};
        at<be<f32>>(&m, 0x00) = 1.0f;
        at<be<f32>>(&m, 0x14) = 1.0f;
        at<be<f32>>(&m, 0x28) = 1.0f;
        std::memcpy(reinterpret_cast<u8*>(&m) + 0x30, src + 0x30, 0x10);
        if (u8* sub = rel(t + 0x1c)) {
            engine::ObjClass* c1 = engine::obj_class_by_index(1);
            auto* inner = static_cast<u8*>(c1->vt->slot_50(c1, ptr<engine::ObjHdr>(w(o, 4))));
            auto* lv = static_cast<u8*>(c1->vt->slot_50(c1, ptr<engine::ObjHdr>(w(o, 4))));
            concussion_burst2(half(at<be<u16>>(rel(sub + 0xc), 0x16)), owner, inner, p8(w(lv, 0x88)), sub, &m);
        }
        at<be<u32>>(fx, 4) = u32(at<be<u32>>(fx, 4)) | 2;
        at<be<u16>>(co, 0x2a) = 0xffff;
        at<be<u16>>(co, 4) = u16(u32(at<be<u16>>(co, 4)) | 3);
    }
    at<be<f32>>(co, 0x74) = std::fmaf(f32(g_0056bafc[0]), f32(g_0056baf0), time);
}

// @gow2 0013d6e4  SCR_FollowPlayer run: the template (+0x6c: +0x18 bit 0 the creature's hit-volume target instead,
// +0x20 the effect's hash, +0x24 a joint hash, +0x28 the effect's wad kind). One shot: the segment from the joint
// 160 down; on ground that is not the creature itself, the effect there facing up and a ground_burst_handle2
// handle (+0x64 the creature, +0x6c the template, +0x74 the time, +0x7c the effect's handle).
void scr_follow_player2(engine::C4Obj* s) {
    u8* co = reinterpret_cast<u8*>(s);
    u8* c = handle_obj(w(co, 0x64));
    u8* t = p8(w(co, 0x6c));
    u8* tgt = c;
    bool ok = t && c && w(c, 0x1c0);
    if (ok && (t[0x18] & 1)) tgt = handle_obj(w(p8(w(c, 0x1c0)), 0x48));
    if (ok && tgt && w(t, 0x20)) {
        u8* node = p8(w(tgt, 4));
        const u8* mt;
        if (!w(t, 0x24)) {
            mt = node + 0x20;
            if (s16(u16(at<be<u16>>(node, 0x60))) != -1) {
                if (u64(at<be<u64>>(node, 0x68)) != u64(engine::g_xform_stamp))
                    engine::node_update_world(reinterpret_cast<engine::WorldNode*>(node), engine::g_xform_stamp);
                mt = node + 0x70;
            }
        } else {
            engine::Model* model = ptr<engine::Model>(w(node, 0xfc));
            const s32 j = model_find_joint2(model, w(t, 0x24));
            if (u64(model->stamp) != u64(engine::g_xform_stamp)) engine::model_update(model, engine::g_xform_stamp);
            mt = reinterpret_cast<const u8*>(&model->world_joints.get()[j]);
        }
        const engine::Vec4 from{f32(at<be<f32>>(const_cast<u8*>(mt), 0x30)), f32(at<be<f32>>(const_cast<u8*>(mt), 0x34)),
                                f32(at<be<f32>>(const_cast<u8*>(mt), 0x38)), f32(at<be<f32>>(const_cast<u8*>(mt), 0x3c))};
        const engine::Vec4 to{from.x, from.y - 160.0f, from.z, from.w};
        CollQuery2& q = coll_query2();
        q._00 = 0xfe14e008u;
        q._20 = 0u;
        q.mask = 0x4d330040u;
        q.flags = 2u;
        q._10[1] = addr_of(node);
        q.report = nullptr;
        q._10[0] = 0u;
        q._10[2] = 0u;
        q.data = 0u;
        if (level_hit_segment2(u32(g_006b9ce8), from, to) != 0) {
            const CollHit2& h = coll_hit2();
            const engine::Vec4 pt = h.point;
            const u32 sh = u32(h.shape);
            if ((sh ? w(p8(sh), 0x18) : 0u) != w(c, 4)) {
                u8* lvl = wad_level_by_kind2(t[0x28], nullptr);
                if (lvl) {
                    engine::ObjClass* lc = engine::obj_class_by_index(at<be<u16>>(lvl, 6));
                    lc->vt->slot_40(lc, reinterpret_cast<engine::ObjHdr*>(lvl + 4));
                }
                const auto* def = static_cast<const engine::ObjDef*>(engine::find_hashed(w(t, 0x20)));
                engine::ObjClass* c22 = engine::class_by_type(22);
                orb::FxHandle2* fx = orb::fx_handle_alloc2(p8(c22->vt->slot_48(c22)));
                // NB the PS3 constructs without checking fx
                if (fx) orb::fx_handle_construct_def_up2(fx, def, 0, pt, engine::Vec4{0.0f, 1.0f, 0.0f, 0.0f}, nullptr, -1);
                if (lvl) c22->vt->slot_44(c22);
                u8* hh = reinterpret_cast<u8*>(c4_handle_spawn2(0x1000, reinterpret_cast<void*>(ground_burst_handle2)));
                at<be<u32>>(hh, 0x64) = w(co, 0x64);
                at<be<u32>>(hh, 0x74) = 0u;
                at<be<u32>>(hh, 0x6c) = w(co, 0x6c);
                at<be<u32>>(hh, 0x7c) = (fx && s32(u32(fx->flags)) >= 0) ? u32(fx->handle) : 0u;
            }
        }
    }
    at<be<u16>>(co, 0x2a) = 0xffff;
}

}  // namespace gowc::game
