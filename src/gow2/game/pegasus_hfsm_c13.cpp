// SuperMedo God of War Collection PC - decompiled GOW2: the Pegasus and PegasusEnemy behaviours
// (HFSM wrappers holding the actor at +4): their deleting destructors and states. The GOW2 HFSM keeps the behaviour
// at +0x2c (enemy1_2.cpp ai_of). Each checked against the asm.
#include <cstdio>
#include <cstdlib>

#include "gowc/types.h"
#include "gow1/engine/instance.h"
#include "gow1/engine/object.h"
#include "gow1/game/hfsm.h"
#include "gow1/render/video.h"

extern "C" {
extern gowc::u8 g_00821fc8[0x414];        // the engine's class table (+0x4c the post office)
extern gowc::be<gowc::u32> g_00577968;    // the player
extern gowc::u8 g_005775b8[0x3b4];        // the hero state (+0x87 the magic level kept)
extern gowc::be<gowc::u32> g_007eec74[];  // the child-list slot of each class
// not decompiled yet (GOW2, range)
extern gowc::be<gowc::u32> g_00577518;    // the object handle table
}

namespace gowc::engine {
struct PushPullData;
PushPullData* push_pull_data(Hfsm* h);                                   // 0xf99b4 (listener_base.cpp)
void message_post2(ObjClass* sys, void* instance, const void* msg);      // 0x2347b4 (post_office.cpp)
s32 hfsm2_timer_start(Hfsm* h, u32 ms);                                  // 0x22ce8c (post_office.cpp)
struct Actor;
void actor_set_164(Actor* a, f32 v);                                     // 0x62228 (actor_fields.cpp)
}  // namespace gowc::engine

namespace gowc::game {
void ai_speeds_plain_b178(u8* a);    // 0x816ac (ai_steps_b178.cpp)
void ai_circle_start_b178(u8* a);   // 0x820b8 (ai_steps_b178.cpp)
void ai_hold_start_b178(u8* a);     // 0x81b40 (ai_steps_b178.cpp)
void pegasus_screen_dtor_c10(u8* s);    // 0x12c6c4 (screen_dtor_c10.cpp)
void ai_actor_base_destruct2(u8* o);    // 0x81f68 = 0x826d0 (vslots_b173.cpp)
void pool_f9a94_b173(void* rec);        // 0xf9a94 a Pegasus back to its own heap's pool (pools_b173.cpp)
void pool_f9f88_b173(void* rec);        // 0xf9f88 a PegasusEnemy back to its own heap's pool (pools_b173.cpp)
void breakable_dtor_12c6c4_c6(u8* b);   // 0x3aed6c the Pegasus behaviour's destructor (vslots_c6.cpp)
void breakable_dtor_826d0_c6(u8* b);    // 0x3af9ec the PegasusEnemy behaviour's destructor (vslots_c6.cpp)
void actor_bind_instance2(u8* a, engine::Instance* in);                  // 0x64840 (creature2.cpp)
void actor_release_handle2(u8* a);                                        // 0x641a0 (creature2.cpp)
u32 hit_volumes_has_tag2(u8* hv, const char* name);                       // 0xe44dc (creature2.cpp)
void hit_volumes_set_named2(u8* hv, u32 hash, s32 now);                   // 0xec450 (reactive2.cpp)
void creature_hit_set_hashed2(const u8* o, u32 hash, s32 now);            // 0x81ad8 (vslots_b173.cpp)
void hero_magic_level_set2(u8* player, u32 level);                        // 0x89b34 (hero_stats2.cpp)
void held_target_drop_if2(u32 o);                                         // 0x818ac (vslots_b173.cpp)
void slot_nop_b173(void*);                                                // 0x816a8 (vslots_b173.cpp)
void set_1f4_c7(u8* o, u32 v);                                            // 0x11f428 (vslots_c7.cpp)
u8* actor_effects_start2(f32 a, f32 b, f32 c, u8* actor, s32 which);      // 0x62ae8 (creature2.cpp)
void actor_effects_stop2(f32 a, f32 b, f32 c, u8* actor, s32 which, u8 flag);   // 0x62934 (camera_object2.cpp)
void peg_screen_frame_c12(u8* so);                                        // 0x12a39c (peg_screen_c12.cpp)
void peg_mount_c12(u8* so, u32 arg, s16 mode, s16 v, u32 hash);          // 0x12bcd0 (peg_screen_c12.cpp)
s32 peg_flight_next_path_c11(u8* r, u8* arg);                             // 0x126c48 (pegasus_spline_c11.cpp)
u8* screen_obj2();                                                        // 0x11f528 (camera_object2.cpp)
u32 held_target2();                                                       // 0x11f430 (camera_object2.cpp)
void actor_tree_deactivate_10_2(u8* a);                                   // 0x66144 (creature2.cpp)
void actor_sleep_tree2(u8* a);                                            // 0x65c4c (creature2.cpp)
u32 script_instance_end2(engine::Instance* in);                           // 0x20e44 (script_spawn2.cpp)
u32 body_find_named2(u8* body, u32 hash);                                 // 0xe3bcc (reactive2.cpp)
void hit_volumes_set2(f32 t, void* hv, u8* set, u32 now);                 // 0xec2e0 (reactive2.cpp)

namespace {
using engine::Hfsm;
using engine::HfsmMsg;
using engine::HfsmState;

be<u32>& w(void* base, u32 off) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(base) + off); }
be<f32>& f(void* base, u32 off) { return *reinterpret_cast<be<f32>*>(static_cast<u8*>(base) + off); }
be<u16>& h16(void* base, u32 off) { return *reinterpret_cast<be<u16>*>(static_cast<u8*>(base) + off); }
u8* p8(u32 a) { return ptr<u8>(a); }

