// SuperMedo God of War Collection PC - decompiled GOW2: the "Player" behaviour (Kratos). The hero instance's HFSM
// makes a Player (0x1d0 bytes from the "hfsmPlayer" dyna pool, vtable 0x512840): a listener that owns the hero
// creature and the pad brain that drives it, and five states. GOW1's is src/gow1/game/player.cpp (0x200 bytes,
// player_create 0xe03d0 / player_enter 0xe0494 / player_bind 0x7b2c8); GOW2's listener is 0x30 bytes shorter
// and its creature comes from GOW2's own actor code (src/gow2/game/creature2.cpp).
#include <cstdlib>
#include <cstdio>
#include <bit>
#include <cmath>
#include <cstring>
#include <strings.h>
#include <utility>
#include <string>
#include <cctype>
#include <vector>

#include "gow1/game/actor.h"
#include "gow2/engine/coll2.h"
#include "gow1/engine/object.h"
#include "gow1/engine/instance.h"
#include "gow1/engine/model.h"
#include "gow1/render/video.h"
#include "gow1/engine/c13_part.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/name_hash.h"
#include "gow1/game/hfsm.h"
#include "gow1/game/listener.h"
#include "engine/game/watched_xform.h"
#include "engine/game/hero_water_fx.h"
#include "gow1/game/player.h"
#include "gow1/fx/particle_iter.h"
#include "gow1/engine/util_rng.h"
#include "gow1/rope/creature.h"
#include "gow1/foe/fight_grid.h"
#include "gow1/mem/heap.h"
#include "gow2/engine/dyna_desc.h"
#include "gow2/game/follow_cam2.h"
#include "platform/harness/harness.h"
#include "sdk/cxxrt.h"

extern "C" {
extern gowc::be<gowc::u32> g_00576838;      // the surface flag table's offset (added to a material) (herolog3)
extern gowc::be<gowc::f32> g_00575268;   // the script time (b192 joints dump)
extern int g_gowc_watch_fired2;   // (test aid, script_handlers2.cpp)
// (PC test aid: an lldb breakpoint here sets write watchpoints on the two places)
__attribute__((noinline)) void gowc_watch_arm2(void* node50, void* actor80) {
    std::fprintf(stderr, "watcharm node50 %p actor80 %p\n", node50, actor80);
}
extern gowc::be<gowc::u32> g_006b9ce8;   // the default collision level (test aid)
extern gowc::u8 g_0058ccc0[];             // the "Player" behaviour type object: +4 its "hfsmPlayer" dyna descriptor
extern gowc::u8 g_0058ba78[];             // the pad brain's dyna descriptor
extern gowc::u8 g_005775b8[0x3b4];        // the hero state (hero_stats2.cpp): +0xa0 its flags, +0x3b0 the hero's listener
extern gowc::be<gowc::u32> g_pad_channels2;   // 0x577aa4 the player's channel set (player_controls2.cpp)
extern gowc::be<gowc::u32> g_00576790;    // the "GBL_Global" block: +0 a self-relative offset (top 20 bits) to the
                                          // hero's stats (s16 +0: his health)

// not decompiled yet (GOW2)
// the player frame's steps (all take the player's listener)

extern gowc::be<gowc::s32> g_00577de8;     // the game flow's state (GOW1 0x53b080)
extern gowc::be<gowc::u32> g_00577e70;     // set: the player steps in any state (GOW1 0x53b084)
extern gowc::be<gowc::u32> g_005761f4;     // the game object (game_init.cpp)
extern gowc::be<gowc::u32> g_0057677c;     // an unlock switch (hero_stats2.cpp)
extern gowc::be<gowc::u32> g_00576758;     // set: no control turn on a camera change (follow_cam2.cpp)
extern gowc::be<gowc::u32> g_007f43a4;     // the hero camera (+0xc8 the point it looks at)
extern gowc::be<gowc::f32> g_0056baec;     // the frame's step in seconds
extern gowc::be<gowc::u32> g_00577518;   // the object handle table (12-byte entries from +8: handle, instance, object)
extern gowc::be<gowc::u32> g_00577968;   // the player
extern gowc::u8 g_0058d7cc[];              // a magic's state: +8 its three instances (0 none)
extern gowc::be<gowc::u32> g_00576730;     // a tweak block (+4: the hero level row)
extern gowc::be<gowc::u32> g_0057685c;   // the material's "MaterialFX" offset (level_queue2.cpp)
extern gowc::be<gowc::f32> g_0056baf0;   // the frame step (60ths)
extern gowc::be<gowc::f32> g_0056bafc[]; // the time-scale groups' rates

void effects_slot7_clear2(gowc::u8*);   // vslots_hi2.cpp
}

namespace gowc::foe {   // src/engine/game/hfsm_shared.cpp
void enemy1_exit_none(engine::HfsmState*, engine::HfsmState*, engine::Hfsm*, engine::HfsmMsg*);              // 0x3b1aec
void enemy1_data_child_exit(engine::HfsmState*, engine::HfsmState*, engine::Hfsm*, engine::HfsmMsg*);        // 0x3b1af0
}  // namespace gowc::foe
namespace gowc::game {
void hero_blend_3a4_start2();   // 0x8a40c (vslots_b173.cpp)
void hero_blend_3a4_stop2();    // 0x8a3d4 (vslots_b173.cpp)
void golden_arm_instances_make2();   // 0x10f140 (hero_stats2.cpp)
void reactive_obj_move_stop2(u8* o, u32 set);   // 0x989d8 (reactive2.cpp)
void held_object_drop2(u32 owner);                 // 0x140068 (hero_stats2.cpp)
void lightning_state_set2(u32 on);                 // 0x10ebc4 (hero_stats2.cpp)
void hero_effect_off2(u8* p);                      // 0x8a48c (hero_stats2.cpp)
void record_links_free(u8* r);                     // 0x23c7a8 (src/engine/game/record_links.cpp)
void player_ctl_destruct2(void* o);                // 0x91a5c (below)
void player_ctl_delete2(void* o);                  // 0x91808 (below)
}  // namespace gowc::game
namespace gowc::engine {
void instance_def_release2(Instance* in);          // 0x24ea98 (instance_put2.cpp)
extern const BehaviourVt k_behaviour_base_vt2;     // 0x5122c8 (chest2.cpp)
}  // namespace gowc::engine
namespace gowc::game { gowc::f32 player_damage_rate2(gowc::u8* self, gowc::u32 plain); }   // 0x8de28 (enemy_block2.cpp)
namespace gowc::game { gowc::u32 script_instance_end2(gowc::engine::Instance* in); }   // 0x20e44 (script_spawn2.cpp)
namespace gowc::game { void script_test_command2(const char* cmd); }   // (PC test aid, script_handlers2.cpp)
namespace gowc::game { bool g_warp_rearm2 = false; }   // (PC test aid: set at a GOWC_START_LEVEL start point, script_spawn2.cpp)
namespace gowc::game { extern char g_b196_sethp_name[32]; extern gowc::f32 g_b196_sethp; }   // (PC test aid, b196: "sethp", creature_update2.cpp)
namespace gowc::game {
// PC harness (no PS3 counterpart): runtime debug variables and queued hero warp from hero_warp.
namespace {
harness::Var g_var_god("god", "GOWC_GOD", "keep the hero's health up");
harness::Var g_var_magic("magic", "GOWC_MAGIC", "keep the hero's magic full");
harness::Var g_var_herolog("hero_log", "GOWC_HEROLOG", "print hero debug log every N player frames (0: off)");
const bool g_var_herolog_env = [] {
    // PC harness (no PS3 counterpart): match old GOWC_HEROLOG atoi parsing (non-numeric -> 0 / off).
    if (const char* s = std::getenv("GOWC_HEROLOG"); s && *s) g_var_herolog.set(std::atoi(s));
    return true;
}();
struct HarnessWarp2 {
    bool pending = false;
    bool has_facing = false;
    f32 x = 0.0f, y = 0.0f, z = 0.0f;
    f32 fx = 0.0f, fz = 0.0f;
};
HarnessWarp2 g_harness_warp2;
}  // namespace
void hero_warp_queue2(f32 x, f32 y, f32 z, bool has_facing, f32 fx, f32 fz) {
    g_harness_warp2 = {true, has_facing, x, y, z, fx, fz};
}
void hero_warp_clear2() { g_harness_warp2.pending = false; }
}  // namespace gowc::game
namespace gowc::game {
void player_context2(u8* p);   // 0x92838 (player_steps2.cpp)
void group_link_set2(u8* l, u8* g);   // 0xe194c (creature2.cpp)
void player_trail2(u8* p);   // 0x94694 (player_trail2.cpp)
void rage_frame2(u8* p);   // 0x8bcdc (rage_titans2.cpp)
void player_hud2(u8* p);   // 0x908cc (player_hud2.cpp)
void pc_cheats_frame2(u8* p);   // PC feature (request #13; hero_stats2.cpp)
void hit_volumes_set2(f32 t, void* hv, u8* set, u32 now);   // 0xec2e0 (reactive2.cpp)
void hit_volumes_set_named2(u8* hv, u32 hash, s32 now);   // 0xec450 (reactive2.cpp)

// @gow2 0008cb94  messages 0x3fb / 0x40a: the creature's hit volumes (+0x1c0) switched to the set named `hash`
void player_hit_set2(void* ctl, u32 hash, s32 now) {
    u8* c = ptr<u8>(u32(*reinterpret_cast<be<u32>*>(static_cast<u8*>(ctl) + 4)));
    hit_volumes_set_named2(ptr<u8>(u32(*reinterpret_cast<be<u32>*>(c + 0x1c0))), hash, now);
}

// @gow2 0008c9cc  message 0x430: the creature's (+4) controller (vt slot 14) gets +0x14 bit 8 set (`on`) or cleared
void player_ctl_flag8_2(void* ctl, s32 on) {
    u8* c = ptr<u8>(u32(*reinterpret_cast<be<u32>*>(static_cast<u8*>(ctl) + 4)));
    u8* x = engine::vcall<u8*>(c, 14);
    auto& f = *reinterpret_cast<be<u32>*>(x + 0x14);
    f = on ? (u32(f) | 8u) : (u32(f) & ~8u);
}
engine::HfsmState* player_idle_handle(engine::HfsmState*, engine::Hfsm*, engine::HfsmMsg*);                  // 0x3b1e5c
}  // namespace gowc::game

namespace gowc::engine {
void instance_activate_class2(Instance* in, u32 cls);   // 0x24cd00 (instance2.cpp)
void instance_attach2(Instance* in, Instance* child, s32 joint);   // 0x24caa0 (instance2.cpp)
void obj_deactivate_destroy(bep<ObjHdr>* h);   // 0xdf654 (src/gow1/engine/small_engine_b.cpp)
f32 obj_time_rate2(ObjHdr* o, s32 group);   // 0x24be88 (class3_track2.cpp)
void c13_part_release2(C13Part* o);         // 0x28bfec (c13_frame2.cpp)
void c26_obj_stop2(u8* o);                  // 0x2a4280 (c26_server2.cpp)
void c26_obj_play2(void* emitter, u32 sound);              // 0x2a3f68 (c26_server2.cpp)
void c26_obj_play_named2(void* emitter, const char* name); // 0x2a40a0 (c26_server2.cpp)
void* find_named_hash2(u32 hash, u8* level);               // 0x232f44 (named_find.cpp)
void model_update(Model* m, u64 stamp);                    // 0x25881c (gow2/engine/model.cpp)
void message_post2(ObjClass* sys, void* instance, const void* msg);   // 0x2347b4 (post_office.cpp)
s32 hfsm2_timer_start(Hfsm* h, u32 ms);                   // 0x22ce8c (post_office.cpp)
void instance_deactivate_class(Instance* in, u32 cls);   // 0x24cb80 (GOW1 instance.cpp)
void c26_def_init_empty2(void* p);                         // 0x2a45d0 (c26_server2.cpp)
Instance* instance_from_name2(const char* name);           // 0x24ee58 (instance2.cpp)
void* instance_cache_find_named2(const char* name);   // 0x24dc54 (instance2.cpp)
std::vector<std::pair<u32, u32>>& instance_log2();    // (PC test aid, instance2.cpp)
void instance_set_time_group2(Instance* in, s16 group);    // 0x24c484 (instance2.cpp)
void* find_named2(const char* name, u8* level);            // 0x23301c (named_find.cpp)
void c26_def_init2(void* p, f32 a, f32 b, u8 kind);        // 0x2a4878 (c26_server2.cpp)
void trail_def_init2(u8* o, const u8* src, s32 n, u32 flags);   // 0x23c97c (trail2.cpp)
void emitter_set_98(u8* e, s32 v);                         // 0x2a3674 (sound_set.cpp)
}  // namespace gowc::engine

namespace gowc::game {
// src/gow2/game/creature_fx2.cpp
void creature_land_fx2(u8* entry, u8* c, u32 set, engine::Vec4 pos, engine::Vec4 up);   // 0xba32c
void creature_material_sound2(u8* c, s32 kind, s32 second);                             // 0xb9c7c
void creature_named_sound2(u8* c);                                                      // 0xb9d80
u8* camera_volume_set2();                                                               // 0x56464
void hero_ledge_land2(u8* effects, u8* c);                                              // 0xdf224
// creature2.cpp
void* creature_alloc2(u8* level);                                                    // 0x9b938
void creature_construct2(u8* c, engine::Obj* owner, u8* tmpl, void* brain, u32 player);   // 0x9f120
void creature_movement_setup2(f32 scale, f32 shadow, u8* c, u32 flags);                   // 0x9ce74
u8* actor_make_body2(engine::Instance* in, u8* src);                                 // 0x64574
s32 model_find_joint2(engine::Model* m, u32 hash);                                     // 0x256c6c
void instance_wake_parts2(engine::Instance* in, u32 all);                            // 0x626c4
void actor_wake_tree2(u8* a);                                                        // 0x65eac
void game_flow_death2();   // 0xb6014 (game_flow2.cpp)
void hero_stats_start2(u8* p);                                                       // 0x8e9dc (hero_stats2.cpp)
void hit_volumes_clear2(u8* hv);                                                     // 0xe56a0 (creature2.cpp)
u8* screen_obj2();                                                                    // 0x11f528 (camera_object2.cpp)
void anim_ctl_reset2(u8* ac);                                                        // 0xcf5a4 (creature2.cpp)
void hit_volumes_reset2(u8* hv);                                                     // 0xe5704 (creature2.cpp)
void group_link_reset2(u8* l);                                                       // 0xe19cc (creature2.cpp)
void actor_untie2(u8* a);                                                            // 0x6226c (creature2.cpp)
void player_commands2(u8* p);                                                        // 0x8aa10 (player_steps2.cpp)
void player_stick_shake2(u8* p);                                                     // 0x89644 (player_steps2.cpp)
void player_low_health2(u8* p);                                                      // 0x8b31c (player_steps2.cpp)
void player_step_1136d8_2(u8* p);                                                    // 0x8bcb8 (player_steps2.cpp)
void player_targets2(u8* p);                                                         // 0x95d44 (player_steps2.cpp)
void player_weapon_step2(u8* p);                                                     // 0x8b794 (hero_stats2.cpp)
void player_hit_counter2(u8* p);                                                     // 0x8fd58 (player_steps2.cpp)

namespace {
using engine::Hfsm;
using engine::HfsmMsg;
using engine::HfsmState;

template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }

// the world's (class 0x16) current level: its +0x9c is the heap the dyna pools are kept for
u8* world_current_level() {
    engine::ObjClass* w = engine::obj_class_by_index(0x16);
    return ptr<u8>(w->vt->slot_48(w));
}
using VFn = void (*)();
engine::ObjClass* class_of(const void* o) {
    return engine::obj_class_by_index(u16(*reinterpret_cast<const be<u16>*>(static_cast<const u8*>(o) + 2)));
}

}  // namespace

