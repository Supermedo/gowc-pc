// SuperMedo God of War Collection PC - decompiled GOW1: the creature actor and the ground shadow helpers
// (PS3 0x7ffa8-0x8c77c). The tail of the "rope" translation unit is not ropes at all: it is the
// PhysActor-derived creature base class (vtable 0x4d2098, 0x340 bytes from the pool 0x53ae1c; "ANIStand",
// health 30, a brain object at +0x318), the player's soldier form derived from it (vtable 0x4d2140, "Player
// Soldier Tweaks") and the helpers of the BAR button-mash meter ("/GlobGame/BAR"). The float code keeps the PS3's fused multiply-adds, operand order and NaN behaviour.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "gow1/engine/pc_frames.h"
#include "gow1/game/game_object.h"
#include "gow1/foe/actor_util.h"
#include "gow1/foe/combat_ctl.h"
#include "gow1/foe/ai_brain.h"
#include "gow1/foe/group_link.h"
#include "gow1/rope/rope.h"
#include "gow1/engine/object.h"
#include "gow1/game/player.h"
#include "gow1/engine/stencil_volume.h"
#include "gow1/core/quat.h"
#include "gow1/rope/creature.h"
#include "gow1/rope/bmi.h"
#include "gow1/core/quat.h"
#include "gow1/core/trig.h"
#include "gow1/engine/c13_part.h"
#include "gow1/engine/collision.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/instance.h"
#include "gow1/engine/model.h"
#include "engine/game/aim_joint.h"
#include "gow1/render/view.h"
#include "gow1/engine/model_obj.h"
#include "gow1/engine/name_hash.h"
#include "gow1/engine/util_rng.h"
#include "gow1/render/video.h"
#include "gow1/render/view.h"
#include "gow1/game/actor.h"
#include "gow1/mem/heap.h"
#include "gow1/magic/berserk_blade.h"
#include "sdk/cxxrt.h"
#include "gow1/game/combat_ctl.h"
#include "gow1/game/creature_aura.h"
#include "gow1/game/creature_group_link.h"
#include "gow1/game/level_system.h"
#include "gow1/engine/coll_query.h"

using gowc::engine::Vec4;
using gowc::engine::Mat4;

extern "C" {
// not decompiled yet
extern gowc::be<gowc::u32> g_00539c40;          // offset of the flag word in a collision material record
extern gowc::be<gowc::u32> g_00563984;          // the default level
extern gowc::bep<void> g_hero_cam;              // the camera system (+8: the camera)
extern gowc::be<gowc::f32> g_0052b750;          // the frame's scaled step
extern gowc::be<gowc::u32> g_0052bbe8;
extern gowc::be<gowc::u16> g_0050511c;          // health regained per 1/60 s
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053b180;   // the MFX template (game_templates.cpp)
extern gowc::be<gowc::u32> g_00539c60;          // offset of the second flag word in a collision material
extern gowc::be<gowc::u32> g_player_obj;          // the player object (+4 its creature)
extern gowc::u8 g_0053aaa4[];                   // the player's state
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053afa0;   // the creature templates
extern gowc::be<gowc::u16> g_005056a8;          // "Player Soldier Tweaks": the template entry the player uses
extern gowc::bep<const char> g_ares_camera[3];   // the Ares camera: name, object, joint (camera_mode.cpp)
extern gowc::bep<void> g_0053a6b4;              // the object handle table (level_loader.cpp)
extern gowc::u8 g_00505050[];                   // the difficulty (globgame_vars.cpp)
extern gowc::u8 g_00539c04[];                   // per difficulty, 12 bytes: +4 the scale of hits taken
extern gowc::be<gowc::u32> g_00539c3c;               // the ground material flags' base
extern gowc::be<gowc::f32> g_00539bf8;          // the gravity scale
extern gowc::be<gowc::f32> g_00539c34;          // the steepest ground a landing keeps its feet on
}

namespace gowc::game {
void ares_cam_bind(void* soldier);   // 0x56a68 game/camera_b.cpp: the Ares camera follows this soldier
void ares_cam_release();             // 0x56380 game/camera_b.cpp: the Ares camera let go
struct PlayerStatsTweaks;
extern PlayerStatsTweaks g_player_stats_tweaks;   // 0x53a710 effects_misc.cpp
}

namespace gowc::game {
struct CombatFileStatics;
extern CombatFileStatics g_combat_files;   // 0x560a48 behaviours.cpp: +0 the count, +4 the files
}

namespace gowc::game {
u8* level_perm_or_innermost();   // 0x36de8 level_loader.cpp
void cam_volume_select(const char* name, u32 cut);   // 0x517b0 hero_camera.cpp
}

namespace gowc::engine {
// actor.cpp (not in actor.h)
void actor_set_xform(Actor* a, const Mat4* m);                   // 0x60db4
Vec4* actor_point(Vec4* out, Actor* a, Vec4 off, f32 t);         // 0x46fb8
void actor_show_circle(Actor* a, u32 on);                        // 0x6112c
void actor_set_164(Actor* a, f32 v);                             // 0x5f8bc
void actor_untie(Actor* a);                                      // 0x5faac
}

namespace gowc::engine {
u32 actor_slot_ret0(Actor*);            // actor.cpp
void actor_slot_nop(Actor*);
f32 actor_slot_one(Actor*);
void actor_set_facing(Actor* a, Vec4 v);
void phys_actor_reset(PhysActor* a);    // 0x472fc
}

extern "C" {
}

namespace gowc::game {
struct CreatureStance;
CreatureStance* stance_alloc(u32 size);   // 0xbb9d8 game/creature_stance.cpp
void stance_construct(CreatureStance* s, u8* creature, u32 n, u16 kind, const char* stand, u32 data);   // 0xbcdb0
void stance_reset(CreatureStance* s);      // 0xbcc90
const char* stance_state_table();          // 0x52bfa4 the "ANIStand".. state records (game/creature_stance.cpp)
}

namespace gowc::game {
struct PlayerCtl;
f32 player_health_full(PlayerCtl* p);   // 0x72118 player.cpp
void player_stats_reset(PlayerCtl* p);  // 0x789ec player.cpp
void player_rage_set(PlayerCtl* p, u32 on);   // 0x77c6c player.cpp
}  // namespace gowc::game

namespace gowc::rope {

using engine::Actor;
using engine::Instance;
using engine::Node;
using engine::Obj;
using engine::PhysActor;
using engine::vcall;

namespace {

constexpr u16 kMsgKill = 0x407;      // fn_001414b4: the instance dies
constexpr u16 kMsgRelease = 0x40c;   // ... drops a spawned object

void post(Instance* in, u16 type) {
    engine::InstanceEvent m{};
    m.type = type;
    engine::message_post(g_006cffd0[0x15].get(), in, &m);
}

// the first object of class `cls` under an instance (null: none)
template <class T = u8>
T* child_of(Instance* in, u32 cls) {
    const u32 l = addr_of(in->children[engine::child_slot(cls)].get());
    return l ? ptr<T>(l - 0x14) : nullptr;
}

f32 len3(f32 x, f32 y, f32 z) { return std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y))); }

template <class T>
T& fld(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }

}  // namespace

using engine::ActorFn;
#define AF(f) reinterpret_cast<ActorFn>(f)
// the same slots as 0x4d1498 (written back by the destructor)
static const ActorFn k_phys_actor_vt[] = {
    AF(engine::phys_actor_destruct), AF(engine::phys_actor_delete), sdk::pure_virtual_called, AF(engine::phys_actor_reset), AF(engine::phys_actor_up), AF(engine::phys_actor_place),
    AF(engine::actor_slot_ret0), AF(engine::actor_slot_nop), AF(foe::actor_hurt), AF(engine::actor_set_facing),
    sdk::pure_virtual_called, sdk::pure_virtual_called, sdk::pure_virtual_called, sdk::pure_virtual_called, sdk::pure_virtual_called, sdk::pure_virtual_called, sdk::pure_virtual_called,
    AF(engine::actor_slot_nop), AF(engine::actor_slot_nop), AF(engine::actor_slot_nop),
    AF(engine::actor_slot_ret0), sdk::pure_virtual_called, sdk::pure_virtual_called, sdk::pure_virtual_called, sdk::pure_virtual_called, AF(engine::actor_slot_one),
    AF(engine::actor_slot_ret0), AF(engine::actor_slot_ret0), AF(engine::actor_slot_ret0), AF(foe::actor_aim_point),
    AF(engine::actor_slot_ret0),
};


u32 creature_update(Creature* c, u32 arg);   // 0x886b4 (below)

namespace {
// the template entry's data
u8* tdata(const Creature* s) { return ptr<u8>(u32(*reinterpret_cast<const be<u32>*>(
    reinterpret_cast<const u8*>(s->tmpl.get()) + 8))); }
template <class T>
T tget(const Creature* s, u32 off) { return *reinterpret_cast<const T*>(tdata(s) + off); }
// the speed: 0.75 .. 1 by the health left (slot 25), times +0x158
f32 creature_speed(Creature* s) { return std::fmaf(vcall<f32>(s, 25), 0.25f, 0.75f) * f32(s->_158); }
void set_move(Creature* s, u16 code) { fld<be<u16>>(s->stance.get(), 0xd8) = code; }
}  // namespace

bep<mem::Pool> g_bar_soldier_pool;   // @gow1 0053ae1c @gow2-twin 00576c68 the soldiers' pool (0x340 bytes)
bep<mem::Pool> g_bar_small_pool;   // @gow1 0053ae20 the 0x30-byte pool
be<u32> g_bar_box_centred;   // @gow1 0053ae24 the last box was centred on the body joint
be<s32> g_bar_box_wait;      // @gow1 0053ae28 frames the plain box has been held back

// ---------------------------------------------------------------------------------------------------------
// ground shadows (class 39 objects): the plane they fall on

// The ray's report: materials flagged 0x100 do not catch shadows.
// @gow1 0007ffa8
s32 shadow_ray_report() {
    const u32 f = *ptr<be<u32>>(u32(engine::g_coll_hit.material) + u32(g_00539c40));
    return (f & 0x100) ? engine::kCollContinue : 0;
}

// Points the shadow of `in` (its class 39 object, and those of its child instances) at the ground under
// `at`: a ray from `at` away from the shadow's light (128 long, shorter towards the end of the shadow's
// reach seen from the camera), else the actor's own ground plane (state bits 0..1). The two records at
// `extra` +0xc and +0x40 get the plane and the light too. Mode 2 while the actor's state bit 31 is set.
// @gow1 0007ffe0
void shadow_set_ground(Instance* in, Vec4 at, u8* extra, PhysActor* actor) {
    u8* sh = child_of(in, 39);
    if (!sh) return;
    u8* cam = nullptr;
    if (g_hero_cam) cam = fld<bep<u8>>(g_hero_cam.get(), 8);
    s32 hit = 0;
    // with nothing found the PS3 stores its registers as they are: the point's z, y, x, and for d and the
    // light whatever the caller left in f31 / f22..f26 (0 here)
    f32 px = at.z, py = at.y, pz = at.x, d = 0.0f;
    f32 lx = 0.0f, ly = 0.0f, lz = 0.0f, lw = 0.0f;
    if (fld<be<u32>>(sh, 0x12c) != 0) {
        const f32 x = at.x, y = at.y, z = at.z, w = at.w;
        lx = fld<be<f32>>(sh, 0xfc);
        ly = fld<be<f32>>(sh, 0x100);
        lz = fld<be<f32>>(sh, 0x104);
        lw = fld<be<f32>>(sh, 0x108);
        f32 dy = y - ly, dx = x - lx, dz = z - lz;
        const f32 len = len3(dx, dy, dz);
        if (len != 0.0f) {
            const f32 inv = 1.0f / len;
            dz = dz * inv;
            dx = dx * inv;
            dy = dy * inv;
        }
        const f32 cy = y - f32(fld<be<f32>>(cam, 0x54));
        const f32 cx = x - f32(fld<be<f32>>(cam, 0x50));
        const f32 cz = z - f32(fld<be<f32>>(cam, 0x58));
        const f32 dist = len3(cx, cy, cz) * 0.0625f;
        const f32 reach = engine::stencil_volume_far(reinterpret_cast<const engine::StencilVolume*>(sh));
        f32 ray = 128.0f;
        bool cast = true;
        if (!(dist <= reach)) {
            const f32 k = std::fmaf(reach, 1.1f, -dist) / (reach * 0.1f);
            if (k <= 0.0f) cast = false;
            ray = k * 128.0f;
        }
        if (cast) {
            engine::CollQuery& q = engine::g_coll_query;
            q._00 = 0x80000000u;
            q._10[5] = 0;
            q.mask = 0x0d330042u;
            q.report = shadow_ray_report;
            q.flags = 2;
            for (int i = 0; i < 5; ++i) q._10[i] = 0;
            const Vec4 to{std::fmaf(dx, ray, x), std::fmaf(dy, ray, y), std::fmaf(dz, ray, z),
                          std::fmaf(ray, w - lw, w)};
            if (gowc::engine::level_hit_segment(gowc::ptr<gowc::engine::ObjClass>(u32(g_00563984)), at, to) != 0) {
                const engine::CollHit& h = engine::g_coll_hit;
                hit = 1;
                py = h.normal.y;
                px = h.normal.x;
                pz = h.normal.z;
                d = -std::fmaf(pz, f32(h.point.z), std::fmaf(px, f32(h.point.x), py * f32(h.point.y)));
            } else if (actor && (u32(actor->state) & 3)) {
                const be<f32>* p = &actor->instance->local.m[12];
                hit = 1;
                py = actor->_1fc.y;
                px = actor->_1fc.x;
                pz = actor->_1fc.z;
                d = -std::fmaf(pz, f32(p[2]), std::fmaf(px, f32(p[0]), py * f32(p[1])));
            } else {
                // a miss keeps the point (in the registers' order)
                px = z;
                py = y;
                pz = x;
            }
        }
    }
    const s32 mode = (actor && s32(u32(actor->state)) < 0) ? 2 : 1;
    auto mark = [&](u8* s) {
        fld<be<s32>>(s, 0x13c) = mode;
        const u32 f = fld<be<u32>>(s, 0x138);
        fld<be<u32>>(s, 0x138) = hit ? (f | 1u) : (f & ~1u);
        fld<be<f32>>(s, 0xdc) = px;
        fld<be<f32>>(s, 0xe0) = py;
        fld<be<f32>>(s, 0xe4) = pz;
        fld<be<f32>>(s, 0xe8) = d;
    };
    mark(sh);
    if (extra) {
        for (u32 o = 0; o <= 0x34; o += 0x34) {
            u8* r = fld<bep<u8>>(extra, o + 0xc);
            if (!r) continue;
            game::effect_set_grounded(r, hit);
            fld<be<f32>>(r, 0x60) = px;
            fld<be<f32>>(r, 0x64) = py;
            fld<be<f32>>(r, 0x68) = pz;
            fld<be<f32>>(r, 0x6c) = d;
            fld<be<f32>>(r, 0x70) = lx;
            fld<be<f32>>(r, 0x74) = ly;
            fld<be<f32>>(r, 0x78) = lz;
            fld<be<f32>>(r, 0x7c) = lw;
        }
    }
    for (void* l = in->children[engine::child_slot(1)].get(); l; l = static_cast<bep<void>*>(l)->get()) {
        u8* s = child_of(reinterpret_cast<Instance*>(engine::obj_from_link(l)), 39);
        if (s) mark(s);
    }
}

// A script callback: the shadow of the object's instance on the ground under one of its joints (+0x46).
// @gow1 00080534
void shadow_at_joint(void*, u8* o) {
    Instance* in = fld<bep<Instance>>(o, 0x18);
    const u16 j = fld<be<u16>>(o, 0x46);
    engine::Model* m = in->model;
    if (u64(m->stamp) != u64(engine::g_xform_stamp)) engine::model_update(m, engine::g_xform_stamp);
    const Mat4& w = m->world_joints.get()[j];
    shadow_set_ground(in, *reinterpret_cast<const Vec4*>(&w.m[12]), nullptr, nullptr);
}

// A script callback: plays a random other clip of the object's animation player whenever the current one
// ends or its time went backwards. st: { last time, last clip }.
// @gow1 0008065c
void anim_random_clip(be<u32>* st, u8* o) {
    Obj* anim = child_of<Obj>(fld<bep<Instance>>(o, 0x18), 3);
    if (!anim) return;
    const f32 t = ::gowc::engine::anim_player_time(anim);
    const f32 len = engine::anim_player_length(anim);
    if (t >= len || f32(*reinterpret_cast<be<f32>*>(&st[0])) > t) {
        const u32 n = fld<be<u32>>(fld<bep<u8>>(anim, 0x1c).get(), 0x14);
        if (n > 1) {
            s32 c;
            do {
                c = engine::rng_below(&engine::g_rng, n);
            } while (s32(u32(st[1])) == c);
            st[1] = u32(c);
            engine::anim_play_clip(anim, u32(c), nullptr, 0, 1, 0);
        }
    }
    *reinterpret_cast<be<f32>*>(&st[0]) = t;
}

// A model part back to its rest pose: flags, position (0, 0, 0, 1).
// @gow1 00080778
void part_reset_pose(u8* part) {
    fld<be<u32>>(part, 0xd4) = 1;
    const u64 c0 = fld<be<u64>>(part, 0xc0);
    fld<be<u64>>(part, 0xc8) = u64(fld<be<u64>>(part, 0xc8)) & 0xbffffffffffff7fbull;
    fld<be<u64>>(part, 0xc0) = (c0 | 0x4000000000000000ull) & ~0x804ull;
    engine::c13_part_set_layer_mode(reinterpret_cast<engine::C13Part*>(part), 1);
    be<f32>* p = &fld<be<f32>>(part, 0x50);
    p[0] = 0.0f;
    p[3] = 1.0f;
    p[2] = 0.0f;
    p[1] = 0.0f;
    engine::node_touch(reinterpret_cast<Node*>(part));
}

// Every class 15 and 19 part of the object's instance to its rest pose, the instance to the origin.
// @gow1 00080858
void parts_reset_pose(u8* o) {
    Instance* in = fld<bep<Instance>>(o, 0x18);
    for (void* l = in->children[engine::child_slot(15)].get(); l; l = static_cast<bep<void>*>(l)->get())
        part_reset_pose(static_cast<u8*>(l) - 0x14);
    in = fld<bep<Instance>>(o, 0x18);
    for (void* l = in->children[engine::child_slot(19)].get(); l; l = static_cast<bep<void>*>(l)->get())
        part_reset_pose(static_cast<u8*>(l) - 0x14);
    in = fld<bep<Instance>>(o, 0x18);
    in->local.m[15] = 1.0f;
    in->local.m[14] = 0.0f;
    in->local.m[12] = 0.0f;
    in->local.m[13] = 0.0f;
    engine::node_touch(in);
}

// @gow1 00080980 @gow1 000809c0 @gow2-open 0013ed9c @gow2-open 0013eddc
void anim_random_clip_reset(be<u32>* st, u8* o) {
    parts_reset_pose(o);
    *reinterpret_cast<be<f32>*>(&st[0]) = -1.0f;
    st[1] = 0xffffffffu;
}

// @gow1 00080a00 @gow1 00080a3c @gow2-open 0013ee58
void parts_reset_pose_hide(void*, u8* o) {
    parts_reset_pose(o);
    fld<be<u16>>(o, 4) = u16(fld<be<u16>>(o, 4)) | 3;
}

// slot 19: the mini-game circle bit of the mode
// @gow1 00080a78
void creature_set_circle_bit(Creature* s, u32 on) {
    if (on) {
        s->mode = u8(s->mode | 2);
        return;
    }
    s->mode = u8(s->mode & ~2);
}

// @gow1 00080aa4
void creature_free_308(Creature* s) {
    if (u8* o = s->_308) vcall<void>(o, 1);
    s->_308 = nullptr;
}

// Lands from a fall: stand-up move 0x14 (lean within +-16) or 0x13.
// @gow1 00080b08
void creature_land(Creature* s) {
    u32 f = u32(s->flags) | 0x18;
    const bool b20 = f & 0x100000;
    f &= ~2u;
    s->flags = f;
    if (b20) {
        s->flags = f & ~0x100000u;
        s->state = u32(s->state) & ~0x1000u;
    }
    s->state = (u32(s->state) & 0xfffff800u) | 4;
    const f32 lean = s->_248.z;
    set_move(s, (lean > -16.0f && lean < 16.0f) ? 0x14 : 0x13);
    s->_150 = tget<be<f32>>(s, 0xc4);
}

// @gow1 00080bb4
void creature_set_template(Creature* s, vfs::TemplateInstance* t) {
    s->tmpl = t;
    game::combat_ctl_set_file(reinterpret_cast<game::CombatCtl*>(s->anim_ctl.get()), s32(*reinterpret_cast<const be<u32>*>(ptr<u8>(u32(fld<be<u32>>(t, 8))) + 0x240)));
}

// Gets up: ground contact dropped; move 0x11 (lean within +-16) or 0x10, or 0x8fe5c (flags2 bit 3).
// @gow1 00080bec
void creature_get_up(Creature* s) {
    s->_1fc = Vec4{0.0f, 0.0f, 0.0f, 0.0f};
    s->_220 = 0;
    s->_22c = 0;
    s->_23c = 0;
    s->_238 = 0;
    if (u32(s->flags2) & 8) {
        creature_begin_slide(s);
        return;
    }
    s->timer = 0.0f;
    s->flags = u32(s->flags) & ~0x1au;
    s->state = (u32(s->state) & 0xfffff800u) | 4;
    const f32 lean = s->_248.z;
    u16 code = 0x11;
    if (!(lean > -16.0f) || !(lean < 16.0f)) code = 0x10;
    set_move(s, code);
    s->_150 = tget<be<f32>>(s, 0xc4);
}

// Knocked down: move 0x25, state 2; the clip stops unless it is a hold (kind 2) or still running.
// @gow1 00080cd4
void creature_knock_down(Creature* s) {
    s->flags = u32(s->flags) & 0xffeffff7u & 0xfedffcfdu;
    s->_150 = 1e13f;
    s->state = (u32(s->state) & 0xffffe800u) | 2;
    set_move(s, 0x25);
    u8* a = s->anim_ctl;
    if (fld<be<u32>>(a, 0x4c) != 0) {
        if (fld<u8>(fld<bep<u8>>(a, 0x54).get(), 0x13) == 2) return;
        if (f32(fld<be<f32>>(fld<bep<u8>>(a, 0x48).get(), 0x164)) <= 0.0f) return;
    }
    game::combat_ctl_stop(reinterpret_cast<game::CombatCtl*>(a));
}