// the behaviour (GOW2 HFSM +0x2c) and the actor it holds (+4)
u8* actor_of(Hfsm* h) { return p8(u32(w(h, 0x2c))) + 4; }
HfsmState* cur_state(Hfsm* h) { return ptr<HfsmState>(u32(w(h, 0x30))); }
HfsmState* st(u32 base, u32 off) { return ptr<HfsmState>(base + off); }
HfsmState* to_parent(HfsmState* self, u32 off, Hfsm* h, HfsmMsg* msg) {
    HfsmState* p = ptr<HfsmState>(u32(w(self, off)));
    return p->vt->handle(p, h, msg);
}
void leave(Hfsm* h, HfsmState* next, HfsmMsg* msg) {
    HfsmState* c = cur_state(h);
    c->vt->exit(c, next, h, msg);
}
void parent_exit(HfsmState* self, u32 off, HfsmState* next, Hfsm* h, HfsmMsg* msg) {
    if (self == next) return;
    HfsmState* p = ptr<HfsmState>(u32(w(self, off)));
    p->vt->exit(p, next, h, msg);
}
f32 msg_float(const HfsmMsg* m) { return f32(f64(s64(s32(u32(m->a))))); }

// the screen object's flight path state (+0x30c) cleared: +0x1fc 1, +0x1cc..+0x1f0 and +0x200..+0x238 0
void path_reset(u8* ps) {
    w(ps, 0x200) = 0u;
    w(ps, 0x1f0) = 0u;
    for (u32 o = 0x204; o <= 0x238; o += 4) w(ps, o) = 0u;
    w(ps, 0x1fc) = 1u;
    for (u32 o = 0x1cc; o <= 0x1ec; o += 4) w(ps, o) = 0u;
}

// a mount start (0x7c / 0x3f7): the definition's data (+4 the path, +8 the hit set, +0xc the mode, +0x18 a magic
// byte) mounts the screen object; a riding mount (mode 0) keeps the magic byte (+0x6cc: taken when unset, 0xff, or
// when the data's is 0xff), sets the hero's magic to the level kept (+0x87, at least 1) and the hero's creature
// +0x168 low half to 0x4000; mode not 0 unsets +0x6cc. Then on to the state at the parent's +0xc.
HfsmState* mount_start(HfsmState* self, Hfsm* h, u8* a) {
    u8* d = reinterpret_cast<u8*>(engine::push_pull_data(h));
    path_reset(a + 0x30c);
    peg_mount_c12(a, addr_of(h) + 4, s16(u16(h16(d, 0xc))), s16(u16(h16(d, 4))), u32(w(d, 8)));
    if (u16(h16(d, 0xc)) != 0) {
        a[0x6cc] = 0xff;
    } else {
        if (a[0x6cc] == 0xff || d[0x18] == 0xff) a[0x6cc] = d[0x18];
        const u8 lv = g_005775b8[0x87];
        hero_magic_level_set2(p8(u32(g_00577968)), lv ? lv : 1u);
        u8* c = p8(u32(w(p8(u32(g_00577968)), 4)));
        w(c, 0x168) = (u32(w(c, 0x168)) & 0xffff0000u) | 0x4000u;
    }
    return st(u32(w(self, 4)), 0xc);
}

// the objects in the class 25 child list of the instance at the actor's +4 +4 whose type ((+8 >> 16) & 0xfff) is
// at most 10: their +0xac set to the word `v`
void class25_set_ac(u8* a, u32 v) {
    u8* in = p8(u32(w(p8(u32(w(a, 4))), 4)));
    if (!in) return;
    for (u32 l = w(in, 0xb8 + u32(g_007eec74[25]) * 4); l; l = w(p8(l), 0)) {
        const u32 c = l - 0x14;
        u8* o = p8(c ? c - 8 : 0u);
        if (((u32(w(o, 8)) >> 16) & 0xfff) <= 10) w(o, 0xac) = v;
    }
}

u32 parent_addr(HfsmState* self) { return w(self, 4); }

