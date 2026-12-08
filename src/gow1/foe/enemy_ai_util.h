// SuperMedo God of War Collection PC - decompiled GOW1: small helpers the enemy AI files share (// not game functions: the reads the "Patrol" unit 0x39c0c-0x46c2c repeats inline).
#pragma once
#include "gow1/foe/enemy_ai.h"
#include "gow1/foe/combat_ctl.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/game/actor.h"
#include "gow1/rope/creature.h"

extern "C" {
extern gowc::bep<void> g_0053a6b4;   // the object handle table (level_loader.cpp)
extern gowc::be<gowc::f32> g_0052b750;   // the frame's scaled step (seconds)
}

namespace gowc::game {
struct HeroStatics;
extern HeroStatics g_hero_statics;   // 0x539c70 hero_viewport.cpp
}

namespace gowc::foe::ai_util {

using engine::Instance;
using engine::Mat4;
using engine::Vec4;
using engine::vcall;
using rope::Creature;

template <class T>
inline T& fld(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }

inline u8* statics() { return reinterpret_cast<u8*>(&game::g_hero_statics); }

// the object handle table: the entry a handle's index names
inline u8* handle_entry(u32 h) { return ptr<u8>(addr_of(g_0053a6b4.get()) + 8 + (h & 0x1ff) * 12); }
// the instance a live handle names (null: stale)
inline Instance* handle_instance(u32 h) {
    u8* e = handle_entry(h);
    if (u32(fld<be<u32>>(e, 0)) != h) return nullptr;
    return ptr<Instance>(u32(fld<be<u32>>(e, 4)));
}
// the object (an actor) a live handle of kind 0 names
inline u8* handle_obj(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    u8* e = handle_entry(h);
    if (u32(fld<be<u32>>(e, 0)) != h) return nullptr;
    return ptr<u8>(u32(fld<be<u32>>(e, 8)));
}

// a node's current matrix: its world matrix (rebuilt when stale) when it follows a joint, else its local one
inline const Mat4& cur_matrix(engine::Node* n) {
    if (s16(n->joint) == -1) return n->local;
    auto* wn = static_cast<engine::WorldNode*>(n);
    if (u64(wn->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(wn, engine::g_xform_stamp);
    return wn->world;
}
inline Vec4 cur_pos(engine::Node* n) {
    const Mat4& m = cur_matrix(n);
    return Vec4{m.m[12], m.m[13], m.m[14], m.m[15]};
}

// the first object handle (kind 0) in an instance's +0xf4 list (0: none)
inline u32 first_handle(u8* inst) {
    u8* list = fld<bep<u8>>(inst, 0xf4).get();
    if (!list) return 0;
    for (u8* n = fld<bep<u8>>(list, 0).get(); n != list; n = fld<bep<u8>>(n, 0).get())
        if (!(u32(fld<be<u32>>(n, 8)) & 0xe0000000u)) return u32(fld<be<u32>>(n, 8));
    return 0;
}

inline CombatCtl* ctl_of(Creature* c) { return vcall<CombatCtl*>(c, 12); }   // slot 12: the combat controller
inline u8* group_of(Creature* c) { return vcall<u8*>(c, 15); }              // slot 15: the group link (+0x308)
inline f32 width_of(Creature* c) { return vcall<f32>(c, 24); }              // slot 24: the width
inline f32 height_of(Creature* c) { return vcall<f32>(c, 23); }             // slot 23: the height (x8: its middle)
inline u8* tdata(Creature* c) { return fld<bep<u8>>(c->tmpl.get(), 8).get(); }   // the soldier template's data
inline u32 state_of(Creature* c) { return fld<be<u32>>(c, 0x160); }         // 0x10 climbing, 0x20 swimming, 0x40 flying

inline f32 step() { return g_0052b750; }

// an object's aim point (its slot 29, written through a result pointer: (Vec4* out, self, 0))
inline Vec4 aim_point(void* obj) {
    Vec4 p;
    void* const* vt = static_cast<bep<void* const>*>(obj)->get();
    reinterpret_cast<void (*)(Vec4*, void*, u32)>(vt[29])(&p, obj, 0);
    return p;
}

// a patrol site's point i (the path's world position) and its width (the "Radius" field)
inline Vec4 site_point(PatrolSite* s, u32 i) {
    Vec4 v;
    engine::waypoint_point(&v, s->path.get(), u16(i));
    return v;
}
inline f32 site_width(PatrolSite* s, u32 i) {
    u8* p = s->path.get();
    return *ptr<be<f32>>(u32(fld<be<u32>>(p, 0x30)) + u32(s32(s->width_field)) +
                         i * u32(fld<be<u32>>(fld<bep<u8>>(p, 0x20).get(), 0x4c)));
}

inline void post(Instance* in, const engine::InstanceEvent& m) {
    engine::message_post(g_006cffd0[0x15].get(), in, &m);
}
inline engine::InstanceEvent event(u16 type) {
    engine::InstanceEvent m{};
    m.type = type;
    return m;
}

}  // namespace gowc::foe::ai_util