// the model's longest bones (GOW1 orb::BoneWeights 0xa0 bytes): GOW2 keeps the largest squared length too
struct BoneWeights2 {
    be<f32> length[32];   // 0x00 sorted, longest first; divided by their sum in the end
    be<f32> max_sq;       // 0x80 the largest squared length seen (its owner clears it)
    u8 joint[32];         // 0x84
};
GOWC_SIZE(BoneWeights2, 0xa4);

// @gow2 000c6ab4  (GOW1 orb::model_bone_weights 0xb2c84) every bone but the root, "zeroJoint", "synchJoint" and
// "linkJoint" sorted by its local offset's length into 32 slots (which start at 1); the slots end up divided by the
// sum of the lengths put in minus the ones pushed out (all zero when that is not above 0)
// @lib gow2 0036ade0 memcpy @lib gow2 00376e44 memset
void model_bone_weights2(engine::Model* m, BoneWeights2* out) {
    if (!m) return;
    const be<u32>* ids = m->def->joint_ids.get();
    for (int i = 0; i < 32; ++i) out->length[i] = 1.0f;
    if (u16(m->num_joints) != 0) {
        f32 total = 0.0f;
        for (u32 j = 0; j < u32(u16(m->num_joints)); ++j) {
            if (ids[j] == engine::name_hash("zeroJoint", 0) || ids[j] == engine::name_hash("synchJoint", 0) ||
                ids[j] == engine::name_hash("linkJoint", 0))
                continue;
            const s32 parent = s16(m->joints.get()[j].parent);
            if (parent <= 0 || s32(u32(u16(m->num_joints))) <= parent) continue;
            const engine::Mat4& lm = m->local_joints.get()[j];
            const f32 x = lm.m[12], y = lm.m[13], z = lm.m[14];
            const f32 sq = std::fma(z, z, std::fma(x, x, y * y));
            const f32 len = std::sqrt(sq);
            if (f32(out->max_sq) < sq) out->max_sq = sq;
            for (u32 i = 0; i < 32; ++i) {
                if (f32(out->length[i]) >= len) continue;
                total = (len + total) - f32(out->length[31]);
                const u32 n = 31 - i;
                u8 tmp[0x80];
                std::memcpy(tmp, &out->length[i], n * 4);
                std::memcpy(&out->length[i + 1], tmp, n * 4);
                std::memcpy(tmp, &out->joint[i], n);
                std::memcpy(&out->joint[i + 1], tmp, n);
                out->length[i] = len;
                out->joint[i] = u8(j);
                break;
            }
        }
        if (total > 0.0f) {
            for (int i = 0; i < 32; ++i) out->length[i] = f32(out->length[i]) / total;
            return;
        }
    }
    std::memset(out, 0, 0x80);
}