// the path id (+0x34, the path state's +0x1f4) set, +0x5ee 1
void path_id_set(u8* a, u16 v) {
    h16(a, 0x5ee) = 1;
    h16(a, 0x34) = v;
    set_1f4_c7(a + 0x30c, u32(s32(s16(v))));
}
// the id the parent's +0x18 state keeps (its +4 object's +0xe)
u16 parent_path_id(HfsmState* self) { return h16(p8(u32(w(p8(u32(w(p8(parent_addr(self)), 0x18))), 4))), 0xe); }
// the parent's +4 object's +0xe
be<u16>& parent_obj_e(HfsmState* self) { return h16(p8(u32(w(p8(parent_addr(self)), 4))), 0xe); }

void post(u32 instance, u16 type) {
    HfsmMsg m{};
    m.type = type;
    m.a = 0u;
    m.b = 0u;
    m.c = 0u;
    m.d = 0u;
    engine::message_post2(ptr<engine::ObjClass>(u32(w(g_00821fc8, 0x4c))), p8(instance), &m);
}

// the actor thinks (slot 20 with 0); with +0x5e4 bit 1 its instance (+0x3c) is told 0x426
void think_and_tell(u8* a) {
    engine::vcall<void>(a, 20, 0);
    if (u32(w(a, 0x5e4)) & 1) post(w(a, 0x3c), 0x426);
}

// the object a live object handle (top 3 bits 0, its table entry's id) names; 0 for none
u32 handle_object(u32 hd) {
    if (hd & 0xe0000000u) return 0u;
    u8* e = p8(u32(g_00577518) + 8 + (hd & 0x1ff) * 12);
    return u32(w(e, 0)) == hd ? u32(w(e, 8)) : 0u;
}

// (PC test aid, b187) the leaf state an end message found (its offset in the behaviour) and the creature's
// template: its address, the data block (+0x3ac, self-relative from the template's word 0) and its bytes +0x30..+0x6f
void pegdie_leaf(Hfsm* h, const char* who) {
    if (static const bool dl = std::getenv("GOWC_PEGDIE") != nullptr; !dl) return;
    const u32 beh = w(reinterpret_cast<u8*>(h), 0x2c), cur = w(reinterpret_cast<u8*>(h), 0x30);
    std::fprintf(stderr, "[pegdie] 0x412 in %s f %u hfsm %08x leaf +%x\n", who, u32(render::g_video.frame), addr_of(h), cur - beh);
}
void pegdie_template(u8* body) {
    const u32 tm = w(body, 8), blk = addr_of(engine::vcall<u8*>(body, 33));   // (slot 33, as std_effects_reset2 reads it)
    u8* in = p8(u32(w(body, 4)));
    std::fprintf(stderr, "[pegdie] vt %08x 3ac %08x tmpl %08x blk %08x (+%x) in %08x '%.24s' bytes", u32(w(body, 0)), u32(w(body, 0x3ac)), tm, blk, blk - tm, addr_of(in),
                 reinterpret_cast<const char*>(p8(u32(w(in, 0x1c))) + 8));
    for (u32 i = 0x30; i < 0x70 && blk; i += 4) std::fprintf(stderr, "%s%08x", (i & 0xf) ? " " : " | ", u32(w(p8(blk), i)));
    std::fprintf(stderr, " | +44 %g +48 %g\n", blk ? f32(f(p8(blk), 0x44)) : 0.0f, blk ? f32(f(p8(blk), 0x48)) : 0.0f);
}

// the actor's death: the parent's +0x58 byte 0, its body (+0x38) +0x16c 0x8000, the creature's class 0x10 tree off
// and its tree asleep; the object the creature's handle (+0x1b8) names is told `type` (at its +4); the creature's
// instance's script ended
void die_sequence(HfsmState* self, u8* a, u16 type) {
    p8(parent_addr(self))[0x58] = 0;
    w(a + 0x38, 0x16c) = u32(w(a + 0x38, 0x16c)) | 0x8000u;
    actor_tree_deactivate_10_2(p8(u32(w(a, 4))));
    actor_sleep_tree2(p8(u32(w(a, 4))));
    if (const u32 o = handle_object(w(p8(u32(w(a, 4))), 0x1b8))) post(w(p8(o), 4), type);
    script_instance_end2(ptr<engine::Instance>(u32(w(p8(u32(w(a, 4))), 4))));
}

// the actor's end: its body (+0x38) +0x16c 0x8000, slot 12's object told about the body (its slot 6), the actor's
// instance's script ended
void end_sequence(u8* a) {
    if (static const bool dl = std::getenv("GOWC_PEGDIE") != nullptr; dl) {   // (PC test aid, b186; b187: the template)
        std::fprintf(stderr, "[pegdie] end f %u actor %08x\n", u32(render::g_video.frame), addr_of(a));
        pegdie_template(a + 0x38);
    }
    u8* body = a + 0x38;
    w(body, 0x16c) = u32(w(body, 0x16c)) | 0x8000u;
    u8* x = engine::vcall<u8*>(a, 12);
    engine::vcall<void>(x, 6, body);
    script_instance_end2(ptr<engine::Instance>(u32(w(a, 0x3c))));
}