// slot 18
// @gow1 00080d7c
void creature_slot18(Creature* s) {
    s->state = u32(s->state) & ~0x10000000u;
    engine::actor_wake(reinterpret_cast<engine::PhysActor*>(s));
}

// slot 17
// @gow1 00080db8
void creature_slot17(Creature* s) {
    s->state = u32(s->state) | 0x10000000u;
    foe::actor_sleep_tree(s);
}

// `to` turned towards `from` until at most `max` radians apart (unchanged if already within).
// @gow1 00080df0
Vec4* vec_turn_within(f32 max, Vec4* out, Vec4 from, Vec4 to) {
    const f32 ax = from.x, ay = from.y, az = from.z;
    const f32 bx = to.x, by = to.y, bz = to.z, bw = to.w;
    const f32 ang = ::gowc::math::acos_poly(std::fmaf(bz, az, std::fmaf(bx, ax, by * ay)));
    if (ang <= max) {
        *out = Vec4{bx, by, bz, bw};
        return out;
    }
    const f32 cy = std::fmaf(bx, az, -(bz * ax));
    const f32 cx = std::fmaf(bz, ay, -(by * az));
    f32 cz = std::fmaf(by, ax, -(bx * ay));
    const f32 len = std::sqrt(std::fmaf(cz, cz, std::fmaf(cx, cx, cy * cy)));
    f32 nx = cx, ny = cy;
    if (len != 0.0f) {
        const f32 inv = 1.0f / len;
        cz = cz * inv;
        nx = cx * inv;
        ny = cy * inv;
    }
    Mat4 rot;
    render::mat4_axis_rotation(ang - max, &rot, Vec4{nx, ny, cz, 0.0f});
    be<f32> q[4];
    math::mat3_to_quat(q, rot.m);
    const f32 qx = q[0], qy = q[1], qz = q[2], qw = q[3];
    const f32 rx = std::fmaf(qw, bx, bw * qx) + std::fmaf(qy, bz, -(qz * by));
    const f32 rz = std::fmaf(qw, bz, qz * bw) + std::fmaf(by, qx, -(qy * bx));
    const f32 ry = std::fmaf(qw, by, qy * bw) + std::fmaf(qz, bx, -(bz * qx));
    const f32 rw = std::fmaf(qw, bw, -std::fmaf(qz, bz, std::fmaf(bx, qx, qy * by)));
    out->x = rx;
    out->z = rz;
    out->y = ry;
    out->w = rw;
    return out;
}

// The aura (mode bit 0): made from the template's kind (+0x82, -1: none) or deleted, and then the clip
// of +0x1b0 started unless it is the one playing.
// @gow1 00081080
void creature_set_aura(Creature* s, u32 on) {
    if (on) {
        s->mode = u8(s->mode | 1);
        const s16 kind = tget<be<s16>>(s, 0x82);
        if (kind != -1 && !s->aura) {
            void* o = static_cast<void*>(game::aura_alloc(0x78));
            game::aura_construct(reinterpret_cast<game::CreatureAura*>(o), reinterpret_cast<u8*>(s));
            s->aura = static_cast<u8*>(o);
        }
        return;
    }
    u8* a = s->aura;
    s->mode = u8(s->mode & 0xfe);
    if (a) {
        vcall<void>(a, 1);
        s->aura = nullptr;
    }
    u8* anim = vcall<u8*>(s, 12);
    const s32 clip = tget<be<s16>>(s, 0x1b0);
    if (clip != -1 && anim && s32(u32(fld<be<u32>>(anim, 0x58))) != clip) {
        game::combat_ctl_stop(reinterpret_cast<game::CombatCtl*>(anim));
        game::combat_ctl_set_move(reinterpret_cast<game::CombatCtl*>(anim), s16(u16(tget<be<u16>>(s, 0x1b0))));
    }
}

// slot 5
// @gow1 00081210
void creature_slot5(Creature* s, const engine::Mat4* m) {
    engine::phys_actor_place(s, m);
    if (u32(s->state) & 0x400) {
        creature_rope_let_go(s, 1);
        s->_278 = 0;
    }
}

// @gow1 00081270
void creature_drop_spawned(Creature* s) {
    if (!s->spawned) return;
    engine::instance_def_release(s->spawned);
    s->spawned = nullptr;
}

// ---- the pools

// @gow1 000812b8 @gow2-twin 0005436c
void creature_pool_destroy() {
    mem::pool_destroy(g_bar_soldier_pool.get());
    g_bar_soldier_pool = nullptr;
}

// @gow1 000812f4
void creature_small_pool_destroy() {
    mem::pool_destroy(g_bar_small_pool.get());
    g_bar_small_pool = nullptr;
}

// @gow1 00081330
void creature_pool_create() {
    if (g_bar_soldier_pool) return;
    u8* level = game::level_perm_or_innermost();
    g_bar_soldier_pool = mem::pool_create(*reinterpret_cast<bep<mem::Heap>*>(level + 0x74), 0x340, 0x20, 8, 0x10);
}

// @gow1 000813a0
void creature_small_pool_create() {
    if (g_bar_small_pool) return;
    u8* level = game::level_perm_or_innermost();
    g_bar_small_pool = mem::pool_create(*reinterpret_cast<bep<mem::Heap>*>(level + 0x74), 0x30, 1, 1, 0x10);
}

// @gow1 00081410 @gow2-twin 00054418
void creature_free(void* p) { mem::pool_free(g_bar_soldier_pool.get(), p); }

// @gow1 000815e8
void creature_small_free(void* p) { mem::pool_free(g_bar_small_pool.get(), p); }

// @gow1 00081618 @gow2-open 00054520
void* creature_alloc() {
    if (!g_bar_soldier_pool) creature_pool_create();
    return mem::pool_alloc(g_bar_soldier_pool.get());
}

// @gow1 00081688
void* creature_small_alloc() {
    if (!g_bar_small_pool) creature_small_pool_create();
    return mem::pool_alloc(g_bar_small_pool.get());
}

extern const engine::ActorFn k_creature_vt[];

// slot 0 (also what the derived class's destructor chains to)
// @gow1 00081440 @gow1 00082ac0
void creature_destruct(Creature* s) {
    s->vt = k_creature_vt;
    creature_rope_let_go(s, 0);
    creature_free_308(s);
    if (u8* o = s->_310) vcall<void>(o, 1);
    if (u8* o = s->_30c) vcall<void>(o, 1);
    if (u8* a = s->anim_ctl) {
        foe::combat_ctl_destruct(foe::combat_ctl(a));
        foe::combat_ctl_free(foe::combat_ctl(a));
    }
    if (u8* o = s->aura) vcall<void>(o, 1);
    if (u8* o = s->stance) vcall<void>(o, 2);
    if (u8* o = s->brain) vcall<void>(o, 1);
    s->vt = k_phys_actor_vt;
    engine::actor_destruct_body(s);
}

// Dies: health 0, the instance gets the kill message.
// @gow1 000816f8
void creature_kill(Creature* s) {
    s->health = 0.0f;
    post(s->instance, kMsgKill);
}

// @gow1 00081754
void creature_set_mode(Creature* s, u8 m) {
    s->mode = m;
    creature_set_aura(s, m & 1);
    engine::actor_show_circle(s, s->mode & 2);
}

// slot 31: forgets actor `a` wherever the soldier holds it (ground, wall, push), and as the player of the
// target's or the soldier's level.
// @gow1 000817a4
void creature_forget(Creature* s, Actor* a) {
    const u32 x = addr_of(a);
    if (u32(s->_22c) == x) {
        s->_1fc = Vec4{0.0f, 0.0f, 0.0f, 0.0f};
        s->_220 = 0;
        s->_22c = 0;
        s->_23c = 0;
        s->_238 = 0;
    }
    if (u32(s->_230) == x) {
        s->_20c = Vec4{0.0f, 0.0f, 0.0f, 0.0f};
        s->_230 = 0;
        s->_224 = 0;
    }
    if (u32(s->_234) == x) {
        s->_21c = u32(g_0052bbe8);
        s->_234 = 0;
        s->_228 = 0;
    }
    engine::ObjClass* mgr = g_006cffd0[1].get();
    if (Actor* t = vcall<Actor*>(s, 6)) {
        u8* lvl = static_cast<u8*>(mgr->vt->slot_50(mgr, t->instance.get()));
        if (u32(fld<be<u32>>(lvl, 0x88)) == x) creature_rope_let_go(s, 0);
    }
    mgr = g_006cffd0[1].get();
    u8* lvl = static_cast<u8*>(mgr->vt->slot_50(mgr, s->instance.get()));
    if (u32(fld<be<u32>>(lvl, 0x88)) == x) {
        if (void* o = vcall<void*>(s, 13)) game::aura_release(static_cast<game::CreatureAura*>(o));
    }
}

// Health, at most the maximum; the model's animation speed follows the time scale.
// @gow1 000819e8
void creature_set_health(f32 h, Creature* s) {
    if (f32(s->health_max) <= h) h = s->health_max;
    s->health = h;
    Instance* in = s->instance;
    if (!in || !in->model) return;
    if (Obj* anim = in->model->anim) fld<be<f32>>(anim, 0x3c) = creature_speed(s);
}

// Stands (how: bit 0 clear sets flag 0x10, bit 1 restarts a standing soldier): ground contact dropped,
// state 8, the clip stopped unless it holds (bit 2) or has ended; move 0x17 falling fast, else 0x18 / 0x15
// by the lean.
// @gow1 00081a9c
void creature_stand(Creature* s, u32 how) {
    s->_1fc = Vec4{0.0f, 0.0f, 0.0f, 0.0f};
    s->_220 = 0;
    s->_22c = 0;
    s->_23c = 0;
    s->_238 = 0;
    if (!(how & 1)) s->flags = u32(s->flags) | 0x10;
    if ((u32(s->flags2) & 8) && !(u32(s->state) & 0x4000000)) {
        creature_begin_slide(s);
        return;
    }
    u8* a = s->anim_ctl;
    bool hold = false;
    const u8* clip = fld<bep<u8>>(a, 0x4c);
    if (!clip) {
        game::combat_ctl_stop(reinterpret_cast<game::CombatCtl*>(a));
    } else if (u32(*reinterpret_cast<const be<u32>*>(clip)) & 4) {
        hold = true;
    } else if (!(f32(fld<be<f32>>(fld<bep<u8>>(a, 0x48).get(), 0x164)) <= 0.0f)) {
        game::combat_ctl_stop(reinterpret_cast<game::CombatCtl*>(a));
    }
    if (!(how & 2) && (u32(s->state) & 4)) return;
    if (!(u32(s->state) & 8)) {
        s->state = (u32(s->state) & 0xfffff800u) | 8;
        if (!(u32(s->flags) & 0x300)) s->timer = 0.0f;
    } else if (!hold || !(f32(s->vel.y) >= (f32(tget<be<f32>>(s, 0xdc)) - 2.0f) * -16.0f)) {
        const f32 t = s->timer;
        const f32 step = g_0052b750;
        s->timer = std::fmaf(step, creature_speed(s), t);
    }
    u16 code = 0x17;
    if (!(f32(s->vel.y) < -(f32(tget<be<f32>>(s, 0xe0)) * 16.0f))) {
        const f32 lean = s->_248.z;
        code = 0x15;
        if (lean > -16.0f && lean < 16.0f) code = 0x18;
    }
    set_move(s, code);
    s->_150 = 1e13f;
}

// While no clip plays and the soldier is free (state bits 2, 3, 6 clear) +0xe8 is advanced by 0x606e4
// (template +0x88); with a clip it becomes the velocity and is cleared.
// @gow1 00081d30
void creature_drift(Creature* s) {
    if (fld<be<u32>>(s->anim_ctl.get(), 0x4c) == 0) {
        if (u32(s->state) & 0x4c) return;
        const f32 step = g_0052b750;
        Vec4 out;
        foe::vel_drag(tget<be<f32>>(s, 0x88), step * creature_speed(s), &out, s->_0e8);
        s->_0e8 = out;
        return;
    }
    s->vel = s->_0e8;
    s->_0e8 = Vec4{0.0f, 0.0f, 0.0f, 0.0f};
}

// One movement step: 0x4ddb4, the grab point, 0x62734 with the transform, 0x47674; then the brain's
// slot 5.
// @gow1 00081e9c
u32 creature_move(Creature* s) {
    Vec4 tmp;
    creature_ride(&tmp, s, Vec4{0.0f, 0.0f, 0.0f, 0.0f});
    const f32 step = g_0052b750;
    Vec4 p;
    engine::actor_point(&p, s, Vec4{0.0f, 0.0f, 0.0f, 0.0f}, step * creature_speed(s));
    foe::actor_place_smooth(0.0f, s, p, s->xf);
    foe::phys_actor_follow_joint(s);
    if (u8* b = s->brain) return vcall<u32>(b, 5, s);
    return 0;
}

// Health per frame: full while the anim controller says so (bit 1), 0x3999c, or +0x164 <= 0; otherwise
// state bit 25 fades it out (the model part blends, health drops by +0x16c per 1/60 s, at 0 the kill
// message) or it regains g_0050511c per 1/60 s; dead without the death clip (+0x270) playing: the kill
// message. At full health the part is solid again; a time scale other than 1 goes to the brain.
// @gow1 0008207c
void creature_update_health(Creature* s) {
    u8* a = vcall<u8*>(s, 12);
    if (fld<be<u32>>(a, 0x4c) != 0 && u32(fld<be<u32>>(a, 0x98)) != u32(render::g_video.frame)) {
        fld<be<u32>>(a, 0x98) = u32(render::g_video.frame);
        gowc::foe::combat_events_update(reinterpret_cast<gowc::foe::CombatCtl*>(a));
    }
    const bool full = (u32(fld<be<u32>>(a, 0x1ac)) & 2) || ::gowc::game::game_var0() != 0 || f32(s->_164) <= 0.0f;
    if (full) {
        creature_set_health(s->health_max, s);
    } else if (u32(s->state) & 0x2000000) {
        s->state = u32(s->state) & ~0x2000000u;
        if (f32(s->health) > 0.0f) {
            u8* part = child_of(s->instance, 15);
            u8* fade = fld<bep<u8>>(part, 0x108);
            if (!fade || s32(u32(fld<be<u32>>(fade, 0x20))) < 0)
                engine::model_obj_material_set(reinterpret_cast<engine::ModelObj*>(part), s32(u32(s->state)) < 0 ? 1 : 3);
            f32 h = f32(s->health) - f32(fld<be<f32>>(s, 0x16c)) * 60.0f * f32(g_0052b750);
            if (h <= 0.0f) h = 0.0f;
            creature_set_health(h, s);
            if (f32(s->health) <= 0.0f) post(s->instance, kMsgKill);
        }
    } else {
        const f32 h = s->health;
        if (h > 0.0f && f32(s->health_max) != h) {
            const s32 rate = s32(u32(u16(g_0050511c)) * 0x40 - u32(u16(g_0050511c)) * 4);
            creature_set_health(std::fmaf(f32(s64(rate)), f32(g_0052b750), h), s);
        } else if (h <= 0.0f) {
            const u16 death = tget<be<u16>>(s, 0x270);
            u8* anim = vcall<u8*>(s, 12);
            if (u32(fld<be<u32>>(anim, 0x58)) != death) post(s->instance, kMsgKill);
        }
    }
    if (f32(s->health) == f32(s->health_max)) engine::model_obj_material_drop(reinterpret_cast<engine::ModelObj*>(child_of(s->instance, 15)));
    if (vcall<f32>(s, 25) != 1.0f && s->brain) foe::player_brain_hurt_glow(reinterpret_cast<game::PlayerBrain*>(s->brain.get()), s);
}

// The feet on the ground: for both foot joints (+0x320) a ray down through the joint two below (from 8 or
// its distance from `at` above to as far below); a hit that is not flagged 2 eases the foot's weight (+0x324)
// by 0.1 towards 1 (a steep floor) or the step height's share (0.32 .. 1.6 off `at`), and 0x12445c plants
// the joint on the floor with that weight (> 0.99: 1, < 0.01: 0).
// @gow1 00082418
void creature_plant_feet(Creature* s, Vec4 at) {
    engine::CollQuery& q = engine::g_coll_query;
    q._00 = ~(u32(s->_240) | 0x6b1ff3u);
    q.mask = (u32(s->_244) & 0x4300000u) | 0x9030042u;
    q._10[1] = addr_of(s->instance.get());
    q._10[5] = 0;
    q.flags = 2;
    q.report = nullptr;
    q._10[0] = 0;
    q._10[2] = 0;
    q._10[3] = 0;
    q._10[4] = 0;
    gowc::engine::level_query_begin(gowc::ptr<gowc::engine::ObjClass>(u32(g_00563984)), at, 32.0f);
    engine::Model* m = s->instance->model;
    const f32 ax = at.x, ay = at.y, az = at.z;
    be<s16>* joints = &s->_320;
    be<f32>* weights = &s->_324;
    for (int i = 0; i < 2; ++i) {
        const s32 j = joints[i];
        if (j == -1) {
            weights[i] = 0.0f;
            continue;
        }
        if (u64(m->stamp) != u64(engine::g_xform_stamp)) engine::model_update(m, engine::g_xform_stamp);
        const be<f32>* w = &m->world_joints.get()[j + 2].m[12];
        const f32 jx = w[0], jz = w[2], jw = w[3], jy = w[1];
        const f32 dx = jx - ax, dz = jz - az;
        f32 r = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, 0.0f)));
        if (!(r >= 8.0f)) r = 8.0f;
        const Vec4 from{jx, r + ay, jz, 1.0f};
        const Vec4 to{jx, ay - r, jz, 1.0f};
        const engine::CollHit& h = engine::g_coll_hit;
        if (gowc::engine::level_hit_segment(gowc::ptr<gowc::engine::ObjClass>(u32(g_00563984)), from, to) == 0 ||
            (*ptr<be<u32>>(u32(h.material) + u32(g_00539c40)) & 2)) {
            weights[i] = 0.0f;
            continue;
        }
        const f32 ny = h.normal.y;
        const f32 dy = f32(h.point.y) - ay;
        f32 target = 1.0f;
        if (!(ny < 0.999f)) {
            const f32 t = (std::fabs(dy) - 0.32f) / 1.28f;
            if (t <= 0.0f) target = 0.0f;
            else if (t < 1.0f) target = t;
        }
        const f32 cur = weights[i];
        f32 wt = std::fmaf(target - cur, engine::pc_ease(0.1f), cur);   // (PC: a tenth a 60 Hz frame)
        weights[i] = wt;
        if (wt < 0.01f) {
            weights[i] = 0.0f;
            continue;
        }
        if (!(wt <= 0.99f)) {
            wt = 1.0f;
            weights[i] = 1.0f;
        } else if (!(wt > 0.0f)) {
            weights[i] = 0.0f;
            continue;
        }
        foe::plant_joint(wt, m, j, Vec4{jx, dy + jy, jz, jw},
                    Vec4{h.normal.x, ny, h.normal.z, h.normal.w});
    }
    gowc::engine::level_query_end(gowc::ptr<gowc::engine::ObjClass>(u32(g_00563984)));
}

// slot 29: the point the soldier is aimed at by: its joint +0x32c, else 0x601bc.
// @gow1 0008279c
Vec4* creature_aim_point(Vec4* out, Creature* s, u32 arg) {
    const s32 j = s->joint_a;
    if (j != -1) {
        engine::Model* m = s->instance->model;
        f32 x, y, z;
        if (u64(m->stamp) == u64(engine::g_xform_stamp)) {
            const be<f32>* w = &m->world_joints.get()[j].m[12];
            y = w[1];
            z = w[2];
            x = w[0];
        } else {
            Mat4 t;
            engine::model_joint_world(&t, m, j);
            x = t.m[12];
            y = t.m[13];
            z = t.m[14];
        }
        *out = Vec4{x, y, z, 1.0f};
        return out;
    }
    Vec4 p;
    foe::actor_aim_point(&p, s, arg);
    *out = p;
    return out;
}

// slot 1
// @gow1 00082914
void creature_delete(Creature* s) {
    creature_destruct(s);
    creature_free(s);
}

// Foot joint n by name (template string; empty: unchanged); a change resets the model's pose.
// @gow1 00082c68
void creature_set_foot(Creature* s, const char* name, u32 n) {
    if (!*name) return;
    engine::Model* m = s->instance->model;
    const s16 j = s16(engine::model_find_joint(m, engine::name_hash(name, 0)));
    be<s16>& slot = (&s->_320)[n];
    if (slot != j) {
        slot = j;
        engine::model_reset_pose(m);
    }
}

