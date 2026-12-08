// SuperMedo God of War Collection PC - decompiled GOW2: the "goPassive" actor (0x2f0 bytes, table 0x511b00; alloc
// 0x7bab4, construct 0x7bb00, init 0x7fc7c, reset 0x807ac) that a kind 7 reactive object ("goPassiveAI", table
// 0x511ba0, reactive2.cpp) drives, its "tStandardEffectSystem" brain (alloc 0xde344, construct 0xdddb0, table
// 0x511fe0) and the kind 7 object's own slots (bind 0x8123c, slots 8 / 11..14 / 16..18). All GOW2-new.
//
// goPassive fields past the physics actor: +0x1c0 the hit volume set, +0x290 a vector (0 on reset), +0x2a0 the hurt
// vector, +0x2b0 the hurt taken (slot 22), +0x2b4 its effect value, +0x2b8 the template's data block, +0x2bc the
// animation controller, +0x2c4 the brain, +0x2c8 the grab handles, +0x2cc / +0x2d0 the current / full value (the
// block's +0x50; 30 at init), +0x2d4 an object it took over (released with message 0x40c), +0x2d8..+0x2e0 0,
// +0x2e4 0.5, +0x2e8 flags (the reset's `how`; 1 / 2 from the block's +0xe bits 8 / 1, 4 held), +0x2ec the joint the
// block's +8 block names (+0x14), +0x2ee a byte (0xff; the kind 7 object's slot 8 sets it).
// The block (+0x2b8): +0xe flags (0x80 no take-over, 0x100 keep the shadow, 0x4000 the object animates itself, 0x8000
// held), +0x24 / +0x28 the width / height and +0x30 / +0x34 the point height / its top (in 16ths), +0x3c a fall speed,
// +0x50 the full value, +0x60 the pivot joint's name, +0x64 / +0x68 the turn limits (degrees; the second halved),
// +0x6c the grab handle block.
#include <cmath>

#include "gow1/engine/object.h"
#include "gow1/engine/instance.h"
#include "gow1/engine/model.h"
#include "gow1/engine/name_hash.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/game/actor.h"
#include "gow1/game/player.h"
#include "gow1/foe/actor_util.h"
#include "gow1/mem/heap.h"
#include "gow1/render/video.h"
#include "gow2/engine/dyna_desc.h"
#include "gow2/game/effect_handle2.h"
#include "gow1/engine/level_set.h"
#include "sdk/cxxrt.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "gow2/game/creature_slots2.h"
#include "engine/game/watched_xform.h"
#include "gow1/engine/model_obj.h"
#include "gow2/engine/coll2.h"

namespace gowc::game { void actor_push2(gowc::u8* a, gowc::engine::Vec4 v, gowc::u32 hard); }   // 0x63d00 (creature2.cpp)
namespace gowc::game { gowc::s32 actor_hurt2(gowc::u8* c, gowc::f32 dmg); }   // 0x66bbc (creature2.cpp)
namespace gowc::game { engine::Vec4* phys_actor_up2(engine::Vec4* out, u8* a); }   // 0x687bc (creature2.cpp)
namespace gowc::game { void move_events2(gowc::u8* m); }   // 0xea0ec (move_events2.cpp)
namespace gowc::game { gowc::u32 reactive_obj_target2(gowc::u8* o); }   // 0x98c74 (reactive2.cpp)
namespace gowc::game { void actor_grid_mark2(gowc::u8* a, gowc::u32 wx); void actor_minigame_tick2(gowc::u8* a); }   // 0x63e38 / 0x66e34 (creature_update2.cpp)

namespace gowc::render { void mat4_mul(gowc::engine::Mat4* out, const gowc::engine::Mat4* a, const gowc::engine::Mat4* b); }   // 0x2b7cc0
namespace gowc::engine { void* find_named(const char* name); }   // 0x2b27b4 (gow1/engine/class_loader.cpp)
namespace gowc::rope { struct Creature; u32 creature_slot14(Creature*); }   // 0x3581e0: return 0 (src/engine/game/slot_ret0.cpp)
#define RET0 reinterpret_cast<void (*)()>(gowc::rope::creature_slot14)

extern "C" {
extern gowc::u8 g_00577590[];   // the "goPassive" dyna descriptor (unit_inits.cpp)
extern gowc::u8 g_0058ba64[];   // the "tStandardEffectSystem" dyna descriptor
extern gowc::u8 g_006ba030[];   // the "fxBoneData" dyna descriptor
extern gowc::bep<void> g_00577518;   // the object handle table
extern gowc::be<gowc::u32> g_00576838;   // the surface flag table's offset (added to +0x254)
extern gowc::be<gowc::f32> g_0056baf0;   // the frame step (60ths)
extern gowc::be<gowc::f32> g_0056bafc[];   // the time-scale groups' rates
// not decompiled yet (GOW2)

extern gowc::be<gowc::f32> g_005434a4;   // gravity (50)
extern gowc::be<gowc::f32> g_005434a8;   // the water drag (7)
extern gowc::be<gowc::f32> g_005434b0;   // the flattest floor that stops a body
extern gowc::be<gowc::u32> g_006b9ce8;   // the default (collision) level
extern gowc::be<gowc::u32> g_0057683c;   // offset of the flag word in a collision material record
extern const gowc::u8 g_004b9a3c[0x50];   // the goPassive's stance state table (10 states of 8 bytes; rodata)
extern gowc::be<gowc::u32> g_00577500;   // a hit flag (creature_update2.cpp)
extern gowc::u8 g_0056bc90[];             // the player vars (+0x28 the far distance)
}
namespace gowc::game {
gowc::f32 hv_take_hit2(gowc::f32 dmg, gowc::u8* hv, gowc::u32 r4, gowc::u32 attacker, gowc::s32 move, gowc::s32 cls,
                       gowc::u32 want, gowc::engine::Vec4 push, gowc::u32 team, gowc::u32 flags);   // 0xeeeac (combat_contact2.cpp)
}
namespace gowc::game { gowc::u32 phys_actor_sound2(gowc::u8* a, gowc::u32 hash); }   // 0x683b4 (creature_fx2.cpp)

namespace gowc::game { void phys_actor_place2(gowc::u8* a, const gowc::engine::Mat4* m); }   // 0x67dcc (creature2.cpp)
namespace gowc::mem { Heap* heap_of(u32 addr); }   // 0x2624fc

namespace gowc::libm { f32 powf(f32 x, f32 y); }   // 0x2ecc7c (src/gow1/libm/libm.cpp)
namespace gowc::foe { engine::Vec4* vel_drag(f32 drag, f32 step, engine::Vec4* out, engine::Vec4 v); }   // 0x6372c
namespace gowc::engine {
void message_post2(ObjClass* sys, void* instance, const void* msg);   // 0x2347b4 (post_office.cpp)
f32 obj_time_rate2(ObjHdr* o, s32 group);                            // 0x24be88 (class3_track2.cpp)
void instance_detach2(Instance* in, Instance* child, u32 keep);      // 0x24d574
Instance* instance_from_name2(const char* name);                     // 0x24ee58 (instance2.cpp)
extern be<u64> g_xform_stamp;                                        // 0x56b8b0
}  // namespace gowc::engine

namespace gowc::game {
struct PlayerEffects2;
struct BoneWeights2;
void player_effects_base_construct2(PlayerEffects2* e);   // 0xddcc4 (player2.cpp)
void player_effects_clear2(PlayerEffects2* e);            // 0xddcac (player2.cpp)
void hero_ripples_construct2(HeroRipples* r, u8* creature);   // 0xe0d14 (player2.cpp)
void model_bone_weights2(engine::Model* m, BoneWeights2* out);   // 0xc6ab4 (player2.cpp)
void phys_actor_construct2(u8* a, engine::Obj* owner, void* tmpl);   // 0x67acc (creature2.cpp)
void phys_actor_reset2(u8* a);                                       // 0x67e64
void actor_parts_init2(u8* a);                                       // 0x65b30
void actor_stop2(u8* a);                                             // 0x636ec
void actor_wake_tree2(u8* a);                                        // 0x65eac
void actor_sleep_tree2(u8* a);                                       // 0x65c4c
void actor_tree_activate_20_2(u8* a);                                // 0x666a8
void actor_tree_deactivate_20_2(u8* a);                              // 0x66310
void actor_tint_tree2(u8* a, engine::Vec4 tint);                     // 0x64340
void actor_tree_activate_10_2(u8* a);                                // 0x664dc
void actor_hit_volume_mark2(u8* a);                                  // 0x636bc
u8* level_record_of2(u8* level, void* data);                         // 0x2bb48c
void* hit_volumes_alloc2(u8* level);                                 // 0xe448c
void hit_volumes_construct2(u8* v, u8* creature);                    // 0xe5894
void hit_volumes_reset2(u8* hv);                                     // 0xe5704
void hit_volumes_clear2(u8* hv);                                     // 0xe56a0
void* anim_ctl_alloc2(u8* level);                                    // 0xceb34
void anim_ctl_construct2(u8* ac, u8* owner, u16 kind, u32 group, void* extra, u8* block);   // 0xcf6d8
void anim_ctl_reset2(u8* ac);                                        // 0xcf5a4
void model_obj_material_bind2(u8* mo, u32 a, s32 b);                 // 0x282f34
void model_obj_material_drop2(u8* mo);                               // 0x282e9c
s32 model_find_joint2(engine::Model* m, u32 hash);                   // 0x256c6c
void phys_actor_set_turn2(f32 a, f32 b, u8* c, s16 joint);           // 0x677b4
u32 creature_ground_probe2(u8* c, engine::Vec4* p, engine::Vec4 from, u32 mask, be<f32>* dot);   // 0x6c174
void* grab_handles_alloc2(u8* level);                                // 0xe2960 (chest2.cpp)
void grab_handles_find2(u8* h, engine::Model* model);                // 0xe27d4
void grab_handles_set2(u8* h, u8* block);                            // 0xe2760
extern void (*const k_grab_handles_vt2[2])();                        // 0x5119a0
}  // namespace gowc::game