// a hit-set change is refused while the active volume's (+0xb0) owner is dead (+0x30 +0x170 <= 0) and for a set
// marked "SCR_ExplodeDeath"
bool hit_set_locked(u8* hv) {
    if (u32(w(hv, 0xb0)) && f32(f(p8(u32(w(hv, 0x30))), 0x170)) <= 0.0f) return true;
    return hit_volumes_has_tag2(hv, "SCR_ExplodeDeath") != 0;
}
}  // namespace

// The behaviours' deleting destructors: the destructor (the actor at +4 destroyed, the behaviour base's table;
// vslots_c6.cpp), then the record back to its pool. NB the PS3 first stores the wrapper's own table (0x512700 /
// 0x512768) and later the base's (0x5122c8): the PC's destructors set the native base table.
// @gow2 003af400
void pegasus_behaviour_delete_c13(u8* b) {
    breakable_dtor_12c6c4_c6(b);
    pool_f9a94_b173(b);
}
// @gow2 003b0204
void pegasus_enemy_behaviour_delete_c13(u8* b) {
    breakable_dtor_826d0_c6(b);
    pool_f9f88_b173(b);
}

// the AI actor's second table (this at +0x38): its destructor slot
// @gow2 003a1d10
void ai_actor38_destruct_c13(u8* s) { ai_actor_base_destruct2(s - 0x38); }

// @gow2 00127540  the screen's path set (+0x30c +0x1f4 = id); kind 2 clears the path state first, kinds 1 and 2 then
// start the next path (0x126c48 with the screen's +4); any other kind stops after the id
void peg_path_set_c13(u8* a, u32 id, s32 kind) {
    u8* ps = a + 0x30c;
    if (std::getenv("GOWC_PEGLOG")) std::fprintf(stderr, "peg: path set %d kind %d\n", s32(id), kind);   // (PC test aid, b184)
    set_1f4_c7(ps, u32(s32(id)));
    if (kind != 1) {
        if (kind != 2) return;
        path_reset(ps);
    }
    peg_flight_next_path_c11(ps, p8(u32(w(a, 4))));
}

// ---- the Pegasus behaviour's states (a = the screen object)

// @gow2 003aedb4  (GOW1 player_s1f8_exit 0x368258's shape) leaving: the screen's actor (+0x38) bound again to its
// instance, then the parent (+4) leaves unless re-entered
void peg_state_rebind_exit_c13(HfsmState* self, HfsmState* next, Hfsm* h, HfsmMsg* msg) {
    u8* a = actor_of(h);
    actor_bind_instance2(a + 0x38, ptr<engine::Instance>(u32(w(a, 0x3c))));
    parent_exit(self, 4, next, h, msg);
}

// @gow2 003aee64  the root's messages: 0x431 / 0x432 the class 25 children's +0xac (0 / 1.0), 0x435 the instance's
// (+0x3c) +0x108 1.0 for a positive value (else 0.001), 0x436 +0x68c bit 0x400 by the value's sign; nothing taken
HfsmState* peg_root_handle_c13(HfsmState*, Hfsm* h, HfsmMsg* msg) {
    u8* a = actor_of(h);
    switch (u16(msg->type)) {
    case 0x431:
        class25_set_ac(a, 0u);
        break;
    case 0x432:
        class25_set_ac(a, 0x3f800000u);   // 1.0f
        break;
    case 0x435:
        f(p8(u32(w(a, 0x3c))), 0x108) = msg_float(msg) > 0.0f ? 1.0f : 0.001f;
        break;
    case 0x436:
        if (msg_float(msg) > 0.0f) w(a, 0x68c) = u32(w(a, 0x68c)) | 0x400u;
        else w(a, 0x68c) = u32(w(a, 0x68c)) & ~0x400u;
        break;
    default:
        break;
    }
    return nullptr;
}

// @gow2 003af028  leaving: the screen's slot 23 (the rider let go, 0x120fbc), then the parent (+4)
void peg_state_release_exit_c13(HfsmState* self, HfsmState* next, Hfsm* h, HfsmMsg* msg) {
    engine::vcall<void>(actor_of(h), 23);
    parent_exit(self, 4, next, h, msg);
}

// @gow2 003af0e8  0x7c: the mount start (on to the parent's +0xc); anything else to the parent (+4)
HfsmState* peg_mount_handle_c13(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    if (u16(msg->type) != 0x7c) return to_parent(self, 4, h, msg);
    leave(h, self, msg);
    return mount_start(self, h, actor_of(h));
}