// Moves the soldier's body towards `p` and returns where it ends: up to three rounds of 0x482ec / 0x49370
// (the body against the world; a stop while rising keeps the height, flagB sets the state: 1 landed, 8
// falling, 0x40 sliding for the wall walkers) and 0x48d90, then a segment test from the current position
// (+0x108) that, on a hit, puts p just off the contact (0.05 along its normal) and tries again. Flag 0x10
// of +0x2c4 tells 0x97e58 the result; flagC with a ledge clip running (+0x1ac bit 7) drops the clip and
// stands the soldier when there is no floor within 32 under p.
// @gow1 00082d2c
Vec4* creature_move_to(Vec4* out, Creature* s, Vec4 p, u32 snap, u32 set_state, u32 ledge) {
    const u32 sign = u32(s->state) & 0x80000000u;
    const u32 x244 = s->_244;
    u8* ac = s->anim_ctl;
    u32 mask = 0x08020000u;
    if (fld<be<u32>>(ac, 0x4c) != 0 && (u16(fld<be<u16>>(fld<bep<u8>>(ac, 0x54).get(), 0xe)) & 0x60))
        mask = 0x28020000u;
    if (snap) body_push_test(s, &p);
    const u32 qmask = mask | (x244 & 0x4300000u) | 0x2030002u;
    const engine::CollHit& h = engine::g_coll_hit;
    for (int i = 0;; ++i) {
        be<f32> tmp;
        creature_body_test(s, &p, mask, s32(sign));
        const f32 y0 = p.y;
        const Vec4 cur{s->_108.x, s->_108.y, s->_108.z, s->_108.w};
        if (creature_ground_test(s, &p, cur, mask, &tmp) == 0) {
            if (set_state) {
                if ((u32(s->flags2) & 8) && !(u32(s->state) & 0x4000000)) {
                    s->state = (u32(s->state) & 0xfffff800u) | 0x40;
                } else if (!(u32(s->state) & 8)) {
                    s->timer = 0.0f;
                    s->state = (u32(s->state) & 0xfffff800u) | 8;
                }
            }
        } else if (f32(p.y) >= y0) {
            if (set_state) s->state = (u32(s->state) & 0xfffff800u) | 1;
        } else {
            p.y = y0;
        }
        creature_ceiling_test(s, &p, Vec4{s->_108.x, s->_108.y, s->_108.z, s->_108.w}, mask, &tmp);
        engine::CollQuery& q = engine::g_coll_query;
        q._10[1] = addr_of(s->instance.get());
        q._00 = 0xff94e00cu;
        q.mask = qmask;
        q.report = body_report_mark;
        q.flags = 2;
        q._10[0] = 0;
        q._10[2] = 0;
        q._10[3] = 0;
        q._10[4] = 0;
        q._10[5] = 0;
        if (gowc::engine::level_hit_segment(gowc::ptr<gowc::engine::ObjClass>(u32(g_00563984)), Vec4{s->_108.x, s->_108.y, s->_108.z, s->_108.w}, p) == 0) break;
        p.y = std::fmaf(h.normal.y, 0.05f, h.point.y);
        p.z = std::fmaf(h.normal.z, 0.05f, h.point.z);
        p.w = std::fmaf(h.normal.w, 0.05f, h.point.w);
        p.x = std::fmaf(h.normal.x, 0.05f, h.point.x);
        if (i == 2) break;
    }
    if (u32(s->flags2) & 0x10) {
        creature_wall_fall_step(s, p);
        if (u32(s->state) & 0x380) {
            u8* st = s->stance;
            u8* o = fld<bep<u8>>(st, 0xac);
            if (o && (u32(fld<be<u32>>(o, 0x18)) & 0x10)) {
                fld<be<u32>>(st, 0xb8) = 0;
                s->_294 = 0.0f;
            }
        }
    }
    if (ledge) {
        u8* a = s->anim_ctl;
        if (fld<be<u32>>(a, 0x4c) != 0 && u32(fld<be<u32>>(a, 0x98)) != u32(render::g_video.frame)) {
            fld<be<u32>>(a, 0x98) = u32(render::g_video.frame);
            gowc::foe::combat_events_update(reinterpret_cast<gowc::foe::CombatCtl*>(a));
        }
        if (u32(fld<be<u32>>(a, 0x1ac)) & 0x80) {
            engine::CollQuery& q = engine::g_coll_query;
            q._00 = ~(u32(s->_240) | 0x6b1ff3u);
            q._10[5] = 0;
            q.mask = (u32(s->_244) & 0x4300000u) | 0x9030042u;
            q.flags = 2;
            q._10[1] = addr_of(s->instance.get());
            q.report = nullptr;
            q._10[0] = 0;
            q._10[2] = 0;
            q._10[3] = 0;
            q._10[4] = 0;
            if (gowc::engine::level_hit_segment(gowc::ptr<gowc::engine::ObjClass>(u32(g_00563984)), p, Vec4{p.x, f32(p.y) - 32.0f, p.z, p.w}) == 0) {
                game::combat_ctl_stop(reinterpret_cast<game::CombatCtl*>(s->anim_ctl.get()));
                creature_stand(s, 2);
            }
        }
    }
    *out = p;
    return out;
}

// Blood from a hit (direction `dir`): every 51st call, the template's effect (+0x26e, a MFX entry) at the
// joint named at +0x68.
// @gow1 00083350
void creature_bleed(Creature* s, Vec4 dir) {
    if (s->_339 <= 50) {
        s->_339 = u8(s->_339 + 1);
        return;
    }
    const u8* d = tdata(s);
    const u16 kind = *reinterpret_cast<const be<u16>*>(d + 0x26e);
    if (kind != 0 && d[0x68] != 0) {
        vfs::TemplateInstance* fx = vfs::template_instance(g_0053b180.get(), kind, true);
        Instance* in = s->instance;
        engine::Model* m = in->model;
        const s16 j = s16(engine::model_find_joint(m, engine::name_hash(reinterpret_cast<const char*>(tdata(s) + 0x68), 0)));
        if (j != -1) {
            if (u64(m->stamp) != u64(engine::g_xform_stamp)) engine::model_update(m, engine::g_xform_stamp);
            const Vec4 pos = *reinterpret_cast<const Vec4*>(&m->world_joints.get()[u16(j)].m[12]);
            engine::ObjClass* mgr = g_006cffd0[1].get();
            u8* lvl = static_cast<u8*>(mgr->vt->slot_50(mgr, in));
            foe::mfx_contact_effect(1.0f, reinterpret_cast<u8*>(fx), pos, dir, ptr<engine::ObjClass>(u32(fld<be<u32>>(lvl, 0x88))), in, j);
            u32 scene = 0;
            u8* l = static_cast<u8*>(in->_f4.get());
            if (l && fld<bep<u8>>(l, 0).get() != l) scene = fld<be<u32>>(fld<bep<u8>>(l, 0).get(), 8);
            foe::mfx_blood(reinterpret_cast<u8*>(fx), scene, j, dir, Vec4{0.0f, 0.0f, 0.0f, 0.0f});
        }
    }
    s->_339 = 0;
}

// slot 21: a hit of `amount` (force: the actor's whole +0x168) from `dir` by `who`; a living soldier with
// something left of it bleeds.
// @gow1 000835e8
void creature_hit(Creature* s, f32 amount, Vec4 dir, s32 who, u32 force) {
    if (force) {
        s->hit_amount = s->_168;
        s->hit_dir = dir;
        s->hit_by = who;
        if (f32(s->hit_amount) <= 0.0f) return;
    } else {
        const f32 v = s->_168;
        f32 r;
        if (amount <= 0.0f) r = (0.0f < v) ? 0.0f : v;
        else r = (amount >= v) ? v : amount;
        s->hit_amount = r;
        s->hit_dir = dir;
        s->hit_by = who;
        if (!(f32(s->hit_amount) > 0.0f)) return;
    }
    if (f32(s->_164) <= 0.0f) return;
    creature_bleed(s, dir);
}

namespace {
// the body box: width and height from the template (+0x234, +0x238) * 16 * the scale, the point at +0x23c
void set_box(Creature* s, f32 width, f32 height, f32 point_y, f32 px, f32 pz) {
    s->size = Vec4{width, height, width, 0.0f};
    s->point = Vec4{px, point_y, pz, 0.0f};
    s->_138 = f32(s->size.y) - point_y;
}
void unstick(Creature* s) {
    fld<be<f32>>(s, 0x14c) = 0.0f;
    s->_13c.z = 0.1f;
    s->_13c.w = 1.111f;
    s->state = u32(s->state) | 0x40000000u;
}
}  // namespace

// The body box each frame: during a clip that moves the body (+0xe & 0x60) it widens to reach the joint
// +0x32e; down or sliding, unless the soldier wall-walks, it is centred half way to that joint; in other
// states the template's box (delayed four frames when the soldier is down). g_0053ae24 remembers a centred
// box (going back to the plain one unsticks the body once), g_0053ae28 counts the delay.
// @gow1 000836d4
void creature_update_box(Creature* s) {
    const f32 sc = s->_154;
    const u8* d = tdata(s);
    const f32 w16 = f32(*reinterpret_cast<const be<f32>*>(d + 0x234)) * 16.0f;
    const f32 h16 = f32(*reinterpret_cast<const be<f32>*>(d + 0x238)) * 16.0f;
    const f32 p16 = f32(*reinterpret_cast<const be<f32>*>(d + 0x23c)) * 16.0f;
    f32 half = sc * w16;
    const f32 height = sc * h16;
    const f32 py = sc * p16;
    u8* ac = s->anim_ctl;
    const bool playing = fld<be<u32>>(ac, 0x4c) != 0;
    bool moving = false;
    if (playing) moving = (u16(fld<be<u16>>(fld<bep<u8>>(ac, 0x54).get(), 0xe)) & 0x60) != 0;
    const u32 st = s->state;
    const bool down = (st & 1) ? true : ((st >> 1) & 1);
    const be<f32>* m = s->xf.m;
    if (moving) {
        engine::Model* mo = s->instance->model;
        const s16 j = s->joint_b;
        if (u64(mo->stamp) != u64(engine::g_xform_stamp)) engine::model_update(mo, engine::g_xform_stamp);
        const be<f32>* w = &mo->world_joints.get()[j].m[12];
        const f32 dx = f32(w[0]) - f32(m[12]);
        const f32 dz = f32(w[2]) - f32(m[14]);
        const f32 a = std::fabs(std::fmaf(dz, m[2], std::fmaf(dx, m[0], f32(m[1]) * 0.0f)));
        const f32 b = std::fabs(std::fmaf(dz, m[10], std::fmaf(dx, m[8], f32(m[9]) * 0.0f)));
        const f32 big = (a <= b) ? b : a;
        const f32 e = big + 6.4f;
        const f32 hh = height * 0.5f;
        if (e >= hh) {
            if (!(hh <= half)) half = hh;
        } else if (e > half) {
            half = e;
        }
        set_box(s, half + half, height, py, 0.0f, 0.0f);
        g_bar_box_wait = 0;
        g_bar_box_centred = 1;
        return;
    }
    bool centred = false;
    if (down && !(st & 0x4000)) {
        centred = !(u32(s->flags) & 0x800000);
    } else if ((st & 0x4c) && playing && !(u32(s->flags) & 0x100000) && !(u32(s->flags) & 0x300)) {
        centred = !(u32(s->flags) & 0x800000);
    }
    if (centred) {
        engine::Model* mo = s->instance->model;
        const s32 j = s->joint_b;
        f32 jx, jz;
        if (u64(mo->stamp) == u64(engine::g_xform_stamp)) {
            const be<f32>* w = &mo->world_joints.get()[j].m[12];
            jx = w[0];
            jz = w[2];
        } else {
            Mat4 t;
            engine::model_joint_world(&t, mo, j);
            jx = t.m[12];
            jz = t.m[14];
        }
        const f32 dx = (jx - f32(m[12])) * 0.5f;
        const f32 dz = (jz - f32(m[14])) * 0.5f;
        const f32 b = std::fmaf(dz, m[10], std::fmaf(dx, m[8], f32(m[9]) * 0.0f));
        const f32 a = std::fmaf(dz, m[2], std::fmaf(dx, m[0], f32(m[1]) * 0.0f));
        f32 big = std::fabs(a);
        if (!(big > std::fabs(b))) big = std::fabs(b);
        const f32 hh = height * 0.5f;
        f32 r = big + 6.4f;
        if (!(r < hh)) r = hh;
        if (!(r <= half)) half = r;
        set_box(s, half + half, height, py, a, b);
        if (g_bar_box_centred == 0) unstick(s);
        g_bar_box_centred = 1;
        g_bar_box_wait = 0;
        return;
    }
    if (!(st & 0x380)) {
        if (!(st & 0x4c) || s32(g_bar_box_wait) > 4)
            set_box(s, sc * (w16 + w16), height, py, 0.0f, 0.0f);
        else
            g_bar_box_wait = s32(g_bar_box_wait) + 1;
    }
    if (g_bar_box_centred != 0) unstick(s);
    g_bar_box_centred = 0;
    if (!down && (u32(s->state) & 0x4c)) return;
    g_bar_box_wait = 0;
}

// The template's box.
// @gow1 00083c4c
void creature_default_box(Creature* s) {
    const f32 sc = s->_154;
    const u8* d = tdata(s);
    const f32 w16 = f32(*reinterpret_cast<const be<f32>*>(d + 0x234)) * 16.0f;
    const f32 h16 = f32(*reinterpret_cast<const be<f32>*>(d + 0x238)) * 16.0f;
    const f32 p16 = f32(*reinterpret_cast<const be<f32>*>(d + 0x23c)) * 16.0f;
    const f32 w = sc * (w16 + w16);
    s->size = Vec4{w, sc * h16, w, 0.0f};
    s->point = Vec4{0.0f, sc * p16, 0.0f, 0.0f};
    s->_138 = f32(s->size.y) - sc * p16;
}

extern const engine::ActorFn k_bar_walker_vt[];   // 0x4d2120
extern const engine::ActorFn k_bar_counter_vt[];  // 0x4d2130

// Applies the template: box, the wall-walk tuning object (+0x2c4 bit 3, from +0x1b4..+0x1d0), the counter
// object (bit 16), the maximum health (+0x26c), the foot joints (+0x272, +0x28a), the aim and body joints
// (+0x8c, +0xa4).
// @gow1 00083cc0
void creature_apply_template(Creature* s) {
    creature_default_box(s);
    if (u32(s->flags2) & 8) {
        u8* o = s->_30c;
        if (!o) {
            o = static_cast<u8*>(game::walker_alloc(0x68));
            fld<bep<const engine::ActorFn>>(o, 0) = k_bar_walker_vt;
            s->_30c = o;
        }
        const u8* d = tdata(s);
        auto w = [&](u32 off) { return *reinterpret_cast<const be<u32>*>(d + off); };
        be<u32>* p = &fld<be<u32>>(o, 0);
        p[0x18] = w(0x1bc);
        p[0x19] = w(0x1d0);
        p[0x12] = w(0x1cc);
        p[0x13] = w(0x1c4);
        p[0x14] = w(0x1c8);
        p[0x15] = w(0x1b4);
        p[0x16] = w(0x1b8);
        p[0x17] = w(0x1c0);
        p[0x11] = w(0x1cc);
    } else if (u8* o = s->_30c) {
        vcall<void>(o, 1);
        s->_30c = nullptr;
    }
    if (u32(s->flags2) & 0x10000) {
        if (!s->_310) {
            be<u32>* o = static_cast<be<u32>*>(creature_small_alloc());
            o[5] = 0;
            o[0] = addr_of(k_bar_counter_vt);
            o[8] = 0;
            o[6] = 0;
            o[7] = 0;
            o[1] = 0;
            o[4] = 0;
            o[2] = 0;
            o[3] = 0;
            s->_310 = reinterpret_cast<u8*>(o);
        }
    } else if (u8* o = s->_310) {
        vcall<void>(o, 1);
        s->_310 = nullptr;
    }
    const f32 mx = f32(u16(tget<be<u16>>(s, 0x26c)));
    if (f32(s->health_max) != mx) {
        s->health_max = mx;
        creature_set_health(s->health, s);
    }
    creature_set_foot(s, reinterpret_cast<const char*>(tdata(s) + 0x272), 0);
    creature_set_foot(s, reinterpret_cast<const char*>(tdata(s) + 0x28a), 1);
    engine::Model* m = s->instance->model;
    const char* a = reinterpret_cast<const char*>(tdata(s) + 0x8c);
    s->joint_a = *a ? s16(engine::model_find_joint(m, engine::name_hash(a, 0))) : s16(-1);
    const char* b = reinterpret_cast<const char*>(tdata(s) + 0xa4);
    s->joint_b = *b ? s16(engine::model_find_joint(m, engine::name_hash(b, 0))) : s16(-1);
    s->aim = 0.0f;
    s->aim_to = 0.0f;
}

// Scale, shadow size (on the instance's class 39 object; a woken soldier also gets its shadow reach), the
// +0x2c4 flags; then the template again.
// @gow1 00083ff8
void creature_set_scale(f32 sc, f32 shadow, Creature* s, u32 flags2) {
    if (u8* c = reinterpret_cast<u8*>(s->c39.get())) {
        fld<be<f32>>(c, 0x130) = shadow;
        if (s32(u32(s->state)) < 0) {
            fld<be<f32>>(s->c39.get(), 0x140) = 3.2f;
            fld<be<f32>>(s->c39.get(), 0x144) = 6.4f;
            u8* c2 = reinterpret_cast<u8*>(s->c39.get());
            fld<be<u32>>(c2, 0x138) = u32(fld<be<u32>>(c2, 0x138)) & ~2u;
        }
    }
    s->flags2 = flags2;
    s->_154 = sc;
    creature_apply_template(s);
}

