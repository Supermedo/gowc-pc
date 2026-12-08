// SuperMedo God of War Collection PC - decompiled GOW2: the "goIO" actor (0x2c8 bytes, table 0x5118f8; alloc 0x73b98,
// construct 0x742d0, init 0x73dd0, reset 0x755ac) and the "IO_Misc" behaviour that drives it (create 0xfac50, enter
// 0xfaaec). New in GOW2 (no GOW1 counterpart for the actor). IO_Misc has the IO_CSM shape (chest2.cpp) with a goIO in
// place of the chest: a listener (+4), the actor it drives (+8), +0xc, the actor it owns (+0x10), a root state (+0x14)
// and two child states (+0x18 the first, +0x20).
//
// goIO fields past the physics actor: +0x278 0x4000000 after init, +0x290 the template, +0x294 the animation player
// (the model's +0x8c), +0x298, +0x29c the grab handles, +0x2a0, +0x2a4, +0x2a8, +0x2ac the animation length (1 with
// none), +0x2b0, +0x2b4, +0x2b8 the event arg, +0x2bc the kind (template byte 1: 0..5), +0x2be (0x100), +0x2c0 always
// on, +0x2c1 flags, +0x2c4 a time (slot 22).
#include "gow1/core/behavior_types.h"
#include "gow1/core/trig.h"
#include "gow1/engine/model.h"
#include "gow1/engine/object.h"
#include "gow1/game/actor.h"
#include "gow1/game/hfsm.h"
#include "gow1/game/listener.h"
#include "gow1/mem/heap.h"
#include "gow2/engine/dyna_desc.h"
#include "sdk/cxxrt.h"
#include "sdk/libc.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include "gow2/game/creature_slots2.h"
#include "gow2/engine/coll2.h"
#include "engine/game/watched_xform.h"
#include <bit>

namespace gowc::game { void actor_push2(gowc::u8* a, gowc::engine::Vec4 v, gowc::u32 hard); }   // 0x63d00 (creature2.cpp)
namespace gowc::game { gowc::s32 actor_hurt2(gowc::u8* c, gowc::f32 dmg); }   // 0x66bbc (creature2.cpp)
namespace gowc::game { engine::Vec4* phys_actor_up2(engine::Vec4* out, u8* a); }   // 0x687bc (creature2.cpp)
namespace gowc::rope { struct Creature; u32 creature_slot14(Creature*); }   // 0x3581e0: return 0 (src/engine/game/slot_ret0.cpp)
#define RET0 reinterpret_cast<void (*)()>(gowc::rope::creature_slot14)

extern "C" {
extern gowc::u8 g_00577538[];              // the goIO dyna descriptor (unit_inits.cpp)
extern gowc::u8 g_0058ccd8[];              // IO_Misc's type object (its dyna descriptor at +4, "hfsmIO_Misc")
extern gowc::be<gowc::u32> g_005752dc;     // set: everything always on
extern gowc::be<gowc::u32> g_0057667c;     // set: the wad's instances are being prefilled
extern gowc::be<gowc::u32> g_00577500;     // flags or-ed in by slot 22
extern gowc::be<gowc::f32> g_0056baf0;      // the frame step (60ths)
extern gowc::be<gowc::f32> g_0056bafc[];    // the time-scale groups' rates
extern gowc::u8 g_0058da44[0x3c];         // the time bar's state (fates_bar2.cpp): +0 bits (1 the mode on)
extern gowc::u8 g_0056bc90[0x30];         // a constants block (+0x28 the far distance)
extern gowc::be<gowc::u32> g_0057685c;    // a material's effect value's offset
extern gowc::be<gowc::u32> g_0057683c;    // a material's ground flags word's offset
extern gowc::be<gowc::u32> g_00576838;    // the surface flag table's offset (added to +0x254)
extern gowc::be<gowc::f32> g_005434a4;    // gravity (50)
extern gowc::be<gowc::f32> g_005434b0;    // the flattest ground counted as a floor (0.5)
extern gowc::be<gowc::u32> g_00577968;    // the player
extern gowc::be<gowc::u32> g_00577518;    // the object handle table
extern gowc::be<gowc::u32> g_00576790;    // the "GBL_Global" block (+0x50 the hurting fall)
extern gowc::be<gowc::u32> g_006b9ce8;    // the default (collision) level
float phys_actor_f_zero2(const gowc::u8*); float phys_actor_f_two2(const gowc::u8*);   // vslots_hi2.cpp
float phys_actor_f_half2(const gowc::u8*);
gowc::u32 phys_actor_sub_290_b2_2(const gowc::u8*); gowc::u32 phys_actor_sub_290_2(const gowc::u8*);
}
namespace gowc::game { gowc::u32 phys_actor_sound2(gowc::u8* a, gowc::u32 hash); }   // 0x683b4 (creature_fx2.cpp)
namespace gowc::game { void phys_actor_place2(gowc::u8* a, const gowc::engine::Mat4* m); }   // 0x67dcc (creature2.cpp)
namespace gowc::game { void actor_destruct2(gowc::u8* a); }   // 0x67208 (creature2.cpp: the actor's destructor body)
namespace gowc::game { gowc::engine::Vec4* phys_actor_aim_point2(gowc::engine::Vec4* out, gowc::u8* a, gowc::u32 head); }   // 0x6424c (creature2.cpp)

namespace gowc::mem { Heap* heap_of(u32 addr); }   // 0x2624fc
namespace gowc::game { gowc::u32 hfsm_used_up2(gowc::engine::Hfsm* h); }   // 0x20b6c (script_spawn2.cpp)
namespace gowc::game { void script_event_post2(u32 event, u32 arg, u32 a, u32 b, u32 instance); }   // 0x1fc8c (script_frame2.cpp)
namespace gowc::engine { f32 anim_player_time2(void* anim); }   // 0x20f250 (class3_track2.cpp)
namespace gowc::game { gowc::s32 saved_push_find2(gowc::engine::Instance* in, gowc::u8* state, void* push); }   // 0xf53e8 (records_save2.cpp)

namespace gowc::engine {
void* find_named2(const char* name, u8* level);            // 0x23301c (named_find.cpp)
void* find_named(const char* name);                        // 0x2b27b4 (gow1/engine/class_loader.cpp)
void c26_obj_play2(void* emitter, u32 sound);              // 0x2a3f68 (c26_server2.cpp)
void c26_obj_stop2(u8* o);                                 // 0x2a4280 (c26_server2.cpp)
void c26_obj_set_flags(Obj* o, u32 flags);                 // 0x2a3684 (gow1/game/actor.cpp)
void* find_named_hash2(u32 hash, u8* level);               // 0x232f44 (named_find.cpp)
struct PushPullData;
PushPullData* push_pull_data(Hfsm* h);                     // 0xf901c (listener_base.cpp)
void anim_player_seek2(void* anim, f32 time);              // 0x20e36c (class3_track2.cpp)
void anim_player_update2(Obj* anim);                        // 0x20e67c (class3_track2.cpp)
f32 anim_player_length2(void* anim);                       // 0x20ea10 (class3_track2.cpp)
u32 anim_play_clip2(f32 blend, Obj* anim, u32 clip, be<u32>* out, u32, s32 a, s32 b);   // 0x20f384 (model2.cpp)
f32 obj_time_rate2(ObjHdr* o, s32 group);                  // 0x24be88 (class3_track2.cpp)
extern const BehaviourVt k_behaviour_base_vt2;             // 0x5122c8 (chest2.cpp)
extern be<u64> g_xform_stamp;                              // 0x56b8b0 (src/engine/engine/object.cpp)
}  // namespace gowc::engine

namespace gowc::foe {
void enemy1_exit_none(engine::HfsmState*, engine::HfsmState*, engine::Hfsm*, engine::HfsmMsg*);   // 0x3add70
void enemy1_child_exit(engine::HfsmState*, engine::HfsmState*, engine::Hfsm*, engine::HfsmMsg*);  // 0x3add7c
engine::Vec4* vel_drag(f32 drag, f32 step, engine::Vec4* out, engine::Vec4 v);   // 0x6372c (actor_fields.cpp)
void phys_actor_follow_joint(engine::PhysActor* a);                            // 0x68504 (actor_fields.cpp)
}  // namespace gowc::foe
namespace gowc::engine {
void message_post2(ObjClass* sys, void* instance, const void* msg);   // 0x2347b4 (post_office.cpp)
}

namespace gowc::game {
void phys_actor_construct2(u8* a, engine::Obj* owner, void* tmpl);   // 0x67acc (creature2.cpp)
void phys_actor_reset2(u8* a);                                       // 0x67e64 (creature2.cpp)
void actor_parts_init2(u8* a);                                       // 0x65b30 (creature2.cpp)
void actor_stop2(u8* a);                                             // 0x636ec (creature2.cpp)
u8* actor_make_body2(engine::Instance* in, u8* src);                 // 0x64574 (creature2.cpp)
void* grab_handles_alloc2(u8* level);                                // 0xe2960 (chest2.cpp)
void grab_handles_find2(u8* h, engine::Model* model);                // 0xe27d4 (chest2.cpp)
void grab_handles_set2(u8* h, u8* block);                            // 0xe2760 (chest2.cpp)
extern void (*const k_grab_handles_vt2[2])();                        // 0x5119a0 (chest2.cpp)
}  // namespace gowc::game

namespace gowc::engine { be<f32>* vec4_set_up(be<f32>* v); }   // 0x3a0e78

