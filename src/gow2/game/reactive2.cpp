// SuperMedo God of War Collection PC - decompiled GOW2: the "Reactive" behaviour (create 0xfafa8, enter 0xfb09c) and
// its reactive objects (GOW2 only). A reactive object (base constructor 0x98e4c, table 0x511d38; kept on the list
// 0x577abc) is made from a named template by its kind byte: 7 (pool 0x5775a4, table 0x511ba0) or 8 (pool 0x577504,
// table 0x5118a0: it drives a creature). Fields: +0 table, +4 the actor it drives, +8, +0xc the template, +0x10 / +0x14
// its two self-relative blocks, +0x18 flags (bit 0 always on, 4 base, 8 animating, 0x40 awake), +0x1c state (1..6),
// +0x20, +0x24, +0x28, +0x2c the current animation.
// The behaviour (0x38 bytes): +4 the reactive object, +8 the root state, four child states +0xc / +0x14 / +0x1c /
// +0x24 and a bigger one at +0x2c (its parent at +0x34).
#include "gow1/core/behavior_types.h"
#include "gow1/engine/c4_object.h"
#include "gow1/engine/model.h"
#include "gow1/engine/model_obj.h"
#include "gow1/engine/name_hash.h"
#include "gow1/engine/object.h"
#include "gow1/game/hfsm.h"
#include "gow1/mem/heap.h"
#include "gow1/game/listener.h"
#include "sdk/cxxrt.h"
#include "gow2/engine/dyna_desc.h"
#include <cmath>
#include <cstring>
#include "gow1/core/trig.h"
#include "gow1/render/view.h"
#include "gow2/game/saved_objs2.h"

namespace gowc::rope { struct Creature; u32 creature_slot14(Creature*); }   // 0x3581e0: return 0 (src/engine/game/slot_ret0.cpp)
#define RET0 reinterpret_cast<void (*)()>(gowc::rope::creature_slot14)

extern "C" {
extern gowc::u8 g_0058ccf0[];              // Reactive's type object (its dyna descriptor at +4, "hfsmReactive")
extern gowc::u8 g_005775a4[];              // the kind 7 objects' dyna descriptor
extern gowc::u8 g_00577504[];              // the kind 8 objects' dyna descriptor
extern gowc::be<gowc::u32> g_005752dc;     // set: everything always on
extern gowc::be<gowc::u32> g_0057667c;     // set: the wad's instances are being prefilled
extern gowc::be<gowc::u32> g_00575200[15]; // the entity pools: [3] the saved reactive entries
extern gowc::u8 g_00577abc[8];             // the list of every reactive object

// not decompiled yet (GOW2)
extern gowc::be<gowc::u32> g_007eec74[];   // the child-list slot of each class
extern gowc::be<gowc::u32> g_00577518;    // the object handle table (GOW1 0x53a6b4)
extern gowc::be<gowc::u32> g_00577968;    // the player (its listener; +4 the hero creature)
extern gowc::be<gowc::u32> g_00576758;    // (nonzero: the reactive creatures do not look)
extern gowc::be<gowc::f32> g_0056baf0;    // the frame step (60ths)
extern gowc::be<gowc::f32> g_0056bafc[];  // the time-scale groups' rates
// (the look choice 0x1205c is look_choice2 below)




}

namespace gowc::mem { Heap* heap_of(u32 addr); }   // 0x2624fc
namespace gowc::engine { struct Instance; void instance_def_release2(Instance* in); }   // 0x24ea98 (instance_put2.cpp)

namespace gowc::engine {
void* find_named_hash2(u32 hash, u8* level);               // 0x232f44 (named_find.cpp)
struct PushPullData;
PushPullData* push_pull_data(Hfsm* h);                     // 0xf901c (listener_base.cpp; 0xfae14 the same code)
extern const BehaviourVt k_behaviour_base_vt2;             // 0x5122c8 (chest2.cpp)
}  // namespace gowc::engine

namespace gowc::engine {
struct Actor;
void actor_set_164(Actor* a, f32 v);                       // 0x62228 (src/engine/game/actor_fields.cpp)
void message_post2(ObjClass* sys, void* instance, const void* msg);   // 0x2347b4 (post_office.cpp)
}  // namespace gowc::engine