// @gow2 003af458  the flight: 0x7c / 0x3f7 the mount start; 0x7a the actor's handle released (on to the parent's +4);
// 0x64 the screen's frame; 0x3fb a hit-set change (msg a, at once by msg b) unless locked; 0x427 a path set (msg a, b);
// anything else (and a locked change) to the parent (+4)
HfsmState* peg_flight_handle_c13(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    u8* a = actor_of(h);
    switch (u16(msg->type)) {
    case 0x7c:
    case 0x3f7:
        leave(h, self, msg);
        return mount_start(self, h, a);
    case 0x7a:
        leave(h, self, msg);
        actor_release_handle2(a + 0x38);
        return st(u32(w(self, 4)), 4);
    case 0x64:
        peg_screen_frame_c12(a);
        return nullptr;
    case 0x3fb: {
        u8* hv = p8(u32(w(p8(u32(w(a, 4))), 0x1c0)));
        if (hit_set_locked(hv)) break;
        hit_volumes_set_named2(hv, u32(msg->a), s32(u32(msg->b)));
        return nullptr;
    }
    case 0x427:
        peg_path_set_c13(a, u32(msg->a), s32(u32(msg->b)));
        return nullptr;
    default:
        break;
    }
    return to_parent(self, 4, h, msg);
}

// ---- the PegasusEnemy behaviour's states (a = the AI actor)

// @gow2 003afa34  the root's messages (self: +8 a timer): 0x423 +0x5ac = value * 16, 0x424 +0x594 = value / 1000,
// 0x42e / 0x42d +0x5e4 bit 2 off / on, 0x414 +0x19c 0.01 and a timer of msg a ms, 0x74 (that timer) +0x19c 1.0,
// 0x42a / 0x42c the actor's (+0x38) effect msg a - 1 started / stopped, 0x3fb a hit-set change unless locked (as
// the Pegasus' flight, on the creature: 0x81ad8); nothing taken
HfsmState* pegenemy_root_handle_c13(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    u8* a = actor_of(h);
    switch (u16(msg->type)) {
    case 0x423:
        f(a, 0x5ac) = msg_float(msg) * 16.0f;
        break;
    case 0x424:
        f(a, 0x594) = msg_float(msg) / 1000.0f;
        break;
    case 0x42e:
        w(a, 0x5e4) = u32(w(a, 0x5e4)) & ~2u;
        break;
    case 0x42d:
        w(a, 0x5e4) = u32(w(a, 0x5e4)) | 2u;
        break;
    case 0x74:
        if (u32(w(self, 8)) == u32(msg->a)) f(a, 0x19c) = 1.0f;
        break;
    case 0x414:
        f(a, 0x19c) = 0.01f;
        w(self, 8) = u32(engine::hfsm2_timer_start(h, u32(msg->a)));
        break;
    case 0x42a:
        actor_effects_start2(-1.0f, 0.0f, 0.0f, a + 0x38, s32(u32(msg->a) - 1));
        break;
    case 0x42c:
        actor_effects_stop2(-1.0f, 0.0f, 0.0f, a + 0x38, s32(u32(msg->a) - 1), 1);
        break;
    case 0x3fb: {
        u8* hv = p8(u32(w(a, 0x1f8)));
        if (hit_set_locked(hv)) break;
        creature_hit_set_hashed2(a, u32(msg->a), s32(u32(msg->b)));
        break;
    }
    default:
        break;
    }
    return nullptr;
}

// @gow2 003afc64  leaving: the flight path state (+0x30c) cleared, then the parent (+4)
void pegenemy_path_exit_c13(HfsmState* self, HfsmState* next, Hfsm* h, HfsmMsg* msg) {
    path_reset(actor_of(h) + 0x30c);
    parent_exit(self, 4, next, h, msg);
}

// @gow2 003afd40  leaving (parent at +8): +0x5e4 bit 0x20 off
void pegenemy_5e4_exit_c13(HfsmState* self, HfsmState* next, Hfsm* h, HfsmMsg* msg) {
    u8* a = actor_of(h);
    w(a, 0x5e4) = u32(w(a, 0x5e4)) & ~0x20u;
    parent_exit(self, 8, next, h, msg);
}

// @gow2 003afdb8  leaving: the actor's 0x816a8 (empty), then the parent (+4)
void pegenemy_nop_exit_c13(HfsmState* self, HfsmState* next, Hfsm* h, HfsmMsg* msg) {
    slot_nop_b173(actor_of(h));
    parent_exit(self, 4, next, h, msg);
}

// @gow2 003afe5c  leaving: nothing held any more when the actor is the held target (0x818ac), then the parent (+4)
void pegenemy_drop_exit_c13(HfsmState* self, HfsmState* next, Hfsm* h, HfsmMsg* msg) {
    held_target_drop_if2(addr_of(actor_of(h)));
    parent_exit(self, 4, next, h, msg);
}

