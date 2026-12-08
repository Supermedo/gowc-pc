// SuperMedo God of War Collection PC - decompiled GOW2: the "goIO_TandF" actor (0x21c bytes, table 0x511a58; alloc
// 0x794e0, construct 0x79e34, init 0x799d4, reset 0x792f4) and the "IO_TandF" behaviour that drives it (create
// 0xf97f0, enter 0xf968c). The actor is a chest variant (GOW2 only): an actor (not a physics one) on its instance's
// basis with grab handles and three animations named by its template (+0x24 / +0x28 / +0x2c, self-relative); its
// state is saved in the level's visited record (list +0x60, 0x1c-byte entries: +0xc the actor, +0x10 saved, +0x14 the
// node id, +0x16 four state bytes). The behaviour has IO_CSM's shape (chest2.cpp).
//
// Fields: +0x1e0 the template, +0x1e4, +0x1e8, +0x1ec, +0x1f0 the event arg, +0x1f4 the animation playing (-1 none),
// +0x1f8, +0x1fc the animation player, +0x200 the grab handles, +0x204 (the saved state's first word), +0x208 (the
// far distance), +0x20c, +0x210, +0x214 flags (1: has the third animation), +0x218 always on.
#include "gow1/core/behavior_types.h"
#include "gow1/engine/object.h"
#include "gow1/game/hfsm.h"
#include "gow1/game/listener.h"
#include "gow1/mem/heap.h"
#include "gow2/engine/dyna_desc.h"
#include "sdk/cxxrt.h"
#include <cmath>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include "gow2/game/creature_slots2.h"
#include "gow2/game/saved_objs2.h"

namespace gowc::rope { struct Creature; u32 creature_slot14(Creature*); }   // 0x3581e0: return 0 (src/engine/game/slot_ret0.cpp)
#define RET0 reinterpret_cast<void (*)()>(gowc::rope::creature_slot14)

extern "C" {
extern gowc::u8 g_0057757c[];              // the goIO_TandF dyna descriptor (unit_inits.cpp)
extern gowc::u8 g_0058cc78[];              // IO_TandF's type object (its dyna descriptor at +4)
extern gowc::be<gowc::u32> g_005752dc;     // set: everything always on
extern gowc::be<gowc::u32> g_0057667c;     // set: the wad's instances are being prefilled
extern gowc::be<gowc::u32> g_00575200[15]; // the entity pools: [4] the saved TandF entries
extern gowc::u8 g_0056bc90[0x30];          // the player vars (+0x28 the far distance)
extern gowc::u8 g_0058da44[0x3c];          // +0 bit 1: the TandFs only report
extern gowc::be<gowc::f32> g_0056baf0;     // the frame step (60ths)
extern gowc::be<gowc::f32> g_0056bafc[];   // the time-scale groups' rates
extern gowc::be<gowc::f32> g_00577b70;     // the lift input (> 0: pushed)
// not decompiled yet (GOW2)
// the saved entry's table 0x5120b0

}
namespace gowc::game {
u32 phys_actor_sound_base2(u8* a, u32 hash);   // 0x628c8 (creature_fx2.cpp)
}

namespace gowc::game { void actor_push2(gowc::u8* a, gowc::engine::Vec4 v, gowc::u32 hard); }   // 0x63d00 (creature2.cpp)
namespace gowc::game { gowc::s32 actor_hurt2(gowc::u8* c, gowc::f32 dmg); }   // 0x66bbc (creature2.cpp)
namespace gowc::game { void actor_place2(gowc::u8* a, const gowc::engine::Mat4* m); }   // 0x656b4 (creature2.cpp)
namespace gowc::game { void actor_destruct2(gowc::u8* a); }   // 0x67208 (creature2.cpp: the actor's destructor body)
namespace gowc::game { gowc::engine::Vec4* phys_actor_aim_point2(gowc::engine::Vec4* out, gowc::u8* a, gowc::u32 head); }   // 0x6424c (creature2.cpp)

namespace gowc::mem { Heap* heap_of(u32 addr); }   // 0x2624fc

namespace gowc::engine {
void* find_named2(const char* name, u8* level);            // 0x23301c (named_find.cpp)
void* find_named_hash2(u32 hash, u8* level);               // 0x232f44 (named_find.cpp)
struct PushPullData;
PushPullData* push_pull_data(Hfsm* h);                     // 0xf901c (listener_base.cpp; 0xf94e8 the same code)
u32 anim_play_clip2(f32 blend, Obj* anim, u32 clip, be<u32>* out, u32, s32 a, s32 b);   // 0x20f384 (model2.cpp)
extern const BehaviourVt k_behaviour_base_vt2;             // 0x5122c8 (chest2.cpp)
be<f32>* vec4_set_up(be<f32>* v);                          // 0x3a0e78
void anim_player_update2(Obj* anim);                       // 0x20e67c (class3_track2.cpp)
f32 anim_player_length2(void* anim);                       // 0x20ea10 (class3_track2.cpp)
void anim_player_seek2(void* anim, f32 time);              // 0x20e36c (class3_track2.cpp)
void c26_obj_play_named2(void* emitter, const char* name); // 0x2a40a0 (c26_server2.cpp)
void c26_obj_play2(void* emitter, u32 sound);              // 0x2a3f68 (c26_server2.cpp)
void c26_obj_stop2(u8* o);                                 // 0x2a4280 (c26_server2.cpp)
u32 named_sound_find2(const char* name);                   // 0x2a91ac (c26_server2.cpp)
void c26_obj_set_flags(Obj* o, u32 flags);                 // 0x2a3684 (gow1/game/actor.cpp)
void emitter_set_98(u8* e, s32 v);                         // 0x2a3674 (sound_set.cpp)
}  // namespace gowc::engine

namespace gowc::foe {
void enemy1_exit_none(engine::HfsmState*, engine::HfsmState*, engine::Hfsm*, engine::HfsmMsg*);   // 0x3add70
void enemy1_child_exit(engine::HfsmState*, engine::HfsmState*, engine::Hfsm*, engine::HfsmMsg*);  // 0x3add7c
}  // namespace gowc::foe

