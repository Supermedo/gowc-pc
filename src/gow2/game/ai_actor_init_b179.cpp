// SuperMedo God of War Collection PC - decompiled GOW2: 0x82dd8, an AI actor's set-up on an
// existing instance (the Pegasus screen object's, peg_mount_c12): the actor (+0x38) takes `src`'s instance, keeps
// its matrix twice, finds its definition by name hash, makes its animation controller, hit volumes, standard
// effects and group link in the current level, sets its speeds and record words, a site (or none) and its
// facing, then wakes its tree.
#include <cstring>

#include "gowc/types.h"
#include "gow1/engine/object.h"
#include "gow1/engine/instance.h"
#include "gow1/engine/model.h"
#include "gow1/game/actor.h"

extern "C" {
extern const gowc::u8 g_004b9a8c[0x30];   // the stance table this actor's controller uses (6 x {0xffff, 0}; rodata)
}

namespace gowc::game { void ai_turn_block_init_b180(u8* o); }   // 0x8877c (ai_actor_slots_b180.cpp)

namespace gowc::engine {
void model_alloc_world_joints2(Model* m);                              // 0x257a44 (model2.cpp)
void* find_named_hash2(u32 hash, u8* level);                           // 0x232f44 (named_find.cpp)
void actor_set_164(Actor* a, f32 v);                                   // 0x62228 (actor_fields.cpp)
void enemy_ai_set_site2(u8* a, s32 site);                              // 0x4b98c (enemy1_2.cpp)
u32 site_nearest2(u8* s, Vec4 p, f32 width, const Mat4* m);            // 0x52c4c (enemy1_2.cpp)
extern be<u64> g_xform_stamp;                                          // 0x56b8b0
}  // namespace gowc::engine

namespace gowc::game {
void actor_take_instance2(u8* a, const u8* src);                       // 0x64968 (vslots_b173.cpp)
void actor_parts_init2(u8* a);                                         // 0x65b30 (creature2.cpp)
void actor_wake_tree2(u8* a);                                          // 0x65eac (creature2.cpp)
u8* level_record_of2(u8* level, void* data);                           // 0x2bb48c
void* anim_ctl_alloc2(u8* level);                                      // 0xceb34
void anim_ctl_construct2(u8* ac, u8* owner, u16 kind, u32 group, void* extra, u8* block);   // 0xcf6d8
void* hit_volumes_alloc2(u8* level);                                   // 0xe448c
void hit_volumes_construct2(u8* v, u8* creature);                      // 0xe5894
void* std_effects_alloc2(u8* level);                                   // 0xde344 (passive2.cpp)
void std_effects_construct2(u8* e);                                    // 0xdddb0
void* group_link_alloc2(u8* level);                                    // 0xe1b8c (creature2.cpp)
void group_link_construct2(u8* l, u8* owner);                          // 0xe1a90 (creature2.cpp)

namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
be<f32>& f(void* base, u32 off) { return at<be<f32>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }
// a self-relative word: the address it holds an offset from, or null
u8* self_rel(u8* p) {
    const u32 v = w(p, 0);
    return v ? ptr<u8>(addr_of(p) + v) : nullptr;   // (32-bit wrap: offsets may be negative)
}

u8* current_level() {
    engine::ObjClass* c = engine::obj_class_by_index(0x16);
    return p8(c->vt->slot_48(c));
}
// the world's (class 0x16) default level: its current bank's item at the base slot (-4: the level class)
u8* default_level() {
    u8* wo = reinterpret_cast<u8*>(engine::obj_class_by_index(0x16));
    u8* items = p8(w(p8(u32(w(wo, 0x24)) + u32(w(wo, 0x44)) * 0xc), 0));
    const u32 item = w(items, 4 * u32(w(wo, 0xd4)));
    return item ? p8(item - 4) : nullptr;
}
// a node's world matrix: +0x70 (rebuilt when stale) when it follows a joint, else its local one at +0x20
const u8* node_world(u8* n) {
    if (s16(at<be<u16>>(n, 0x60)) == -1) return n + 0x20;
    auto* wn = reinterpret_cast<engine::WorldNode*>(n);
    if (u64(at<be<u64>>(n, 0x68)) != u64(engine::g_xform_stamp)) engine::node_update_world(wn, engine::g_xform_stamp);
    return n + 0x70;
}
}  // namespace