// Drops the spawned object (+0x31c) with message 0x40c; keep: the soldier first takes over its transform
// (instance and actor), full health.
// @gow1 00084058
void creature_release_spawned(Creature* s, u32 keep) {
    Node* n = s->spawned;
    if (!n) return;
    if (keep) {
        engine::actor_wake(reinterpret_cast<engine::PhysActor*>(s));
        foe::actor_activate_c39_tree(s);
        foe::actor_activate_c17_tree(s);
        creature_set_health(s->health_max, s);
        foe::actor_ctl_set_400(reinterpret_cast<engine::Actor*>(s));
        n = s->spawned;
        const Mat4* m;
        if (s16(n->joint) == -1) {
            m = &n->local;
        } else {
            engine::WorldNode* wn = static_cast<engine::WorldNode*>(n);
            if (u64(wn->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(wn, engine::g_xform_stamp);
            m = &wn->world;
        }
        const Mat4 t = *m;
        engine::actor_set_xform(s, &t);
        Instance* in = s->instance;
        in->local = t;
        engine::node_touch(in);
        n = s->spawned;
    }
    engine::InstanceEvent msg{};
    msg.type = kMsgRelease;
    engine::message_post(g_006cffd0[0x15].get(), reinterpret_cast<Instance*>(n), &msg);
    s->spawned = nullptr;
}

// slot 3 (how: bit 0 stands it up, bit 1 0x97a78): everything back to rest, the template's flags (+0x1c:
// bit 0 -> flag 26, bit 1 -> 31, bit 4 -> 30).
// @gow1 000842f4
void creature_reset(Creature* s, u32 how) {
    engine::phys_actor_reset(s);
    s->_248 = Vec4{0.0f, 0.0f, 0.0f, 0.0f};
    s->flags = 0;
    s->timer = 0.0f;
    s->_28c = 0.0f;
    s->_2bc = 0.0f;
    s->_2b8 = 0.0f;
    s->_2b4 = 0.0f;
    s->_2b0 = 0.0f;
    s->_298 = 0.0f;
    s->_29c = 0.0f;
    s->_294 = 0.0f;
    s->_2a4 = 0.0f;
    s->_290 = 0.0f;
    s->_288 = 0.0f;
    creature_release_spawned(s, 1);
    s->_339 = 0xff;
    s->spawned = nullptr;
    creature_rope_let_go(s, 0);
    game::combat_ctl_reset(reinterpret_cast<game::CombatCtl*>(s->anim_ctl.get()));
    game::stance_reset(reinterpret_cast<game::CreatureStance*>(s->stance.get()));
    if (u8* o = s->_30c) game::walker_set_matrix(o, reinterpret_cast<const engine::Mat4*>(&s->xf));
    if (u8* o = s->_310) {
        be<f32>* f = &fld<be<f32>>(o, 4);
        for (int i = 0; i < 8; ++i) f[i] = 0.0f;
    }
    if (u8* o = s->aura) game::aura_reset(reinterpret_cast<game::CreatureAura*>(o));
    if (u8* o = s->_308) game::group_link_reset(reinterpret_cast<game::GroupLink*>(o));
    if (how & 1) creature_stand(s, 2);
    else if (how & 2) creature_fall_move(s);
    const Vec4 zero{0.0f, 0.0f, 0.0f, 0.0f};
    const f32 step = g_0052b750;
    Vec4 p;
    engine::actor_point(&p, s, zero, step * creature_speed(s));
    vcall<void>(s, 21, 0.0f, zero, s32(-1), 0u);
    creature_set_health(s->health_max, s);
    s->state = u32(s->state) & ~0x2000000u;
    const u32 tf = *reinterpret_cast<const be<u32>*>(tdata(s) + 0x1c);
    u32 f = s->flags;
    f = (tf & 1) ? (f | 0x4000000u) : (f & ~0x4000000u);
    s->flags = f;
    if (u32(*reinterpret_cast<const be<u32>*>(tdata(s) + 0x1c)) & 2) s->flags = f | 0x80000000u;
    if (u32(*reinterpret_cast<const be<u32>*>(tdata(s) + 0x1c)) & 0x10) s->flags = u32(s->flags) | 0x40000000u;
    if (u8* mo = reinterpret_cast<u8*>(s->model.get())) {
        if (s32(u32(s->state)) < 0) {
            fld<be<u64>>(mo, 0xc0) = u64(fld<be<u64>>(mo, 0xc0)) | 8;
            fld<be<u64>>(mo, 0xc8) = u64(fld<be<u64>>(mo, 0xc8)) & ~8ull;
        }
    }
    if (s32(u32(s->state)) < 0) g_body_push.flag = 0;
}

// Binds the soldier to template entry `t` and brain `brain` (whose slot 2 learns of it): the stance
// ("ANIStand"), the anim controller, the basis from the instance, the template, a reset, health 30.
// @gow1 0008466c
void creature_init(Creature* s, vfs::TemplateInstance* t, u8* brain) {
    engine::actor_bind_model(s);
    for (auto& w : s->_2c8) w = 0;
    s->_2f8 = u32(s->_2f8) & 0xffffe008u;
    s->mode = 0xff;
    s->spawned = nullptr;
    s->_2ac = 0.0f;
    s->_2a8 = 0.0f;
    s->tmpl = t;
    s->brain = brain;
    if (brain) vcall<void>(brain, 2, s);
    const u16 kind = *reinterpret_cast<const be<u16>*>(ptr<u8>(u32(fld<be<u32>>(t, 8))) + 0x18);
    const u32 data = fld<be<u32>>(s->tmpl.get(), 8);
    u8* st = reinterpret_cast<u8*>(game::stance_alloc(0xe8));
    game::stance_construct(reinterpret_cast<game::CreatureStance*>(st), reinterpret_cast<u8*>(s), 100, kind, game::stance_state_table(), data);
    s->stance = st;
    s->_2f8 = u32(s->_2f8) & 0xffffe008u;
    s->aura = nullptr;
    creature_set_aura(s, s->mode & 1);
    s->_324 = 0.0f;
    s->_320 = -1;
    s->_322 = -1;
    s->_328 = 0.0f;
    u8* a = static_cast<u8*>(static_cast<void*>(game::combat_ctl_alloc(0x208)));
    game::combat_ctl_construct(reinterpret_cast<game::CombatCtl*>(a), reinterpret_cast<u8*>(s));
    s->anim_ctl = a;
    game::combat_ctl_set_file(reinterpret_cast<game::CombatCtl*>(a), s32(*reinterpret_cast<const be<u32>*>(tdata(s) + 0x240)));
    s->_30c = nullptr;
    s->_310 = nullptr;
    std::memcpy(s->basis, &s->instance->local, sizeof(Mat4));
    creature_apply_template(s);
    s->_278 = 0;
    vcall<void>(s, 3, 1u);
    u8* o = static_cast<u8*>(static_cast<void*>(game::group_link_alloc(0x1c)));
    game::group_link_construct(reinterpret_cast<game::GroupLink*>(o), reinterpret_cast<u8*>(s));
    s->_308 = o;
    auto& iflags = *reinterpret_cast<be<u32>*>(&s->instance->children[13]);   // not a list here: flags
    iflags = u32(iflags) | 0x80000u;
    s->health = 30.0f;
    s->health_max = 30.0f;
    s->state = u32(s->state) & ~0x2000000u;
    u8* part = child_of(s->instance, 15);
    engine::model_obj_material_set(reinterpret_cast<engine::ModelObj*>(part), s32(u32(s->state)) < 0 ? 1 : 3);
    engine::model_obj_material_drop(reinterpret_cast<engine::ModelObj*>(part));
    engine::c13_part_set_layer_mode(reinterpret_cast<engine::C13Part*>(part), 3);
}

// @gow1 00084abc @gow1 00084b60
void creature_construct(Creature* s, Obj* owner, vfs::TemplateInstance* t, u8* brain, u32 woken) {
    engine::phys_actor_construct(s, owner);
    s->vt = k_creature_vt;
    s->_308 = nullptr;
    s->flags2 = 0;
    s->_2f8 = 0;
    if (woken) s->state = u32(s->state) | 0x80000000u;
    creature_init(s, t, brain);
}

// ---------------------------------------------------------------------------------------------------------
// the player soldier (0x350 bytes, vtable 0x4d2140): a creature the player's own creature lends its
// health to, with Athena's blade ("goAthenaBlade") on the player's right hand while it lives

struct PlayerSoldier : Creature {
    be<u32> flags3;             // 0x33c bit 0: the player's health still to be copied in
    bep<u8> arm;                // 0x340 the "MAT_shreddedArm" material
    u8 _344[0xc];
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(PlayerSoldier, flags3, 0x33c);
#pragma clang diagnostic pop
GOWC_SIZE(PlayerSoldier, 0x350);

bep<mem::Pool> g_player_soldier_pool;   // @gow1 0053ae34
bep<Node> g_athena_blade;               // @gow1 0053ae30 the blade spawned on the player's hand

namespace {
u8* player_obj() { return ptr<u8>(u32(g_player_obj)); }
Creature* player_creature() { return ptr<Creature>(u32(fld<be<u32>>(player_obj(), 4))); }
}  // namespace

// The blade's cut: while the player's anim controller drives channel 12, a segment from the blade's
// position 32 back along its forward row; a hit goes to the player's slot 13 object (+0x38).
// @gow1 0008b5e4
void athena_blade_cut(PlayerSoldier*) {
    Node* blade = g_athena_blade;
    if (!blade) return;
    Creature* pl = player_creature();
    u8* ac = vcall<u8*>(pl, 12);
    if (foe::combat_move_damage(foe::combat_ctl(ac), 0xc) == 0.0f) return;
    const Mat4* m = &blade->local;
    if (s16(blade->joint) != -1) {
        engine::WorldNode* wn = static_cast<engine::WorldNode*>(blade);
        if (u64(wn->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(wn, engine::g_xform_stamp);
        m = &wn->world;
    }
    const Mat4 t = *m;
    const Vec4 from{t.m[12], t.m[13], t.m[14], t.m[15]};
    const Vec4 to{f32(t.m[12]) - (f32(t.m[8]) + f32(t.m[8])) * 16.0f, f32(t.m[13]) - (f32(t.m[9]) + f32(t.m[9])) * 16.0f,
                  f32(t.m[14]) - (f32(t.m[10]) + f32(t.m[10])) * 16.0f, f32(t.m[15]) - (f32(t.m[11]) + f32(t.m[11])) * 16.0f};
    engine::CollQuery& q = engine::g_coll_query;
    q._00 = 0xff9ce00fu;
    q._10[5] = 0;
    q.mask = 0x0b130000u;
    q.flags = 2;
    q._10[1] = addr_of(pl->instance.get());
    q.report = nullptr;
    q._10[0] = 0;
    q._10[2] = 0;
    q._10[3] = 0;
    q._10[4] = 0;
    if (gowc::engine::level_hit_segment(gowc::ptr<gowc::engine::ObjClass>(u32(g_00563984)), from, to) == 0) return;
    u8* o = vcall<u8*>(pl, 13);
    const engine::CollHit& h = engine::g_coll_hit;
    const s32 mat = s32(u32(*ptr<be<u32>>(u32(h.material) + u32(g_00539c60))));
    foe::weapon_slot_spark(o + 0x38, reinterpret_cast<u8*>(pl), mat, h.point, h.normal, ptr<engine::ObjClass>(u32(h.group)));
}

// Swaps the shredded arm's texture with the level's "MAT_MAIfclh" (not while the game object's +0x1c4 is set).
// @gow1 0008b8e0
void player_soldier_swap_arm(PlayerSoldier* s) {
    if (fld<be<u32>>(ptr<u8>(gowc::addr_of(gowc::game::g_game_statics.game.get())), 0x1c4) != 0) return;
    u8* a = ptr<u8>(engine::level_find(reinterpret_cast<u8*>(game::g_level_system.hero_level.get()), "MAT_MAIfclh"));
    u8* b = s->arm;
    if (!a || !b) return;
    be<u32>& x = fld<be<u32>>(fld<bep<u8>>(a, 0x64).get(), 0x38);
    be<u32>& y = fld<be<u32>>(fld<bep<u8>>(b, 0x64).get(), 0x38);
    const u32 t = x;
    x = u32(y);
    y = t;
}

// Takes the blade away: the player's creature gets its own health and the arm its texture back.
// @gow1 0008b97c
void athena_blade_remove(PlayerSoldier* s) {
    if (!g_athena_blade) return;
    engine::instance_def_release(g_athena_blade);
    g_athena_blade = nullptr;
    Creature* pl = player_creature();
    fld<be<u16>>(vcall<u8*>(pl, 11), 0xa0) = 0;
    void* o = vcall<void*>(pl, 13);
    game::aura_show(reinterpret_cast<game::CreatureAura*>(o), s32(0));
    game::aura_show(reinterpret_cast<game::CreatureAura*>(o), s32(1));
    u8* po = player_obj();
    fld<be<u32>>(po, 0xc) = u32(fld<be<u32>>(po, 0xc)) & ~8u;
    const u8* pst = reinterpret_cast<const u8*>(&game::g_player_stats_tweaks);
    fld<be<f32>>(g_0053aaa4, 0x5c) = *reinterpret_cast<const be<f32>*>(pst + g_0053aaa4[0x77] * 4u + 0x14);
    Actor* a = ptr<Actor>(u32(fld<be<u32>>(po, 4)));
    a->_168 = game::player_health_full(reinterpret_cast<game::PlayerCtl*>(po));
    Actor* a2 = ptr<Actor>(u32(fld<be<u32>>(po, 4)));
    engine::actor_set_164(a2, game::player_health_full(reinterpret_cast<game::PlayerCtl*>(po)));
    player_soldier_swap_arm(s);
}

// Puts the blade on the player's right hand ("RWEAPIH").
// @gow1 0008baec
void athena_blade_give(PlayerSoldier* s) {
    Node* blade = static_cast<Node*>(engine::instance_from_name("goAthenaBlade"));
    g_athena_blade = blade;
    if (!blade) return;
    magic::berserk_blade_enable(0);
    game::player_rage_set(reinterpret_cast<game::PlayerCtl*>(player_obj()), 0);
    Creature* pl = player_creature();
    Instance* in = pl->instance;
    const s16 j = s16(engine::model_find_joint(in->model, engine::name_hash("RWEAPIH", 0)));
    engine::instance_attach(in, g_athena_blade.get(), j);
    fld<be<u32>>(g_athena_blade.get(), 0xec) = u32(fld<be<u32>>(g_athena_blade.get(), 0xec)) | 0x200;
    fld<be<u16>>(vcall<u8*>(pl, 11), 0xa0) = 1;
    void* o = vcall<void*>(pl, 13);
    game::aura_hide(reinterpret_cast<game::CreatureAura*>(o), s32(0));
    game::aura_hide(reinterpret_cast<game::CreatureAura*>(o), s32(1));
    u8* po = player_obj();
    fld<be<u32>>(po, 0xc) = u32(fld<be<u32>>(po, 0xc)) | 8;
    s->arm = static_cast<u8*>(engine::find_named("MAT_shreddedArm"));
    player_soldier_swap_arm(s);
}

// @gow1 0008bca0
void player_soldier_pool_destroy() {
    mem::pool_destroy(g_player_soldier_pool.get());
    g_player_soldier_pool = nullptr;
}

// @gow1 0008bcdc
void player_soldier_pool_create() {
    if (g_player_soldier_pool) return;
    u8* level = game::level_perm_or_innermost();
    g_player_soldier_pool = mem::pool_create(*reinterpret_cast<bep<mem::Heap>*>(level + 0x74), 0x350, 1, 0, 0x10);
}

// @gow1 0008bd4c
void player_soldier_free(void* p) { mem::pool_free(g_player_soldier_pool.get(), p); }

// @gow1 0008bd7c
void* player_soldier_alloc() {
    if (!g_player_soldier_pool) player_soldier_pool_create();
    return mem::pool_alloc(g_player_soldier_pool.get());
}

// slot 8: 0x613a4 (the hurt), and the player's creature follows the soldier's health (+0x168 - +0x164)
// @gow1 0008bdec
s32 player_soldier_slot8(PlayerSoldier* s, f32 amount) {
    const u32 r = foe::actor_hurt(s, amount);
    if (g_athena_blade) engine::actor_set_164(player_creature(), f32(s->_168) - f32(s->_164));
    return s32(r);
}

extern const engine::ActorFn k_player_soldier_vt[];

// slot 0: the blade goes, the player's creature takes the player template (g_player_stats_tweaks +0x48)
// back.
// @gow1 0008be60 @gow1 0008c178
void player_soldier_destruct(PlayerSoldier* s) {
    s->vt = k_player_soldier_vt;
    athena_blade_remove(s);
    game::ares_cam_release();
    u8* po = player_obj();
    Creature* pl = player_creature();
    fld<be<u32>>(po, 0xc) = u32(fld<be<u32>>(po, 0xc)) & ~0x10u;
    const s16 ref = s16(u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(&game::g_player_stats_tweaks) + 0x48)));
    creature_set_template(pl, vfs::template_instance(g_0053afa0.get(), u16(ref), true));
    creature_destruct(s);
}

// @gow1 0008befc @gow1 0008bf64
void player_soldier_construct(PlayerSoldier* s, Obj* owner, vfs::TemplateInstance* t, u8* brain, u32 woken) {
    creature_construct(s, owner, t, brain, woken);
    s->vt = k_player_soldier_vt;
    s->flags3 = 1;
    game::ares_cam_bind(s);
    u8* po = player_obj();
    fld<be<u32>>(po, 0xc) = u32(fld<be<u32>>(po, 0xc)) | 0x10;
    athena_blade_give(s);
}

// Each frame: the player's creature on the "Player Soldier Tweaks" template, the health shared both ways
// while the blade is out, the blade's cut.
// @gow1 0008bfcc
void player_soldier_sync(PlayerSoldier* s) {
    Creature* pl = player_creature();
    const s16 ref = s16(u16(g_005056a8));
    if (u32(u16(fld<be<u16>>(pl->tmpl.get(), 0x12))) != u32(s32(ref)))
        creature_set_template(pl, vfs::template_instance(g_0053afa0.get(), u16(ref), true));
    if (u32(s->flags3) & 1) {
        if (!g_athena_blade) return;
        pl->_168 = s->_168;
        engine::actor_set_164(pl, f32(s->_168) - f32(s->_164));
        s->flags3 = u32(s->flags3) & ~1u;
    }
    if (!g_athena_blade) return;
    engine::actor_set_164(s, f32(pl->_168) - f32(pl->_164));
    athena_blade_cut(s);
}

// slot 2
// @gow1 0008c118
u32 player_soldier_update(PlayerSoldier* s, u32 arg) {
    player_soldier_sync(s);
    game::cam_volume_select(g_ares_camera[0].get(), 0);
    return creature_update(s, arg);
}

// slot 1
// @gow1 0008c214
void player_soldier_delete(PlayerSoldier* s) {
    player_soldier_destruct(s);
    player_soldier_free(s);
}

// ---------------------------------------------------------------------------------------------------------
// the button-mash meter's owner (a creature-sized object; only its fields 0x34c-0x35c and 0x3c0 here)

// @gow1 0008c2b4
void bar_meter_show(u8* o) {
    fld<be<u32>>(o, 0x3c0) = u32(fld<be<u32>>(o, 0x3c0)) | 1;
    fld<be<u16>>(vcall<u8*>(o, 11), 0xa0) = 1;
}

// @gow1 0008c30c
void bar_meter_hide(u8* o) {
    fld<be<u32>>(o, 0x3c0) = u32(fld<be<u32>>(o, 0x3c0)) & ~1u;
    fld<be<u16>>(vcall<u8*>(o, 11), 0xa0) = 0;
}

// Sets +0xb4 of the instance's class 30 objects of kinds 0..10.
// @gow1 0008c364
void instance_set_c30_value(f32 v, void*, Instance* in) {
    for (u8* l = static_cast<u8*>(in->children[engine::child_slot(30)].get()); l;
         l = fld<bep<u8>>(l, 0).get()) {
        u8* o = (addr_of(l) == 0x14) ? nullptr : l - 0x1c;
        if (((u32(fld<be<u32>>(o, 8)) >> 16) & 0xfff) <= 10) fld<be<f32>>(o, 0xb4) = v;
    }
}

// the meter's stage (+0x350), presses (+0x354), and what to show (+0x35c)
// @gow1 0008c3cc
void bar_meter_next_stage(u8* o) {
    fld<be<u32>>(o, 0x34c) = 0;
    fld<be<s32>>(o, 0x350) = s32(fld<be<s32>>(o, 0x350)) + 1;
    fld<be<u32>>(o, 0x354) = 0;
}

// @gow1 0008c3ec
void bar_meter_lose(u8* o, s32 n) {
    const s32 v = s32(fld<be<s32>>(o, 0x354)) - n;
    fld<be<s32>>(o, 0x354) = v;
    if (v < 0) fld<be<s32>>(o, 0x354) = 0;
    fld<be<u32>>(o, 0x34c) = 0;
}

// @gow1 0008c414
void bar_meter_pick_prompt(u8* o, u32 pressed) {
    const s32 stage = fld<be<s32>>(o, 0x350);
    const s32 n = fld<be<s32>>(o, 0x354);
    s32 v;
    if (!pressed) {
        if (stage == 1) {
            v = 4;
        } else if (stage == 2) {
            switch (n) {
            case 0: v = 5; break;
            case 1: v = 7; break;
            case 2: v = 9; break;
            case 3: v = 0xb; break;
            case 4: v = 0xd; break;
            default: return;
            }
        } else {
            if (stage != 0) return;
            v = 2;
        }
    } else {
        if (stage == 1) {
            v = 3;
        } else if (stage < 2) {
            if (stage != 0) return;
            v = 1;
        } else if (stage == 2) {
            switch (n) {
            case 0: v = 4; break;
            case 1: v = 6; break;
            case 2: v = 8; break;
            case 3: v = 10; break;
            case 4: v = 0xc; break;
            default: return;
            }
        } else {
            if (stage != 3) return;
            v = 0xe;
        }
    }
    fld<be<s32>>(o, 0x35c) = v;
}

// @gow1 0008c558
void bar_meter_set_model_mode(u8* o) {
    const s32 stage = fld<be<s32>>(o, 0x350);
    u8* m = fld<bep<u8>>(o, 0x194);
    if (stage == 1) {
        fld<be<u16>>(m, 0x118) = 1;
    } else if (stage > 1) {
        if (stage != 2 && stage != 3) return;
        fld<be<u16>>(m, 0x118) = 0;
    } else if (stage == 0) {
        fld<be<u16>>(m, 0x118) = 2;
    }
}

// @gow1 0008c5ac
u32 bar_meter_count(u8* o) {
    if (s32(fld<be<s32>>(o, 0x350)) < 3) {
        const u32 n = fld<be<u32>>(o, 0x354);
        if (n <= 4) return n;
    }
    return fld<be<u32>>(o, 0x358);
}

// @gow1 0008c62c
u32 bar_meter_level(u8* o) {
    if (s32(fld<be<s32>>(o, 0x350)) > 1) return 0;
    switch (u32(fld<be<u32>>(o, 0x354))) {
    case 0: return 0;
    case 1: return 1;
    case 2: return 2;
    case 3: return 3;
    case 4: return 5;
    default: return 8;
    }
}

// ---------------------------------------------------------------------------------------------------------
// the creature's small virtual slots (emitted out of line at 0x3581ac-0x358440)

// slot 6: the target, by its object handle (+0x278), if it is still alive
// @gow1 00358238
void* creature_target(Creature* c) {
    const u32 h = c->_278;
    if ((h & 0xe0000000u) != 0x20000000u) return nullptr;
    const u8* e = ptr<u8>(addr_of(g_0053a6b4.get()) + (h & 0x1ff) * 12 + 8);
    if (u32(*reinterpret_cast<const be<u32>*>(e)) != h) return nullptr;
    return ptr<void>(u32(*reinterpret_cast<const be<u32>*>(e + 8)));
}

// slot 9: the facing (+0xe8; a zero vector becomes (0, 0.0001, 0, 0)), not for wall walkers (+0x1c bit 3)
// @gow1 00358294
void creature_set_facing(Creature* c, Vec4 v) {
    f32 x = v.x, y = v.y, z = v.z, w = v.w;
    if (u32(*reinterpret_cast<const be<u32>*>(tdata(c) + 0x1c)) & 8) return;
    if (x == 0.0f && y == 0.0f && z == 0.0f && w == 0.0f) {
        w = 0.0f;
        y = 0.0001f;
        z = 0.0f;
        x = 0.0f;
    }
    c->_0e8 = Vec4{x, y, z, w};
}

// slot 10
// @gow1 003581bc
void* creature_slot10(Creature* c) { return c->_2c8; }

// slot 11
// @gow1 003581c8
u8* creature_stance(Creature* c) { return c->stance; }

// slot 12
// @gow1 003581d0
u8* creature_anim_ctl(Creature* c) { return c->anim_ctl; }

// slot 13
// @gow1 003581d8
u8* creature_aura(Creature* c) { return c->aura; }

// slot 14: creature_slot14 (0x3581e0, return 0) moved to src/engine/game/slot_ret0.cpp (the GOW2
// tables use the same code)
u32 creature_slot14(Creature*);

// slot 15
// @gow1 003581e8
u8* creature_slot15(Creature* c) { return c->_308; }

// slot 16
// @gow1 003581f0
u8* creature_brain(Creature* c) { return c->brain; }

// slot 20: out of the fight: dead (slot 26) while held (state bits 14 / 19) or pinned (+0x2c0 bit 23); 1
// otherwise
// @gow1 00358324
s32 creature_out(Creature* c) {
    const u32 st = c->state;
    if (!(st & 0x80000) && !(st & 0x4000) && !(u32(c->flags) & 0x800000)) return 1;
    return vcall<s32>(c, 26) != 0 ? 1 : 0;
}

// slot 22
// @gow1 00358428
f32 creature_slot22(Creature* c) { return tget<be<f32>>(c, 0x84); }

// slot 23: the height (template +0x238)
// @gow1 00358418
f32 creature_height(Creature* c) { return tget<be<f32>>(c, 0x238); }

// slot 24: the width (template +0x234)
// @gow1 003581f8
f32 creature_width(Creature* c) { return tget<be<f32>>(c, 0x234); }

// slot 25: the health left (0..1); wounded creatures move slower
// @gow1 00358208
f32 creature_health_frac(Creature* c) { return f32(c->health) / f32(c->health_max); }

// slot 26
// @gow1 00358218
s32 creature_dead(Creature* c) { return f32(c->health) == 0.0f ? 1 : 0; }

// slot 27: the template data
// @gow1 00358438
u8* creature_tdata(Creature* c) { return tdata(c); }

// slot 30
// @gow1 003581ac
s32 creature_slot30(Creature* c) { return s32(u32(c->flags) & 0x4000000u); }

// the wall-walk tuning object (+0x30c, 0x68 bytes from 0xd7f48)
extern const engine::ActorFn k_bar_walker_vt[];

// @gow1 003583f0  (GOW2 0x3a1124 writes its own table 0x5119a0: grab_handles_destruct2, src/gow2/game/chest2.cpp)
void walker_destruct(u8* o) { fld<bep<const engine::ActorFn>>(o, 0) = k_bar_walker_vt; }

// @gow1 003583c0 @gow2-open 003a2490  (GOW2 0x3a10f4: grab_handles_delete2, src/gow2/game/chest2.cpp)
void walker_delete(u8* o) {
    fld<bep<const engine::ActorFn>>(o, 0) = k_bar_walker_vt;
    game::walker_free(o);
}

// the counter object (+0x310, from the 0x30-byte pool)
extern const engine::ActorFn k_bar_counter_vt[];

// @gow1 0035840c @gow2-twin 003a24c0 @gow2-twin 003a24f8 @gow2-twin 003a24dc
void counter_destruct(u8* o) { fld<bep<const engine::ActorFn>>(o, 0) = k_bar_counter_vt; }

// @gow1 003583fc @gow2-open 003a24e8 @gow2-open 003a24cc
void counter_delete(u8* o) {
    fld<bep<const engine::ActorFn>>(o, 0) = k_bar_counter_vt;
    creature_small_free(o);
}

const engine::ActorFn k_bar_walker_vt[] = {AF(walker_destruct), AF(walker_delete)};      // @gow1 004d2120
const engine::ActorFn k_bar_counter_vt[] = {AF(counter_destruct), AF(counter_delete)};   // @gow1 004d2130

const engine::ActorFn k_creature_vt[] = {   // @gow1 004d2098
    AF(creature_destruct), AF(creature_delete), AF(creature_update), AF(creature_reset),
    AF(engine::phys_actor_up), AF(creature_slot5), AF(creature_target), AF(engine::actor_slot_nop),
    AF(foe::actor_hurt), AF(creature_set_facing), AF(creature_slot10), AF(creature_stance),
    AF(creature_anim_ctl), AF(creature_aura), AF(creature_slot14), AF(creature_slot15),
    AF(creature_brain), AF(creature_slot17), AF(creature_slot18), AF(creature_set_circle_bit),
    AF(creature_out), AF(creature_hit), AF(creature_slot22), AF(creature_height),
    AF(creature_width), AF(creature_health_frac), AF(creature_dead), AF(creature_tdata),
    AF(engine::actor_slot_ret0), AF(creature_aim_point), AF(creature_slot30), AF(creature_forget),
};

const engine::ActorFn k_player_soldier_vt[] = {   // @gow1 004d2140
    AF(player_soldier_destruct), AF(player_soldier_delete), AF(player_soldier_update), AF(creature_reset),
    AF(engine::phys_actor_up), AF(creature_slot5), AF(creature_target), AF(engine::actor_slot_nop),
    AF(player_soldier_slot8), AF(creature_set_facing), AF(creature_slot10), AF(creature_stance),
    AF(creature_anim_ctl), AF(creature_aura), AF(creature_slot14), AF(creature_slot15),
    AF(creature_brain), AF(creature_slot17), AF(creature_slot18), AF(creature_set_circle_bit),
    AF(creature_out), AF(creature_hit), AF(creature_slot22), AF(creature_height),
    AF(creature_width), AF(creature_health_frac), AF(creature_dead), AF(creature_tdata),
    AF(engine::actor_slot_ret0), AF(creature_aim_point), AF(creature_slot30), AF(creature_forget),
};

const engine::ActorFn k_bmi_vt[] = {   // @gow1 004d21c8 the creature's but slots 0-2 and 8 (bmi.cpp)
    AF(bmi_destruct), AF(bmi_delete), AF(bmi_update), AF(creature_reset),
    AF(engine::phys_actor_up), AF(creature_slot5), AF(creature_target), AF(engine::actor_slot_nop),
    AF(bmi_hurt), AF(creature_set_facing), AF(creature_slot10), AF(creature_stance),
    AF(creature_anim_ctl), AF(creature_aura), AF(creature_slot14), AF(creature_slot15),
    AF(creature_brain), AF(creature_slot17), AF(creature_slot18), AF(creature_set_circle_bit),
    AF(creature_out), AF(creature_hit), AF(creature_slot22), AF(creature_height),
    AF(creature_width), AF(creature_health_frac), AF(creature_dead), AF(creature_tdata),
    AF(engine::actor_slot_ret0), AF(creature_aim_point), AF(creature_slot30), AF(creature_forget),
};


// ---------------------------------------------------------------------------------------------------------
// landing and the per-frame tail

namespace {
// the playing clip's flag byte (+0x12; with no clip the default's +0x34)
u32 clip_flags(u8* anim) {
    if (fld<be<u32>>(anim, 0x4c) != 0) return ptr<u8>(u32(fld<be<u32>>(anim, 0x54)))[0x12];
    return fld<be<u16>>(ptr<u8>(u32(fld<be<u32>>(anim, 0x3c))), 0x34);
}
}  // namespace

// Lands the creature on its feet: the state becomes 1 (standing), and the stand move is picked: 0x2f while
// clinging, else by the lean (+0x250 > 0: lying down) and how it moves: lying, with a clip kind 8 or flags
// bit 0, the side the velocity points (3 / 5 forward / back, 6 / 4 left / right); lying otherwise 2; up,
// 1 when it faces away from +0x2e8 (the x / z direction, cos > 0.995 not met) and 0 facing it or with state
// bit 31. +0x150 gets the template's +0xec or +0x178 unless the clip has no flag 8. Held creatures (state
// bit 14) go through 0x90984, thrown ones are knocked down.
// @gow1 00085ae8
void creature_land_plain(Creature* c) {
    u8* anim = c->anim_ctl;
    if (fld<be<u32>>(anim, 0x4c) != 0 && ptr<u8>(u32(fld<be<u32>>(anim, 0x54)))[0x13] == 2) {
        creature_knock_down(c);
        return;
    }
    c->flags = u32(c->flags) & 0xfecffce5u;
    const u32 st = (u32(c->state) & 0xffffe800u) | 1;
    c->state = st;
    if (st & 0x4000) {
        creature_tie_move(c);
        return;
    }
    if (st & 0x80000) {
        set_move(c, 0x2f);
        return;
    }
    u16 code;
    bool lying;
    if ((clip_flags(c->anim_ctl) & 0x18) == 8 || (u32(c->flags) & 1)) {
        c->_150 = tget<be<f32>>(c, 0x178);
        lying = !(f32(c->_248.z) <= 0.0f);
        if (lying) {
            const f32 vx = c->vel.x, vy = c->vel.y, vz = c->vel.z;
            const be<f32>* m = c->xf.m;
            const f32 a0 = std::fmaf(-f32(m[1]), vy, -(f32(m[0]) * vx));
            const f32 b0 = std::fmaf(vy, -f32(m[9]), -(f32(m[8]) * vx));
            const f32 a = std::fmaf(-f32(m[2]), vz, a0);
            const f32 b = std::fmaf(vz, -f32(m[10]), b0);
            if (std::fabs(b) >= std::fabs(a)) code = b > 0.0f ? 3 : 5;
            else code = a < 0.0f ? 6 : 4;
        }
    } else {
        code = 2;
        c->_150 = tget<be<f32>>(c, 0xec);
        lying = !(f32(c->_248.z) <= 0.0f);
    }
    if (!lying) {
        if (s32(st) < 0) {
            code = 0;
        } else {
            const f32 dx = fld<be<f32>>(c, 0x2e8), dz = fld<be<f32>>(c, 0x2f0);
            f32 nx = dx, ny = 0.0f, nz = dz;
            const f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, 0.0f)));
            if (len != 0.0f) {
                const f32 inv = 1.0f / len;
                nz = dz * inv;
                nx = inv * dx;
                ny = inv * 0.0f;
            }
            const be<f32>* m = c->xf.m;
            const f32 t = f32(m[8]) * nx;
            const f32 d = std::fmaf(nz, -f32(m[10]), std::fmaf(ny, -f32(m[9]), -t));
            code = d <= 0.995f ? 1 : 0;
        }
    }
    if (!(clip_flags(c->anim_ctl) & 8)) c->_150 = 0.0f;
    set_move(c, code);
}