// @gow2 003aff94  0x64: the actor thinks (slot 20 with 0); then, when the creature's active hit volume (+0x1c0 +0xb0)
// is not the one self's +4 names (a self-relative word there, 0 none), the owner is told 0x3f7 (taken, 0); without an
// active volume only while self's +4 is 0. Everything else (and the match) to the parent (+8).
HfsmState* pegenemy_think_handle_c13(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    if (u16(msg->type) == 0x64) {
        u8* a = actor_of(h);
        u8* hv = p8(u32(w(p8(u32(w(a, 4))), 0x1c0)));
        engine::vcall<void>(a, 20, 0);
        const u32 cur = w(hv, 0xb0);
        const u32 p = w(self, 4);
        bool post;
        if (cur) {
            post = true;
            if (p) {
                const u32 rel = w(p8(p), 0);
                const u32 named = rel ? rel + p : 0u;
                post = named != u32(w(p8(cur), 0x6c));
            }
        } else {
            post = p == 0;
        }
        if (post) {
            HfsmMsg m{};
            m.type = 0x3f7;
            m.a = 0u;
            m.b = 0u;
            m.c = 0u;
            m.d = 0u;
            engine::message_post2(ptr<engine::ObjClass>(u32(w(g_00821fc8, 0x4c))), p8(u32(w(h, 0x1c))), &m);
            return nullptr;
        }
    }
    return to_parent(self, 8, h, msg);
}

// The PegasusEnemy's order states (0x401 orders by msg a; an order leaves the current state first; "the bit" is
// +0x5e4 bit 1): order 0 0x816ac, on to the parent's +0x2c; order 2 the parent's +4 object's +0xe = msg b and the
// path id from the parent's +0x18 state, on to its +0x14; order 8 0x820b8, on to its +0x24.

// @gow2 003b025c  0x64 the actor thinks; orders 0, 2, 8 (each with the bit off); anything else to the parent (+4)
HfsmState* pegenemy_order_handle_c13(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    u8* a = actor_of(h);
    if (u16(msg->type) == 0x64) {
        engine::vcall<void>(a, 20, 0);
        return nullptr;
    }
    if (u16(msg->type) == 0x401) {
        switch (u32(msg->a)) {
        case 0:
            w(a, 0x5e4) = u32(w(a, 0x5e4)) & ~1u;
            leave(h, self, msg);
            ai_speeds_plain_b178(a);
            return st(parent_addr(self), 0x2c);
        case 2:
            w(a, 0x5e4) = u32(w(a, 0x5e4)) & ~1u;
            parent_obj_e(self) = u16(u32(msg->b));
            leave(h, self, msg);
            path_id_set(a, parent_path_id(self));
            return st(parent_addr(self), 0x14);
        case 8:
            w(a, 0x5e4) = u32(w(a, 0x5e4)) & ~1u;
            leave(h, self, msg);
            ai_circle_start_b178(a);
            return st(parent_addr(self), 0x24);
        default:
            break;
        }
    }
    return to_parent(self, 4, h, msg);
}

// @gow2 003b0494  the PegasusEnemy's top state: 0x3f0 (after leaving) its body +0x16c 0x8000 and +0x164 0, on to the
// parent's +0x44; 0x405 the death, on to +0x54; 0x412 the end, on to +0x4c; 0x3f7 (after leaving): when the parent's
// +0x10 state's object asks for it (+0xc and +4 set) its +0xc cleared and the parent's +0x18 state takes the
// creature's hit set named by its +8 +4 +4 (+0x5e4 bit 0x20 on; at once when found), on to that state; else by the
// definition's data mode (+0xc): 2 the path id from the +0x10 state's +0x18 state, on to its +0x14; 6 the bit on and,
// with a screen object holding nothing, 0x81b40, on to its +0x1c; then 8 0x820b8 (on to its +0x24), any other 0x816ac
// (on to its +0x2c). Anything else to the parent (+4).
HfsmState* pegenemy_top_handle_c13(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    u8* a = actor_of(h);
    const u16 type = msg->type;
    if (type == 0x3f0) {
        leave(h, self, msg);
        w(a + 0x38, 0x16c) = u32(w(a + 0x38, 0x16c)) | 0x8000u;
        engine::actor_set_164(reinterpret_cast<engine::Actor*>(a + 0x38), 0.0f);
        return st(parent_addr(self), 0x44);
    }
    if (type == 0x405) {
        leave(h, self, msg);
        die_sequence(self, a, type);
        return st(parent_addr(self), 0x54);
    }
    if (type == 0x412) {
        pegdie_leaf(h, "top");
        leave(h, self, msg);
        end_sequence(a);
        return st(parent_addr(self), 0x4c);
    }
    if (type != 0x3f7) return to_parent(self, 4, h, msg);
    leave(h, self, msg);
    const u32 s10 = parent_addr(self) + 0x10;
    u8* ask = p8(u32(w(p8(s10), 4)));
    if (ask[0xc] && u32(w(ask, 4))) {
        u8* s18 = p8(parent_addr(self) + 0x18);
        ask[0xc] = 0;
        u8* x = p8(u32(w(p8(u32(w(s18, 8))), 4)));
        u8* hv = p8(u32(w(p8(u32(w(a, 4))), 0x1c0)));
        w(s18, 4) = body_find_named2(hv, w(x, 4));
        w(a, 0x5e4) = u32(w(a, 0x5e4)) | 0x20u;
        if (u32(w(s18, 4))) hit_volumes_set2(-1.0f, hv, p8(u32(w(s18, 4))), 1);
        return reinterpret_cast<HfsmState*>(s18);
    }
    const s16 mode = s16(u16(h16(reinterpret_cast<u8*>(engine::push_pull_data(h)), 0xc)));
    if (mode == 2) {
        path_id_set(a, h16(p8(u32(w(p8(u32(w(p8(s10), 0x18))), 4))), 0xe));
        return st(s10, 0x14);
    }
    if (mode == 6) {
        w(a, 0x5e4) = u32(w(a, 0x5e4)) | 1u;
        if (screen_obj2() && !held_target2()) {
            ai_hold_start_b178(a);
            return st(s10, 0x1c);
        }
    }
    if (u16(h16(reinterpret_cast<u8*>(engine::push_pull_data(h)), 0xc)) == 8) {
        ai_circle_start_b178(a);
        return st(s10, 0x24);
    }
    ai_speeds_plain_b178(a);
    return st(s10, 0x2c);
}