namespace gowc::game {

namespace {
using VFn = void (*)();
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
be<f32>& f(void* base, u32 off) { return at<be<f32>>(base, off); }
be<u16>& h16(void* base, u32 off) { return at<be<u16>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }
template <class R = void, class... A>
R vcall(void* o, u32 slot, A... a) {
    auto* vt = ptr<const VFn>(u32(w(o, 0)));
    return reinterpret_cast<R (*)(void*, A...)>(vt[slot])(o, a...);
}
u8* world_current_level() {
    engine::ObjClass* wc = engine::obj_class_by_index(0x16);
    return p8(wc->vt->slot_48(wc));
}
engine::ObjClass* class_of(u8* o) { return engine::obj_class_by_index(h16(o, 2)); }
void class_slot(u8* o, u32 off) {
    engine::ObjClass* c = class_of(o);
    reinterpret_cast<void (*)(engine::ObjClass*, u8*)>(reinterpret_cast<const VFn*>(c->vt.get())[off / 4])(c, o);
}
}  // namespace

void go_io_destruct2(u8* o);
void go_io_delete2(u8* o);
void go_io_reset2(u8* o, u32 how);
u8* go_io_grab_handles2(u8* o);
void go_io_set_time2(u8* o, f32 t, const be<f32>*, u32, u32 flags);
u32 go_io_frame2(u8* o, u32);

namespace {
#define R(f) reinterpret_cast<VFn>(f)
const VFn k_go_io_vt2[] = {
    R(go_io_destruct2), R(go_io_delete2), R(go_io_frame2), R(go_io_reset2), reinterpret_cast<VFn>(gowc::game::phys_actor_up2), reinterpret_cast<VFn>(gowc::game::phys_actor_place2), R(actor_stop2),
    reinterpret_cast<VFn>(phys_actor_ret0_7_2), reinterpret_cast<VFn>(phys_actor_none_a2), reinterpret_cast<VFn>(phys_actor_nop_9_2), reinterpret_cast<VFn>(gowc::game::actor_hurt2), reinterpret_cast<VFn>(gowc::game::actor_push2), RET0, RET0, RET0,
    R(go_io_grab_handles2), RET0, reinterpret_cast<VFn>(phys_actor_nop_17_2), reinterpret_cast<VFn>(phys_actor_nop_18_2), reinterpret_cast<VFn>(phys_actor_none_b2), reinterpret_cast<VFn>(phys_actor_ret0_20_2), reinterpret_cast<VFn>(phys_actor_can_act2),
    R(go_io_set_time2), R(phys_actor_f_zero2), R(phys_actor_f_two2), R(phys_actor_f_half2), reinterpret_cast<VFn>(phys_actor_zero_26_2), reinterpret_cast<VFn>(phys_actor_one_27_2), reinterpret_cast<VFn>(phys_actor_ret0_a2), reinterpret_cast<VFn>(phys_actor_ret0_b2),
    reinterpret_cast<VFn>(phys_actor_ret0_c2), R(phys_actor_sub_290_b2_2), reinterpret_cast<VFn>(game::phys_actor_aim_point2), R(phys_actor_sub_290_2), reinterpret_cast<VFn>(phys_actor_ret0_f2), reinterpret_cast<VFn>(phys_actor_ret0_g2), reinterpret_cast<VFn>(phys_actor_ret0_h2), reinterpret_cast<VFn>(gowc::game::phys_actor_sound2),
    RET0, RET0, nullptr, nullptr};   // 0x5118f8
#undef R
}  // namespace

// @gow2 003a1080  slot 15: the grab handles
u8* go_io_grab_handles2(u8* o) { return p8(w(o, 0x29c)); }

// @gow2 003a10bc  slot 22 (the actors' slot 22 shape: amount, vector, effect value, flag): `flags` (r8) or-ed into
// g_00577500; the time +0x2c4 (0 when negative). (The vector, passed by value in r5/r6, and r7 are not used.)
void go_io_set_time2(u8* o, f32 t, const be<f32>*, u32, u32 flags) {
    g_00577500 = u32(g_00577500) | flags;
    f(o, 0x2c4) = (t < 0.0f) ? 0.0f : t;
}

// @gow2 00072720  the motion state (+0x168 low half) 1
void go_io_motion_idle2(u8* o) { w(o, 0x168) = (u32(w(o, 0x168)) & 0xffff0000u) | 1u; }

// @gow2 000726e0  the motion cleared: state 8
void go_io_motion_clear2(u8* o) {
    f(o, 0x230) = 0.0f;
    w(o, 0x254) = 0u;
    w(o, 0x260) = 0u;
    w(o, 0x168) = (u32(w(o, 0x168)) & 0xffff0000u) | 8u;
    f(o, 0x23c) = 0.0f;
    f(o, 0x234) = 0.0f;
    f(o, 0x238) = 0.0f;
    w(o, 0x270) = 0u;
    w(o, 0x26c) = 0u;
}

// @gow2 00072770  (GOW1 push_object_ride_pos 0x66818) while tied (the actor it rides, +0x188, has tie bit 0 of its
// +0x190) the position follows: the point height (+0x134) up the frame's row 1 from row 3, plus the other's move
// (+0x100; its y not added); the velocity (+0xe0) is dropped. Else 0.
engine::Vec4* go_io_ride_pos2(engine::Vec4* out, u8* o) {
    out->x = 0.0f;
    out->y = 0.0f;
    out->z = 0.0f;
    out->w = 0.0f;
    u8* other = p8(w(o, 0x188));
    if (!(u32(w(other, 0x190)) & 1)) return out;
    const f32 py = f(o, 0x134);
    const f32 y = std::fmaf(py, f32(f(o, 0x64)), f32(f(o, 0x84)));
    const f32 z = std::fmaf(py, f32(f(o, 0x68)), f32(f(o, 0x88)));
    const f32 x = std::fmaf(py, f32(f(o, 0x60)), f32(f(o, 0x80)));
    const f32 ww = std::fmaf(py, f32(f(o, 0x6c)), f32(f(o, 0x8c)));
    out->y = y + 0.0f;
    out->x = x + f32(f(other, 0x100));
    out->w = ww + f32(f(other, 0x10c));
    out->z = z + f32(f(other, 0x108));
    for (u32 i = 0; i < 4; ++i) f(o, 0xe0 + 4 * i) = 0.0f;
    return out;
}

// @gow2 00072a98  (GOW1 push_object_set_scrape 0x66b00) every child of the instance (+4) in the list of GOW2 class
// 0x19 (GOW1 class 30) of types 0..10 whose definition (+0xa0) is named "scrape..." gets v (+0xac)
void go_io_set_scrape2(f32 v, u8* o) {
    auto* in = ptr<engine::Instance>(u32(w(o, 4)));
    for (u32 link = addr_of(in->children[engine::child_slot(0x19)].get()); link != 0; link = u32(w(p8(link), 0))) {
        u8* c = p8(link - 0x1c);   // (the PS3 takes a link of 0x14 as no object; the list never holds one)
        if (((u32(w(c, 8)) >> 16) & 0xfff) > 10) continue;
        const char* name = reinterpret_cast<const char*>(p8(u32(w(p8(w(c, 0xa0)), 0x1c)) + 0x28));
        if (sdk::strnicmp(name, "scrape", 6) != 0) continue;
        f(c, 0xac) = v;
    }
}

// @gow2 00072844  the push sounds from the step: while pushed or pulled (+0x168 bit 0 or 1) and the position
// (+0x100..+0x108) is more than 0.01 from `p`: unless `flags` bit 0, the tweak's (+0x290) loop sound (+0x40) played on
// the loop emitter (+0x1a4), whose pitch then follows the speed (the step over one frame's time and over 16 x the
// tweak's speed, x 65535 / 4, less 0x8000) and +0x2be bit 0 is set; standing still with `flags` bit 0, or not moved
// at all: the loop stopped. Then the start (+0x2be bit 1, unless `flags` bit 1; tweak +0x44) and stop (bit 2; tweak
// +0x48) sounds play once on the one-shot emitter (+0x1a0) and +0x2be's low three bits are cleared
void go_io_push_sound2(u8* o, u32 flags, engine::Vec4 p) {
    auto tweak_sound = [o](u32 off) -> void* {   // a self-relative name in the tweak (0: none)
        const u32 at_ = u32(w(o, 0x290)) + off;
        const u32 rel = u32(w(p8(at_), 0));
        return engine::find_named(rel ? ptr<const char>(rel + at_) : nullptr);
    };
    const u32 st = u32(w(o, 0x168));
    bool stop = false;
    if ((st & 1) || (st & 2)) {
        const f32 dx = f32(f(o, 0x100)) - p.x, dy = f32(f(o, 0x104)) - p.y, dz = f32(f(o, 0x108)) - p.z;
        const f32 d = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
        if (d > 0.01f) {
            if (!(flags & 1))
                if (void* snd = tweak_sound(0x40)) engine::c26_obj_play2(p8(w(o, 0x1a4)), addr_of(snd));
            const f32 step = f32(g_0056bafc[0]) * f32(g_0056baf0);
            const f32 top = f32(at<be<f32>>(p8(w(o, 0x290)), 0x18)) * 16.0f;
            const s32 pitch = s32(d / step / top * 65535.0f * 0.25f);
            engine::c26_obj_set_flags(ptr<engine::Obj>(u32(w(o, 0x1a4))), u32(pitch - 0x8000));
            h16(o, 0x2be) = u16(u16(h16(o, 0x2be)) | 1);
        } else {
            stop = (flags & 1) != 0;
        }
    } else {
        stop = true;
    }
    if (stop) engine::c26_obj_stop2(p8(w(o, 0x1a4)));
    if ((u16(h16(o, 0x2be)) & 2) && !(flags & 2)) {
        if (void* snd = tweak_sound(0x44)) engine::c26_obj_play2(p8(w(o, 0x1a0)), addr_of(snd));
    }
    if (u16(h16(o, 0x2be)) & 4) {
        if (void* snd = tweak_sound(0x48)) engine::c26_obj_play2(p8(w(o, 0x1a0)), addr_of(snd));
        h16(o, 0x2be) = u16(u16(h16(o, 0x2be)) & ~7u);
    }
}

// @gow2 00072b78  the scrape sound level from the step: while pushed or pulled (+0x168 bit 0 or 1), the distance from
// the position (+0x100..+0x108) to `p` over one frame's time (rate group 0 x step) and over 16 x the tweak's speed
// (+0x290 +0x18), kept in 0..1 (0 when the step is 0.01 or less); else 0
void go_io_scrape_step2(u8* o, engine::Vec4 p) {
    f32 v = 0.0f;
    const u32 st = u32(w(o, 0x168));
    if ((st & 1) || (st & 2)) {
        const f32 dx = f32(f(o, 0x100)) - p.x, dy = f32(f(o, 0x104)) - p.y, dz = f32(f(o, 0x108)) - p.z;
        const f32 d = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
        if (d > 0.01f) {
            const f32 step = f32(g_0056bafc[0]) * f32(g_0056baf0);
            const f32 top = f32(at<be<f32>>(p8(w(o, 0x290)), 0x18)) * 16.0f;
            v = d / step / top;
            if (!(v > 0.0f)) v = 0.0f;
            else if (!(v < 1.0f)) v = 1.0f;
        }
    }
    go_io_set_scrape2(v, o);
}

// @gow2 00072748  the motion state 0x80 (floating; GOW1 push_state_float 0x667f0)
void go_io_motion_float2(u8* o) { w(o, 0x168) = (u32(w(o, 0x168)) & 0xffff0000u) | 0x80u; }
// @gow2 0007275c  the motion state 0x100 (sinking; GOW1 push_state_sink 0x66804)
void go_io_motion_sink2(u8* o) { w(o, 0x168) = (u32(w(o, 0x168)) & 0xffff0000u) | 0x100u; }

u32 creature_water_test2(u8* c, engine::Vec4* p, engine::Vec4 from, f32 h, u32 keep);   // 0x6a7d0 (creature_body2.cpp)

namespace {
// the impact marks (+0x148: z 0.1, w 1, +0x158 the value) and +0x16c bit 0x100000 (GOW1 bit 30 of the state)
void go_io_mark_impact2(u8* o, u32 v) {
    f(o, 0x150) = 0.1f;
    f(o, 0x154) = 1.0f;
    w(o, 0x158) = v;
    w(o, 0x16c) = u32(w(o, 0x16c)) | 0x100000u;
}
engine::Vec4 vec_at(u8* o, u32 off) { return engine::Vec4{f(o, off), f(o, off + 4), f(o, off + 8), f(o, off + 0xc)}; }
}  // namespace

// @gow2 000735ac  (GOW1 push_object_water 0x66de4) water under the box (the floating depth: template +0x14): a
// resting body (motion 0x380 clear) that falls into it sinks (0x100) with an impact mark; a floating one (0x80) stays
// afloat while there is water, else stops (go_io_motion_clear2); a rising one floats (with a mark), else it sinks.
// The water test starts from +0x110; the depth is (1 - float) x height (+0x124) - the point height (+0x134).
void go_io_water2(u8* o, engine::Vec4* p) {
    const u32 moving = u32(w(o, 0x168)) & 0x380;
    const f32 k = 1.0f - f32(f(p8(w(o, 0x290)), 0x14));
    const f32 h = std::fmaf(k, f32(f(o, 0x124)), -f32(f(o, 0x134)));
    if (moving == 0) {
        if (f32(f(o, 0xe4)) <= 0.0f && creature_water_test2(o, p, vec_at(o, 0x110), h, 0) != 0) {
            go_io_motion_sink2(o);
            go_io_mark_impact2(o, moving);
        }
        return;
    }
    if ((u32(w(o, 0x168)) & 0x80) && k < 1.0f) {
        if (creature_water_test2(o, p, vec_at(o, 0x110), h, 1) != 0) go_io_motion_float2(o);
        else go_io_motion_clear2(o);
        return;
    }
    if (f32(f(o, 0xe4)) > 0.0f && creature_water_test2(o, p, vec_at(o, 0x110), h, 1) != 0) {
        go_io_motion_float2(o);
        go_io_mark_impact2(o, 0);
        return;
    }
    go_io_motion_sink2(o);
}

// @gow2 00074cfc  (GOW1 push_object_joint_dot 0x68200) how far the tied actor's (+0x188) flat motion (its velocity
// +0xe0) runs along the forward row (row 2) of the model joint `joint` (against it when the tie is the other side,
// +0x190 < 0): > 0 winds forwards
f32 go_io_joint_dot2(u8* o, s32 joint) {
    auto* m = ptr<engine::Model>(u32(w(p8(w(o, 4)), 0xfc)));
    if (u64(m->stamp) != u64(engine::g_xform_stamp)) engine::model_update(m, engine::g_xform_stamp);
    const engine::Mat4& j = m->world_joints.get()[joint];
    f32 rx = j.m[8], ry = j.m[9], rz = j.m[10];
    if (s32(u32(w(o, 0x190))) < 0) {
        rx = -rx;
        ry = -ry;
        rz = -rz;
    }
    u8* other = p8(w(o, 0x188));
    const f32 x = f(other, 0xe0), z = f(other, 0xe8);
    const f32 len = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, 0.0f)));
    f32 nx = x, nz = z, ny = 0.0f;
    if (len != 0.0f) {
        const f32 inv = 1.0f / len;
        nz = z * inv;
        nx = x * inv;
        ny = inv * 0.0f;
    }
    const f32 dot = std::fmaf(nz, rz, std::fmaf(nx, rx, ny * ry));
    // (b199 test aid GOWC_IODOT=1: the wind's dot, the joint row it is taken on and the tied actor's flat velocity)
    if (static const bool iodot = std::getenv("GOWC_IODOT") != nullptr; iodot)
        std::fprintf(stderr, "[iodot] arg %x d %.3f row %.3f %.3f vel %.1f %.1f t %.3f\n", u32(w(o, 0x2b8)), dot, rx, rz, x, z,
                     f32(f(o, 0x2a8)));
    return dot;
}