namespace gowc::game {
struct SavedObj;
void saved_obj_save2(SavedObj* o);   // 0x39bb30 (save_stream2.cpp)
void saved_obj_load2(SavedObj* o);   // 0x39ba8c (save_stream2.cpp)
void actor_sleep_tree2(u8* a);                             // 0x65c4c (creature2.cpp)
u32 hfsm_used_up2(engine::Hfsm* h);                        // 0x20b6c (script_spawn2.cpp)
void script_event_post2(u32 event, u32 arg, u32 a, u32 b, u32 instance);   // 0x1fc8c (script_frame2.cpp)
void actor_effects_stop2(f32 a, f32 b, f32 c, u8* actor, s32 which, u8 flag);   // 0x62934 (creature2.cpp)
u8* actor_effects_start2(f32 a, f32 b, f32 c, u8* actor, s32 which);            // 0x62ae8 (creature2.cpp)
u32 hit_volumes_has_tag2(u8* hv, const char* name);        // 0xe44dc (creature2.cpp)
void actor_wake_tree2(u8* a);                              // 0x65c4c.. (creature2.cpp)
void actor_tree_deactivate_10_2(u8* a);                    // 0x66144 (creature2.cpp)
void actor_tree_activate_10_2(u8* a);                      // 0x664dc (creature2.cpp)
void reactive_obj_sleep2(u8* o, u32 sleep);                // 0x98abc (below)
u8* visited_record_of2(u32 level);                         // 0xf4648 (script_spawn2.cpp)
void reactive_done_b177(u8* o);                            // 0x98804 the object done (state 6; reactive_done_b177.cpp)
void reactive8_frame2(u8* o, u32 mode);                    // 0x71b68 (below)
f32 damage_scale2(f32 v);                                  // 0x63bd4 (enemy_block2.cpp)
f32 reactive_damage_rate2(u8* o, s32);                     // 0x9866c (below)

namespace {
using VFn = void (*)();
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
be<f32>& f(void* base, u32 off) { return at<be<f32>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }
u8* rel(u8* at_) {
    const u32 o = *reinterpret_cast<be<u32>*>(at_);
    return o ? ptr<u8>(addr_of(at_) + o) : nullptr;   // (32-bit wrap: offsets may be negative)
}
template <class R = void, class... A>
R vcall(void* o, u32 slot, A... a) {
    auto* vt = ptr<const VFn>(u32(w(o, 0)));
    return reinterpret_cast<R (*)(void*, A...)>(vt[slot])(o, a...);
}
u8* world_current_level() {
    engine::ObjClass* wc = engine::obj_class_by_index(0x16);
    return p8(wc->vt->slot_48(wc));
}
void* pool_alloc_for(u8* desc, u8* level) {
    mem::Pool* pool = engine::dyna_pool_find(desc, ptr<mem::Heap>(u32(w(level, 0x9c))));
    return pool ? mem::pool_alloc(pool) : nullptr;
}
const VFn k_saved_reactive_vt2[] = {reinterpret_cast<VFn>(gowc::game::saved_obj_dtor2), reinterpret_cast<VFn>(gowc::game::saved_reactive_destroy2), reinterpret_cast<VFn>(gowc::game::saved_reactive_kind2), reinterpret_cast<VFn>(gowc::game::saved_data_offset_14_2), reinterpret_cast<VFn>(gowc::game::saved_reactive_data_size2),
                                    reinterpret_cast<VFn>(gowc::game::saved_obj_none_a2), reinterpret_cast<VFn>(gowc::game::saved_obj_none_b2), reinterpret_cast<VFn>(saved_obj_save2), reinterpret_cast<VFn>(gowc::game::saved_live_load2), nullptr};   // 0x512080
}  // namespace

void reactive_obj_destruct2(u8* o);
void reactive_obj_free2(u8* o);   // 0x99244
// the kind 7 object's own slots (passive2.cpp)
void passive_ai_bind2(u8* o, engine::Obj* owner, u32 kind, u32 b);   // 0x8123c
u32 passive_ai_default_anim2(u8* o);                                 // 0x3a1a50
void passive_ai_set_2ee2(u8* o, u32 v);                              // 0x3a1ae4
u32 passive_ai_2ee2(u8* o);                                          // 0x3a1a44
u32 passive_ai_flag_8000_2(u8* o);                                   // 0x3a1b5c
u32 passive_ai_no_take2(u8* o);                                      // 0x3a1b24
// the kind 8 object's own slots
void reactive8_bind2(u8* o, engine::Obj* owner, u32 kind, u32 b);    // 0x718b8
void reactive8_destruct2(u8* o);                                     // 0x3a0fb4
void reactive7_destruct2(u8* o);                                     // 0x3a1ab4
void reactive7_delete2(u8* o);                                       // 0x3a1a78
void reactive7_unbind2(u8* o);                                       // 0x80c50
void reactive8_delete2(u8* o);                                       // 0x3a0f78
void reactive8_unbind2(u8* o);                                       // 0x7157c
void creature_release_extra2(u8* c);                                 // 0x9ba40 (creature2.cpp)
u32 reactive8_byte_3e8_2(u8* o);                                     // 0x3a0f6c
void reactive8_set_byte_3e8_2(u8* o, u32 v);                         // 0x3a0fe4
void creature_set_state_byte2(u8* c, u32 v);                         // 0x9c27c (creature2.cpp)
u32 reactive8_no_take2(u8* o);                                       // 0x3a100c
u32 reactive8_flag_8000_2(u8* o);                                    // 0x3a1044
void reactive8_setup2(u8* o);                                        // 0x717dc
u32 reactive8_can_leave2(u8* o, u32 state, be<u32>* ok);             // 0x71210
u32 reactive8_can_enter2(u8* o, u32 state, be<u32>* ok);             // 0x71220
u32 reactive8_enter2(u8* o, u32 state, be<u32>* ok);                 // 0x71480
void creature_movement_setup2(f32 scale, f32 shadow, u8* c, u32 flags);   // 0x9ce74 (creature2.cpp)
// its creature's parts (passive2.cpp, creature2.cpp)
void* std_effects_alloc2(u8* level);                                 // 0xde344
void std_effects_construct2(u8* e);                                  // 0xdddb0
void* creature_alloc2(u8* level);                                    // 0x9b938
void creature_construct2(u8* c, engine::Obj* owner, u8* tmpl, void* brain, u32 player);   // 0x9f120
s32 model_find_joint2(engine::Model* m, u32 hash);                   // 0x256c6c
u32 passive_ai_self_anim2(u8* o);                                    // 0x3a1b0c
void passive_ai_setup2(u8* o);                                       // 0x80e34
void passive_ai_frame2(u8* o, u32 mode);                             // 0x80d20 (passive2.cpp)
u32 passive_ai_enter2(u8* o, u32 state, be<u32>* ok, u32 arg);       // 0x80fa0
u32 passive_ai_can_leave2(u8* o, u32 state, be<u32>* ok);            // 0x80ccc
u32 passive_ai_can_enter2(u8* o, u32 state, be<u32>* ok);            // 0x80f10

// @gow2 003a0f20  slot 3 (the target query asks it): the object's slot 11 answer (its flag 0x8000 test), sign-widened
s32 reactive_slot3_2(u8* o) { return s32(vcall<u32>(o, 11)); }

namespace {
#define R(f) reinterpret_cast<VFn>(f)
const VFn k_reactive_obj_vt2[] = {
    R(reactive_obj_destruct2), R(reactive_obj_free2), R(reactive_damage_rate2), R(reactive_slot3_2), R(engine::listener_slot_4), R(sdk::pure_virtual_called), R(sdk::pure_virtual_called),
    RET0, R(sdk::pure_virtual_called), R(sdk::pure_virtual_called), RET0, RET0, RET0, RET0, R(sdk::pure_virtual_called),
    R(sdk::pure_virtual_called), R(sdk::pure_virtual_called), R(sdk::pure_virtual_called), R(sdk::pure_virtual_called)};   // 0x511d38
const VFn k_reactive7_vt2[] = {
    R(reactive7_destruct2), R(reactive7_delete2), R(reactive_damage_rate2), R(reactive_slot3_2), R(engine::listener_slot_4), R(passive_ai_bind2), R(reactive7_unbind2),
    R(passive_ai_default_anim2), R(passive_ai_set_2ee2), R(passive_ai_2ee2), RET0, R(passive_ai_flag_8000_2),
    R(passive_ai_no_take2), R(passive_ai_self_anim2), R(passive_ai_setup2), R(passive_ai_frame2), R(passive_ai_enter2),
    R(passive_ai_can_leave2), R(passive_ai_can_enter2)};   // 0x511ba0
const VFn k_reactive8_vt2[] = {
    R(reactive8_destruct2), R(reactive8_delete2), R(reactive_damage_rate2), R(reactive_slot3_2), R(engine::listener_slot_4), R(reactive8_bind2),
    R(reactive8_unbind2), RET0,
    R(reactive8_set_byte_3e8_2), R(reactive8_byte_3e8_2), RET0, R(reactive8_flag_8000_2), R(reactive8_no_take2), RET0,
    R(reactive8_setup2), R(reactive8_frame2), R(reactive8_enter2), R(reactive8_can_leave2), R(reactive8_can_enter2)};   // 0x5118a0
#undef R
}  // namespace

// @gow2 0009866c  slot 2, the damage it deals (as enemy_ai_damage_rate2): its definition's (+0xc, its data at +8)
// +8 scaled by the difficulty and hero rows
f32 reactive_damage_rate2(u8* o, s32) { return damage_scale2(f(rel(p8(w(o, 0xc)) + 8), 8)); }

// @gow2 00098e4c @gow2 00099178  the base: no actor, state 1, flags 4 (5 when always on), added to the end of the list 0x577abc
void reactive_obj_construct2(u8* o) {
    w(o, 0) = 0x005113c8u;   // (the listener base's table first, as the PS3 does)
    w(o, 8) = 0u;
    w(o, 0x1c) = 1u;
    w(o, 4) = 0u;
    w(o, 0) = addr_of(k_reactive_obj_vt2);
    w(o, 0x20) = 0u;
    w(o, 0x2c) = 0u;
    w(o, 0xc) = 0u;
    w(o, 0x24) = 0u;
    w(o, 0x28) = 0u;
    w(o, 0x18) = (u32(g_005752dc) != 0 || u32(g_0057667c) != 0) ? 5u : 4u;
    auto* n = static_cast<u8*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
    u8* head = g_00577abc;
    w(n, 4) = 0u;
    w(n, 8) = addr_of(o);
    const u32 tail = w(head, 4);
    w(n, 0) = addr_of(head);
    w(head, 4) = addr_of(n);
    w(n, 4) = tail;
    w(p8(tail), 0) = addr_of(n);
}

// @gow2 0009931c @gow2 00098740  slot 0 (0x98740 the same code, called by the kinds' destructors): off the list,
// back to the listener base's table
void reactive_obj_destruct2(u8* o) {
    w(o, 0) = addr_of(k_reactive_obj_vt2);
    u8* head = g_00577abc;
    u8* n = nullptr;
    for (u32 a = w(head, 0); a != addr_of(head); a = w(p8(a), 0)) {
        if (u32(w(p8(a), 8)) == addr_of(o)) {
            n = p8(a);
            break;
        }
    }
    // (the PS3 code assumes it is there)
    const u32 prev = w(n, 4);
    w(p8(prev), 0) = w(n, 0);
    const u32 next = w(n, 0);
    w(n, 0) = 0u;
    w(p8(next), 4) = prev;
    w(n, 4) = 0u;
    mem::pool_free(mem::g_heaps.pool_12.get(), n);
    w(o, 0) = 0x005113c8u;
}

// @gow2 00099244  slot 1: destroyed (as slot 0) and freed
void reactive_obj_free2(u8* o) {
    reactive_obj_destruct2(o);
    mem::free_checked(o);
}

// @gow2 00080b34 @gow2 00080b6c  a kind 7 object (base, then its table)
void reactive7_construct2(u8* o) {
    reactive_obj_construct2(o);
    w(o, 0) = addr_of(k_reactive7_vt2);
}

// @gow2 000715f8 @gow2 00071368  a kind 8 object (base, its table, its +0x30 block cleared, +0x20 -1.0, +0x78 -1)
void reactive8_construct2(u8* o) {
    reactive_obj_construct2(o);
    w(o, 0) = addr_of(k_reactive8_vt2);
    w(o, 0x30 + 0x44) = 0u;   // 0x11a34
    w(o, 0x30) = 0u;
    at<be<f32>>(o, 0x20) = -1.0f;
    w(o, 0x78) = 0xffffffffu;
}

// @gow2 000981cc  the template and its two blocks
void reactive_obj_set_template2(u8* o, u8* t) {
    w(o, 0xc) = addr_of(t);
    if (t) {
        w(o, 0x10) = addr_of(rel(t));
        w(o, 0x14) = addr_of(rel(t + 4));
        return;
    }
    w(o, 0x14) = 0u;
    w(o, 0x10) = 0u;
}

// @gow2 00099018  a reactive object from the template named by `hash` (null: none, or a kind other than 7 / 8)
u8* reactive_obj_create2(u32 hash) {
    auto* t = static_cast<u8*>(engine::find_named_hash2(hash, nullptr));
    if (!t) return nullptr;
    const u8* kind = rel(t + 4);
    u8* o;
    if (*kind == 7) {
        o = static_cast<u8*>(pool_alloc_for(g_005775a4, world_current_level()));
        reactive7_construct2(o);
    } else if (*kind == 8) {
        o = static_cast<u8*>(pool_alloc_for(g_00577504, world_current_level()));
        reactive8_construct2(o);
        w(o, 0x18) = u32(w(o, 0x18)) | 2u;
    } else {
        return nullptr;
    }
    reactive_obj_set_template2(o, t);
    return o;
}

// @gow2 00098348  may it enter `state` (slot 18; 1 when the slot does not say)
u32 reactive_obj_may_enter2(u8* o, u32 state) {
    be<u32> ok = 0u;
    if (!vcall<u32>(o, 18, state, &ok)) return 1;
    return ok;
}

// @gow2 00098288  may it leave for `state` (slot 17; when the slot does not say: in state 5, slot 11)
u32 reactive_obj_may_leave2(u8* o, u32 state) {
    be<u32> ok = 0u;
    if (vcall<u32>(o, 17, state, &ok)) return ok;
    if (u32(w(o, 0x1c)) != 5) return 0;
    return vcall<u32>(o, 11);
}

// @gow2 000983a4  into `state` when it may enter it: slot 16 (`arg`) decides (yes when it does not say); the state
// set (+0x1c) on yes
u32 reactive_obj_enter2(u8* o, u32 state, u32 arg) {
    be<u32> ok = 0u;
    if (!reactive_obj_may_enter2(o, state)) return 0;
    if (!vcall<u32>(o, 16, state, &ok, arg)) ok = 1u;
    if (u32(ok)) w(o, 0x1c) = state;
    return ok;
}

// @gow2 00098468  the state change (1 when already there): from 1..3 to anything (to 4 only when slot 12 allows);
// from 4 to 6, or to 3 when it may leave for 4; from 5 to 6 when it may leave for 5; nothing else
u32 reactive_obj_set_state2(u8* o, u32 state, u32 arg) {
    const s32 cur = s32(u32(w(o, 0x1c)));
    if (s32(state) == cur) return 1;
    if (cur == 4) {
        if (state == 6) return reactive_obj_enter2(o, state, arg);
        if (state != 3) return 0;
        if (!reactive_obj_may_leave2(o, 4)) return 0;
        return reactive_obj_enter2(o, state, arg);
    }
    if (cur > 4) {
        if (cur != 5 || state != 6) return 0;
        if (!reactive_obj_may_leave2(o, 5)) return 0;
        return reactive_obj_enter2(o, state, arg);
    }
    if (cur < 1) return 0;
    if (state == 4) {
        const u32 r = vcall<u32>(o, 12);
        if (!r) return r;
    }
    return reactive_obj_enter2(o, state, arg);
}

// @gow2 0009821c  the object stopped (slot 6) and deleted (slot 1)
void reactive_obj_delete2(u8* o) {
    vcall(o, 6);
    vcall(o, 1);
}

// @gow2 00098980  its actor's instance tree woken, the instance's +0xf8 0, flag 0x40
void reactive_obj_wake2(u8* o) {
    actor_wake_tree2(p8(w(o, 4)));
    w(p8(w(p8(w(o, 4)), 4)), 0xf8) = 0u;
    w(o, 0x18) = u32(w(o, 0x18)) | 0x40u;
}

// @gow2 000ec2e0  the hit volumes' set changed to `set` (none: nothing): +0xba 0, +0xb9 0xff; then either at once
// (0xebfe8, at `t`) or blended in (0xe3afc, 1.0)
void hit_volumes_start_now2(f32 t, u8* hv, u32 drop, u8* set);   // 0xebfe8 (hit_volume2.cpp)
void hit_volumes_queue2(f32 t, u8* hv, u8* set);                  // 0xe3afc (hit_volume2.cpp)
void hit_volumes_set2(f32 t, void* hv, u8* set, u32 now) {
    if (!set) return;
    auto* b = static_cast<u8*>(hv);
    b[0xba] = 0;
    b[0xb9] = 0xff;
    if (!now) {
        hit_volumes_queue2(1.0f, b, set);
        return;
    }
    hit_volumes_start_now2(t, b, 0, set);
}

u32 hit_volumes_find2(u8* hv, u32 set);   // 0xe46b0 (hit_volume2.cpp)
void hit_volumes_drop2(u8* hv, u32 m);     // 0xe55ec (hit_volume2.cpp)

// @gow2 00098a2c  message 0x3fb (a hit): the move named by `hash` (any level) put on the actor's body (+0x1c0) at
// once when `now`, else blended in
void reactive_obj_hit_move2(u8* o, u32 hash, s32 now) {
    if (void* set = engine::find_named_hash2(hash, nullptr))
        hit_volumes_set2(-1.0f, p8(w(p8(w(o, 4)), 0x1c0)), static_cast<u8*>(set), u32(now));
}

// @gow2 000989d8 @gow2 000464c0 @gow2 0008cb40  message 0x42f: the move playing `set` taken off the actor's body
void reactive_obj_move_stop2(u8* o, u32 set) {
    u8* hv = p8(w(p8(w(o, 4)), 0x1c0));
    if (const u32 m = hit_volumes_find2(hv, set)) hit_volumes_drop2(hv, m);
}

// @gow2 000986bc  the animation `anim` on its actor's body (+0x1c0), flag 8; none: cleared, flag 8 off
void reactive_obj_animate2(u8* o, u32 anim) {
    if (anim) {
        hit_volumes_set2(-1.0f, p8(w(p8(w(o, 4)), 0x1c0)), p8(anim), 1);
        w(o, 0x18) = u32(w(o, 0x18)) | 8u;
        return;
    }
    w(o, 0x2c) = 0u;
    w(o, 0x18) = u32(w(o, 0x18)) & ~8u;
}

// @gow2 00098a94  the current animation (+0x2c); started unless the template's +0x14 block has flag 0x4000
void reactive_obj_set_anim2(u8* o, u32 anim) {
    w(o, 0x2c) = anim;
    if (at<be<u16>>(p8(w(o, 0x14)), 2) & 0x4000) return;
    reactive_obj_animate2(o, anim);
}

// @gow2 00098abc  messages 0x3f9 (sleep 1) / 0x3fa (0): asleep (flag 0x10 of +0x18) the object's instance loses
// kind bit 0x80000 when the object has flag 2, its animation player (class 3's child) is deactivated and its tree's
// class 0x10 objects go off; woken, bit 0x80000 comes back from flag 2, the animation player is activated and the
// class 0x10 objects come on. Nothing when it already is that way
void reactive_obj_sleep2(u8* o, u32 sleep) {
    const u32 fl = w(o, 0x18);
    if (sleep ? (fl & 0x10) != 0 : (fl & 0x10) == 0) return;
    u8* a = p8(w(o, 4));
    u8* in = p8(w(a, 4));
    if (sleep) w(in, 0xec) = u32(w(in, 0xec)) & ((fl & 2) ? 0xfff7ffffu : 0xffffffffu);
    else w(in, 0xec) = u32(w(in, 0xec)) | (((fl >> 1) & 1u) << 19);
    const u32 link = w(in, 0xb8 + u32(g_007eec74[3]) * 4);
    if (link && link != 0x14) {
        auto* anim = ptr<engine::ObjHdr>(link - 0x14);
        engine::ObjClass* cls = engine::obj_class_of(anim);
        if (sleep) cls->vt->deactivate(cls, anim);
        else cls->vt->activate(cls, anim);
    }
    if (sleep) {
        actor_tree_deactivate_10_2(a);
        w(o, 0x18) = u32(w(o, 0x18)) | 0x10u;
    } else {
        actor_tree_activate_10_2(a);
        w(o, 0x18) = u32(w(o, 0x18)) & ~0x10u;
    }
}

// @gow2 00098c74  the object's target: the hero (the first live handle of the hero instance's +0xf4 list) unless
// there is no player or its template's +0x14 block has flag 0x2000 (then none, +0x24 0); the handle goes to its
// actor's hit volumes (+0x48) and, when it names a live object, that one's aim point (slot 32, 0) to the volumes'
// +0x20 with +0x5c -1. Returns the hero creature (0: none)
u32 reactive_obj_target2(u8* o) {
    u32 hero = 0;
    w(o, 0x24) = 0u;
    if (const u32 pl = g_00577968; pl && !(at<be<u16>>(p8(w(o, 0x14)), 2) & 0x2000)) {
        hero = w(p8(pl), 4);
        if (u8* head = p8(w(p8(w(p8(hero), 4)), 0xf4))) {
            for (u8* n = p8(w(head, 0)); n != head; n = p8(w(n, 0))) {
                if (!(u32(w(n, 8)) & 0xe0000000u)) {
                    w(o, 0x24) = u32(w(n, 8));
                    break;
                }
            }
        }
    }
    const u32 h = w(o, 0x24);
    u8* hv = p8(w(p8(w(o, 4)), 0x1c0));
    w(hv, 0x48) = h;
    if (h & 0xe0000000u) return hero;
    u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
    if (u32(w(e, 0)) != h) return hero;
    u8* t = p8(w(e, 8));
    if (!t) return hero;
    engine::Vec4 v;
    void* const* vt = reinterpret_cast<bep<void* const>*>(t)->get();
    reinterpret_cast<void (*)(engine::Vec4*, u8*, u32)>(vt[32])(&v, t, 0);
    f(hv, 0x20) = f32(v.x);
    f(hv, 0x24) = f32(v.y);
    f(hv, 0x28) = f32(v.z);
    f(hv, 0x2c) = f32(v.w);
    f(hv, 0x5c) = -1.0f;   // TOC 0x53a9a0
    return hero;
}

// @gow2 000e3bcc @gow2 000e460c  the body's named object by hash in its level (+0x30 -> +0xc)
u32 body_find_named2(u8* body, u32 hash) {
    return addr_of(engine::find_named_hash2(hash, p8(w(p8(w(body, 0x30)), 0xc))));
}

// @gow2 000196a4  one saved entry from the entity pools' [3]
void* saved_reactive_alloc2(u32) { return mem::pool_alloc(ptr<mem::Pool>(u32(g_00575200[3]))); }

// @gow2 000f4c34  the instance's entry in its level's record (list +0x68; found, or added at the end) points at the
// object; 1 and its 20 saved state bytes when that entry was saved
u32 saved_reactive_find2(u8* in, u8* state, u8* o) {
    engine::ObjClass* c1 = engine::obj_class_by_index(engine::kClassInstance);
    auto* lvl = static_cast<u8*>(c1->vt->slot_50(c1, reinterpret_cast<engine::ObjHdr*>(in)));
    u8* r = visited_record_of2(w(lvl, 0x88));
    if (!r) return 0;
    u8* head = r + 0x68;
    const u16 id = at<be<u16>>(p8(w(in, 0x1c)), 0x20);
    for (u32 n = w(head, 0); n != addr_of(head); n = w(p8(n), 0)) {
        u8* e = n ? p8(n - 4) : nullptr;
        if (at<be<u16>>(e, 0x14) != id) continue;
        w(e, 0xc) = addr_of(o);
        if (!u32(w(e, 0x10))) return 0;
        std::memcpy(state, e + 0x16, 20);
        return 1;
    }
    auto* e = static_cast<u8*>(saved_reactive_alloc2(0x2c));
    w(e, 8) = 0u;
    w(e, 4) = 0u;
    saved_obj_dtor2(e);   // (the base table 0x5112f0 first)
    w(e, 0xc) = addr_of(o);
    w(e, 0) = addr_of(k_saved_reactive_vt2);
    w(e, 0x10) = 0u;
    at<be<u16>>(e, 0x14) = id;
    const u32 tail = w(r, 0x6c);
    w(e, 4) = addr_of(head);
    w(r, 0x6c) = addr_of(e + 4);
    w(e, 8) = tail;
    w(p8(tail), 0) = addr_of(e + 4);
    return 0;
}

// @gow2 000993e0  a saved object put back: its instance at the saved position (state +0..+8, w 1), its actor's +0x164
// from the saved half +0x12; one not always on whose instance is marked 0x800000 and whose actor is spent (+0x170 <=
// 0) is told 0x405 at once unless the template's +0x14 block has flag 0x8000
void reactive_obj_restore2(u8* o) {
    u8* a = p8(w(o, 4));
    u8 state[20];
    if (!saved_reactive_find2(p8(w(a, 4)), state, o)) return;
    u8* in = p8(w(a, 4));
    auto* m = reinterpret_cast<be<f32>*>(in + 0x20);
    m[12] = at<be<f32>>(state, 0);
    m[13] = at<be<f32>>(state, 4);
    m[14] = at<be<f32>>(state, 8);
    m[15] = 1.0f;
    engine::node_touch(reinterpret_cast<engine::Node*>(in));
    engine::actor_set_164(reinterpret_cast<engine::Actor*>(a), f32(s32(at<be<s16>>(state, 0x12))));
    if (u32(w(o, 0x18)) & 1) return;
    if (!(u32(w(p8(w(a, 4)), 0xec)) & 0x800000)) return;
    if (!(f32(f(a, 0x170)) <= 0.0f)) return;
    if (at<be<u16>>(p8(w(o, 0x14)), 2) & 0x8000) return;
    u8 msg[0x14] = {};
    at<be<u16>>(msg, 0) = 0x405;
    engine::message_post2(engine::obj_class_by_index(0x13), p8(w(a, 4)), msg);
}

// @gow2 000995a8  the object's frame (message 100; `arg` the state's kind): a fresh one (flag 4) is restored (when not
// always on) and its animation started when the template asks (+0x14 block flag 0x4000); else the +0x60 countdown
// (its instance's +0xf8 -1 when it runs out), an animation no longer the body's own let go (flag 8), then slot 15
// unless flag 0x10
void reactive_obj_frame2(u8* o, u32 arg) {
    u32 fl = w(o, 0x18);
    if (fl & 4) {
        w(o, 0x18) = fl & ~4u;
        if (!(fl & 1)) reactive_obj_restore2(o);
        if (at<be<u16>>(p8(w(o, 0x14)), 2) & 0x4000) reactive_obj_animate2(o, w(o, 0x2c));
        return;
    }
    if (fl & 0x60) {
        const u32 n = ((fl & 0x60) - 0x20) & 0x60;
        fl = (fl & ~0x60u) | n;
        w(o, 0x18) = fl;
        if (!n) {
            w(p8(w(p8(w(o, 4)), 4)), 0xf8) = 0xffffffffu;
            fl = w(o, 0x18);
        }
    }
    if (fl & 8) {
        if (u8* body = p8(w(p8(w(o, 4)), 0x1c0))) {
            if (u8* cur = p8(w(body, 0xb0))) {
                u8* p = p8(w(o, 0x2c));
                const u32 anim = p ? addr_of(rel(p)) : 0u;
                if (anim != u32(w(cur, 0x6c))) {
                    w(o, 0x2c) = 0u;
                    fl &= ~8u;
                    w(o, 0x18) = fl;
                }
            }
        }
    }
    if (fl & 0x10) return;
    vcall(o, 15, arg);
}

}  // namespace gowc::game