namespace gowc::game {

namespace {
using VFn = void (*)();
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
be<f32>& f(void* base, u32 off) { return at<be<f32>>(base, off); }
be<u16>& h16(void* base, u32 off) { return at<be<u16>>(base, off); }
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
u8* world_default_level() {
    u8* wo = reinterpret_cast<u8*>(engine::obj_class_by_index(0x16));
    const u32 bank = w(wo, 0x44);
    u8* items = p8(w(p8(w(wo, 0x24) + bank * 0xc), 0));
    const u32 item = w(items, 4 * u32(w(wo, 0xd4)));
    return item ? p8(item - 4) : nullptr;
}
void* pool_alloc_for(u8* desc, u8* level) {
    mem::Pool* pool = engine::dyna_pool_find(desc, ptr<mem::Heap>(u32(w(level, 0x9c))));
    return pool ? mem::pool_alloc(pool) : nullptr;
}
u8* block_of(u8* o) { return p8(w(o, 0x2b8)); }
u16 block_flags(u8* o) { return h16(block_of(o), 0xe); }
u8* motion_of(u8* o) { return p8(w(o, 0x2bc)); }   // the animation controller: +0xd2 the motion, +0xd8 its time

// the motion state (+0x168 low half) and the controller's motion
void set_state(u8* o, u32 state) { w(o, 0x168) = (u32(w(o, 0x168)) & 0xffff0000u) | state; }
void set_motion(u8* o, u16 motion) {
    u8* ac = motion_of(o);
    h16(ac, 0xd2) = motion;
    w(ac, 0xd8) = 0u;
}

constexpr f32 kFar = 1.0e13f;   // 0x53a54c (0x551184e7)

// (0x7e00c / 0x7e168) the hit volumes' objects stamped with this frame (0xea0ec for each one not yet, unless the
// set's creature has +0x168 bit 0x2000); then 0x08000000 from the body's +0x44 +0x5c or any of the objects' +0x2b0
u32 hit_volumes_frame_flag(u8* hv, u32 mask = 0x08000000u) {
    const u32 head = addr_of(hv + 0xa8);
    if (!(u32(w(p8(w(hv, 0x30)), 0x168)) & 0x2000)) {
        for (u32 n = w(hv, 0xa8); n != head; n = w(p8(n), 0)) {
            u8* v = p8(w(p8(n), 8));
            const u32 now = u32(gowc::render::g_video.frame);   // (0x822664)
            if (u32(w(v, 0x50)) != now) {
                w(v, 0x50) = now;
                game::move_events2(static_cast<u8*>(static_cast<void*>(v)));
            }
        }
    }
    u32 flag = u32(w(p8(w(hv, 0x44)), 0x5c)) & mask;
    for (u32 n = w(hv, 0xa8); n != head; n = w(p8(n), 0)) flag |= u32(w(p8(w(p8(n), 8)), 0x2b0)) & mask;
    return flag;
}
}  // namespace

void passive_reset2(u8* o, u32 how);
s32 passive_frame2(u8* o, u32 mode);
void passive_health2(u8* o);   // 0x7cd68 (creature_health2.cpp)
void passive_take_hit2(f32 rate, u8* o);   // 0x7c144 (creature_health2.cpp)
void passive_move_step2(f32 rate, u8* o);   // 0x3a1330 below
void passive_frame_done2(u8* o);   // 0x7d168 (creature_move2.cpp)
void passive_health2(u8* o);       // 0x7cd68 (creature_health2.cpp)
void actor_untie2(u8* a);          // 0x6226c (creature2.cpp)
void passive_frame_held2(u8* o);   // 0x7d514 (below)
engine::Vec4* creature_ride2(engine::Vec4* out, u8* c, engine::Vec4 v);   // 0x6eeb0 (creature_drive2.cpp)
void actor_place_smooth2(f32 rate, u8* c, engine::Vec4 from, engine::Vec4 p, const engine::Mat4* X);   // 0x64b94 (creature_drive2.cpp)
void passive_ride_frame2(u8* o);   // 0x7d2e8 (below)
void passive_driven_move2(f32 rate, u8* o, engine::Vec4 v, engine::Vec4 g);   // 0x7dbdc (below)
void passive_free_move2(f32 rate, u8* o, engine::Vec4 v, engine::Vec4 g);   // 0x7f2fc (below)
u8* creature_state_entry2(u8* c, const u8* buf, s32 state);   // 0x9bd8c = 0x7bf34 (creature2.cpp)
u8* passive_state_record2(u8* o, const u8* list, s32 state);   // 0x7b424 below
engine::Vec4* creature_ground_push2(engine::Vec4* out, u8* c);   // 0x67efc (creature_move2.cpp)
f32 stance_frame2(u8* s, f32 seek, f32 b, f32 c, f32 d, f32 e, f32 ff, f32 g, f32 h, s32 on);   // 0xcedd0 (stance2.cpp)
void passive_airborne2(u8* o);
u32 passive_anim_ctl2(u8* o);
u32 passive_brain2(u8* o);
u32 passive_grab_handles2(u8* o);
void passive_sleep2(u8* o);
void passive_wake2(u8* o);
u32 passive_can_take2(u8* o);
void passive_hurt_note2(u8* o, f32 amount, const be<f32>* v, u32 fx, u32 full);
f32 passive_block_1c2(u8* o);
f32 passive_block_28_2(u8* o);
f32 passive_block_24_2(u8* o);
f32 passive_value_over2(u8* o, f32 d);
f32 passive_value_ratio2(u8* o);
u32 passive_spent2(u8* o);
u8* passive_block_data2(u8* o);
u8* passive_block2(u8* o);
engine::Vec4* phys_actor_aim_point2(engine::Vec4* out, u8* a, u32 head);   // 0x6424c (creature2.cpp)

// @gow2 0007bdb8  (vtable slot 32) a passive's aim point: the world place of its aim joint (+0x2ec, s16; the model's
// cached matrix when current), else the physics actor's (0x6424c)
engine::Vec4* passive_aim_point2(engine::Vec4* out, u8* o, u32 head) {
    const s16 j = s16(u16(*reinterpret_cast<be<u16>*>(o + 0x2ec)));
    if (j == -1) {
        engine::Vec4 v;
        phys_actor_aim_point2(&v, o, head);
        *out = v;
        return out;
    }
    auto* model = ptr<engine::Model>(u32(*reinterpret_cast<be<u32>*>(p8(u32(*reinterpret_cast<be<u32>*>(o + 4))) + 0xfc)));
    engine::Mat4 m;
    if (u64(model->stamp) == u64(engine::g_xform_stamp))
        std::memcpy(&m, ptr<void>(u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(model) + 0x54)) + u32(s32(j)) * 0x40), 0x40);
    else
        engine::model_joint_world(&m, model, s32(j));
    *out = engine::Vec4{f32(m.m[12]), f32(m.m[13]), f32(m.m[14]), f32(m.m[15])};
    return out;
}

void aura_level_gone2(u8* a, u32 level);   // 0xd0ac0 (creature2.cpp)

// @gow2 0007bc3c  slot 9 (creature_level_gone2's first part): the ground / wall / push targets (+0x260 / +0x264 /
// +0x268) that are `level` forgotten, then the aura (slot 14, none for a passive) forgets the level's effects
void passive_level_gone2(u8* o, u32 level) {
    auto F = [o](u32 off) -> be<f32>& { return *reinterpret_cast<be<f32>*>(o + off); };
    auto W = [o](u32 off) -> be<u32>& { return *reinterpret_cast<be<u32>*>(o + off); };
    if (u32(W(0x260)) == level) {
        for (u32 i = 0; i < 4; i++) F(0x230 + 4 * i) = 0.0f;
        W(0x254) = 0u;
        W(0x260) = 0u;
        W(0x270) = 0u;
        W(0x26c) = 0u;
    }
    if (u32(W(0x264)) == level) {
        for (u32 i = 0; i < 4; i++) F(0x240 + 4 * i) = 0.0f;
        W(0x264) = 0u;
        W(0x258) = 0u;
    }
    if (u32(W(0x268)) == level) {
        F(0x250) = *reinterpret_cast<const be<f32>*>(g_0056bc90 + 0x28);
        W(0x268) = 0u;
        W(0x25c) = 0u;
    }
    if (const u32 aura = engine::vcall<u32>(o, 14)) aura_level_gone2(ptr<u8>(aura), level);
}

void passive_destruct2(u8* o);   // 0x7cb18
void passive_delete2(u8* o);     // 0x7b988
void hit_volumes_destruct2(u8* hv);   // 0xe5a24 (creature2.cpp)
void hit_volumes_free2(u8* hv);       // 0xe42c8 (creature2.cpp)
void actor_destruct2(u8* a);          // 0x67208 (creature2.cpp: the actor's destructor body)
void actor_tree_deactivate_10_2(u8* a);   // 0x66144 (creature2.cpp)

// @gow2 0007c48c  (slot 29; GOW1 creature_spawn_object 0x84c04) the object the passive carries:
// none when the template (+8, self-relative) has flag 0x80 (+0xe); else made once (the block's +0x58 name, self-
// relative; empty or missing: none) and kept at +0x2d4. It gets message 0x415 naming the first entry of the
// instance's +0xf4 list and the instance's (world, current) matrix lifted 1 up as its local one; the passive's tree
// is put to sleep and its class 0x10 / 0x20 objects off.
u8* passive_spawn_object2(u8* a) {
    u8* t = p8(w(a, 8));
    t = (w(t, 0) ? t + u32(w(t, 0)) : nullptr);
    if (u32(h16(t, 0xe)) & 0x80) return nullptr;
    if (u8* o = p8(w(a, 0x2d4))) return o;
    const u8* name = rel(block_of(a) + 0x58);
    if (!name || !name[0]) return nullptr;   // (a missing name reads address 0 on the PS3: taken as empty)
    u8* o = reinterpret_cast<u8*>(engine::instance_from_name2(reinterpret_cast<const char*>(name)));
    if (!o) return nullptr;
    u8* in = p8(w(a, 4));
    be<u32> msg[5] = {};
    *reinterpret_cast<be<u16>*>(msg) = 0x415u;
    if (const u32 head = w(in, 0xf4)) {
        const u32 first = w(p8(head), 0);
        if (first != head) msg[1] = w(p8(first), 8);
    }
    u8* src = in + 0x20;
    if (s16(u16(h16(in, 0x60))) != -1) {
        if (u64(at<be<u64>>(in, 0x68)) != u64(engine::g_xform_stamp))
            engine::node_update_world(reinterpret_cast<engine::WorldNode*>(in), engine::g_xform_stamp);
        src = in + 0x70;
    }
    f32 m[16];
    for (u32 i = 0; i < 16; ++i) m[i] = f(src, i * 4);
    engine::message_post2(engine::obj_class_by_index(19), o, msg);
    m[15] = m[15] + 0.0f;
    m[13] = m[13] + 1.0f;
    m[12] = m[12] + 0.0f;
    m[14] = m[14] + 0.0f;
    for (u32 i = 0; i < 16; ++i) f(o, 0x20 + i * 4) = m[i];
    const u64 st = u64(engine::g_xform_stamp) + 1;
    engine::g_xform_stamp = st;
    at<be<u64>>(o, 0x68) = s16(u16(h16(o, 0x60))) == -1 ? st : 0;
    actor_sleep_tree2(a);
    actor_tree_deactivate_10_2(a);
    actor_tree_deactivate_20_2(a);
    w(a, 0x2d4) = addr_of(o);
    return o;
}

namespace {
#define R(fn) reinterpret_cast<VFn>(fn)
const VFn k_passive_vt2[] = {
    R(passive_destruct2), R(passive_delete2), R(passive_frame2), R(passive_reset2), reinterpret_cast<VFn>(gowc::game::phys_actor_up2), reinterpret_cast<VFn>(gowc::game::phys_actor_place2), R(actor_stop2),
    reinterpret_cast<VFn>(phys_actor_ret0_7_2), reinterpret_cast<VFn>(phys_actor_none_a2), R(passive_level_gone2), reinterpret_cast<VFn>(gowc::game::actor_hurt2), reinterpret_cast<VFn>(gowc::game::actor_push2), RET0, R(passive_anim_ctl2),
    RET0, R(passive_grab_handles2), R(passive_brain2), R(passive_sleep2), R(passive_wake2), reinterpret_cast<VFn>(phys_actor_none_b2),
    R(passive_can_take2), reinterpret_cast<VFn>(phys_actor_can_act2), R(passive_hurt_note2), R(passive_block_1c2), R(passive_block_28_2),
    R(passive_block_24_2), R(passive_value_over2), R(passive_value_ratio2), R(passive_spent2), R(passive_spawn_object2),
    R(passive_block_data2), reinterpret_cast<VFn>(phys_actor_ret0_d2), R(passive_aim_point2), R(passive_block2), R(passive_state_record2), R(creature_state_entry2), reinterpret_cast<VFn>(phys_actor_ret0_h2),
    reinterpret_cast<VFn>(gowc::game::phys_actor_sound2)};   // 0x511b00
static_assert(sizeof k_passive_vt2 == 38 * sizeof(VFn));
#undef R
}  // namespace

// ---- the small slots

// @gow2 003a1224  slot 13: the animation controller
u32 passive_anim_ctl2(u8* o) { return w(o, 0x2bc); }
// @gow2 003a1234  slot 15: the grab handles
u32 passive_grab_handles2(u8* o) { return w(o, 0x2c8); }
// @gow2 003a123c  slot 16: the brain
u32 passive_brain2(u8* o) { return w(o, 0x2c4); }
// @gow2 0007b7f8  slot 17: asleep (+0x16c 0x20000), the instance tree put to sleep
void passive_sleep2(u8* o) {
    w(o, 0x16c) = u32(w(o, 0x16c)) | 0x20000u;
    actor_sleep_tree2(o);
}
// @gow2 0007b7bc  slot 18: awake again, the instance tree woken
void passive_wake2(u8* o) {
    w(o, 0x16c) = u32(w(o, 0x16c)) & ~0x20000u;
    actor_wake_tree2(o);
}
// @gow2 003a1324 @gow2 003a1318 @gow2 003a130c  slots 23 / 24 / 25: the block's +0x1c / +0x28 / +0x24
f32 passive_block_1c2(u8* o) { return f(block_of(o), 0x1c); }
f32 passive_block_28_2(u8* o) { return f(block_of(o), 0x28); }
f32 passive_block_24_2(u8* o) { return f(block_of(o), 0x24); }
// @gow2 003a12f8  slot 26: the current value over `d`
f32 passive_value_over2(u8* o, f32 d) { return f32(f(o, 0x2cc)) / d; }
// @gow2 003a12e8  slot 27: the current value over the full one
f32 passive_value_ratio2(u8* o) { return f32(f(o, 0x2cc)) / f32(f(o, 0x2d0)); }
// @gow2 003a129c  slot 28: 1 when the value is used up and the template's block (+8) has no flag 0x80
u32 passive_spent2(u8* o) {
    if (f32(f(o, 0x2cc)) != 0.0f) return 0;
    return (h16(rel(p8(w(o, 8))), 0xe) & 0x80) ? 0u : 1u;
}
// @gow2 003a1244  slot 20: slot 28 is 0
u32 passive_can_take2(u8* o) { return vcall<u32>(o, 28) == 0 ? 1u : 0u; }
// @gow2 003a11f8  slot 30: the block's own data (its first self-relative word)
u8* passive_block_data2(u8* o) { return rel(block_of(o)); }
// @gow2 003a1304  slot 33: the block
u8* passive_block2(u8* o) { return block_of(o); }
// @gow2 0007b41c  the byte +0x2ee
void passive_set_2ee2(u8* o, u8 v) { o[0x2ee] = v; }

// @gow2 0007bba0  slot 22: the hurt taken (+0x2b0): with `full` all of it (+0x174), else the amount between 0 and
// +0x174; the vector (+0x2a0) and the effect value (+0x2b4)
void passive_hurt_note2(u8* o, f32 amount, const be<f32>* v, u32 fx, u32 full) {
    if (full) {
        f(o, 0x2b0) = f(o, 0x174);
    } else {
        if (amount <= 0.0f) amount = 0.0f;
        const f32 most = f(o, 0x174);
        f(o, 0x2b0) = (amount >= most) ? most : amount;
    }
    for (u32 i = 0; i < 4; i++) f(o, 0x2a0 + 4 * i) = v[i];
    w(o, 0x2b4) = fx;
}

// ---- the brain ("tStandardEffectSystem", 0x28 bytes: the player's effect system base with its +0x1c cleared)