// @gow2 00073a90  the sizes from the template (+0xc / +0x10, in 16ths): the box +0x120 (2x the width, the height,
// 2x the width), +0x12c.. (0, 0, 6.4, 0), +0x13c.. (0, height - 6.4, 3.2); the kind again; the grab handle ranges
// from the template's +0x60 block
void go_io_load_template2(u8* o) {
    u8* t = p8(w(o, 0x290));
    const f32 wd = f32(f(t, 0xc)) * 16.0f;
    const f32 ht = f32(f(t, 0x10)) * 16.0f;
    f(o, 0x120) = wd + wd;
    f(o, 0x124) = ht;
    f(o, 0x128) = wd + wd;
    f(o, 0x12c) = 0.0f;
    f(o, 0x130) = 0.0f;
    f(o, 0x13c) = 0.0f;
    f(o, 0x134) = 6.4f;
    f(o, 0x138) = 0.0f;
    f(o, 0x144) = 3.2f;
    f(o, 0x140) = f32(f(o, 0x124)) - 6.4f;
    h16(o, 0x2bc) = t[1];
    grab_handles_set2(p8(w(o, 0x29c)), t + 0x60);
}

// @gow2 000755ac  slot 3: the basis from the instance's matrix (rows 0-2 normalised and the scale (row 1's length)
// kept at +0x160 when it is not 1), the physics actor's reset, slot 22 (0), the template, the motion cleared, the
// actor's point (+0x110); then the instance's matrix back from the actor's (+0x90, rows 0-2 times the scale, row 3
// as is) and a new transform stamp (+0x68, only for an instance with no parent: +0x60 -1)
void go_io_reset2(u8* o, u32) {
    u8* in = p8(w(o, 4));
    f32 m[16];
    for (u32 i = 0; i < 16; ++i) m[i] = f(in, 0x20 + i * 4);
    const f32 scale = std::sqrt(m[4] * m[4] + m[5] * m[5] + m[6] * m[6]);
    if (std::fabs(scale - 1.0f) > 0.001f) {
        for (u32 r = 0; r < 3; ++r) {
            f32* v = m + r * 4;
            const f32 len = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
            if (len == 0.0f) continue;
            const f32 k = 1.0f / len;
            v[0] *= k;
            v[1] *= k;
            v[2] *= k;
        }
        f(o, 0x160) = scale;
    }
    for (u32 i = 0; i < 16; ++i) f(o, 0x10 + i * 4) = m[i];
    phys_actor_reset2(o);
    g_00577500 = 0u;
    go_io_set_time2(o, 0.0f, nullptr, 0, 0);   // (through the table, slot 22)
    go_io_load_template2(o);
    go_io_motion_clear2(o);
    engine::Vec4 pt;
    engine::actor_point(&pt, reinterpret_cast<engine::Actor*>(o), engine::Vec4{0.0f, 0.0f, 0.0f, 0.0f},
                        engine::obj_time_rate2(ptr<engine::ObjHdr>(u32(w(o, 4))), 0));
    f(o, 0x110) = pt.x;
    f(o, 0x114) = pt.y;
    f(o, 0x118) = pt.z;
    f(o, 0x11c) = pt.w;
    in = p8(w(o, 4));
    for (u32 i = 0; i < 12; ++i) f(in, 0x20 + i * 4) = scale * f32(f(o, 0x90 + i * 4));
    f(in, 0x50) = f(o, 0xc0);
    f(in, 0x54) = f(o, 0xc4);
    f(in, 0x58) = f(o, 0xc8);
    f(in, 0x5c) = 1.0f;
    const u64 s = u64(engine::g_xform_stamp) + 1;
    engine::g_xform_stamp = s;
    at<be<u64>>(in, 0x68) = (s16(u16(h16(in, 0x60))) == -1) ? s : 0;
}

// @gow2 00073dd0  (re)starts a goIO on template `t`: the instance's kind bits by the template's kind (byte 1: 0 0xc00,
// 1/2 0x1000, 3 0x10000, 4 0x20000, 5 0x100000; with 0x80000000), grab handles, reset; the animation (played from
// its start for a kind other than 0) and its length; a body; kinds 1-4 hold the animation (activated, stopped);
// kind 3 also sets the grab handles' ranges (1, 2, 0.3, 0.5)
void go_io_init2(u8* o, u8* t, u32 arg) {
    u8* in = p8(w(o, 4));
    w(in, 0xf8) = 0xffffffffu;
    actor_parts_init2(o);
    w(o, 0x290) = addr_of(t);
    auto* model = p8(w(in, 0xfc));
    w(o, 0x294) = w(model, 0x8c);
    const u32 kind = t[1];
    h16(o, 0x2bc) = u16(kind);
    static const u32 kKindBits[6] = {0x80000c00u, 0x80001000u, 0x80001000u, 0x80010000u, 0x80020000u, 0x80100000u};
    if (kind <= 5) w(in, 0xec) = u32(w(in, 0xec)) | kKindBits[kind];
    if (u8* c = p8(w(o, 0x1ac))) f(c, 0x130) = 4.0f;
    u8* h = p8(w(o, 0x29c));
    if (!h) {
        h = static_cast<u8*>(grab_handles_alloc2(world_current_level()));
        w(h, 4) = 0u;
        w(h, 0) = addr_of(k_grab_handles_vt2);
        w(o, 0x29c) = addr_of(h);
    }
    grab_handles_find2(h, reinterpret_cast<engine::Model*>(model));
    vcall(o, 3, 0u);
    u8* anim = p8(w(o, 0x294));
    if (!anim) {
        f(o, 0x2ac) = 1.0f;
    } else {
        if (h16(o, 0x2bc) != 0) {
            engine::anim_play_clip2(-1.0f, reinterpret_cast<engine::Obj*>(anim), 0, nullptr, 0, 1, 0);
            anim = p8(w(o, 0x294));
        }
        f(o, 0x2ac) = engine::anim_player_length2(anim);
    }
    w(o, 0x2b8) = arg;
    w(o, 0x298) = 0u;
    h16(o, 0x2be) = 0x100;
    w(o, 0x2a8) = 0u;
    w(o, 0x2b0) = 0u;
    w(o, 0x2b4) = 0u;
    if (!w(o, 0x1a4)) w(o, 0x1a4) = addr_of(actor_make_body2(reinterpret_cast<engine::Instance*>(in), p8(w(o, 0x1a0))));
    p8(w(o, 0x1a0))[0xb8] = 3;   // 0x2a36b0
    p8(w(o, 0x1a4))[0xb8] = 3;
    const s16 k = s16(h16(o, 0x2bc));
    if (k >= 1 && k <= 4) {
        go_io_motion_idle2(o);
        w(o, 0x2a0) = 0u;
        anim = p8(w(o, 0x294));
        if (!(h16(anim, 4) & 4)) class_slot(anim, 0x18);
        auto* a = reinterpret_cast<engine::Obj*>(anim);
        if (k == 3 || k == 4) {
            engine::anim_player_clear_eval_flags(a, 7);
            engine::anim_player_set_eval_flags(a, 2);
            if (k == 3) {
                u8* g = vcall<u8*>(o, 15);
                f(g, 0x38) = 0.5f;
                f(g, 0x2c) = 1.0f;
                f(g, 0x30) = 2.0f;
                f(g, 0x34) = 0.3f;
            }
        } else {
            if (!(t[3] & 4) || !(engine::anim_player_flags(a) & 1)) {
                engine::anim_player_clear_eval_flags(a, 5);
                engine::anim_player_set_eval_flags(a, 2);
            }
            engine::anim_player_seek2(anim, 0.0f);
            f(anim, 0x2c) = 0.0f;
        }
    }
    w(o, 0x278) = 0x4000000u;
    w(o, 0x2a4) = 0u;
    o[0x2c1] = 1;
}

// @gow2 000742d0 @gow2 00074370  a goIO on its owner: a physics actor, its table, always on when everything is or the wad is being
// prefilled, no grab handles yet; then init
void go_io_construct2(u8* o, engine::Obj* owner, u8* t, u32 arg) {
    phys_actor_construct2(o, owner, nullptr);
    w(o, 0) = addr_of(k_go_io_vt2);
    o[0x2c0] = (u32(g_005752dc) != 0 || u32(g_0057667c) != 0) ? 1 : 0;
    w(o, 0x29c) = 0u;
    go_io_init2(o, t, arg);
}

// @gow2 00072c44  the animation's progress posted: time `t` of length `len` as a percentage (0 at or before the
// start, 99 short of the end, 100 at it or with no length) and `x` x100; when either changed (+0x2b0, +0x2b4) the
// instance's handle (+0x188 +4, 0 with none) kept at +0x298 and, unless muted (+0x2c1 bit 0), script event 0x3ff
// posted with the event arg (+0x2b8)
void go_io_progress2(u8* o, f32 t, f32 len, f32 x) {
    s32 pct;
    if (len <= 0.0f) {
        pct = 100;
    } else {
        pct = s32(t * 100.0f / len + 0.5f);
        if (pct <= 0) pct = 0;
        else if (pct > 99) pct = len <= t ? 100 : 99;
    }
    const s32 xs = s32(x * 100.0f);
    if (s32(w(o, 0x2b0)) == pct && s32(w(o, 0x2b4)) == xs) return;
    // (b199 test aid GOWC_IOLOG=1: the progress each time its percent changes)
    if (static const bool iolog = std::getenv("GOWC_IOLOG") != nullptr; iolog && s32(w(o, 0x2b0)) != pct)
        std::fprintf(stderr, "[io] prog arg %x pct %d sp %d\n", u32(w(o, 0x2b8)), pct, xs);
    w(o, 0x2b0) = u32(pct);
    w(o, 0x2b4) = u32(xs);
    u32 inst = 0;
    if (const u32 r = w(o, 0x188)) inst = w(p8(r), 4);
    w(o, 0x298) = inst;
    if (!(o[0x2c1] & 1)) script_event_post2(0x3ff, w(o, 0x2b8), u32(pct), u32(xs), inst);
}