namespace gowc::engine {

namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
be<f32>& f(void* base, u32 off) { return at<be<f32>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }
using VFn = void (*)();
template <class R = void, class... A>
R rcall(void* o, u32 slot, A... a) {
    auto* vt = ptr<const VFn>(u32(w(o, 0)));
    return reinterpret_cast<R (*)(void*, A...)>(vt[slot])(o, a...);
}

struct Reactive2 : Behaviour {
    bep<u8> object;            // 0x04
    HfsmState root;            // 0x08
    HfsmChildState s[4];       // 0x0c
    HfsmState last;            // 0x2c
    be<u32> _30;               // 0x30
    bep<HfsmState> last_parent;   // 0x34
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(Reactive2, root, 0x08);
GOWC_OFFSET(Reactive2, last, 0x2c);
#pragma clang diagnostic pop
GOWC_SIZE(Reactive2, 0x38);

using HandleFn = HfsmState* (*)(HfsmState*, Hfsm*, HfsmMsg*);
using ExitFn = void (*)(HfsmState*, HfsmState*, Hfsm*, HfsmMsg*);
#define HF(a) reinterpret_cast<HandleFn>(a)
#define EF(a) reinterpret_cast<ExitFn>(a)
}  // namespace
}  // namespace gowc::engine

namespace gowc::foe {
void enemy1_exit_none(engine::HfsmState*, engine::HfsmState*, engine::Hfsm*, engine::HfsmMsg*);   // 0x3add70
void enemy1_child_exit(engine::HfsmState*, engine::HfsmState*, engine::Hfsm*, engine::HfsmMsg*);  // 0x3add7c
void enemy1_data_child_exit(engine::HfsmState*, engine::HfsmState*, engine::Hfsm*, engine::HfsmMsg*);   // 0x3b331c
}  // namespace gowc::foe