u32 std_effects_bind2(u8* e, u8* creature, u32 ripples);
void std_effects_reset2(u8* e, u8* creature);
u32 std_effects_frame2(u8* e, u8* creature);
void hero_ripples_frame2(PlayerEffects2* e, u8* c);   // 0xe052c (player2.cpp)
void hero_ledge_land2(u8* effects, u8* c);            // 0xdf224 (creature_fx2.cpp)

// @gow2 000e07d0  (slot 4) the creature's state words noted: the ripples run (+4 set), the ledge landing when
// +0x368 bit 0x4000 comes on while +0x168 has 0x4c; then +0x168 kept at +8, +0x364 at +0xc, +0x368 at +0x10
void std_effects_note2(u8* e, u8* c) {
    const u32 st = w(c, 0x168), f368 = w(c, 0x368), f364 = w(c, 0x364);
    if (u32(w(e, 4)) != 0) hero_ripples_frame2(reinterpret_cast<PlayerEffects2*>(e), c);
    if ((f368 & 0x4000) && !(u32(w(e, 0x10)) & 0x4000) && (st & 0x4c)) hero_ledge_land2(e, c);
    w(e, 0x10) = f368;
    w(e, 8) = st;
    w(e, 0xc) = f364;
}

// @gow2 000de3e8  (slot 7) the creature's slot 33 record: its +0x44 / +0x48 kept at +0x20 / +0x24, +0x18 bit
// 0x40000000 set, +0x14 cleared
void std_effects_take2(u8* e, u8* c) {
    const u8* r = ptr<u8>(engine::vcall<u32>(c, 33));
    f(e, 0x20) = *reinterpret_cast<const be<f32>*>(r + 0x44);
    w(e, 0x18) = u32(w(e, 0x18)) | 0x40000000u;
    f(e, 0x24) = *reinterpret_cast<const be<f32>*>(r + 0x48);
    w(e, 0x14) = 0u;
}
u32 std_effects_dead_frame2(u8* e, u8* c);
void actor_set_alpha2(f32 alpha, u8* a);   // 0x65964 (creature2.cpp)

namespace {
void std_effects_destruct2(u8* e);
void std_effects_delete2(u8* e);
const VFn k_std_effects_vt2[] = {reinterpret_cast<VFn>(std_effects_destruct2), reinterpret_cast<VFn>(std_effects_delete2), reinterpret_cast<VFn>(std_effects_bind2),
                                 reinterpret_cast<VFn>(player_effects_clear2), reinterpret_cast<VFn>(std_effects_note2), reinterpret_cast<VFn>(std_effects_frame2), reinterpret_cast<VFn>(std_effects_reset2),
                                 reinterpret_cast<VFn>(std_effects_take2)};   // 0x511fe0
}  // namespace

// @gow2 000de344  a brain from the "tStandardEffectSystem" pool of the level's heap (null: none)
void* std_effects_alloc2(u8* level) { return pool_alloc_for(g_0058ba64, level); }

void effects_base_destruct2(u8* e);   // 0xdf7c8 (player2.cpp)

namespace {
// @gow2 003a6b4c  the brain's destructor (slot 0): the effect system base's
void std_effects_destruct2(u8* e) {
    *reinterpret_cast<bep<const void>*>(e) = k_std_effects_vt2;
    effects_base_destruct2(e);
}

// @gow2 003a6b14 @gow2 000de1dc  its deleting destructor (slot 1): the same, then back to the "tStandardEffectSystem"
// pool of the heap it came from (0xde1dc)
void std_effects_delete2(u8* e) {
    std_effects_destruct2(e);
    if (mem::Pool* pool = engine::dyna_pool_find(g_0058ba64, mem::heap_of(addr_of(e)))) mem::pool_free(pool, e);
}
}  // namespace

// @gow2 000dddb0 @gow2 000ddd74  (GOW1 ai_brain_construct 0xd4940) the base, its table, +0x1c cleared
void std_effects_construct2(u8* e) {
    player_effects_base_construct2(reinterpret_cast<PlayerEffects2*>(e));
    w(e, 0) = addr_of(k_std_effects_vt2);
    w(e, 0x1c) = 0u;
}

// @gow2 000de7c4  the instance's bone data "<name>_BD" in its level: found, or made from the "fxBoneData" pool of
// the level's record (+0x80 cleared, its model's bone weights) and registered under that name
u8* bone_data_for2(u8* in) {
    char name[0x50];
    std::snprintf(name, sizeof name, "%s_BD", reinterpret_cast<const char*>(p8(w(in, 0x1c)) + 8));
    engine::ObjClass* c1 = engine::obj_class_by_index(engine::kClassInstance);
    auto* lvl = static_cast<u8*>(c1->vt->slot_50(c1, reinterpret_cast<engine::ObjHdr*>(in)));
    if (u32 found = engine::level_find(p8(w(lvl, 0x88)), name)) return p8(found);
    lvl = static_cast<u8*>(c1->vt->slot_50(c1, reinterpret_cast<engine::ObjHdr*>(in)));
    u8* rec = p8(w(lvl, 0x88));
    auto* bd = static_cast<u8*>(pool_alloc_for(g_006ba030, rec));   // 0x238088
    w(bd, 0x80) = 0u;
    model_bone_weights2(ptr<engine::Model>(u32(w(in, 0xfc))), reinterpret_cast<BoneWeights2*>(bd));
    lvl = static_cast<u8*>(c1->vt->slot_50(c1, reinterpret_cast<engine::ObjHdr*>(in)));
    engine::frame_register(p8(w(p8(w(lvl, 0x88)), 0x4c)), name, addr_of(bd));
    return bd;
}

// @gow2 000de6e4  the fade out: the effect system's clock (+0x14) on by the creature instance's time rate; from
// `start` for `len` the creature's alpha goes 1 -> 0 (a zero length: 0 at once). 1 once past start + len
u32 std_effects_fade2(u8* e, u8* c, f32 start, f32 len) {
    const f32 t = f32(f(e, 0x14)) + engine::obj_time_rate2(ptr<engine::ObjHdr>(u32(w(c, 4))), 0);
    f(e, 0x14) = t;
    const f32 end = start + len;
    if (t >= start && t <= end) actor_set_alpha2(len > 0.0f ? 1.0f - (t - start) / len : 0.0f, c);
    return f32(f(e, 0x14)) > end ? 1u : 0u;
}

// @gow2 000ddfec  (GOW1 ai_brain_fade 0xd4b44) the dead creature's fade: the clock (+0x14) on by the creature
// instance's time rate; until `start` the models darken from white to black (actor_tint_tree2), then the alpha goes 1
// -> 0 over `len` (0 once past the end). The class-25 objects of kind 10 or below are hidden (+0xac = 0) each frame. 1
// once past start + len
u32 std_effects_dead_fade2(u8* e, u8* c, f32 start, f32 len) {
    const f32 t = f32(f(e, 0x14)) + engine::obj_time_rate2(ptr<engine::ObjHdr>(u32(w(c, 4))), 0);
    f(e, 0x14) = t;
    const f32 end = start + len;
    if (t <= start) {
        const f32 k = 1.0f - t / start;
        actor_tint_tree2(c, engine::Vec4{k, k, k, 1.0f});
    } else if (end <= t) {
        actor_set_alpha2(0.0f, c);
    } else {
        actor_set_alpha2(1.0f - (t - start) / len, c);
    }
    u8* in = p8(w(c, 4));
    for (u32 link = w(in, 0xb8 + engine::child_slot(25) * 4); link; link = w(p8(link), 0)) {
        u8* o = p8(link - 0x1c);   // (0 for link 0x14 in the original: never)
        if (((u32(w(o, 8)) >> 16) & 0xfff) <= 10) w(o, 0xac) = 0u;
    }
    return f32(f(e, 0x14)) > end ? 1u : 0u;
}

// @gow2 000dde88  (GOW1 ai_brain_fx_end 0xd49bc; FxHandle2 on_end) the death effect ended: no more bone data; its
// instance taken off the body; the object of the body's first live handle (+0xf4 ring) gets its brain's (slot 16)
// +0x18 bit 1 cleared
void std_effects_fx_end2(orb::FxHandle2* h) {
    u8* in = p8(addr_of(h->instance.get()));
    orb::fx_handle_set_bones2(h, nullptr);
    u8* owner = p8(w(in, 0x18));
    if (!owner) return;
    u32 hd = 0;
    if (const u32 ring = w(owner, 0xf4)) {
        for (u32 n = w(p8(ring), 0); n != ring; n = w(p8(n), 0)) {
            const u32 v = w(p8(n), 8);
            if ((v & 0xe0000000u) == 0) {
                hd = v;
                break;
            }
        }
    }
    u8* obj = nullptr;
    if ((hd & 0xe0000000u) == 0) {
        u8* ent = p8(addr_of(g_00577518.get()) + 8 + (hd & 0x1ff) * 12);
        if (u32(w(ent, 0)) == hd) obj = p8(w(ent, 8));
    }
    engine::instance_detach2(ptr<engine::Instance>(addr_of(owner)), ptr<engine::Instance>(addr_of(in)), 0);
    if (!obj) return;
    if (u8* r = vcall<u8*>(obj, 16)) w(r, 0x18) = u32(w(r, 0x18)) & ~2u;
}

// @gow2 000de94c  (GOW1 ai_brain_frame 0xd7664) slot 5 with +0x18 bit 31: one frame of a dead creature (the fade over
// +0x20 / +0x24). When the clock reaches the start (once, bit 0): the class 0x20 objects of its instance tree off and,
// with an effect (+0x1c), the effect made in the creature's level attached to its instance (joint -3); when it lives
// it gets the instance's bone data (bit 1 set first; std_effects_fx_end2 at its end). Returns 1 once the fade is
// over, unless bit 1 is set (the effect keeps the body)
u32 std_effects_dead_frame2(u8* e, u8* c) {
    const u32 done = std_effects_dead_fade2(e, c, f(e, 0x20), f(e, 0x24));
    if (!(u32(w(e, 0x18)) & 1u) && f32(f(e, 0x14)) >= f32(f(e, 0x20))) {
        w(e, 0x18) = u32(w(e, 0x18)) | 1u;
        actor_tree_deactivate_20_2(c);
        if (const u32 def = w(e, 0x1c)) {
            u8* in = p8(w(c, 4));
            engine::ObjClass* c1 = engine::obj_class_by_index(engine::kClassInstance);
            auto* lvl = static_cast<u8*>(c1->vt->slot_50(c1, reinterpret_cast<engine::ObjHdr*>(in)));
            u8* rec = p8(w(lvl, 0x88));
            engine::ObjClass* rc = engine::class_by_type(u16(h16(rec, 6)));
            rc->vt->slot_40(rc, ptr<engine::ObjHdr>(addr_of(rec) + 4));
            lvl = static_cast<u8*>(c1->vt->slot_50(c1, reinterpret_cast<engine::ObjHdr*>(in)));
            engine::ObjClass* lc = engine::class_by_type(u16(h16(lvl, 6)));
            lc->vt->slot_40(lc, ptr<engine::ObjHdr>(addr_of(lvl) + 4));
            engine::ObjClass* world = engine::world_class();
            auto* fx = orb::fx_handle_alloc2(ptr<u8>(world->vt->slot_48(world)));
            engine::Mat4 m{};
            for (u32 i = 0; i < 16; i += 5) m.m[i] = 1.0f;
            if (fx) orb::fx_handle_construct_def_at2(fx, ptr<engine::ObjDef>(def), 0, m, ptr<engine::Instance>(addr_of(in)), -3);
            if (fx && s32(u32(fx->flags)) >= 0) {
                u8* bd = bone_data_for2(in);
                w(e, 0x18) = u32(w(e, 0x18)) | 2u;
                if (bd) {
                    orb::fx_handle_set_bones2(fx, bd);
                    fx->on_end = reinterpret_cast<void*>(std_effects_fx_end2);
                }
            }
            c1->vt->slot_44(c1);
            world->vt->slot_44(world);
        }
    }
    return done ? ((u32(w(e, 0x18)) ^ 2u) >> 1) & 1u : 0u;
}

// @gow2 000de7b8  the fade out over the effect system's own +0x20 / +0x24 (branches to 0xde6e4)
u32 std_effects_fade_own2(u8* e, u8* c) { return std_effects_fade2(e, c, f(e, 0x20), f(e, 0x24)); }

// @gow2 000dec60  slot 5: +0x18 bit 31 (set by slot 6, a dead creature): its dead frame (0xde94c: darkened, then
// faded, its death effect keeping the body); else bit 30 (set by slot 7): the plain fade out over +0x20 / +0x24
// (0xde7b8); else 0. (b187: the two were swapped here before, so a dead PegasusEnemy or enemy went at once without
// its effect; the griffin's ExplodeDeath dropped the hero's tie before Mini reached MiniWin.) Checked against the asm.
u32 std_effects_frame2(u8* e, u8* c) {
    const u32 fl = w(e, 0x18);
    if (static const bool dl = std::getenv("GOWC_DEADLOG") != nullptr; dl && (fl & 0xc0000000u)) {
        // (PC test aid, b188: a dead creature's first effects frame and the frame it is done; the clock +0x14, the
        // start / length +0x20 / +0x24, the death effect +0x1c and the flags +0x18)
        const u32 r = (fl & 0x80000000u) ? std_effects_dead_frame2(e, c) : std_effects_fade_own2(e, c);
        if (f32(f(e, 0x14)) < 0.034f || r)
            std::fprintf(stderr, "[dead] %s f %u c %08x in %08x clock %.2f start %.2f len %.2f fx %08x fl %08x\n",
                         r ? "done" : "start", u32(render::g_video.frame), addr_of(c), u32(w(c, 4)), f32(f(e, 0x14)),
                         f32(f(e, 0x20)), f32(f(e, 0x24)), u32(w(e, 0x1c)), u32(w(e, 0x18)));
        return r;
    }
    if (fl & 0x80000000u) return std_effects_dead_frame2(e, c);
    if (fl & 0x40000000u) return std_effects_fade_own2(e, c);
    return 0;
}