// @gow2 00072d70  running (+0x2c1 bit 0x20) from the start (+0x2a0 0): the animation's +0x2c cleared and the
// progress posted at its time
void go_io_run2(u8* o) {
    o[0x2c1] |= 0x20;
    w(o, 0x2a0) = 0u;
    if (const u32 anim = w(o, 0x294)) {
        w(p8(anim), 0x2c) = 0u;
        const f32 t = engine::anim_player_time2(p8(w(o, 0x294)));
        go_io_progress2(o, t, f32(at<be<f32>>(o, 0x2ac)), f32(at<be<f32>>(o, 0x2a0)));
    }
}

u32 creature_ground_probe2(u8* c, engine::Vec4* p, engine::Vec4 from, u32 mask, be<f32>* dot);   // 0x6c174 (creature2.cpp)

// @gow2 00072df8  (GOW1 push_object_float_ground 0x66ca0) a floating body (+0x168 bit 0x80) that finds ground under
// p (from +0x110): above half its height (+0x124) under the water line (+0x250) it is on the ground (state 1), else
// it stays where it was
engine::Vec4* go_io_float_ground2(engine::Vec4* out, u8* o, engine::Vec4 p) {
    if (u32(w(o, 0x168)) & 0x80) {
        const engine::Vec4 keep = p;
        be<f32> dot[10];
        if (creature_ground_probe2(o, &p, vec_at(o, 0x110), 0x8020000u, dot) != 0) {
            const f32 line = std::fmaf(f32(f(o, 0x124)), -0.5f, f32(f(o, 0x250)));
            if (f32(p.y) > line) go_io_motion_idle2(o);
            else p = keep;
        }
    }
    *out = p;
    return out;
}

// @gow2 00072830  stopped: +0x2c1 bit 0x20 cleared
void go_io_halt2(u8* o) { o[0x2c1] &= 0xdf; }

// @gow2 00078dc8  (GOW1 push_object_wheel 0x6d950; GOW2's kinds 3 / 4 are GOW1's 5 / 6) a wheel: while untied (the tie
// joint +0x18c is -1) or already running back (speed +0x2a0 -4), once the instance's +0xec 0x30000 are set and the
// clip has started they are cleared and it runs back at -4; tied it runs forward at 1 (the animation +0x294 woken).
// At the clip's end (+0x2ac) going forward it stops (flags off); back at the start it stops and the instance gets
// 0x80010000 (kind 3) / 0x80020000 (kind 4). The animation's speed (+0x2c) follows and the progress is posted.
void go_io_wheel2(u8* o) {
    const s32 tie = s32(u32(w(o, 0x18c)));
    u8* anim = p8(w(o, 0x294));
    const f32 t = engine::anim_player_time2(anim);
    be<u32>& flags = w(p8(w(o, 4)), 0xec);
    if (tie == -1 || f32(f(o, 0x2a0)) == -4.0f) {
        if ((u32(flags) & 0x30000) && !(t <= 0.0f)) {   // (NaN as the PS3: cleared)
            flags = u32(flags) & ~0x30000u;
            f(o, 0x2a0) = -4.0f;
        }
    } else {
        f(o, 0x2a0) = 1.0f;
        if (!(h16(anim, 4) & 4)) class_slot(anim, 0x18);
    }
    const f32 len = f(o, 0x2ac);
    bool forward;
    if (len <= t) {
        if (f32(f(o, 0x2a0)) > 0.0f) {
            flags = u32(flags) & ~0x30000u;
            f(o, 0x2a0) = 0.0f;
            forward = true;
        } else {
            forward = !(f32(f(o, 0x2a0)) < 0.0f);
        }
    } else {
        forward = f32(f(o, 0x2a0)) >= 0.0f;
    }
    if (forward) {
        f(p8(w(o, 0x294)), 0x2c) = f32(f(o, 0x2a0));
        go_io_progress2(o, t, len, f(o, 0x2a0));
        return;
    }
    if (t == 0.0f) {
        f(o, 0x2a0) = 0.0f;
        const s16 kind = s16(u16(h16(o, 0x2bc)));
        if (kind == 3) flags = u32(flags) | 0x80010000u;
        else if (kind == 4) flags = u32(flags) | 0x80020000u;
        go_io_progress2(o, t, len, f(o, 0x2a0));
    }
    f(p8(w(o, 0x294)), 0x2c) = f32(f(o, 0x2a0));
}

// @gow2 00073c40  set by kind (+0x2bc): 0 the instance's +0xec gets 0x80000c00, 5 0x80100000; 1-2 its 0x1000 cleared,
// `v` kept at +0x2a4 and +0x2c1 bit 8 traded for 4; 3-4 +0x2a0 -4
void go_io_set2(u8* o, f32 v) {
    const u16 kind = h16(o, 0x2bc);
    if (kind > 5) return;
    u8* in = p8(w(o, 4));
    switch (kind) {
    case 0: w(in, 0xec) = u32(w(in, 0xec)) | 0x80000c00u; break;
    case 5: w(in, 0xec) = u32(w(in, 0xec)) | 0x80100000u; break;
    case 3:
    case 4: at<be<f32>>(o, 0x2a0) = -4.0f; break;
    default:
        w(in, 0xec) = u32(w(in, 0xec)) & ~0x1000u;
        at<be<f32>>(o, 0x2a4) = v;
        o[0x2c1] = u8((o[0x2c1] & ~0x08) | 0x04);
        break;
    }
}

// @gow2 00075b2c  the goIO's saved state put back (saved_push_find2: x, y, z floats and a 16-bit yaw, kinds 0..4
// only): kind 0 stands at (x, y - the point height +0x134, z) turned by the yaw (+0x110 the point itself, both actor
// frame pairs, the node's local matrix with a fresh stamp, then actor_set_xform); kinds 1 / 2 seek the animation to x
// (z < 0: also +0x2a4 = y; else with y >= 0 to the end and the node's +0xec 0x1000 off); kinds 3 / 4 with x == 0 go
// to the end with +0xec 0x30000 off and +0x2c 0; then the animation updates
void go_io_restore2(u8* o) {
    u8* n = p8(w(o, 4));
    u8 st[16];
    if (!saved_push_find2(reinterpret_cast<engine::Instance*>(n), st, o)) return;
    const u32 kind = u16(h16(o, 0x2bc));
    if (kind > 4) return;
    const f32 x = f(st, 0), y = f(st, 4), z = f(st, 8);
    u8* pl = p8(w(o, 0x294));
    switch (kind) {
    case 0: {
        f(o, 0x110) = x; f(o, 0x11c) = 1.0f; f(o, 0x114) = y; f(o, 0x118) = z;
        const f32 ang = f32(s16(h16(st, 0xc))) * 3.14159274f / 32767.0f;
        const f32 h = f(o, 0x134);
        const f32 k = h * 0.0f;
        const f32 tx = x - k, ty = y - h, tz = z - k, tw = 1.0f - k;
        const f32 c = math::sin_cos(ang, 1), sn = math::sin_cos(ang, 0);
        const f32 rows[16] = {c, 0.0f, -sn, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, sn, 0.0f, c, 0.0f, tx, ty, tz, tw};
        for (u32 i = 0; i < 16; i++) {
            f(o, 0x50 + i * 4) = rows[i];
            f(o, 0x90 + i * 4) = rows[i];
            f(n, 0x20 + i * 4) = rows[i];
        }
        engine::node_touch(reinterpret_cast<engine::Node*>(n));
        for (u32 i = 0; i < 16; i++) f(o, 0x10 + i * 4) = f32(f(n, 0x20 + i * 4));
        actor_set_xform(reinterpret_cast<engine::Actor*>(o), reinterpret_cast<const engine::Mat4*>(o + 0x50));
        return;
    }
    case 1:
    case 2:
        if (z < 0.0f) {
            f(o, 0x2a4) = y;
            engine::anim_player_seek2(pl, x);
        } else if (y < 0.0f) {
            engine::anim_player_seek2(pl, x);
        } else {
            w(n, 0xec) = u32(w(n, 0xec)) & ~0x1000u;
            engine::anim_player_seek2(pl, f(o, 0x2ac));
        }
        w(p8(w(o, 0x294)), 0x2c) = 0u;
        break;
    default:
        if (x != 0.0f) return;
        w(n, 0xec) = u32(w(n, 0xec)) & ~0x30000u;
        engine::anim_player_seek2(pl, f(o, 0x2ac));
        f(p8(w(o, 0x294)), 0x2c) = 0.0f;
        break;
    }
    engine::anim_player_update2(reinterpret_cast<engine::Obj*>(p8(w(o, 0x294))));
}

// @gow2 00076890  posed from its animation (0x75b2c) unless always on (+0x2c0) or while +0x2c1 bit 0 is clear
void go_io_pose2(u8* o) {
    if (o[0x2c0]) return;
    if (!(o[0x2c1] & 1)) return;
    go_io_restore2(o);
}

// @gow2 00073b98  a goIO from the "goIO" pool of the level's heap
void* go_io_alloc2(u8* level) {
    mem::Pool* pool = engine::dyna_pool_find(g_00577538, ptr<mem::Heap>(u32(w(level, 0x9c))));
    return pool ? mem::pool_alloc(pool) : nullptr;
}

// @gow2 00073b34  back to the pool of its heap
void go_io_free2(u8* o) {
    if (mem::Pool* pool = engine::dyna_pool_find(g_00577538, mem::heap_of(addr_of(o)))) mem::pool_free(pool, o);
}

// @gow2 00074b68 @gow2 00074410  slot 0: its second body taken off the instance (unless the level is going: its +0x88 record's
// +8 bit 2) and freed, the grab handles deleted, then the actor's destructor
void go_io_destruct2(u8* o) {
    w(o, 0) = addr_of(k_go_io_vt2);
    if (u8* b = p8(w(o, 0x1a4))) {
        engine::ObjClass* c1 = engine::obj_class_by_index(engine::kClassInstance);
        auto* lvl = static_cast<u8*>(c1->vt->slot_50(c1, ptr<engine::ObjHdr>(u32(w(o, 4)))));
        if (!(h16(p8(w(lvl, 0x88)), 8) & 2)) {
            engine::instance_remove_child(ptr<engine::Instance>(u32(w(o, 4))), reinterpret_cast<engine::Obj*>(b));
            b = p8(w(o, 0x1a4));
            if (h16(b, 4) & 4) class_slot(b, 0x20);
            b = p8(w(o, 0x1a4));
            class_slot(b, 0x24);
        }
        w(o, 0x1a4) = 0u;
    }
    if (u8* g = p8(w(o, 0x29c))) vcall(g, 1);
    w(o, 0) = 0x00511800u;   // the physics actor's table
    game::actor_destruct2(o);
}

// @gow2 000749d0  slot 1: ... and freed
void go_io_delete2(u8* o) {
    go_io_destruct2(o);
    go_io_free2(o);
}

// ---- the frame (slot 2) and the physics / wind it runs (each checked against the asm) ----

engine::Vec4* creature_ride2(engine::Vec4* out, u8* c, engine::Vec4 v);                                    // 0x6eeb0
void actor_place_smooth2(f32 rate, u8* c, engine::Vec4 from, engine::Vec4 to, const engine::Mat4* X);   // 0x64b94
void actor_grid_mark2(u8* a, u32 wx);                                                                   // 0x63e38
u32 body_push2(u8* c, engine::Vec4* p);                                                                 // 0x67870
u32 push_object_walls2(u8* c, engine::Vec4* p, u32 mask);                                               // 0x72f3c
u32 creature_ceiling_probe2(u8* c, engine::Vec4* p, engine::Vec4 from, u32 snap, u32 mask, be<f32>* dot);   // 0x6ba70
void actor_state_set2_b173(u8* a);                                                                      // 0x72734 (state 2: sliding)
s32 step_report2();                                                                                     // 0x67764