// the Player's listener (vtable 0x511d00 over the listener base 0x5113c8; GOW1 PlayerCtl 0x1c4 bytes)
struct PlayerCtl2 {
    bep<const void> vt;           // 0x000
    bep<void> creature;           // 0x004 the hero creature (creature2.cpp)
    be<u32> _08;                  // 0x008 the player's channel set (g_pad_channels2) when bound
    u8 _0c[0x28];                 // 0x00c
    be<u32> _34;                  // 0x034 a self-relative offset of the creature's +0x3ac block (+0x54), as a pointer
    bep<engine::Obj> body;        // 0x038 a class 26 node (flags 0x400)
    be<u32> _3c, _40;             // 0x03c 0
    bep<engine::Instance> target; // 0x044 the "goTargetLK" instance (deactivated)
    be<u32> target_off;           // 0x048 1
    be<u32> _4c, _50;             // 0x04c 0
    u8 _54[0x10];                 // 0x054
    WatchedXform xform;           // 0x064 the hero's fight grid; the creature's +0x1c4 object points at it (+8)
    BoneWeights2 bones;           // 0x0dc the model's bone lengths; the constructor clears bones.max_sq
    u8 _180[0xc];                 // 0x180
    bep<void> trail;              // 0x18c the "MAT_swordtrail" class-25 object (0x8c bytes, heap)
    bep<void> trail_made;         // 0x190 what its class made of it (-8), or 0
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(PlayerCtl2, body, 0x38);
GOWC_OFFSET(PlayerCtl2, xform, 0x64);
GOWC_OFFSET(PlayerCtl2, bones, 0xdc);
GOWC_OFFSET(PlayerCtl2, trail, 0x18c);
#pragma clang diagnostic pop
GOWC_SIZE(PlayerCtl2, 0x194);

struct Player2 : engine::Behaviour {
    PlayerCtl2 ctl;                  // 0x004
    HfsmState root;                  // 0x198
    PlayerMoveState move;            // 0x19c
    PlayerIdleState idle;            // 0x1b0
    PlayerState1ec s1bc;             // 0x1bc
    engine::HfsmChildState s1c8;     // 0x1c8
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(Player2, root, 0x198);
GOWC_OFFSET(Player2, idle, 0x1b0);
GOWC_OFFSET(Player2, s1c8, 0x1c8);
#pragma clang diagnostic pop
GOWC_SIZE(Player2, 0x1d0);

// @gow2 00096750  (GOW1 player_grid_place 0x7a094) the hero's fight grid (+0x64) placed where he stands, unless he
// dangles or flies (creature state +0x168 bits 0x104c or 0x4000): on the joint he stands on (+0x26c's model, joint
// +0x270), upright at his position (+0x80), climbing / swimming (0x20 / 0x10) along the wall normal (+0x240, made unit
// length in GOW2; as row 1, row 2 the cross of rows 0 and 1) with the centre raised to his middle (slot 24 x8), or
// with state 0x800 his frame (+0x50) as it is, raised along its row 1 by the middle x16
void player_grid_place2(PlayerCtl2* pc) {
    u8* c = static_cast<u8*>(pc->creature.get());
    const u32 st0 = at<be<u32>>(c, 0x168);
    if ((st0 & 0x104c) || (st0 & 0x4000)) return;
    alignas(16) engine::Mat4 jl;
    const engine::Mat4* joint = nullptr;
    if (const u32 n = at<be<u32>>(c, 0x26c)) {
        if (auto* m = ptr<engine::Model>(u32(at<be<u32>>(ptr<u8>(n), 0xfc)))) {
            const s32 j = at<be<s32>>(c, 0x270);
            if (u64(m->stamp) != u64(engine::g_xform_stamp)) engine::model_update(m, engine::g_xform_stamp);
            jl = m->world_joints.get()[j];
            joint = &jl;
        }
    }
    engine::Mat4 b;
    const u32 st = at<be<u32>>(c, 0x168);
    auto set = [&b](const f32 (&v)[16]) {
        for (int i = 0; i < 16; ++i) b.m[i] = v[i];
    };
    if ((st & 0x20) || (st & 0x10)) {
        f32 nx = at<be<f32>>(c, 0x240), ny = at<be<f32>>(c, 0x244), nz = at<be<f32>>(c, 0x248);
        const f32 nw = at<be<f32>>(c, 0x24c);
        const f32 len = std::sqrt(std::fmaf(nz, nz, std::fmaf(nx, nx, ny * ny)));
        if (len != 0.0f) {
            const f32 k = 1.0f / len;
            nz = nz * k;
            nx = nx * k;
            ny = ny * k;
        }
        const f32 y0 = ny * 0.0f, x0 = nx * 0.0f;
        const f32 px = f32(at<be<f32>>(c, 0x80)) + 0.0f, pw = f32(at<be<f32>>(c, 0x8c)) + 0.0f;
        const f32 pz = f32(at<be<f32>>(c, 0x88)) + 0.0f, py = at<be<f32>>(c, 0x84);
        const f32 r0x = y0 - nz, r0y = std::fmaf(nz, 0.0f, -x0), r0z = nx - y0;   // row 0
        const f32 h = engine::vcall<f32>(c, 24);
        const f32 r2x = std::fmaf(r0y, nz, -(ny * r0z));   // row 2 = row 0 x row 1
        const f32 r2y = std::fmaf(nx, r0z, -(r0x * nz));
        const f32 r2z = std::fmaf(ny, r0x, -(nx * r0y));
        const f32 v[16] = {r0x, r0y, r0z, 0.0f, nx, ny, nz, nw, r2x, r2y, r2z, 0.0f, px, std::fmaf(h, 8.0f, py), pz, pw};
        set(v);
    } else if (st & 0x800) {
        f32 m[16];
        for (int i = 0; i < 16; ++i) m[i] = at<be<f32>>(c, 0x50 + 4 * i);
        const f32 h = engine::vcall<f32>(c, 24) * 16.0f;
        const f32 v[16] = {1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f,
                           std::fmaf(h, m[4], m[12]), std::fmaf(h, m[5], m[13]), std::fmaf(h, m[6], m[14]),
                           std::fmaf(m[7], h, m[15])};
        set(v);
    } else {
        const f32 v[16] = {1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f,
                           at<be<f32>>(c, 0x80), at<be<f32>>(c, 0x84), at<be<f32>>(c, 0x88), at<be<f32>>(c, 0x8c)};
        set(v);
    }
    foe::grid_place(&pc->xform, joint, b);
}

void pad_channels_hold_reset2(u8* p);                       // 0x97218 (follow_cam2.cpp)
void player_controls_turn2(void* set, f32 a, const u8* mat);  // 0x97548 (player_controls2.cpp)

// @gow2 000923d8  (GOW1 player_frame's pad part) the pad channels (+8) get the ground's up (creature slot 4; straight
// up while the creature is on a rope / in state 1 or 0x800) at +0xb8 and where the hero is at +0xc8 (his instance's
// world position; with state 0x800 raised by +0x124, while climbing (0x20) moved back along his facing (+0x70) by
// +0x120 / 2 and up by +0x124 / 2), then they run their frame (slot 2). When he has just switched between climbing
// (0x20) and state 0x800 (the game flags 0x577658 keep last frame's: 0x80 climbing, 0x100 state 0x800), the channels'
// hold is reset (0x97218) before their frame and the controls' turn after it, and the up is turned over unless the
// pad's +0x118 is set; the flags then take this frame's state
void player_pad_frame2(PlayerCtl2* pc) {
    u8* c = static_cast<u8*>(pc->creature.get());
    u8* pad = ptr<u8>(u32(at<be<u32>>(reinterpret_cast<u8*>(pc), 8)));
    auto world = [c]() -> const be<f32>* {
        u8* in = ptr<u8>(u32(at<be<u32>>(c, 4)));
        const be<f32>* n = &at<be<f32>>(in, 0x20);
        if (s16(at<be<s16>>(in, 0x60)) != -1) {
            if (u64(at<be<u64>>(in, 0x68)) != u64(engine::g_xform_stamp))
                engine::node_update_world(reinterpret_cast<engine::WorldNode*>(in), engine::g_xform_stamp);
            n = &at<be<f32>>(in, 0x70);
        }
        return n;
    };
    f32 px, py, pz, pw;
    const u32 st = at<be<u32>>(c, 0x168);
    if (st & 0x800) {
        const be<f32>* n = world();
        pw = f32(n[15]) + 0.0f;
        px = f32(n[12]) + 0.0f;
        py = f32(at<be<f32>>(c, 0x124)) + f32(n[13]);
        pz = f32(n[14]) + 0.0f;
    } else if (st & 0x20) {
        const be<f32>* n = world();
        const f32 back = at<be<f32>>(c, 0x120);
        pw = (f32(n[15]) + 0.0f) - back * f32(at<be<f32>>(c, 0x7c)) * 0.5f;
        px = (f32(n[12]) + 0.0f) - back * f32(at<be<f32>>(c, 0x70)) * 0.5f;
        py = std::fmaf(at<be<f32>>(c, 0x124), 0.5f, n[13]) - back * f32(at<be<f32>>(c, 0x74)) * 0.5f;
        pz = (f32(n[14]) + 0.0f) - back * f32(at<be<f32>>(c, 0x78)) * 0.5f;
    } else {
        const be<f32>* n = world();
        px = n[12];
        pw = n[15];
        pz = n[14];
        py = n[13];
    }
    engine::Vec4 up;
    const u32 st2 = at<be<u32>>(c, 0x168);
    if ((st2 & 1) || (st2 & 0x800)) {
        up.x = 0.0f;
        up.y = 1.0f;
        up.z = 0.0f;
        up.w = 0.0f;
    } else {
        using UpFn = void (*)(engine::Vec4*, u8*);
        reinterpret_cast<UpFn>(ptr<void (*const)()>(u32(at<be<u32>>(c, 0)))[4])(&up, c);
    }
    be<u32>& hf = at<be<u32>>(g_005775b8, 0xa0);
    const bool changed = ((u32(hf) & 0x80) && (u32(at<be<u32>>(c, 0x168)) & 0x800)) ||
                         ((u32(hf) & 0x100) && (u32(at<be<u32>>(c, 0x168)) & 0x20));
    const bool flip = changed && u32(at<be<u32>>(pad, 0x118)) == 0;
    at<be<f32>>(pad, 0xb8) = flip ? -f32(up.x) : f32(up.x);
    at<be<f32>>(pad, 0xbc) = flip ? -f32(up.y) : f32(up.y);
    at<be<f32>>(pad, 0xc0) = flip ? -f32(up.z) : f32(up.z);
    at<be<f32>>(pad, 0xc4) = flip ? -f32(up.w) : f32(up.w);
    at<be<f32>>(pad, 0xc8) = px;
    at<be<f32>>(pad, 0xcc) = py;
    at<be<f32>>(pad, 0xd0) = pz;
    at<be<f32>>(pad, 0xd4) = pw;
    if (changed) {
        pad_channels_hold_reset2(pad);
        engine::vcall<void>(pad, 2);
        player_controls_turn2(pad, 0.0f, nullptr);
    } else {
        engine::vcall<void>(pad, 2);
    }
    if (u32(at<be<u32>>(c, 0x168)) & 0x20) hf = u32(hf) | 0x80u;
    else hf = u32(hf) & ~0x80u;
    if (u32(at<be<u32>>(c, 0x168)) & 0x800) hf = u32(hf) | 0x100u;
    else hf = u32(hf) & ~0x100u;
}

void game_play_sound2(void* gv, s32 slot, const char* sound);   // 0x320c4 (game_object2.cpp)

// @gow2 0008b0b0  magic `kind` (1-based bit of the hero state's +0x54 owned magic) picked: its sound when it was not
// the one picked already (+0x93 takes it), SND_SELECT_NULL when the hero lacks it; the hero flags get 0x20
void player_magic_pick2(u32 kind, const char* sound) {
    u8* h = g_005775b8;
    void* game = ptr<void>(u32(g_005761f4));
    if ((1u << ((kind - 1) & 0x3f)) & u32(at<be<u32>>(h, 0x54))) {
        if (h[0x93] != kind) {
            game_play_sound2(game, 0, sound);
            h[0x93] = u8(kind);
        }
    } else {
        game_play_sound2(game, 0, "SND_SELECT_NULL");
    }
    at<be<u32>>(h, 0xa0) = u32(at<be<u32>>(h, 0xa0)) | 0x20u;
}

// @gow2 0008b170  (GOW1 player_magic_select) the d-pad's newly pressed buttons (pad +0x18 & ~+0x20) pick a magic:
// 0x8000 wind (3), 0x10000 lightning (2; 1 while the 0x57677c switch is on, or the hero owns kind 1 but not kind 2),
// 0x40000 earth (6), 0x20000 medusa (0x10). While the creature is in state 0x4000 only wind can be held (picked when
// owned and not already), and the other buttons give SND_SELECT_NULL. Nothing while the camera turn is held or the
// hero flags have 8
void player_magic_select2(PlayerCtl2* pc) {
    u8* h = g_005775b8;
    if (static const bool ml = std::getenv("GOWC_MAGICLOG") != nullptr; ml) {   // (test log, b196: the pick input)
        u8* pd = ptr<u8>(u32(at<be<u32>>(reinterpret_cast<u8*>(pc), 8)));
        if (const u64 nb = u64(at<be<u64>>(pd, 0x18)) & ~u64(at<be<u64>>(pd, 0x20)))
            std::fprintf(stderr, "[magic] pressed %08x%08x pick %u own %08x magic %.1f flags %08x cam %u st %08x\n",
                         u32(nb >> 32), u32(nb), u32(h[0x93]), u32(at<be<u32>>(h, 0x54)), f32(at<be<f32>>(h, 0x60)),
                         u32(at<be<u32>>(h, 0xa0)), u32(g_00576758), u32(at<be<u32>>(static_cast<u8*>(pc->creature.get()), 0x168)));
    }
    if (u32(g_00576758) != 0 || (u32(at<be<u32>>(h, 0xa0)) & 8)) return;
    u8* c = static_cast<u8*>(pc->creature.get());
    u8* pad = ptr<u8>(u32(at<be<u32>>(reinterpret_cast<u8*>(pc), 8)));
    auto pressed = [pad]() { return u32(u64(at<be<u64>>(pad, 0x18)) & ~u64(at<be<u64>>(pad, 0x20))); };
    if (u32(at<be<u32>>(c, 0x168)) & 0x4000) {
        if (h[0x93] != 3 && (u32(at<be<u32>>(h, 0x54)) & 4)) player_magic_pick2(3, "SND_SELECT_WIND");
        if (pressed() & 0x70000u) game_play_sound2(ptr<void>(u32(g_005761f4)), 0, "SND_SELECT_NULL");
        return;
    }
    const u32 b = pressed();
    if (b & 0x8000u) {
        player_magic_pick2(3, "SND_SELECT_WIND");
    } else if (b & 0x10000u) {
        const u32 own = at<be<u32>>(h, 0x54);
        const bool one = u32(g_0057677c) != 0 || (!(own & 2) && (own & 1));
        player_magic_pick2(one ? 1 : 2, "SND_SELECT_LIGHTNING");
    } else if (b & 0x40000u) {
        player_magic_pick2(6, "SND_SELECT_EARTH");
    } else if (b & 0x20000u) {
        player_magic_pick2(0x10, "SND_SELECT_MEDUSA");
    }
}

// @gow2 00096c00  (GOW1 player_frame 0x7a3a4) the hero's frame (the move state's message 0x64), only while the camera
// volumes are set up and the game is in play (flow state 0xb or 0xe, or g_00577e70 set). Its steps run; the hero
// camera's look point follows the instance's world position (+16 in y); the listener's +0x10 counts down and gives
// the creature's +0x36c bit 0x80 when it ran out. Unless the camera turn is held (g_00576758) or the hero state has 8,
// the creature's view block (its slot 12) takes the negated position (+0x70) and the pad's stick (+8: +0xa8..+0xb4;
// in state 0xb with the stick out, +0xd8..+0xe4 instead of the position); then its slot 2 (1 for `how` 0, else 4)
// unless its +0x16c has 0x20000. In state 0xb: the hero state's +0x60 grows by +0x6c times the creature's time rate
// (clamped to 0 and to GBL_Global's table (+4) entry of +0x87); with the creature's +0x170 <= 0, the listener's +0xc
// times the out-of-time wait: past GBL_Global +0x18 (or the creature +0x16c 0x10000) it ends (0xb6014; the hero
// state +0x58 counts it), else it counts on unless the hero state has 4 (4 is cleared). Then the rest of the steps,
// and the group link reset when its +0xc object's +0x1a8 is 0.
extern s32 g_b193_watch;   // (PC test aid, b193; creature_grab2.cpp)
s32 game_msg_lookup2(s32 id, be<u32>* first, be<u32>* kind);   // 0x30274 (game_object2.cpp)
void player_frame2(PlayerCtl2* pc, s32 how) {
    u8* p = reinterpret_cast<u8*>(pc);
    const u32 vols = u32(g_follow_vols2.state);
    if (static const bool gl = std::getenv("GOWC_GRABLOG") != nullptr; gl) {   // (PC test aid) the frames while holding
        static u32 pn = 0;
        u8* hc = static_cast<u8*>(pc->creature.get());
        if (g_b193_watch > 0 && pn++ < 400) {
            --g_b193_watch;
            std::fprintf(stderr, "pframe %u how %d vols %08x flow %d e70 %u flip %u f16c %08x st168 %08x move %x\n", pn, how, vols, s32(g_00577de8), u32(g_00577e70), u32(render::g_video.frame),
                         u32(at<be<u32>>(hc, 0x16c)), u32(at<be<u32>>(hc, 0x168)), u32(at<be<u16>>(ptr<u8>(u32(at<be<u32>>(hc, 0x3b0))), 0xd0)));
        }
    }
    if (!vols) return;
    if (!(s32(g_00577de8) == 0xb || u32(g_00577e70) != 0 || s32(g_00577de8) == 0xe)) return;
    u8* c = static_cast<u8*>(pc->creature.get());
    be<u32>& hflags = at<be<u32>>(g_005775b8, 0xa0);
    player_grid_place2(pc);
    player_pad_frame2(pc);
    u8* pad = ptr<u8>(u32(at<be<u32>>(p, 8)));
    f32 px = -f32(at<be<f32>>(c, 0x70)), py = -f32(at<be<f32>>(c, 0x74)), pz = -f32(at<be<f32>>(c, 0x78));
    const f32 sz = at<be<f32>>(pad, 0xb0), sy = at<be<f32>>(pad, 0xac), sx = at<be<f32>>(pad, 0xa8);
    const f32 sw = at<be<f32>>(pad, 0xb4);
    u32 pw = 0;
    if (s32(g_00577de8) == 0xb && sw > 0.0f) {
        pw = at<be<u32>>(pad, 0xe4);
        px = at<be<f32>>(pad, 0xd8);
        pz = at<be<f32>>(pad, 0xe0);
        py = at<be<f32>>(pad, 0xdc);
    }
    if (const u32 v = u32(g_follow_vols2.state); v && u32(at<be<u32>>(ptr<u8>(v), 0xc))) {
        if (u8* cam = ptr<u8>(u32(g_007f43a4))) {
            auto* node = ptr<engine::WorldNode>(u32(at<be<u32>>(c, 4)));
            u8* m = reinterpret_cast<u8*>(node) + 0x20;
            if (s16(at<be<u16>>(node, 0x60)) != -1) {
                if (u64(at<be<u64>>(node, 0x68)) != u64(engine::g_xform_stamp)) engine::node_update_world(node, engine::g_xform_stamp);
                m = reinterpret_cast<u8*>(node) + 0x70;
            }
            at<be<f32>>(cam, 0xc8) = f32(at<be<f32>>(m, 0x30)) + 0.0f;
            at<be<f32>>(cam, 0xcc) = f32(at<be<f32>>(m, 0x34)) + 16.0f;
            at<be<f32>>(cam, 0xd0) = f32(at<be<f32>>(m, 0x38)) + 0.0f;
            at<be<f32>>(cam, 0xd4) = f32(at<be<f32>>(m, 0x3c)) + 0.0f;
        }
    }
    const f32 left = f32(at<be<f32>>(p, 0x10)) - f32(g_0056baec);
    at<be<f32>>(p, 0x10) = left;
    be<u32>& cflags = at<be<u32>>(c, 0x36c);
    cflags = (u32(cflags) & ~0x80u) | (left <= 0.0f ? 0x80u : 0u);
    player_magic_select2(pc);
    player_targets2(p);
    player_commands2(p);
    u8* view = engine::vcall<u8*>(c, 12);
    bool step = true;   // the creature's slot 2
    if (u32(g_00576758) == 0 && !(u32(hflags) & 8)) {
        auto* vf = reinterpret_cast<be<f32>*>(view);
        vf[0] = px;
        vf[1] = py;
        vf[2] = pz;
        reinterpret_cast<be<u32>*>(view)[3] = pw;
        vf[4] = sx;
        vf[5] = sy;
        vf[6] = sz;
        vf[7] = sw;
    }
    if (u32(at<be<u32>>(c, 0x16c)) & 0x20000) step = false;
    if (step && !(u32(hflags) & 8)) engine::vcall<void>(c, 2, how == 0 ? 1u : 4u);
    {   // (PC test aid: once GOWC_WATCHARM's object fired, the hero's node +0x50 and the actor's
        // +0x80 go to gowc_watch_arm2 for lldb write watchpoints)
        static int armed = 0;
        if (!armed && g_gowc_watch_fired2) {
            armed = 1;
            gowc_watch_arm2(ptr<u8>(u32(at<be<u32>>(c, 4))) + 0x50, c + 0x80);
        }
    }
    {   // (PC test aid GOWC_HEROLOG=n: every n-th player frame the flow state, health, motion state +0x168, velocity y
        // and world position; found the flying hero with it)
        const int ev = g_var_herolog.get();
        const u32 every = ev > 0 ? u32(ev) : 0u;
        static u32 n = 0;
        if (every && n++ % every == 0) {
            u8* node = ptr<u8>(u32(at<be<u32>>(c, 4)));
            std::fprintf(stderr, "herolog %u flow %d health %.1f f16c %08x hf %x st168 %08x vy %.2f pos %.1f %.1f %.1f fwd %.3f %.3f (hero +0xe4 at %p) move %x\n", n,
                         s32(g_00577de8), f32(at<be<f32>>(c, 0x170)), u32(at<be<u32>>(c, 0x16c)), u32(hflags),
                         u32(at<be<u32>>(c, 0x168)), f32(at<be<f32>>(c, 0xe4)), f32(at<be<f32>>(node, 0x50)),
                         f32(at<be<f32>>(node, 0x54)), f32(at<be<f32>>(node, 0x58)),
                         -f32(at<be<f32>>(c, 0x70)), -f32(at<be<f32>>(c, 0x78)),   // facing = -row 2, as the grab search
                         static_cast<void*>(c + 0xe4),
                         u32(at<be<u16>>(ptr<u8>(u32(at<be<u32>>(c, 0x3b0))), 0xd0)));   // the move code (+0x3b0 +0xd0)
            // (the node (an Obj: +0x18 owner, +0x20 local matrix, +0x60 joint) has local coordinates
            // under its owner; print the actor's own world row 3 (+0x80), the owner with its definition's name (a
            // logged instance: +0x1c -> +8) and the joint, and the stat health beside the creature's)
            const u32 par = u32(at<be<u32>>(node, 0x18));
            u32 pdef = 0;   // only for a logged instance (the level root is none)
            for (const auto& [ia, da] : engine::instance_log2())
                if (ia == par && da && u32(at<be<u32>>(ptr<u8>(par), 0x1c)) == da) pdef = da;
            std::fprintf(stderr, "herolog2 %u actor %.1f %.1f %.1f owner %08x %s joint %d top %.1f\n", n,
                         f32(at<be<f32>>(c, 0x80)), f32(at<be<f32>>(c, 0x84)), f32(at<be<f32>>(c, 0x88)), par,
                         pdef ? ptr<const char>(pdef + 8) : "-", s32(s16(u16(at<be<u16>>(node, 0x60)))),
                         f32(at<be<f32>>(c, 0x174)));
            // (the whole velocity +0xe0 and the creature's +0x36c word)
            std::fprintf(stderr, "herolog4 %u vel %.1f %.1f %.1f f36c %08x water %.1f mat %08x\n", n, f32(at<be<f32>>(c, 0xe0)),
                         f32(at<be<f32>>(c, 0xe4)), f32(at<be<f32>>(c, 0xe8)), u32(at<be<u32>>(c, 0x36c)),
                         f32(at<be<f32>>(c, 0x250)), u32(at<be<u32>>(c, 0x25c)));   // (the water height / material)
            {   // (the time-scale group rates (0x56bafc[0..3], the frame step 0x56baf0) and the creature's flag
                // words +0x364 / +0x368, for the balcony freeze)
                // (n1: and the two control locks, 0x576758 words 0..2)
                const auto* lk = reinterpret_cast<const be<s32>*>(&g_00576758);
                std::fprintf(stderr, "herolog6 %u rates %.3f %.3f %.3f %.3f step %.4f f364 %08x f368 %08x f2d8 %.2f lock %d %d %d\n", n,
                             f32(g_0056bafc[0]), f32(g_0056bafc[1]), f32(g_0056bafc[2]),
                             f32(g_0056bafc[3]), f32(g_0056baf0), u32(at<be<u32>>(c, 0x364)),
                             u32(at<be<u32>>(c, 0x368)), f32(at<be<f32>>(c, 0x2d8)), s32(lk[0]), s32(lk[1]), s32(lk[2]));
            }
            {   // (the hit volumes' push +0x1c0 +0..+0xc / +0x10..+0x1c, their tie handle +0x4c, the current
                // move's flags byte 5, the root motion's step (anim +0x48 row 3) and the scale +0x160)
                u8* hv = ptr<u8>(u32(at<be<u32>>(c, 0x1c0)));
                u8* an = ptr<u8>(u32(at<be<u32>>(c, 0x3b0)));
                const u32 mv = hv ? u32(at<be<u32>>(hv, 0xb0)) : 0u;
                const s32 fl5 = mv ? s32(ptr<u8>(u32(at<be<u32>>(ptr<u8>(mv), 0x6c)))[5]) : -1;
                if (hv && an)
                    std::fprintf(stderr, "herolog5 %u push %.1f %.1f %.1f / %.1f %.1f %.1f tie %08x fl5 %x root %.2f %.2f %.2f s %.2f\n", n,
                                 f32(at<be<f32>>(hv, 0)), f32(at<be<f32>>(hv, 4)), f32(at<be<f32>>(hv, 8)),
                                 f32(at<be<f32>>(hv, 0x10)), f32(at<be<f32>>(hv, 0x14)), f32(at<be<f32>>(hv, 0x18)),
                                 u32(at<be<u32>>(hv, 0x4c)), fl5, f32(at<be<f32>>(an, 0x78)), f32(at<be<f32>>(an, 0x7c)),
                                 f32(at<be<f32>>(an, 0x80)), f32(at<be<f32>>(c, 0x160)));
            }
            // (the ground under the hero: a segment 3000 down from 50 above, as the ground queries; the
            // query and contact are kept as they were)
            {
                CollQuery2 sq = coll_query2();
                CollHit2 sh = coll_hit2();
                CollQuery2& q = coll_query2();
                q._00 = 0x80000000u;
                q._20 = 0u;
                q.mask = 0x4d330042u;
                q.flags = 2u;
                q.report = nullptr;
                q._10[0] = 0u;
                q._10[1] = u32(at<be<u32>>(c, 4));
                q._10[2] = 0u;
                q.data = 0u;
                const f32 x = at<be<f32>>(c, 0x80), y = at<be<f32>>(c, 0x84), z = at<be<f32>>(c, 0x88);
                const u32 hit = level_hit_segment2(u32(g_006b9ce8), engine::Vec4{x, y + 50.0f, z, 1.0f},
                                                   engine::Vec4{x, y - 3000.0f, z, 1.0f});
                // (and whether this creature is the player's (0x577968 +4), and the node's world row 3 (+0xa0) with
                // its stamp (+0x68) against the current one)
                const u32 pl = u32(g_00577968) ? u32(at<be<u32>>(ptr<u8>(u32(g_00577968)), 4)) : 0u;
                // (and the ground's material and its surface flags)
                const u32 gmat = hit ? u32(coll_hit2().material) : 0u;
                const u32 gfl = gmat ? u32(*ptr<be<u32>>(gmat + u32(g_00576838))) : 0u;
                std::fprintf(stderr, "herolog7 %u ground mat %08x flags %08x\n", n, gmat, gfl);
                std::fprintf(stderr, "herolog3 %u ground %u y %.1f shape %08x mine %d world %.1f %.1f %.1f fresh %d\n", n,
                             hit, hit ? f32(coll_hit2().point.y) : 0.0f, hit ? u32(coll_hit2().shape) : 0u,
                             pl == addr_of(c) ? 1 : 0, f32(at<be<f32>>(node, 0xa0)), f32(at<be<f32>>(node, 0xa4)),
                             f32(at<be<f32>>(node, 0xa8)),
                             u64(at<be<u64>>(node, 0x68)) == u64(engine::g_xform_stamp) ? 1 : 0);
                coll_query2() = sq;
                coll_hit2() = sh;
            }
        }
    }
    {   // (PC test aid GOWC_WARP=<file> and PC harness hero_warp: place the hero via vcall slot 5 with his
        // own basis and velocity +0xe0 cleared)
        auto apply_warp = [](u8* cr, f32 x, f32 y, f32 z, bool turn, f32 fx, f32 fz) {
            engine::Mat4 place;
            std::memcpy(&place, cr + 0x50, sizeof place);   // his frame (b153: was +0x60, a shifted basis)
            if (turn && (fx != 0.0f || fz != 0.0f)) {
                // the facing is -row 2: rows 0 and 2 turned in xz so that -row 2 points along (fx, fz)
                const f32 cl = std::sqrt(f32(place.m[8]) * f32(place.m[8]) + f32(place.m[10]) * f32(place.m[10]));
                const f32 wl = std::sqrt(fx * fx + fz * fz);
                if (cl > 1e-6f && wl > 1e-6f) {
                    const f32 cx = f32(place.m[8]) / cl, cz = f32(place.m[10]) / cl, wx = -fx / wl, wz = -fz / wl;
                    const f32 co = cx * wx + cz * wz, si = cx * wz - cz * wx;
                    for (int r : {0, 8}) {
                        const f32 rx = place.m[r], rz = place.m[r + 2];
                        place.m[r] = co * rx - si * rz;
                        place.m[r + 2] = si * rx + co * rz;
                    }
                }
            }
            place.m[12] = x;
            place.m[13] = y;
            place.m[14] = z;
            engine::vcall<void>(cr, 5, &place);
            for (u32 i = 0; i < 4; i++) at<be<f32>>(cr, 0xe0 + 4 * i) = 0.0f;
        };
        if (g_harness_warp2.pending) {
            const HarnessWarp2 wq = g_harness_warp2;
            g_harness_warp2.pending = false;
            apply_warp(c, wq.x, wq.y, wq.z, wq.has_facing, wq.fx, wq.fz);
        }
        static const char* warp = std::getenv("GOWC_WARP");
        static u32 n = 0;
        static const u32 every = [] { const char* e = std::getenv("GOWC_WARP_EVERY"); const int v = e ? std::atoi(e) : 0; return u32(v > 0 ? v : 60); }();   // (n1: GOWC_WARP_EVERY=<frames>)
        if (warp && (n++ % every) == 0) {
            static char last[1024] = {};
            if (g_warp_rearm2) {   // (n1: a new start of the level, e.g. after a death sent the game back to
                last[0] = 0;       // the menu: the file's text applies again, so its "fire ..." follows the
                g_warp_rearm2 = false;   // level's creation sensors once more)
            }
            char buf[1024] = {};
            if (FILE* fp = std::fopen(warp, "rb")) {
                std::fread(buf, 1, sizeof buf - 1, fp);
                std::fclose(fp);
                float x, y, z;
                unsigned at_n = 0;   // "@n x y z": not before player frame n
                const bool timed = std::sscanf(buf, "@%u %f %f %f", &at_n, &x, &y, &z) == 4;
                float fx = 0.0f, fz = 0.0f;   // "x y z fx fz" (b153): also turn him about y to face (fx, fz)
                const int got = timed ? 4 : std::sscanf(buf, "%f %f %f %f %f", &x, &y, &z, &fx, &fz);
                if (std::strncmp(buf, "god ", 4) == 0 && std::strcmp(buf, last) != 0) {   // (b183: "god 1" / "god 0")
                    std::strcpy(last, buf);
                    g_var_god.set(std::atoi(buf + 4) != 0 ? 1 : 0);
                    std::fprintf(stderr, "warp: god %d\n", g_var_god.get());
                } else if (std::strncmp(buf, "hero", 4) == 0 && std::strcmp(buf, last) != 0) {
                    // (b184 test aid) "hero [items_or rage]": print the hero state's items (+0x54), rage meter (+0x68)
                    // and flags (+0xa0); with values, OR the items in and set the meter
                    std::strcpy(last, buf);
                    unsigned items = 0;
                    float rage = -1.0f, magic = -1.0f;   // (b196: a third value sets the magic, +0x60)
                    if (std::sscanf(buf + 4, "%x %f %f", &items, &rage, &magic) >= 1)
                        at<be<u32>>(g_005775b8, 0x54) = u32(at<be<u32>>(g_005775b8, 0x54)) | items;
                    if (rage >= 0.0f) at<be<f32>>(g_005775b8, 0x68) = rage;
                    if (magic >= 0.0f) at<be<f32>>(g_005775b8, 0x60) = magic;
                    std::fprintf(stderr, "warp: hero items %08x rage %.1f flags %08x\n", u32(at<be<u32>>(g_005775b8, 0x54)),
                                 f32(at<be<f32>>(g_005775b8, 0x68)), u32(at<be<u32>>(g_005775b8, 0xa0)));
                } else if (std::strncmp(buf, "sethp ", 6) == 0 && std::strcmp(buf, last) != 0) {   // (b196 test aid) "sethp <name> <hp>"
                    std::strcpy(last, buf);
                    char nm[32] = {};
                    float hp = -1.0f;
                    if (std::sscanf(buf + 6, "%31s %f", nm, &hp) == 2 && hp >= 0.0f) {
                        std::strcpy(gowc::game::g_b196_sethp_name, nm);
                        gowc::game::g_b196_sethp = hp;
                    }
                    std::fprintf(stderr, "warp: sethp %s %.0f\n", nm, hp);
                } else if ((std::strncmp(buf, "scripts ", 8) == 0 || std::strncmp(buf, "fire ", 5) == 0 ||
                     std::strncmp(buf, "trigat ", 7) == 0 || std::strncmp(buf, "trigrid ", 8) == 0 || std::strncmp(buf, "trigall ", 8) == 0 ||
                     std::strncmp(buf, "climbscan ", 10) == 0 || std::strncmp(buf, "floorgrid ", 10) == 0 || std::strncmp(buf, "ceilgrid ", 9) == 0 || std::strncmp(buf, "collobjs ", 9) == 0 || std::strncmp(buf, "entities ", 9) == 0 ||
                     std::strncmp(buf, "grapples", 8) == 0 || std::strncmp(buf, "var ", 4) == 0 ||
                     std::strncmp(buf, "varr ", 5) == 0) &&
                    std::strcmp(buf, last) != 0) {   // The level script objects (script_handlers2.cpp)
                    std::strcpy(last, buf);
                    script_test_command2(buf);
                } else if (std::strncmp(buf, "find ", 5) == 0 && std::strcmp(buf, last) != 0) {
                    // "find <name> ...": print each named object (find_named2, case-insensitive hash), e.g. "find goballistapult01 gocolossuscontrol"
                    std::strcpy(last, buf);
                    for (char* tok = std::strtok(buf + 5, " \r\n"); tok; tok = std::strtok(nullptr, " \r\n")) {
                        // the level registry (find_named2: "_DC" key; also the world level and its sub-levels
                        // directly, by the "_DC" key and the plain name hash), the object definition (find_named) and
                        // its instance cache entry. No instance_from_name2 here, it takes an instance out of
                        // the cache (an earlier find used up the one goCamera instance).
                        auto* o = static_cast<u8*>(engine::find_named2(tok, nullptr));
                        void* def = engine::find_named(tok);
                        auto* ce = static_cast<const engine::CacheEntry*>(engine::instance_cache_find_named2(tok));
                        engine::ObjClass* wc = engine::world_class();
                        u8* wl = wc ? ptr<u8>(wc->vt->slot_48(wc)) : nullptr;
                        const u32 lv = wl ? engine::level_find_hash(wl, engine::name_hash("_DC", engine::name_hash(tok, 0))) : 0u;
                        const u32 lp = wl ? engine::level_find_hash(wl, engine::name_hash(tok, 0)) : 0u;
                        std::fprintf(stderr, "find: %s registry %p world-level dc %08x plain %08x def %p cache %d/%d\n", tok,
                                     static_cast<void*>(o), lv, lp, def, ce ? s32(ce->created) : -1,
                                     ce ? s32(ce->free_count) : -1);
                        // The level's instances by their definition's name (+0x1c -> +8), the way
                        // trigger_fire2 names a script entity's instance; position = the world matrix's row 3
                        for (const auto& [ia, da] : engine::instance_log2()) {
                            u8* in = ptr<u8>(ia);
                            if (u32(*reinterpret_cast<be<u32>*>(in + 0x1c)) != da || !da) continue;
                            const char* nm = ptr<const char>(da + 8);
                            if (tok[0] == '~') {   // "find ~part" = every name holding "part"
                                std::string a(nm), b(tok + 1);
                                for (auto& ch : a) ch = char(std::tolower(u8(ch)));
                                for (auto& ch : b) ch = char(std::tolower(u8(ch)));
                                if (a.find(b) == std::string::npos) continue;
                            } else if (strcasecmp(nm, tok) != 0) continue;
                            const be<f32>* m = reinterpret_cast<const be<f32>*>(in + 0x70);
                            std::fprintf(stderr, "find: %s instance %08x pos %.1f %.1f %.1f (local %.1f %.1f %.1f)\n", nm, ia,
                                         f32(m[12]), f32(m[13]), f32(m[14]), f32(at<be<f32>>(in, 0x50)),
                                         f32(at<be<f32>>(in, 0x54)), f32(at<be<f32>>(in, 0x58)));
                        }
                    }
                } else if (std::strncmp(buf, "joints ", 7) == 0 && std::strcmp(buf, last) != 0) {
                    // (PC test aid) "joints <definition name> [first count]": each instance of that
                    // name, its model's joints' world positions (row 3), with the script time and frame
                    std::strcpy(last, buf);
                    char nm[64] = {};
                    int j0 = 0, jn = 64;
                    std::sscanf(buf + 7, "%63s %d %d", nm, &j0, &jn);
                    for (const auto& [ia, da] : engine::instance_log2()) {
                        u8* in = ptr<u8>(ia);
                        if (u32(*reinterpret_cast<be<u32>*>(in + 0x1c)) != da || !da || strcasecmp(ptr<const char>(da + 8), nm) != 0) continue;
                        auto* m = ptr<engine::Model>(u32(at<be<u32>>(in, 0xfc)));
                        if (!addr_of(m)) continue;
                        std::fprintf(stderr, "joints %s %08x at %.3f f%u n %u:", nm, ia, f32(g_00575268), u32(render::g_video.frame), u32(u16(m->num_joints)));
                        for (int j = j0; j < s32(u16(m->num_joints)) && j < j0 + jn; ++j) {
                            engine::Mat4 jw;
                            engine::model_joint_world(&jw, m, j);
                            std::fprintf(stderr, " %d:%.0f,%.0f,%.0f", j, f32(jw.m[12]), f32(jw.m[13]), f32(jw.m[14]));
                        }
                        std::fprintf(stderr, "\n");
                    }
                } else if (std::strncmp(buf, "msg ", 4) == 0 && std::strcmp(buf, last) != 0) {
                    // (PC test aid) "msg <id> [count]": the game message texts of ids id.. (a tutorial hint n is 500 + n)
                    std::strcpy(last, buf);
                    int id = 0, cnt = 1;
                    std::sscanf(buf + 4, "%d %d", &id, &cnt);
                    for (int k = id; k < id + cnt; ++k) {
                        be<u32> first = 0, kind = 0;
                        const s32 n = game_msg_lookup2(k, &first, &kind);
                        for (s32 i = 0; i < n; ++i) {
                            const char* t = ptr<const char>(u32(*ptr<be<u32>>(u32(first) + u32(i) * 4)));
                            std::fprintf(stderr, "msg %d.%d kind %u: %.200s\n", k, i, u32(kind), t);
                        }
                    }
                } else if (std::strncmp(buf, "post ", 5) == 0 && std::strcmp(buf, last) != 0) {
                    // (b184 test aid) "post <instance name> <type hex> <a> <b>": a message posted to each instance of
                    // that definition name, as a script "message" object posts one (act_message2), e.g. a Pegasus
                    // path "post gopegasus 427 60 2"
                    std::strcpy(last, buf);
                    char nm[128] = {};
                    unsigned type = 0;
                    int a = 0, b = 0;
                    if (std::sscanf(buf + 5, "%127s %x %d %d", nm, &type, &a, &b) >= 2) {
                        for (const auto& [ia, da] : engine::instance_log2()) {
                            u8* in = ptr<u8>(ia);
                            if (u32(*reinterpret_cast<be<u32>*>(in + 0x1c)) != da || !da) continue;
                            if (strcasecmp(ptr<const char>(da + 8), nm) != 0) continue;
                            struct {
                                be<u16> type;
                                u8 _02[2];
                                be<u32> a, b, from, from_record;
                            } msg{};
                            msg.type = u16(type);
                            msg.a = u32(a);
                            msg.b = u32(b);
                            engine::message_post2(engine::obj_class_by_index(0x13), in, &msg);
                            std::fprintf(stderr, "post: %s %08x type %x a %d b %d\n", nm, ia, type, a, b);
                        }
                    }
                } else if (std::strcmp(buf, last) != 0 && (timed ? n >= at_n : got >= 3)) {
                    std::strcpy(last, buf);
                    apply_warp(c, x, y, z, got == 5, fx, fz);
                    std::fprintf(stderr, "warp: hero to %.1f %.1f %.1f\n", x, y, z);
                }
            }
        }
    }
    if (s32(g_00577de8) == 0xb && u32(g_00576758) == 0 && !(u32(hflags) & 8)) {
        f32 t = f32(at<be<f32>>(g_005775b8, 0x6c)) * engine::obj_time_rate2(ptr<engine::ObjHdr>(u32(at<be<u32>>(c, 4))), 0);
        if (t != 0.0f) {
            t = t + f32(at<be<f32>>(g_005775b8, 0x60));
            u8* glob = ptr<u8>(u32(g_00576790));
            u8* tab_at = glob + 4;
            const u32 off = at<be<u32>>(tab_at, 0);
            u8* tab = off ? tab_at + (s32(off) >> 12) : nullptr;
            const f32 cap = f32(s16(u16(*reinterpret_cast<be<u16>*>(tab + u32(g_005775b8[0x87]) * 2))));
            if (t <= 0.0f) t = 0.0f;
            if (!(t < cap)) t = cap;
            at<be<f32>>(g_005775b8, 0x60) = t;
        }
        // (PC test aid GOWC_KILLHERO=n: the hero's health (+0x170) set to 0 once, at the n-th player frame in play;
        // GOW1's is in player.cpp)
        static const s32 kill_at = [] { const char* e = std::getenv("GOWC_KILLHERO"); return e ? std::atoi(e) : -1; }();
        static u32 kill_n = 0;
        if (kill_at >= 0 && kill_n++ == u32(kill_at)) {
            at<be<f32>>(c, 0x170) = 0.0f;
            std::fprintf(stderr, "killhero: health 0 at player frame %d\n", kill_at);
        }
        // (PC test aid GOWC_GOD=1, not PS3 behaviour: the hero's health back to 100 below 50)
        // (b183: also switched by the warp file's "god 1" / "god 0")
        {   // (PC test aid GOWC_HITLOG, b183: each drop of the hero's health, with his state and flags)
            static const bool hl = std::getenv("GOWC_HITLOG") != nullptr;
            static f32 last_hp = 0.0f;
            const f32 hp = at<be<f32>>(c, 0x170);
            if (hl && hp < last_hp)
                std::fprintf(stderr, "[hp] %.1f -> %.1f st168 %08x f16c %08x\n", last_hp, hp,
                             u32(at<be<u32>>(c, 0x168)), u32(at<be<u32>>(c, 0x16c)));
            last_hp = hp;
        }
        // (b189: not once he is dead, so a lethal fall or kill volume still runs the death flow below)
        if (g_var_god && f32(at<be<f32>>(c, 0x170)) > 0.0f && f32(at<be<f32>>(c, 0x170)) < 50.0f) at<be<f32>>(c, 0x170) = 100.0f;
        // PC harness (no PS3 counterpart): GOWC_MAGIC / var "magic" refills hero magic (+0x60) to the level cap below half
        if (g_var_magic) {
            if (u8* glob = ptr<u8>(u32(g_00576790))) {
                const u32 off = at<be<u32>>(glob + 4, 0);
                if (off) {
                    u8* tab = glob + 4 + (s32(off) >> 12);
                    const f32 cap = f32(s16(u16(*reinterpret_cast<be<u16>*>(tab + u32(g_005775b8[0x87]) * 2))));
                    if (cap > 0.0f && f32(at<be<f32>>(g_005775b8, 0x60)) < cap * 0.5f) at<be<f32>>(g_005775b8, 0x60) = cap;
                }
            }
        }
        if (f32(at<be<f32>>(c, 0x170)) <= 0.0f) {
            const f32 wait = at<be<f32>>(p, 0xc);
            if (f32(at<be<f32>>(ptr<u8>(u32(g_00576790)), 0x18)) < wait || (u32(at<be<u32>>(c, 0x16c)) & 0x10000)) {
                at<be<f32>>(p, 0xc) = 0.0f;
                at<be<u32>>(g_005775b8, 0x58) = u32(at<be<u32>>(g_005775b8, 0x58)) + 1;
                game_flow_death2();
                if (u32(at<be<u32>>(c, 0x16c)) & 0x10000) {
                    actor_untie2(c);
                    hit_volumes_reset2(ptr<u8>(u32(at<be<u32>>(c, 0x1c0))));
                    anim_ctl_reset2(engine::vcall<u8*>(c, 13));
                    hflags = u32(hflags) | 8u;
                }
            } else if (wait >= 0.0f) {
                if (!(u32(hflags) & 4)) at<be<f32>>(p, 0xc) = wait + f32(g_0056baec);
                hflags = u32(hflags) & ~4u;
            }
        }
    }
    player_stick_shake2(p);
    player_hit_counter2(p);
    player_weapon_step2(p);
    player_low_health2(p);
    player_step_1136d8_2(p);
    pc_cheats_frame2(p);   // PC feature (request #13)
    player_hud2(p);
    rage_frame2(p);
    player_context2(p);
    player_trail2(p);
    if (u8* c2 = ptr<u8>(u32(at<be<u32>>(p, 4)))) {
        if (u8* gl = ptr<u8>(u32(at<be<u32>>(c2, 0x1c4)))) {
            if (u8* o = ptr<u8>(u32(at<be<u32>>(gl, 0xc))); o && o[0x1a8] == 0) group_link_reset2(gl);
        }
    }
}

// @gow2 003b1ba4  (GOW1 player_root_handle 0x368234) the root: 0x41e keeps its argument (the Player's +0x58); 0x42a /
// 0x42c go to the player (0x8a40c / 0x8a3d4); 0x427 is posted on to the screen object's instance. Nothing goes higher.
HfsmState* player_root_handle2(HfsmState*, Hfsm* h, HfsmMsg* msg) {
    u8* pl = ptr<u8>(u32(at<be<u32>>(h, 0x2c)));
    switch (u32(u16(msg->type))) {
    case 0x41e:
        at<be<u32>>(pl, 0x58) = u32(msg->a);
        break;
    case 0x42a:
        hero_blend_3a4_start2();   // (the PS3 passes the hero state's +0x3b0, which it does not read)
        break;
    case 0x42c:
        hero_blend_3a4_stop2();
        break;
    case 0x427:
        if (screen_obj2()) {
            engine::ObjClass* post = engine::obj_class_by_index(19);
            u8* in = ptr<u8>(u32(at<be<u32>>(ptr<u8>(u32(at<be<u32>>(screen_obj2(), 4))), 4)));
            engine::message_post2(post, in, msg);
        }
        break;
    default:
        break;
    }
    return nullptr;
}

// @gow2 003b203c  (GOW1 player_move_handle 0x3688d4) the move state's messages: 0x64 the frame (+4 counts them);
// 0x74 a timer ran out (the one 0x414 started: speed back to 1, else bit 1 of the creature's group link (+0x1c4)
// +0x1a cleared); 0x414 a timed animation (speed 0.01 while it plays); 0x407 a grab unless the hero state has
// 0x20000: the current state exits, the creature's hit volumes take the player's set, its +0xe0 vector is cleared,
// the grab state (root +0x24) is entered with a timer of GBL_Global +0x4c seconds (root +0x28); 0x3fb a hit;
// 0x42f / 0x430; 0x428 the creature's low flags become 0x200, its hit volumes cleared; 0x3f9 / 0x3fa / 0x3f7 the hero
// state's bit 8 on / off; 0x3f0 / 0x405 / 0x40a death (0x405 marks the creature +0x16c 0x10000, 0x40a is a hit too):
// health 0, its parts (class 0x10) asleep, the group link cleared, and the death state (root +0x30). Anything else
// goes to the root.
HfsmState* player_move_handle2(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    auto* s = reinterpret_cast<PlayerMoveState*>(self);
    auto* p = ptr<PlayerCtl2>(u32(at<be<u32>>(h, 0x2c)) + 4);
    auto creature = [&]() { return static_cast<u8*>(p->creature.get()); };
    auto group_link = [&]() { return ptr<u8>(u32(at<be<u32>>(creature(), 0x1c4))); };
    be<u32>& hero = at<be<u32>>(g_005775b8, 0xa0);
    auto exit_current = [&]() {
        HfsmState* cur = ptr<HfsmState>(u32(at<be<u32>>(h, 0x30)));
        cur->vt->exit(cur, self, h, msg);
    };
    auto die = [&]() -> HfsmState* {
        u8* c = creature();
        auto* in = ptr<engine::Instance>(u32(at<be<u32>>(c, 4)));
        engine::actor_set_164(reinterpret_cast<engine::Actor*>(c), 0.0f);
        engine::instance_deactivate_class(in, 0x10);
        game::group_link_set2(static_cast<u8*>(group_link()), nullptr);
        gowc::game::script_instance_end2(reinterpret_cast<gowc::engine::Instance*>(in));
        return ptr<HfsmState>(addr_of(s->parent.get()) + 0x30);
    };
    switch (u32(u16(msg->type))) {
    case 0x64:
        s->_04 = u32(s->_04) + 1;
        player_frame2(p, 0);
        return nullptr;
    case 0x74:
        if (s32(s->_0c) == s32(u32(msg->a))) {
            s->_0c = -1;
            at<be<f32>>(creature(), 0x164) = 1.0f;
        } else {
            u8* g = group_link();
            g[0x1a] = u8(g[0x1a] & 0xfe);
        }
        return nullptr;
    case 0x414:
        if (s32(s->_0c) == -1) {
            const s32 r = engine::hfsm2_timer_start(h, u32(msg->a));
            s->_0c = r;
            if (r != -1) at<be<f32>>(creature(), 0x164) = 0.01f;
        }
        return nullptr;
    case 0x407: {
        if (u32(hero) & 0x20000) break;
        exit_current();
        u8* c = creature();
        u8* root = reinterpret_cast<u8*>(s->parent.get());
        u8* hv = ptr<u8>(u32(at<be<u32>>(c, 0x1c0)));
        if (u8* set = ptr<u8>(u32(at<be<u32>>(ptr<u8>(u32(at<be<u32>>(g_005775b8, 0x3b0))), 0x34)))) {
            const u32 cur = u32(at<be<u32>>(hv, 0xb0)) ? u32(at<be<u32>>(ptr<u8>(u32(at<be<u32>>(hv, 0xb0))), 0x6c)) : 0u;
            const u32 off = at<be<u32>>(set, 0);
            const u32 want = off ? addr_of(set) + off : 0u;
            if (cur != want) {
                hit_volumes_clear2(hv);
                gowc::game::hit_volumes_set2(-1.0f, hv, set, 1);
            }
        }
        for (u32 i = 0; i < 4; ++i) at<be<u32>>(c, 0xe0 + i * 4) = 0u;
        const f32 secs = at<be<f32>>(ptr<u8>(u32(g_00576790)), 0x4c);
        at<be<s32>>(root, 0x28) = engine::hfsm2_timer_start(h, u32(s64(secs * 1000.0f)));
        u8* g = group_link();
        g[0x1a] = u8(g[0x1a] | 1);
        return ptr<HfsmState>(addr_of(root) + 0x24);
    }
    case 0x3fb:
        player_hit_set2(p, u32(msg->a), s32(u32(msg->b)));
        return nullptr;
    case 0x42f:
        reactive_obj_move_stop2(reinterpret_cast<u8*>(p), u32(msg->a));   // 0x8cb40, the same code
        return nullptr;
    case 0x430:
        player_ctl_flag8_2(p, s32(u32(msg->a)));
        return nullptr;
    case 0x428: {
        u8* c = creature();
        at<be<u32>>(c, 0x168) = (u32(at<be<u32>>(c, 0x168)) & 0xffff0000u) | 0x200u;
        hit_volumes_clear2(ptr<u8>(u32(at<be<u32>>(c, 0x1c0))));
        return nullptr;
    }
    case 0x3f9:
        hero = u32(hero) | 8u;
        return nullptr;
    case 0x3fa:
    case 0x3f7:
        hero = u32(hero) & ~8u;
        return nullptr;
    case 0x3f0:
        exit_current();
        return die();
    case 0x405:
        exit_current();
        at<be<u32>>(creature(), 0x16c) = u32(at<be<u32>>(creature(), 0x16c)) | 0x10000u;
        return die();
    case 0x40a:
        exit_current();
        player_hit_set2(p, u32(msg->a), s32(u32(msg->b)));
        return die();
    default:
        break;
    }
    HfsmState* parent = s->parent.get();
    return parent->vt->handle(parent, h, msg);
}

// @gow2 003b1dd8  (GOW1 player_move_exit 0x368108) leaving the move state puts the creature's speed (+0x164) back to 1
// (GOW1 also its animation's rate); a real exit goes on to the parent state
void player_move_exit2(HfsmState* self, HfsmState* next, Hfsm* h, HfsmMsg* msg) {
    auto* s = reinterpret_cast<u8*>(self);
    if (s32(at<be<s32>>(s, 0xc)) != -1) {
        at<be<s32>>(s, 0xc) = -1;
        u8* c = ptr<u8>(u32(at<be<u32>>(ptr<u8>(u32(at<be<u32>>(h, 0x2c))), 8)));
        at<be<f32>>(c, 0x164) = 1.0f;
    }
    if (self != next) {
        HfsmState* parent = ptr<HfsmState>(u32(at<be<u32>>(s, 0x10)));
        parent->vt->exit(parent, next, h, msg);
    }
}

// @gow2 003b1cbc  (GOW1 player_s1f8_exit 0x36849c) leaving the death state (+0x1c8): the creature's class 0x10 parts
// woken; a real exit goes on to the parent state
void player_s1c8_exit2(HfsmState* self, HfsmState* next, Hfsm* h, HfsmMsg* msg) {
    u8* c = ptr<u8>(u32(at<be<u32>>(ptr<u8>(u32(at<be<u32>>(h, 0x2c))), 8)));
    engine::instance_activate_class2(ptr<engine::Instance>(u32(at<be<u32>>(c, 4))), 0x10);
    if (self == next) return;
    HfsmState* parent = ptr<HfsmState>(u32(at<be<u32>>(self, 4)));
    parent->vt->exit(parent, next, h, msg);
}

// @gow2 003b25b4  (GOW1 player_s1ec_handle 0x36865c) the grab state (+0x1bc): 0x74 an animation done (the one it
// waits for, +4: bit 0 of the creature's group link (+0x1c4) +0x1a cleared); 0x64 a frame (with 1); 0x3f1 posted on
// to the grabbed one (the creature's handle +0x3cc, when it lives); 0x40c / 0x3f7 back to idle (the move state reset,
// the creature woken); 0x3f0 / 0x405 death: the creature first put at the grabbed one's place (slot 5) when it
// lives, then as the move state's (health 0, parts asleep, group link cleared) to the death state (root +0x30).
// Anything else goes to the root. Checked against the asm.
HfsmState* player_s1bc_handle2(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    auto* s = reinterpret_cast<PlayerState1ec*>(self);
    auto* p = ptr<PlayerCtl2>(u32(at<be<u32>>(h, 0x2c)) + 4);
    u8* c = static_cast<u8*>(p->creature.get());
    // the grabbed one: the handle's table entry's instance (0: gone)
    auto grabbed = [&]() -> u8* {
        const u32 hd = u32(at<be<u32>>(c, 0x3cc));
        u8* e = ptr<u8>(u32(g_00577518) + 8 + (hd & 0x1ff) * 12);
        if (u32(at<be<u32>>(e, 0)) != hd) return nullptr;
        return ptr<u8>(u32(at<be<u32>>(e, 4)));
    };
    const u32 type = u16(msg->type);
    if (type == 0x74) {
        if (u32(s->_04) == u32(msg->a)) {
            u8* g = ptr<u8>(u32(at<be<u32>>(c, 0x1c4)));
            g[0x1a] = u8(g[0x1a] & ~1u);
        }
        return nullptr;
    }
    if (type == 0x64) {
        player_frame2(p, 1);
        return nullptr;
    }
    if (type == 0x3f1) {
        if (u8* in = grabbed()) engine::message_post2(engine::obj_class_by_index(19), in, msg);
        return nullptr;
    }
    HfsmState* parent = s->parent.get();
    if (type == 0x40c || type == 0x3f7) {
        HfsmState* cur = ptr<HfsmState>(u32(at<be<u32>>(h, 0x30)));
        cur->vt->exit(cur, self, h, msg);
        u8* root = reinterpret_cast<u8*>(s->parent.get());
        at<be<s32>>(root, 4 + 0xc) = -1;   // the move state (root +4)
        at<be<s32>>(root, 4 + 8) = -1;
        at<be<u32>>(root, 4 + 4) = 0u;
        at<be<u32>>(root, 0x1c) = 0u;      // the idle state (root +0x18) +4
        actor_wake_tree2(c);
        return reinterpret_cast<HfsmState*>(root + 0x18);
    }
    if (type == 0x3f0 || type == 0x405) {
        HfsmState* cur = ptr<HfsmState>(u32(at<be<u32>>(h, 0x30)));
        cur->vt->exit(cur, self, h, msg);
        if (u8* g = grabbed()) {
            u8* m = g + 0x20;
            if (s16(u16(at<be<u16>>(g, 0x60))) != -1) {
                if (u64(at<be<u64>>(g, 0x68)) != u64(engine::g_xform_stamp))
                    engine::node_update_world(reinterpret_cast<engine::WorldNode*>(g), engine::g_xform_stamp);
                m = g + 0x70;
            }
            engine::vcall<void>(c, 5, m);
        }
        auto* in = ptr<engine::Instance>(u32(at<be<u32>>(c, 4)));
        engine::actor_set_164(reinterpret_cast<engine::Actor*>(c), 0.0f);
        engine::instance_deactivate_class(in, 0x10);
        game::group_link_set2(ptr<u8>(u32(at<be<u32>>(c, 0x1c4))), nullptr);
        gowc::game::script_instance_end2(in);
        return ptr<HfsmState>(addr_of(s->parent.get()) + 0x30);
    }
    return parent->vt->handle(parent, h, msg);
}

// @gow2 003b1d64  (GOW1 player_s1ec_exit) leaving the grab state (+0x1bc): bit 0 of the creature's group link
// (+0x1c4) +0x1a cleared; a real exit goes on to the parent state (+8). Checked against the asm.
void player_s1bc_exit2(HfsmState* self, HfsmState* next, Hfsm* h, HfsmMsg* msg) {
    u8* c = ptr<u8>(u32(at<be<u32>>(ptr<u8>(u32(at<be<u32>>(h, 0x2c))), 8)));
    u8* g = ptr<u8>(u32(at<be<u32>>(c, 0x1c4)));
    g[0x1a] = u8(g[0x1a] & ~1u);
    if (next == self) return;
    HfsmState* parent = ptr<HfsmState>(u32(at<be<u32>>(self, 8)));
    parent->vt->exit(parent, next, h, msg);
}

// @gow2 003b1ec0  (GOW1 player_s1f8_handle 0x368434) the death state (+0x1c8): 0x64 runs the player's frame; 0x3f7
// goes back to idle (the current state left, the move state reset, the creature woken); anything else to the parent
HfsmState* player_s1c8_handle2(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    auto* p = ptr<PlayerCtl2>(u32(at<be<u32>>(h, 0x2c)) + 4);
    const u32 type = u16(msg->type);
    if (type == 0x64) {
        player_frame2(p, 0);
        return nullptr;
    }
    HfsmState* parent = ptr<HfsmState>(u32(at<be<u32>>(self, 4)));
    if (type != 0x3f7) return parent->vt->handle(parent, h, msg);
    HfsmState* cur = ptr<HfsmState>(u32(at<be<u32>>(h, 0x30)));
    cur->vt->exit(cur, self, h, msg);
    u8* root = reinterpret_cast<u8*>(parent);
    at<be<s32>>(root, 4 + 0xc) = -1;   // the move state (root +4)
    at<be<s32>>(root, 4 + 8) = -1;
    at<be<u32>>(root, 4 + 4) = 0u;
    at<be<u32>>(root, 0x1c) = 0u;      // the idle state (root +0x18) +4
    actor_wake_tree2(static_cast<u8*>(p->creature.get()));
    return reinterpret_cast<HfsmState*>(root + 0x18);
}

namespace {
// (the listener base's table 0x5113c8 is engine::k_listener_base_vt, src/engine/game/listener_base.cpp)
const VFn* const k_listener_base_vt2 = engine::k_listener_base_vt;
const VFn k_player_ctl_vt2[] = {reinterpret_cast<VFn>(player_ctl_destruct2), reinterpret_cast<VFn>(player_ctl_delete2),
                                reinterpret_cast<VFn>(game::player_damage_rate2), reinterpret_cast<VFn>(engine::listener_slot_4),
                                reinterpret_cast<VFn>(engine::listener_slot_4)};   // 0x511d00

const engine::HfsmStateVt k_player_root_vt2 = {player_root_handle2, foe::enemy1_exit_none};   // 0x512878
const engine::HfsmStateVt k_player_move_vt2 = {player_move_handle2, player_move_exit2};   // 0x512888
const engine::HfsmStateVt k_player_idle_vt2 = {game::player_idle_handle, foe::enemy1_data_child_exit};   // 0x512898
const engine::HfsmStateVt k_player_s1bc_vt2 = {player_s1bc_handle2, player_s1bc_exit2};   // 0x5128a8
const engine::HfsmStateVt k_player_s1c8_vt2 = {player_s1c8_handle2, player_s1c8_exit2};   // 0x5128b8
}  // namespace

static be<u32>& w(void* p, u32 off) { return at<be<u32>>(p, off); }
static be<u16>& h16(void* p, u32 off) { return at<be<u16>>(p, off); }
static u8* p8(u32 a) { return ptr<u8>(a); }

// @gow2 0010efd4  the magic's three instances (+8..+0x10) activated by their class, +0xf8 -1, and attached to the
// hero's instance at the joints listed from +0 (s16 each)
static void magic_instances_attach2() {
    u8* c = p8(w(p8(u32(g_00577968)), 4));
    auto* hin = ptr<engine::Instance>(u32(w(c, 4)));
    for (u32 i = 0; i < 3; ++i) {
        u8* in = p8(w(g_0058d7cc, 8 + 4 * i));
        engine::ObjClass* cls = engine::obj_class_by_index(h16(in, 2));
        cls->vt->activate(cls, reinterpret_cast<engine::ObjHdr*>(in));
        w(in, 0xf8) = 0xffffffffu;
        engine::instance_attach2(hin, reinterpret_cast<engine::Instance*>(in), s16(u16(h16(g_0058d7cc, 2 * i))));
    }
}

// @gow2 0010f314  a magic's (0x58d7cc) instances: shown (on: unless already there, made (0x10f140) and, unless the hero
// level row's flag says not, set up (0x10efd4)) or dropped (off: each of the three released)
void magic_instances_set2(u32 on) {
    const bool there = u32(w(g_0058d7cc, 8)) != 0;
    if (on) {
        if (there) return;
        golden_arm_instances_make2();
        u8* gb = p8(g_00576790);
        const u32 base = addr_of(gb) + 0xc0;
        const u32 off = w(p8(base), 0);
        const u32 table = off ? u32(s32(off) >> 12) + base : 0u;
        const u32 row = w(p8(u32(g_00576730)), 4);
        if (p8(table + row * 0x24)[0x20] & 1) return;
        magic_instances_attach2();
        return;
    }
    if (!there) return;
    for (u32 k = 8; k != 0x14; k += 4) {
        if (const u32 in = w(g_0058d7cc, k)) {
            engine::instance_def_release2(ptr<engine::Instance>(in));
            w(g_0058d7cc, k) = 0u;
        }
    }
}

// @gow2 00091a5c @gow2 00091c9c  the hero listener's destructor: nothing held, the lightning and the magic's instances off, its
// instance (+0x44) released, its effect off; the creature's (+4) second body taken off its instance, deactivated (when
// active) and destroyed, the creature deleted (slot 1); no hero listener (0x577968); its object (+0x190 +8) destroyed
// the same way, its record (+0x18c) let go and freed, its watched transform (+0x64) ended; back to the listener base
void player_ctl_destruct2(void* vo) {
    auto* o = static_cast<u8*>(vo);
    w(o, 0) = addr_of(k_player_ctl_vt2);
    held_object_drop2(0);
    lightning_state_set2(0);
    magic_instances_set2(0);
    engine::instance_def_release2(ptr<engine::Instance>(u32(w(o, 0x44))));
    hero_effect_off2(o);
    auto destroy = [](u8* b, bool deactivate) {
        engine::ObjClass* c = engine::obj_class_by_index(h16(b, 2));
        if (deactivate) c->vt->deactivate(c, reinterpret_cast<engine::ObjHdr*>(b));
        c->vt->destroy(c, reinterpret_cast<engine::ObjHdr*>(b));
    };
    {
        u8* a = p8(w(o, 4));
        u8* b = p8(w(a, 0x1a4));
        engine::instance_remove_child(ptr<engine::Instance>(u32(w(a, 4))), reinterpret_cast<engine::Obj*>(b));
        destroy(b, true);
        w(p8(w(o, 4)), 0x1a4) = 0u;
    }
    if (u8* a = p8(w(o, 4))) engine::vcall<void>(a, 1);
    w(g_005775b8, 0x3b0) = 0u;
    {
        u8* r = p8(w(o, 0x190));
        u8* b = r + 8;   // (the PS3 code assumes the record is there)
        destroy(b, (h16(r, 0xc) & 4) != 0);
    }
    if (u8* r = p8(w(o, 0x18c))) {
        record_links_free(r);
        mem::free(r);
    }
    watched_xform_dtor(reinterpret_cast<WatchedXform*>(o + 0x64));
    w(o, 0) = addr_of(k_listener_base_vt2);
}

// @gow2 00091808  ... and freed
void player_ctl_delete2(void* o) {
    player_ctl_destruct2(o);
    mem::free(o);
}

// @gow2 0008db18 @gow2 0008c384  the listener: cleared, its fight grid made, and it becomes the hero's listener
void player_ctl_construct2(PlayerCtl2* p) {
    p->vt = k_listener_base_vt2;
    p->creature = nullptr;
    p->vt = k_player_ctl_vt2;
    p->_08 = 0;
    watched_xform_construct(&p->xform);   // (src/engine/game/watched_xform.cpp)
    p->bones.max_sq = 0.0f;
    at<be<u32>>(g_005775b8, 0xa0) = 0u;
    at<bep<PlayerCtl2>>(g_005775b8, 0x3b0) = p;
}

// the hero creature's brain: GOW2's "tPlayerEffectSystem" (0x2c bytes; GOW1 PlayerBrain 0x38, whose bubbles and
// ripples it keeps)
struct PlayerEffects2 {
    bep<const void> vt;   // 0x00 0x512008 (base 0x512030)
    be<u32> _04;          // 0x04 0
    be<u32> _08[3];       // 0x08 0
    be<u32> _14;          // 0x14
    be<u32> _18;          // 0x18 0
    be<u32> _1c;          // 0x1c 0
    be<u32> _20, _24;     // 0x20
    be<u32> _28;          // 0x28 0
};
GOWC_SIZE(PlayerEffects2, 0x2c);
void player_effects_clear2(PlayerEffects2* e);
void player_effects_bind2(PlayerEffects2* e, u8* creature);
void player_effects_frame2(PlayerEffects2* e, u8* c);
void player_effects_destruct2(u8* e);   // 0xdf920 (below)
void player_effects_delete2(u8* e);     // 0xdf818 (below)
void effects_base_destruct2(u8* e);     // 0xdf7c8 (below)
void effects_base_destroy2(u8* e);       // 0xdf710 (below)
void player_effects_slot6_2(PlayerEffects2* e, u8* c);   // 0xde520 (below)
s32 player_effects_slot5_2(PlayerEffects2* e, u8* c);   // 0xde1d8 (below)

namespace {
const VFn k_effects_base_vt2[] = {reinterpret_cast<VFn>(effects_base_destruct2), reinterpret_cast<VFn>(effects_base_destroy2),
                                  sdk::pure_virtual_called, reinterpret_cast<VFn>(player_effects_clear2), sdk::pure_virtual_called, sdk::pure_virtual_called,
                                  sdk::pure_virtual_called, reinterpret_cast<VFn>(effects_slot7_clear2)};   // 0x512030
const VFn k_effects_vt2[] = {reinterpret_cast<VFn>(player_effects_destruct2), reinterpret_cast<VFn>(player_effects_delete2),
                             reinterpret_cast<VFn>(player_effects_bind2), reinterpret_cast<VFn>(player_effects_clear2), reinterpret_cast<VFn>(player_effects_frame2),
                             reinterpret_cast<VFn>(player_effects_slot5_2), reinterpret_cast<VFn>(player_effects_slot6_2),
                             reinterpret_cast<VFn>(effects_slot7_clear2)};   // 0x512008
}  // namespace

// @gow2 000df7c8 @gow2 000df778  the effect system base's destructor body (0xdf778, the vtable's slot 0, is the same code): its owned object cell (+4: a word holding an object)
// deactivated, destroyed and freed
void effects_base_destruct2(u8* e) {
    *reinterpret_cast<bep<const void>*>(e) = k_effects_base_vt2;
    if (auto* cell = ptr<bep<engine::ObjHdr>>(u32(*reinterpret_cast<be<u32>*>(e + 4)))) {
        engine::obj_deactivate_destroy(cell);
        mem::free_checked(cell);
    }
}

u32 std_effects_dead_fade2(u8* e, u8* c, f32 start, f32 len);   // 0xddfec (passive2.cpp)

// @gow2 000de1d8 @gow2 000de16c  the effect system's slot 5 (0xde1d8 branches to 0xde16c): the dead creature's fade
// over +0x20 / +0x24, then the creature's +0x168 / +0x364 / +0x368 (read before the fade) kept in +0x08 / +0x0c / +0x10
s32 player_effects_slot5_2(PlayerEffects2* e, u8* c) {
    const u32 st = *reinterpret_cast<be<u32>*>(c + 0x168);
    const u32 a = *reinterpret_cast<be<u32>*>(c + 0x364);
    const u32 b = *reinterpret_cast<be<u32>*>(c + 0x368);
    const u32 r = std_effects_dead_fade2(reinterpret_cast<u8*>(e), c, std::bit_cast<f32>(u32(e->_20)),
                                         std::bit_cast<f32>(u32(e->_24)));
    e->_08[2] = b;
    e->_08[0] = st;
    e->_08[1] = a;
    return s32(r);
}

// @gow2 000de520  the effect system's slot 6: +0x14 cleared, +0x20 / +0x24 from the creature's +0x3ac block (+0x44,
// +0x48), +0x18 bit 31 set
void player_effects_slot6_2(PlayerEffects2* e, u8* c) {
    e->_14 = 0u;
    const u32 blk = *reinterpret_cast<be<u32>*>(c + 0x3ac);
    e->_20 = u32(*ptr<be<u32>>(blk + 0x44));
    e->_24 = u32(*ptr<be<u32>>(u32(*reinterpret_cast<be<u32>*>(c + 0x3ac)) + 0x48));
    e->_18 = u32(e->_18) | 0x80000000u;
}

// @gow2 000df710  the effect system base's slot 1: the destructor body, then the base freed
void effects_base_destroy2(u8* e) {
    effects_base_destruct2(e);
    mem::free_checked(e);
}

// @gow2 000df4bc @gow2 000df2f8 @gow2 000dec9c  (GOW1 hero_bubbles_destruct 0xd54d4) the bubbles' instance (+0) deactivated when active and destroyed
void hero_bubbles_destruct2(u8* b) { engine::obj_deactivate_destroy(reinterpret_cast<bep<engine::ObjHdr>*>(b)); }

// @gow2 000df920 @gow2 000dfa20  the effect system's slot 0: its bubbles (+0x1c) ended and freed, its sound object (+0x28)
// deactivated when active, destroyed and cleared; then the base's end
void player_effects_destruct2(u8* e) {
    *reinterpret_cast<bep<const void>*>(e) = k_effects_vt2;
    if (u8* bub = ptr<u8>(u32(*reinterpret_cast<be<u32>*>(e + 0x1c)))) {
        hero_bubbles_destruct2(bub);
        mem::free_checked(bub);
    }
    engine::obj_deactivate_destroy(reinterpret_cast<bep<engine::ObjHdr>*>(e + 0x28));
    *reinterpret_cast<be<u32>*>(e + 0x28) = 0u;
    effects_base_destruct2(e);
}

// @gow2 000de23c  back to its pool (0x58ba78) of the heap holding it
void player_effects_free2(u8* e) {
    if (mem::Pool* pool = engine::dyna_pool_find(g_0058ba78, mem::heap_of(addr_of(e)))) mem::pool_free(pool, e);
}

// @gow2 000df818  slot 1: ... and freed
void player_effects_delete2(u8* e) {
    player_effects_destruct2(e);
    player_effects_free2(e);
}


// @gow2 000ddcac  (the tables' slot 3) the effect system's words cleared
void player_effects_clear2(PlayerEffects2* e) {
    e->_18 = 0;
    e->_08[0] = 0;
    e->_08[1] = 0;
    e->_08[2] = 0;
}

// @gow2 000ddcc4 @gow2 000ddcdc  (two identical copies) the base
void player_effects_base_construct2(PlayerEffects2* e) {
    e->vt = k_effects_base_vt2;
    e->_04 = 0;
    player_effects_clear2(e);
}

// @gow2 000ddd34 @gow2 000ddcf4
void player_effects_construct2(PlayerEffects2* e) {
    player_effects_base_construct2(e);
    e->vt = k_effects_vt2;
    e->_28 = 0;
    e->_1c = 0;
}

// ---- the water effects that follow the hero (GOW1 HeroBubbles / HeroRipples, player.cpp)

namespace {
// a named instance made and activated, at its origin (GOW1 spawn_named_fx; a missing one is written at 0x50 too)
engine::Instance* spawn_named_fx2(const char* name) {
    engine::Instance* in = nullptr;
    if (auto* def = static_cast<const engine::ObjDef*>(engine::find_named(name))) {
        engine::ObjClass* c = class_of(def);
        in = reinterpret_cast<engine::Instance*>(c->vt->create(c, def));
        engine::ObjClass* ic = class_of(in);
        ic->vt->activate(ic, reinterpret_cast<engine::ObjHdr*>(in));
    }
    in->local.m[15] = 1.0f;
    in->local.m[14] = 0.0f;
    in->local.m[12] = 0.0f;
    in->local.m[13] = 0.0f;
    engine::node_touch(in);
    return in;
}
// the instance's first emitter (GOW2 class 17, GOW1 19)
engine::Obj* first_emitter2(engine::Instance* in) {
    const u32 link = at<be<u32>>(in, 0xb8 + 4 * u32(engine::child_slot(17)));
    return link ? ptr<engine::Obj>(link - 0x14) : nullptr;
}
// @gow2 000dfb20  (GOW1 hero_bubbles_frame 0xd5c04, src/gow1/game/hero_bubbles_b.cpp) the bubbles' particle frame (arg:
// the HeroBubbles): GOW1's with the creature's water surface at +0x250 (GOW1 +0x21c) and a newborn's rise scaled by
// the group-0 time rate * the frame step. Checked against the asm (b158_diff: offsets and the rate only).
void hero_bubbles_frame2(f32 step, u32 arg, engine::C13Part* part) {
    auto* b = ptr<HeroBubbles>(arg);
    u8* cr = reinterpret_cast<u8*>(b->creature.get());
    engine::Model* model = reinterpret_cast<rope::Creature*>(cr)->instance->model.get();
    auto joint_pos = [&](s32 joint, f32 out[4]) {
        if (u64(model->stamp) != u64(engine::g_xform_stamp)) engine::model_update(model, engine::g_xform_stamp);
        const engine::Mat4& j = model->world_joints.get()[joint];
        out[0] = j.m[12];
        out[1] = j.m[13];
        out[2] = j.m[14];
        out[3] = j.m[15];
    };
    f32 limb[4][4];   // lMetatarsal, rMetatarsal, lwrist, rwrist
    f32 base[2][4];   // pelvis (for the feet), neck (for the wrists)
    if (f32(b->_20) >= 1.0f) {
        joint_pos(b->joints[0], limb[0]);
        joint_pos(b->joints[1], limb[1]);
        joint_pos(b->joints[2], base[0]);
        joint_pos(b->joints[3], limb[2]);
        joint_pos(b->joints[4], limb[3]);
        joint_pos(b->joints[5], base[1]);
        cr = reinterpret_cast<u8*>(b->creature.get());
    }
    s32 moved = 0;
    const f32 surface = *reinterpret_cast<const be<f32>*>(cr + 0x250);
    fx::BlockIter it;
    fx::block_iter_begin(&it, part, step);
    while (it.block) {
        const u8 f_age = it.format[0];
        f32 age = *ptr<be<f32>>(u32(it.base[2 + (f_age & 3)]) + (f_age & 0xf0) + 0xc);
        if (!(age >= 0.0f)) {
            // dead: born again while the amount lasts
            if (f32(b->_20) >= 1.0f) {
                moved += 1;
                const s32 seg = engine::rng_below(&engine::g_rng, 4);
                f32 t = engine::rng_next(&engine::g_rng);
                t = t * t;
                const f32* a = limb[seg];
                const f32* e = base[seg >> 1];
                const f32 py = std::fmaf(e[1] - a[1], t, a[1]);
                const f32 px = std::fmaf(e[0] - a[0], t, a[0]);
                const f32 pz = std::fmaf(e[2] - a[2], t, a[2]);
                const f32 r = engine::rng_next(&engine::g_rng);
                b->_20 = f32(b->_20) - 1.0f;
                const f32 rise = std::fmaf(r, 0.5f, 0.5f) * 16.0f * (f32(g_0056bafc[0]) * f32(g_0056baf0));
                be<f32>* p = fx::block_iter_write(it, it.format[1], 0xf0);
                p[2] = pz;
                p[0] = px;
                p[1] = py;
                be<f32>* v = fx::block_iter_write(it, it.format[2], 0xf0);
                v[1] = rise;
                v[2] = 0.0f;
                v[0] = 0.0f;
                age = 0.0f;
            }
        } else {
            age = age + 0.01f;
            const be<f32>* p = fx::block_iter_read(it, it.format[1], 0xf0);
            const be<f32>* v = fx::block_iter_read(it, it.format[2], 0xf0);
            if (age >= 1.0f || surface < f32(p[1])) {
                age = -1.0f;
            } else {
                moved += 1;
                const f32 nx = f32(p[0]) + f32(v[0]), ny = f32(p[1]) + f32(v[1]), nz = f32(p[2]) + f32(v[2]);
                be<f32>* o = fx::block_iter_write(it, it.format[1], 0xf0);
                o[2] = nz;
                o[0] = nx;
                o[1] = ny;
            }
        }
        *fx::block_iter_write(it, it.format[0], 0xfc) = age;
        fx::block_iter_next(it);
    }
    b->_28 = u32(s32(moved) + s32(u32(b->_28)));
    if (f32(b->_20) >= 1.0f) b->_20 = 0.0f;
}
const engine::C13PartFrameFn g_bubbles_frame2 = {hero_bubbles_frame2};   // the PS3's descriptor 0x51e668
const char* const k_bubble_joints2[] = {"lMetatarsal", "rMetatarsal", "pelvis", "lwrist", "rwrist", "neck",
                                        nullptr};   // 0x56c4d4
}  // namespace

// @gow2 000e11a4 @gow2 000dee90  (GOW1 hero_bubbles_construct 0xd7310) "gobubpart" bubbles at six joints (0x2c bytes)
void hero_bubbles_construct2(HeroBubbles* b, u8* creature) {
    b->creature = reinterpret_cast<rope::Creature*>(creature);
    b->fx = spawn_named_fx2("gobubpart");
    engine::Obj* e = first_emitter2(b->fx.get());
    b->emitter = e;
    at<bep<const engine::C13PartFrameFn>>(e, 0x180) = &g_bubbles_frame2;
    at<bep<void>>(e, 0x184) = b;
    b->_28 = 0;
    b->_20 = 0.0f;
    auto* m = ptr<engine::Model>(u32(at<be<u32>>(ptr<u8>(u32(at<be<u32>>(creature, 4))), 0xfc)));
    for (u32 i = 0; k_bubble_joints2[i]; i++) b->joints[i] = model_find_joint2(m, engine::name_hash(k_bubble_joints2[i], 0));
}

// @gow2 000e0d14 @gow2 000e0fac  (GOW1 hero_ripples_construct 0xd6fc8) "goRipples" at the pelvis ("Pelvis", else "JoPelvis1")
void hero_ripples_construct2(HeroRipples* r, u8* creature) {
    r->creature = reinterpret_cast<rope::Creature*>(creature);
    r->fx = spawn_named_fx2("goRipples");
    r->emitter = first_emitter2(r->fx.get());
    r->_10 = 0;
    auto* m = ptr<engine::Model>(u32(at<be<u32>>(ptr<u8>(u32(at<be<u32>>(creature, 4))), 0xfc)));
    r->pelvis = model_find_joint2(m, engine::name_hash("Pelvis", 0));
    if (s32(r->pelvis) >= 0) return;
    r->pelvis = model_find_joint2(ptr<engine::Model>(u32(at<be<u32>>(ptr<u8>(u32(at<be<u32>>(creature, 4))), 0xfc))),
                                  engine::name_hash("JoPelvis1", 0));
}

// @gow2 000e13a8  (GOW1 player_brain_bind; slot 2) the bubbles (+0x1c), the ripples (+4) and an empty class
// 0x15 node (+0x28) made once
void player_effects_bind2(PlayerEffects2* e, u8* creature) {
    if (!e->_1c) {
        auto* o = static_cast<HeroBubbles*>(mem::alloc(sizeof(HeroBubbles)));
        hero_bubbles_construct2(o, creature);
        e->_1c = addr_of(o);
    }
    if (!e->_04) {
        auto* o = static_cast<HeroRipples*>(mem::alloc(sizeof(HeroRipples)));
        hero_ripples_construct2(o, creature);
        e->_04 = addr_of(o);
    }
    if (e->_28) return;
    alignas(16) u8 d[0x58];
    engine::c26_def_init_empty2(d);
    engine::ObjClass* nc = class_of(d);
    auto* n = nc->vt->create(nc, reinterpret_cast<const engine::ObjDef*>(d));
    engine::ObjClass* c2 = class_of(n);
    c2->vt->activate(c2, n);
    e->_28 = addr_of(n);
}

namespace {
bool obj_active2(void* o) { return u16(at<be<u16>>(o, 4)) & engine::kObjStateActive; }
void obj_set_active2(void* o, bool on) {
    auto* h = static_cast<engine::ObjHdr*>(o);
    engine::ObjClass* c = class_of(o);
    if (on) c->vt->activate(c, h);
    else c->vt->deactivate(c, h);
}
f32 len3(f32 x, f32 y, f32 z) { return std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y))); }
f32 frame_dt2() { return f32(g_0056bafc[0]) * f32(g_0056baf0); }
void body_play_named2(u8* c, const char* name) {
    if (auto* d = engine::find_named(name)) engine::c26_obj_play2(ptr<void>(u32(at<be<u32>>(c, 0x1a0))), addr_of(d));
}
}  // namespace