// @gow2 000de560  slot 6: the effect system set again from the creature's data (slot 33): +0x14 / +0x1c cleared,
// the object named at the data's +0x4c (self-relative; an empty name finds none) kept in +0x1c, the two values
// +0x44 / +0x48 in +0x20 / +0x24 and +0x18 bit 31 set. (A null name word reads address 0 on the PS3.)
void std_effects_reset2(u8* e, u8* creature) {
    u8* d = vcall<u8*>(creature, 33);
    w(e, 0x14) = 0u;
    w(e, 0x1c) = 0u;
    const u32 rw = w(d, 0x4c);
    const char* name = rw ? ptr<const char>(addr_of(d) + 0x4c + rw) : nullptr;
    if (name && name[0] != 0) w(e, 0x1c) = addr_of(engine::find_named(name));
    f(e, 0x20) = f32(f(d, 0x44));
    f(e, 0x24) = f32(f(d, 0x48));
    w(e, 0x18) = u32(w(e, 0x18)) | 0x80000000u;
}

// @gow2 000e0f0c  slot 2: the hero's ripples (+4) made once when asked for, then the creature's bone data
u32 std_effects_bind2(u8* e, u8* creature, u32 ripples) {
    if (!u32(w(e, 4)) && ripples) {
        auto* r = static_cast<HeroRipples*>(mem::alloc(0x1c));
        hero_ripples_construct2(r, creature);
        w(e, 4) = addr_of(r);
    }
    return addr_of(bone_data_for2(p8(w(creature, 4))));
}

// ---- goPassive

// @gow2 0007bab4  a goPassive from the "goPassive" pool of the level's heap (null: none)
void* passive_alloc2(u8* level) { return pool_alloc_for(g_00577590, level); }

// @gow2 0007cb18 @gow2 0007cc40  slot 0: its hit volume set (+0x1c0) destroyed and freed, the controller (+0x2bc, its slot 2), the
// brain (+0x2c4) and the grab handles (+0x2c8) deleted (their slot 1), then the physics actor's destructor
void passive_destruct2(u8* o) {
    w(o, 0) = addr_of(k_passive_vt2);
    if (u8* hv = p8(w(o, 0x1c0))) {
        hit_volumes_destruct2(hv);
        hit_volumes_free2(hv);
    }
    if (u8* c = p8(w(o, 0x2bc))) engine::vcall<void>(c, 2);
    if (u8* b = p8(w(o, 0x2c4))) engine::vcall<void>(b, 1);
    if (u8* g = p8(w(o, 0x2c8))) engine::vcall<void>(g, 1);
    w(o, 0) = 0x00511800u;   // the physics actor's table
    actor_destruct2(o);
}

// @gow2 0007b928  back to the "goPassive" pool of the heap holding it
void passive_free2(u8* o) {
    if (mem::Pool* pool = engine::dyna_pool_find(g_00577590, mem::heap_of(addr_of(o)))) mem::pool_free(pool, o);
}

// @gow2 0007b988  slot 1: destroyed and freed
void passive_delete2(u8* o) {
    passive_destruct2(o);
    passive_free2(o);
}

// @gow2 0007bb00 @gow2 0007bb50  the physics actor on its owner and template, its table, no hit volumes / controller / brain /
// grab handles / taken object
void passive_construct2(u8* o, engine::Obj* owner, void* tmpl) {
    phys_actor_construct2(o, owner, tmpl);
    w(o, 0) = addr_of(k_passive_vt2);
    w(o, 0x2d4) = 0u;
    w(o, 0x1c0) = 0u;
    w(o, 0x2bc) = 0u;
    w(o, 0x2c4) = 0u;
    w(o, 0x2c8) = 0u;
}

// @gow2 0007b878  the template (+8), its record of the world's default level (+0xc) and its data block (+0x2b8)
void passive_set_template2(u8* o, u8* t) {
    w(o, 8) = addr_of(t);
    w(o, 0xc) = addr_of(level_record_of2(world_default_level(), t));
    w(o, 0x2b8) = addr_of(rel(t));
}

// @gow2 0007c850  the sizes from the block (in 16ths, times the scale +0x160): the box +0x120 (2x the width, the
// height, 2x the width, 0), +0x130.. (0, the point height, 0, 0), +0x140 the height less the point height, +0x144
// the top; the full value (+0x2d0, the current one cut down to it when it changes); the joint the template's +8
// block names (+0x14; -1 for none) and the turn limits (degrees; +0x68 halved) on the joint of +0x60
void passive_load_sizes2(u8* o) {
    u8* b = block_of(o);
    const f32 sc = f(o, 0x160);
    const f32 wd = sc * ((f32(f(b, 0x24)) * 16.0f) + (f32(f(b, 0x24)) * 16.0f));
    const f32 ht = sc * (f32(f(b, 0x28)) * 16.0f);
    const f32 pt = sc * (f32(f(b, 0x30)) * 16.0f);
    const f32 top = sc * (f32(f(b, 0x34)) * 16.0f);
    f(o, 0x120) = wd;
    f(o, 0x124) = ht;
    f(o, 0x128) = wd;
    f(o, 0x12c) = 0.0f;
    f(o, 0x130) = 0.0f;
    f(o, 0x13c) = 0.0f;
    f(o, 0x134) = pt;
    f(o, 0x138) = 0.0f;
    f(o, 0x144) = top;
    f(o, 0x140) = f32(f(o, 0x124)) - pt;
    b = block_of(o);
    const f32 full = f(b, 0x50);
    if (f32(f(o, 0x2d0)) != full) {
        const f32 cur = f(o, 0x2cc);
        f(o, 0x2d0) = full;
        f(o, 0x2cc) = (full <= cur) ? full : cur;
    }
    auto* model = ptr<engine::Model>(u32(w(p8(w(o, 4)), 0xfc)));
    if (model) {
        u8* tb = rel(p8(w(o, 8)) + 8);
        u8* nm = tb ? rel(tb + 0x14) : nullptr;   // (the PS3 reads near address 0 without the block)
        if (nm && *nm) {
            h16(o, 0x2ec) = u16(model_find_joint2(model, engine::name_hash(reinterpret_cast<const char*>(nm), 0)));
        } else {
            h16(o, 0x2ec) = 0xffff;
        }
        b = block_of(o);
    }
    s32 joint = -1;
    u8* pv = rel(b + 0x60);   // (the PS3 reads address 0 when the word is 0)
    if (pv && *pv) joint = model_find_joint2(model, engine::name_hash(reinterpret_cast<const char*>(pv), 0));
    const f32 a = (f32(f(b, 0x64)) / 180.0f) * 3.14159274f;
    const f32 c = ((f32(f(b, 0x68)) * 0.5f) / 180.0f) * 3.14159274f;
    phys_actor_set_turn2(a, c, o, s16(joint));
}

// @gow2 0007cab8  the scale (+0x160) and the class-32 child's shadow (+0x130; with the block's flag 0x100 its +0x138
// bit 2 cleared and 16 instead), then the sizes again
void passive_set_scale2(u8* o, f32 scale, f32 shadow) {
    if (u8* c = p8(w(o, 0x1ac))) {
        if (!(block_flags(o) & 0x100)) {
            f(c, 0x130) = shadow;
        } else {
            w(c, 0x138) = u32(w(c, 0x138)) & ~2u;
            f(p8(w(o, 0x1ac)), 0x130) = 16.0f;
        }
    }
    f(o, 0x160) = scale;
    passive_load_sizes2(o);
}

// @gow2 0007fc7c  (re)starts a goPassive on template `t`: its parts, the template and sizes, the hit volumes, the
// animation controller (kind 10, the template's group, its data block), the brain (told, slot 2), the grab handles
// (when the block has a +0x6c block and the instance a model), the model object's material (1 for the player, else
// 3), the instance's matrix as the basis, the value 30 / 30, +0x2ee 0xff, reset (slot 3, `how`)
void passive_init2(u8* o, u8* t, u32 how) {
    actor_parts_init2(o);
    passive_set_template2(o, t);
    passive_load_sizes2(o);
    u8* hv = static_cast<u8*>(hit_volumes_alloc2(world_current_level()));
    hit_volumes_construct2(hv, o);
    w(o, 0x1c0) = addr_of(hv);
    const u32 group = w(p8(w(o, 8)), 0x1c);
    u8* data = rel(block_of(o));
    u8* ac = static_cast<u8*>(anim_ctl_alloc2(world_current_level()));
    anim_ctl_construct2(ac, o, 0xa, group & 0xfff, const_cast<u8*>(g_004b9a3c), data);
    w(o, 0x2bc) = addr_of(ac);
    u8* brain = static_cast<u8*>(std_effects_alloc2(world_current_level()));
    std_effects_construct2(brain);
    w(o, 0x2c4) = addr_of(brain);
    if (brain) vcall(brain, 2, o, 0u);
    if (rel(block_of(o) + 0x6c) && u32(w(p8(w(o, 4)), 0xfc))) {
        u8* gh = static_cast<u8*>(grab_handles_alloc2(world_current_level()));
        w(gh, 4) = 0u;
        w(gh, 0) = addr_of(k_grab_handles_vt2);
        w(o, 0x2c8) = addr_of(gh);
        grab_handles_find2(gh, ptr<engine::Model>(u32(w(p8(w(o, 4)), 0xfc))));
        grab_handles_set2(p8(w(o, 0x2c8)), rel(block_of(o) + 0x6c));
    }
    u8* in = p8(w(o, 4));
    const u32 link = w(in, 0xb8 + 4 * u32(engine::child_slot(15)));
    u8* mo = link ? p8(link - 0x14) : nullptr;
    model_obj_material_bind2(mo, (u32(w(o, 0x16c)) & 0x200000u) ? 1u : 3u, 1);
    model_obj_material_drop2(mo);
    in = p8(w(o, 4));
    std::memcpy(o + 0x10, in + 0x20, 0x40);   // the instance's matrix
    f(o, 0x2cc) = 30.0f;
    f(o, 0x2d0) = 30.0f;
    passive_set_2ee2(o, 0xff);
    vcall(o, 3, how);
}

// @gow2 0007b568  held: state 0x100, motion 0
void passive_hold2(u8* o) {
    set_state(o, 0x100);
    set_motion(o, 0);
}

// @gow2 0007e00c  falling: +0x15c far, state 2, motion 1; the hit volumes cleared unless one of them (or the body)
// is flagged 0x08000000 or the current volume's creature has run out (+0x170 <= 0)
void passive_fall2(u8* o) {
    f(o, 0x15c) = kFar;
    set_state(o, 2);
    set_motion(o, 1);
    u8* hv = p8(w(o, 0x1c0));
    if (hit_volumes_frame_flag(hv)) return;
    hv = p8(w(o, 0x1c0));
    if (u32(w(hv, 0xb0)) && f32(f(p8(w(hv, 0x30)), 0x170)) <= 0.0f) return;
    hit_volumes_clear2(hv);
}

// @gow2 0007e168  standing: falls instead when one of the hit volumes (or the body) is flagged 0x08000000; else
// +0x15c 0, state 1, and with `motion` the motion 0
void passive_stand2(u8* o, u32 motion) {
    if (hit_volumes_frame_flag(p8(w(o, 0x1c0)))) {
        passive_fall2(o);
        return;
    }
    w(o, 0x15c) = 0u;
    set_state(o, 1);
    if (motion) set_motion(o, 0);
}

// @gow2 0007d2e8  a passive's frame in mode 3 (carried): the ride (creature_ride2), the actor placed at its own point
// with its own transform (actor_place_smooth2 from its position row before), its joint followed; the carried object
// (+0x2c4, slot 5 with the passive) can set +0x16c 0x8000; then the frame's end (passive_frame_done2)
void passive_ride_frame2(u8* o) {
    engine::Vec4 tmp;
    creature_ride2(&tmp, o, engine::Vec4{0.0f, 0.0f, 0.0f, 0.0f});
    const engine::Vec4 from{f(o, 0x80), f(o, 0x84), f(o, 0x88), f(o, 0x8c)};
    engine::Vec4 pt;
    engine::actor_point(&pt, reinterpret_cast<engine::Actor*>(o), engine::Vec4{0.0f, 0.0f, 0.0f, 0.0f},
                        engine::obj_time_rate2(ptr<engine::ObjHdr>(u32(w(o, 4))), 0));
    engine::Mat4 X;
    std::memcpy(&X, o + 0x50, sizeof X);
    actor_place_smooth2(engine::obj_time_rate2(ptr<engine::ObjHdr>(u32(w(o, 4))), 0), o, from, pt, &X);
    foe::phys_actor_follow_joint(reinterpret_cast<engine::PhysActor*>(o));
    if (u8* car = p8(w(o, 0x2c4))) {
        if (vcall<u32>(car, 5, o)) w(o, 0x16c) = u32(w(o, 0x16c)) | 0x8000u;
    }
    passive_frame_done2(o);
}