namespace {
f32 half_to_f32(u16 h) {   // a half float (no denormals, no infinities): its bits moved up, then x 2^112
    const u32 bits = ((u32(h) & 0x8000u) << 16) | ((u32(h) & 0x7fffu) << 13);
    return std::bit_cast<f32>(bits) / std::bit_cast<f32>(0x07800000u);
}
void post_40f(u8* in, u32 a, u32 b) {   // message 0x40f to the instance (the post office, class 19)
    engine::InstanceEvent ev{};
    ev.type = 0x40f;
    ev.a = a;
    ev.b = b;
    ev.c = 0u;
    ev.d = 0u;
    engine::message_post2(engine::obj_class_by_index(19), in, &ev);
}
void set_vec(u8* o, u32 off, engine::Vec4 v) {
    f(o, off) = v.x;
    f(o, off + 4) = v.y;
    f(o, off + 8) = v.z;
    f(o, off + 0xc) = v.w;
}
f32 frame_step() { return f32(g_0056bafc[0]) * f32(g_0056baf0); }
// -1 below 0, 0 at 0, else 1 (NaN 1)
s32 sign_a(f32 v) { return v < 0.0f ? -1 : (v <= 0.0f ? 0 : 1); }
// -1 below 0, 1 above, else 0 (NaN 0)
s32 sign_b(f32 v) { return v < 0.0f ? -1 : (v > 0.0f ? 1 : 0); }
// 1 above 0, 0 at 0, else -1 (NaN -1)
s32 sign_c(f32 v) { return v >= 0.0f ? (v <= 0.0f ? 0 : 1) : -1; }
}  // namespace

// @gow2 000745a4  (GOW1 push_object_velocity 0x696c8 with GOW2's fields) the velocity (+0xe0) for this frame at the
// time rate: resting / pushed (+0x168 & 0x380 clear): drag 1; pushed (bit 0) with nothing ridden (+0x26c), no drive,
// no flat motion and not carried (+0x2c1 bit 1) it stays still (*still: 1, or with a ground material (+0x254) its
// flags word's 0x1000 clear); else gravity (x -16) and, unless falling / held (+0x168 & 0x104c: then at most -800
// down), the speed is capped at the tweak's (+0x18) x 16, or while carried the carry ends below it (+0x2c1 bit 1 off,
// the instance's +0xec 0x800 on) or the instance's 0x800 goes off. Floating / sinking (0x380): drag 0.5; sinking
// (0x100) drifts by 0.025 of the gravity step up or down (the template's +0x14 float depth > 0: up), faster down once
// under a tenth of the gravity. Then the point it moves to (actor_point with the drive).
engine::Vec4* go_io_velocity2(engine::Vec4* out, u8* o, be<u32>* still, engine::Vec4 drive) {
    const f32 rate = engine::obj_time_rate2(ptr<engine::ObjHdr>(u32(w(o, 4))), 0);
    u8* tm = p8(w(o, 0x290));
    if (!(u32(w(o, 0x168)) & 0x380)) {
        engine::Vec4 v;
        foe::vel_drag(1.0f, rate, &v, vec_at(o, 0xe0));
        set_vec(o, 0xe0, v);
        if (u32(w(o, 0x168)) & 1) {
            if (u32(w(o, 0x26c)) != 0) {
                *still = 0u;
            } else if (f32(drive.x) == 0.0f && f32(drive.y) == 0.0f && f32(drive.z) == 0.0f && f32(drive.w) == 0.0f &&
                       f32(v.x) == 0.0f && f32(v.z) == 0.0f && !(o[0x2c1] & 2)) {
                const u32 mat = w(o, 0x254);
                *still = mat ? (((u32(w(p8(mat + u32(g_0057683c)), 0)) ^ 0x1000u) >> 12) & 1u) : 1u;
            } else {
                *still = 0u;
            }
        }
        if (u32(*still) != 0) {
            engine::actor_point(out, reinterpret_cast<engine::Actor*>(o), drive, rate);
            return out;
        }
        const f32 x = f32(f(o, 0xe0)) + 0.0f;
        const f32 z = f32(f(o, 0xe8)) + 0.0f;
        const f32 ww = f32(f(o, 0xec)) + 0.0f;
        const f32 y = std::fmaf(rate * f32(g_005434a4), -16.0f, f32(f(o, 0xe4)));
        f(o, 0xe0) = x;
        f(o, 0xe8) = z;
        f(o, 0xec) = ww;
        f(o, 0xe4) = y;
        if (u32(w(o, 0x168)) & 0x104c) {
            if (y < -800.0f) f(o, 0xe4) = -800.0f;
        } else {
            const f32 top = f32(f(tm, 0x18)) * 16.0f;
            const f32 speed = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y)));
            if (!(o[0x2c1] & 2)) {
                if (top <= speed) {
                    const f32 s = top / speed;
                    f(o, 0xec) = s * ww;
                    f(o, 0xe0) = s * x;
                    f(o, 0xe4) = s * y;
                    f(o, 0xe8) = s * z;
                }
            } else if (speed < top) {
                o[0x2c1] = u8(o[0x2c1] & ~2u);
                w(p8(w(o, 4)), 0xec) = u32(w(p8(w(o, 4)), 0xec)) | 0x800u;
            } else {
                w(p8(w(o, 4)), 0xec) = u32(w(p8(w(o, 4)), 0xec)) & ~0x800u;
            }
        }
    } else {
        engine::Vec4 v;
        foe::vel_drag(0.5f, rate, &v, vec_at(o, 0xe0));
        set_vec(o, 0xe0, v);
        if (u32(w(o, 0x168)) & 0x100) {
            const f32 dir = f32(f(tm, 0x14)) > 0.0f ? 0.025f : -0.025f;
            const f32 g = g_005434a4;
            f(o, 0xec) = f32(v.w) + 0.0f;
            f(o, 0xe0) = f32(v.x) + 0.0f;
            f(o, 0xe8) = f32(v.z) + 0.0f;
            f(o, 0xe4) = std::fmaf((rate * g) * 16.0f, dir, f32(v.y));
            const f32 g2 = g_005434a4;
            const f32 vy = f(o, 0xe4);
            if (vy < (g2 * 0.1f) * -16.0f) f(o, 0xe4) = vy - ((rate * g2) * 16.0f) * -4.0f;
        }
    }
    engine::actor_point(out, reinterpret_cast<engine::Actor*>(o), drive, rate);
    return out;
}

// @gow2 00074e78  (GOW1 push_object_move 0x69afc; GOW2 has no kind-8 probes) the body's move to p: pushed out of
// other bodies and the side walls; a push into a wall takes that part off the velocity (a hard one, < -8, sets
// +0x2be bit 1; a fresh impact mark when +0x150 is 1); then floating / sinking (0x380) the float ground test, rising
// the ceiling, else the ground: none: the motion cleared; falling / held (0x104c): below where it was it keeps its
// place and velocity, else (not on its first frame, +0x2c1 bit 0) it lands (+0x2be bit 2) and the fall (velocity y
// / -16) hurts with message 0x40f: the hero standing on it (his +0x3cc handle names this instance) over the global
// block's +0x50, anyone over 3. A floor flatter than 0x5434b0, not slippery (0x40020) and slower than 1.6 rests it
// (state 1), else it slides (2). Last the segment from the last point (+0x110) to p must be free (pulled 0.05 off
// the wall, up to 4 tries; then the last point).
engine::Vec4* go_io_move2(engine::Vec4* out, u8* o, engine::Vec4 p) {
    const u32 mask = (u32(w(o, 0x278)) & 0x4300000u) | 0x2030002u;
    for (s32 tries = 0;; ++tries) {
        const engine::Vec4 p_in = p;   // (PC test aid, b193)
        u32 hit = body_push2(o, &p);
        const f32 x0 = p.x, z0 = p.z, w0 = p.w;
        hit |= push_object_walls2(o, &p, 0x8020000u);
        if (static const bool gl = std::getenv("GOWC_GRABLOG") != nullptr; gl && (u32(w(o, 0x16c)) & 8) && hit) {   // (PC test aid, b193: what stops a carried box)
            static u32 bn = 0;
            if (bn++ % 10 == 0)
                std::fprintf(stderr, "boxwall hit %x in %.1f %.1f %.1f bodies %.1f %.1f walls %.1f %.1f vel %.1f %.1f\n", hit, f32(p_in.x),
                             f32(p_in.y), f32(p_in.z), x0, z0, f32(p.x), f32(p.z), f32(f(o, 0xe0)), f32(f(o, 0xe8)));
        }
        if (hit != 0) {
            const f32 dx = f32(p.x) - x0;
            const f32 dz = f32(p.z) - z0;
            const f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, 0.0f)));
            f32 nx = dx, ny = 0.0f, nz = dz;
            if (len != 0.0f) {
                const f32 inv = 1.0f / len;
                ny = inv * 0.0f;
                nz = dz * inv;
                nx = dx * inv;
            }
            const f32 dot = std::fmaf(nz, f32(f(o, 0xe8)), std::fmaf(nx, f32(f(o, 0xe0)), ny * f32(f(o, 0xe4))));
            if (dot < 0.0f) {
                const f32 a = std::fabs(dot);
                const f32 vx = std::fmaf(nx, a, f32(f(o, 0xe0)));
                const f32 vy = std::fmaf(ny, a, f32(f(o, 0xe4)));
                const f32 vz = std::fmaf(nz, a, f32(f(o, 0xe8)));
                const f32 vw = std::fmaf(f32(p.w) - w0, a, f32(f(o, 0xec)));
                f(o, 0xe0) = vx;
                f(o, 0xe4) = vy;
                f(o, 0xe8) = vz;
                f(o, 0xec) = vw;
            }
            if (dot < -8.0f) h16(o, 0x2be) = u16(u16(h16(o, 0x2be)) | 2);
            if (f32(f(o, 0x150)) == 1.0f) go_io_mark_impact2(o, 0);
        }
        if (u32(w(o, 0x168)) & 0x380) {
            engine::Vec4 q;
            go_io_float_ground2(&q, o, p);
            p = q;
        } else if (!(f32(f(o, 0xe4)) <= 0.0f)) {
            be<f32> dot[10];
            creature_ceiling_probe2(o, &p, vec_at(o, 0x110), 0, 0x8020000u, dot);
        } else {
            const f32 vw = f(o, 0xec), vz = f(o, 0xe8), vx = f(o, 0xe0), vy = f(o, 0xe4);
            const f32 py0 = p.y;
            be<f32> dot[10];
            if (creature_ground_probe2(o, &p, vec_at(o, 0x110), 0x8020000u, dot) == 0) {
                if (!(u32(w(o, 0x168)) & 0x380)) go_io_motion_clear2(o);
            } else {
                bool rest_check = true;
                if (u32(w(o, 0x168)) & 0x104c) {
                    if (f32(p.y) < py0) {
                        p.y = py0;
                        f(o, 0xe0) = vx;
                        f(o, 0xe4) = vy;
                        f(o, 0xe8) = vz;
                        f(o, 0xec) = vw;
                        rest_check = false;
                    } else if (!(o[0x2c1] & 1)) {
                        h16(o, 0x2be) = u16(u16(h16(o, 0x2be)) | 4);
                        if (const u32 pl = g_00577968) {
                            const u32 inst = w(o, 4);
                            const u32 hd = w(p8(w(p8(pl), 4)), 0x3cc);
                            u8* e = p8(u32(g_00577518) + 8 + (hd & 0x1ff) * 12);
                            const u32 on = (u32(w(e, 0)) == hd) ? u32(w(e, 4)) : 0u;
                            const f32 fall = vy * -0.0625f;
                            const bool hurt = (on == inst) ? !(f32(f(p8(u32(g_00576790)), 0x50)) >= fall) : !(fall <= 3.0f);
                            if (hurt) post_40f(p8(inst), u32(s32(fall)), 1u);
                        }
                    }
                }
                if (rest_check) {
                    const u32 flags = w(p8(u32(w(o, 0x254)) + u32(g_00576838)), 0);
                    if (!(f32(dot[0]) <= f32(g_005434b0)) && !(flags & 0x40020u) &&
                        std::sqrt(std::fmaf(vz, vz, std::fmaf(vx, vx, 0.0f))) < 1.6f) {
                        f(o, 0xe0) = vx;
                        f(o, 0xe8) = vz;
                        go_io_motion_idle2(o);
                    } else {
                        actor_state_set2_b173(o);
                    }
                }
            }
        }
        CollQuery2& q = coll_query2();
        q._00 = 0xfe14e008u;
        q.flags = 2;
        q._10[1] = u32(w(o, 4));
        q.mask = mask;
        q.report = step_report2;
        q._10[0] = 0;
        q._10[2] = 0;
        q.data = 0;
        q._20 = 0;
        if (level_hit_segment2(u32(g_006b9ce8), vec_at(o, 0x110), p) == 0) break;
        const CollHit2& h = coll_hit2();
        p.y = std::fmaf(f32(h.normal.y), 0.05f, f32(h.point.y));
        p.z = std::fmaf(f32(h.normal.z), 0.05f, f32(h.point.z));
        p.w = std::fmaf(f32(h.normal.w), 0.05f, f32(h.point.w));
        p.x = std::fmaf(f32(h.normal.x), 0.05f, f32(h.point.x));
        if (tries == 3) {
            p = vec_at(o, 0x110);
            break;
        }
    }
    *out = p;
    return out;
}