// @gow2 000df094  (GOW1 hero_bubbles_fill 0xd523c; body in src/engine/game/hero_water_fx.cpp) every particle the
// bubbles' system holds restarted one step back, still
void hero_bubbles_fill2(HeroBubbles* b) {
    engine::hero_bubbles_fill_part(reinterpret_cast<engine::C13Part*>(b->emitter.get()));
}

// @gow2 000e02d0  (GOW1 hero_ripples_emit 0xd63a0; body in hero_water_fx.cpp) `rate` more ripples (the fraction kept
// in +0x10): each born now at `pos`, still
void hero_ripples_emit2(f32 rate, HeroRipples* r, engine::Vec4 pos) {
    engine::hero_ripples_emit_part(rate, &at<be<f32>>(r, 0x10), reinterpret_cast<engine::C13Part*>(r->emitter.get()), pos);
}

// @gow2 000df3b4  (GOW1 hero_bubbles_update 0xd53cc) the bubbles shown while their amount (+0x20) reaches 1 or +0x28
// asks for them (filled when they come up), else put away (their particles let go); +0x28 is cleared
void hero_bubbles_update2(HeroBubbles* b) {
    void* fx = b->fx.get();
    if (f32(b->_20) >= 1.0f || s32(b->_28) > 0) {
        if (!obj_active2(fx)) {
            hero_bubbles_fill2(b);   // 0xdf094
            obj_set_active2(b->fx.get(), true);
        }
    } else if (obj_active2(fx)) {
        engine::c13_part_release2(reinterpret_cast<engine::C13Part*>(b->emitter.get()));
        obj_set_active2(b->fx.get(), false);
    }
    b->_28 = 0;
}