// @gow2 0007d514  the goPassive's frame in mode 2 (held): untied, airborne unless +0x168 bit 0, its health step and
// the frame's end; its brain's (+0x2bc) +0xd0 cleared (-1)
void passive_frame_held2(u8* o) {
    actor_untie2(o);
    if (!(u32(*reinterpret_cast<be<u32>*>(o + 0x168)) & 1)) passive_airborne2(o);
    passive_health2(o);
    passive_frame_done2(o);
    *ptr<be<u16>>(u32(*reinterpret_cast<be<u32>*>(o + 0x2bc)) + 0xd0) = 0xffff;
}

// @gow2 0007b590  in the air: no ground (normal, material, group, owner, contact), the hit volumes cleared (unless
// the current volume's data has flag 2 or its creature has run out); state 8; motion 3 while falling faster than
// 16x the block's +0x3c, else 5 while +0x298 is between -16 and 16, else 1; +0x15c far
void passive_airborne2(u8* o) {
    for (u32 i = 0; i < 4; i++) f(o, 0x230 + 4 * i) = 0.0f;
    w(o, 0x254) = 0u;
    w(o, 0x260) = 0u;
    w(o, 0x270) = 0u;
    w(o, 0x26c) = 0u;
    u8* hv = p8(w(o, 0x1c0));
    u8* cur = p8(w(hv, 0xb0));
    if (!cur || (!(u32(w(p8(w(cur, 0x68)), 8)) & 2) && !(f32(f(p8(w(hv, 0x30)), 0x170)) <= 0.0f))) hit_volumes_clear2(hv);
    set_state(o, 8);
    u16 motion = 3;
    if (!(f32(f(o, 0xe4)) < -(f32(f(block_of(o), 0x3c)) * 16.0f))) {
        const f32 v = f(o, 0x298);
        motion = (v > -16.0f && v < 16.0f) ? 5 : 1;
    }
    set_motion(o, motion);
    f(o, 0x15c) = kFar;
}

// @gow2 00080514  (GOW1 creature_release_spawned 0x84058) the object it took over (+0x2d4) let go with message 0x40c;
// with `keep` it first wakes up where that object is (instance tree woken and activated, the value full again, the
// hit volume marked, the object's (world) matrix as its own and its instance's)
void passive_release2(u8* o, u32 keep) {
    u8* n = p8(w(o, 0x2d4));
    if (!n) return;
    struct {
        be<u16> type;
        u8 _02[2];
        be<u32> a, b, c, d;
    } msg{};
    msg.type = 0x40c;
    if (keep) {
        actor_wake_tree2(o);
        actor_tree_activate_20_2(o);
        actor_tree_activate_10_2(o);
        f(o, 0x2cc) = f(o, 0x2d0);
        actor_hit_volume_mark2(o);
        n = p8(w(o, 0x2d4));
        const engine::Mat4* m;
        if (s16(h16(n, 0x60)) == -1) {
            m = reinterpret_cast<const engine::Mat4*>(n + 0x20);
        } else {
            auto* wn = reinterpret_cast<engine::WorldNode*>(n);
            if (u64(at<be<u64>>(n, 0x68)) != u64(engine::g_xform_stamp)) engine::node_update_world(wn, engine::g_xform_stamp);
            m = reinterpret_cast<const engine::Mat4*>(n + 0x70);
        }
        const engine::Mat4 t = *m;
        engine::actor_set_xform(reinterpret_cast<engine::Actor*>(o), &t);
        u8* in = p8(w(o, 4));
        std::memcpy(in + 0x20, &t, sizeof t);
        const u64 s = u64(engine::g_xform_stamp) + 1;
        engine::g_xform_stamp = s;
        at<be<u64>>(in, 0x68) = (s16(h16(in, 0x60)) == -1) ? s : 0;
        n = p8(w(o, 0x2d4));
    }
    engine::message_post2(engine::obj_class_by_index(0x13), n, &msg);
    w(o, 0x2d4) = 0u;
}