// The landing move by the speed it hits the ground at (`v`.y): faster than the template's +0xe0 * 16 is
// the hard landing 0x1c; below -112 the 0x1b (no +0x2d4) or 0x1a (state bit 31 clear) landing; anything
// else the plain landing 0x85ae8. A creature thrown (the clip's kind 2) is knocked down instead.
// @gow1 00085d88
void creature_pick_landing(Creature* c, Vec4 v) {
    const f32 vy = v.y;
    u8* anim = c->anim_ctl;
    if (fld<be<u32>>(anim, 0x4c) != 0 && ptr<u8>(u32(fld<be<u32>>(anim, 0x54)))[0x13] == 2) {
        creature_knock_down(c);
        return;
    }
    c->flags = u32(c->flags) & 0xfecffce5u;
    const u32 st = u32(c->state) & ~0x1000u;
    c->state = st;
    u16 code = 0x1c;
    if (!(-(tget<be<f32>>(c, 0xe0) * 16.0f) > vy)) {
        if (vy >= -112.0f) {
            creature_land_plain(c);
            return;
        }
        code = 0x1b;
        if (f32(fld<be<f32>>(c, 0x2d4)) != 0.0f) {
            if (s32(st) < 0) {
                creature_land_plain(c);
                return;
            }
            code = 0x1a;
        }
    }
    c->state = (st & 0xfffff800u) | 1;
    set_move(c, code);
}

// The look-at joint (joint_b): its blend +0x330 eases 5% of the way to +0x334 (which is cleared for the next
// frame); from 0.01 on the joint turns to the point (slot 29) of the object the animation controller looks
// at (its +0x80 handle). The joint's world frame (row 0's scale taken off), tilted back by the template's
// +0xbc degrees about x, turns its forward row towards the target by at most half of +0xc0 degrees; the
// local matrix becomes the slerp (by the blend) from the current orientation to that one, scaled again and
// put back under the parent. The model's world joints go stale (stamp 0, a new transform stamp).
// @gow1 00087d5c
void creature_aim_joint(Creature* c) {
    const f32 a0 = c->aim;
    const f32 a = std::fmaf(f32(c->aim_to) - a0, engine::pc_ease(0.05f), a0);   // (PC: 5% a 60 Hz frame)
    c->aim_to = 0.0f;
    c->aim = a;
    if (a < 0.01f) return;
    const s32 jb = s16(c->joint_b);
    u8* ac = vcall<u8*>(c, 12);
    const u32 h = fld<be<u32>>(ac, 0x80);
    if (h & 0xe0000000u) return;
    const u8* e = ptr<u8>(addr_of(g_0053a6b4.get()) + (h & 0x1ff) * 12 + 8);
    if (u32(*reinterpret_cast<const be<u32>*>(e)) != h) return;
    void* target = ptr<void>(u32(*reinterpret_cast<const be<u32>*>(e + 8)));
    if (!target) return;
    engine::aim_joint_turn(c->instance->model, jb, target, 29, (tget<be<f32>>(c, 0xbc) / 360.0f) * 6.283184051513672f,
                           ((tget<be<f32>>(c, 0xc0) * 0.5f) / 180.0f) * 3.141592025756836f, a, vec_turn_within);   // (src/engine/game/aim_joint.cpp)
}


// After a move: the look-at joint, the aura's effect (template +0x82) and the animation step.
// @gow1 00088638
void creature_finish_frame(Creature* c) {
    if (s16(c->joint_b) != -1) creature_aim_joint(c);
    if (u8* a = c->aura) {
        foe::aura_set_weapon(reinterpret_cast<game::CreatureAura*>(a), s16(tget<be<s16>>(c, 0x82)));
        foe::aura_frame(reinterpret_cast<game::CreatureAura*>(c->aura.get()));
    }
    foe::combat_frame(foe::combat_ctl(c->anim_ctl.get()));
}


// Turns the creature round on the spot: the right and forward rows of the transform flip, the up row is
// their cross product again (normalized), the previous transform's forward row moves 0.1 along the new right
// row, and the sideways lean (+0x248 x, z) flips. State bit 29 marks the turn.
// @gow1 000852e8
void creature_turn_around(Creature* c) {
    c->_13c.x = 0.1f;
    c->_13c.y = 1.11111f;
    c->state = u32(c->state) | 0x20000000u;
    Vec4* r = reinterpret_cast<Vec4*>(c->xf.m);
    r[2] = Vec4{-f32(r[2].x), -f32(r[2].y), -f32(r[2].z), -f32(r[2].w)};
    r[0] = Vec4{-f32(r[0].x), -f32(r[0].y), -f32(r[0].z), -f32(r[0].w)};
    const f32 ax = r[0].x, ay = r[0].y, az = r[0].z;
    const f32 bx = r[2].x, by = r[2].y, bz = r[2].z;
    f32 y = std::fmaf(bz, ax, -(az * bx));
    f32 x = std::fmaf(az, by, -(ay * bz));
    f32 z = std::fmaf(ay, bx, -(by * ax));
    const f32 len = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y)));
    if (len != 0.0f) {
        const f32 inv = 1.0f / len;
        z = z * inv;
        x = x * inv;
        y = y * inv;
    }
    r[1] = Vec4{x, y, z, 0.0f};
    Vec4* p = reinterpret_cast<Vec4*>(c->xf_prev.m) + 2;
    *p = Vec4{std::fmaf(r[0].x, 0.1f, p->x), std::fmaf(r[0].y, 0.1f, p->y), std::fmaf(r[0].z, 0.1f, p->z),
              std::fmaf(r[0].w, 0.1f, p->w)};
    c->_248.x = -f32(c->_248.x);
    c->_248.z = -f32(c->_248.z);
}


// The ground under a standing creature (state bit 0; otherwise bits 13 and 19 just clear): ground material
// flag 4 starts the clinging state (bit 19, through the plain landing, the move timers zeroed) and losing it
// ends it; flag 0x10000000 sets state bit 13. While clinging the clip restarts unless it is a thrown one (kind 2)
// or one still at its start (+0x164 <= 0).
// @gow1 0008aab8
void creature_update_ground(Creature* c) {
    const u32 st = c->state;
    if (!(st & 1)) {
        c->state = st & 0xfff7dfffu;
        return;
    }
    const u32 m = *ptr<be<u32>>(u32(c->_220) + u32(g_00539c3c));
    if (st & 0x80000) {
        if (!(m & 4)) {
            c->state = st & 0xfff7dfffu;
            creature_land_plain(c);
            c->timer = 0.0f;
        }
    } else if (m & 4) {
        c->state = (st & 0xfd7fffffu) | 0x80000u | 0x2000u;
        creature_land_plain(c);
        c->timer = 0.0f;
        c->_2a4 = 0.0f;
        c->_2a8 = 0.0f;
    }
    u32 s2 = c->state;
    s2 = (m & 0x10000000u) ? (s2 | 0x2000u) : (s2 & ~0x2000u);
    c->state = s2;
    if (!(s2 & 0x80000)) return;
    u8* anim = c->anim_ctl;
    if (fld<be<u32>>(anim, 0x4c) != 0) {
        if (ptr<u8>(u32(fld<be<u32>>(anim, 0x54)))[0x13] == 2) return;
        if (f32(fld<be<f32>>(ptr<u8>(u32(fld<be<u32>>(anim, 0x48))), 0x164)) <= 0.0f) return;
    }
    game::combat_ctl_stop(reinterpret_cast<game::CombatCtl*>(anim));
}