namespace gowc::game {
void reactive_obj_frame2(u8* o, u32 arg);   // 0x995a8 above
}  // namespace gowc::game

namespace gowc::engine {
HfsmState* reactive_root_handle2(HfsmState* self, Hfsm* h, HfsmMsg* msg);
HfsmState* reactive_idle_handle2(HfsmState* self, Hfsm* h, HfsmMsg* msg);
HfsmState* reactive_s1_handle2(HfsmState* self, Hfsm* h, HfsmMsg* msg);
HfsmState* reactive_s2_handle2(HfsmState* self, Hfsm* h, HfsmMsg* msg);
HfsmState* reactive_s3_handle2(HfsmState* self, Hfsm* h, HfsmMsg* msg);
HfsmState* reactive_done_handle2(HfsmState* self, Hfsm* h, HfsmMsg* msg);
void reactive_destruct2(Behaviour* b);
void reactive_destroy2(Behaviour* b);
HfsmState* reactive_enter2(Behaviour* b, Hfsm* h, HfsmMsg*);

namespace {
const BehaviourVt k_reactive_vt2 = {reactive_destruct2, reactive_destroy2, reactive_enter2};   // 0x512950
// (the exits 0x3b31ac..0x3b32c0 are copies of enemy1_child_exit, the done state's 0x3b331c of enemy1_data_child_exit;
// 0x3b31a8 the root's: nothing)
const HfsmStateVt k_reactive_root_vt2 = {reactive_root_handle2, foe::enemy1_exit_none};   // 0x512988
const HfsmStateVt k_reactive_state_vt2[5] = {
    {reactive_idle_handle2, foe::enemy1_child_exit},   // 0x512998
    {reactive_s1_handle2, foe::enemy1_child_exit},     // 0x5129a8
    {reactive_s2_handle2, foe::enemy1_child_exit},     // 0x5129b8
    {reactive_s3_handle2, foe::enemy1_child_exit},     // 0x5129c8
    // (issue #73) the done state's parent is at +8 (its countdown byte at +4): with the plain child exit, an HFSM
    // freed in this state (a level unloading, e.g. entering the Colossus) took the countdown (0x0b000000) for its parent
    {reactive_done_handle2, foe::enemy1_data_child_exit},   // 0x5129d8
};
}  // namespace

namespace {
// GOW2's HFSM: the behaviour at +0x2c, the current state at +0x30
Reactive2* reactive_of(Hfsm* h) { return ptr<Reactive2>(u32(w(h, 0x2c))); }
void exit_current(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    HfsmState* cur = ptr<HfsmState>(u32(w(h, 0x30)));
    cur->vt->exit(cur, self, h, msg);
}
HfsmState* parent_of(HfsmState* self) { return static_cast<HfsmChildState*>(self)->parent.get(); }
HfsmState* sibling(HfsmState* root, u32 off) { return reinterpret_cast<HfsmState*>(reinterpret_cast<u8*>(root) + off); }
HfsmState* to_parent(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    HfsmState* p = parent_of(self);
    return p->vt->handle(p, h, msg);
}
u32 msg_word(HfsmMsg* msg, u32 off) { return w(msg, off); }
// into the last state (6 done): its countdown 4, the object and its actor finished, the actor's tree asleep
HfsmState* reactive_finish(HfsmState* self, u8* o) {
    HfsmState* root = parent_of(self);
    reinterpret_cast<u8*>(root)[0x28] = 4;
    game::reactive_done_b177(o);
    game::actor_tree_deactivate_10_2(p8(w(o, 4)));
    game::actor_sleep_tree2(p8(w(o, 4)));
    return sibling(root, 0x24);
}
}  // namespace

// @gow2 003b3474  the root: 0x7a (a fresh object not always on restored), 0x415 (+0x28 set), 0x3fb (a hit taken unless
// the actor says no (slot 28) or, without the template's flag 8, its body is spent or marked SCR_ExplodeDeath), 0x42f,
// 0x433 / 0x434 (the actor's flag 0x40000 on / off), 0x3f9 / 0x3fa (unless from itself), 0x42a / 0x42c (effect n-1 on /
// off); nothing else
HfsmState* reactive_root_handle2(HfsmState*, Hfsm* h, HfsmMsg* msg) {
    u8* o = reactive_of(h)->object.get();
    switch (u16(msg->type)) {
    case 0x7a: {
        const u32 fl = w(o, 0x18);
        if ((fl & 4) && !(fl & 1)) game::reactive_obj_restore2(o);
        return nullptr;
    }
    case 0x415:
        w(o, 0x28) = msg_word(msg, 4);
        return nullptr;
    case 0x3fb: {
        u8* a = p8(w(o, 4));
        u8* body = p8(w(a, 0x1c0));
        if (rcall<u32>(a, 28)) return nullptr;
        if (!(at<be<u16>>(p8(w(o, 0x10)), 0xe) & 8)) {
            if (u32(w(body, 0xb0)) && f32(f(p8(w(body, 0x30)), 0x170)) <= 0.0f) return nullptr;
            if (game::hit_volumes_has_tag2(body, "SCR_ExplodeDeath")) return nullptr;
        }
        game::reactive_obj_hit_move2(o, msg_word(msg, 4), s32(msg_word(msg, 8)));
        return nullptr;
    }
    case 0x42f:
        game::reactive_obj_move_stop2(o, msg_word(msg, 4));
        return nullptr;
    case 0x433: {
        u8* a = p8(w(o, 4));
        w(a, 0x16c) = u32(w(a, 0x16c)) | 0x40000u;
        return nullptr;
    }
    case 0x434: {
        u8* a = p8(w(o, 4));
        w(a, 0x16c) = u32(w(a, 0x16c)) & ~0x40000u;
        return nullptr;
    }
    case 0x3f9:
    case 0x3fa:
        if (msg_word(msg, 0x10) != u32(w(p8(w(o, 4)), 4)) || msg_word(msg, 4) != addr_of(o))
            game::reactive_obj_sleep2(o, u16(msg->type) == 0x3f9 ? 1u : 0u);
        return nullptr;
    case 0x42a:
        game::actor_effects_start2(-1.0f, 0.0f, 0.0f, p8(w(o, 4)), s32(msg_word(msg, 4)) - 1);
        return nullptr;
    case 0x42c:
        game::actor_effects_stop2(-1.0f, 0.0f, 0.0f, p8(w(o, 4)), s32(msg_word(msg, 4)) - 1, 1);
        return nullptr;
    default:
        return nullptr;
    }
}

// @gow2 003b3378  state 1 (idle): 100 tries state 3 (to the second child state)
HfsmState* reactive_idle_handle2(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    if (u16(msg->type) == 100 && game::reactive_obj_set_state2(reactive_of(h)->object.get(), 3, 0)) {
        exit_current(self, h, msg);
        return sibling(parent_of(self), 0xc);
    }
    return to_parent(self, h, msg);
}

// @gow2 003b3be0  the second child state: 100 the frame (0); 0x407 to state 4 (third child), 0x3f0 / 0x412 to state 5
// (fourth child; the handle in +0x28 told 0x405), 0x405 to state 6 (done)
HfsmState* reactive_s1_handle2(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    u8* o = reactive_of(h)->object.get();
    const u16 type = msg->type;
    if (type == 100) {
        game::reactive_obj_frame2(o, 0);
        return nullptr;
    }
    if (type == 0x407) {
        if (game::reactive_obj_set_state2(o, 4, 0)) {
            exit_current(self, h, msg);
            return sibling(parent_of(self), 0x14);
        }
    } else if (type == 0x3f0 || type == 0x412) {
        if (game::reactive_obj_set_state2(o, 5, 0)) {
            exit_current(self, h, msg);
            o = reactive_of(h)->object.get();
            const u32 handle = w(o, 0x28);
            const u32 entry = u32(g_00577518) + (handle & 0x1ff) * 12 + 8;
            if (u32(*ptr<be<u32>>(entry)) == handle) {
                if (const u32 target = *ptr<be<u32>>(entry + 4)) {
                    u8 m[0x14] = {};
                    at<be<u16>>(m, 0) = 0x405;
                    message_post2(obj_class_by_index(0x13), ptr<void>(target), m);
                }
            }
            return sibling(parent_of(self), 0x1c);
        }
    } else if (type == 0x405) {
        if (game::reactive_obj_set_state2(o, 6, 0)) {
            exit_current(self, h, msg);
            return reactive_finish(self, reactive_of(h)->object.get());
        }
    }
    return to_parent(self, h, msg);
}

// @gow2 003b3804  the third child state: 100 the frame (1), then back to state 3 when it may; 0x3f0 / 0x405 / 0x412 to
// state 6 (done; event 0x416 for its instance)
HfsmState* reactive_s2_handle2(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    u8* o = reactive_of(h)->object.get();
    const u16 type = msg->type;
    if (type == 100) {
        game::reactive_obj_frame2(o, 1);
        if (game::reactive_obj_set_state2(reactive_of(h)->object.get(), 3, 0)) {
            exit_current(self, h, msg);
            return sibling(parent_of(self), 0xc);
        }
    } else if (type == 0x3f0 || type == 0x405 || type == 0x412) {
        if (game::reactive_obj_set_state2(o, 6, 0)) {
            exit_current(self, h, msg);
            o = reactive_of(h)->object.get();
            game::script_event_post2(0x416, 0, 0, 0, w(p8(w(o, 4)), 4));
            return reactive_finish(self, reactive_of(h)->object.get());
        }
    }
    return to_parent(self, h, msg);
}

// @gow2 003b3ed8  the fourth child state: 100 the frame (2), then to state 6 (done) when it may
HfsmState* reactive_s3_handle2(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    if (u16(msg->type) == 100) {
        game::reactive_obj_frame2(reactive_of(h)->object.get(), 2);
        if (game::reactive_obj_set_state2(reactive_of(h)->object.get(), 6, 0)) {
            exit_current(self, h, msg);
            return reactive_finish(self, reactive_of(h)->object.get());
        }
    }
    return to_parent(self, h, msg);
}

// @gow2 003b376c  the last state (done; its parent at +8): 100 counts its byte +4 down; at 0 the HFSM is used up first
HfsmState* reactive_done_handle2(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    u8* st = reinterpret_cast<u8*>(self);
    if (u16(msg->type) != 100) {
        HfsmState* p = ptr<HfsmState>(u32(w(st, 8)));
        return p->vt->handle(p, h, msg);
    }
    if (!st[4]) game::hfsm_used_up2(h);
    st[4] = u8(st[4] - 1);
    return nullptr;
}

// @gow2 000faef4  back to the "hfsmReactive" pool of its heap
void reactive_free2(Behaviour* b) {
    if (mem::Pool* pool = dyna_pool_find(g_0058ccf0 + 4, mem::heap_of(addr_of(b)))) mem::pool_free(pool, b);
}

// @gow2 003b3b7c  its object stopped and deleted, then the base's table
void reactive_destruct2(Behaviour* bb) {
    auto* b = static_cast<Reactive2*>(bb);
    b->vt = &k_reactive_vt2;
    if (u8* o = b->object.get()) game::reactive_obj_delete2(o);
    b->object = nullptr;
    b->vt = &k_behaviour_base_vt2;
}

// @gow2 003b3b08  ... and freed
void reactive_destroy2(Behaviour* b) {
    reactive_destruct2(b);
    reactive_free2(b);
}

// @gow2 000fb09c  the object from the data's name hash (+0), bound to the HFSM's object (slot 5: data +0xc, +6, the
// half +6), slot 8 with the byte +0x16, woken; unless always on, a saved entry without flag 8 in its byte 15 keeps
// the state as it is; otherwise its animation: the one named by the data's +8 in its body's level, else slot 7's;
// the first child state
HfsmState* reactive_enter2(Behaviour* bb, Hfsm* h, HfsmMsg*) {
    auto* b = static_cast<Reactive2*>(bb);
    auto* d = reinterpret_cast<u8*>(push_pull_data(h));
    u8* o = game::reactive_obj_create2(u32(w(d, 0)));
    b->object = o;
    d = reinterpret_cast<u8*>(push_pull_data(h));
    rcall(o, 5, &h->obj, u32(at<be<u16>>(d, 0xc)), u32(at<be<u16>>(d, 6)));
    d = reinterpret_cast<u8*>(push_pull_data(h));
    rcall(b->object.get(), 8, u32(d[0x16]));
    game::reactive_obj_wake2(b->object.get());
    o = b->object.get();
    if (!(u32(w(o, 0x18)) & 1)) {
        u8 state[20] = {};
        if (game::saved_reactive_find2(p8(w(p8(w(o, 4)), 4)), state, o)) {
            if (!(state[15] & 8)) return &b->s[0];
            o = b->object.get();
        } else {
            o = b->object.get();
        }
    }
    d = reinterpret_cast<u8*>(push_pull_data(h));
    u32 anim = game::body_find_named2(p8(w(p8(w(o, 4)), 0x1c0)), u32(w(d, 8)));
    if (!anim) anim = rcall<u32>(b->object.get(), 7);
    game::reactive_obj_set_anim2(b->object.get(), anim);
    return &b->s[0];
}

// @gow2 000faf58  a Reactive from its pool of the level's heap
Reactive2* reactive_alloc2(u8* level) {
    mem::Pool* pool = dyna_pool_find(g_0058ccf0 + 4, ptr<mem::Heap>(u32(w(level, 0x9c))));
    return pool ? static_cast<Reactive2*>(mem::pool_alloc(pool)) : nullptr;
}

// @gow2 000fafa8  Reactive's behaviour-type create slot
void* reactive_create2(behavior::BehaviorType*) {
    ObjClass* wc = obj_class_by_index(0x16);
    Reactive2* o = reactive_alloc2(p8(wc->vt->slot_48(wc)));
    o->root.vt = &k_reactive_root_vt2;
    o->vt = &k_reactive_vt2;
    o->object = nullptr;
    for (int i = 0; i < 4; ++i) {
        o->s[i].vt = &k_reactive_state_vt2[i];
        o->s[i].parent = &o->root;
    }
    o->last_parent = &o->root;
    o->last.vt = &k_reactive_state_vt2[4];
    return o;
}

}  // namespace gowc::engine