// @gow2 000807ac  slot 3: the physics actor's reset, the words cleared, `how` kept (+0x2e8), +0x2e4 0.5; without the
// block's flag 0x80 the taken object is let go (kept); the instance's +0xec 0x800000, the hit volumes and controller
// reset. Held (+0x2e8 bit 4 or the block's 0x8000): standing (motion 0), bit 4 kept. Else from its point: attached
// (+0x2e8 bit 0x10) held; otherwise in the air and a probe down: on ground facing up enough (and not on a slide
// steeper than 0.95) it stands, else it falls. Then no velocity, slot 22 (0), the value full, +0x16c bit 0x1000
// cleared, the block's +0xe bits 1 / 8 as +0x2e8 bits 2 / 1
void passive_reset2(u8* o, u32 how) {
    phys_actor_reset2(o);
    for (u32 i = 0; i < 4; i++) f(o, 0x290 + 4 * i) = 0.0f;
    w(o, 0x2e8) = how;
    f(o, 0x2d8) = 0.0f;
    f(o, 0x2e4) = 0.5f;
    f(o, 0x2dc) = 0.0f;
    f(o, 0x2e0) = 0.0f;
    if (!(h16(rel(p8(w(o, 8))), 0xe) & 0x80)) {
        passive_release2(o, 1);
        w(o, 0x2d4) = 0u;
    }
    u8* in = p8(w(o, 4));
    w(in, 0xec) = u32(w(in, 0xec)) | 0x800000u;
    hit_volumes_reset2(p8(w(o, 0x1c0)));
    anim_ctl_reset2(p8(w(o, 0x2bc)));
    if ((u32(w(o, 0x2e8)) & 4) || (block_flags(o) & 0x8000)) {
        passive_stand2(o, 1);
        w(o, 0x2e8) = u32(w(o, 0x2e8)) | 4u;
    } else {
        engine::Vec4 pt;
        engine::actor_point(&pt, reinterpret_cast<engine::Actor*>(o), engine::Vec4{0.0f, 0.0f, 0.0f, 0.0f},
                            engine::obj_time_rate2(ptr<engine::ObjHdr>(u32(w(o, 4))), 0));
        if (u32(w(o, 0x2e8)) & 0x10) {
            passive_hold2(o);
        } else {
            passive_airborne2(o);
            const engine::Vec4 from{f(o, 0x110), f(o, 0x114), f(o, 0x118), f(o, 0x11c)};
            be<f32> dot = 0.0f;
            if (creature_ground_probe2(o, &pt, from, 0x48020000u, &dot)) {
                u32 slide = w(p8(w(o, 0x254) + u32(g_00576838)), 0) & 0x20;
                if (slide && f32(f(o, 0x234)) > 0.95f) slide = 0;
                if (f32(dot) <= 0.5f || slide) passive_fall2(o);
                else passive_stand2(o, 1);
            }
        }
        foe::phys_actor_follow_joint(reinterpret_cast<engine::PhysActor*>(o));
    }
    for (u32 i = 0; i < 4; i++) f(o, 0xe0 + 4 * i) = 0.0f;
    alignas(16) be<f32> zero[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    vcall(o, 22, 0.0f, zero, 0u, 0u);
    f(o, 0x2cc) = f(o, 0x2d0);
    w(o, 0x16c) = u32(w(o, 0x16c)) & ~0x1000u;
    const u16 bf = block_flags(o);
    if (bf & 1) w(o, 0x2e8) = u32(w(o, 0x2e8)) | 2u;
    if (bf & 8) w(o, 0x2e8) = u32(w(o, 0x2e8)) | 1u;
}

// ---- the kind 7 reactive object's own slots ("goPassiveAI": +4 its goPassive)

u32 reactive_obj_set_state2(u8* o, u32 state, u32 arg);   // 0x98468 (reactive2.cpp)

// @gow2 0008123c  slot 5: its goPassive made on the HFSM's object from its template (init `how`: 6 when `kind` is 1,
// plus 0x10 when the template's +0x14 block has flag 8), tied to it (+0x1b0), +0x278 0xa00000, the controller's
// queue gets `b`; slot 14, then state 2
void passive_ai_bind2(u8* o, engine::Obj* owner, u32 kind, u32 b) {
    u8* a = static_cast<u8*>(passive_alloc2(world_current_level()));
    passive_construct2(a, owner, p8(w(o, 0xc)));
    w(o, 4) = addr_of(a);
    if (a) w(a, 0x1b0) = addr_of(o);
    u32 how = (s16(u16(kind)) == 1) ? 6u : 0u;
    if (h16(p8(w(o, 0x14)), 2) & 8) how |= 0x10u;
    passive_init2(a, p8(w(o, 0xc)), how);
    w(a, 0x278) = 0x00a00000u;
    if (vcall<u32>(a, 13)) {
        u8* ac = p8(vcall<u32>(a, 13));
        ac[0xe6] = 0xff;
        const s8 n = s8(ac[0xe6] + 1);
        ac[0xe6] = u8(n);
        ac[0xe2 + n] = u8(b);
    }
    vcall(o, 14);
    reactive_obj_set_state2(o, 2, 0);
}

// @gow2 003a1ae4  slot 8: its goPassive's byte +0x2ee
void passive_ai_set_2ee2(u8* o, u32 v) { passive_set_2ee2(p8(w(o, 4)), u8(v)); }
// @gow2 003a1a44  slot 9: ... read back
u32 passive_ai_2ee2(u8* o) { return p8(w(o, 4))[0x2ee]; }
// @gow2 003a1a50  slot 7: the animation of its template's +0x14 block (+0xc)
u32 passive_ai_default_anim2(u8* o) { return addr_of(rel(p8(w(o, 0x14)) + 0xc)); }
// @gow2 003a1b5c  slot 11: its goPassive's +0x16c bit 0x8000
u32 passive_ai_flag_8000_2(u8* o) { return u32(w(p8(w(o, 4)), 0x16c)) & 0x8000u; }
// @gow2 003a1b24  slot 12: its goPassive's template block (+8) has no flag 0x80
u32 passive_ai_no_take2(u8* o) { return (h16(rel(p8(w(p8(w(o, 4)), 8))), 0xe) & 0x80) ? 0u : 1u; }
// @gow2 003a1b0c  slot 13: its goPassive's block flag 0x4000
u32 passive_ai_self_anim2(u8* o) { return block_flags(p8(w(o, 4))) & 0x4000u; }

// @gow2 00080e34  slot 14: from the template's +8 block: the goPassive's most value (+0x174, the larger of its +4 /
// +0) and its value set to +0; the instance's +0xec low bits 1 (the +0x14 block's flag 1) or 2; the scale from the
// +0x10 block (+0x18) with shadow 4
void passive_ai_setup2(u8* o) {
    u8* a = p8(w(o, 4));
    if (u8* b = rel(p8(w(o, 0xc)) + 8)) {
        const f32 v0 = f(b, 0), v1 = f(b, 4);
        f(a, 0x174) = (v1 <= v0) ? v0 : v1;
        engine::actor_set_164(reinterpret_cast<engine::Actor*>(p8(w(o, 4))), v0);
    }
    u8* in = p8(w(p8(w(o, 4)), 4));
    const u32 low = (h16(p8(w(o, 0x14)), 2) & 1) ? 1u : 2u;
    w(in, 0xec) = (u32(w(in, 0xec)) & ~3u) | low;
    passive_set_scale2(p8(w(o, 4)), f(p8(w(o, 0x10)), 0x18), 4.0f);
}

// @gow2 00080ccc  slot 17 (may it leave `state`): only from state 4, where *ok is 1 once +0x20 has run down to 0
u32 passive_ai_can_leave2(u8* o, u32, be<u32>* ok) {
    *ok = 0u;
    if (u32(w(o, 0x1c)) != 4) return 0;
    *ok = (f32(f(o, 0x20)) <= 0.0f) ? 1u : 0u;
    return 1;
}

// @gow2 00080d20  slot 15 (the frame, `mode` 0..2): the wait (+0x20) runs down, the target is the hero
// (reactive_obj_target2), and the goPassive gets its frame (slot 2) with mode + 1; other modes only the first two
void passive_ai_frame2(u8* o, u32 mode) {
    if (f32(f(o, 0x20)) > 0.0f) f(o, 0x20) = f32(f(o, 0x20)) - f32(g_0056bafc[0]) * f32(g_0056baf0);
    reactive_obj_target2(o);
    if (mode > 2) return;
    u8* a = p8(w(o, 4));
    engine::vcall<void>(a, 2, mode + 1);
}

// @gow2 00080f10  slot 18 (may it enter `state`): from state 4 the goPassive lets go of what it took (kept when going
// to 3); *ok 1
u32 passive_ai_can_enter2(u8* o, u32 state, be<u32>* ok) {
    *ok = 0u;
    if (u32(w(o, 0x1c)) != 4) return 0;
    passive_release2(p8(w(o, 4)), state == 3 ? 1u : 0u);
    *ok = 1u;
    return 1;
}

// @gow2 00080fa0  slot 16 (entering `state`): 4 the time from the +0x14 block (+8) into +0x20; 5 its goPassive's
// +0x16c bit 0x8000 cleared, its value 0, its brain told it is gone (slot 7 when it animates itself, else 6) and,
// self-animating, message 0x3fa to its instance; 3 message 0x3f9 when self-animating. *ok 1 for those three
u32 passive_ai_enter2(u8* o, u32 state, be<u32>* ok, u32) {
    u8* in = p8(w(p8(w(o, 4)), 4));
    *ok = 0u;
    struct {
        be<u16> type;
        u8 _02[2];
        be<u32> from, a, b, instance;
    } msg{};
    if (state == 4) {
        f(o, 0x20) = f(p8(w(o, 0x14)), 8);
        *ok = 1u;
        return 1;
    }
    if (state == 5) {
        u8* a = p8(w(o, 4));
        w(a, 0x16c) = u32(w(a, 0x16c)) & ~0x8000u;
        engine::actor_set_164(reinterpret_cast<engine::Actor*>(p8(w(o, 4))), 0.0f);
        u8* a2 = p8(w(o, 4));
        if (u8* brain = p8(vcall<u32>(a2, 16))) {
            if (vcall<u32>(o, 13)) vcall(brain, 7, p8(w(o, 4)));
            else vcall(brain, 6, p8(w(o, 4)));
        }
        if (vcall<u32>(o, 13)) {
            msg.type = 0x3fa;
            msg.from = addr_of(o);
            msg.instance = addr_of(in);
            engine::message_post2(engine::obj_class_by_index(0x13), in, &msg);
        }
        *ok = 1u;
        return 1;
    }
    if (state == 3) {
        if (vcall<u32>(o, 13)) {
            msg.type = 0x3f9;
            msg.from = addr_of(o);
            msg.instance = addr_of(in);
            engine::message_post2(engine::obj_class_by_index(0x13), in, &msg);
        }
        *ok = 1u;
        return 1;
    }
    return 0;
}

namespace {
// message 0x3f0 (the actor is out) posted to its instance through class 19
void passive_post_out(u8* o) {
    u8 msg[0x14] = {};
    *reinterpret_cast<be<u16>*>(msg) = 0x3f0;
    engine::message_post2(engine::obj_class_by_index(19), p8(w(o, 4)), msg);
}
}  // namespace

// @gow2 00080154  slot 2 (the frame; GOW2's creature_update2 0xa33e0 has the same tail): the wait +0x2dc runs down by
// the time rate (not below 0); every combat file marks the grid (0x63e38), then 0x66e34. Mode 2: 0x7d514; mode 3:
// 0x7d2e8. Otherwise the health (0x7cd68), the hit taken (0x7c144) and the move step (0x3a1330, with the time rate); the hit flag 0x577500 (or a fall of 8 s,
// state 8) plays the hit (+0x174 to the hit volumes, +0x16c 0x10000). Unbreakable (+0x2e8 bit 1) or alive (+0x170
// > 0): +0x16c 0x18000 cleared. Dead: states 0x380 go out (0x8000) and post 0x3f0; states 1 / 2 post 0x3f0, 0x30 a
// wall's push (+0x240 x 32 to +0xe0); then +0x800 cleared, in the air (0x7b590) and out
s32 passive_frame2(u8* o, u32 mode) {
    auto* in_hdr = ptr<engine::ObjHdr>(u32(w(o, 4)));
    if (const f32 t = f(o, 0x2dc); t > 0.0f) {
        f32 v = t - engine::obj_time_rate2(in_hdr, 0);
        if (v < 0.0f) v = 0.0f;
        f(o, 0x2dc) = v;
    }
    const u8* cf = reinterpret_cast<const u8*>(&g_combat_files);
    for (u8 i = 0; i < cf[0]; ++i) actor_grid_mark2(o, u32(*reinterpret_cast<const be<u32>*>(cf + 4 + 4 * i)));
    actor_minigame_tick2(o);
    if (mode == 2) {
        (void)engine::obj_time_rate2(in_hdr, 0);
        passive_frame_held2(o);
        return 0;
    }
    if (mode == 3) {
        passive_ride_frame2(o);
        return 0;
    }
    passive_health2(o);
    passive_take_hit2(engine::obj_time_rate2(in_hdr, 0), o);
    passive_move_step2(engine::obj_time_rate2(in_hdr, 0), o);
    if (u32(g_00577500) != 0 || ((u32(w(o, 0x168)) & 8) && f32(f(o, 0x2d8)) >= 8.0f)) {   // TOC 0x53a620
        hv_take_hit2(f(o, 0x174), p8(w(o, 0x1c0)), 0, 0, -1, -1, 0, engine::Vec4{0.0f, 0.0f, 0.0f, 0.0f}, 0, 0xe);
        w(o, 0x16c) = u32(w(o, 0x16c)) | 0x10000u;
        g_00577500 = 0u;
    }
    if ((u32(w(o, 0x2e8)) & 1) || !(f32(f(o, 0x170)) <= 0.0f)) {
        w(o, 0x16c) = u32(w(o, 0x16c)) & ~0x18000u;
        return 0;
    }
    const u32 st = w(o, 0x168);
    if (st & 0x380) {
        w(o, 0x16c) = u32(w(o, 0x16c)) | 0x8000u;
        passive_post_out(o);
        return 0;
    }
    if ((st & 1) || (st & 2)) {
        passive_post_out(o);
    } else if (st & 0x30) {
        for (u32 i = 0; i < 0x10; i += 4) f(o, 0xe0 + i) = f32(f(o, 0x240 + i)) * 32.0f;   // TOC 0x53a5b4
    }
    w(o, 0x16c) = u32(w(o, 0x16c)) & ~0x800u;
    passive_airborne2(o);
    w(o, 0x16c) = u32(w(o, 0x16c)) | 0x8000u;
    return 0;
}

// @gow2 0007f828  the goPassive's step (its move step 0x3a1330): zero unless every hit volume's object has its
// template's byte 4 bit 8 clear (none: zero). +0x2dc cleared; the volumes' events run (once a frame, unless the set's
// creature has +0x168 bit 0x2000). Held by a volume (any object's +0x2b0, or the set body's +0x5c, has 0x600000): the
// set's push (+0..+0xc) is the step, and it stays so when the set's owner (handle +0x4c) has volumes held by 0x200000.
// Otherwise the step adds (the animation's root matrix (+0x2bc +0x48) times +0x50, its translation less +0x50's) times
// +0x160, and +0x50's three axes take the product's (its translation kept). `rate` is not read. Checked against the asm.
engine::Vec4* passive_step2(f32 /*rate*/, engine::Vec4* out, u8* o) {
    auto events = [](u8* hv) {
        const u32 head = addr_of(hv + 0xa8);
        if (u32(w(p8(w(hv, 0x30)), 0x168)) & 0x2000) return;
        for (u32 n = w(hv, 0xa8); n != head; n = w(p8(n), 0)) {
            u8* v = p8(w(p8(n), 8));
            const u32 now = ::gowc::render::g_video.frame;
            if (u32(w(v, 0x50)) != now) {
                w(v, 0x50) = now;
                move_events2(v);
            }
        }
    };
    auto held = [](u8* hv, u32 mask) {
        const u32 head = addr_of(hv + 0xa8);
        u32 r = u32(w(p8(w(hv, 0x44)), 0x5c)) & mask;
        for (u32 n = w(hv, 0xa8); n != head; n = w(p8(n), 0)) r |= u32(w(p8(w(p8(n), 8)), 0x2b0)) & mask;
        return r;
    };
    be<f32>* r = &out->x;
    out->x = 0.0f; out->y = 0.0f; out->z = 0.0f; out->w = 0.0f;
    {
        u8* hv = p8(w(o, 0x1c0));
        const u32 head = addr_of(hv + 0xa8);
        u32 n = w(hv, 0xa8);
        if (n == head) return out;
        u32 b = 8;
        for (; n != head; n = w(p8(n), 0)) b &= p8(w(p8(w(p8(n), 8)), 0x6c))[4];
        if (b) return out;
    }
    w(o, 0x2dc) = 0u;
    u8* hv = p8(w(o, 0x1c0));
    events(hv);
    if (held(hv, 0x600000u)) {
        u8* h = p8(w(o, 0x1c0));
        out->x = f32(f(h, 0)); out->y = f32(f(h, 4)); out->z = f32(f(h, 8)); out->w = f32(f(h, 0xc));
        const u32 hd = w(h, 0x4c);
        if (!(hd & 0xe0000000u)) {
            u8* e = p8(addr_of(g_00577518.get()) + 8 + (hd & 0x1ff) * 12);
            if (u32(w(e, 0)) == hd && w(e, 8)) {
                if (u8* hv2 = p8(w(p8(w(e, 8)), 0x1c0))) {
                    events(hv2);
                    if (held(hv2, 0x200000u)) return out;
                }
            }
        }
    }
    engine::Mat4 a, m;
    std::memcpy(&a, p8(w(o, 0x2bc)) + 0x48, sizeof a);
    render::mat4_mul(&m, &a, reinterpret_cast<const engine::Mat4*>(o + 0x50));
    const f32 k = f(o, 0x160);
    for (u32 i = 0; i < 4; i++) r[i] = std::fmaf(f32(m.m[12 + i]) - f32(f(o, 0x80 + 4 * i)), k, f32(r[i]));
    for (u32 i = 0; i < 12; i++) f(o, 0x50 + 4 * i) = f32(m.m[i]);
    return out;
}

// @gow2 003a1330  the goPassive's move step (its frame 0x80154; GOW2's creature_move_step2 0x3a426c for the goPassive).
// The instance's +0xec top bit is set without a move or with a move flagged 2 (byte 5). Held (+0x2e8 bit 4): stood
// (0x7e168), its matrix (instance +0x20) orthonormalized into +0x90 and +0x50. Otherwise the ground push (0x67efc)
// and the step (0x7f828) are taken and the hit volumes' pushes cleared; the rest wait +0x2e4 runs down (to -0.1);
// while it is in (-0.1, 0] and nothing moves it (step, ground push, +0xf0 and velocity +0x290 all under 1e-7, no
// contact +0x26c, no ground flagged 0x1000) it stays still. Else a move with flags 0x1c (or none) is the free move
// (0x7f2fc; then without the wait +0x2dc the stance speed is |velocity| / 16), others the driven move (0x7dbdc and
// the joint follow); +0xf0 is cleared and the rest wait restarts (+0x2dc + 0.5) while +0xe0 moves. Last the
// instance matrix is +0x90 scaled by +0x160, then the frame finish (0x7d168) and the stance frame (0xcedd0, on with the move's byte-4
// flag 8) whose result goes to +0x2dc
void passive_move_step2(f32 rate, u8* o) {
    u8* in = p8(w(o, 4));
    auto move = [&] { return u32(w(p8(w(o, 0x1c0)), 0xb0)); };
    if (const u32 mv = move(); !mv || (p8(w(p8(mv), 0x6c))[5] & 2)) w(in, 0xec) = u32(w(in, 0xec)) | 0x80000000u;
    else w(in, 0xec) = u32(w(in, 0xec)) & 0x7fffffffu;
    s32 on = 1;
    if (const u32 mv = move()) on = (p8(w(p8(mv), 0x6c))[4] >> 3) & 1;
    f32 speed = 0.0f;
    if (u32(w(o, 0x2e8)) & 4) {
        passive_stand2(o, 0);
        in = p8(w(o, 4));
        for (u32 i = 0; i < 0x40; i += 4) f(o, 0x90 + i) = f32(f(in, 0x20 + i));
        engine::Mat4 m;
        engine::mat4_orthonormalize(&m, reinterpret_cast<const engine::Mat4*>(o + 0x90));
        for (u32 i = 0; i < 16; i++) f(o, 0x90 + 4 * i) = f32(m.m[i]);
        for (u32 i = 0; i < 0x40; i += 4) f(o, 0x50 + i) = f32(f(o, 0x90 + i));
    } else {
        engine::Vec4 g;
        creature_ground_push2(&g, o);
        engine::Vec4 v;
        passive_step2(rate, &v, o);
        u8* hv = p8(w(o, 0x1c0));
        for (u32 i = 0; i < 0x20; i += 4) f(hv, i) = 0.0f;
        const f32 eps = 1.0e-7f;   // TOC 0x53a608
        bool still = false;
        const f32 t = f32(f(o, 0x2e4)) - rate;
        if (t < -0.1f) {   // TOC 0x53a604
            f(o, 0x2e4) = -0.1f;
        } else {
            f(o, 0x2e4) = t;
            if (t <= 0.0f && !(t <= -0.1f)) {
                auto sq = [](f32 x, f32 y, f32 z) { return std::fmaf(z, z, std::fmaf(x, x, y * y)); };
                still = std::fmaf(f32(v.z), v.z, std::fmaf(f32(v.x), v.x, f32(v.y) * f32(v.y))) < eps &&
                        std::fmaf(f32(g.z), g.z, std::fmaf(f32(g.x), g.x, f32(g.y) * f32(g.y))) < eps &&
                        sq(f(o, 0xf0), f(o, 0xf4), f(o, 0xf8)) < eps && sq(f(o, 0x290), f(o, 0x294), f(o, 0x298)) < eps &&
                        u32(w(o, 0x26c)) == 0;
                if (still) {
                    if (const u32 mat = w(o, 0x254); mat && (u32(*ptr<be<u32>>(mat + u32(g_0057683c))) & 0x1000)) still = false;
                }
            }
        }
        if (!still) {
            const u32 mv = move();
            if (!mv || (p8(w(p8(mv), 0x6c))[5] & 0x1c)) {
                passive_free_move2(rate, o, v, g);
                if (f32(f(o, 0x2dc)) == 0.0f) {
                    const f32 x = f(o, 0x290), y = f(o, 0x294), z = f(o, 0x298);
                    speed = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y))) * 0.0625f;   // TOC 0x53a60c
                }
            } else {
                passive_driven_move2(rate, o, v, g);
                foe::phys_actor_follow_joint(reinterpret_cast<engine::PhysActor*>(o));
            }
            for (u32 i = 0; i < 0x10; i += 4) f(o, 0xf0 + i) = 0.0f;
            const f32 x = f(o, 0xe0), y = f(o, 0xe4), z = f(o, 0xe8);
            if (std::fmaf(z, z, std::fmaf(x, x, y * y)) >= eps) f(o, 0x2e4) = f32(f(o, 0x2dc)) + 0.5f;   // TOC 0x53a590
            else f(o, 0x2e4) = 0.0f;
        }
    }
    const f32 sc = f(o, 0x160);
    in = p8(w(o, 4));
    for (u32 i = 0; i < 0x30; i += 4) f(in, 0x20 + i) = sc * f32(f(o, 0x90 + i));
    f(in, 0x50) = f32(f(o, 0xc0));
    f(in, 0x54) = f32(f(o, 0xc4));
    f(in, 0x58) = f32(f(o, 0xc8));
    f(in, 0x5c) = 1.0f;   // TOC 0x53a554
    const u64 stamp = u64(engine::g_xform_stamp) + 1;
    engine::g_xform_stamp = stamp;
    *reinterpret_cast<be<u64>*>(in + 0x68) = s16(u16(*reinterpret_cast<be<u16>*>(in + 0x60))) == -1 ? stamp : 0u;
    passive_frame_done2(o);
    const f32 r = stance_frame2(p8(w(o, 0x2bc)), -1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, speed, f(o, 0x160), on);   // TOC 0x53a610
    if (r != 0.0f) f(o, 0x2dc) = r;
}