// The object the creature carries (template +0x20, e.g. a weapon): spawned once and kept at +0x31c. It gets
// message 0x415 naming the first entry of the creature instance's +0xf4 list, and the instance's world matrix
// lifted 1 up as its local matrix.
// @gow1 00084c04
Node* creature_spawn_object(Creature* c) {
    if (c->spawned) return c->spawned;
    const char* name = reinterpret_cast<const char*>(tdata(c) + 0x20);
    if (name[0] == 0) return nullptr;
    Node* o = static_cast<Node*>(engine::instance_from_name(name));
    if (!o) return nullptr;
    Instance* in = c->instance;
    engine::InstanceEvent msg{};
    msg.type = 0x415;
    const u32 head = addr_of(in->_f4.get());
    u32 first = 0;
    if (head != 0) {
        const u32 f = *ptr<be<u32>>(head);
        if (f != head) first = *ptr<be<u32>>(f + 8);
    }
    msg.a = first;
    const Mat4* src = &in->local;
    if (s16(in->joint) != engine::kJointNone) {
        if (u64(in->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(in, engine::g_xform_stamp);
        src = &in->world;
    }
    const Mat4 m = *src;
    engine::message_post(g_006cffd0[0x15].get(), reinterpret_cast<Instance*>(o), &msg);
    o->local = m;
    o->local.m[12] = f32(m.m[12]) + 0.0f;
    o->local.m[13] = f32(m.m[13]) + 1.0f;
    o->local.m[14] = f32(m.m[14]) + 0.0f;
    o->local.m[15] = f32(m.m[15]) + 0.0f;
    engine::node_touch(o);
    foe::actor_sleep_tree(c);
    foe::actor_deactivate_c17_tree(c);
    foe::actor_deactivate_c39_tree(c);
    c->spawned = o;
    return o;
}


// The hit reaction: a new hit (+0x268 set, the cool-down +0x298 run out) plays the reaction clip with a push
// along the hit's direction plus the instance's +0x40 row (6 * 16 * the step * slot 22), its strength scaled
// by the difficulty and the player stats (kind 6 for attackers whose MFX template has flag 0x10, else 4);
// the cool-down restarts at 1 and runs down by the step * the speed. Slot 21 then clears the hit.
// @gow1 00084f70
void creature_react_to_hit(Creature* c) {
    f32 step = g_0052b750;
    step = step * creature_speed(c);
    if (f32(c->hit_amount) == 0.0f) {
        const f32 cool = f32(c->_298) - step;
        c->_298 = cool >= 0.0f ? cool : 0.0f;   // a NaN becomes 0 here ...
    } else if (f32(c->_298) != 0.0f) {
        const f32 cool = f32(c->_298) - step;
        c->_298 = cool < 0.0f ? 0.0f : cool;    // ... and stays NaN here
    } else {
        const be<f32>* lm = c->instance->local.m;
        const f32 hx = f32(c->hit_dir.x) + f32(lm[8]);
        const f32 hz = f32(c->hit_dir.z) + f32(lm[10]);
        const f32 hw = c->hit_dir.w, lw = lm[11];
        f32 dx = hx, dz = hz, dy = 0.0f;
        const f32 len = std::sqrt(std::fmaf(hz, hz, std::fmaf(hx, hx, 0.0f)));
        if (len != 0.0f) {
            const f32 inv = 1.0f / len;
            dx = hx * inv;
            dz = hz * inv;
            dy = ((inv * 0.0f) * 6.0f) * 16.0f;
        }
        const f32 sc = vcall<f32>(c, 22);
        const s32 who = c->hit_by;
        s32 kind = 4;
        if (who >= 0) {
            const u8* t = reinterpret_cast<const u8*>(vfs::template_instance(g_0053b180.get(), who, true));
            if (u32(fld<be<u32>>(const_cast<u8*>(t), 0x18)) & 0x10) kind = 6;
        }
        const u8* pst = reinterpret_cast<const u8*>(&game::g_player_stats_tweaks);
        const s32 diff = s16(*reinterpret_cast<const be<u16>*>(g_00505050));
        const u32 lvl = fld<be<u32>>(ptr<u8>(gowc::addr_of(gowc::game::g_game_statics.game.get())), 0x1c4);
        f32 str = f32(*reinterpret_cast<const be<f32>*>(g_00539c04 + diff * 12 + 4)) *
                  f32(*reinterpret_cast<const be<f32>*>(pst + lvl * 32 + 0x200 + 8));
        if (u32(fld<be<u32>>(ptr<u8>(u32(g_player_obj)), 0xc)) & 2)
            str = str * f32(*reinterpret_cast<const be<f32>*>(pst + g_0053aaa4[0x7d] * 72u + 0x90 + 8));
        const Vec4 push{(step * ((dx * 6.0f) * 16.0f)) * sc, (step * dy) * sc, (step * ((dz * 6.0f) * 16.0f)) * sc,
                        (step * (((hw + lw) * 6.0f) * 16.0f)) * sc};
        gowc::foe::combat_hit(gowc::foe::combat_ctl(c->anim_ctl), str * f32(c->hit_amount), -1, -1, who, push, 0, kind);
        c->_298 = 1.0f;
    }
    vcall<void>(c, 21, 0.0f, Vec4{0.0f, 0.0f, 0.0f, 0.0f}, s32(-1), u32(0));
}


namespace {
// the ground material flags under the creature (+0x220 / +0x224 into the two flag tables)
u32 mat_flags(u32 index, u32 base) { return *ptr<be<u32>>(index + base); }

// the common end of the wall / ledge checks: the creature gets up (the brain hears it first when state bits
// 31 and 7 are set)
s32 ledge_get_up(Creature* c) {
    const u32 s = c->state;
    if (s32(s) < 0 && (s & 0x80)) foe::player_brain_land(reinterpret_cast<game::PlayerBrain*>(c->brain.get()), c);
    creature_get_up(c);
    return 0;
}

// no clip playing: what the wall contact (state bits 4 / 5) does
s32 ledge_no_clip(Creature* c, u32 st) {
    if ((st & 0x20) && !(st & 0x300000)) {
        const u32 fl = c->flags;
        if (fl & 0x300) {
            // pinned against the wall: lie down facing away from it (+0x100: the right row becomes the
            // forward one, else the other way round)
            c->_248 = Vec4{0.0f, tget<be<f32>>(c, 0x120) * 16.0f, tget<be<f32>>(c, 0x114) * 16.0f, c->_248.w};
            be<f32>* m = c->xf.m;
            const f32 fx = m[8], fy = m[9], fz = m[10], fw = m[11];
            if (u32(c->flags) & 0x100) {
                for (int i = 0; i < 4; ++i) m[8 + i] = f32(m[i]);
                m[0] = -fx; m[1] = -fy; m[2] = -fz; m[3] = -fw;
            } else {
                for (int i = 0; i < 4; ++i) m[8 + i] = -f32(m[i]);
                m[0] = fx; m[1] = fy; m[2] = fz; m[3] = fw;
            }
            c->_13c.x = 0.1f;
            c->_13c.y = 1.11111f;
            c->state = u32(c->state) | 0x20000000u;
            c->_288 = 0.1f;
            c->flags = u32(c->flags) | 0x20u | 0x1000000u;
            return ledge_get_up(c);
        }
        if (tget<be<f32>>(c, 0x10c) * 16.0f * 0.5f < std::fabs(f32(c->_248.x))) return 0;
        if (f32(c->_248.z) >= 0.0f) return 0;
        if (mat_flags(c->_224, g_00539c40) & 0x80) return 0;
        c->_288 = 0.25f;
        c->flags = fl | 0x20u;
        creature_turn_around(c);
        c->flags = u32(c->flags) | 0x1000000u;
        c->_248.x = 0.0f;
        c->_248.y = tget<be<f32>>(c, 0x118) * 16.0f;
        return ledge_get_up(c);
    }
    c->_248.y = tget<be<f32>>(c, 0xc4) * 16.0f;
    const u32 s = c->state;
    if (!(s & 0x30)) return ledge_get_up(c);
    if (!(s & 0x10)) {
        if ((s & 0x100000) && !(f32(c->_248.z) >= 0.0f)) creature_turn_around(c);
        c->flags = u32(c->flags) | 0x1000000u;
        return ledge_get_up(c);
    }
    const u32 fl = c->flags;
    if (!(fl & 0x40) && !(f32(c->_248.z) >= 0.0f)) {
        c->_288 = 0.25f;
        c->flags = fl | 0x20u;
        creature_turn_around(c);
        return ledge_get_up(c);
    }
    if (u32(c->flags2) & 0x20000) {
        // a creature that can hang on: it stands (state 1) in the hang move 0x32 / 0x31 (flags bit 27), or
        // 0x34 off a wall (no state bit 31, no flags bit 6, or ground material flag 0x10000000)
        const u32 st2 = (s & 0xfffff800u) | 1;
        c->_150 = 0.0f;
        c->state = st2;
        u16 code = 0x34;
        if (s32(st2) < 0 && (fl & 0x40) && !(mat_flags(c->_220, g_00539c3c) & 0x10000000u))
            code = (fl & 0x08000000u) ? 0x32 : 0x31;
        set_move(c, code);
        c->flags = u32(c->flags) | 0x800000u;
        fld<be<u32>>(c, 0x14c) = 0;
        c->_13c.w = 1.0f;
        c->_13c.z = 1.0f;
        c->state = u32(c->state) | 0x40000000u;
        c->_248 = Vec4{0.0f, 0.0f, 0.0f, 0.0f};
        c->vel = Vec4{0.0f, 0.0f, 0.0f, 0.0f};
        return 1;
    }
    // slid down a wall: the lean by how much the up row leans into the wall (2 * 16 * the dot, 0..64)
    c->_288 = 5.0f;
    c->flags = fl | 0x20u;
    const be<f32>* m = c->xf.m;
    const f32 wx = -f32(m[8]), wz = -f32(m[10]);
    f32 nx = wx, nz = wz, ny = 0.0f;
    const f32 len = std::sqrt(std::fmaf(wz, wz, std::fmaf(wx, wx, 0.0f)));
    if (len != 0.0f) {
        const f32 inv = 1.0f / len;
        nz = wz * inv;
        nx = wx * inv;
        ny = inv * 0.0f;
    }
    const f32 d = std::fmaf(f32(m[6]), nz, std::fmaf(f32(m[4]), nx, f32(m[5]) * ny));
    const f32 t = (d + d) * 16.0f;
    f32 lean;
    if (t <= 0.0f) lean = 0.0f + 0.0f;
    else if (t < 32.0f) lean = t + t;
    else lean = 64.0f;
    c->_248.z = lean;
    return ledge_get_up(c);
}
}  // namespace

// The creature against walls and ledges: a fast fall from a wall (state bit 2) stands it (how 3); with
// +0x2f8 bit 0 and no clip playing, a wall contact turns it round, lays it down or (+0x2c4 bit 17) hangs it
// on (returns 1); with a clip, flags2 bit 6 and a fall speed between the template's +0xcc and +0xd0 (* 16)
// it lands with the template's +0xc8 * 16 upwards.
// @gow1 00085450
s32 creature_check_ledge(Creature* c) {
    if ((u32(c->state) & 4) && f32(c->vel.y) < tget<be<f32>>(c, 0xd4) * 16.0f) creature_stand(c, 3);
    if (!(u32(c->_2f8) & 1)) return 0;
    const u32 st = c->state;
    bool check_clip;
    if ((st & 1) || (st & 0x30) || (st & 0x80)) check_clip = true;
    else if (!(st & 8) || !(u32(c->flags) & 2)) check_clip = false;
    else check_clip = !(f32(c->timer) >= 0.1f);
    if (check_clip && fld<be<u32>>(c->anim_ctl.get(), 0x4c) == 0) return ledge_no_clip(c, st);
    if (!(u32(c->flags2) & 0x40)) return 0;
    if (u32(c->flags) & 0x10) return 0;
    if (!(st & 4) && !(st & 8)) return 0;
    const f32 vy = c->vel.y;
    if (tget<be<f32>>(c, 0xcc) * 16.0f <= vy) return 0;
    if (!(tget<be<f32>>(c, 0xd0) * 16.0f < vy)) return 0;
    c->vel.y = 0.0f;
    const f32 up = tget<be<f32>>(c, 0xc8);
    const f32 side = (up * 0.0f) * 16.0f;
    c->vel = Vec4{side + f32(c->vel.x), std::fmaf(up, 16.0f, 0.0f), side + f32(c->vel.z), side + f32(c->vel.w)};
    creature_land(c);
    u8* anim = c->anim_ctl;
    fld<be<f32>>(anim, 0x2c) = 1.0f;
    fld<be<f32>>(anim, 0x34) = 0.0f;
    fld<be<f32>>(anim, 0x30) = 1.0f;
    return 0;
}


// ---------------------------------------------------------------------------------------------------------
// moving the body: clinging to a wall, the step against the world, walking

be<u32> g_creature_wall_contact;   // @gow1 0053ae2c the contact bits of the last wall a creature clung to

namespace {
u32 ground_flags(const Creature* c) { return *ptr<be<u32>>(u32(c->_220) + u32(g_00539c3c)); }
// a landing that keeps its feet: flat enough ground (`ground` from the body test) not flagged 0x20
void land_or_fall(Creature* c, f32 ground) {
    if (ground > f32(g_00539c34) && !(ground_flags(c) & 0x20)) creature_land_plain(c);
    else creature_knock_down(c);
}
Vec4 at_108(const Creature* c) { return Vec4{c->_108.x, c->_108.y, c->_108.z, c->_108.w}; }
}  // namespace

// The move while clinging to a wall (state bits 13 / 19). 0x49eb4 holds the body against the wall; its
// contact bits (bit 0 the wall in front, 1..2 on the right, 3..4 on the left) are kept in 0x53ae2c. Without
// the clinging bit 19 the creature just lands or falls. Clinging, the sideways lean +0x248 drifts by
// 1.6 * the step towards the free side (+0x2a4 eases at 1.2 * the step to -1 / 0 / 1, or -0.5 / 0 / 0.5
// with the wall in front), the timer advances twice the step and +0x2a8 becomes the sway
// (sin t + sin 2.7 (t + 2)) * |sin 2.7 (t + 2)| * 0.15, less while the creature is under the template's
// +0x218. Losing the wall stands the creature up and, when the last contact was in front or at the side,
// tests a segment 16 long from 1.6 above the body's point (along the up row) towards the old wall: a hit
// there is the wall's far face: the creature is put half its depth off it (if nothing is in the way),
// faces along it, and starts the corner move (0x4b770, then 0x95770).
// @gow1 0008ac40
Vec4* creature_cling(Vec4* out, Creature* c, Vec4 p) {
    be<f32> ground;
    const u32 hit = creature_feet_test(c, &p, at_108(c), &ground);
    if (hit != 0) {
        g_creature_wall_contact = hit;
        if (u32(c->state) & 0x80000) {
            const f32 spd = f32(g_0052b750) * creature_speed(c);
            f32 lean;
            if (!(hit & 1)) {
                if (hit & 6) {
                    if (hit & 0x18) {
                        c->_248.x = 0.0f;
                        lean = 0.0f;
                    } else {
                        c->_248.x = std::fmaf(spd, -1.6f, f32(c->_248.x));
                        lean = 1.0f;
                    }
                } else {
                    c->_248.x = std::fmaf(spd, 1.6f, f32(c->_248.x));
                    lean = -1.0f;
                }
            } else {
                c->_248.x = 0.0f;
                if (!(hit & 6)) lean = -0.5f;
                else lean = (hit & 0x18) ? 0.0f : 0.5f;
            }
            const f32 rate = spd * 1.2f;
            c->_2a4 = engine::ease_speed(lean, c->_2a4, rate, rate, 0.0f);
            c->timer = (spd + spd) + f32(c->timer);
            const f32 s1 = math::sin_cos(c->timer, 0);
            const f32 s2 = math::sin_cos((f32(c->timer) + 2.0f) * 2.7f, 0);
            const f32 top = tget<be<f32>>(c, 0x218);
            const f32 k = (top - f32(c->_248.y)) / top;
            f32 amp;
            if (!(k > 0.0f)) amp = 0.0f * 0.15f;
            else if (k < 1.0f) amp = k * 0.15f;
            else amp = 0.15f;
            c->_2a8 = amp * ((s1 + s2) * std::fabs(s2));
        }
        land_or_fall(c, ground);
        *out = p;
        return out;
    }
    creature_stand(c, 2);
    const u32 last = g_creature_wall_contact;
    const be<f32>* m = c->xf.m;
    f32 dx, dz, dw;
    if (last & 0x12) {
        dx = -f32(m[8]);
        dz = -f32(m[10]);
        dw = -f32(m[11]);
    } else {
        dw = m[11];
        dz = m[10];
        dx = m[8];
    }
    if (last & 6) {
        dx = dx + f32(m[0]);
        dz = dz + f32(m[2]);
        dw = dw + f32(m[3]);
    }
    if (last & 0x18) {
        dx = dx - f32(m[0]);
        dz = dz - f32(m[2]);
        dw = dw - f32(m[3]);
    }
    f32 ux = dx, uz = dz, uy16 = 0.0f;
    const f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, 0.0f)));
    if (len != 0.0f) {
        const f32 inv = 1.0f / len;
        uy16 = (inv * 0.0f) * 16.0f;
        ux = dx * inv;
        uz = dz * inv;
    }
    const f32 h = f32(c->point.y) + 1.6f;
    Vec4& at = c->_108;
    const Vec4 from{f32(at.x) - h * f32(m[4]), f32(at.y) - h * f32(m[5]), f32(at.z) - h * f32(m[6]),
                    f32(at.w) - h * f32(m[7])};
    const Vec4 to{std::fmaf(ux, 16.0f, from.x), f32(from.y) + uy16, std::fmaf(uz, 16.0f, from.z),
                  std::fmaf(dw, 16.0f, from.w)};   // w goes un-normalized
    engine::CollQuery& q = engine::g_coll_query;
    q._10[5] = 0;
    q._00 = 0xff94e00cu;
    q.mask = u32(c->_244) | 0x09030042u;
    q.flags = 2;
    q._10[1] = addr_of(c->instance.get());
    q.report = nullptr;
    q._10[0] = 0;
    q._10[2] = 0;
    q._10[3] = 0;
    q._10[4] = 0;
    if (gowc::engine::level_hit_segment(gowc::ptr<gowc::engine::ObjClass>(u32(g_00563984)), from, to) == 0) {
        *out = p;
        return out;
    }
    if (s32(u32(c->state)) < 0) creature_default_box(c);
    const engine::CollHit& hh = engine::g_coll_hit;
    const f32 depth = c->size.z;
    const f32 nx = hh.normal.x, ny = hh.normal.y, nz = hh.normal.z;
    const f32 y = f32(at.y) - f32(c->size.y);
    const f32 x = std::fmaf(depth * nx, 0.5f, hh.point.x);
    const f32 z = std::fmaf(depth * nz, 0.5f, hh.point.z);
    const f32 w = std::fmaf(depth * f32(hh.normal.w), 0.5f, hh.point.w);
    // the same query again (not set up anew), from p to the spot off the far face
    if (gowc::engine::level_hit_segment(gowc::ptr<gowc::engine::ObjClass>(u32(g_00563984)), p, Vec4{x, y, z, w}) != 0) {
        *out = p;
        return out;
    }
    p = Vec4{x, y, z, w};
    at = Vec4{x, y, z, w};
    Vec4* r = reinterpret_cast<Vec4*>(c->xf.m);
    // flags bit 27: the far face looks along the creature's right row
    const f32 side = std::fmaf(nz, r[0].z, std::fmaf(nx, r[0].x, ny * f32(r[0].y)));
    c->flags = side > 0.0f ? (u32(c->flags) | 0x08000000u) : (u32(c->flags) & ~0x08000000u);
    {
        // the forward row: the face's normal across the ground
        f32 fx = nx, fy = 0.0f, fz = nz;
        const f32 l = std::sqrt(std::fmaf(nz, nz, std::fmaf(nx, nx, 0.0f)));
        if (l != 0.0f) {
            const f32 inv = 1.0f / l;
            fz = nz * inv;
            fx = nx * inv;
            fy = inv * 0.0f;
        }
        r[2] = Vec4{fx, fy, fz, 0.0f};
    }
    {
        // the up row: (forward x (0, 1, 0)) x forward, each normalized, stored y, x, z as the PS3 does
        const f32 fx = r[2].x, fz = r[2].z, fy = r[2].y;
        const f32 ax = std::fmaf(fz, 0.0f, -(fx * 0.0f));
        const f32 ay = fy * 0.0f - fz;
        const f32 az = fx - fy * 0.0f;
        f32 sx = ax, sy = ay, sz = az;
        const f32 l = std::sqrt(std::fmaf(az, az, std::fmaf(ay, ay, ax * ax)));
        if (l != 0.0f) {
            const f32 inv = 1.0f / l;
            sz = az * inv;
            sy = ay * inv;
            sx = ax * inv;
        }
        const f32 ux2 = std::fmaf(sz, fx, -(sy * fz));
        const f32 uy2 = std::fmaf(sx, fz, -(sz * fy));
        const f32 uz2 = std::fmaf(sy, fy, -(sx * fx));
        f32 vx = ux2, vy = uy2, vz = uz2;
        const f32 l2 = std::sqrt(std::fmaf(uz2, uz2, std::fmaf(uy2, uy2, ux2 * ux2)));
        if (l2 != 0.0f) {
            const f32 inv = 1.0f / l2;
            vz = uz2 * inv;
            vy = uy2 * inv;
            vx = ux2 * inv;
        }
        r[1] = Vec4{vy, vx, vz, 0.0f};
    }
    {
        // the right row: up x forward
        const f32 fz = r[2].z, ux1 = r[1].x, fy = r[2].y, fx = r[2].x, uz1 = r[1].z, uy1 = r[1].y;
        const f32 yy = std::fmaf(fx, uz1, -(fz * ux1));
        const f32 xx = std::fmaf(fz, uy1, -(fy * uz1));
        const f32 zz = std::fmaf(fy, ux1, -(fx * uy1));
        f32 ox = xx, oy = yy, oz = zz;
        const f32 l = std::sqrt(std::fmaf(zz, zz, std::fmaf(xx, xx, yy * yy)));
        if (l != 0.0f) {
            const f32 inv = 1.0f / l;
            oz = zz * inv;
            ox = xx * inv;
            oy = yy * inv;
        }
        r[0] = Vec4{ox, oy, oz, 0.0f};
    }
    c->_13c.w = 1.1f;
    fld<be<u32>>(c, 0x14c) = 0;
    c->_13c.z = 0.1f;
    c->state = u32(c->state) | 0x40000000u;
    c->_13c.y = 1.15f;
    c->_13c.x = 0.1f;
    c->state = u32(c->state) | 0x20000000u;
    c->flags = u32(c->flags) | 0x01000000u;
    c->vel.x = 0.0f;
    c->vel.z = 0.0f;
    if (creature_cling_test(c, &p, at_108(c)) & 1) creature_wall_start(c);
    *out = p;
    return out;
}

// One step of the body to `p` against the world (up to three passes: a segment test from the current
// position +0x108 that hits puts p 0.05 off the contact and tries again). The body test 0x482ec (after
// the ground snap 0x46dd0 unless flags bit 31) sets flags bit 2 when it touched (bits 0x32) and, landing
// from a stop on its first touch, starts the 0.1 / 1.11111 settle (+0x13c z / w, state bit 30). The
// move then goes by the state: hanging (bits 7..9) 0x97fc8, clinging (bits 13 / 19 while standing)
// creature_cling, sliding (bit 6) 0x8fbd0, bit 5 0x95980; rising 0x48d90; falling 0x49370, which on
// ground lands the creature (the landing move by its speed when it was in the air, bits 2 / 3 / 6) or
// knocks it down on steep or 0x20-flagged ground (unless the body stands nearly upright, +0x200 > 0.95);
// with no ground and nothing hit it starts to fall (flags bit 1 when it stood; 0x9854c may catch a ledge
// when flags2 bit 18 is set and state bit 26 clear). flags2 bit 1 then checks the ground's flags.
// @gow1 00085e58
Vec4* creature_step(Vec4* out, Creature* c, Vec4 p) {
    const u32 qbase = (u32(c->_244) & 0x4300000u) | 0x2030002u;
    u32 st = c->state;
    s32 woken = 0;
    if (s32(st) < 0) woken = !(st & 0x4c) ? 1 : ((u32(c->flags) & 0x300) == 0);
    const u32 fl = c->flags;
    if ((st & 0x1000000) && (st & 1)) c->state = (st & 0xfffff800u) | 0x40;
    st = c->state;
    u32 mask = ((fl & 0x300) || (st & 0x20)) ? 0 : 0x20000u;
    u8* anim = c->anim_ctl;
    u8* clip = fld<be<u32>>(anim, 0x4c) != 0 ? ptr<u8>(u32(fld<be<u32>>(anim, 0x54))) : nullptr;
    if (s32(st) >= 0 || !clip || clip[0x13] == 2) mask |= 0x08000000u;
    if (clip && (u16(fld<be<u16>>(clip, 0xe)) & 0x60)) mask |= 0x20000000u;
    u32 snapped = 0;
    if (s32(fl) >= 0) snapped = body_push_test(c, &p);
    const u32 qmask = mask | qbase;
    const engine::CollHit& h = engine::g_coll_hit;
    for (int i = 0;; ++i) {
        const u32 touch = creature_body_test(c, &p, mask, woken) | snapped;
        snapped = 0;
        u32 f = c->flags;
        if (touch == 0) {
            c->flags = f & ~4u;
        } else {
            if (!(u32(c->state) & 0x30) && !(f & 4) && !(f & 0x800000u) && f32(c->_13c.z) == 1.0f) {
                fld<be<u32>>(c, 0x14c) = 0;
                c->_13c.z = 0.1f;
                c->_13c.w = 1.11111f;
                c->state = u32(c->state) | 0x40000000u;
                f = c->flags;
            }
            c->flags = (touch & 0x32) ? (f | 4) : (f & ~4u);
        }
        st = c->state;
        bool airborne = false;
        Vec4 r;
        if (st & 0x380) {
            creature_jump_collide(&r, c, p);
            p = r;
        } else if (((st & 0x80000) || (st & 0x2000)) && (st & 1)) {
            creature_cling(&r, c, p);
            p = r;
        } else if (st & 0x40) {
            creature_slide_move(&r, c, p);
            p = r;
        } else if (st & 0x20) {
            creature_wall_drop_step(&r, c, p);
            p = r;
        } else if (!(f32(c->vel.y) <= 0.0f)) {
            be<f32> ground;
            creature_ceiling_test(c, &p, at_108(c), mask, &ground);
        } else {
            const Vec4 v{c->vel.x, c->vel.y, c->vel.z, c->vel.w};
            const f32 y0 = p.y;
            be<f32> ground;
            if (creature_ground_test(c, &p, at_108(c), mask, &ground) == 0) {
                airborne = true;
            } else {
                const u32 s2 = c->state;
                bool land = true;
                if (s2 & 0x4c) {
                    if (f32(p.y) < y0) {
                        p.y = y0;
                        c->vel = v;
                        land = false;
                    } else {
                        c->flags = (u32(c->flags) & ~0x20u) | 0x80u;
                    }
                } else if (s2 & 0x30) {
                    c->_13c.x = 0.15f;
                    c->_13c.y = 1.176f;
                    c->state = u32(c->state) | 0x20000000u;
                }
                if (land) {
                    u32 mf = ground_flags(c) & 0x20;
                    if (mf && f32(c->_1fc.y) > 0.95f) mf = 0;
                    if (f32(ground) > f32(g_00539c34) && mf == 0) {
                        c->vel.z = v.z;
                        c->vel.x = v.x;
                        if (!(u32(c->state) & 0x4c)) {
                            creature_land_plain(c);
                        } else {
                            c->_29c = tget<be<f32>>(c, 0xe8);
                            c->_2a4 = 0.0f;
                            creature_pick_landing(c, v);
                        }
                    } else {
                        creature_knock_down(c);
                    }
                }
            }
        }
        engine::CollQuery& q = engine::g_coll_query;
        q._00 = 0xff94e00cu;
        q.flags = 2;
        q._10[1] = addr_of(c->instance.get());
        q._10[5] = 0;
        q.mask = qmask;
        q.report = body_report_mark;
        q._10[0] = 0;
        q._10[2] = 0;
        q._10[3] = 0;
        q._10[4] = 0;
        if (gowc::engine::level_hit_segment(gowc::ptr<gowc::engine::ObjClass>(u32(g_00563984)), at_108(c), p) != 0) {
            p.y = std::fmaf(h.normal.y, 0.05f, h.point.y);
            p.z = std::fmaf(h.normal.z, 0.05f, h.point.z);
            p.w = std::fmaf(h.normal.w, 0.05f, h.point.w);
            p.x = std::fmaf(h.normal.x, 0.05f, h.point.x);
            if (i == 2) break;
            continue;
        }
        if (airborne) {
            const u32 s3 = c->state;
            if (!(s3 & 0x30) && !(s3 & 0x380)) {
                if (s3 & 1) c->flags = u32(c->flags) | 2;
                if (!(u32(c->flags2) & 0x40000) || (u32(c->state) & 0x4000000) || creature_plunge_check(c, p) == 0)
                    creature_stand(c, ((u32(c->flags) ^ 0x10) >> 4) & 1);
            }
        }
        break;
    }
    if (u32(c->flags2) & 2) creature_update_ground(c);
    *out = p;
    return out;
}

namespace {
// The transform after its forward row became fwd: the up row (0, 1, 0, 0), the forward row normalized
// (w kept), the right row up x forward normalized (w 0).
void upright_frame(Creature* c, Vec4 fwd) {
    Vec4* r = reinterpret_cast<Vec4*>(c->xf.m);
    r[2] = fwd;
    r[1] = Vec4{0.0f, 1.0f, 0.0f, 0.0f};
    {
        const f32 fx = r[2].x, fy = r[2].y, fz = r[2].z, fw = r[2].w;
        f32 ox = fx, oy = fy, oz = fz;
        const f32 len = std::sqrt(std::fmaf(fz, fz, std::fmaf(fx, fx, fy * fy)));
        if (len != 0.0f) {
            const f32 inv = 1.0f / len;
            oz = fz * inv;
            ox = inv * fx;
            oy = fy * inv;
        }
        r[2] = Vec4{ox, oy, oz, fw};
    }
    const f32 fz = r[2].z, ux = r[1].x, fy = r[2].y, fx = r[2].x, uz = r[1].z, uy = r[1].y;
    const f32 yy = std::fmaf(uz, fx, -(ux * fz));
    const f32 xx = std::fmaf(uy, fz, -(uz * fy));
    const f32 zz = std::fmaf(ux, fy, -(uy * fx));
    f32 ox = xx, oy = yy, oz = zz;
    const f32 len = std::sqrt(std::fmaf(zz, zz, std::fmaf(xx, xx, yy * yy)));
    if (len != 0.0f) {
        const f32 inv = 1.0f / len;
        oz = zz * inv;
        ox = xx * inv;
        oy = yy * inv;
    }
    r[0] = Vec4{ox, oy, oz, 0.0f};
}
}  // namespace