// @gow2 000768b0  the template's stop (its list at +0x3c: count in the low 12 bits, a self-relative offset in the
// upper 20; each a fraction of the clip) that fraction x falls on: within the stop's reach (+0x38) either side, eps
// added; past the reach below the stop it counts one turn on (stop + 1, a looping clip). -1: none.
f32 go_io_stop_near2(u8* o, f32 x, f32 eps) {
    u8* t = p8(w(o, 0x290));
    const u32 word = w(t, 0x3c);
    const u32 n = word & 0xfff;
    const f32 reach = f(t, 0x38);
    if (n == 0) return -1.0f;
    const u32 list = word ? addr_of(t) + 0x3c + u32(s32(word) >> 12) : 0u;
    for (u32 i = 0; i < n; ++i) {
        const f32 s = f(p8(list + 4 * i), 0);
        const f32 below = s - reach;
        if (below - eps <= x && eps + (reach + s) >= x) return s;
        if ((below + 1.0f) - eps <= x) return s + 1.0f;
    }
    return -1.0f;
}

// @gow2 00076d30  the wind's goal: *entry the speed entry of the template (+0x1c forwards, +0x24 back, +0x2c a set
// goal: {accel, top speed}), *target the clip fraction to reach (-1 none), *flag set to stop. A set goal (+0x2c1 bit
// 2, from go_io_set2) first runs it untied (bit 3 on with speed 0 and the instance's +0xec 0x80001000); tied the goal
// is dropped. Without the instance's 0x1000 nothing is driven (0). Tied: the nearest stop (template +3 bit 3) is
// kept at +0x2a4; the tied actor winding forwards (go_io_joint_dot2 > 0) aims far ahead (0x56bc90 +0x28), backwards
// far behind when the template allows (+3 bit 2), else stop. Untied: the goal (+0x2a4) or the nearest stop; none: back
// to 0 (+0x24, stop flag from bit 2, a 0 top speed or still moving forwards); a looping clip takes the nearer turn.
s32 go_io_wind_goal2(u8* o, f32 frac, f32 eps, s32 tied, s32 tie, u32* entry, f32* target, u32* flag) {
    u8* in = p8(w(o, 4));
    // (b189 test aid GOWC_IOLOG=1: a wound goIO's template stops and its goal, each time tied or the kept stop changes)
    if (static const bool iolog = std::getenv("GOWC_IOLOG") != nullptr; iolog) {
        static u32 seen_o[16], seen_k[16];
        const u32 key = (tied ? 0x80000000u : 0u) | (u32(w(o, 0x2a4)) >> 4) | (u32(o[0x2c1]) << 24);
        u32 i = 0;
        while (i < 16 && seen_o[i] && seen_o[i] != addr_of(o)) ++i;
        if (i < 16 && (seen_o[i] != addr_of(o) || seen_k[i] != key)) {
            seen_o[i] = addr_of(o);
            seen_k[i] = key;
            u8* t = p8(w(o, 0x290));
            const u32 word = w(t, 0x3c);
            std::fprintf(stderr, "[io] %08x arg %x tied %d frac %.2f kept %.2f fl %02x tm3 %02x reach %.3f back %.3f/%.3f fwd %.3f/%.3f len %.3f sp %.3f stops %u:",
                         addr_of(o), u32(w(o, 0x2b8)), tied, frac, f32(f(o, 0x2a4)), o[0x2c1], t[3], f32(f(t, 0x38)),
                         f32(f(t, 0x24)), f32(f(t, 0x28)), f32(f(t, 0x1c)), f32(f(t, 0x20)), f32(f(o, 0x2ac)), f32(f(o, 0x2a0)),
                         word & 0xfff);
            for (u32 k = 0; k < (word & 0xfff) && k < 8; ++k)
                std::fprintf(stderr, " %.3f", f32(f(p8(addr_of(t) + 0x3c + u32(s32(word) >> 12) + 4 * k), 0)));
            std::fprintf(stderr, "\n");
        }
    }
    *entry = 0u;
    *target = -1.0f;
    if (o[0x2c1] & 4) {   // (a loop on the PS3: bit 2 is cleared inside, so it runs once)
        *entry = u32(w(o, 0x290)) + 0x2c;
        *target = f(o, 0x2a4);
        const u8 b = o[0x2c1];
        if (!(b & 8)) {
            o[0x2c1] = u8(b | 8);
            w(o, 0x2a0) = 0u;
            w(in, 0xec) = u32(w(in, 0xec)) | 0x80001000u;
        }
        if (!tied) return 1;
        f(o, 0x2a4) = -1.0f;
        o[0x2c1] = u8(o[0x2c1] & ~0x0cu);
        *entry = 0u;
        *target = -1.0f;
    }
    if (!(u32(w(in, 0xec)) & 0x1000)) return 0;
    u8* tm = p8(w(o, 0x290));
    const f32 far = *reinterpret_cast<const be<f32>*>(g_0056bc90 + 0x28);
    if (tied) {
        *entry = addr_of(tm) + 0x1c;
        if (tm[3] & 8) {
            const f32 s = go_io_stop_near2(o, frac, eps);
            *target = s;
            if (s >= 0.0f && f32(f(o, 0x2a4)) != s) f(o, 0x2a4) = s;
        }
        const f32 d = go_io_joint_dot2(o, tie);
        tm = p8(w(o, 0x290));
        if (!(d <= 0.0f)) {
            *target = far;
            return 1;
        }
        if (!(tm[3] & 4) || d >= 0.0f) {
            *flag = 1u;
            return 1;
        }
        *target = -far;
        return 1;
    }
    f32 s = f(o, 0x2a4);
    if (s < 0.0f) {
        s = go_io_stop_near2(o, frac, eps);
        f(o, 0x2a4) = s;
    }
    if (s < 0.0f) {
        const u32 e = u32(w(o, 0x290)) + 0x24;
        *entry = e;
        u32 fl = p8(w(o, 0x290))[3] & 4u;
        *flag = fl;
        fl |= (f32(f(p8(e), 4)) == 0.0f) ? 1u : 0u;
        *flag = fl;
        fl |= (f32(f(o, 0x2a0)) > 0.0f) ? 1u : 0u;
        *flag = fl;
        *target = 0.0f;
        return 1;
    }
    tm = p8(w(o, 0x290));
    *entry = addr_of(tm) + ((tm[3] & 8) ? 0x24u : 0x1cu);
    *target = f(o, 0x2a4);
    if (!(engine::anim_player_flags(ptr<engine::Obj>(u32(w(o, 0x294)))) & 1)) return 1;
    const f32 d = f32(f(o, 0x2a4)) - frac;
    if (!(std::fabs(d) > 0.5f)) return 1;
    f32 k = -1.0f;
    if (!(d < 0.0f)) k = f32(d > 0.0f ? 1 : 0);
    *target = *target - k;
    return 1;
}

// @gow2 0007696c  the wind's speed (+0x2a0) toward the goal for one frame (rate group 0 x step): stopping (flag)
// it eases to 0 by the template's +0x34 (kept within the entry's top speed), done at 0; untied, a goal crossed or
// within eps is done (1); else it speeds up (entry +0) toward the goal, at most the top speed (+4), done (1) at the
// clip's end (start backwards) of a clip that does not loop; a step that would pass the goal is cut to land on it
s32 go_io_wind_drive2(u8* o, u32 entry, f32 frac, f32 target, f32 eps, s32 tied, u32 flag, s32 crossed, u32 looping) {
    const f32 step = frame_step();
    u8* e = p8(entry);
    if (flag != 0) {
        f32 sp = f(o, 0x2a0);
        if (!(sp <= 0.0f)) {
            sp = sp - step * f32(f(p8(w(o, 0x290)), 0x34));
            f(o, 0x2a0) = sp;
            const f32 top = f(e, 4);
            if (sp <= 0.0f) sp = 0.0f;
            if (sp >= top) sp = top;
        } else if (sp >= 0.0f) {
            return sp == 0.0f ? 1 : 0;
        } else {
            sp = std::fmaf(step, f32(f(p8(w(o, 0x290)), 0x34)), sp);
            f(o, 0x2a0) = sp;
            const f32 lo = -f32(f(e, 4));
            if (!(sp > lo)) sp = lo;
            if (!(sp < 0.0f)) sp = 0.0f;
        }
        f(o, 0x2a0) = sp;
        return sp == 0.0f ? 1 : 0;
    }
    const f32 d = target - frac;
    if (!tied) {
        if (crossed) return 1;
        if (std::fabs(d) <= eps) return 1;
    }
    s32 done;
    if (!(d <= 0.0f)) {
        if (!looping && frac >= 1.0f) {
            done = 1;
        } else {
            f32 sp = std::fmaf(step, f32(f(e, 0)), f32(f(o, 0x2a0)));
            f(o, 0x2a0) = sp;
            if (sp > f32(f(e, 4))) sp = f(e, 4);
            done = 0;
            f(o, 0x2a0) = sp;
        }
    } else if (!looping && frac <= 0.0f) {
        done = 1;
    } else {
        f32 sp = f32(f(o, 0x2a0)) - step * f32(f(e, 0));
        f(o, 0x2a0) = sp;
        const f32 lo = -f32(f(e, 4));
        if (sp < lo) sp = lo;
        done = 0;
        f(o, 0x2a0) = sp;
    }
    const f32 len = f(o, 0x2ac);
    const s32 now = sign_a(target - (frac + (step * f32(f(o, 0x2a0))) / len));
    if (now != sign_a(d)) f(o, 0x2a0) = len * (d / step);
    return done;
}