// @gow2 003b09cc  0x64 the actor thinks (and tells 0x426 with the bit); 0x426 the bit on and, with a screen object
// standing still (+0x6a4 <= 0) holding nothing, 0x81b40 after leaving, on to the parent's +0x1c (else to the parent);
// orders 8 (bit off), 6 (bit on, taken), 0 (bit off, taken), 2 (bit kept); anything else to the parent (+4)
HfsmState* pegenemy_ready_handle_c13(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    u8* a = actor_of(h);
    const u16 type = msg->type;
    if (type == 0x64) {
        think_and_tell(a);
        return nullptr;
    }
    if (type == 0x426) {
        w(a, 0x5e4) = u32(w(a, 0x5e4)) | 1u;
        if (!screen_obj2()) return to_parent(self, 4, h, msg);
        if (f32(f(screen_obj2(), 0x6a4)) > 0.0f) return to_parent(self, 4, h, msg);
        if (held_target2()) return to_parent(self, 4, h, msg);
        leave(h, self, msg);
        ai_hold_start_b178(a);
        return st(parent_addr(self), 0x1c);
    }
    if (type == 0x401) {
        switch (u32(msg->a)) {
        case 8:
            w(a, 0x5e4) = u32(w(a, 0x5e4)) & ~1u;
            leave(h, self, msg);
            ai_circle_start_b178(a);
            return st(parent_addr(self), 0x24);
        case 6:
            w(a, 0x5e4) = u32(w(a, 0x5e4)) | 1u;
            return nullptr;
        case 0:
            w(a, 0x5e4) = u32(w(a, 0x5e4)) & ~1u;
            return nullptr;
        case 2:
            parent_obj_e(self) = u16(u32(msg->b));
            leave(h, self, msg);
            path_id_set(a, parent_path_id(self));
            return st(parent_addr(self), 0x14);
        default:
            break;
        }
    }
    return to_parent(self, 4, h, msg);
}

// @gow2 003b0cd8  0x64 the actor thinks; orders 6 (bit on) and 0 (bit off): 0x816ac after leaving, on to the parent's
// +0x2c; order 2 (bit off); anything else to the parent (+4)
HfsmState* pegenemy_hold_handle_c13(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    u8* a = actor_of(h);
    if (u16(msg->type) == 0x64) {
        engine::vcall<void>(a, 20, 0);
        return nullptr;
    }
    if (u16(msg->type) == 0x401) {
        const u32 order = msg->a;
        if (order == 6 || order == 0) {
            if (order == 6) w(a, 0x5e4) = u32(w(a, 0x5e4)) | 1u;
            else w(a, 0x5e4) = u32(w(a, 0x5e4)) & ~1u;
            leave(h, self, msg);
            ai_speeds_plain_b178(a);
            return st(parent_addr(self), 0x2c);
        }
        if (order == 2) {
            w(a, 0x5e4) = u32(w(a, 0x5e4)) & ~1u;
            parent_obj_e(self) = u16(u32(msg->b));
            leave(h, self, msg);
            path_id_set(a, parent_path_id(self));
            return st(parent_addr(self), 0x14);
        }
    }
    return to_parent(self, 4, h, msg);
}