// The steered move (the creature update's main mover). The sideways / forward lean +0x248 x / y restart at
// 0 (x only while standing, held or bits 4 / 5). With steer set and state bit 1 clear the creature is
// driven by dir (x / z, w the reach): wall walkers (state bit 6) without flags2 bit 3 stand up first,
// with it they move along the wall (0xd8934 when the template's +0x1b2 is 1, then 0x8fe5c) instead. The
// ground speed +0x250 eases (0x4724c, limit template +0xf0 * 16) to the reach * template +0xec * 16 (times
// +0x230 with flags bit 2), at +0xf4 / +0xf8 * 16 on the ground, +0xd8 * 16 in the air (where only the
// stick's push along the forward row counts, and nothing with flags bits 8 / 9); clinging it is the reach *
// +0x218 * 16, at most +0x218 * 16 (the eased value is dropped). The forward row turns towards -dir by
// the template's +0xfc (ground; at once with flags bit 29), +0xe4 (air; not with flags bit 24) or +0x228
// (clinging) per 1/60 s; the up row stays (0, 1, 0). Standing, flags2 bit 22 eases +0x2a4 to twice the
// angle turned (-1 .. 1). The velocity is then the frame's rows times the lean (along the ground's up with
// a ground under it) plus +0xe8; a ledge (flags2 bit 20, creature_check_ledge) takes over instead. Without
// steering: in the air bit 2 stands the creature when it falls faster than the template's +0xd4 * 16;
// otherwise the lean is cleared and the velocity damped by 0x606e4 (template +0x88; held or bits 4 / 5: the
// velocity is zeroed and dir becomes the backward row). Then gravity (scaled by the animation rate +0x2c,
// at most template +0xdc * 16 down) unless the creature stands still (see creature_walk; *still is left
// as it was while not standing), and the point off steps through 0x95ec8 (flags2 bit 0, state bit 26
// clear), creature_step and 0x98674 (flags2 bit 4); a still creature lands instead.
// @gow1 000868c4
Vec4* creature_steer(Vec4* out, Creature* c, Vec4 dir, Vec4 face, Vec4 off, u32 steer, be<u32>* still) {
    const f32 spd = f32(g_0052b750) * creature_speed(c);
    u32 st = c->state;
    if (((st & 1) && !(st & 0x80000)) || (st & 2) || (st & 0x30)) c->_248.x = 0.0f;
    c->_248.y = 0.0f;
    st = c->state;
    bool driven = steer && !(st & 2);
    if (driven && (st & 0x40)) {
        if (u32(c->flags2) & 8) {
            if (tget<be<u16>>(c, 0x1b2) == 1) {
                Vec4 t;
                foe::walker_step_wall(&t, c->_30c.get(), reinterpret_cast<u8*>(c), dir, face, Vec4{c->_248.x, c->_248.y, c->_248.z, c->_248.w});
                c->_248 = t;
            }
            creature_begin_slide(c);
            driven = false;
        } else {
            creature_stand(c, 2);
        }
    } else if (!driven) {
        if (st & 0x4c) {
            if ((st & 4) && f32(c->vel.y) < tget<be<f32>>(c, 0xd4) * 16.0f) creature_stand(c, 3);
        } else {
            c->_248 = Vec4{0.0f, 0.0f, 0.0f, 0.0f};
            st = c->state;
            if (st & 0x30) {
                c->vel = Vec4{0.0f, 0.0f, 0.0f, 0.0f};
                const be<f32>* m = c->xf.m;
                dir = Vec4{-f32(m[8]), -f32(m[9]), -f32(m[10]), 0.0f};
            } else if (!((st & 2) && steer)) {
                Vec4 t;
                foe::vel_drag(tget<be<f32>>(c, 0x88), spd, &t, Vec4{c->vel.x, c->vel.y, c->vel.z, c->vel.w});
                c->vel = t;
            }
        }
    }
    if (driven) {
        const u32 fl = c->flags;
        Vec4* r = reinterpret_cast<Vec4*>(c->xf.m);
        Vec4 to{-f32(dir.x), -f32(dir.y), -f32(dir.z), 0.0f};
        const f32 boost = (fl & 4) ? f32(tget<be<f32>>(c, 0x230)) : 1.0f;
        f32 rate;
        st = c->state;
        if (st & 0x80000) {
            f32 reach = dir.w;
            if (reach > 1.0f) reach = 1.0f;
            rate = tget<be<f32>>(c, 0x228);
            const f32 target = ((reach * boost) * tget<be<f32>>(c, 0x218)) * 16.0f;
            c->_248.z = engine::ease_speed(target, c->_248.z, spd * (tget<be<f32>>(c, 0x220) * 16.0f),
                                    spd * (tget<be<f32>>(c, 0x224) * 16.0f), tget<be<f32>>(c, 0x21c) * 16.0f);
            const f32 top = tget<be<f32>>(c, 0x218) * 16.0f;
            c->_248.z = target > top ? top : target;   // the eased value is thrown away
        } else {
            f32 k, up, down;
            if (st & 0x4c) {
                if (fl & 0x300) {
                    k = 1.0f;
                    to = r[2];
                } else {
                    const f32 w = dir.w;
                    k = boost * std::fmaf(f32(to.z) * w, r[2].z,
                                          std::fmaf(f32(to.x) * w, r[2].x, (f32(to.y) * w) * f32(r[2].y)));
                }
                rate = (fl & 0x01000000) ? 0.0f : f32(tget<be<f32>>(c, 0xe4));
                up = down = spd * (tget<be<f32>>(c, 0xd8) * 16.0f);
            } else {
                rate = (fl & 0x20000000) ? 1.0f : f32(tget<be<f32>>(c, 0xfc));
                f32 reach = dir.w;
                if (reach > 1.0f) reach = 1.0f;
                k = reach * boost;
                up = spd * (tget<be<f32>>(c, 0xf4) * 16.0f);
                down = spd * (tget<be<f32>>(c, 0xf8) * 16.0f);
            }
            c->_248.z = engine::ease_speed(k * (tget<be<f32>>(c, 0xec) * 16.0f), c->_248.z, up, down,
                                    tget<be<f32>>(c, 0xf0) * 16.0f);
        }
        const f32 frames = spd / (1.0f / 60.0f);
        f32 turned;
        Vec4 t;
        engine::turn_flat(rate * frames, &t, r[2], to, &turned);
        upright_frame(c, t);
        st = c->state;
        if ((st & 1) && !(st & 0x80000)) {
            if (!(u32(c->flags2) & 0x400000)) {
                c->_2a4 = 0.0f;
            } else {
                f32 k2 = turned + turned;
                if (!(k2 > -1.0f)) k2 = -1.0f;
                else if (!(k2 < 1.0f)) k2 = 1.0f;
                const f32 cur = c->_2a4;
                c->_2a4 = std::fmaf(k2 - cur, frames * tget<be<f32>>(c, 0xfc), cur);
            }
        }
        st = c->state;
        if (!(st & 0x4c) && !(st & 0x40) && f32(c->_248.z) < 0.0f) c->_248.z = 0.0f;
        st = c->state;
        if (!(st & 0x40) && !(st & 0x4000000) && (u32(c->flags2) & 0x100000) && creature_check_ledge(c) != 0) {
            engine::actor_point(out, c, off, spd);
            return out;
        }
        const f32 k = (u32(c->_220) != 0 && (u32(c->state) & 1)) ? f32(c->_1fc.y) : 1.0f;
        const f32 a = c->_248.x, b = c->_248.y, s = c->_248.z;
        const be<f32>* m = c->xf.m;
        const f32 vy0 = c->vel.y;
        const f32 y = std::fmaf(k, (-f32(m[9])) * s, vy0 + std::fmaf(k, a * f32(m[1]), b * f32(m[5])));
        const f32 z = std::fmaf(k, (-f32(m[10])) * s, std::fmaf(k, a * f32(m[2]), b * f32(m[6])) + 0.0f);
        const f32 x = std::fmaf(k, (-f32(m[8])) * s, std::fmaf(k, a * f32(m[0]), b * f32(m[4])) + 0.0f);
        const f32 w = std::fmaf(k, (-f32(m[11])) * s, std::fmaf(k, a * f32(m[3]), b * f32(m[7])) + 0.0f);
        c->vel = Vec4{x + f32(c->_0e8.x), y + f32(c->_0e8.y), z + f32(c->_0e8.z), w + f32(c->_0e8.w)};
        c->_0e8.y = 0.0f;
        if (f32(c->vel.y) > 0.0f && !(u32(c->state) & 0x4c)) creature_stand(c, 2);
    }
    st = c->state;
    const f32 ts = fld<be<f32>>(c->anim_ctl.get(), 0x2c);
    if (!(st & 0x40) && !(st & 0x30)) {
        if (st & 1) {
            u32 s = 0;
            if (s32(st) >= 0 && u32(c->_238) == 0 && f32(c->vel.x) == 0.0f && f32(c->vel.z) == 0.0f &&
                f32(off.x) == 0.0f && f32(off.y) == 0.0f)
                s = f32(off.z) == 0.0f ? 1 : 0;
            *still = s;
        }
        if (*still) {
            c->vel.y = 0.0f;
        } else {
            const f32 y = std::fmaf(spd * (ts * f32(g_00539bf8)), -16.0f, f32(c->vel.y));
            c->vel.y = y;
            const f32 fastest = tget<be<f32>>(c, 0xdc) * -16.0f;
            if (y < fastest) c->vel.y = fastest;
        }
    }
    Vec4 p;
    engine::actor_point(&p, c, off, spd * ts);
    if (*still) {
        creature_land_plain(c);
        *out = p;
        return out;
    }
    c->_238 = 0;
    c->_23c = -1;
    Vec4 t;
    if (!(u32(c->state) & 0x4000000) && (u32(c->flags2) & 1)) {
        creature_wall_catch(&t, c, p, dir);
        p = t;
    }
    creature_step(&t, c, p);
    p = t;
    if (u32(c->flags2) & 0x10) {
        creature_jump_ground_step(&t, c, p);
        p = t;
    }
    *out = p;
    return out;
}

// Walks the creature by `dir` (x / z; w the stick's reach, at most 1). The ground speed +0x250 eases
// (0x4724c, at the template's +0x16c / +0x170 * 16 per step) to |reach| * template +0x178 * 16 (times
// +0x230 while flags bit 2 is set); the velocity points along dir, or, over 16 across, along its own
// direction turned towards dir by the template's +0xfc per 1/60 s (at once with flags bit 29); +0xe8 is
// added (its y used up). Gravity pulls vel.y down unless the creature stands still (state bit 31 clear,
// +0x238 0, no velocity across and no `off`): then *still = 1, the result is +0x108 and the creature
// lands. Otherwise the point `off` from actor_point is stepped through creature_step (and 0x98674 with
// flags2 bit 4). The forward row turns towards -`face` the same way, the up row becomes (0, 1, 0) and the
// right row their cross product.
// @gow1 00087674
Vec4* creature_walk(Vec4* out, Creature* c, Vec4 dir, Vec4 face, Vec4 off, be<u32>* still) {
    const f32 spd = f32(g_0052b750) * creature_speed(c);
    f32 turn = 1.0f;
    if (!(u32(c->flags) & 0x20000000u)) turn = (spd / (1.0f / 60.0f)) * tget<be<f32>>(c, 0xfc);
    c->_248.x = 0.0f;
    c->_248.y = 0.0f;
    const f32 boost = (u32(c->flags) & 4) ? f32(tget<be<f32>>(c, 0x230)) : 1.0f;
    f32 reach = dir.w;
    if (reach > 1.0f) reach = 1.0f;
    const f32 target = boost * ((std::fabs(reach) * tget<be<f32>>(c, 0x178)) * 16.0f);
    c->_248.z = engine::ease_speed(target, c->_248.z, spd * (tget<be<f32>>(c, 0x16c) * 16.0f),
                            spd * (tget<be<f32>>(c, 0x170) * 16.0f), 0.0f);
    Vec4& v = c->vel;
    const f32 vx = v.x, vz = v.z;
    f32 nx, nz;
    if (std::sqrt(std::fmaf(vz, vz, std::fmaf(vx, vx, 0.0f))) > 16.0f) {
        Vec4 t;
        engine::turn_flat(turn, &t, Vec4{vx, 0.0f, vz, 0.0f}, dir, nullptr);
        const f32 tx = t.x, ty = t.y, tz = t.z;
        nx = tx;
        nz = tz;
        const f32 len = std::sqrt(std::fmaf(tz, tz, std::fmaf(tx, tx, ty * ty)));
        if (len != 0.0f) {
            const f32 inv = 1.0f / len;
            nz = inv * tz;
            nx = inv * tx;
        }
    } else {
        const f32 dx = dir.x, dz = dir.z;
        nx = dx;
        nz = dz;
        const f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, 0.0f)));
        if (len != 0.0f) {
            const f32 inv = 1.0f / len;
            nz = dz * inv;
            nx = dx * inv;
        }
    }
    const f32 g = c->_248.z;
    const f32 x = g * nx, z = g * nz;
    const f32 vy = v.y;
    v.y = f32(c->_0e8.y) + vy;
    v.w = f32(c->_0e8.w) + 0.0f;
    v.z = f32(c->_0e8.z) + z;
    v.x = x + f32(c->_0e8.x);
    c->_0e8.y = 0.0f;
    const bool moving = s32(u32(c->state)) < 0 || u32(c->_238) != 0 || f32(v.x) != 0.0f || f32(v.z) != 0.0f ||
                        f32(off.x) != 0.0f || f32(off.y) != 0.0f || f32(off.z) != 0.0f;
    if (moving) {
        *still = 0;
        const f32 y = std::fmaf(spd * f32(g_00539bf8), -16.0f, f32(v.y));
        v.y = y;
        if (y > 0.0f) creature_stand(c, 2);
        Vec4 t;
        engine::actor_point(&t, c, off, spd);
        *out = t;
    } else {
        *still = 1;
        *out = at_108(c);
        v.y = 0.0f;
    }
    {
        Vec4 t;
        engine::turn_flat(turn, &t, Vec4{c->xf.m[8], c->xf.m[9], c->xf.m[10], c->xf.m[11]},
                    Vec4{-f32(face.x), -f32(face.y), -f32(face.z), -f32(face.w)}, nullptr);
        upright_frame(c, t);
    }
    if (*still) {
        creature_land_plain(c);
        return out;
    }
    c->_238 = 0;
    c->_23c = -1;
    Vec4 t;
    creature_step(&t, c, *out);
    *out = t;
    if (u32(c->flags2) & 0x10) {
        creature_jump_ground_step(&t, c, *out);
        *out = t;
    }
    return out;
}

namespace {
// the word at base + off as a pointer
u8* at_ptr(const void* b, u32 off) {
    return ptr<u8>(u32(*reinterpret_cast<const be<u32>*>(static_cast<const u8*>(b) + off)));
}
// an animation controller's clip state is brought up to the game frame once (0xcfbb4)
void anim_refresh(u8* a) {
    if (fld<be<u32>>(a, 0x4c) != 0 && u32(fld<be<u32>>(a, 0x98)) != u32(render::g_video.frame)) {
        fld<be<u32>>(a, 0x98) = u32(render::g_video.frame);
        gowc::foe::combat_events_update(reinterpret_cast<gowc::foe::CombatCtl*>(a));
    }
}
// the MFX template entry of a collision material (+0x3c / +0x40: its push along x / z, per 1/16 s)
const u8* material_push(u32 mat) {
    return reinterpret_cast<const u8*>(vfs::template_instance(
        g_0053b180.get(), s32(u32(*ptr<be<u32>>(mat + u32(g_00539c60)))), true));
}
// a tie's clip (stance +0xc4) has played through: its time +0xc over its length (+0x3c's +0x1c, 0 without)
bool tie_clip_done(u8* stance) {
    u8* o = at_ptr(stance, 0xc4);
    const f32 t = fld<be<f32>>(o, 0xc);
    f32 len = 0.0f;
    if (u8* l = at_ptr(o, 0x3c)) len = fld<be<f32>>(l, 0x1c);
    return t / len >= 1.0f;
}
void drift_if_pushed(Creature* c) {
    if (f32(c->_0e8.x) != 0.0f || f32(c->_0e8.y) != 0.0f || f32(c->_0e8.z) != 0.0f || f32(c->_0e8.w) != 0.0f)
        creature_drift(c);
}
}  // namespace