namespace gowc::game {

// ---- the kind 8 object's own slots (table 0x5118a0: it drives a creature)

// @gow2 00071230  the animation entry picked: in the template's +0x14 block's list (+0xc: the count in the low 12
// bits, the table at the word's top 20 bits, self-relative; each entry self-relative) the first whose id (+0) is `id`
// kept (+0x30); when its name (+4 ->) is not empty, the joint it names on the creature's model (+0x78); no entry:
// nothing
void reactive8_pick_anim2(u8* o, s32 id) {
    u8* list = p8(w(o, 0x14)) + 0xc;
    const u32 word = w(list, 0);
    const u32 count = word & 0xfff;
    u8* table = word ? ptr<u8>(addr_of(list) + u32(s32(word) >> 12)) : nullptr;
    for (u32 i = 0; i < count; ++i) {
        u8* e = rel(table + 4 * i);
        if (s32(u32(w(e, 0))) != id) continue;
        w(o, 0x30) = addr_of(e);   // (0x11a44: one word stored)
        const char* name = reinterpret_cast<const char*>(rel(e + 4));
        if (name == nullptr || name[0] == 0) return;   // (the PS3 reads byte 0 of a null name)
        auto* model = ptr<engine::Model>(u32(w(p8(w(p8(w(o, 4)), 4)), 0xfc)));
        w(o, 0x78) = u32(model_find_joint2(model, engine::name_hash(name, 0)));
        return;
    }
}

// @gow2 000711c4  the kind 8 object's playing set (+0x18 bit 8 on, bit 9 off; with a rate >= 0 it is kept at +0x20)
// or stopped (bit 8 off, bit 9 on). Checked against the asm.
void reactive8_set_play2(u8* o, u32 play, f32 rate) {
    if (play) {
        w(o, 0x18) = (u32(w(o, 0x18)) | 0x100u) & ~0x200u;
        if (rate >= 0.0f) *reinterpret_cast<be<f32>*>(o + 0x20) = rate;
        return;
    }
    w(o, 0x18) = (u32(w(o, 0x18)) & ~0x100u) | 0x200u;
}

// @gow2 0007165c  SCR_Grid's run (once: then the object ends, +0x2a = -1): the handle's (+0x64) creature's kind 8
// object (+0x1b0) by the words' (+0x6c) kind (+0x14): 1 the animation entry with the id (s32) of +0x10, 2 played at
// the rate +0x10, 3 stopped. Checked against the asm.
void scr_grid_run2(engine::C4Obj* co) {
    u8* so = reinterpret_cast<u8*>(co);
    const u32 h = w(so, 0x64);
    u8* d = p8(w(so, 0x6c));
    u8* c = nullptr;
    if (!(h & 0xe0000000u)) {
        u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
        if (u32(w(e, 0)) == h) c = p8(w(e, 8));
    }
    // (the PS3 reads +0x1b0 of a null creature; the PC ends the object)
    u8* o = c ? p8(w(c, 0x1b0)) : nullptr;
    if (o) {
        switch (d[0x14]) {
        case 2: reactive8_set_play2(o, 1, f32(*reinterpret_cast<be<f32>*>(d + 0x10))); break;
        case 3: reactive8_set_play2(o, 0, -1.0f); break;
        case 1: {
            const f32 v = *reinterpret_cast<be<f32>*>(d + 0x10);
            reactive8_pick_anim2(o, (v == v && v < 2147483648.0f && v >= -2147483648.0f) ? s32(v)
                                                                                         : (v > 0.0f ? 0x7fffffff : s32(0x80000000u)));
            break;
        }
        default: break;
        }
    }
    *reinterpret_cast<be<s16>*>(so + 0x2a) = -1;
}

// @gow2 000718b8  slot 5: its creature made on the HFSM's object from its template (+0xc) with a standard effect
// system for a brain (both from the current level's pools), tied to it (+0x1b0); its controller's queue gets `b`,
// +0x278 0xa00000; the animation entry of the +0x14 block's +8 picked, +0x24 cleared, slot 14, then state 2
void reactive8_bind2(u8* o, engine::Obj* owner, u32, u32 b) {
    u8* tmpl = p8(w(o, 0xc));
    u8* brain = static_cast<u8*>(std_effects_alloc2(world_current_level()));
    std_effects_construct2(brain);
    u8* c = static_cast<u8*>(creature_alloc2(world_current_level()));
    creature_construct2(c, owner, tmpl, brain, 0);
    w(o, 4) = addr_of(c);
    if (c) w(c, 0x1b0) = addr_of(o);
    u8* ac = p8(vcall<u32>(c, 13));
    ac[0xe6] = 0xff;
    const s8 n = s8(ac[0xe6] + 1);
    ac[0xe6] = u8(n);
    ac[0xe2 + n] = u8(b);
    w(c, 0x278) = 0x00a00000u;
    reactive8_pick_anim2(o, s32(u32(w(p8(w(o, 0x14)), 8))));
    w(o, 0x24) = 0u;
    vcall(o, 14);
    reactive_obj_set_state2(o, 2, 0);
}

// @gow2 003a0f6c  slot 9: its creature's byte +0x3e8
u32 reactive8_byte_3e8_2(u8* o) { return p8(w(o, 4))[0x3e8]; }
// @gow2 003a1044  slot 11: its creature's +0x16c bit 0x8000
u32 reactive8_flag_8000_2(u8* o) { return u32(w(p8(w(o, 4)), 0x16c)) & 0x8000u; }
// @gow2 003a100c  slot 12: its creature's template block (+8 ->) has no flag 0x80 in its +0xe half
u32 reactive8_no_take2(u8* o) {
    return (u16(at<be<u16>>(rel(p8(w(p8(w(o, 4)), 8))), 0xe)) & 0x80) ? 0u : 1u;
}
// @gow2 00071210  slot 17: may always leave a state (ok 1, 0)
u32 reactive8_can_leave2(u8*, u32, be<u32>* ok) {
    *ok = 1u;
    return 0;
}
// @gow2 00071220  slot 18: ... and enter one
u32 reactive8_can_enter2(u8*, u32, be<u32>* ok) {
    *ok = 1u;
    return 0;
}

// @gow2 000717dc  slot 14: from the template's +8 block: the creature's most value (+0x174, the larger of its +4 /
// +0) and its value set to +0; the instance's +0xec low bits 1 (the +0x14 block's flag 1) or 2; its movement set up
// with the +0x10 block's scale (+0x18), shadow 4, flags 0
void reactive8_setup2(u8* o) {
    if (u8* b = rel(p8(w(o, 0xc)) + 8)) {
        const f32 v0 = f(b, 0), v1 = f(b, 4);
        f(p8(w(o, 4)), 0x174) = (v1 <= v0) ? v0 : v1;
        engine::actor_set_164(reinterpret_cast<engine::Actor*>(p8(w(o, 4))), v0);
    }
    u8* in = p8(w(p8(w(o, 4)), 4));
    const u32 low = (u16(at<be<u16>>(p8(w(o, 0x14)), 2)) & 1) ? 1u : 2u;
    w(in, 0xec) = (u32(w(in, 0xec)) & ~3u) | low;
    creature_movement_setup2(f(p8(w(o, 0x10)), 0x18), 4.0f, p8(w(o, 4)), 0);
}


// @gow2 00071480  slot 16 (entering `state`; *ok always 1): only 5 is its own (1): the creature's +0x16c bit
// 0x8000 cleared, its value 0, its brain (slot 16) told it is gone (slot 6)
u32 reactive8_enter2(u8* o, u32 state, be<u32>* ok) {
    *ok = 1u;
    if (state != 5) return 0;
    u8* c = p8(w(o, 4));
    w(c, 0x16c) = u32(w(c, 0x16c)) & ~0x8000u;
    engine::actor_set_164(reinterpret_cast<engine::Actor*>(p8(w(o, 4))), 0.0f);
    if (u8* brain = p8(vcall<u32>(p8(w(o, 4)), 16))) vcall(brain, 6, p8(w(o, 4)));
    *ok = 1u;
    return 1;
}


// @gow2 003a0fe4  slot 8: its creature's state byte set (creature_set_state_byte2)
void reactive8_set_byte_3e8_2(u8* o, u32 v) { creature_set_state_byte2(p8(w(o, 4)), v); }


// @gow2 003a0fb4  slot 0: the reactive object's destructor (0x98740)
void reactive8_destruct2(u8* o) {
    w(o, 0) = addr_of(k_reactive8_vt2);
    reactive_obj_destruct2(o);
}

// @gow2 00071420  a kind 8 object back to its pool (0x577504) of the heap holding it
void reactive8_free2(u8* o) {
    if (mem::Pool* pool = engine::dyna_pool_find(g_00577504, mem::heap_of(addr_of(o)))) mem::pool_free(pool, o);
}

// @gow2 003a0f78  slot 1: destroyed and freed (0x71420)
void reactive8_delete2(u8* o) {
    w(o, 0) = addr_of(k_reactive8_vt2);
    reactive_obj_destruct2(o);
    reactive8_free2(o);
}

// @gow2 0007157c  slot 6: its creature (+4) let go: its extra instance released, deleted (slot 1), +4 cleared
void reactive8_unbind2(u8* o) {
    if (!w(o, 4)) return;
    creature_release_extra2(p8(w(o, 4)));
    if (u8* c = p8(w(o, 4))) vcall(c, 1);
    w(o, 4) = 0u;
}

// @gow2 003a1ab4  kind 7's slot 0: its table, then the base's destructor
void reactive7_destruct2(u8* o) {
    w(o, 0) = addr_of(k_reactive7_vt2);
    reactive_obj_destruct2(o);
}

// @gow2 00080ba4  a kind 7 object back to its pool (0x5775a4) of the heap holding it
void reactive7_free2(u8* o) {
    if (mem::Pool* pool = engine::dyna_pool_find(g_005775a4, mem::heap_of(addr_of(o)))) mem::pool_free(pool, o);
}

// @gow2 003a1a78  slot 1: destroyed and freed
void reactive7_delete2(u8* o) {
    reactive7_destruct2(o);
    reactive7_free2(o);
}

// @gow2 0007b830  a passive creature's extra instance (+0x2d4) released
void passive_release_extra2(u8* a) {
    if (const u32 in = w(a, 0x2d4)) {
        engine::instance_def_release2(ptr<engine::Instance>(in));
        w(a, 0x2d4) = 0u;
    }
}

// @gow2 00080c50  slot 6: its passive creature (+4) let go: its extra instance released, deleted (slot 1), +4 cleared
void reactive7_unbind2(u8* o) {
    if (!w(o, 4)) return;
    passive_release_extra2(p8(w(o, 4)));
    if (u8* c = p8(w(o, 4))) vcall(c, 1);
    w(o, 4) = 0u;
}

// The look choice (the reactive object's +0x30): +0 its definition (+8 the root node, +0x24 the rules), +4..+0x40 up
// to 16 nodes found this time, +0x44 their count. A node: +0 kind byte (2: a frame node, 1: an arc / band), +4 id
// (negative: never recorded), +8 the test of its kind-1 children (0: a band of b, 1: an arc of directions), +9 which
// local axes are tested (2: x and y, 3: x and z, 1: z and x, else none), +0xa / +0xc / +0xe a half-float offset (in
// 16ths) from the parent frame, +0x10 the width and +0x14 the depth (16ths), +0x18 its children (self-relative list).
namespace {
// a self-relative packed list word (count in the low 12 bits, the offset above): its entries' base, 0 when empty
u32 packed_base2(u8* word) {
    const s32 v = s32(u32(w(word, 0)));
    return v != 0 ? u32(v >> 12) + addr_of(word) : 0u;
}
// a self-relative pointer slot: what it points at, 0 when empty
u32 rel_slot2(u32 slot) {
    const u32 v = w(p8(slot), 0);
    return v != 0 ? v + slot : 0u;
}
f32 half_to_f32_2(u16 h) {
    const u32 bits = ((u32(h) << 16) & 0x80000000u) | ((u32(h) << 13) & 0x0fffe000u);
    f32 v;
    std::memcpy(&v, &bits, 4);
    const u32 k = 0x07800000u;   // 2^-112
    f32 kf;
    std::memcpy(&kf, &k, 4);
    return v / kf;
}
}  // namespace

// @gow2 00011a4c  a node recorded as found (ids < 0 never; at most 16)
void look_choice_add2(u8* choice, u8* node) {
    if (s32(u32(w(node, 4))) < 0) return;
    const u32 n = w(choice, 0x44);
    if (n > 15) return;
    w(choice + n * 4, 4) = addr_of(node);
    w(choice, 0x44) = n + 1;
}

// @gow2 00011a84  a node's frame: the parent frame moved by the node's half-float offset (+0xa, in 16ths) along it
void look_node_frame2(const engine::Mat4* m, u8* node, engine::Mat4* out) {
    *out = *m;
    const f32 hx = half_to_f32_2(u16(at<be<u16>>(node, 0xa)));
    const f32 hy = half_to_f32_2(u16(at<be<u16>>(node, 0xc)));
    const f32 hz = half_to_f32_2(u16(at<be<u16>>(node, 0xe)));
    f32 a[16];
    for (int i = 0; i < 16; ++i) a[i] = f32(m->m[i]);
    const f32 x = std::fma(hz, a[8], std::fma(hx, a[0], hy * a[4]));
    const f32 y = std::fma(hz, a[9], std::fma(hx, a[1], hy * a[5]));
    const f32 z = std::fma(hz, a[10], std::fma(hx, a[2], hy * a[6]));
    out->m[12] = std::fma(x, 16.0f, a[12]);
    out->m[13] = std::fma(y, 16.0f, a[13]);
    out->m[14] = std::fma(z, 16.0f, a[14]);
    out->m[15] = a[15] + 0.0f;
}

// @gow2 00011c30  one node's test: the target taken into the node's frame; when its tested axes (a across, b ahead)
// fall in the node's box (|a| <= width / 2, 0 <= b <= depth; no axes: always) the node is found, then its children:
// frame nodes (kind 2) are tested the same way in their own frame, kind 1 ones are found when b is in their band
// (+8..+0xc, 16ths; test 0) or (a, b)'s direction is inside their arc (+8..+0xc degrees; test 1)
void look_node_test2(u8* choice, const engine::Mat4* m, engine::Vec4 tv, u8* node) {
    engine::Mat4 inv;
    render::mat4_inverse_affine(&inv, m);
    f32 v[16];
    for (int i = 0; i < 16; ++i) v[i] = f32(inv.m[i]);
    const struct { f32 x, y, z, w; } t = {f32(tv.x), f32(tv.y), f32(tv.z), f32(tv.w)};
    const f32 lx = std::fma(t.w, v[12], std::fma(t.z, v[8], std::fma(t.x, v[0], t.y * v[4])));
    const f32 lz = std::fma(t.w, v[14], std::fma(t.z, v[10], std::fma(t.x, v[2], t.y * v[6])));
    const u8 axes = node[9];
    f32 a = 0.0f, b = 0.0f;
    if (axes == 2 || axes == 3 || axes == 1) {
        if (axes == 2) {
            a = lx;
            b = std::fma(t.w, v[13], std::fma(t.z, v[9], std::fma(v[1], t.x, t.y * v[5])));
        } else if (axes == 3) {
            a = lx;
            b = lz;
        } else {
            a = lz;
            b = lx;
        }
        if (!(b >= 0.0f)) return;
    }
    const f32 depth = f32(f(node, 0x14)) * 16.0f;
    if (depth < b) return;
    const f32 half = f32(f(node, 0x10)) * 16.0f * 0.5f;
    if (-half > a) return;
    if (!(a <= half)) return;
    look_choice_add2(choice, node);
    f32 an = 0.0f, bn = 1.0f;
    const f32 len = std::sqrt(std::fma(b, b, a * a));
    if (len > 9.999999747378752e-05f) {
        an = a / len;
        bn = b / len;
    }
    const s32 cnt = s32(u32(w(node, 0x18)) & 0xfff);
    for (s32 i = 0; i < cnt; ++i) {
        const u32 slot = packed_base2(node + 0x18) + u32(i) * 4;
        u8* c = p8(rel_slot2(slot));
        if (c[0] == 2) {
            engine::Mat4 cm;
            look_node_frame2(m, c, &cm);
            look_node_test2(choice, &cm, tv, c);
            continue;
        }
        if (c[0] != 1) continue;
        bool in = false;
        if (node[8] == 0) {
            if (!(f32(f(c, 8)) * 16.0f <= b)) continue;
            in = b <= f32(f(c, 0xc)) * 16.0f;
        } else if (node[8] == 1) {
            const f32 t1 = f32(f(c, 8)) / 360.0f * 6.2831854820251465f;
            const f32 c1 = math::sin_cos(t1, 1);
            const f32 s1 = math::sin_cos(t1, 0);
            if (!(std::fma(an, c1, -(bn * s1)) >= 0.0f)) continue;
            const f32 t2 = f32(f(c, 0xc)) / 360.0f * 6.2831854820251465f;
            const f32 c2 = math::sin_cos(t2, 1);
            const f32 s2 = math::sin_cos(t2, 0);
            in = std::fma(bn, s2, -(an * c2)) >= 0.0f;
        } else {
            continue;
        }
        if (in) look_choice_add2(choice, c);
    }
}

// @gow2 0001205c  the look choice asked from the eye toward the target: the found list cleared, the root node (+8 of
// the definition) tested in its frame; then of the rules (+0x24, 8 bytes each: +0 the node ids they need, +4 their
// actions) the one whose ids were all found and are the most (first on ties); 0 for none
u8* look_choice2(u8* choice, const engine::Mat4* eye, engine::Vec4 t) {
    w(choice, 0x44) = 0u;
    u8* def = p8(w(choice, 0));
    engine::Mat4 m;
    look_node_frame2(eye, def + 8, &m);
    look_node_test2(choice, &m, t, def + 8);
    def = p8(w(choice, 0));
    const s32 nrules = s32(u32(w(def, 0x24)) & 0xfff);
    u8* best = nullptr;
    s32 best_n = 0;
    const u32 rules = packed_base2(def + 0x24);
    for (s32 i = 0; i < nrules; ++i) {
        u8* r = p8(rules + u32(i) * 8);
        const s32 need = s32(u32(w(r, 0)) & 0xfff);
        if (need <= 0) continue;
        const u32 ids = packed_base2(r);
        const u32 found = w(choice, 0x44);
        s32 j = 0;
        for (; j < need; ++j) {
            const u32 id = w(p8(ids + u32(j) * 4), 0);
            if (found == 0) break;
            u32 k = 0;
            for (; k < found; ++k)
                if (u32(w(p8(w(choice + k * 4, 4)), 4)) == id) break;
            if (k == found) break;
        }
        if (j != need) continue;
        if (need > best_n) {
            best = r;
            best_n = need;
        }
    }
    return best;
}

// @gow2 00071b68  Reactive kind 8's frame (vtable slot 15; mode 0 / 1 / 2 the creature's update with 1 / 4 / 2, the
// last one setting +0x16c 0x8000 when it says so): the target found (0x98c74); unless 0x576758 is set, when its moves
// all have data flag 8 or the object has +0x18 flag 0x100, the look timer (+0x20) runs down by the frame step (rate
// group 0); at 0, without flag 0x200 and with a target, the object's choice (+0x30, 0x1205c) is asked from the eye
// (joint +0x78 of the model, else the creature's matrix; orthonormalized, row 2 turned) toward the target's +0x80: its
// kind 1 entries go to 0x98a2c and set the timer (none: -1), and flag 0x100 is cleared. Then the creature's slot 12
// block takes its move back (-(+0x70) at +0 and +0x20, 0 at +0x10) and its update runs
void reactive8_frame2(u8* o, u32 mode) {
    u8* c = p8(w(o, 4));
    u8* hv = p8(w(c, 0x1c0));
    const u32 tgt = reactive_obj_target2(o);
    bool look = true;
    u8* head = hv + 0xa8;
    if (p8(w(head, 0)) != head) {
        u32 all = 8;
        for (u8* n = p8(w(head, 0)); n != head; n = p8(w(n, 0))) all &= p8(w(p8(w(n, 8)), 0x6c))[4];
        if (!all && !(u32(w(o, 0x18)) & 0x100)) look = false;
    }
    if (look && u32(g_00576758) == 0) {
        f(o, 0x20) = f32(f(o, 0x20)) - f32(g_0056bafc[0]) * f32(g_0056baf0);
        if (!(f32(f(o, 0x20)) >= 0.0f) && !(u32(w(o, 0x18)) & 0x200) && tgt) {
            engine::Mat4 m;
            const s32 j = s32(u32(w(o, 0x78)));
            if (j < 0) {
                m = at<engine::Mat4>(c, 0x50);
            } else {
                u8* model = p8(w(p8(w(c, 4)), 0xfc));
                if (u64(at<be<u64>>(model, 0x40)) == u64(engine::g_xform_stamp))
                    m = *ptr<engine::Mat4>(u32(w(model, 0x54)) + u32(j) * 0x40);
                else
                    engine::model_joint_world(&m, reinterpret_cast<engine::Model*>(model), j);
            }
            engine::Mat4 n;
            engine::mat4_orthonormalize(&n, &m);
            m = n;
            for (int k = 8; k < 12; ++k) m.m[k] = -f32(n.m[k]);
            engine::Vec4 tp;
            tp.x = f(p8(tgt), 0x80);
            tp.y = f(p8(tgt), 0x84);
            tp.z = f(p8(tgt), 0x88);
            tp.w = f(p8(tgt), 0x8c);
            u8* res = look_choice2(o + 0x30, &m, tp);
            if (!res) {
                f(o, 0x20) = -1.0f;
            } else {
                const s32 cnt = s32(u32(w(res, 4)) & 0xfff);
                u8* lw = res + 4;
                for (s32 i = 0; i < cnt; ++i) {
                    const s32 packed = s32(u32(w(lw, 0)));
                    const u32 list = packed != 0 ? u32(packed >> 12) + addr_of(lw) : 0u;
                    const u32 slot = list + u32(i) * 4;
                    const u32 r = w(p8(slot), 0);
                    u8* e = p8(r != 0 ? r + slot : 0u);
                    if (e[0] != 1) continue;
                    reactive_obj_hit_move2(o, w(e, 4), 1);
                    f(o, 0x20) = f(e, 8);
                }
                w(o, 0x18) = u32(w(o, 0x18)) & ~0x100u;
            }
        }
    }
    u8* b = p8(vcall<u32>(p8(w(o, 4)), 12));
    c = p8(w(o, 4));
    f(b, 0x20) = -f32(f(c, 0x70));
    f(b, 0x24) = -f32(f(c, 0x74));
    f(b, 0x28) = -f32(f(c, 0x78));
    w(b, 0x2c) = 0u;
    c = p8(w(o, 4));
    f(b, 0) = -f32(f(c, 0x70));
    f(b, 4) = -f32(f(c, 0x74));
    f(b, 8) = -f32(f(c, 0x78));
    f(b, 0xc) = -f32(f(c, 0x7c));
    for (u32 k = 0x10; k < 0x20; k += 4) w(b, k) = 0u;
    if (mode == 0) {
        vcall(p8(w(o, 4)), 2, 1u);
    } else if (mode == 1) {
        vcall(p8(w(o, 4)), 2, 4u);
    } else if (mode == 2) {
        if (vcall<s32>(p8(w(o, 4)), 2, 2u)) w(p8(w(o, 4)), 0x16c) = u32(w(p8(w(o, 4)), 0x16c)) | 0x8000u;
    }
}

// @gow2 000ec450  the hit volumes' set named by `hash` (looked up in the level of the volumes' owner record, +0x30 +0xc)
// set at once (time -1) or blended in (`now`)
void hit_volumes_set_named2(u8* hv, u32 hash, s32 now) {
    u8* level = ptr<u8>(u32(*reinterpret_cast<be<u32>*>(ptr<u8>(u32(*reinterpret_cast<be<u32>*>(hv + 0x30))) + 0xc)));
    auto* set = static_cast<u8*>(engine::find_named_hash2(hash, level));
    hit_volumes_set2(-1.0f, hv, set, u32(now));   // (the float at 0x53b710)
}

}  // namespace gowc::game

namespace gowc::game {
u32 saved_reactive_vt_addr2() { return addr_of(k_saved_reactive_vt2); }   // (its table, for records_save2.cpp's record read)
}  // namespace gowc::game

namespace gowc::game {
u32 object_level2(u32 obj);                          // (records_save2.cpp)
void actor_show_marker2(u8* a, u32 on, s32 which);   // 0x66874 (creature2.cpp)

// @gow2 00098878  a level goes: every reactive object of the list 0x577abc has its actor (+4) told (slot 9, the
// level), and the actor's marker taken down when the actor's object (+4) lives in that level
void reactive_level_gone2(engine::ObjClass* level) {
    u8* head = g_00577abc;
    for (u32 n = w(head, 0); n != addr_of(head);) {
        u8* o = p8(w(p8(n), 8));
        n = w(p8(n), 0);
        u8* actor = p8(w(o, 4));
        engine::vcall<void>(actor, 9, level);
        if (object_level2(w(actor, 4)) == addr_of(level)) actor_show_marker2(actor, 0, -1);
    }
}

}  // namespace gowc::game