// @gow2 000df578  (GOW1 hero_ripples_update 0xd564c) the ripples shown while their system has particles (+0x160),
// else put away
void hero_ripples_update2(HeroRipples* r) {
    void* fx = r->fx.get();
    if (at<be<u32>>(r->emitter.get(), 0x160) != 0u) {
        if (!obj_active2(fx)) obj_set_active2(fx, true);
    } else if (obj_active2(fx)) {
        engine::c13_part_release2(reinterpret_cast<engine::C13Part*>(r->emitter.get()));
        obj_set_active2(r->fx.get(), false);
    }
}

// @gow2 000e052c  (the ripples' part of GOW1 player_brain_after 0xd65fc) in the water (+0x168 & 0x380) or on a ledge
// (+0x368 & 0x4000): ripples at the water line (+0x250; under water (0x300) the last one, for half a second) the
// more the faster the hero (+0xe0) or what carries him (slot 13's +0x78 by +0x160 a step) moves, at the pelvis; then
// the ripples shown or put away
void hero_ripples_frame2(PlayerEffects2* e, u8* c) {
    auto* rip = ptr<HeroRipples>(u32(e->_04));
    const u32 st = at<be<u32>>(c, 0x168);
    if ((u32(at<be<u32>>(c, 0x368)) & 0x4000) || (st & 0x380)) {
        f32 surface = at<be<f32>>(c, 0x250);
        f32 since = 0.0f, left = 0.5f;
        if (st & 0x300) {
            since = f32(at<be<f32>>(rip, 0x18)) + frame_dt2();
            surface = at<be<f32>>(rip, 0x14);
            left = 0.5f - since;
        }
        at<be<f32>>(rip, 0x14) = surface;
        at<be<f32>>(rip, 0x18) = since;
        f32 speed = len3(at<be<f32>>(c, 0xe0), at<be<f32>>(c, 0xe4), at<be<f32>>(c, 0xe8));
        f32 s2 = 0.0f;
        if (u8* o = engine::vcall<u8*>(c, 13)) {
            const f32 k = at<be<f32>>(c, 0x160);
            s2 = len3(k * f32(at<be<f32>>(o, 0x78)), k * f32(at<be<f32>>(o, 0x7c)), k * f32(at<be<f32>>(o, 0x80))) /
                 frame_dt2();
        }
        if (!(s2 < speed)) speed = s2;
        engine::Model* model = ptr<engine::Instance>(u32(at<be<u32>>(c, 4)))->model.get();
        const s32 pelvis = rip->pelvis;
        if (u64(model->stamp) != u64(engine::g_xform_stamp)) engine::model_update(model, engine::g_xform_stamp);
        const engine::Mat4& jm = model->world_joints.get()[pelvis];
        const f32 k = left < 0.0f ? 0.0f : left * 60.0f;
        hero_ripples_emit2(std::fmaf(speed, 0.003125f, 0.05f) * k * frame_dt2(), rip,
                           engine::Vec4{jm.m[12], surface, jm.m[14], jm.m[15]});   // 0xe02d0
    }
    hero_ripples_update2(rip);
}