// The creature's update (slot 2). State bit 31 refits the collision box first; every combat file gets
// 0x60a8c, then 0x60248. arg 2 is a plain creature_move; arg 4 (frozen) drops the hang (state bit 10),
// unties, stands a creature off the ground and only updates health and the frame (the stance's move codes
// +0xd6 / +0xda become -1). Otherwise:
// - state bit 26 (the creature is out) clears the brain's latches (+0x2f8) and points its move and face
//   inputs (+0x2c8, +0x2e8) backwards;
// - root motion R: with a clip playing, the stance's matrix (+0x48) times the transform becomes the frame
//   (rows 0..2) and R the move of its origin, plus the controller's own offset (+0x0, or with the clip
//   flags 0x24 the offset of the clip's handle object +0x84, slot 12, +0x10; R stays the controller's and
//   nothing turns when that object's clip has 0x24). Clips without the root flags (+0xe & 0x60) only turn;
// - the ground push P: standing (bits 0 / 1) on a material (+0x220) its MFX push x / z, on a wall (bits 4
//   / 5, +0x224) along the frame's right and up rows, each per 1/16 s times the frame's speed;
// - the controller's offsets are cleared, health and the hit reaction update. A dying creature (state bit
//   31) with flags2 bit 3 runs 0x8ffa0 instead of moving. Otherwise flags bit 23 is cleared and:
//   - a stance whose anim (+0xac) has flag 0x10 follows the stance matrix exactly (velocity 0; tied: the
//     tie's clip ending at 0x5d / 0x5e lands or 0x97a78; else the lean +0x250 takes the move input's reach
//     and the creature lands), sets flags bit 23 and settles by 0xbc474 (+0x2b0..+0x2bc);
//   - a clip without move bits (+0x12 & 0x1c; without a clip the default's +0x34) is pure root motion:
//     velocity 0 (unless the clip's +0x13 is 2), the point moves by P + R, creature_move_to (snap with clip
//     bit 1 unless flags bit 31; state set unless hanging / bit 5 / bit 10) and the controller keeps the
//     correction; settled as above;
//   - otherwise the brain's inputs drive it (clip bit 3: no root motion; 0x3999c and the turn timer +0x294
//     make the move input the backward row): the latches +0x288 (flags bit 5 clears when it runs out), +0x290
//     and +0x29c count down, 0x4ddb4 turns the move input into d, flags2 bits 8..11 go to 0x93640, flags2
//     bit 16 to 0x90bc0, and the mover by state: 0x93e44 (bit 10), 0x90ec0 (bit 14), 0x90764 (bit 15),
//     creature_walk (clip moves 8, standing), 0x98ed8 (hanging), 0x972ec (walls with clip moves), else
//     creature_steer. The point then goes to 0x98cc8 (hanging, flags bit 20), 0x93ae4 (bit 10) or 0x62734
//     (a still creature keeps its position); feet are planted, the frame finished and the speed scale
//     settles by 0xbc474 (or 0x95b7c on walls).
//   A non-zero settle result restarts the turn timer +0x294.
// Then: without 0x3999c the damage over time +0x170 goes to slot 8; the hit flag 0x53a070 (or a long fall,
// state bit 3 for 8 s) plays the hit reaction (strength +0x168 * 100) and sets state bit 27. A living
// creature (+0x164 > 0, or flags bit 30) clears state bits 26 / 27; a dead one posts 0x3f0 (hanging: state
// bit 26 too), or off the ground stops, stands, lets go and sets state bit 26. The brain's slot 3 runs, and
// the shadow follows when the instance's class 39 object asks (+4 bit 2).
// @gow1 000886b4
u32 creature_update(Creature* c, u32 arg) {
    if (s32(u32(c->state)) < 0) creature_update_box(c);
    {
        const u8* cf = reinterpret_cast<const u8*>(&game::g_combat_files);
        for (u8 i = 0; i < cf[0]; ++i) game::actor_grid_mark(c, ptr<game::WatchedXform>(u32(*reinterpret_cast<const be<u32>*>(cf + 4 + 4 * i))));
    }
    game::actor_minigame_tick(c);
    if (arg == 2) return creature_move(c);
    if (arg == 4) {
        if (u32(c->state) & 0x400) creature_rope_let_go(c, 0);
        engine::actor_untie(c);
        if (!(u32(c->state) & 1)) creature_stand(c, 2);
        creature_update_health(c);
        creature_finish_frame(c);
        fld<be<u16>>(c->stance.get(), 0xda) = 0xffff;
        fld<be<u16>>(c->stance.get(), 0xd6) = 0xffff;
        return 0;
    }
    be<f32>* m = c->xf.m;
    Vec4& in_move = fld<Vec4>(c, 0x2c8);
    Vec4& in_face = fld<Vec4>(c, 0x2d8);
    Vec4& in_aim = fld<Vec4>(c, 0x2e8);
    if (u32(c->state) & 0x4000000) {
        c->_2f8 = u32(c->_2f8) & 0xffffe008u;
        in_move = Vec4{-f32(m[8]), -f32(m[9]), -f32(m[10]), 0.0f};
        in_aim = Vec4{-f32(m[8]), -f32(m[9]), -f32(m[10]), 0.0f};
    }

    // root motion
    f32 rx = 0.0f, ry = 0.0f, rz = 0.0f, rw = 0.0f;
    u8* an = c->anim_ctl;
    if (fld<be<u32>>(an, 0x4c) != 0) {
        c->_294 = 0.0f;
        const Mat4 sm = fld<Mat4>(c->stance.get(), 0x48);
        bool turn = true;
        if (u32(fld<be<u16>>(at_ptr(an, 0x54), 0xe)) & 0x60) {
            const u32 h = fld<be<u32>>(an, 0x84);
            u8* o = nullptr;
            if (!(h & 0xe0000000u)) {
                const u8* e = ptr<u8>(addr_of(g_0053a6b4.get()) + (h & 0x1ff) * 12 + 8);
                if (u32(*reinterpret_cast<const be<u32>*>(e)) == h) o = at_ptr(e, 8);
            }
            anim_refresh(an);
            if (!(u32(fld<be<u32>>(an, 0x1ac)) & 0x24)) {
                u8* a = c->anim_ctl;
                rx = fld<be<f32>>(a, 0);
                ry = fld<be<f32>>(a, 4);
                rz = fld<be<f32>>(a, 8);
                rw = fld<be<f32>>(a, 0xc);
                if (o) {
                    if (u8* o2 = vcall<u8*>(o, 12)) {
                        anim_refresh(o2);
                        if (u32(fld<be<u32>>(o2, 0x1ac)) & 0x24) turn = false;
                    }
                }
            } else if (!(u32(fld<be<u32>>(an, 0x1ac)) & 0x20) && o) {
                u8* o2 = vcall<u8*>(o, 12);
                rx = fld<be<f32>>(o2, 0x10);
                ry = fld<be<f32>>(o2, 0x14);
                rz = fld<be<f32>>(o2, 0x18);
                rw = fld<be<f32>>(o2, 0x1c);
            }
        }
        if (turn) {
            Mat4 pr;
            render::mat4_mul(&pr, &sm, &c->xf);
            rx = rx + (f32(pr.m[12]) - f32(m[12]));
            ry = ry + (f32(pr.m[13]) - f32(m[13]));
            rz = rz + (f32(pr.m[14]) - f32(m[14]));
            rw = rw + (f32(pr.m[15]) - f32(m[15]));
            for (int i = 0; i < 12; ++i) m[i] = f32(pr.m[i]);
        }
    }

    // the ground's push
    const f32 spd = f32(g_0052b750) * creature_speed(c);
    f32 px = 0.0f, py = 0.0f, pz = 0.0f, pw = 0.0f;
    {
        const u32 st = c->state;
        if ((st & 1) || (st & 2)) {
            if (u32(c->_220) != 0) {
                const u8* t = material_push(c->_220);
                px = spd * (f32(*reinterpret_cast<const be<f32>*>(t + 0x3c)) * 16.0f);
                pz = spd * (f32(*reinterpret_cast<const be<f32>*>(t + 0x40)) * 16.0f);
            }
        } else if ((st & 0x30) && u32(c->_224) != 0) {
            const u8* t = material_push(c->_224);
            const f32 a = *reinterpret_cast<const be<f32>*>(t + 0x3c);
            const f32 b = *reinterpret_cast<const be<f32>*>(t + 0x40);
            px = std::fmaf(spd, (a * f32(m[0])) * 16.0f, spd * ((b * f32(m[4])) * 16.0f));
            py = std::fmaf(spd, (a * f32(m[1])) * 16.0f, spd * ((b * f32(m[5])) * 16.0f));
            pz = std::fmaf(spd, (a * f32(m[2])) * 16.0f, spd * ((b * f32(m[6])) * 16.0f));
            pw = std::fmaf(spd, (a * f32(m[3])) * 16.0f, spd * ((b * f32(m[7])) * 16.0f));
        }
    }
    std::memset(c->anim_ctl.get(), 0, 0x20);
    creature_update_health(c);
    creature_react_to_hit(c);

    if (s32(u32(c->state)) < 0 && (u32(c->flags2) & 8)) {
        creature_dying_frame(c);
    } else {
        c->flags = u32(c->flags) & ~0x800000u;
        u32 exact = 0;
        if (u8* sa = at_ptr(c->stance.get(), 0xac)) exact = u32(fld<be<u32>>(sa, 0x18)) & 0x10;
        an = c->anim_ctl;
        const u32 mv = fld<be<u32>>(an, 0x4c) != 0 ? u32(at_ptr(an, 0x54)[0x12])
                                                    : u32(fld<be<u16>>(at_ptr(an, 0x3c), 0x34));
        f32 res;
        if (exact || !(mv & 0x1c)) {
            if (exact) {
                // the stance matrix exactly
                c->vel = Vec4{0.0f, 0.0f, 0.0f, 0.0f};
                if (!(u32(c->state) & 0x4000)) {
                    c->_248.z = f32(in_move.w);
                    creature_land_plain(c);
                } else {
                    u32 tie = c->_180;
                    if ((tie & 4) && u32(fld<be<u16>>(c->stance.get(), 0xd6)) == 0x5d && tie_clip_done(c->stance)) {
                        engine::actor_untie(c);
                        creature_land_plain(c);
                        tie = c->_180;
                    }
                    if ((tie & 8) && u32(fld<be<u16>>(c->stance.get(), 0xd6)) == 0x5e && tie_clip_done(c->stance)) {
                        engine::actor_untie(c);
                        creature_fall_move(c);
                    }
                }
                Vec4 tmp;
                creature_ride(&tmp, c, Vec4{0.0f, 0.0f, 0.0f, 0.0f});
                const Mat4 sm = fld<Mat4>(c->stance.get(), 0x48);
                Mat4 pr;
                render::mat4_mul(&pr, &sm, &c->xf);
                Vec4 q;
                engine::actor_point(&q, c,
                                    Vec4{px + (f32(pr.m[12]) - f32(m[12])), py + (f32(pr.m[13]) - f32(m[13])),
                                         pz + (f32(pr.m[14]) - f32(m[14])), pw + (f32(pr.m[15]) - f32(m[15]))},
                                    spd);
                Vec4 r;
                creature_move_to(&r, c, q, ~u32(c->flags) >> 31, 0, 0);
                for (int i = 0; i < 12; ++i) m[i] = f32(pr.m[i]);
                m[12] = f32(r.x);
                m[13] = f32(r.y);
                m[14] = f32(r.z);
                m[15] = f32(r.w);
                c->_294 = 0.0f;
                foe::actor_place_smooth(0.0f, c, r, c->xf);
                c->flags = u32(c->flags) | 0x800000u;
            } else {
                // pure root motion
                if (u32(c->state) & 0x4000) engine::actor_untie(c);
                an = c->anim_ctl;
                if (fld<be<u32>>(an, 0x4c) == 0 || at_ptr(an, 0x54)[0x13] != 2) {
                    c->vel = Vec4{0.0f, 0.0f, 0.0f, 0.0f};
                    if (u32(c->state) & 0x380) c->_248 = Vec4{0.0f, 0.0f, 0.0f, 0.0f};
                }
                Vec4 tmp;
                creature_ride(&tmp, c, Vec4{0.0f, 0.0f, 0.0f, 0.0f});
                Vec4 q;
                engine::actor_point(&q, c, Vec4{px + rx, py + ry, pz + rz, pw + rw}, spd);
                const u32 snap = (mv & 2) ? ~u32(c->flags) >> 31 : 0;
                const u32 st = c->state;
                const u32 set = ((st & 0x380) || (st & 0x20)) ? 0 : ((st ^ 0x400) >> 10) & 1;
                Vec4 r;
                creature_move_to(&r, c, q, snap, set, 1);
                u8* a = c->anim_ctl;
                fld<be<f32>>(a, 0x10) = f32(r.x) - f32(q.x);
                fld<be<f32>>(a, 0x14) = f32(r.y) - f32(q.y);
                fld<be<f32>>(a, 0x18) = f32(r.z) - f32(q.z);
                fld<be<f32>>(a, 0x1c) = f32(r.w) - f32(q.w);
                foe::actor_place_smooth(0.0f, c, r, c->xf);
            }
            foe::phys_actor_follow_joint(c);
            creature_finish_frame(c);
            drift_if_pushed(c);
            res = foe::stance_frame(c->_15c, c->_2b0, c->_2b4, 0.0f, c->_2b8, c->_2bc, 0.0f, c->_154,
                              (f32(g_0052b750) * creature_speed(c)) / f32(g_0052b750), c->stance, c);
        } else {
            // driven by the brain's inputs
            if (mv & 8) rx = ry = rz = rw = 0.0f;
            f32 ax = in_move.x, ay = in_move.y, az = in_move.z, aw = in_move.w;
            Vec4 face = in_face;
            const Vec4 aim = in_aim;
            if (::gowc::game::game_var0() != 0) {
                ax = -f32(m[8]);
                ay = -f32(m[9]);
                az = -f32(m[10]);
                aw = 0.0f;
                face.w = 0.0f;
            }
            if (f32(c->_294) > 0.0f) {
                u8* stc = c->stance;
                u8* sa = at_ptr(stc, 0xac);
                if (s32(u32(c->state)) < 0 && sa && (u32(fld<be<u32>>(sa, 0x18)) & 0x20) &&
                    (aw != 0.0f || (u32(c->_2f8) & 1) || (u32(c->state) & 0x300000))) {
                    fld<be<u32>>(stc, 0xb8) = 0;
                    c->_294 = 0.0f;
                } else {
                    f32 t = f32(c->_294) - spd;
                    if (t < 0.0f) t = 0.0f;
                    ax = -f32(m[8]);
                    ay = -f32(m[9]);
                    az = -f32(m[10]);
                    aw = 0.0f;
                    face.w = 0.0f;
                    c->_294 = t;
                    c->_2f8 = u32(c->_2f8) & 0xffffe008u;
                }
            }
            if (u32(c->flags) & 0x20) {
                const f32 t = f32(c->_288) - spd;
                if (t < 0.0f) {
                    c->_288 = 0.0f;
                    c->flags = u32(c->flags) & ~0x20u;
                } else {
                    c->_288 = t;
                    if (t == 0.0f) c->flags = u32(c->flags) & ~0x20u;
                }
            }
            if (f32(c->_290) > 0.0f) {
                f32 t = f32(c->_290) - spd;
                if (!(t >= 0.0f)) t = 0.0f;
                c->_290 = t;
            }
            if (f32(c->_29c) > 0.0f) {
                f32 t = f32(c->_29c) - spd;
                if (!(t >= 0.0f)) t = 0.0f;
                c->_29c = t;
            }
            Vec4 d;
            creature_ride(&d, c, Vec4{ax, ay, az, aw});
            u32 st = c->state;
            if (!(st & 0x400) && !(st & 0x8000) && !(st & 0x4000000)) {
                const u32 bits = (u32(c->flags2) >> 4) & 0xf0;
                if (bits) creature_rope_catch(c, bits);
            }
            if ((u32(c->flags2) & 0x10000) && !(u32(c->state) & 0x4000) && !(u32(c->state) & 0x4000000))
                creature_try_grab(c, d);
            be<u32> still = 0;
            Vec4 p{0.0f, 0.0f, 0.0f, 0.0f};
            st = c->state;
            if (st & 0x400) {
                creature_rope_climb(&p, c, d, face);
            } else if (st & 0x4000) {
                creature_hold_move(&p, c, d, Vec4{px, py, pz, pw});
            } else {
                c->flags = u32(c->flags) & ~0x20000u;
                st = c->state;
                if (st & 0x8000) {
                    creature_tied_step(&p, c, d);
                    st = c->state;
                }
                if (!(st & 0x8000)) {
                    const u32 ext = (u32(c->flags) & 1) ? (mv >> 4) & 1 : 0;
                    const u32 steer = mv & 0x18;
                    const Vec4 off{px + rx, py + ry, pz + rz, pw + rw};
                    an = c->anim_ctl;
                    if ((steer == 8 || ext) && (st & 1) &&
                        !(fld<be<u32>>(an, 0x4c) != 0 && at_ptr(an, 0x54)[0x13] == 2) && !(st & 0x80000))
                        creature_walk(&p, c, d, aim, off, &still);
                    else if (st & 0x380)
                        creature_jump_move(&p, c, d, Vec4{rx, ry, rz, rw});
                    else if ((st & 0x30) && steer)
                        creature_wall_move(&p, c, d, face, off);
                    else
                        creature_steer(&p, c, d, aim, off, steer, &still);
                }
            }
            st = c->state;
            if (((st & 0x380) || (u32(c->flags) & 0x100000)) && !(st & 0x4000)) {
                creature_jump_face(c, p);
            } else if (st & 0x400) {
                creature_rope_set_xform(c, p);
            } else if (u32(still)) {
                const f32 x = m[12], y = m[13], z = m[14], w = m[15];
                foe::actor_place_smooth(0.0f, c, p, c->xf);
                m[12] = x;
                m[13] = y;
                m[14] = z;
                m[15] = w;
            } else {
                foe::actor_place_smooth(0.0f, c, p, c->xf);
            }
            if ((u32(c->state) & 0x4000) && (u32(c->_180) & 1))
                c->_0f8 = Vec4{f32(p.x) - f32(g_tied_point.x), f32(p.y) - f32(g_tied_point.y),
                               f32(p.z) - f32(g_tied_point.z), f32(p.w) - f32(g_tied_point.w)};
            foe::phys_actor_follow_joint(c);
            st = c->state;
            if (u32(fld<be<u32>>(c, 0x320)) != 0xffffffffu && ((st & 1) || (st & 2)) &&
                !((st & 0x4000) && (u32(c->_180) & 4)))
                creature_plant_feet(c, Vec4{f32(p.x), f32(m[13]), f32(p.z), f32(p.w)});
            creature_finish_frame(c);
            drift_if_pushed(c);
            f32 a1 = c->_15c, a2 = c->_2a4, a4 = 0.0f, a7 = 0.0f;
            st = c->state;
            if (f32(c->_294) != 0.0f) {
                res = foe::stance_frame(a1, a2, 0.0f, a4, 0.0f, 0.0f, a7, c->_154, spd / f32(g_0052b750), c->stance, c);
            } else if ((st & 0x20) || (st & 0x10)) {
                res = creature_wall_anim(spd, c);
            } else {
                if (st & 0x400) {
                    if (st & 0x20000) a7 = std::fabs(f32(c->_248.z)) * 0.0625f;
                    else if (!(st & 0x40000)) a7 = std::fabs(f32(c->_248.y)) * 0.0625f;
                } else {
                    if ((st & 0x4000) && fld<be<u32>>(c->anim_ctl.get(), 0x4c) == 0 &&
                        u32(fld<be<u16>>(c->stance.get(), 0xd6)) == 0x60) {
                        const f32 v = fld<be<f32>>(c->link.get(), 0x1d0);
                        a1 = v < 1.0f ? v : 1.0f;
                    } else {
                        a7 = len3(c->_248.x, c->_248.y, c->_248.z) * 0.0625f;
                        if (!(st & 0x380) && (st & 0x80000)) {
                            a2 = a2 + f32(c->_2a8);
                            if (!(a2 > -1.0f)) a2 = -1.0f;
                            else if (!(a2 < 1.0f)) a2 = 1.0f;
                        }
                    }
                    a4 = f32(c->_29c) / tget<be<f32>>(c, 0xe8);
                }
                res = foe::stance_frame(a1, a2, 0.0f, a4, 0.0f, 0.0f, a7, c->_154, spd / f32(g_0052b750), c->stance, c);
            }
        }
        if (res != 0.0f) c->_294 = res;
    }

    if (::gowc::game::game_var0() == 0) {
        const f32 v = f32(c->_170) * (f32(g_0052b750) * creature_speed(c));
        if (v != 0.0f) vcall<void>(c, 8, -v);
    }
    u32 st = c->state;
    if (u32(g_body_push.flag) != 0 || ((st & 8) && f32(c->timer) >= 8.0f)) {
        if (!(u32(c->state) & 0x400)) {
            gowc::foe::combat_hit(gowc::foe::combat_ctl(c->anim_ctl), f32(c->_168) * 100.0f, -1, -1, -1, Vec4{0.0f, 0.0f, 0.0f, 0.0f}, 0, 6);
            c->state = u32(c->state) | 0x8000000u;
        }
        g_body_push.flag = 0;
        st = c->state;
    }
    if ((u32(c->flags) & 0x40000000) || !(f32(c->_164) <= 0.0f)) {
        c->state = st & ~0x0c000000u;
    } else if (st & 0x380) {
        c->state = st | 0x4000000u;
        post(c->instance, 0x3f0);
    } else if ((st & 1) || (st & 2)) {
        post(c->instance, 0x3f0);
    } else {
        if (st & 0x400) {
            c->vel = Vec4{0.0f, 0.0f, 0.0f, 0.0f};
        } else if (st & 0x30) {
            c->vel = Vec4{f32(c->_20c.x) * 32.0f, f32(c->_20c.y) * 32.0f, f32(c->_20c.z) * 32.0f,
                          f32(c->_20c.w) * 32.0f};
        }
        c->state = u32(c->state) & ~0x01000000u;
        creature_stand(c, 2);
        creature_rope_let_go(c, 0);
        engine::actor_untie(c);
        c->state = u32(c->state) | 0x4000000u;
    }
    if (u8* b = c->brain) vcall<void>(b, 3, c);
    if (Obj* o = c->c39) {
        if (u32(fld<be<u16>>(o, 4)) & 4) {
            const f32 k = (vcall<f32>(c, 23) * 0.5f) * 16.0f;
            shadow_set_ground(c->instance,
                              Vec4{std::fmaf(k, f32(m[4]), f32(m[12])), std::fmaf(k, f32(m[5]), f32(m[13])),
                                   std::fmaf(k, f32(m[6]), f32(m[14])), std::fmaf(k, f32(m[7]), f32(m[15]))},
                              c->aura, c);
        }
    }
    return 0;
}

// ---------------------------------------------------------------------------------------------------------
// the creature helpers placed after the BMI boss (0x8fbd0-0x90310)

// The move while sliding (state bit 6): the body against the world (0x49370); a hit below where it started
// keeps the height and the speed it had, else (not while state bit 24 is set) it lands: flags bit 5 off and
// bit 7 on, a knock-down on ground steeper than g_00539c34 or on a material with flag 0x20 (unless +0x200 is
// above 0.95), else the plain landing (with state bits 0x4c the template's +0xe8 into +0x29c). Then 0x48d90
// settles p.
// @gow1 0008fbd0
Vec4* creature_slide_move(Vec4* out, Creature* c, Vec4 p) {
    const Vec4 v = c->vel;
    const f32 y0 = p.y;
    be<f32> tmp;
    const Vec4 from{c->_108.x, c->_108.y, c->_108.z, c->_108.w};
    if (creature_ground_test(c, &p, from, 0x08020000u, &tmp) != 0) {
        if (f32(p.y) < y0) {
            p.y = y0;
            c->vel = v;
        } else if (!(u32(c->state) & 0x1000000u)) {
            c->flags = (u32(c->flags) & ~0x20u) | 0x80u;
            u32 steep = u32(*ptr<be<u32>>(u32(c->_220) + u32(g_00539c3c))) & 0x20u;
            if (steep && fld<be<f32>>(c, 0x200) > 0.95f) steep = 0;
            const f32 ny = f32(tmp);
            if (ny <= f32(g_00539c34) || steep) {
                creature_knock_down(c);
            } else {
                c->vel.x = v.x;
                c->vel.z = v.z;
                if (u32(c->state) & 0x4cu) {
                    c->_29c = tget<be<f32>>(c, 0xe8);
                    c->_2a4 = 0.0f;
                }
                creature_land_plain(c);
            }
        }
    }
    creature_ceiling_test(c, &p, Vec4{c->_108.x, c->_108.y, c->_108.z, c->_108.w}, 0x08020000u, &tmp);
    *out = p;
    return out;
}

// Starts a slide: the contact words cleared, flags bits 3, 4, 8, 9 and state bit 12 off, the motion state
// 0x40; moving faster than 16 (+0x250) the move is picked by the speed along the facing (-row 2: 8 ahead,
// 10 back) or across it (-row 0: 9 / 11); +0x150 takes the template's +0x1b4.
// @gow1 0008fe5c
void creature_begin_slide(Creature* c) {
    c->_1fc = Vec4{0.0f, 0.0f, 0.0f, 0.0f};
    c->_220 = 0;
    c->_22c = 0;
    c->_23c = 0;
    c->_238 = 0;
    c->flags = u32(c->flags) & ~0x300u;
    c->state = u32(c->state) & ~0x1000u;
    c->flags = u32(c->flags) & ~0x18u;
    c->state = (u32(c->state) & 0xfffff800u) | 0x40;
    if (!(f32(c->_248.z) <= 16.0f)) {
        const be<f32>* m = c->xf.m;
        const f32 vx = c->vel.x, vy = c->vel.y, vz = c->vel.z;
        const f32 across = std::fmaf(-f32(m[2]), vz, std::fmaf(-f32(m[1]), vy, -(f32(m[0]) * vx)));
        const f32 along = std::fmaf(vz, -f32(m[10]), std::fmaf(vy, -f32(m[9]), -(f32(m[8]) * vx)));
        u16 code;
        if (std::fabs(along) >= std::fabs(across)) code = along <= 0.0f ? 10 : 8;
        else code = across < 0.0f ? 9 : 11;
        set_move(c, code);
    }
    c->_150 = tget<be<f32>>(c, 0x1b4);
}

// The dying creature's frame (flags2 bit 3): with no health left the player is told (0x789ec); +0x164 back
// to +0x168, the contact cleared, the lean (+0x248) from the walker (+0x30c, 0xd81a0), the animation
// controller's step, the move 0x26 while hanging (state bits 7..9) else 0, one movement step, the stance's
// settle and the aura's colour.
// @gow1 0008ffa0
void creature_dying_frame(Creature* c) {
    if (f32(c->_164) <= 0.0f) game::player_stats_reset(ptr<game::PlayerCtl>(u32(g_player_obj)));
    engine::actor_set_164(c, c->_168);
    c->_238 = 0;
    c->_23c = -1;
    Vec4 lean;
    const be<f32>* a = reinterpret_cast<const be<f32>*>(c->_2c8);
    foe::walker_step(&lean, c->_30c.get(), reinterpret_cast<u8*>(c), Vec4{a[0], a[1], a[2], a[3]}, c->_248);
    c->_248 = lean;
    game::combat_ctl_reset(reinterpret_cast<game::CombatCtl*>(c->anim_ctl.get()));
    set_move(c, u32(c->state) & 0x380u ? 0x26 : 0);
    const Vec4 zero{0.0f, 0.0f, 0.0f, 0.0f};
    Vec4 p;
    engine::actor_point(&p, c, zero, f32(g_0052b750) * creature_speed(c));
    foe::actor_place_smooth(0.0f, c, p, c->xf);
    const f32 k = c->_154;
    u8* stance = c->stance;
    const f32 step = g_0052b750;
    const f32 spd = step * creature_speed(c);
    foe::stance_frame(-1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 3.0f, k, spd / f32(g_0052b750), stance, c);
    if (u8* aura = c->aura) {
        foe::aura_set_weapon(reinterpret_cast<game::CreatureAura*>(aura), s16(u16(tget<be<u16>>(c, 0x82))));
        foe::aura_frame(reinterpret_cast<game::CreatureAura*>(c->aura.get()));
    }
}

}  // namespace gowc::rope