namespace gowc::game {
struct SavedObj;
void saved_obj_save2(SavedObj* o);   // 0x39bb30 (save_stream2.cpp)
void saved_obj_load2(SavedObj* o);   // 0x39ba8c (save_stream2.cpp)
void actor_construct2(u8* a, engine::Obj* owner, void* tmpl);        // 0x64a90 (creature2.cpp)
void actor_parts_init2(u8* a);                                       // 0x65b30 (creature2.cpp)
void actor_reset2(u8* a);                                            // 0x6733c (creature2.cpp)
void actor_stop2(u8* a);                                             // 0x636ec (creature2.cpp)
u8* actor_make_body2(engine::Instance* in, u8* src);                 // 0x64574 (creature2.cpp)
void* grab_handles_alloc2(u8* level);                                // 0xe2960 (chest2.cpp)
void grab_handles_find2(u8* h, engine::Model* model);                // 0xe27d4 (chest2.cpp)
void grab_handles_set2(u8* h, u8* block);                            // 0xe2760 (chest2.cpp)
extern void (*const k_grab_handles_vt2[2])();                        // 0x5119a0 (chest2.cpp)
s32 anim_record_find_name2(u8* record, const char* name, s32 any_kind);   // 0x224db8 (chest2.cpp)
u8* visited_record_of2(u32 level);                                   // 0xf4648 (script_spawn2.cpp)
void script_event_post2(u32 event, u32 arg, u32 a, u32 b, u32 instance);   // 0x1fc8c (script_frame2.cpp)

namespace {
using VFn = void (*)();
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
be<f32>& f(void* base, u32 off) { return at<be<f32>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }
u8* rel(u8* at_) {
    const u32 o = *reinterpret_cast<be<u32>*>(at_);
    return o ? at_ + s32(o) : nullptr;   // (offsets may be negative)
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
const VFn k_saved_tandf_vt2[] = {reinterpret_cast<VFn>(gowc::game::saved_obj_dtor2), reinterpret_cast<VFn>(gowc::game::saved_tandf_destroy2), reinterpret_cast<VFn>(gowc::game::saved_tandf_kind2), reinterpret_cast<VFn>(gowc::game::saved_data_offset_14_2), reinterpret_cast<VFn>(gowc::game::saved_tandf_data_size2),
                                 reinterpret_cast<VFn>(gowc::game::saved_obj_none_a2), reinterpret_cast<VFn>(gowc::game::saved_obj_none_b2), reinterpret_cast<VFn>(saved_obj_save2), reinterpret_cast<VFn>(gowc::game::saved_live_load2), nullptr};   // 0x5120b0
}  // namespace

void tandf_destruct2(u8* o);
void tandf_delete2(u8* o);
void tandf_reset2(u8* o, u32);
u32 tandf_frame2(u8* o);
u8* tandf_grab_handles2(u8* o);
u32 tandf_slot_1e0_2(u8* o);

namespace {
// the TandF vtable's small slots (GOW1 actor.cpp's shapes)
void tandf_vec_nop_22(u8*, u32, u64, u64) {}    // @gow2 003a11ec  slot 22 (the vector in r5 / r6 spilled, unused)
f32 tandf_zero_23(u8*) { return 0.0f; }         // @gow2 003a11d4  slot 23
f32 tandf_two_24(u8*) { return 2.0f; }          // @gow2 003a11dc  slot 24
f32 tandf_half_25(u8*) { return 0.5f; }         // @gow2 003a11e4  slot 25
}  // namespace

namespace {
#define R(f) reinterpret_cast<VFn>(f)
const VFn k_tandf_vt2[] = {
    R(tandf_destruct2), R(tandf_delete2), R(tandf_frame2), R(tandf_reset2), R(engine::vec4_set_up), reinterpret_cast<VFn>(gowc::game::actor_place2),
    R(actor_stop2), R(phys_actor_ret0_7_2), reinterpret_cast<VFn>(phys_actor_none_a2), R(phys_actor_nop_9_2), reinterpret_cast<VFn>(gowc::game::actor_hurt2), reinterpret_cast<VFn>(gowc::game::actor_push2), RET0, RET0,
    RET0, R(tandf_grab_handles2), RET0, R(phys_actor_nop_17_2), R(phys_actor_nop_18_2), reinterpret_cast<VFn>(phys_actor_none_b2), R(phys_actor_ret0_20_2), reinterpret_cast<VFn>(phys_actor_can_act2),
    R(tandf_vec_nop_22), R(tandf_zero_23), R(tandf_two_24), R(tandf_half_25), R(phys_actor_zero_26_2), R(phys_actor_one_27_2), reinterpret_cast<VFn>(phys_actor_ret0_a2), reinterpret_cast<VFn>(phys_actor_ret0_b2),
    reinterpret_cast<VFn>(phys_actor_ret0_c2), reinterpret_cast<VFn>(phys_actor_ret0_d2), reinterpret_cast<VFn>(game::phys_actor_aim_point2), R(tandf_slot_1e0_2), reinterpret_cast<VFn>(phys_actor_ret0_f2), reinterpret_cast<VFn>(phys_actor_ret0_g2), reinterpret_cast<VFn>(phys_actor_ret0_h2), reinterpret_cast<VFn>(game::phys_actor_sound_base2),
    RET0, RET0, nullptr};   // 0x511a58
#undef R
}  // namespace

// @gow2 003a1194  slot 33: the word at +0x1e0
u32 tandf_slot_1e0_2(u8* o) { return w(o, 0x1e0); }

// @gow2 003a11bc  slot 15: the grab handles (+0x200)
u8* tandf_grab_handles2(u8* o) { return p8(w(o, 0x200)); }

// @gow2 000196d4  one saved entry from the entity pools' [4] (the size is not used)
void* saved_tandf_alloc2(u32) { return mem::pool_alloc(ptr<mem::Pool>(u32(g_00575200[4]))); }

// @gow2 000f67a4  (GOW1 0xdc360's shape) the actor's entry in its level's record (found, or added at the end) points
// at the actor; 1 and its four saved state bytes (into `state`) when that entry was saved
u32 saved_tandf_find2(u8* in, u8* state, u8* o) {
    engine::ObjClass* c1 = engine::obj_class_by_index(engine::kClassInstance);
    auto* lvl = static_cast<u8*>(c1->vt->slot_50(c1, reinterpret_cast<engine::ObjHdr*>(in)));
    u8* r = visited_record_of2(w(lvl, 0x88));
    if (!r) return 0;
    u8* head = r + 0x60;
    const u16 id = at<be<u16>>(p8(w(in, 0x1c)), 0x20);
    for (u32 n = w(head, 0); n != addr_of(head); n = w(p8(n), 0)) {
        u8* e = n ? p8(n - 4) : nullptr;
        if (at<be<u16>>(e, 0x14) != id) continue;
        w(e, 0xc) = addr_of(o);
        if (!u32(w(e, 0x10))) return 0;
        std::memcpy(state, e + 0x16, 4);
        return 1;
    }
    auto* e = static_cast<u8*>(saved_tandf_alloc2(0x1c));
    w(e, 8) = 0u;
    w(e, 4) = 0u;
    saved_obj_dtor2(e);   // (the base table 0x5112f0 first, as the PS3 does; replaced at once)
    w(e, 0xc) = addr_of(o);
    w(e, 0) = addr_of(k_saved_tandf_vt2);
    w(e, 0x10) = 0u;
    at<be<u16>>(e, 0x14) = id;
    const u32 tail = w(r, 0x64);
    w(e, 4) = addr_of(head);
    w(r, 0x64) = addr_of(e + 4);
    w(e, 8) = tail;
    w(p8(tail), 0) = addr_of(e + 4);
    return 0;
}

// @gow2 00079124  plays the template's animation `which` (0 +0x24, 1 +0x28, 2 +0x2c) from its start; -1 when it
// has no such clip
s32 tandf_play2(u8* o, s32 which) {
    u8* t = p8(w(o, 0x1e0));
    u8* field;
    if (which == 1) field = t + 0x28;
    else if (which == 0) field = t + 0x24;
    else if (which == 2) field = t + 0x2c;
    else return -1;
    const s32 clip = anim_record_find_name2(p8(w(p8(w(o, 0x1fc)), 0x1c)), reinterpret_cast<const char*>(rel(field)), 0);
    if (clip == -1) return -1;
    engine::anim_play_clip2(-1.0f, ptr<engine::Obj>(u32(w(o, 0x1fc))), u32(clip), nullptr, 0, 1, 0);
    w(o, 0x1f4) = u32(which);
    return clip;
}

// @gow2 00079250  the handle ranges from the template (+0x58); whether it has its third animation (flag 1); none
// playing
void tandf_load_template2(u8* o) {
    grab_handles_set2(p8(w(o, 0x200)), p8(w(o, 0x1e0)) + 0x58);
    if (u8* anim = p8(w(o, 0x1fc))) {
        const s32 c = anim_record_find_name2(p8(w(anim, 0x1c)), reinterpret_cast<const char*>(rel(p8(w(o, 0x1e0)) + 0x2c)), 0);
        if (c != -1) w(o, 0x214) = u32(w(o, 0x214)) | 1u;
    }
    w(o, 0x1f4) = 0xffffffffu;
}

// @gow2 000792f4  slot 3: the actor's reset and the template
void tandf_reset2(u8* o, u32) {
    actor_reset2(o);
    tandf_load_template2(o);
}

// @gow2 000799d4  (re)starts the actor on template `t`: its saved state looked up (unless always on), the instance
// marked (+0xec 0x80200000), the basis from its matrix, grab handles, reset; the animation on its third clip at full
// speed when it has one, else its first stopped; a body; the far distance; the motion state 1
void tandf_init2(u8* o, u8* t, u32 arg) {
    u8* in = p8(w(o, 4));
    w(in, 0xf8) = 0xffffffffu;
    actor_parts_init2(o);
    w(o, 0x1e0) = addr_of(t);
    auto* model = p8(w(in, 0xfc));
    w(o, 0x1fc) = w(model, 0x8c);
    u8 state[4] = {};
    u32 found = 0;
    if (o[0x218] == 0) found = saved_tandf_find2(in, state, o);
    w(in, 0xec) = u32(w(in, 0xec)) | 0x80200000u;
    for (u32 i = 0; i < 16; ++i) f(o, 0x10 + 4 * i) = f(in, 0x20 + 4 * i);
    if (u8* c = p8(w(o, 0x1ac))) f(c, 0x130) = 4.0f;
    u8* h = p8(w(o, 0x200));
    if (!h) {
        h = static_cast<u8*>(grab_handles_alloc2(world_current_level()));
        w(h, 4) = 0u;
        w(h, 0) = addr_of(k_grab_handles_vt2);
        w(o, 0x200) = addr_of(h);
    }
    grab_handles_find2(h, reinterpret_cast<engine::Model*>(model));
    w(o, 0x214) = 0u;
    vcall(o, 3, 0u);
    if (u8* anim = p8(w(o, 0x1fc))) {
        if (u32(w(o, 0x214)) & 1) {
            tandf_play2(o, 2);
            f(p8(w(o, 0x1fc)), 0x2c) = 1.0f;
        } else {
            tandf_play2(o, 0);
            f(p8(w(o, 0x1fc)), 0x2c) = 0.0f;
        }
        (void)anim;
    }
    w(o, 0x1f0) = arg;
    w(o, 0x210) = 0u;
    w(o, 0x1e8) = 0u;
    w(o, 0x1ec) = 0u;
    w(o, 0x1f8) = 0u;
    w(o, 0x20c) = 0u;
    if (!w(o, 0x1a4)) w(o, 0x1a4) = addr_of(actor_make_body2(reinterpret_cast<engine::Instance*>(in), p8(w(o, 0x1a0))));
    p8(w(o, 0x1a0))[0xb8] = 3;   // 0x2a36b0
    p8(w(o, 0x1a4))[0xb8] = 3;
    w(o, 0x204) = 0u;
    w(o, 0x1e4) = 0u;
    w(o, 0x208) = at<be<u32>>(g_0056bc90, 0x28);
    w(o, 0x168) = (u32(w(o, 0x168)) & 0xffff0000u) | 1u;
    if (found) std::memcpy(o + 0x204, state, 4);
}

// @gow2 00079e34 @gow2 00079ed4  the actor on its owner, its table, always on when everything is or the wad is being prefilled, no
// grab handles yet; then init
void tandf_construct2(u8* o, engine::Obj* owner, u8* t, u32 arg) {
    actor_construct2(o, owner, nullptr);
    w(o, 0) = addr_of(k_tandf_vt2);
    o[0x218] = (u32(g_005752dc) != 0 || u32(g_0057667c) != 0) ? 1 : 0;
    w(o, 0x200) = 0u;
    tandf_init2(o, t, arg);
}

// @gow2 000794e0  one from the "goIO_TandF" pool of the level's heap
void* tandf_alloc2(u8* level) {
    mem::Pool* pool = engine::dyna_pool_find(g_0057757c, ptr<mem::Heap>(u32(w(level, 0x9c))));
    return pool ? mem::pool_alloc(pool) : nullptr;
}

// @gow2 00079328  back to the pool of its heap
void tandf_free2(u8* o) {
    if (mem::Pool* pool = engine::dyna_pool_find(g_0057757c, mem::heap_of(addr_of(o)))) mem::pool_free(pool, o);
}

// @gow2 00079400 @gow2 00079470  slot 0: the grab handles deleted, then the actor's destructor
void tandf_destruct2(u8* o) {
    w(o, 0) = addr_of(k_tandf_vt2);
    if (u8* g = p8(w(o, 0x200))) vcall(g, 1);
    game::actor_destruct2(o);
}

// @gow2 0007938c  slot 1: ... and freed
void tandf_delete2(u8* o) {
    tandf_destruct2(o);
    tandf_free2(o);
}

namespace {
f32 frame_step() { return f32(g_0056bafc[0]) * f32(g_0056baf0); }
u8* tmpl(u8* o) { return p8(w(o, 0x1e0)); }
u8* anim_of(u8* o) { return p8(w(o, 0x1fc)); }
const char* rel_name(u8* t, u32 off) { return reinterpret_cast<const char*>(rel(t + off)); }
// the instance's current matrix: its local one when it hangs from nothing, else its world one (brought up to date)
const be<f32>* inst_matrix(u8* in) {
    auto* n = reinterpret_cast<engine::WorldNode*>(in);
    if (s16(n->joint) == engine::kJointNone) return reinterpret_cast<const be<f32>*>(in + 0x20);
    if (u64(n->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(n, engine::g_xform_stamp);
    return reinterpret_cast<const be<f32>*>(in + 0x70);
}
void matrix_copy(f32 (&m)[16], const be<f32>* src) {
    for (int i = 0; i < 16; i++) m[i] = src[i];
}
// the instance's local matrix set (a new transform stamp)
void inst_set_local(u8* in, const f32 (&m)[16]) {
    auto* d = reinterpret_cast<be<f32>*>(in + 0x20);
    for (int i = 0; i < 16; i++) d[i] = m[i];
    engine::node_touch(reinterpret_cast<engine::Node*>(in));
}
}  // namespace

// @gow2 00079004 @gow2-inline 0007911c  the position (`pos` of `full`, in percent rounded, 100 only when full) and speed (x100) reported to
// the scripts as event 0x3ff (the event arg +0x1f0, the holder's instance, kept in +0x1f8) when either changed
void tandf_report2(u8* o, f32 pos, f32 full, f32 speed) {
    s32 pct;
    if (full <= 0.0f) {
        pct = 100;
    } else {
        pct = s32(pos * 100.0f / full + 0.5f);
        if (pct <= 0) pct = 0;
        else if (pct > 99) pct = full <= pos ? 100 : 99;
    }
    const s32 spd = s32(speed * 100.0f);
    if (s32(w(o, 0x1e8)) == pct && s32(w(o, 0x1ec)) == spd) return;
    w(o, 0x1e8) = u32(pct);
    w(o, 0x1ec) = u32(spd);
    const u32 holder = u32(w(o, 0x188)) ? u32(w(p8(w(o, 0x188)), 4)) : 0u;
    w(o, 0x1f8) = holder;
    script_event_post2(0x3ff, w(o, 0x1f0), u32(pct), u32(spd), holder);
}

// @gow2 00079744  a lift held by its holder (+0x188): the instance follows the holder model's joint (slot 13's
// +0xec) in height, +0x208 above it; its climb speed (+0xe4) from the step taken
void tandf_follow_holder2(u8* o) {
    u8* h = p8(w(o, 0x188));
    u8* r = p8(vcall<u32>(h, 13));
    const s16 joint = at<be<s16>>(r, 0xec);
    u8* in = p8(w(o, 4));
    f32 m[16];
    matrix_copy(m, inst_matrix(in));
    u8* model = p8(w(p8(w(h, 4)), 0xfc));
    const f32 y = f32(f(p8(w(model, 0x50)) + s32(joint) * 0x40, 0x34)) + f32(f(o, 0x208));
    f(o, 0xe4) = (y - m[13]) / frame_step();
    m[13] = y;
    inst_set_local(in, m);
}

// @gow2 00079f74  a lift let go: held up (state 2) it rises at its speed (+0xe0 vector, +0xe4 gaining 50 x 16 a
// step) to its top (template +0x54 x 16 above its base +0x208; 0x40 on arrival), else (state and speed 0) it falls
// the same way to its base (0x20 on arrival; instance flag 0x200000 off) or rests there (flag 0x200000 on)
void tandf_lift_move2(u8* o) {
    u8* in = p8(w(o, 4));
    f32 m[16];
    matrix_copy(m, inst_matrix(in));
    const f32 y = m[13];
    f32 ny;
    const f32 st = frame_step();
    if (f32(f(o, 0x204)) == 2.0f) {
        const f32 top = f32(f(tmpl(o), 0x54)) * 16.0f + f32(f(o, 0x208));
        if (!(top > y)) return;
        f(o, 0xe0) = f32(f(o, 0xe0)) + 0.0f;
        f(o, 0xe8) = f32(f(o, 0xe8)) + 0.0f;
        f(o, 0xec) = f32(f(o, 0xec)) + 0.0f;
        f(o, 0xe4) = st * 50.0f * 16.0f + f32(f(o, 0xe4));
        ny = st * f32(f(o, 0xe4)) + y;
        if (top < ny) {
            f(o, 0xe4) = 0.0f;
            w(o, 0x20c) = u32(w(o, 0x20c)) | 0x40u;
            ny = top;
        }
    } else {
        f(o, 0x1e4) = 0.0f;
        f(o, 0x204) = 0.0f;
        if (!(f32(f(o, 0x208)) < y)) {
            f(o, 0xe4) = 0.0f;
            w(in, 0xec) = u32(w(in, 0xec)) | 0x200000u;
            return;
        }
        f(o, 0xe0) = f32(f(o, 0xe0)) + 0.0f;
        f(o, 0xe8) = f32(f(o, 0xe8)) + 0.0f;
        f(o, 0xec) = f32(f(o, 0xec)) + 0.0f;
        f(o, 0xe4) = st * 50.0f * -16.0f + f32(f(o, 0xe4));
        ny = st * f32(f(o, 0xe4)) + y;
        if (ny < f32(f(o, 0x208))) {
            f(o, 0xe4) = 0.0f;
            w(o, 0x20c) = u32(w(o, 0x20c)) | 0x20u;
            ny = f(o, 0x208);
        }
        w(in, 0xec) = u32(w(in, 0xec)) & ~0x200000u;
    }
    m[12] = st * f32(f(o, 0xe0)) + m[12];
    m[13] = ny;
    m[14] = st * f32(f(o, 0xe8)) + m[14];
    m[15] = st * f32(f(o, 0xec)) + m[15];
    inst_set_local(in, m);
}

// @gow2 0007a3e4  slot 2, the frame. +0x204 is the state: 0 shut .. 1 opening, 2 open (held). A chest-like TandF
// (template +0x71 bit 1 clear) is opened by its holder (+0x188, -1 none) while that one's move is 0x60, its speed
// +0x1e4 rising by the template's +4 to +0xc while the lift input is off (falling by +8 to -+0x10 past +0x14), and
// shuts on its own when let go; its animation follows the state. A lift (bit 1) follows its holder's joint and
// rises / falls on its own when let go (tandf_lift_move2). Either reports its state (0x79004) and sounds the
// template's sounds (+0x30 start, +0x34 shut, +0x38 open, +0x3c / +0x44 / +0x48 steps) through +0x1a0, with the
// moving loop (+0x40) on +0x1a4. While the TandFs report only (0x58da44 bit 1) a not-open one just reports. 0
u32 tandf_frame2(u8* o) {
    {   // (PC test aid GOWC_LIFTLOG=n: every n-th TandF frame its holder, state, speed, place)
        static const u32 every = [] { const char* e = std::getenv("GOWC_LIFTLOG"); return e ? u32(std::atoi(e)) : 0u; }();
        static u32 n = 0;
        if (every && n++ % every == 0) {
            u8* in_ = p8(w(o, 4));
            std::fprintf(stderr, "liftlog %p hold %08x/%d st %.2f spd %.2f base %.1f y %.1f x %.1f z %.1f lift %d f20c %x node %08x ec %08x\n", (void*)o,
                         u32(w(o, 0x188)), s32(w(o, 0x18c)), f32(f(o, 0x204)), f32(f(o, 0x1e4)), f32(f(o, 0x208)),
                         f32(inst_matrix(in_)[13]), f32(inst_matrix(in_)[12]), f32(inst_matrix(in_)[14]), tmpl(o)[0x71] & 1, u32(w(o, 0x20c)), u32(w(o, 4)), u32(w(in_, 0xec)));
        }
    }
    if (u32(w(g_0058da44, 0)) & 1) {
        if (!(f32(f(o, 0x204)) < 2.0f)) return 0;
        f(o, 0x1e4) = 0.0f;
        f(anim_of(o), 0x2c) = 0.0f;
        tandf_report2(o, f(o, 0x204), 1.0f, f(o, 0x1e4));
        return 0;
    }
    u8* const in = p8(w(o, 4));
    const u32 old = w(o, 0x20c);
    w(o, 0x20c) = old & 0x380u;
    u8* t;
    f32 prev, pos, before, spd;
    u32 fl;
    u32 snd = 0;
    if (f32(f(o, 0x208)) == f32(at<be<f32>>(g_0056bc90, 0x28))) {
        // the first frame: its base height taken; one saved open placed at its open pose at once
        f(o, 0x208) = inst_matrix(in)[13];
        if (f32(f(o, 0x204)) == 2.0f) {
            t = tmpl(o);
            if (!(t[0x71] & 1)) {
                tandf_play2(o, 1);
                f(anim_of(o), 0x2c) = 100.0f;
                engine::anim_player_update2(ptr<engine::Obj>(u32(w(o, 0x1fc))));
            } else {
                f32 m[16];
                matrix_copy(m, inst_matrix(in));
                m[13] = f32(f(t, 0x54)) * 16.0f + f32(f(o, 0x208));
                inst_set_local(in, m);
            }
            w(o, 0x214) = u32(w(o, 0x214)) | 4u;
            w(in, 0xec) = u32(w(in, 0xec)) & ~0x200000u;
        }
    }
    {
    const bool free_ = s32(w(o, 0x18c)) == -1;
    if (!free_) {
        if (!(u32(w(o, 0x214)) & 2)) {
            w(o, 0x214) = u32(w(o, 0x214)) | 2u;
            f(o, 0x208) = inst_matrix(in)[13];
        }
    } else if (u32(w(o, 0x214)) & 2) {
        w(o, 0x214) = u32(w(o, 0x214)) & ~2u;
    }
    t = tmpl(o);
    if (t[0x71] & 1) {
        prev = inst_matrix(in)[13] - f32(f(o, 0x208));
    } else {
        prev = f(o, 0x204);
        if (u32(w(o, 0x214)) & 1) {
            if (free_) {
                if (prev != 0.0f) goto let_go;
                if (s32(w(o, 0x1f4)) != 2) tandf_play2(o, 2);
                f(anim_of(o), 0x2c) = 1.0f;
                return 0;
            }
            pos = prev;
            if (pos >= 2.0f) goto let_go;
            u8* move = p8(vcall<u32>(p8(w(o, 0x188)), 13));
            if (u16(at<be<u16>>(move, 0xd0)) != 0x60) {
                f(anim_of(o), 0x2c) = 1.0f;
                return 0;
            }
            if (s32(w(o, 0x1f4)) != 0) tandf_play2(o, 0);
            w(anim_of(o), 0x2c) = 0u;
            t = tmpl(o);
            pos = f(o, 0x204);
            goto moving;
        }
    }
    if (free_) goto let_go;
    pos = f(o, 0x204);
    }
moving:
    if (pos >= 2.0f) goto let_go;
    if (!(u32(w(o, 0x20c)) & 0x200)) w(o, 0x20c) = u32(w(o, 0x20c)) | 0x10u;
    spd = f(o, 0x1e4);
    before = pos;
    pos = pos + f32(s32(spd * 100.0f)) / 100.0f * frame_step() * 0.25f;
    f(o, 0x204) = pos;
    if (pos >= 1.0f) {
        f(o, 0x204) = 2.0f;
        if (t[0x71] & 1) {
            w(o, 0x20c) = u32(w(o, 0x20c)) | 0x1000u;
        } else {
            w(o, 0x20c) = u32(w(o, 0x20c)) | 0x40u;
            if (u32(w(o, 0x1fc))) {
                tandf_play2(o, 1);
                t = tmpl(o);
            }
        }
    } else {
        const f32 input = g_00577b70;
        if (input <= 0.0f) {
            f32 v = spd + f32(f(t, 4));
            if (!(v < f32(f(t, 0xc)))) v = f(t, 0xc);
            spd = v;
            f(o, 0x1e4) = v;
        } else if (f32(f(t, 0x14)) < input) {
            f32 v = spd - frame_step() * f32(f(t, 8));
            const f32 lo = -f32(f(t, 0x10));
            if (!(v > lo)) v = lo;
            spd = v;
            f(o, 0x1e4) = v;
        }
        if (!(spd >= 0.0f) && pos <= 0.0f) {
            if (before > 0.0f) w(o, 0x20c) = u32(w(o, 0x20c)) | 0x20u;
            f(o, 0x204) = 0.0f;
            f(o, 0x1e4) = 0.0f;
        }
    }
    if (t[0x71] & 1) tandf_follow_holder2(o);
    goto report;

let_go:
    w(o, 0x20c) = u32(w(o, 0x20c)) & ~0x200u;
    t = tmpl(o);
    if (t[0x71] & 1) {
        tandf_lift_move2(o);
    } else {
        pos = f(o, 0x204);
        if (pos > 0.0f && pos < 2.0f) {
            spd = f(o, 0x1e4);
            f32 r;
            if (spd < 0.0f) {
                r = f32(s32(spd * 100.0f)) / 100.0f;
            } else {
                spd = 0.0f;
                r = 0.0f;
            }
            f(o, 0x1e4) = spd;
            pos = r * frame_step() * 0.25f + pos;
            f(o, 0x204) = pos;
            f32 v = spd - frame_step() * f32(f(t, 8));
            const f32 lo = -f32(f(t, 0x10));
            if (v <= lo) v = lo;
            f(o, 0x1e4) = v;
            if (pos <= 0.0f) {
                f(o, 0x204) = 0.0f;
                f(o, 0x1e4) = 0.0f;
            }
        }
    }

report:
    if (!(u32(w(o, 0x214)) & 4)) tandf_report2(o, f(o, 0x204), 1.0f, f(o, 0x1e4));
    t = tmpl(o);
    if (t[0x71] & 1) {
        // a lift: the moving loop's volume and pitch from its climb speed
        u8* em = p8(w(o, 0x1a4));
        const f32 climb = f(o, 0xe4);
        if (climb != 0.0f) {
            if (!(old & 8)) engine::c26_obj_play_named2(em, rel_name(t, 0x40));
            const f32 a = std::fabs(climb);
            engine::c26_obj_set_flags(ptr<engine::Obj>(addr_of(em)), u32(s32(a / 160.0f * 65535.0f) - 0x8000));
            t = tmpl(o);
            s32 v = s32(a / (f32(f(t, 0x4c)) * 16.0f) * 1024.0f);
            if (v > 0x400) v = 0x400;
            const s32 was = s32(w(o, 0x210));
            const s32 d = v - was;
            const s32 lim = s32(f32(s32(at<be<s16>>(t, 0x50))) * frame_step());
            if (d > lim) v = was + lim;
            else if (-lim > d) v = was - lim;
            engine::emitter_set_98(em, v);
            w(o, 0x210) = u32(v);
            w(o, 0x20c) = u32(w(o, 0x20c)) | 8u;
        } else if (old & 8) {
            engine::c26_obj_stop2(em);
        }
        if (u8* a = anim_of(o)) w(a, 0x2c) = 0u;
        // a step sound each template height / count (+0x6c up, +0x6e down) climbed
        const bool up = f32(f(o, 0xe4)) >= 0.0f;
        const s16 n = at<be<s16>>(t, up ? 0x6c : 0x6e);
        if (n == 0) goto check;
        const f32 st = f32(f(t, 0x54)) * 16.0f / f32(s32(n));
        const f32 now = inst_matrix(in)[13] - f32(f(o, 0x208));
        if (s32(now / st) == s32(prev / st)) {
            if (!up || prev != 0.0f || f32(f(o, 0x204)) == 0.0f) goto check;
        }
        w(o, 0x20c) = u32(w(o, 0x20c)) | (up ? 0x400u : 0x800u);
        goto sounds;
    }
    {
        // a chest-like one: its animation at the state's point, the moving loop by its speed
        u8* anim = anim_of(o);
        if (!anim) goto steps;
        if (f32(f(o, 0x204)) == 2.0f) {
            if (!(u32(w(o, 0x214)) & 4)) {
                f(o, 0x1e4) = 1.0f;
                f(anim, 0x2c) = 1.0f;
            }
        } else {
            const f32 at_ = engine::anim_player_length2(anim) * f32(f(o, 0x204));
            engine::anim_player_seek2(anim_of(o), at_);
            f(anim_of(o), 0x2c) = 0.0f;
            anim = anim_of(o);
            auto* hdr = reinterpret_cast<engine::ObjHdr*>(anim);
            if (!(u16(hdr->state) & 4)) {
                engine::ObjClass* c = engine::obj_class_by_index(u16(at<be<u16>>(anim, 2)));
                c->vt->activate(c, hdr);
            }
            if (at_ > 0.0f) {
                if (!(old & 8)) engine::c26_obj_play_named2(p8(w(o, 0x1a4)), rel_name(tmpl(o), 0x40));
                t = tmpl(o);
                const f32 a = std::fabs(f32(f(o, 0x1e4)));
                f32 mx = f(t, 0xc);
                if (!(mx > f32(f(t, 0x10)))) mx = f(t, 0x10);
                engine::c26_obj_set_flags(ptr<engine::Obj>(u32(w(o, 0x1a4))), u32(s32(a / mx * 65535.0f) - 0x8000));
                w(o, 0x20c) = u32(w(o, 0x20c)) | 8u;
                goto steps;
            }
        }
        if (old & 8) engine::c26_obj_stop2(p8(w(o, 0x1a4)));
    }
steps: {
        // a step sound each 1 / count of the state (+0x6c opening, +0x6e shutting)
        t = tmpl(o);
        const bool opening = f32(f(o, 0x1e4)) >= 0.0f;
        const s16 n = at<be<s16>>(t, opening ? 0x6c : 0x6e);
        if (n == 0) goto check;
        const f32 st = 1.0f / f32(s32(n));
        const f32 now = f(o, 0x204);
        if (s32(prev / st) == s32(now / st)) {
            if (!opening || prev != 0.0f || now == 0.0f) goto check;
        }
        w(o, 0x20c) = u32(w(o, 0x20c)) | (opening ? 0x400u : 0x800u);
        goto sounds;
    }
check:
    if (u32(w(o, 0x20c)) == 0) return 0;
sounds:
    t = tmpl(o);
    fl = w(o, 0x20c);
    if (fl & 0x400) {
        snd = engine::named_sound_find2(rel_name(t, 0x44));
        fl = w(o, 0x20c);
    }
    if (fl & 0x800) {
        snd = engine::named_sound_find2(rel_name(tmpl(o), 0x48));
        fl = w(o, 0x20c);
    }
    if (fl & 0x1000) {
        snd = engine::named_sound_find2("SND_HERO_LIFTVOC");
        fl = w(o, 0x20c);
    }
    if (fl & 0x10) {
        snd = engine::named_sound_find2(rel_name(tmpl(o), 0x30));
        fl = u32(w(o, 0x20c)) | 0x200u;
        w(o, 0x20c) = fl;
    }
    if ((fl & 0x100) && (fl & 0xa0)) {
        fl &= ~0x100u;
        w(o, 0x20c) = fl;
    } else {
        if (fl & 0x80) {
            w(o, 0x20c) = (fl & ~0x80u) | 0x100u;
            snd = engine::named_sound_find2(rel_name(tmpl(o), 0x3c));
            fl = w(o, 0x20c);
        }
        if (fl & 0x20) {
            snd = engine::named_sound_find2(rel_name(tmpl(o), 0x34));
            fl = w(o, 0x20c);
        }
    }
    if (fl & 0x40) snd = engine::named_sound_find2(rel_name(tmpl(o), 0x38));
    if (snd) engine::c26_obj_play2(p8(w(o, 0x1a0)), snd);
    return 0;
}

// @gow2 00079530  message 0x3f7 (close): its instance flagged 0x80200000; a TandF held open (state 2) springs back
// (state 1; 0x80 when the template has its +0x3c data), one whose template is marked 4 resets its state instead (0),
// else +0x1e4 cleared; the low three flags dropped
void tandf_close2(u8* o) {
    w(p8(w(o, 4)), 0xec) = u32(w(p8(w(o, 4)), 0xec)) | 0x80200000u;
    u8* t = p8(w(o, 0x1e0));
    if (f32(f(o, 0x204)) == 2.0f) {
        if (rel(t + 0x3c)) w(o, 0x20c) = u32(w(o, 0x20c)) | 0x80u;
        if (!(t[0x71] & 4)) f(o, 0x204) = 1.0f;
    }
    if (t[0x71] & 4) w(o, 0x204) = 0u;
    else w(o, 0x1e4) = 0u;
    w(o, 0x214) = u32(w(o, 0x214)) & ~7u;
}

}  // namespace gowc::game

namespace gowc::game {
u32 hfsm_used_up2(engine::Hfsm* h);   // 0x20b6c (script_spawn2.cpp)
}  // namespace gowc::game

namespace gowc::engine {

namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }

struct IoTandF2 : Behaviour {
    bep<const ListenerFn> listener_vt;   // 0x04
    bep<u8> target;                      // 0x08
    be<u32> _0c;                         // 0x0c
    bep<u8> object;                      // 0x10
    HfsmState root;                      // 0x14
    HfsmChildState first;                // 0x18
    HfsmChildState second;               // 0x20
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(IoTandF2, root, 0x14);
GOWC_OFFSET(IoTandF2, second, 0x20);
#pragma clang diagnostic pop
GOWC_SIZE(IoTandF2, 0x28);

void delete_owned(u8* o) {
    if (o) reinterpret_cast<void (*)(u8*)>(ptr<const ListenerFn>(u32(w(o, 0)))[1])(o);
}
}  // namespace

void io_tandf_listener_destruct2(u8* l);
void io_tandf_listener_delete2(u8* l);

namespace {
HfsmState* io_tandf_root_handle2(HfsmState*, Hfsm*, HfsmMsg*) { return nullptr; }   // 0x3ae59c
s32 io_tandf_listener_slot_5(void*) { return 0; }                                    // 0x3ae538
#define LF(f) reinterpret_cast<ListenerFn>(f)
const ListenerFn k_io_tandf_listener_vt2[6] = {
    LF(io_tandf_listener_destruct2), LF(io_tandf_listener_delete2), LF(listener_slot_2), LF(listener_slot_4),
    LF(listener_slot_4), LF(io_tandf_listener_slot_5)};   // 0x5126b0
#undef LF
}  // namespace
HfsmState* io_tandf_closed_handle2(HfsmState* self, Hfsm* h, HfsmMsg* msg);
HfsmState* io_tandf_opened_handle2(HfsmState* self, Hfsm* h, HfsmMsg* msg);
namespace {
const HfsmStateVt k_io_tandf_root_vt2 = {io_tandf_root_handle2, foe::enemy1_exit_none};               // 0x5126d0
const HfsmStateVt k_io_tandf_first_vt2 = {io_tandf_closed_handle2, foe::enemy1_child_exit};          // 0x5126e0
const HfsmStateVt k_io_tandf_second_vt2 = {io_tandf_opened_handle2, foe::enemy1_child_exit};         // 0x5126f0
}  // namespace

// @gow2 003ae65c  (GOW1 io_csm_listener_destruct 0x3671ac's code) the actor it drives (+4) deleted
void io_tandf_listener_destruct2(u8* l) {
    u8* c = p8(w(l, 4));
    w(l, 0) = addr_of(k_io_tandf_listener_vt2);
    delete_owned(c);
    w(l, 0) = addr_of(k_listener_base_vt);
}
// @gow2 003ae6c8  ... and freed
void io_tandf_listener_delete2(u8* l) {
    io_tandf_listener_destruct2(l);
    mem::free_checked(l);
}

void io_tandf_destruct2(Behaviour* bb);
void io_tandf_destroy2(Behaviour* bb);
HfsmState* io_tandf_enter2(Behaviour* bb, Hfsm* h, HfsmMsg*);

namespace {
const BehaviourVt k_io_tandf_vt2 = {io_tandf_destruct2, io_tandf_destroy2, io_tandf_enter2};   // 0x512678
}  // namespace

// @gow2 003aecd8  (GOW1 io_csm_destruct 0x367824's code) the actor it drives deleted, back to the base tables
void io_tandf_destruct2(Behaviour* bb) {
    auto* b = static_cast<IoTandF2*>(bb);
    b->vt = &k_io_tandf_vt2;
    b->listener_vt = k_io_tandf_listener_vt2;
    delete_owned(b->target.get());
    b->listener_vt = k_listener_base_vt;
    b->vt = &k_behaviour_base_vt2;
}

// @gow2 000f95d8  back to the "hfsmIO_TandF" pool of its heap
void io_tandf_free2(Behaviour* b) {
    if (mem::Pool* pool = dyna_pool_find(g_0058cc78 + 4, mem::heap_of(addr_of(b)))) mem::pool_free(pool, b);
}

// @gow2 003aec40  ... and freed
void io_tandf_destroy2(Behaviour* bb) {
    io_tandf_destruct2(bb);
    io_tandf_free2(bb);
}

namespace {
// GOW2's HFSM is 4 bytes shorter than GOW1's: the behaviour at +0x2c, the current state at +0x30
IoTandF2* behaviour_of(Hfsm* h) { return ptr<IoTandF2>(u32(w(h, 0x2c))); }
HfsmState* state_of(Hfsm* h) { return ptr<HfsmState>(u32(w(h, 0x30))); }
IoTandF2* io_tandf_of_root(HfsmState* root) {
    return reinterpret_cast<IoTandF2*>(reinterpret_cast<u8*>(root) - 0x14);   // IoTandF2::root
}
// the template by the data's name hash ("TNF_Default" when none), the actor made (first time) or restarted, tied
// to the listener (inlined in 0x3ae74c / 0x3ae940 / 0xf968c)
void io_tandf_start2(IoTandF2* b, Hfsm* h) {
    auto* data = reinterpret_cast<be<u32>*>(push_pull_data(h));
    const u32 arg = data[1];
    auto* t = static_cast<u8*>(find_named_hash2(data[0], nullptr));
    if (!t) t = static_cast<u8*>(find_named2("TNF_Default", nullptr));
    if (u8* c = b->object.get()) {
        game::tandf_init2(c, t, arg);
    } else {
        ObjClass* wc = obj_class_by_index(0x16);
        auto* n = static_cast<u8*>(game::tandf_alloc2(p8(wc->vt->slot_48(wc))));
        game::tandf_construct2(n, &h->obj, t, arg);
        b->object = n;
    }
    u8* c = b->object.get();
    b->target = c;
    if (c) w(c, 0x1b0) = addr_of(&b->listener_vt);
}
}  // namespace

// @gow2 000f968c  the actor started; the first (closed) state
HfsmState* io_tandf_enter2(Behaviour* bb, Hfsm* h, HfsmMsg*) {
    auto* b = static_cast<IoTandF2*>(bb);
    io_tandf_start2(b, h);
    return &b->first;
}

// @gow2 003ae940  (GOW1 io_csm_closed_handle 0x367264's shape) closed: 100 runs the TandF's frame, 0x3f7 closes it,
// 0x3f9 nothing, 0x40c / 0x3f1 (used) go to `opened`, 0x7c restarts it
HfsmState* io_tandf_closed_handle2(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    IoTandF2* b = behaviour_of(h);
    HfsmState* parent = static_cast<HfsmChildState*>(self)->parent.get();
    const u16 type = msg->type;
    if (type == 100) {
        u8* c = b->target.get();
        reinterpret_cast<u32 (*)(u8*, u32)>(ptr<const ListenerFn>(u32(w(c, 0)))[2])(c, 1);
        return nullptr;
    }
    if (type == 0x3f7) {
        game::tandf_close2(b->object.get());
        return nullptr;
    }
    if (type == 0x3f9) return nullptr;   // 0x79000: nothing
    if (type == 0x40c || type == 0x3f1) {
        HfsmState* cur = state_of(h);
        cur->vt->exit(cur, self, h, msg);
        game::hfsm_used_up2(h);
        return &io_tandf_of_root(parent)->second;
    }
    if (type == 0x7c) {
        HfsmState* cur = state_of(h);
        cur->vt->exit(cur, self, h, msg);
        io_tandf_start2(b, h);
        return &io_tandf_of_root(parent)->first;
    }
    return parent->vt->handle(parent, h, msg);
}

// @gow2 003ae74c  opened: only 0x7c (restart) is its own
HfsmState* io_tandf_opened_handle2(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    IoTandF2* b = behaviour_of(h);
    HfsmState* parent = static_cast<HfsmChildState*>(self)->parent.get();
    if (u16(msg->type) != 0x7c) return parent->vt->handle(parent, h, msg);
    HfsmState* cur = state_of(h);
    cur->vt->exit(cur, self, h, msg);
    io_tandf_start2(b, h);
    return &io_tandf_of_root(parent)->first;
}

// @gow2 000f963c  an IO_TandF from its pool of the level's heap
IoTandF2* io_tandf_alloc2(u8* level) {
    mem::Pool* pool = dyna_pool_find(g_0058cc78 + 4, ptr<mem::Heap>(u32(w(level, 0x9c))));
    return pool ? static_cast<IoTandF2*>(mem::pool_alloc(pool)) : nullptr;
}

// @gow2 000f97f0  IO_TandF's behaviour-type create slot
void* io_tandf_create2(behavior::BehaviorType*) {
    ObjClass* wc = obj_class_by_index(0x16);
    IoTandF2* o = io_tandf_alloc2(p8(wc->vt->slot_48(wc)));
    o->vt = &k_io_tandf_vt2;
    o->listener_vt = k_listener_base_vt;
    o->_0c = 0;
    o->target = nullptr;
    o->listener_vt = k_io_tandf_listener_vt2;
    o->object = nullptr;
    o->root.vt = &k_io_tandf_root_vt2;
    o->first.parent = &o->root;
    o->first.vt = &k_io_tandf_first_vt2;
    o->second.parent = &o->root;
    o->second.vt = &k_io_tandf_second_vt2;
    return o;
}

}  // namespace gowc::engine

namespace gowc::game {
u32 saved_tandf_vt_addr2() { return addr_of(k_saved_tandf_vt2); }   // (its table, for records_save2.cpp's record read)
}  // namespace gowc::game