// @gow2 00082dd8  an AI actor (o, its actor at +0x38) on `src`'s instance: `site` -1 for none, `hash` its
// definition's name hash, `tag` a byte pushed on slot 10's list
void ai_actor_init2(u8* o, u8* src, s32 site, u32 hash, u8 tag) {
    u8* a = o + 0x38;
    u8* in0 = p8(w(src, 0x18));
    at<be<u16>>(in0, 0xf0) = 2;
    engine::model_alloc_world_joints2(ptr<engine::Model>(u32(w(p8(w(src, 0x18)), 0xfc))));
    actor_take_instance2(a, src);
    u8* in = p8(w(src, 0x18));
    std::memmove(a + 0x10, node_world(in), 0x40);
    std::memmove(a + 0x50, node_world(in), 0x40);
    actor_parts_init2(a);
    u8* rec = static_cast<u8*>(engine::find_named_hash2(hash, nullptr));
    w(o, 0x40) = addr_of(rec);
    w(o, 0x44) = addr_of(level_record_of2(default_level(), rec));
    const u32 group = w(rec, 0x1c);
    u8* block = self_rel(self_rel(rec));
    u8* ac = static_cast<u8*>(anim_ctl_alloc2(current_level()));
    anim_ctl_construct2(ac, a, 6, group & 0xfff, const_cast<u8*>(g_004b9a8c), block);
    w(o, 0x5d8) = addr_of(ac);
    u8* hv = static_cast<u8*>(hit_volumes_alloc2(current_level()));
    hit_volumes_construct2(hv, a);
    w(o, 0x1f8) = addr_of(hv);
    u8* fx = static_cast<u8*>(std_effects_alloc2(current_level()));
    std_effects_construct2(fx);
    w(o, 0x5dc) = addr_of(fx);
    u8* gl = static_cast<u8*>(group_link_alloc2(current_level()));
    group_link_construct2(gl, a);
    w(o, 0x1fc) = addr_of(gl);
    if (u8* e = p8(w(o, 0x5dc))) engine::vcall<void>(e, 2, a, 0u);
    // the speeds: slot 17 (doubled) and slot 16, each times the scale, times the actor's +0x160
    const f32 scale = f(a, 0x160);
    const f32 k = 16.0f;   // (0x53a64c)
    const f32 s17 = engine::vcall<f32>(o, 17);
    f32 run = s17 * k;
    run = run + run;
    const f32 walk = engine::vcall<f32>(o, 16) * k;
    const f32 zero = 0.0f;   // (0x53a644)
    f(o, 0x158) = scale * run;
    f(o, 0x160) = scale * run;
    f(o, 0x164) = zero;
    f(o, 0x15c) = scale * walk;
    f(o, 0x168) = zero;
    f(o, 0x174) = zero;
    f(o, 0x16c) = zero;
    f(o, 0x170) = zero;
    f(o, 0x17c) = zero;
    f(o, 0x178) = f(o, 0x15c);
    // the record's words (+4 and the first block's +0x2c, self-relative)
    u8* r = p8(w(a, 8));
    u8* r4 = self_rel(r + 4);
    w(o, 0x5e0) = addr_of(r4);
    w(o, 0x10) = addr_of(r4 ? self_rel(r4 + 0x2c) : nullptr);   // (PS3: reads 0x2c without one)
    if (u8* r0 = self_rel(p8(w(a, 8)))) f(a, 0x160) = f(r0, 0x18);
    w(o, 4) = addr_of(a);
    w(a, 0x1b0) = addr_of(o);
    u8* ain = p8(w(a, 4));
    w(ain, 0xec) = u32(w(ain, 0xec)) | 0x1000000u;
    if (site == -1) {
        at<be<u16>>(o, 0x32) = u16(site);
    } else {
        const u8* m = node_world(in0);
        const engine::Vec4 pos{f(const_cast<u8*>(m), 0x30), f(const_cast<u8*>(m), 0x34), f(const_cast<u8*>(m), 0x38),
                               f(const_cast<u8*>(m), 0x3c)};
        engine::Mat4 id{};
        id.m[0] = id.m[5] = id.m[10] = id.m[15] = 1.0f;
        engine::enemy_ai_set_site2(o, site);
        u8* sites = p8(w(o, 0x2c));
        const f32 width = engine::vcall<f32>(p8(w(o, 4)), 25);
        at<be<u16>>(o, 0x32) = u16(engine::site_nearest2(sites, pos, width, &id));
    }
    // the facing: minus the instance's row 2, scaled
    {
        const u8* m = node_world(p8(w(a, 4)));
        const f32 s = 60.0f;   // (0x53a69c)
        for (u32 i = 0; i < 4; ++i) f(a, 0xe0 + 4 * i) = -f32(f(const_cast<u8*>(m), 0x20 + 4 * i)) * s * k;
    }
    w(o, 0x568 + 0x20) = addr_of(o);
    ai_turn_block_init_b180(o + 0x568);
    u8* r8 = self_rel(p8(u32(w(a, 8)) + 8));
    f32 most = 0.0f;
    if (r8) {
        const f32 x0 = f(r8, 0), x1 = f(r8, 4);
        most = x0 < x1 ? x1 : x0;
    }
    f(a, 0x174) = most;
    engine::vcall<void>(o, 9, 0u);
    u8* r8b = self_rel(p8(u32(w(a, 8)) + 8));
    engine::actor_set_164(reinterpret_cast<engine::Actor*>(a), r8b ? f32(f(r8b, 0)) : 0.0f);
    u8* l = engine::vcall<u8*>(o, 10);
    l[0xe6] = 0xff;
    l[0xe6] = u8(l[0xe6] + 1);
    l[0xe2 + s32(s8(l[0xe6]))] = tag;
    w(in0, 0xf8) = 0xffffffffu;
    u8* d = self_rel(p8(u32(w(o, 0x40)) + 4));
    const u32 bit = ((u32(u16(at<be<u16>>(d, 2))) & 1u) ^ 1u) + 1u;
    w(in0, 0xec) = u32(w(in0, 0xec)) | bit;
    w(o, 0x2b0) = 0xa00000u;
    w(a, 0x168) = (u32(w(a, 0x168)) & 0xffff0000u) | 0x40u;
    actor_wake_tree2(a);
}

// @gow2 00081510  a move request (out: +0 the point, +0x10 the speed, +0x18 `tag`): `exact` keeps the actor's
// top speed (+0x1ac); otherwise `speed` held to 0..the top speed
void ai_move_request2(f32 speed, u8* out, u8* actor, engine::Vec4 to, u32 tag, s32 exact) {
    const f32 top = f(actor, 0x1ac);
    f32 v;
    if (exact != 0) {
        v = top;
    } else {
        if (speed <= 0.0f) {
            v = 0.0f;
            if (!(v < top)) v = top;
        } else {
            v = speed >= top ? top : speed;
        }
    }
    f(out, 0x10) = v;
    f(out, 0xc) = to.w;
    f(out, 0) = to.x;
    f(out, 4) = to.y;
    f(out, 8) = to.z;
    w(out, 0x18) = tag;
}

}  // namespace gowc::game