// @gow2 00076b84  the wind's click sounds: forwards (speed >= 0) the template's +0x5c clicks over the clip with the
// sound named at +0x54, backwards +0x5e with +0x58; one plays (one-shot emitter +0x1a0) when the time `t` and last
// frame's (+0x2a8) fall in different clicks. Arriving (+0x2be 0x180 == 0x80): the stop sound (+0x50 with stops, else
// +0x4c) and +0x2be bit 8
void go_io_wind_clicks2(u8* o, f32 t) {
    u8* tm = p8(w(o, 0x290));
    auto named = [](u8* base, u32 off) -> void* {   // a self-relative name (0: none)
        const u32 at_ = addr_of(base) + off;
        const u32 rel = w(p8(at_), 0);
        return engine::find_named(rel ? ptr<const char>(rel + at_) : nullptr);
    };
    s16 n;
    u32 off;
    if (f32(f(o, 0x2a0)) >= 0.0f) {
        n = s16(u16(h16(tm, 0x5c)));
        off = 0x54;
    } else {
        n = s16(u16(h16(tm, 0x5e)));
        off = 0x58;
    }
    if (n != 0 && u32(w(tm, off)) != 0) {
        const f32 each = f32(f(o, 0x2ac)) / f32(n);
        const s32 a = s32(t / each);
        const s32 b = s32(f32(f(o, 0x2a8)) / each);
        if (b != a)
            if (void* snd = named(tm, off)) engine::c26_obj_play2(p8(w(o, 0x1a0)), addr_of(snd));
    }
    if ((u16(h16(o, 0x2be)) & 0x180) == 0x80) {
        tm = p8(w(o, 0x290));
        if (void* snd = named(tm, (u32(w(tm, 0x3c)) & 0xfff) ? 0x50u : 0x4cu))
            engine::c26_obj_play2(p8(w(o, 0x1a0)), addr_of(snd));
        h16(o, 0x2be) = u16(u16(h16(o, 0x2be)) | 0x100);
    }
}

// @gow2 000770dc  kinds 1 / 2 (GOW1 push_object_wind 0x6b100's place; GOW2 drives it by goals): the animation woken
// and its time t (fraction of the clip +0x2ac); the goal (go_io_wind_goal2). Running back to (or past) the start or
// forwards to (or past) the end of a clip that does not loop stops it; else whether the goal was crossed since last
// frame (+0x2a8; a looping clip's turn counted) and the speed step (go_io_wind_drive2). A goal with no top speed
// (entry +4 < 0) seeks the clip to it. On stopping: a set goal ends (+0x2a4 -1, +0x2c1 bits 2-4 and +0x2be 0x180
// off), else untied +0x2be 0x80 (arrived) and once +0x2c1 bit 4 (+0x2be 0x100 off), the goal dropped unless the
// template keeps stops (+3 bit 3). At the clip's end: kind 2 holds just short of it (0.01) while carried (bit 1 off)
// or when it got there forwards tied (the tied actor's +0x364 0x400); else unless the template holds (+3 bit 1) the
// instance's 0x1000 (if no set goal) and +0x2be 0x100 go off, and +0x2c1 bit 1. Then the velocity (0, speed, 0),
// the clip's speed (to 0.01), the progress event, the clicks, and the time kept.
void go_io_wind2(u8* o, u32 /*prev (unused)*/, s32 kind) {
    u8* anim = p8(w(o, 0x294));
    if (!(h16(anim, 4) & 4)) {
        class_slot(anim, 0x18);
        anim = p8(w(o, 0x294));
    }
    f32 t = engine::anim_player_time2(anim);
    const f32 len = f(o, 0x2ac);
    const f32 frac = t / len;
    const s32 tie = s32(u32(w(o, 0x18c)));
    const s32 tied = tie != -1 ? 1 : 0;
    u32 entry = 0;
    f32 target = -1.0f;
    u32 flag = 0;
    const f32 eps = len * 1e-05f;
    const f32 last = f32(f(o, 0x2a8)) / len;
    if (!(frac == last)) o[0x2c1] = u8(o[0x2c1] & ~0x10u);
    if (go_io_wind_goal2(o, frac, eps, tied, tie, &entry, &target, &flag) == 0) {
        f(o, 0x2a8) = t;
        return;
    }
    const f32 sp = f(o, 0x2a0);
    bool back = false, fwd_end = false;
    if (sp < 0.0f) back = f32(f(o, 0x2a8)) < t || t <= 0.0f;
    else if (sp > 0.0f) fwd_end = !(f32(f(o, 0x2a8)) <= t) || len <= t;
    const u32 looping = engine::anim_player_flags(ptr<engine::Obj>(u32(w(o, 0x294)))) & 1;
    bool at_end = false;
    s32 crossed = 0;
    if ((back || fwd_end) && !looping) {
        at_end = true;
    } else {
        s32 a, b;
        if (back || fwd_end) {   // a looping clip: the goal one turn on when last frame was past it
            const f32 tg = ((last > target) ? 1.0f : 0.0f) + target;
            if (!(f32(f(o, 0x2a0)) <= 0.0f)) {
                a = sign_b(tg - last);
                b = sign_c(tg - (frac + 1.0f));
            } else {
                a = sign_b(tg - (last + 1.0f));
                b = sign_c(tg - frac);
            }
        } else {
            a = sign_a(target - last);
            b = sign_a(target - frac);
        }
        crossed = (a != b) ? 1 : 0;
    }
    bool settle;
    if (f32(f(p8(entry), 4)) >= 0.0f) {
        const s32 stop = at_end ? 1 : go_io_wind_drive2(o, entry, frac, target, eps, tied, flag, crossed, looping);
        settle = stop != 0;
        if (settle) w(o, 0x2a0) = 0u;
    } else {
        if (target >= 0.0f) engine::anim_player_seek2(p8(w(o, 0x294)), (target > 1.0f ? 1.0f : target) * f32(f(o, 0x2ac)));
        o[0x2c1] = u8(o[0x2c1] & ~0x10u);
        w(o, 0x2a0) = 0u;
        settle = true;
    }
    if (settle) {
        const u8 b = o[0x2c1];
        if (b & 4) {
            f(o, 0x2a4) = -1.0f;
            o[0x2c1] = u8(b & ~0x1cu);
            h16(o, 0x2be) = u16(u16(h16(o, 0x2be)) & ~0x180u);
        } else {
            if (!tied) h16(o, 0x2be) = u16(u16(h16(o, 0x2be)) | 0x80);
            if (!(b & 0x10)) {
                o[0x2c1] = u8(b | 0x10);
                h16(o, 0x2be) = u16(u16(h16(o, 0x2be)) & ~0x100u);
            }
            if (!(p8(w(o, 0x290))[3] & 8)) f(o, 0x2a4) = -1.0f;
        }
    }
    if (f32(f(o, 0x2ac)) <= t) {
        bool hold = false;
        if (kind == 2) {
            bool forced = false;
            if (fwd_end && tied) {
                u8* other = p8(w(o, 0x188));
                w(other, 0x364) = u32(w(other, 0x364)) | 0x400u;
                forced = true;
            }
            if (!(o[0x2c1] & 2) || forced) {
                t = f32(f(o, 0x2ac)) - 0.01f;
                hold = true;
            }
        }
        if (!hold) {
            u8 b = o[0x2c1];
            if (!(p8(w(o, 0x290))[3] & 2)) {
                if (!(b & 4)) {
                    u8* in = p8(w(o, 4));
                    w(in, 0xec) = u32(w(in, 0xec)) & ~0x1000u;
                    b = o[0x2c1];
                }
                h16(o, 0x2be) = u16(u16(h16(o, 0x2be)) & ~0x100u);
            }
            o[0x2c1] = u8(b & ~2u);
        }
    }
    f(o, 0xe0) = 0.0f;
    f(o, 0xe4) = f(o, 0x2a0);
    f(o, 0xec) = 0.0f;
    f(o, 0xe8) = 0.0f;
    f(p8(w(o, 0x294)), 0x2c) = f32(s32(f32(f(o, 0x2a0)) * 100.0f)) / 100.0f;
    go_io_progress2(o, t, f(o, 0x2ac), f(o, 0x2a0));
    go_io_wind_clicks2(o, t);
    f(o, 0x2a8) = t;
}

// @gow2 00075fec  slot 2: the frame (GOW1 push_object_frame 0x6a984's shape). +0x2be keeps only 0x140; the watched
// fight grids mark it. On its first frame (+0x2c1 bit 0) it is posed (go_io_restore2) unless always on; running
// (bit 5) it does nothing; in the time bar's mode (0x58da44 bit 0) an animated one (kind 1-4) stands still (speed 0,
// progress posted, kinds 1 / 2 also +0x2a0 0). Else by kind (+0x2bc): 1 / 2 the wind (go_io_wind2), 3 / 4 the wheel,
// 0 / 5 the free body: the ride; carried (+0x16c bit 3) it follows (go_io_ride_pos2, +0x2c1 bit 1), else its
// velocity with the ground material's conveyor drive (its effect record's +0x24 / +0x28 half floats x 16 per step,
// while pushed or pulled); unless still, the ride cleared (+0x26c 0, +0x270 -1), water (template +3 bit 0), the move,
// a hit (0x577500) setting the hurt time (slot 22: 1000) and while it lasts (+0x2c4 > 0) message 0x40f to the
// instance (and 0x577500 cleared); the push and scrape sounds; the eased placement (a still one keeps its position
// row) and the attach joint. Last +0x2c1 bit 0 is cleared.
u32 go_io_frame2(u8* o, u32) {
    const u16 prev = h16(o, 0x2be);
    h16(o, 0x2be) = u16(prev & 0x140);
    const u8* cf = reinterpret_cast<const u8*>(&g_combat_files);
    for (u8 i = 0; i < cf[0]; ++i) actor_grid_mark2(o, u32(*reinterpret_cast<const be<u32>*>(cf + 4 + 4 * i)));
    if (o[0x2c1] & 1) {
        if (o[0x2c0] == 0) go_io_restore2(o);
    } else if (!(o[0x2c1] & 0x20)) {
        if (g_0058da44[3] & 1) {
            const s16 kind = s16(u16(h16(o, 0x2bc)));
            if (u8* anim = p8(w(o, 0x294)); anim && kind != 0 && kind != 5) {
                f(anim, 0x2c) = 0.0f;
                const f32 t = engine::anim_player_time2(p8(w(o, 0x294)));
                go_io_progress2(o, t, f(o, 0x2ac), 0.0f);
                if (u16(u16(h16(o, 0x2bc)) - 1) <= 1) f(o, 0x2a0) = 0.0f;
            }
        } else if (const u16 kind = h16(o, 0x2bc); kind <= 5) {
            const u32 bit = 1u << s16(kind);
            if (bit & 0x21) {
                engine::Vec4 ride;
                creature_ride2(&ride, o, engine::Vec4{0.0f, 0.0f, 0.0f, 0.0f});
                engine::Vec4 to{};
                if (u32(w(o, 0x16c)) & 8) {
                    go_io_ride_pos2(&to, o);
                    o[0x2c1] = u8(o[0x2c1] | 2);
                }
                be<u32> still = 0u;
                f32 dx = 0.0f, dz = 0.0f;
                const u32 st = w(o, 0x168);
                if (((st & 1) || (st & 2)) && u32(w(o, 0x254)) != 0) {
                    const u32 key = w(p8(u32(w(o, 0x254)) + u32(g_0057685c)), 0);
                    if (u8* fx = static_cast<u8*>(engine::find_named_hash2(key, nullptr))) {
                        const f32 hx = half_to_f32(h16(fx, 0x24));
                        const f32 hz = half_to_f32(h16(fx, 0x28));
                        if (!(hx == 0.0f && hz == 0.0f)) {
                            const f32 s = frame_step();
                            dx = s * (hx * 16.0f);
                            dz = s * (hz * 16.0f);
                        }
                    }
                }
                if (!(u32(w(o, 0x16c)) & 8)) {
                    engine::Vec4 v;
                    go_io_velocity2(&v, o, &still, engine::Vec4{dx, 0.0f, dz, 0.0f});
                    to = v;
                }
                if (u32(still) == 0) {
                    w(o, 0x26c) = 0u;
                    w(o, 0x270) = 0xffffffffu;
                    if (p8(w(o, 0x290))[3] & 1) go_io_water2(o, &to);
                    engine::Vec4 moved;
                    go_io_move2(&moved, o, to);
                    to = moved;
                    if (u32(g_00577500) != 0) {   // slot 22 (go_io_set_time2): the hurt time 1000, flag 1
                        auto* vt = ptr<const VFn>(u32(w(o, 0)));
                        reinterpret_cast<void (*)(u8*, f32, const be<f32>*, u32, u32)>(vt[22])(o, 1000.0f, nullptr, 0u, 1u);
                    }
                    if (f32(f(o, 0x2c4)) > 0.0f) {
                        post_40f(p8(w(o, 4)), u32(s64(f32(f(o, 0x2c4)))), 0u);
                        g_00577500 = 0u;
                    }
                }
                go_io_push_sound2(o, prev, engine::Vec4{dx, 0.0f, dz, 0.0f});
                go_io_scrape_step2(o, engine::Vec4{dx, 0.0f, dz, 0.0f});
                const engine::Vec4 from = vec_at(o, 0x80);
                const engine::Mat4 xf = *reinterpret_cast<const engine::Mat4*>(o + 0x50);
                const f32 rate = engine::obj_time_rate2(ptr<engine::ObjHdr>(u32(w(o, 4))), 0);
                actor_place_smooth2(rate, o, from, to, &xf);
                if (u32(still) != 0) set_vec(o, 0x80, from);   // a still body keeps its position row
                foe::phys_actor_follow_joint(reinterpret_cast<engine::PhysActor*>(o));
            } else if (bit & 6) {
                if (w(o, 0x294)) go_io_wind2(o, prev, s16(kind));
            } else if (bit & 0x18) {
                if (w(o, 0x294)) go_io_wheel2(o);
            }
        }
    }
    o[0x2c1] = u8(o[0x2c1] & 0xfe);
    return 0;
}

}  // namespace gowc::game