// @gow2 003b0ed0  0x411 the path id from the parent's +4 object (+0xe), taken; 0x64 the actor thinks (and tells);
// orders 6 (bit on) / 0 (bit off): 0x816ac, on to the parent's +0x2c; 2 the path id msg b (also the parent's +4
// object's +0xe), then after leaving the one of the parent's +0x18 state, on to +0x14; 8 0x820b8, on to +0x24; 0x427
// the path id msg b (also the parent's object's), taken; anything else to the parent (+4)
HfsmState* pegenemy_path_handle_c13(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    u8* a = actor_of(h);
    const u16 type = msg->type;
    if (type == 0x411) {
        path_id_set(a, parent_obj_e(self));
        return nullptr;
    }
    if (type == 0x64) {
        think_and_tell(a);
        return nullptr;
    }
    if (type == 0x401) {
        const u32 order = msg->a;
        if (order == 6 || order == 0) {
            if (order == 6) w(a, 0x5e4) = u32(w(a, 0x5e4)) | 1u;
            else w(a, 0x5e4) = u32(w(a, 0x5e4)) & ~1u;
            leave(h, self, msg);
            ai_speeds_plain_b178(a);
            return st(parent_addr(self), 0x2c);
        }
        if (order == 2) {
            path_id_set(a, u16(u32(msg->b)));
            parent_obj_e(self) = u16(u32(msg->b));
            leave(h, self, msg);
            path_id_set(a, parent_path_id(self));
            return st(parent_addr(self), 0x14);
        }
        if (order == 8) {
            leave(h, self, msg);
            ai_circle_start_b178(a);
            return st(parent_addr(self), 0x24);
        }
    }
    if (type == 0x427) {
        path_id_set(a, u16(u32(msg->b)));
        parent_obj_e(self) = u16(u32(msg->b));
        return nullptr;
    }
    return to_parent(self, 4, h, msg);
}

// @gow2 003b1258  0x64 the actor thinks, then when slot 12's object says the actor is done (its slot 5, about the body
// +0x38): the death after leaving (told 0x405), on to the parent's +0x54 (else to the parent); 0x405 the death; any
// other to the parent (+4)
HfsmState* pegenemy_fall_handle_c13(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    u8* a = actor_of(h);
    const u16 type = msg->type;
    if (type == 0x64) {
        engine::vcall<void>(a, 20, 0);
        u8* x = engine::vcall<u8*>(a, 12);
        const u32 fx_done = engine::vcall<u32>(x, 5, a + 0x38);
        if (static const bool dl = std::getenv("GOWC_PEGDIE") != nullptr; dl)   // (PC test aid, b186: the falling state's effect clock)
            std::fprintf(stderr, "[pegdie] fall f %u actor %08x fx %08x fl %08x clock %.2f start %.2f len %.2f done %u\n",
                         u32(render::g_video.frame), addr_of(a), addr_of(x), x ? u32(w(x, 0x18)) : 0u, x ? f32(f(x, 0x14)) : 0.0f,
                         x ? f32(f(x, 0x20)) : 0.0f, x ? f32(f(x, 0x24)) : 0.0f, fx_done);
        if (!fx_done) return to_parent(self, 4, h, msg);
        leave(h, self, msg);
        die_sequence(self, a, 0x405);
        return st(parent_addr(self), 0x54);
    }
    if (type == 0x405) {
        leave(h, self, msg);
        die_sequence(self, a, type);
        return st(parent_addr(self), 0x54);
    }
    return to_parent(self, 4, h, msg);
}

// @gow2 003b1664  0x64: while the creature's active hit volume's owner is dead (+0x170 <= 0) and the volume's data
// says so (+0x6c +4 bit 0), a play ratio (its +4: +0xc over its +0x3c's +0x14, 0 without) above 0 and at least 1
// (or above 0.99) ends the actor after leaving, on to the parent's +0x4c; otherwise the actor thinks (taken). 0x412
// the end; 0x405 the death (on to +0x54); anything else to the parent (+4)
HfsmState* pegenemy_dying_handle_c13(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    u8* a = actor_of(h);
    const u16 type = msg->type;
    if (type == 0x64) {
        u8* hv = p8(u32(w(p8(u32(w(a, 4))), 0x1c0)));
        const u32 cur = w(hv, 0xb0);
        bool end = false;
        if (cur && f32(f(p8(u32(w(hv, 0x30))), 0x170)) <= 0.0f && (p8(u32(w(p8(cur), 0x6c)))[4] & 1)) {
            u8* pl = p8(u32(w(p8(cur), 4)));
            f32 len = 0.0f;
            if (u32(w(pl, 0x3c))) len = f(p8(u32(w(pl, 0x3c))), 0x14);
            const f32 r = f32(f(pl, 0xc)) / len;
            if (!(r <= 0.0f) && (!(r < 1.0f) || r > 0.99f)) end = true;
        }
        if (!end) {
            engine::vcall<void>(a, 20, 0);
            return nullptr;
        }
        leave(h, self, msg);
        end_sequence(a);
        return st(parent_addr(self), 0x4c);
    }
    if (type == 0x405) {
        leave(h, self, msg);
        die_sequence(self, a, type);
        return st(parent_addr(self), 0x54);
    }
    if (type == 0x412) {
        pegdie_leaf(h, "dying");
        leave(h, self, msg);
        end_sequence(a);
        return st(parent_addr(self), 0x4c);
    }
    return to_parent(self, 4, h, msg);
}

}  // namespace gowc::game