// @gow2 000e0888  (GOW1 player_brain_after 0xd65fc) the effect system's slot 4, after the creature's frame: what
// changed in its state (+0x168; kept at +8), +0x364 (kept at +0xc) and +0x368 (kept at +0x10) since the last frame:
// the landing effect and sound, the creature's named sound, the jump voice (or the jump out of the water), the camera
// going under water (its sounds) or not, the breath after a dive, the ledge landing; then the bubbles (more the faster
// it swims) and the ripples. (GOW2 has no kick charge loop or double-jump effect here.)
void player_effects_frame2(PlayerEffects2* e, u8* c) {
    const u32 f364 = at<be<u32>>(c, 0x364);
    const u32 st = at<be<u32>>(c, 0x168);
    const u32 f368 = at<be<u32>>(c, 0x368);
    if (u32(e->_08[0]) & 0xc) {
        if (st & 3) {
            const u32 hash = at<be<u32>>(ptr<u8>(u32(at<be<u32>>(c, 0x254)) + u32(g_0057685c)), 0);
            if (auto* entry = static_cast<u8*>(engine::find_named_hash2(hash, nullptr))) {
                auto* in = ptr<engine::Instance>(u32(at<be<u32>>(c, 4)));
                const u32 set = at<be<u32>>(c, 0x260);
                const engine::Mat4* m = &in->local;
                if (s16(in->joint) != engine::kJointNone) {
                    if (u64(in->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(in, engine::g_xform_stamp);
                    m = &in->world;
                }
                const engine::Vec4 pos{m->m[12], m->m[13], m->m[14], m->m[15]};
                const engine::Vec4 up{at<be<f32>>(c, 0x230), at<be<f32>>(c, 0x234), at<be<f32>>(c, 0x238),
                                      at<be<f32>>(c, 0x23c)};
                creature_land_fx2(entry, c, set, pos, up);
            }
        }
        if ((u32(e->_08[0]) & 0xc) && (st & 0x20)) creature_material_sound2(c, 6, 0);
    }
    if ((st & 0x400) && !(u32(e->_08[0]) & 0x400)) creature_named_sound2(c);
    if ((st & 4) && !(u32(e->_08[0]) & 4))
        body_play_named2(c, (u32(e->_08[0]) & 0x380) ? "SND_JUMPOUTWATER" : "SND_HERO_JUMPVOC");
    // the camera under water (its definition's flag 0x8000): the node's underwater sounds (+0xce: playing)
    u8* node = ptr<u8>(u32(e->_28));
    const bool sounding = s8(node[0xce]) > 0;
    if (!(u32(g_follow_vols2.flags) & 0x8000)) {
        if (sounding) engine::c26_obj_stop2(node);
    } else if (!sounding) {
        auto* h = reinterpret_cast<engine::ObjHdr*>(camera_volume_set2() + 4);
        engine::ObjClass* hc = class_of(h);
        hc->vt->slot_40(hc, h);
        engine::c26_obj_play_named2(ptr<void>(u32(e->_28)), "SND_SWIM_UW_LOOP");
        engine::c26_obj_play_named2(ptr<void>(u32(e->_28)), "SND_AMB_UNDERWATER_LP");
        engine::ObjClass* w = engine::obj_class_by_index(0x16);
        w->vt->slot_44(w);
    }
    if ((u32(e->_08[0]) & 0x200) && !(st & 0x200)) body_play_named2(c, "SND_HERO_BREATH_NORM");
    if ((f368 & 0x4000) && !(u32(e->_08[2]) & 0x4000) && (st & 0x104c)) hero_ledge_land2(reinterpret_cast<u8*>(e), c);
    if (auto* bub = ptr<HeroBubbles>(u32(e->_1c))) {
        if (st & 0x380) {
            const f32 speed = len3(at<be<f32>>(c, 0xe0), at<be<f32>>(c, 0xe4), at<be<f32>>(c, 0xe8));
            bub->_20 = std::fmaf(std::fmaf(speed * 0.5f, 0.0625f, 0.5f) * 60.0f, frame_dt2(), f32(bub->_20));
            if ((f364 & 0x1000) && (u32(e->_08[1]) & 0x800)) bub->_20 = f32(bub->_20) + 100.0f;
        }
        hero_bubbles_update2(bub);
    }
    if (e->_04) hero_ripples_frame2(e, c);
    e->_08[2] = f368;
    e->_08[0] = st;
    e->_08[1] = f364;
}

namespace {
// @gow2 000de2a0  a pad brain from its pool of the level's heap (null when it has none)
void* pad_brain_alloc2(u8* level) {
    mem::Pool* pool = engine::dyna_pool_find(g_0058ba78, ptr<mem::Heap>(u32(at<be<u32>>(level, 0x9c))));
    return pool ? mem::pool_alloc(pool) : nullptr;
}
}  // namespace

// @gow2 00091274  (GOW1 player_bind 0x7b2c8) the hero: the instance on time group 2, the model's bone lengths, the
// "CRT_Hero" creature with the pad brain (both from the current level's dyna pools), health from the global stats,
// scale 1 / shadow 10, its second body, the "goTargetLK" target (off), a class 26 node, the "MAT_swordtrail" class-25
// object, the stats; the parts woken
void player_bind2(PlayerCtl2* p, engine::Obj* owner) {
    auto* in = ptr<engine::Instance>(u32(at<be<u32>>(owner, 0x18)));
    at<be<u32>>(in, 0xec) = u32(at<be<u32>>(in, 0xec)) | 1;
    engine::instance_set_time_group2(in, 2);
    p->_08 = u32(g_pad_channels2);
    model_bone_weights2(in->model.get(), &p->bones);

    void* tmpl = engine::find_named2("CRT_Hero", nullptr);
    void* brain = pad_brain_alloc2(world_current_level());
    player_effects_construct2(static_cast<PlayerEffects2*>(brain));
    auto* c = static_cast<u8*>(creature_alloc2(world_current_level()));
    creature_construct2(c, owner, static_cast<u8*>(tmpl), brain, 1);
    p->creature = c;
    if (c) at<bep<PlayerCtl2>>(c, 0x1b0) = p;
    at<be<u32>>(ptr<u8>(u32(at<be<u32>>(c, 0x1c4))), 8) = addr_of(&p->xform);

    u8* glob = ptr<u8>(u32(g_00576790));
    const s32 rel = s32(u32(at<be<u32>>(glob, 0)));
    const u8* hero_stats = rel ? glob + (rel >> 12) : nullptr;
    const f32 health = f32(s16(u16(*reinterpret_cast<const be<u16>*>(hero_stats))));
    at<be<f32>>(c, 0x174) = health;
    engine::actor_set_164(reinterpret_cast<engine::Actor*>(c), health);
    creature_movement_setup2(1.0f, 10.0f, c, 0x6bfffb);
    at<be<u32>>(c, 0x278) = 0x500000u;
    at<be<u32>>(c, 0x1a4) = addr_of(actor_make_body2(in, nullptr));

    engine::Instance* target = engine::instance_from_name2("goTargetLK");
    p->target = target;
    engine::ObjClass* tc = class_of(target);
    tc->vt->deactivate(tc, reinterpret_cast<engine::ObjHdr*>(target));
    p->target_off = 1;
    p->_4c = 0;
    p->_50 = 0;

    alignas(16) u8 nd[0x58];
    engine::c26_def_init2(nd, 8.0f, 30.0f, 0);
    engine::ObjClass* nc = class_of(nd);
    auto* node = reinterpret_cast<engine::Node*>(nc->vt->create(nc, reinterpret_cast<const engine::ObjDef*>(nd)));
    p->body = node;
    engine::emitter_set_98(reinterpret_cast<u8*>(node), 0x400);
    node = reinterpret_cast<engine::Node*>(p->body.get());
    node->joint = s16(-1);
    engine::node_touch(node);
    engine::ObjClass* bc = class_of(p->body.get());
    bc->vt->activate(bc, reinterpret_cast<engine::ObjHdr*>(p->body.get()));
    p->_40 = 0;
    p->_3c = 0;

    // the sword trail's definition (class 0x19, 0xa0 bytes): an identity transform, the material's name
    alignas(16) u8 def[0xa0] = {};
    at<be<u32>>(def, 0x00) = 0x000b0019u;
    at<be<s32>>(def, 0x04) = -1;
    at<be<s16>>(def, 0x08) = 0;
    at<be<s16>>(def, 0x0a) = -1;
    at<be<u32>>(def, 0x0c) = 0u;
    for (u32 i = 0; i < 16; i++) at<be<f32>>(def, 0x10 + 4 * i) = (i % 5) == 0 ? 1.0f : 0.0f;
    at<be<u32>>(def, 0x50) = 0xa0u;
    def[0x54] = 0;
    at<be<f32>>(def, 0x6c) = 0.32f;
    at<be<u32>>(def, 0x70) = 0u;
    char name[0x18];
    std::strncpy(name, "MAT_swordtrail", sizeof name);
    name[0x17] = 0;
    std::memcpy(def + 0x84, name, sizeof name);
    at<be<u32>>(def, 0x9c) = 2u;
    at<be<f32>>(def, 0x80) = 1.0f;
    at<be<f32>>(def, 0x74) = 1.0f;
    at<be<f32>>(def, 0x78) = 1.0f;
    at<be<f32>>(def, 0x7c) = 1.0f;
    void* trail = mem::heap_alloc(mem::heap_current(), 0x8c, 0x10);
    engine::trail_def_init2(static_cast<u8*>(trail), def, 2, 1);
    p->trail = trail;
    engine::ObjClass* xc = class_of(trail);
    u8* made = reinterpret_cast<u8*>(xc->vt->create(xc, static_cast<const engine::ObjDef*>(trail)));
    u8* hdr = nullptr;
    if (made) {
        p->trail_made = made - 8;
        if (made - 8) hdr = made;
    } else {
        p->trail_made = nullptr;
    }
    engine::ObjClass* hc = class_of(hdr);   // (a null object: the PS3 reads its class at address 2)
    hc->vt->activate(hc, reinterpret_cast<engine::ObjHdr*>(hdr));

    hero_stats_start2(reinterpret_cast<u8*>(p));
    u8* blk = ptr<u8>(u32(at<be<u32>>(c, 0x3ac)) + 0x54);
    const u32 off = at<be<u32>>(blk, 0);
    p->_34 = off ? off + addr_of(blk) : 0u;
    instance_wake_parts2(in, 1);
}

namespace {
// @gow2 000fa7c4  (GOW1 player_enter 0xe0494) the hero is made; the move state reset; idle first
HfsmState* player_enter2(engine::Behaviour* b, Hfsm* h, HfsmMsg*) {
    auto* pl = static_cast<Player2*>(b);
    player_bind2(&pl->ctl, &h->obj);
    auto* in = ptr<u8>(u32(at<be<u32>>(&h->obj, 0x18)));
    at<be<u32>>(in, 0xec) = u32(at<be<u32>>(in, 0xec)) | 1;
    pl->idle._04 = 0;
    pl->move._0c = -1;
    pl->move._04 = 0;
    pl->move._08 = -1;
    actor_wake_tree2(reinterpret_cast<u8*>(pl->ctl.creature.get()));
    return &pl->idle;
}

void player_destruct2(engine::Behaviour* b);
void player_destroy2(engine::Behaviour* b);
const engine::BehaviourVt k_player_vt2 = {player_destruct2, player_destroy2, player_enter2};   // 0x512840

// @gow2 003b1ff4  (GOW1 0x362d54) the hero listener destroyed, back to the base table
void player_destruct2(engine::Behaviour* b) {
    b->vt = &k_player_vt2;
    player_ctl_destruct2(&static_cast<Player2*>(b)->ctl);
    b->vt = &engine::k_behaviour_base_vt2;
}

// @gow2 000fa634  back to the "hfsmPlayer" pool of the heap holding it
void player_free2(engine::Behaviour* b) {
    if (mem::Pool* pool = engine::dyna_pool_find(g_0058ccc0 + 4, mem::heap_of(addr_of(b)))) mem::pool_free(pool, b);
}

// @gow2 003b1b4c  ... and freed
void player_destroy2(engine::Behaviour* b) {
    player_destruct2(b);
    player_free2(b);
}

// @gow2 000fa698  a Player from the "hfsmPlayer" pool of the level's heap (null when it has none)
Player2* player_alloc2(u8* level) {
    mem::Pool* pool = engine::dyna_pool_find(g_0058ccc0 + 4, ptr<mem::Heap>(u32(at<be<u32>>(level, 0x9c))));
    return pool ? static_cast<Player2*>(mem::pool_alloc(pool)) : nullptr;
}
}  // namespace

// @gow2 000fa6e8  (GOW1 player_create 0xe03d0) Player's behaviour-type create slot
void* player_create2(behavior::BehaviorType*) {
    Player2* pl = player_alloc2(world_current_level());
    pl->vt = &k_player_vt2;
    player_ctl_construct2(&pl->ctl);
    pl->root.vt = &k_player_root_vt2;
    pl->move.vt = &k_player_move_vt2;
    pl->move.parent = &pl->root;
    pl->idle.vt = &k_player_idle_vt2;
    pl->idle.parent = &pl->move;
    pl->s1bc.vt = &k_player_s1bc_vt2;
    pl->s1bc.parent = &pl->root;
    pl->s1c8.parent = &pl->root;
    pl->s1c8.vt = &k_player_s1c8_vt2;
    return pl;
}

}  // namespace gowc::game