namespace gowc::engine {

namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }

struct IoMisc2 : Behaviour {
    bep<const ListenerFn> listener_vt;   // 0x04
    bep<u8> target;                      // 0x08 the goIO it drives
    be<u32> _0c;                         // 0x0c
    bep<u8> object;                      // 0x10 the goIO it owns
    HfsmState root;                      // 0x14
    HfsmChildState first;                // 0x18
    HfsmChildState second;               // 0x20
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(IoMisc2, root, 0x14);
GOWC_OFFSET(IoMisc2, second, 0x20);
#pragma clang diagnostic pop
GOWC_SIZE(IoMisc2, 0x28);

struct IoMiscData2 {
    be<u32> hash;   // 0x00 the template's name hash
    be<u32> arg;    // 0x04
};

void delete_owned(u8* o) {
    if (o) reinterpret_cast<void (*)(u8*)>(ptr<const ListenerFn>(u32(w(o, 0)))[1])(o);
}
}  // namespace

void io_misc_listener_destruct2(u8* l);
void io_misc_listener_delete2(u8* l);
HfsmState* io_misc_first_handle2(HfsmState* self, Hfsm* h, HfsmMsg* msg);
HfsmState* io_misc_second_handle2(HfsmState* self, Hfsm* h, HfsmMsg* msg);

namespace {
HfsmState* io_misc_root_handle2(HfsmState*, Hfsm*, HfsmMsg*) { return nullptr; }   // 0x3b2984
s32 io_misc_listener_slot_5(void*) { return 0; }                                    // 0x3b2920
#define LF(f) reinterpret_cast<ListenerFn>(f)
const ListenerFn k_io_misc_listener_vt2[6] = {
    LF(io_misc_listener_destruct2), LF(io_misc_listener_delete2), LF(listener_slot_2), LF(listener_slot_4),
    LF(listener_slot_4), LF(io_misc_listener_slot_5)};   // 0x512900
#undef LF
using HandleFn = HfsmState* (*)(HfsmState*, Hfsm*, HfsmMsg*);
const HfsmStateVt k_io_misc_root_vt2 = {io_misc_root_handle2, foe::enemy1_exit_none};                         // 0x512920
const HfsmStateVt k_io_misc_first_vt2 = {io_misc_first_handle2, foe::enemy1_child_exit};    // 0x512930
const HfsmStateVt k_io_misc_second_vt2 = {io_misc_second_handle2, foe::enemy1_child_exit};   // 0x512940
}  // namespace

// @gow2 003b2a44  (GOW1 io_csm_listener_destruct 0x3671ac's code) the goIO it drives (+4) deleted
void io_misc_listener_destruct2(u8* l) {
    u8* c = p8(w(l, 4));
    w(l, 0) = addr_of(k_io_misc_listener_vt2);
    delete_owned(c);
    w(l, 0) = addr_of(k_listener_base_vt);
}
// @gow2 003b2ab0  ... and freed
void io_misc_listener_delete2(u8* l) {
    io_misc_listener_destruct2(l);
    mem::free_checked(l);
}

void io_misc_destruct2(Behaviour* bb);
void io_misc_destroy2(Behaviour* bb);
HfsmState* io_misc_enter2(Behaviour* bb, Hfsm* h, HfsmMsg*);

namespace {
const BehaviourVt k_io_misc_vt2 = {io_misc_destruct2, io_misc_destroy2, io_misc_enter2};   // 0x5128c8
}  // namespace

// @gow2 003b3118  (GOW1 io_csm_destruct 0x367824's code) the goIO it drives deleted, back to the base tables
void io_misc_destruct2(Behaviour* bb) {
    auto* b = static_cast<IoMisc2*>(bb);
    b->vt = &k_io_misc_vt2;
    b->listener_vt = k_io_misc_listener_vt2;
    delete_owned(b->target.get());
    b->listener_vt = k_listener_base_vt;
    b->vt = &k_behaviour_base_vt2;
}

// @gow2 000faa38  back to the "hfsmIO_Misc" pool of its heap
void io_misc_free2(Behaviour* b) {
    if (mem::Pool* pool = dyna_pool_find(g_0058ccd8 + 4, mem::heap_of(addr_of(b)))) mem::pool_free(pool, b);
}

// @gow2 003b3080  ... and freed
void io_misc_destroy2(Behaviour* bb) {
    io_misc_destruct2(bb);
    io_misc_free2(bb);
}

namespace {
IoMisc2* io_misc_of(Hfsm* h) { return ptr<IoMisc2>(u32(w(h, 0x2c))); }
HfsmState* current_state(Hfsm* h) { return ptr<HfsmState>(u32(w(h, 0x30))); }

// the template by the data's name hash ("IO_Default" when none), the goIO made (first time) or restarted, tied to the
// listener
void io_misc_start2(IoMisc2* b, Hfsm* h) {
    auto* data = reinterpret_cast<IoMiscData2*>(push_pull_data(h));
    const u32 arg = data->arg;
    auto* t = static_cast<u8*>(find_named_hash2(data->hash, nullptr));
    if (!t) t = static_cast<u8*>(find_named2("IO_Default", nullptr));
    if (u8* c = b->object.get()) {
        game::go_io_init2(c, t, arg);
    } else {
        ObjClass* wc = obj_class_by_index(0x16);
        auto* n = static_cast<u8*>(game::go_io_alloc2(p8(wc->vt->slot_48(wc))));
        game::go_io_construct2(n, &h->obj, t, arg);
        b->object = n;
    }
    u8* c = b->object.get();
    b->target = c;
    if (c) w(c, 0x1b0) = addr_of(&b->listener_vt);
    if (std::getenv("GOWC_HFSMLOG")) {   // (PC test aid) which instance, template kind and arg
        const u32 in = u32(w(h, 0x1c)), d = in ? u32(w(p8(in), 0x1c)) : 0u;
        std::fprintf(stderr, "io_misc inst %08x [%s] hash %08x arg %u template %08x kind %d goIO %08x\n", in, d ? ptr<const char>(d + 8) : "-",
                     u32(data->hash), arg, addr_of(t), t ? s32(t[1]) : -1, addr_of(c));
    }
}
}  // namespace

// @gow2 000faaec  the goIO started (io_misc_start2); the first state
HfsmState* io_misc_enter2(Behaviour* bb, Hfsm* h, HfsmMsg*) {
    auto* b = static_cast<IoMisc2*>(bb);
    io_misc_start2(b, h);
    return &b->first;
}

// @gow2 003b2b34  IO_Misc's second state (used up): 0x7c restarts the goIO (io_misc_start2) and goes back to the
// first state (the parent's next one); the rest to the parent. Checked against the asm.
HfsmState* io_misc_second_handle2(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    HfsmState* parent = static_cast<HfsmChildState*>(self)->parent.get();
    if (u16(msg->type) != 0x7c) return parent->vt->handle(parent, h, msg);
    HfsmState* cur = current_state(h);
    cur->vt->exit(cur, self, h, msg);
    io_misc_start2(io_misc_of(h), h);
    return reinterpret_cast<HfsmState*>(reinterpret_cast<u8*>(parent) + 4);
}

// @gow2 003b2d28  (the IO_CSM closed state's shape) IO_Misc's first state: 100 runs the goIO's frame (listener target
// slot 2, arg 1), 0x3f7 sets it (go_io_set2, the message's value / 100), 0x3f9 runs it, 0x3fa stops it, 0x7a poses
// it, 0x40c / 0x3f1 (used) go to the second state, 0x7c restarts it; the rest to the parent
HfsmState* io_misc_first_handle2(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    IoMisc2* b = io_misc_of(h);
    HfsmState* parent = static_cast<HfsmChildState*>(self)->parent.get();
    switch (u16(msg->type)) {
    case 100: {
        u8* c = b->target.get();
        reinterpret_cast<u32 (*)(u8*, u32)>(ptr<const ListenerFn>(u32(w(c, 0)))[2])(c, 1);
        return nullptr;
    }
    case 0x3f7: game::go_io_set2(b->object.get(), f32(u32(msg->a)) / 100.0f); return nullptr;
    case 0x3f9: game::go_io_run2(b->object.get()); return nullptr;
    case 0x3fa: game::go_io_halt2(b->object.get()); return nullptr;
    case 0x7a: game::go_io_pose2(b->object.get()); return nullptr;
    case 0x40c:
    case 0x3f1: {
        HfsmState* cur = current_state(h);
        cur->vt->exit(cur, self, h, msg);
        game::hfsm_used_up2(h);
        return &b->second;
    }
    case 0x7c: {
        HfsmState* cur = current_state(h);
        cur->vt->exit(cur, self, h, msg);
        io_misc_start2(b, h);
        return &b->first;
    }
    default: return parent->vt->handle(parent, h, msg);
    }
}

// @gow2 000faa9c  an IO_Misc from the "hfsmIO_Misc" pool of the level's heap
IoMisc2* io_misc_alloc2(u8* level) {
    mem::Pool* pool = dyna_pool_find(g_0058ccd8 + 4, ptr<mem::Heap>(u32(w(level, 0x9c))));
    return pool ? static_cast<IoMisc2*>(mem::pool_alloc(pool)) : nullptr;
}

// @gow2 000fac50  IO_Misc's behaviour-type create slot
void* io_misc_create2(behavior::BehaviorType*) {
    ObjClass* wc = obj_class_by_index(0x16);
    IoMisc2* o = io_misc_alloc2(p8(wc->vt->slot_48(wc)));
    o->vt = &k_io_misc_vt2;
    o->listener_vt = k_listener_base_vt;   // the base constructor's table, replaced right away
    o->_0c = 0;
    o->target = nullptr;
    o->listener_vt = k_io_misc_listener_vt2;
    o->object = nullptr;
    o->root.vt = &k_io_misc_root_vt2;
    o->first.parent = &o->root;
    o->first.vt = &k_io_misc_first_vt2;
    o->second.parent = &o->root;
    o->second.vt = &k_io_misc_second_vt2;
    return o;
}

}  // namespace gowc::engine