// @gow2 0007b424  slot 34 (asked by slot 35 for each of the stance's entry lists; the creature's is 0x9a830): the
// list's record for stance state `state` (a jump table at 0x7b448), a self-relative word: states 0..7 at +4 + 4 *
// state, 8 at +0x28, 9 at +0x24; others none
u8* passive_state_record2(u8* /*o*/, const u8* list, s32 state) {
    const u32 s = u32(state);
    if (s > 9) return nullptr;
    const u32 off = s <= 7 ? 4 + 4 * s : (s == 8 ? 0x28u : 0x24u);
    const u32 a = addr_of(list) + off;
    const u32 v = *ptr<be<u32>>(a);
    return v ? p8(v + a) : nullptr;
}

namespace {
engine::Vec4 vec_at(u8* o, u32 off) { return engine::Vec4{f(o, off), f(o, off + 4), f(o, off + 8), f(o, off + 12)}; }
}  // namespace

u32 creature_water_test2(u8* c, engine::Vec4* p, engine::Vec4 from, f32 h, u32 keep);   // 0x6a7d0 (creature_body2.cpp)
u32 creature_body_test2(u8* c, engine::Vec4* p, u32 mask, s32 woken);                 // 0x695e0 (creature_body2.cpp)
u32 body_push2(u8* c, engine::Vec4* p);                                              // 0x67870 (creature_step2.cpp)
s32 step_report2();                                                                  // 0x67764 (creature_step2.cpp)

// @gow2 0007b6d4  into the water at p: the far value (+0x250) from the player vars' +0x28; the water test from the
// last point (+0x110) at the height (1 - the body block's +0x2c) * +0x124 - +0x134; in the water the fall is slowed
// to 0.4 of it (no faster than -64), +0x294 cleared, and the body held (0x7b568).
void passive_water_enter2(u8* o, engine::Vec4 p) {
    f(o, 0x250) = f32(*reinterpret_cast<be<f32>*>(g_0056bc90 + 0x28));
    const f32 h = std::fmaf(1.0f - f32(f(p8(w(o, 0x2b8)), 0x2c)), f32(f(o, 0x124)), -f32(f(o, 0x134)));
    if (creature_water_test2(o, &p, vec_at(o, 0x110), h, 0) == 0) return;
    f32 vy = f32(f(o, 0xe4)) * 0.4f;
    if (!(vy > -64.0f)) vy = -64.0f;
    f(o, 0xe4) = vy;
    w(o, 0x294) = 0u;
    passive_hold2(o);
}

// @gow2 0007d590  a driven goPassive's move to p: the hit volumes' 0x600000 flags pick the mask (0x28020000, else
// 0x08020000); `push`: the bodies pushed off first. Up to 3 tries: the body test, the ground probe from the last
// point (+0x110): none: `ground` and not already falling (+0x168 bit 3): +0x2d8 cleared, falling (8); found: below
// where the body test left it the point keeps its height, else `ground`: standing (1). Then the segment from the
// last point must be free (pulled 0.05 off the wall; the third hit keeps that point). Then the water, the rider's
// slot (+0x2bc +0x9c with bit 0x10: its +0xa4 and our +0x2dc cleared) while jumping (0x380); `drop` with the
// 0x4000 flags: nothing within 32 under p: the hit volumes cleared and the body airborne (0x7b590).
engine::Vec4* passive_drive_to2(engine::Vec4* out, u8* o, engine::Vec4 p, s32 push, s32 ground, s32 drop) {
    const u32 w278 = w(o, 0x278);
    const u32 qm = hit_volumes_frame_flag(p8(w(o, 0x1c0)), 0x00600000u) ? 0x28020000u : 0x08020000u;
    if (push) body_push2(o, &p);
    const u32 seg_mask = qm | (w278 & 0x4300000u) | 0x2030002u;
    for (s32 tries = 0;; ++tries) {
        creature_body_test2(o, &p, qm, 0);
        const f32 py0 = p.y;
        be<f32> dot[10];
        if (creature_ground_probe2(o, &p, vec_at(o, 0x110), qm, dot) == 0) {
            if (ground && !(u32(w(o, 0x168)) & 8)) {
                w(o, 0x2d8) = 0u;
                w(o, 0x168) = (u32(w(o, 0x168)) & 0xffff0000u) | 8u;
            }
        } else if (f32(p.y) < py0) {
            p.y = py0;
        } else if (ground) {
            w(o, 0x168) = (u32(w(o, 0x168)) & 0xffff0000u) | 1u;
        }
        CollQuery2& q = coll_query2();
        q.flags = 2;
        q._00 = 0xfe14e008u;
        q._10[1] = u32(w(o, 4));
        q.mask = seg_mask;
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
        if (tries == 2) break;
    }
    passive_water_enter2(o, p);
    if (u32(w(o, 0x168)) & 0x380) {
        u8* r = p8(w(o, 0x2bc));
        if (const u32 slot = w(r, 0x9c); slot && (u16(h16(p8(slot), 0)) & 0x10)) {
            w(r, 0xa4) = 0u;
            w(o, 0x2dc) = 0u;
        }
    }
    if (drop && hit_volumes_frame_flag(p8(w(o, 0x1c0)), 0x4000u)) {
        CollQuery2& q = coll_query2();
        q._00 = ~(u32(w(o, 0x274)) | 0x01eb1ff7u);
        q._20 = 0;
        q.mask = (u32(w(o, 0x278)) & 0x4300000u) | 0x49030042u;
        q.flags = 2;
        q._10[1] = u32(w(o, 4));
        q.report = nullptr;
        q._10[0] = 0;
        q._10[2] = 0;
        q.data = 0;
        const engine::Vec4 below{p.x, f32(p.y) - 32.0f, p.z, p.w};
        if (level_hit_segment2(u32(g_006b9ce8), p, below) == 0) {
            hit_volumes_clear2(p8(w(o, 0x1c0)));
            passive_airborne2(o);
        }
    }
    *out = p;
    return out;
}

// @gow2 0007dbdc  a goPassive moved by its move (no move, or a move whose block's +5 has bits 0x1c, goes the free
// way, 0x7f2fc): without the hit volumes' 0x08000000 flags the velocity (+0xe0) is cleared, and while jumping
// (0x380) the drive (+0x290) too. The ride (0x6eeb0, result unused), the point the drive v + g takes it to, +0x270
// -1 / +0x26c 0; the move to it pushing the bodies when the move allows (its block's +5 bit 1, none: yes) and +0x2e8
// bit 1 clear, ground states unless jumping (0x380), sliding (0x20) or +0x400; the step taken goes to the hit
// volumes' +0x10, then the body is placed there against its matrix (+0x50).
void passive_driven_move2(f32 rate, u8* o, engine::Vec4 v, engine::Vec4 g) {
    u8* hv = p8(w(o, 0x1c0));
    if (hit_volumes_frame_flag(hv) == 0) {
        for (u32 i = 0; i < 0x10; i += 4) f(o, 0xe0 + i) = 0.0f;
        if (u32(w(o, 0x168)) & 0x380)
            for (u32 i = 0; i < 0x10; i += 4) f(o, 0x290 + i) = 0.0f;
    }
    u32 allow = 2;
    if (const u32 mv = w(p8(w(o, 0x1c0)), 0xb0)) allow = p8(w(p8(mv), 0x6c))[5] & 2u;
    engine::Vec4 ride;
    creature_ride2(&ride, o, engine::Vec4{0.0f, 0.0f, 0.0f, 0.0f});
    engine::Vec4 pt;
    engine::actor_point(&pt, reinterpret_cast<engine::Actor*>(o),
                        engine::Vec4{f32(g.x) + f32(v.x), f32(v.y) + f32(g.y), f32(v.z) + f32(g.z), f32(g.w) + f32(v.w)},
                        rate);
    w(o, 0x270) = 0xffffffffu;
    w(o, 0x26c) = 0u;
    const s32 push = allow ? s32(!(u32(w(o, 0x2e8)) & 2u)) : 0;
    const u32 st = w(o, 0x168);
    const s32 ground = (st & 0x380u) || (st & 0x20u) ? 0 : s32(!(st & 0x400u));
    engine::Vec4 q;
    passive_drive_to2(&q, o, pt, push, ground, 1);
    u8* d = p8(u32(w(o, 0x1c0)) + 0x10);
    f(d, 0xc) = f32(q.w) - f32(pt.w);
    f(d, 0) = f32(q.x) - f32(pt.x);
    f(d, 4) = f32(q.y) - f32(pt.y);
    f(d, 8) = f32(q.z) - f32(pt.z);
    const engine::Mat4 xf = *reinterpret_cast<const engine::Mat4*>(o + 0x50);
    actor_place_smooth2(rate, o, vec_at(o, 0x80), q, &xf);
}

u32 creature_ceiling_probe2(u8* c, engine::Vec4* p, engine::Vec4 from, u32 snap, u32 mask, be<f32>* dot);   // 0x6ba70 (creature2.cpp)

// @gow2 0007e2ec  a free goPassive landing with velocity v: falls instead when the hit volumes (or the body) are
// flagged 0x08000000; a fall faster than 16 times the body block's +0x3c (motion 8) or than 112 (motion 7) lands
// it hard (+0x298 cleared, standing, the brain's motion set), else it stands (0x7e168)
void passive_land2(u8* o, engine::Vec4 v) {
    if (hit_volumes_frame_flag(p8(w(o, 0x1c0)))) {
        passive_fall2(o);
        return;
    }
    const f32 vy = v.y;
    u16 motion = 8;
    if (!(-(f32(f(p8(w(o, 0x2b8)), 0x3c)) * 16.0f) > vy)) {
        motion = 7;
        if (!(vy < -112.0f)) {
            passive_stand2(o, 1);
            return;
        }
    }
    w(o, 0x298) = 0u;
    set_state(o, 1);
    u8* br = p8(w(o, 0x2bc));
    w(br, 0xd8) = 0u;
    h16(br, 0xd2) = motion;
}

// @gow2 0007e4d8  a free goPassive in the water (jumping states 0x380) at p: the ground probe from the last point
// (+0x110); on ground above the water line (+0x250 less (1 - the body block's +0x2c) * +0x124 - +0x134) it stands,
// else below where it was it keeps its height and its velocity y; then the ceiling probe
engine::Vec4* passive_float_move2(engine::Vec4* out, u8* o, engine::Vec4 p) {
    be<f32> dot[10];
    const f32 py0 = p.y;
    const f32 vy0 = f(o, 0xe4);
    if (creature_ground_probe2(o, &p, vec_at(o, 0x110), 0x08020000u, dot) != 0) {
        const f32 h = std::fmaf(1.0f - f32(f(p8(w(o, 0x2b8)), 0x2c)), f32(f(o, 0x124)), -f32(f(o, 0x134)));
        if (f32(f(o, 0x250)) - h < f32(p.y)) {
            passive_stand2(o, 1);
        } else if (f32(p.y) < py0) {
            p.y = py0;
            f(o, 0xe4) = vy0;
        }
    }
    creature_ceiling_probe2(o, &p, vec_at(o, 0x110), 0, 0x08020000u, dot);
    *out = p;
    return out;
}

// @gow2 0007e688  a free goPassive's move to p: the hit volumes' 0x600000 flags pick the mask (0x28000000, else
// 0x08000000); unless +0x2e8 bit 1 the bodies push it first. Up to 3 tries: the body test; pushed or touching while
// on its feet (no 0x30) at full weight (+0x150 1) it notes a bump (+0x148 +8 0.1, +0xc 1.111, +0x10 0, +0x16c
// 0x100000). Jumping (0x380): the water move (0x7e4d8); rising: the ceiling probe (airborne on +0x800); else the
// ground probe: found: falling/held (0x104c) below where it was keeps its place and velocity; on its feet (0x30)
// a step (+0x148 0.15, 1.176, +0x16c 0x80000); a floor flatter than 0x5434b0 that is not slippery (0x20, unless
// +0x234 > 0.95) stops it horizontally and it lands (0x104c: 0x7e2ec) or stands, else it falls. Then the segment
// from the last point must be free (pulled 0.05 off the wall; the third hit keeps that point); with no ground and
// a free segment the body goes airborne unless on its feet, jumping or 0x1000.
engine::Vec4* passive_free_move_to2(engine::Vec4* out, u8* o, engine::Vec4 p) {
    const u32 seg_low = (u32(w(o, 0x278)) & 0x4300000u) | 0x42030002u;
    const u32 qm = hit_volumes_frame_flag(p8(w(o, 0x1c0)), 0x00600000u) ? 0x28000000u : 0x08000000u;
    u32 pushed = 0;
    if (!(u32(w(o, 0x2e8)) & 2u)) pushed = body_push2(o, &p);
    const u32 seg_mask = qm | seg_low;
    for (s32 tries = 0;; ++tries) {
        const u32 bt = creature_body_test2(o, &p, qm, 0);
        bool ground_none = false;
        if (pushed | bt) {
            if (!(u32(w(o, 0x168)) & 0x30) && f32(f(o, 0x150)) == 1.0f) {
                f(o, 0x148 + 8) = 0.1f;
                f(o, 0x148 + 0xc) = 1.11111f;
                w(o, 0x148 + 0x10) = 0u;
                w(o, 0x16c) = u32(w(o, 0x16c)) | 0x100000u;
            }
        }
        if (u32(w(o, 0x168)) & 0x380) {
            engine::Vec4 q;
            passive_float_move2(&q, o, p);
            p = q;
        } else if (!(f32(f(o, 0xe4)) <= 0.0f)) {
            be<f32> dot[10];
            creature_ceiling_probe2(o, &p, vec_at(o, 0x110), 0, qm, dot);
            if (u32(w(o, 0x168)) & 0x800) passive_airborne2(o);
        } else {
            const f32 vx = f(o, 0xe0), vy = f(o, 0xe4), vz = f(o, 0xe8), vw = f(o, 0xec);
            const f32 py0 = p.y;
            be<f32> dot[10];
            if (creature_ground_probe2(o, &p, vec_at(o, 0x110), qm, dot) == 0) {
                ground_none = true;
            } else {
                const u32 st = w(o, 0x168);
                bool rest_check = true;
                if (st & 0x104c) {
                    if (f32(p.y) < py0) {
                        p.y = py0;
                        f(o, 0xe0) = vx;
                        f(o, 0xe4) = vy;
                        f(o, 0xe8) = vz;
                        f(o, 0xec) = vw;
                        rest_check = false;
                    }
                } else if (st & 0x30) {
                    f(o, 0x148) = 0.15f;
                    f(o, 0x148 + 4) = 1.176f;
                    w(o, 0x16c) = u32(w(o, 0x16c)) | 0x80000u;
                }
                if (rest_check) {
                    u32 slip = u32(w(p8(u32(w(o, 0x254)) + u32(g_00576838)), 0)) & 0x20u;
                    if (slip && f32(f(o, 0x234)) > 0.95f) slip = 0;
                    if (f32(dot[0]) > f32(g_005434b0) && !slip) {
                        f(o, 0xe0) = vx;
                        f(o, 0xe8) = vz;
                        if (u32(w(o, 0x168)) & 0x104c)
                            passive_land2(o, engine::Vec4{vx, vy, vz, vw});
                        else
                            passive_stand2(o, 1);
                    } else {
                        passive_fall2(o);
                    }
                }
            }
        }
        CollQuery2& q = coll_query2();
        q._00 = 0xfe14e008u;
        q._10[1] = u32(w(o, 4));
        q.flags = 2;
        q.mask = seg_mask;
        q.report = step_report2;
        q._10[0] = 0;
        q._10[2] = 0;
        q.data = 0;
        q._20 = 0;
        if (level_hit_segment2(u32(g_006b9ce8), vec_at(o, 0x110), p) == 0) {
            if (ground_none) {
                const u32 st = w(o, 0x168);
                if (!(st & 0x30) && !(st & 0x380) && !(st & 0x1000)) passive_airborne2(o);
            }
            break;
        }
        const CollHit2& h = coll_hit2();
        p.y = std::fmaf(f32(h.normal.y), 0.05f, f32(h.point.y));
        p.z = std::fmaf(f32(h.normal.z), 0.05f, f32(h.point.z));
        p.w = std::fmaf(f32(h.normal.w), 0.05f, f32(h.point.w));
        p.x = std::fmaf(f32(h.normal.x), 0.05f, f32(h.point.x));
        pushed = 0;
        if (tries == 2) break;
    }
    *out = p;
    return out;
}

// @gow2 0007ed70  a free goPassive's velocity and the point it moves to. Standing or on its feet (+0x168 bits 0/1,
// 0x30, 0x800) the drive x (+0x290) is cleared; +0x294 always. The impulse (+0xf0) joins the velocity (+0xe0).
// Unless falling/held (0x104c) the drive is cleared and: on its feet the velocity stops; in the air it drags
// (0x6372c, the body block's +0x20); in the water (0x380) its speed is capped at 48 * clamp((100 - g_005434a8) /
// 100, 0.01, 1) and drained by g_005434a8 * pi * 4 / 3 * (body +0x24)^3 * +0x34 * rate^2, rising by
// +0x34 * 50 * rate * 16. Then gravity: off the ground (no 0x40 / 0x30), not standing (bit 0) nor under a ceiling
// (0x800): -16 * +0x34 * 50 * rate (no faster than -16 * the body's +0x38) unless `still`; standing: `still` when
// not pushed (+0x16c 0x200000), unmoved (+0x26c 0), with no velocity x/z nor drive x/y/z and no sticky floor (0x1000
// in the material's flags; none: still), and a still body has no velocity y. Last the point the drive takes it to
// (rate * +0x34): still: it stands; else +0x26c 0 / +0x270 -1 and the move there (0x7e688).
engine::Vec4* passive_free_velocity2(engine::Vec4* out, f32 rate, u8* o, engine::Vec4, engine::Vec4, engine::Vec4 v,
                                     be<u32>* still) {
    u32 st = w(o, 0x168);
    if ((st & 1) || (st & 2) || (st & 0x30) || (st & 0x800)) w(o, 0x290) = 0u;
    w(o, 0x294) = 0u;
    {
        const f32 x = f32(f(o, 0xe0)) + f32(f(o, 0xf0)), y = f32(f(o, 0xe4)) + f32(f(o, 0xf4));
        const f32 z = f32(f(o, 0xe8)) + f32(f(o, 0xf8)), ww = f32(f(o, 0xec)) + f32(f(o, 0xfc));
        f(o, 0xe0) = x;
        f(o, 0xe4) = y;
        f(o, 0xe8) = z;
        f(o, 0xec) = ww;
    }
    const f32 scale = f(p8(w(o, 0x1c0)), 0x34);
    st = w(o, 0x168);
    if (!(st & 0x104c)) {
        for (u32 i = 0; i < 0x10; i += 4) w(o, 0x290 + i) = 0u;
        st = w(o, 0x168);
        if (st & 0x30) {
            for (u32 i = 0; i < 0x10; i += 4) w(o, 0xe0 + i) = 0u;
        } else if (!(st & 0x380)) {
            engine::Vec4 d;
            foe::vel_drag(f(p8(w(o, 0x2b8)), 0x20), rate, &d, engine::Vec4{f(o, 0xe0), f(o, 0xe4), f(o, 0xe8), f(o, 0xec)});
            f(o, 0xe4) = d.y;
            f(o, 0xe0) = d.x;
            f(o, 0xe8) = d.z;
            f(o, 0xec) = d.w;
        } else {
            const f32 t = (100.0f - f32(g_005434a8)) / 100.0f;
            f32 cap;
            if (t > 0.01f && !(t < 1.0f)) {
                cap = 48.0f;
            } else {
                const f32 c = t > 0.01f ? t : 0.01f;
                cap = (c * 3.0f) * 16.0f;
            }
            f32 x = f(o, 0xe0), y = f(o, 0xe4), z = f(o, 0xe8);
            const f32 ww = f(o, 0xec);
            const f32 len = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y)));
            if (len != 0.0f) {
                const f32 inv = 1.0f / len;
                z = z * inv;
                x = x * inv;
                y = y * inv;
            }
            if (!(cap < len)) cap = len;
            const f32 nz = cap * z, nx = cap * x, ny = cap * y, nw = cap * ww;
            f(o, 0xe8) = nz;
            f(o, 0xe0) = nx;
            f(o, 0xe4) = ny;
            f(o, 0xec) = nw;
            const f32 g = g_005434a8;
            f32 k = libm::powf(f(p8(w(o, 0x2b8)), 0x24), 3.0f);
            k = ((k * 3.14159274f) * 4.0f) / 3.0f;
            const f32 m = scale * (rate * rate);
            const f32 rw = std::fmaf(-((g * nw) * k), m, nw);
            const f32 rx = std::fmaf(-((g * nx) * k), m, nx);
            const f32 ry = std::fmaf(-((g * ny) * k), m, ny);
            const f32 rz = std::fmaf(-((g * nz) * k), m, nz);
            f(o, 0xec) = rw;
            f(o, 0xe0) = rx;
            f(o, 0xe4) = ry;
            f(o, 0xe8) = rz;
            f(o, 0xe4) = std::fmaf(rate * (scale * f32(g_005434a4)), 16.0f, ry);
        }
        st = w(o, 0x168);
    }
    if (!(st & 0x40) && !(st & 0x30)) {
        bool fall = true;
        if ((st & 1) || (st & 0x800)) {
            u32 s = 0;
            if (!(u32(w(o, 0x16c)) & 0x200000u) && u32(w(o, 0x26c)) == 0 && f32(f(o, 0xe0)) == 0.0f &&
                f32(f(o, 0xe8)) == 0.0f && f32(v.x) == 0.0f && f32(v.y) == 0.0f && f32(v.z) == 0.0f) {
                const u32 mat = w(o, 0x254);
                s = mat ? u32(!(u32(w(p8(mat + u32(g_0057683c)), 0)) & 0x1000u)) : 1u;
            }
            *still = s;
            fall = u32(*still) == 0;
        } else if (u32(*still) != 0) {
            fall = false;
        }
        if (fall) {
            const f32 vy = std::fmaf(rate * (scale * f32(g_005434a4)), -16.0f, f32(f(o, 0xe4)));
            f(o, 0xe4) = vy;
            const f32 lim = f32(f(p8(w(o, 0x2b8)), 0x38)) * -16.0f;
            if (!(vy >= lim)) f(o, 0xe4) = lim;
        } else {
            w(o, 0xe4) = 0u;
        }
    }
    engine::actor_point(out, reinterpret_cast<engine::Actor*>(o), v, scale * rate);
    if (u32(*still) != 0) {
        passive_stand2(o, 1);
        return out;
    }
    w(o, 0x26c) = 0u;
    w(o, 0x270) = 0xffffffffu;
    engine::Vec4 q;
    passive_free_move_to2(&q, o, *out);
    *out = q;
    return out;
}

// @gow2 0007f2fc  a goPassive moved freely (no move, or one whose block's +5 has bits 0x1c): the ride (0x6eeb0,
// against minus its matrix's row 2; result unused), its velocity and the point the drive v + g takes it to
// (0x7ed70), the body placed there against its matrix (a still body keeps its position row), its joint followed
void passive_free_move2(f32 rate, u8* o, engine::Vec4 v, engine::Vec4 g) {
    engine::Vec4 ride;
    creature_ride2(&ride, o, engine::Vec4{-f32(f(o, 0x70)), -f32(f(o, 0x74)), -f32(f(o, 0x78)), 0.0f});
    const engine::Vec4 up{f(o, 0x60), f(o, 0x64), f(o, 0x68), 0.0f};
    const engine::Vec4 drive{f32(g.x) + f32(v.x), f32(g.y) + f32(v.y), f32(g.z) + f32(v.z), f32(g.w) + f32(v.w)};
    be<u32> still;
    still = 0u;
    engine::Vec4 to;
    passive_free_velocity2(&to, rate, o, ride, up, drive, &still);
    const engine::Vec4 from = vec_at(o, 0x80);
    const engine::Mat4 xf = *reinterpret_cast<const engine::Mat4*>(o + 0x50);
    actor_place_smooth2(rate, o, from, to, &xf);
    if (u32(still) != 0) {
        f(o, 0x80) = from.x;
        f(o, 0x8c) = from.w;
        f(o, 0x84) = from.y;
        f(o, 0x88) = from.z;
    }
    foe::phys_actor_follow_joint(reinterpret_cast<engine::PhysActor*>(o));
}

}  // namespace gowc::game
