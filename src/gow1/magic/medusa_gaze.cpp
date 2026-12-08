// SuperMedo God of War Collection PC - decompiled GOW1: Medusa's Gaze, the head's helpers, the gaze beam and
// the eye beams of the creatures that turn Kratos to stone (see medusa_head.h).
#include <cmath>

#include "gow1/foe/actor_util.h"
#include "gow1/foe/combat_ctl.h"
#include "gow1/foe/foe.h"
#include "gow1/fx/thing_on_a_spring.h"
#include "gow1/engine/world_level.h"
#include "gow1/magic/medusa_head.h"
#include "gow1/magic/magic.h"
#include "gow1/core/trig.h"
#include "gow1/engine/c4_object.h"
#include "gow1/engine/collision.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/instance.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/model.h"
#include "gow1/engine/model_obj.h"
#include "gow1/engine/name_hash.h"
#include "gow1/game/c4_handle.h"
#include "gow1/game/medusa_head.h"
#include "gow1/mem/heap.h"
#include "gow1/orb/effect_handle.h"
#include "gow1/vfs/tweak_template.h"
#include "gow1/vfs/vfs.h"
#include "gow1/render/video.h"
#include "gow1/render/view.h"
#include "sdk/libc.h"
#include "gow1/game/combat_ctl.h"
#include "gow1/game/player.h"
#include "gow1/engine/coll_query.h"
#include "gow1/game/player_aim_b.h"

namespace gowc::game { struct PlayerCtl; void player_hint(PlayerCtl* p, gowc::u32 n); }   // 0x72670 player_frame.cpp
namespace gowc::engine {
struct C26Obj;
u8 c26_obj_playing(C26Obj* o, u32 sound);   // 0x1b0444 game/balance_geom_b.cpp: nonzero: already playing
}
using gowc::engine::C4Obj;
using gowc::engine::Instance;
using gowc::engine::Mat4;
using gowc::engine::Vec4;

extern "C" {
// not decompiled yet
extern gowc::bep<gowc::engine::C4Obj> g_00698640;               // the class-4 object being run
extern gowc::bep<gowc::engine::ObjClass> g_00563984;               // the collision world
extern gowc::bep<gowc::vfs::TweakTemplate> g_00562238;            // the EyeAttack template (script_commands.cpp)
extern gowc::bep<gowc::vfs::TweakTemplate> g_00561ebc;            // the Concussion template

extern gowc::be<gowc::u32> g_006a2508;                             // the class being updated
extern gowc::be<gowc::f32> g_0052b750;                             // the frame's scaled step
}

namespace gowc::game {
struct GazePools {
    bep<mem::Pool> pool_b;
    bep<mem::Pool> pool_a;
};
extern GazePools g_gaze_pools;   // 0x5620f4 behaviours.cpp
}

namespace gowc::engine {
struct C26Obj;
void c26_obj_play(C26Obj* o, u32 sound);   // 0x1af2f0 level_sets.cpp
}

namespace gowc::magic {

namespace {

game::GazeEffectSettings& stage_settings() { return game::g_gaze_effects[game::player_item_level(static_cast<game::PlayerCtl*>(static_cast<void*>(player())), 4)]; }

void push_level(engine::ObjClass* level) {
    engine::ObjHdr* h = &level->hdr;
    engine::ObjClass* c = engine::obj_class_of(h);
    c->vt->slot_40(c, h);
}

// a script command's words after the class-4 object's header: +0x60 the creature's handle, +0x64 a flag,
// +0x68 a template reference
u32 cmd_word(C4Obj* o, u32 off) { return fld<be<u32>>(o, off); }
void* cmd_target(C4Obj* o) { return handle_obj(cmd_word(o, 0x60)); }

// the creature's animation control (vtable slot 12) and the player's (slot 11 of its creature: +0xa4 the
// animation player)
u8* anim_ctl(void* creature) { return engine::vcall<u8*>(creature, 12); }
engine::Obj* player_anim() {
    u8* ctl = engine::vcall<u8*>(player_creature(), 11);
    return fld<bep<engine::Obj>>(ctl, 0xa4).get();
}

// the first handle of kind `kind` on an instance's handle ring (0: none)
u32 first_handle(Instance* in, u32 kind) {
    auto* ring = static_cast<engine::DList*>(in->_f4.get());
    if (!ring) return 0;
    for (engine::DList* n = ring->next.get(); n != ring; n = n->next.get()) {
        const u32 h = addr_of(n->value.get());
        if ((h & 0xe0000000) == kind) return h;
    }
    return 0;
}

bool same_run(const bfn<void(C4Obj*)>& run, void (*f)(C4Obj*)) { return run.get() == f; }

void eye_attack_start(C4Obj* o);
void eye_attack_run(C4Obj* o);

}  // namespace

// @gow1 000ec8c4  (CollQuery::report) of the gaze's line of sight: creatures already stone (handle kind 2's
// state 1 or 2) do not block it
s32 gaze_sight_report() {
    auto* in = static_cast<Instance*>(engine::g_coll_hit.instance.get());
    if (!in || !(u32(fld<be<u32>>(in, 0xec)) & 0x100000)) return 0;
    const u32 h = first_handle(in, 0x40000000);
    void* obj = nullptr;
    if ((h & 0xe0000000) == 0x40000000) {
        HandleEntry* e = handle_entry(h);
        if (u32(e->handle) == h) obj = e->obj.get();
    }
    // NB obj is not checked (a stone creature always has its handle)
    u8* state = fld<bep<u8>>(obj, 0x18).get();
    if (u16(u16(fld<be<s16>>(state, 0x14)) - 1) < 2) return engine::kCollContinue;
    return 0;
}

// @gow1 000ed5e0  nonzero: the level (or a creature not yet stone) blocks the line
s32 gaze_line_blocked(Vec4 from, Vec4 to) {
    engine::CollQuery& q = engine::g_coll_query;
    q._00 = 0x80000000;
    q.flags = 2;
    q._10[5] = 0;
    q.mask = 0xd330040;
    q.report = gaze_sight_report;
    for (int i = 0; i < 5; ++i) q._10[i] = 0;
    return s32(gowc::engine::level_hit_segment(g_00563984.get(), from, to));
}

namespace {

// what an eye beam's sphere query hands its report (efc80, through CollQuery::_10[4])
struct GazeGather {
    Vec4 from;           // 0x00 the eye
    Vec4 dir;            // 0x10 the beam's direction
    Vec4 origin;         // 0x20 the cone's apex (the eye)
    be<f32> range2;      // 0x30 (distance * 16) squared
    be<f32> cone_cos;    // 0x34
    be<s16> count;       // 0x38 creatures put in the hit list (mem::g_mem.scratch)
    u8 _3a[2];
};
GOWC_SIZE(GazeGather, 0x3c);

}  // namespace

// @gow1 000efae8  nonzero: the upright segment from p, `len` long, touches the cone at `origin` along
// `dir` whose half angle has cosine `cos` (p itself inside: at once; else the quadratic along +y)
u32 cone_test(f32 cos, f32 len, Vec4 p, Vec4 origin, Vec4 dir) {
    const f32 dy = f32(p.y) - f32(origin.y);
    const f32 dx = f32(p.x) - f32(origin.x);
    const f32 dz = f32(p.z) - f32(origin.z);
    const f32 ax = dir.x, ay = dir.y, az = dir.z;
    const f32 l2 = std::fma(dz, dz, std::fma(dx, dx, dy * dy));
    const f32 l = std::sqrt(l2);
    f32 nx = dx, ny = dy, nz = dz;
    if (l != 0.0f) {
        const f32 inv = 1.0f / l;
        nz = dz * inv;
        nx = dx * inv;
        ny = dy * inv;
    }
    const f32 dot = std::fma(nz, az, std::fma(nx, ax, ny * ay));
    if (dot > cos) return 1;
    if (dot < 0.0f) return 0;
    const f32 eps = 1e-05f;   // 0x3727c5ac
    const f32 c2 = cos * cos;
    const f32 a = std::fma(ay, ay, -c2);
    const f32 b0 = std::fma(dz, az, std::fma(dx, ax, dy * ay));
    const f32 b = std::fma(b0, ay, -(dy * c2));
    const f32 c = std::fma(b0, b0, -(l2 * c2));
    if (!(std::fabs(a) >= eps)) {
        if (std::fabs(b) >= eps) return 1;
        return std::fabs(c) >= eps ? 0 : 1;
    }
    const f32 disc = std::fma(b, b, -(a * c));
    if (disc < 0.0f) return 0;
    const f32 inv_a = 1.0f / a;
    const f32 root = std::sqrt(disc);
    const f32 t1 = inv_a * (-b - root);
    if (!(t1 < 0.0f) && t1 <= len) return 1;
    const f32 t2 = inv_a * (root - b);
    if (t2 < 0.0f) return 0;
    return t2 > len ? 0 : 1;
}

namespace {

// @gow1 000efc80  (CollQuery::report) of an eye beam's sphere query: a live creature in front, in range and
// in the cone is put in the hit list; a stone one plays its "hit" sound, and Kratos's own beam (the gorgon's
// "gome" objects) tells the player
s32 gaze_gather_report() {
    auto* in = static_cast<Instance*>(engine::g_coll_hit.instance.get());
    if (!(u32(fld<be<u32>>(in, 0xec)) & 0x80000)) return engine::kCollContinue;
    const u32 h = first_handle(in, 0);
    u8* obj = nullptr;
    if ((h & 0xe0000000) == 0) {
        HandleEntry* e = handle_entry(h);
        if (u32(e->handle) == h) {
            obj = static_cast<u8*>(e->obj.get());
            if (obj && f32(fld<be<f32>>(obj, 0x274)) < 60000.0f) {
                engine::CollQuery& q = engine::g_coll_query;
                auto* g = ptr<GazeGather>(u32(q._10[4]));
                Instance* oi = instance_of(obj);
                const be<f32>* pt;
                if (s16(oi->joint) == -1) {
                    pt = &oi->local.m[12];
                } else {
                    if (u64(oi->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(oi, engine::g_xform_stamp);
                    pt = &oi->world.m[12];
                }
                const f32 dy = f32(pt[1]) - f32(g->origin.y);
                const f32 dx = f32(pt[0]) - f32(g->origin.x);
                const f32 dz = f32(pt[2]) - f32(g->origin.z);
                if (!(std::fma(dz, g->dir.z, std::fma(dx, g->dir.x, dy * f32(g->dir.y))) > 0.0f))
                    return engine::kCollContinue;
                if (!(std::fma(dz, dz, std::fma(dx, dx, dy * dy)) < f32(g->range2))) return engine::kCollContinue;
                const Vec4 p{pt[0], pt[1], pt[2], pt[3]};
                const f32 cos = g->cone_cos;
                const f32 height = engine::vcall<f32>(obj, 23) * 16.0f;
                if (cone_test(cos, height, p, g->origin, g->dir)) {
                    g_006a2508 = 100;
                    static_cast<be<u32>*>(mem::g_mem.scratch.get())[s16(g->count)] = addr_of(obj);   // 0x69dd64
                    g->count = s16(s16(g->count) + 1);
                }
                return engine::kCollContinue;
            }
        } else {
            obj = nullptr;
        }
    }
    // NB with no live-creature handle the PS3 reads these at a null object
    if (obj) {
        auto* sound = fld<bep<engine::C26Obj>>(obj, 0x18c).get();
        if (sound) {
            u8* hit = fld<bep<u8>>(obj, 0x2fc).get();
            const char* name = reinterpret_cast<const char*>(fld<bep<u8>>(hit, 8).get() + 0x50);
            if (name[0] != 0) {
                engine::ObjClass* c1 = g_006cffd0[1];
                auto* own = static_cast<u8*>(c1->vt->slot_50(c1, instance_of(obj)));
                const u32 found = engine::level_find(fld<bep<u8>>(own, 0x88).get(), name);
                if (found && engine::c26_obj_playing(sound, found) == 0) engine::c26_obj_play(sound, found);
            }
        }
    }
    if (u32(engine::g_coll_query._10[1]) == addr_of(instance_of(player_creature()))) {
        const char* def_name = reinterpret_cast<const char*>(in->def.get()) + 0xc;
        if (sdk::strnicmp(def_name, "gome", 4) == 0) game::player_hint(reinterpret_cast<game::PlayerCtl*>(player()), 0x15);
    }
    return engine::kCollContinue;
}

}  // namespace

// @gow1 000ec9f8
void eye_attack_free(void* p) { mem::pool_free(game::g_gaze_pools.pool_b.get(), p); }

// @gow1 000eca28
void gaze_pool_a_free(void* p) { mem::pool_free(game::g_gaze_pools.pool_a.get(), p); }

// @gow1 000eca58
EyeAttack* eye_attack_alloc() {
    if (!game::g_gaze_pools.pool_b) game::g_gaze_pools.pool_b = vfs::pool_for(sizeof(EyeAttack));
    return static_cast<EyeAttack*>(mem::pool_alloc(game::g_gaze_pools.pool_b.get()));
}

// @gow1 000ecb50 @gow1 000ecc50  its beam stopped (unless the running object is being torn down)
void eye_attack_stop_beam(EyeAttack* ea) {
    HandleEntry* e = handle_entry(ea->beam);
    if (u32(e->handle) != u32(ea->beam)) return;
    auto* beam = static_cast<orb::GameHandle*>(e->obj.get());
    if (!beam) return;
    if (u32(fld<be<u16>>(reinterpret_cast<gowc::u8*>(gowc::engine::c4_obj_parent_level(reinterpret_cast<gowc::engine::ObjHdr*>(g_00698640.get()))), 8)) & 2) return;
    beam->flags = u32(beam->flags) | orb::kHandleStop;
}

// @gow1 000ecbf8  (C4Obj::release) of an eye beam
void eye_attack_release(C4Obj* o) {
    if (auto* ea = static_cast<EyeAttack*>(o->type_state.get())) {
        eye_attack_stop_beam(ea);
        eye_attack_free(ea);
    }
    o->type_state = nullptr;
}

// @gow1 000eccf8  the head's level ("WAD_R_Medhd") under the world's current default level
engine::ObjClass* medusa_level() {
    auto* world = static_cast<engine::World*>(static_cast<engine::ClassSet*>(
        static_cast<void*>(engine::world_class())));
    const engine::Bank& bank = world->banks.get()[u32(world->bank)];
    engine::ObjHdr* h = bank.items.get()[u32(world->base_slot)].get();
    auto* base = h ? reinterpret_cast<engine::ObjClass*>(reinterpret_cast<u8*>(h) - 4) : nullptr;
    return reinterpret_cast<engine::ObjClass*>(
        engine::level_class_find(reinterpret_cast<engine::LevelClass*>(base), "WAD_R_Medhd"));
}

// @gow1 000ecd74
void medusa_head_remove() {
    if (!g_medusa_head) return;
    engine::instance_def_release(g_medusa_head.get());
    g_medusa_head = nullptr;
}

// @gow1 000ecdbc  (C4Obj::release) of SCR_ShowMedusaHead: the last user takes the head away
void medusa_head_release(C4Obj*) {
    g_medusa_users = s32(g_medusa_users) - 1;
    if (s32(g_medusa_users) != 0) return;
    medusa_head_remove();
    g_medusa_state_100 = 0;
}

// @gow1 000ece08  keeping the head (a cut scene owns it) removes it and the handles of its level
void medusa_head_keep(u32 keep) {
    g_medusa_head_kept = keep;
    if (!keep) return;
    medusa_head_remove();
    orb::handles_release_level(medusa_level());
}

// @gow1 000ece48  a clip of the player's animation played, at `weight` when that is not negative
void player_clip_play(f32 weight, s32 clip) {
    if (!player()) return;
    u8* ctl = engine::vcall<u8*>(player_creature(), 11);
    if (clip == -1) return;
    engine::Obj* anim = fld<bep<engine::Obj>>(ctl, 0xa4).get();
    bep<u8> evals[4];
    if (engine::anim_player_clip_evals(anim, u32(clip), 0, evals, 1) == 0) return;
    if (weight >= 0.0f) foe::anim_player_clip_rate(anim, clip, weight);
    engine::anim_play_clip(anim, u32(clip), nullptr, 0, 1, 0);
}

// @gow1 000ecf3c  the head-turn clips back to weight 0
void medusa_turn_clips_reset() {
    player_clip_play(0.0f, s16(g_medusa_turn_clip[0]));
    player_clip_play(0.0f, s16(g_medusa_turn_clip[1]));
}

// @gow1 000ecf8c  a player clip (started if needed) at `weight`, and at `phase` of its length when that is
// not negative
void player_clip_set(f32 weight, f32 phase, s32 clip) {
    engine::Obj* anim = player_anim();
    if (clip == -1) return;
    bep<u8> evals[4];
    if (engine::anim_player_clip_evals(anim, u32(clip), 0, evals, 1) == 0) {
        engine::anim_play_clip(anim, u32(clip), nullptr, 0, 1, 0);
        engine::anim_player_clip_evals(anim, u32(clip), 0, evals, 1);
    }
    foe::anim_player_clip_rate(anim, clip, weight);
    if (phase >= 0.0f) {
        f32 len = 0.0f;
        if (u8* data = fld<bep<u8>>(evals[0].get(), 0x3c).get()) len = fld<be<f32>>(data, 0x1c);
        foe::anim_player_seek_clip(anim, clip, len * phase);
    }
}

// @gow1 000ed0dc  the gaze beam taken off the actor and stopped
void medusa_beam_drop(void* actor) {
    HandleEntry* e = handle_entry(g_medusa_beam);
    if (u32(e->handle) != u32(g_medusa_beam)) return;
    auto* beam = static_cast<orb::EffectHandle*>(e->obj.get());
    if (!beam) return;
    engine::instance_detach(instance_of(actor), beam->instance.get());
    beam->flags = u32(beam->flags) | orb::kHandleStop;
    g_medusa_beam = 0;
}

// @gow1 000ed6b8  (C4Obj::release) of SCR_MedusaHead
void medusa_gaze_release(C4Obj* o) {
    medusa_beam_drop(cmd_target(o));
    medusa_turn_clips_reset();
}

// @gow1 000edcc4  the "no magic" sound on the player
void medusa_nuke_refused() {
    u8* creature = player_creature();
    engine::ObjClass* c = g_006cffd0[1];
    u8* level = static_cast<u8*>(c->vt->slot_50(c, instance_of(creature)));
    const u32 snd = engine::level_find(fld<bep<u8>>(level, 0x88).get(), "SND_IG_MAGICOUT");
    if (snd) engine::c26_obj_play(fld<bep<engine::C26Obj>>(creature, 0x18c).get(), snd);
}

// @gow1 000edd50  the stage's gaze beam made and put on the head joint
void medusa_beam_attach(void* actor) {
    Instance* in = instance_of(actor);
    const game::GazeEffectSettings& s = stage_settings();
    orb::EffectHandle* h = orb::effect_handle_alloc();
    orb::effect_construct_named_identity(h, s.beam_object);
    if (s32(u32(h->flags)) < 0) {
        g_medusa_beam = 0;
        return;
    }
    engine::instance_attach(in, h->instance.get(), s16(g_medusa_cones.joint));
    g_medusa_beam = h->handle;
}

// @gow1 000ede34  the stage's flash effect at `m` (ends with its animation)
void medusa_flash_effect(Mat4 m) {
    const game::GazeEffectSettings& s = stage_settings();
    orb::AnimEffectHandle* h = orb::anim_effect_handle_alloc();
    orb::anim_effect_construct_named(h, s.flash_object, m, nullptr, -1);
}

// @gow1 000edf3c  SCR_MedusaNuke: the nuke's magic spent and its concussion set off at the target's local
// matrix (its rotation dropped for "No Orient"). NB the target is not checked.
void scr_medusa_nuke(C4Obj* o) {
    const game::GazeEffectSettings& s = stage_settings();
    const u32 target = cmd_word(o, 0x60);
    void* tobj = handle_obj(target);
    const u32 ref = cmd_word(o, 0x68);
    game::player_magic_spend(reinterpret_cast<game::PlayerCtl*>(player()), f32(s.nuke_points));
    auto* t = reinterpret_cast<u8*>(vfs::template_instance(g_00561ebc.get(), u16(ref), true));
    Mat4 at = instance_of(tobj)->local;
    if (u32(fld<be<u32>>(t, 0x50)) & 8) {
        for (int i = 0; i < 12; ++i) at.m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
    }
    foe::concussion_burst(f32(s8(t[0x2d])), target, nullptr, medusa_level(), t, &at);
    o->delay = -1;
}

// @gow1 000ed984  (C4Obj +0x38) an eye beam's object killed with its level
void eye_attack_kill(C4Obj* o) {
    if (u16(o->state) & 2) return;
    o->state = u16(u16(o->state) | 3);
}

// @gow1 000ed9a0  SCR_EyeBeamOff: the creature's eye beam objects killed
void scr_eye_beam_off(C4Obj* o) {
    // NB a dead creature's handle reads the instance of a null object
    Instance* in = instance_of(cmd_target(o));
    for (void* link = in->children[engine::child_slot(4)].get(); link;) {
        auto* c = static_cast<C4Obj*>(engine::obj_from_link(link));
        link = static_cast<bep<void>*>(link)->get();
        if (same_run(c->run, eye_attack_start) || same_run(c->run, eye_attack_run)) c->state = u16(u16(c->state) | 3);
    }
    o->delay = -1;
}

// @gow1 000eda70  SCR_EyeBeamOn: a class-4 object for the creature's eye beam (unless one runs), carrying
// the creature's handle, the flag and the EyeAttack reference
void scr_eye_beam_on(C4Obj* o) {
    Instance* in = instance_of(cmd_target(o));
    for (void* link = in->children[engine::child_slot(4)].get(); link;) {
        auto* c = static_cast<C4Obj*>(engine::obj_from_link(link));
        link = static_cast<bep<void>*>(link)->get();
        if (same_run(c->run, eye_attack_start)) {
            o->delay = -1;
            return;
        }
    }
    game::C4HandleDef def;
    game::c4_handle_def_init(&def, 0x1000, 0, 0, 0, reinterpret_cast<void*>(eye_attack_start), nullptr, nullptr, 0,
                             0);
    engine::ObjClass* c4 = g_006cffd0[4];
    auto* beam = static_cast<C4Obj*>(c4->vt->create(c4, reinterpret_cast<const engine::ObjDef*>(&def)));
    if (def.buf) mem::free_checked(def.buf.get());
    fld<be<u32>>(beam, 0x60) = first_handle(in, 0);
    reinterpret_cast<bfn<void(C4Obj*)>&>(beam->_38) = eye_attack_kill;
    fld<be<u32>>(beam, 0x64) = cmd_word(o, 0x64);
    fld<be<u32>>(beam, 0x68) = cmd_word(o, 0x68);
    engine::instance_add_child(in, beam);
    engine::ObjClass* m = engine::obj_class_of(beam);
    m->vt->activate(m, beam);
    o->delay = -1;
}

// @gow1 000eebc4 @gow1 000ef1b0  an eye beam: its settings, its beam effect made in the creature's level
// (the creature taken off its level's object stack meanwhile), the cone, the eye joint, the beam put at the
// eye looking along the creature's forward row
void eye_attack_construct(EyeAttack* ea, void* creature, u32 ref) {
    Instance* in = instance_of(creature);
    engine::ObjClass* c1 = g_006cffd0[1];
    auto* own = static_cast<u8*>(c1->vt->slot_50(c1, in));
    engine::Model* model = instance_of(creature)->model.get();
    auto* parent = fld<bep<engine::ObjClass>>(own, 0x88).get();
    ea->_18 = 0;
    ea->settings = reinterpret_cast<EyeAttackSettings*>(vfs::template_instance(g_00562238.get(), u16(ref), true));
    engine::ObjClass* world = engine::world_class();
    bool pushed = false;
    if (ptr<engine::ObjClass>(world->vt->slot_48(world)) != parent) {
        pushed = true;
        push_level(parent);
    }
    auto* level = static_cast<engine::ObjClass*>(c1->vt->slot_50(c1, in));
    push_level(level);
    // the level's object stack (+0x2c, top index at +0x6c)
    u8* stack = reinterpret_cast<u8*>(level) + 0x2c;
    bool popped = false;
    if (addr_of(fld<bep<void>>(stack, u32(fld<be<s32>>(stack, 0x40)) * 4).get()) == addr_of(in)) {
        fld<be<s32>>(stack, 0x40) = s32(fld<be<s32>>(stack, 0x40)) - 1;
        popped = true;
    }
    orb::EffectHandle* h = orb::effect_handle_alloc();
    orb::effect_construct_named_identity(h, ea->settings->effect_name);
    const bool made = h && s32(u32(h->flags)) >= 0;
    ea->beam = made ? u32(h->handle) : 0u;
    if (popped) {
        const s32 top = s32(fld<be<s32>>(stack, 0x40)) + 1;
        fld<be<s32>>(stack, 0x40) = top;
        fld<bep<void>>(stack, u32(top) * 4) = in;
    }
    c1->vt->slot_44(c1);
    ea->cone_cos = math::sin_cos(f32(ea->settings->cone_degrees) / 180.0f * 3.141592025756836f, 1);
    const s16 joint = s16(engine::model_find_joint(model, engine::name_hash(ea->settings->joint_name, 0)));
    ea->joint = joint;
    if (made) {
        if (u64(model->stamp) != u64(engine::g_xform_stamp)) engine::model_update(model, engine::g_xform_stamp);
        const Mat4& jm = model->world_joints.get()[joint];
        const be<f32>* fwd = &instance_of(creature)->local.m[8];
        const f32 fx = fwd[0], fy = fwd[1], fz = fwd[2], fw = fwd[3];
        const f32 zero = 0.0f;
        // row 0 = forward x (0, 1, 0), row 1 = forward x row 0 (zeros multiplied out as on the PS3)
        const f32 r0y = std::fma(fx, zero, -(fz * zero));
        const f32 r0z = fy * zero - fx;
        const f32 r0x = fz - fy * zero;
        const f32 r1x = std::fma(fy, r0z, -(fz * r0y));
        const f32 r1y = std::fma(fz, r0x, -(fx * r0z));
        const f32 r1z = std::fma(fx, r0y, -(fy * r0x));
        Mat4 m;
        const f32 v[16] = {r0x, r0y, r0z, 0.0f, r1x, r1y, r1z, 0.0f,
                           fx, fy, fz, fw, jm.m[12], jm.m[13], jm.m[14], jm.m[15]};
        for (int i = 0; i < 16; ++i) m.m[i] = v[i];
        Mat4 unused;
        engine::mat4_orthonormalize(&unused, &m);   // NB the result is not used
        Instance* beam = h->instance.get();
        beam->local = m;
        engine::node_touch(beam);
    }
    ea->_1e = 0;
    if (pushed) world->vt->slot_44(world);
}

namespace {

// @gow1 000ef0c0  (the eye beam object's first run) the creature still there and the flag set: its eye beam
// made; else the object kills itself
void eye_attack_start(C4Obj* o) {
    void* creature = cmd_target(o);
    const u32 ref = cmd_word(o, 0x68);
    if (creature && cmd_word(o, 0x64) != 0) {
        foe::actor_ctl_clear_400(reinterpret_cast<engine::Actor*>(creature));
        EyeAttack* ea = eye_attack_alloc();
        eye_attack_construct(ea, creature, ref);
        o->run = eye_attack_run;
        o->type_state = ea;
        o->release = eye_attack_release;
        return;
    }
    o->state = u16(u16(o->state) | 3);
}

// @gow1 000f216c  each frame the beam; when it is done the creature's move ends (its "End Move" played)
void eye_attack_run(C4Obj* o) {
    if (void* creature = cmd_target(o)) {
        auto* ea = static_cast<EyeAttack*>(o->type_state.get());
        if (eye_attack_update(ea, creature) == 0) return;
        u8* ctl = anim_ctl(creature);
        game::combat_ctl_stop(reinterpret_cast<game::CombatCtl*>(ctl));
        const s16 move = s16(ea->settings->end_move);
        if (move >= 0) game::combat_ctl_set_move(reinterpret_cast<game::CombatCtl*>(ctl), s16(move));
    }
    o->state = u16(u16(o->state) | 3);
}

}  // namespace

// @gow1 000ef6ac  how far to tilt the head towards the target (the player's anim control +0x80): -1 (fully
// up) .. 1 (fully down), the angle to the target's eye height over the head's up / down limits; 0 without
// a target
f32 medusa_aim_pitch() {
    u8* creature = player_creature();
    void* target = handle_obj(fld<be<u32>>(anim_ctl(creature), 0x80));
    if (!target) return 0.0f;
    Instance* me = instance_of(creature);
    Instance* t = instance_of(target);
    const f32 zero = 0.0f;
    const f32 mz = f32(me->local.m[14]) + zero;
    const f32 mx = f32(me->local.m[12]) + zero;
    const f32 tx = f32(t->local.m[12]) + zero;
    const f32 ty = t->local.m[13];
    const f32 tz = f32(t->local.m[14]) + zero;
    // the creature's eye height: its data (+0x2fc, +8) +0x238, in units of 16, at 0.8
    const f32 height = f32(fld<be<f32>>(fld<bep<u8>>(fld<bep<u8>>(creature, 0x2fc).get(), 8).get(), 0x238));
    const f32 eye = std::fma(height * 16.0f, 0.8f, f32(me->local.m[13]));
    const f32 top = std::fma(engine::vcall<f32>(target, 23), 14.4f, ty);
    const f32 dx = tx - mx;
    const f32 dz = tz - mz;
    f32 dy = top - eye;
    const f32 len = std::sqrt(std::fma(dz, dz, std::fma(dx, dx, dy * dy)));
    if (len != zero) dy = dy * (1.0f / len);
    const f32 a = math::asin_poly(std::fabs(dy));
    const MedusaHeadTuning& tune = medusa_head_tuning();
    if (!(eye <= top)) {
        const f32 r = a / (f32(s16(tune.down_angle_degree)) / 180.0f * 3.141592025756836f);
        return r > 1.0f ? 1.0f : r;
    }
    const f32 r = a / (f32(s16(tune.up_angle_degree)) / 180.0f * 3.141592025756836f);
    return r > 1.0f ? -1.0f : -r;
}

namespace {

// the creature's animation phase (anim state +0xc time over its clip's length) mapped to -1 .. 1
f32 aim_phase(u8* ctl) {
    u8* st = fld<bep<u8>>(ctl, 0x5c).get();
    f32 len = 0.0f;
    if (u8* clip = fld<bep<u8>>(st, 0x3c).get()) len = fld<be<f32>>(clip, 0x1c);
    const f32 t = f32(fld<be<f32>>(st, 0xc)) / len;
    const f32 f = (t + t) - 1.0f;
    if (f <= -1.0f) return -1.0f;
    return f < 1.0f ? f : 1.0f;
}

// the object a command's handle (+0x60) names, without the null check of handle_obj (inlined)
void* cmd_handle_obj(C4Obj* o) {
    const u32 h = cmd_word(o, 0x60);
    if (h & 0xe0000000) return nullptr;
    HandleEntry* e = handle_entry(h);
    return u32(e->handle) == h ? e->obj.get() : nullptr;
}

}  // namespace

// @gow1 000ef8e0  SCR_AimMedusaHead: the creature's aim (anim control +0x20 the clip phase, +0x24 the pitch,
// +0x28 on) set each frame; the pitch eases towards medusa_aim_pitch() at the head's aim speed
void scr_medusa_aim_head(C4Obj* o) {
    void* creature = cmd_handle_obj(o);   // NB not checked
    u8* ctl = anim_ctl(creature);
    if (!(u16(o->flags) & 0x4000)) {
        o->flags = 0x4000;
        const f32 pitch = medusa_aim_pitch();
        const f32 phase = aim_phase(ctl);
        u8* c = anim_ctl(creature);
        fld<be<u32>>(c, 0x28) = 1;
        fld<be<f32>>(c, 0x20) = phase;
        fld<be<f32>>(c, 0x24) = pitch;
    }
    const f32 was = fld<be<f32>>(ctl, 0x24);
    const f32 pitch = medusa_aim_pitch();
    const f32 speed = medusa_head_tuning().aim_speed;
    fld<be<f32>>(ctl, 0x20) = aim_phase(ctl);
    fld<be<u32>>(ctl, 0x28) = 1;
    fld<be<f32>>(ctl, 0x24) = std::fma(pitch - was, speed, was);
    foe::combat_apply_blend(foe::combat_ctl(ctl));
}

namespace {

// the gaze / flash cone (inlined in both): from the creature's position at the head's height along -z of `f`,
// its apex `apex` (in units of 16) behind; returns the centre of the sphere query (distance * 8 ahead)
Vec4 cone_setup(GazeGather& g, u8* creature, const Mat4& f, f32 apex, f32 cos, f32 distance) {
    Instance* me = instance_of(creature);
    const Mat4* mm = &me->local;
    if (s16(me->joint) != -1) {
        if (u64(me->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(me, engine::g_xform_stamp);
        mm = &me->world;
    }
    g.from = Vec4{mm->m[12], mm->m[13], mm->m[14], mm->m[15]};
    Instance* head = g_medusa_head.get();
    const Mat4* hm = &head->local;
    if (s16(head->joint) != -1) {
        if (u64(head->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(head, engine::g_xform_stamp);
        hm = &head->world;
    }
    const f32 ox = g.from.x, oz = g.from.z, ow = g.from.w;
    const f32 oy = hm->m[13];
    g.from.y = oy;
    const f32 fx = f.m[8], fy = f.m[9], fz = f.m[10], fw = f.m[11];
    g.cone_cos = cos;
    g.dir = Vec4{-fx, -fy, -fz, -fw};
    g.origin = Vec4{std::fma(apex * fx, 16.0f, ox), std::fma(apex * fy, 16.0f, oy), std::fma(apex * fz, 16.0f, oz),
                    std::fma(apex * fw, 16.0f, ow)};
    const f32 reach = (distance + apex) * 16.0f;
    g.range2 = reach * reach;
    g.count = 0;
    const f32 r = distance * 8.0f;
    return Vec4{std::fma(r, -fx, ox), std::fma(r, -fy, oy), std::fma(r, -fz, oz), std::fma(r, -fw, ow)};
}

// the cone's sphere query (gaze_gather_report fills the hit list) and every creature it found whose eye
// (its height at 8 units) the head can see frozen by `factor`
void cone_freeze(GazeGather& g, u8* pl, Vec4 center, f32 distance, u16 factor) {
    engine::CollQuery& q = engine::g_coll_query;
    q._00 = 0x80000;
    q.report = gaze_gather_report;
    q.mask = 0;
    q.flags = 2;
    q._10[5] = 0;
    q._10[4] = addr_of(&g);
    q._10[1] = addr_of(instance_of(ptr<u8>(u32(fld<be<u32>>(pl, 4)))));
    q._10[0] = 0;
    q._10[2] = 0;
    q._10[3] = 0;
    gowc::engine::level_touch_bounds(g_00563984.get(), center, distance * 8.0f);

    const f32 zero = 0.0f;
    auto* hits = static_cast<be<u32>*>(mem::g_mem.scratch.get());   // 0x69dd64
    for (s32 i = 0; i < s16(g.count); ++i) {
        u8* c = ptr<u8>(u32(hits[i]));
        Instance* ci = instance_of(c);
        const f32 cx = f32(ci->local.m[12]) + zero, cw = f32(ci->local.m[15]) + zero;
        const f32 cz = f32(ci->local.m[14]) + zero, cy = ci->local.m[13];
        const f32 top = std::fma(engine::vcall<f32>(c, 23), 8.0f, cy);
        if (gaze_line_blocked(g.from, Vec4{cx, top, cz, cw}) == 0) foe::actor_set_stun(reinterpret_cast<engine::Actor*>(c), f32(factor));
    }
}

// the joint's -z row with its part along the creature's -x row taken out, normalized; *w gets the creature
// row's w times the projection less the joint's row 2 w (inlined in the flash and the gaze)
void flat_forward(const Instance* me, const Mat4& j, f32* x, f32* y, f32* z, f32* w) {
    const f32 zero = 0.0f;
    f32 ay = -f32(me->local.m[1]), ax = -f32(me->local.m[0]), az = -f32(me->local.m[2]);
    const f32 aw = me->local.m[3];
    const f32 alen = std::sqrt(std::fma(az, az, std::fma(ax, ax, ay * ay)));
    if (alen != zero) {
        const f32 inv = 1.0f / alen;
        az = az * inv;
        ax = ax * inv;
        ay = ay * inv;
    }
    const f32 by = -f32(j.m[9]), bx = -f32(j.m[8]), bz = -f32(j.m[10]);
    const f32 dot = std::fma(az, bz, std::fma(ax, bx, ay * by));
    f32 dy = by - ay * dot;
    f32 dx = bx - ax * dot;
    f32 dz = bz - az * dot;
    const f32 len = std::sqrt(std::fma(dz, dz, std::fma(dx, dx, dy * dy)));
    if (len != zero) {
        const f32 inv = 1.0f / len;
        dz = dz * inv;
        dx = dx * inv;
        dy = dy * inv;
    }
    *x = dx, *y = dy, *z = dz;
    *w = std::fma(aw, dot, -f32(j.m[11]));   // NB a w, not a position
}

}  // namespace

// @gow1 000f004c  the flash: costs the stage's flash points (refused without them), plays the ray sound,
// puts the flash effect on a look-at frame from the head joint towards the target (or straight ahead),
// gathers the creatures in the flash cone and turns those in sight to stone at once
void medusa_flash() {
    u8* pl = player();
    const game::GazeEffectSettings& s = game::g_gaze_effects[game::player_item_level(static_cast<game::PlayerCtl*>(static_cast<void*>(pl)), 4)];
    if (!magic_affordable(pl, s.flash_points)) {
        medusa_nuke_refused();
        return;
    }
    u8* creature = ptr<u8>(u32(fld<be<u32>>(pl, 4)));
    if (void* snd = engine::find_named("SND_MEDUSA_RAY_SHOT"))
        engine::c26_obj_play(fld<bep<engine::C26Obj>>(creature, 0x18c).get(), addr_of(snd));
    const u16 joint = u16(g_medusa_cones.joint);
    engine::Model* model = instance_of(creature)->model.get();
    if (u64(model->stamp) != u64(engine::g_xform_stamp)) engine::model_update(model, engine::g_xform_stamp);
    const Mat4 j = model->world_joints.get()[joint];
    const f32 jx = j.m[12], jy = j.m[13], jz = j.m[14], jw = j.m[15];

    const f32 zero = 0.0f;
    f32 dx, dy, dz, dw;
    if (void* target = handle_obj(fld<be<u32>>(anim_ctl(creature), 0x80))) {
        // towards the target's eye (its height at 8 units)
        Instance* t = instance_of(target);
        const f32 tx = t->local.m[12], tz = t->local.m[14], ty = t->local.m[13], tw = t->local.m[15];
        dy = std::fma(engine::vcall<f32>(target, 23), 8.0f, ty) - jy;
        dx = (tx + zero) - jx;
        dz = (tz + zero) - jz;
        const f32 len = std::sqrt(std::fma(dz, dz, std::fma(dx, dx, dy * dy)));
        if (len != zero) {
            const f32 inv = 1.0f / len;
            dz = dz * inv;
            dx = dx * inv;
            dy = dy * inv;
        }
        dw = (tw + zero) - jw;
    } else {
        flat_forward(instance_of(creature), j, &dx, &dy, &dz, &dw);
    }
    const Vec4 eye{jx, jy, jz, jw};
    const Vec4 at{dx + jx, dy + jy, dz + jz, dw + jw};
    const Vec4 up{zero, 1.0f, zero, zero};
    Mat4 look, frame;
    gowc::engine::mat_look_at(&look, eye, at, up, zero, &frame);
    medusa_flash_effect(frame);

    GazeGather g;
    const Vec4 center = cone_setup(g, creature, frame, g_medusa_cones.flash_apex, g_medusa_cones.flash_cos,
                                   s.flash_distance);
    g_medusa_cones.flashed = 1;
    game::player_magic_spend(reinterpret_cast<game::PlayerCtl*>(pl), s.flash_points);
    cone_freeze(g, pl, center, s.flash_distance, s.flash_freeze_factor);
}

// @gow1 000f0908  SCR_FlashMedusaHead: with the head shown, the cones from the creature and the flash, in
// the head's level
void scr_medusa_flash(C4Obj* o) {
    void* creature = cmd_handle_obj(o);
    if (medusa_head_shown()) {
        push_level(medusa_level());
        medusa_cones_init(creature);
        medusa_flash();
        engine::ObjClass* world = engine::world_class();
        world->vt->slot_44(world);
    }
    o->delay = -1;
}

// @gow1 000f0a14  the gaze each frame: the head opens while the magic button (0x80) is held and the magic
// lasts, and shuts otherwise; open, it drains the stage's magic per second, keeps the beam on the head joint
// turned a tenth of the way towards the target, and freezes the creatures in the gaze cone
void medusa_gaze_update() {
    u8* pl = player();
    u8* creature = ptr<u8>(u32(fld<be<u32>>(pl, 4)));
    u8* pad = ptr<u8>(u32(fld<be<u32>>(ptr<u8>(u32(fld<be<u32>>(pl, 8))), 4)));
    const game::GazeEffectSettings& s = game::g_gaze_effects[game::player_item_level(static_cast<game::PlayerCtl*>(static_cast<void*>(pl)), 4)];
    const f32 drain = f32(s.drain) * f32(g_0052b750);
    const bool held = (u32(fld<be<u32>>(pad, 0x28)) & 0x80) != 0;
    s32 ok;
    if (!u32(g_medusa_state_100)) {
        if (held && magic_affordable(pl, drain)) {
            medusa_head_play("On");
            g_medusa_state_100 = 1;
        }
        ok = magic_affordable(pl, drain);
    } else if (held && magic_affordable(pl, drain)) {
        ok = magic_affordable(pl, drain);
    } else {
        medusa_head_play("Off");
        g_medusa_state_100 = 0;
        medusa_beam_drop(creature);
        ok = magic_affordable(pl, drain);
    }
    if (!ok) foe::actor_ctl_set_400(reinterpret_cast<engine::Actor*>(creature));
    if (!u32(g_medusa_state_100)) return;

    game::player_magic_spend(reinterpret_cast<game::PlayerCtl*>(pl), drain);
    {
        // NB the handle's kind is not checked
        HandleEntry* e = handle_entry(g_medusa_beam);
        if (u32(e->handle) != u32(g_medusa_beam) || !e->obj) medusa_beam_attach(creature);
    }
    const u16 joint = u16(g_medusa_cones.joint);
    engine::Model* model = instance_of(creature)->model.get();
    if (u64(model->stamp) != u64(engine::g_xform_stamp)) engine::model_update(model, engine::g_xform_stamp);
    const Mat4 j = model->world_joints.get()[joint];
    Mat4 frame = j;

    HandleEntry* e = handle_entry(g_medusa_beam);
    auto* beam = u32(e->handle) == u32(g_medusa_beam) ? static_cast<orb::EffectHandle*>(e->obj.get()) : nullptr;
    if (beam) {
        const f32 zero = 0.0f;
        void* target = handle_obj(fld<be<u32>>(anim_ctl(ptr<u8>(u32(fld<be<u32>>(pl, 4)))), 0x80));
        const f32 jx = j.m[12], jy = j.m[13], jz = j.m[14], jw = j.m[15];
        f32 dx, dy, dz, dw;
        flat_forward(instance_of(ptr<u8>(u32(fld<be<u32>>(pl, 4)))), j, &dx, &dy, &dz, &dw);
        if (target) {
            // a tenth of the way towards the target's eye (its height at 14.4 units)
            Instance* t = instance_of(target);
            const f32 tx = t->local.m[12], tz = t->local.m[14], ty = t->local.m[13], tw = t->local.m[15];
            f32 ey = std::fma(engine::vcall<f32>(target, 23), 14.4f, ty) - jy;
            f32 ex = (tx + zero) - jx;
            f32 ez = (tz + zero) - jz;
            const f32 elen = std::sqrt(std::fma(ez, ez, std::fma(ex, ex, ey * ey)));
            if (elen != zero) {
                const f32 inv = 1.0f / elen;
                ez = ez * inv;
                ex = ex * inv;
                ey = ey * inv;
            }
            f32 ny = std::fma(ey, 0.1f, dy);
            f32 nx = std::fma(ex, 0.1f, dx);
            f32 nz = std::fma(ez, 0.1f, dz);
            const f32 len = std::sqrt(std::fma(nz, nz, std::fma(nx, nx, ny * ny)));
            if (len != zero) {
                const f32 inv = 1.0f / len;
                nz = nz * inv;
                nx = nx * inv;
                ny = ny * inv;
            }
            dx = nx, dy = ny, dz = nz;
            dw = std::fma((tw + zero) - jw, 0.1f, dw);
        }
        const Vec4 eye{jx, jy, jz, jw};
        const Vec4 at{dx + jx, dy + jy, dz + jz, dw + jw};
        const Vec4 up{zero, 1.0f, zero, zero};
        Mat4 look;
        gowc::engine::mat_look_at(&look, eye, at, up, zero, &frame);
        // the beam's local matrix: the frame relative to the head joint
        Instance* bi = beam->instance.get();
        Mat4 inv, rel;
        render::mat4_inverse_affine(&inv, &j);
        render::mat4_mul(&rel, &frame, &inv);
        bi->local = rel;
        engine::node_touch(bi);
        // the beam's script object (its first class-4 child) told its new length
        if (void* link = bi->children[engine::child_slot(4)].get()) {
            if (auto* c = static_cast<C4Obj*>(engine::obj_from_link(link)))
                fx::spring_frame_beam(static_cast<fx::Spring*>(c->type_state.get()));
        }
    }
    GazeGather g;
    const Vec4 center = cone_setup(g, creature, frame, g_medusa_cones.gaze_apex, g_medusa_cones.gaze_cos, s.distance);
    cone_freeze(g, pl, center, s.distance, s.freeze_factor);
}

// @gow1 000f14dc  SCR_MedusaHead: in the head's level, the gaze each frame (the first run finds the cones and
// the turn clips); a pressed flash fires once per open; the head's open / flash clip phase and pitch, and the
// head-turn clips weighted by how fast the player turns (+0x1b8 of its anim control)
void scr_medusa_gaze(C4Obj* o) {
    if (!medusa_head_shown()) return;
    push_level(medusa_level());
    void* creature = cmd_handle_obj(o);
    if (!o->release) {
        o->release = medusa_gaze_release;
        medusa_cones_init(creature);
        medusa_head_find_turn_clips();
        g_medusa_cones.flashed = 0;
        const f32 pitch = medusa_aim_pitch();
        u8* ctl = anim_ctl(creature);
        fld<be<u32>>(ctl, 0x28) = 1;
        fld<be<f32>>(ctl, 0x20) = 0.0f;
        fld<be<f32>>(ctl, 0x24) = pitch;
    }
    if (!g_medusa_head) return;   // NB the level stays pushed
    medusa_gaze_update();
    if (u32(g_medusa_cones.flash_pressed)) {
        if (!u32(g_medusa_cones.flashed)) medusa_flash();
        g_medusa_cones.flash_pressed = 0;
    }
    u8* ctl = anim_ctl(creature);
    const MedusaHeadTuning& tune = medusa_head_tuning();
    const f32 at = tune.flash_anim_pos;
    f32 phase = std::fma(f32(g_0052b750), f32(tune.anim_rate), f32(fld<be<f32>>(ctl, 0x20)));
    const f32 was = fld<be<f32>>(ctl, 0x24);
    const f32 flash_at = (at - 0.5f) + (at - 0.5f);
    if (u32(g_medusa_cones.flashed)) {
        // the flash clip from its flash position to the end, then back to the start
        if (!(phase >= flash_at)) phase = flash_at;
        if (phase > 1.0f) {
            phase = -1.0f;
            g_medusa_cones.flashed = 0;
        }
    } else if (phase > flash_at) {
        phase = phase - (flash_at + 1.0f);   // loops before the flash position
    }
    const f32 pitch = medusa_aim_pitch();
    fld<be<f32>>(ctl, 0x20) = phase;
    fld<be<u32>>(ctl, 0x28) = 1;
    fld<be<f32>>(ctl, 0x24) = std::fma(pitch - was, f32(tune.aim_speed), was);
    foe::combat_apply_blend(foe::combat_ctl(ctl));

    const f32 turn = fld<be<f32>>(anim_ctl(creature), 0x1b8);
    f32 w = (std::fabs(turn) - 0.08f) / 0.52f;
    if (w <= 0.0f) w = 0.0f;
    const f32 weight = w < 1.0f ? std::fma(w, 1.25f, 0.25f) : 1.5f;
    if (turn >= 0.08f) {
        player_clip_play(0.0f, s16(g_medusa_turn_clip[0]));
        player_clip_set(weight, -1.0f, s16(g_medusa_turn_clip[1]));
    } else if (turn <= -0.08f) {
        player_clip_set(weight, -1.0f, s16(g_medusa_turn_clip[0]));
        player_clip_play(0.0f, s16(g_medusa_turn_clip[1]));
    } else {
        player_clip_play(0.0f, s16(g_medusa_turn_clip[0]));
        player_clip_play(0.0f, s16(g_medusa_turn_clip[1]));
    }
    engine::ObjClass* world = engine::world_class();
    world->vt->slot_44(world);
}

// @gow1 000f18ac  an eye beam each frame: its direction (towards the creature's target's eye at 12 units, else
// along the creature's -z row) eased from the beam's by the settings' lag, the creatures in its cone that the
// eye can see frozen (the player also gets the settings' freeze move), the beam put at the eye along it;
// nonzero once its length has run out or the creature's current move says so
u32 eye_attack_update(EyeAttack* ea, void* creature) {
    Instance* in = instance_of(creature);
    const s16 joint = s16(ea->joint);
    engine::Model* model = in->model.get();
    if (u64(model->stamp) != u64(engine::g_xform_stamp)) engine::model_update(model, engine::g_xform_stamp);
    Mat4 m = model->world_joints.get()[joint];
    const f32 jx = m.m[12], jy = m.m[13], jz = m.m[14], jw = m.m[15];
    u8* ctl = anim_ctl(creature);
    // NB the beam's handle kind is not checked
    orb::EffectHandle* beam = nullptr;
    {
        HandleEntry* e = handle_entry(ea->beam);
        if (u32(e->handle) == u32(ea->beam)) beam = static_cast<orb::EffectHandle*>(e->obj.get());
    }

    const f32 zero = 0.0f;
    f32 dx, dy, dz, dw;
    void* target = nullptr;
    const u32 th = fld<be<u32>>(ctl, 0x80);
    if (u32(fld<be<u32>>(ctl, 0x84)) != th) target = handle_obj(th);   // +0x84: a target it ignores
    if (target) {
        const f32 h = engine::vcall<f32>(target, 23);
        Instance* t = instance_of(target);
        const f32 tw = f32(t->local.m[15]) + zero, tx = f32(t->local.m[12]) + zero;
        const f32 ty = t->local.m[13], tz = f32(t->local.m[14]) + zero;
        dw = tw - jw;
        dx = tx - jx;
        dy = std::fma(h, 12.0f, ty) - jy;
        dz = tz - jz;
    } else {
        dw = -f32(in->local.m[11]);
        dx = -f32(in->local.m[8]);
        dy = -f32(in->local.m[9]);
        dz = -f32(in->local.m[10]);
    }
    {
        const f32 len = std::sqrt(std::fma(dz, dz, std::fma(dx, dx, dy * dy)));
        if (len != zero) {
            const f32 inv = 1.0f / len;
            dz = dz * inv;
            dx = dx * inv;
            dy = inv * dy;
        }
    }
    const EyeAttackSettings& s = *ea->settings;
    if (beam) {
        // eased from the beam's own -z row
        Instance* bi = beam->instance.get();
        const Mat4* bm = &bi->local;
        if (s16(bi->joint) != -1) {
            if (u64(bi->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(bi, engine::g_xform_stamp);
            bm = &bi->world;
        }
        const f32 lag = s.lag;
        const f32 oy = -f32(bm->m[9]), ox = -f32(bm->m[8]), ow = -f32(bm->m[11]), oz = -f32(bm->m[10]);
        f32 ny = std::fma(dy - oy, lag, oy);
        f32 nx = std::fma(dx - ox, lag, ox);
        f32 nz = std::fma(dz - oz, lag, oz);
        const f32 len = std::sqrt(std::fma(nz, nz, std::fma(nx, nx, ny * ny)));
        if (len != zero) {
            const f32 inv = 1.0f / len;
            nz = nz * inv;
            nx = nx * inv;
            ny = ny * inv;
        }
        dx = nx, dy = ny, dz = nz;
        dw = std::fma(dw - ow, lag, ow);
    }

    GazeGather g;
    g.cone_cos = ea->cone_cos;
    g.from = Vec4{jx, jy, jz, jw};
    g.origin = Vec4{jx, jy, jz, jw};
    g.dir = Vec4{dx, dy, dz, dw};
    const f32 r = f32(s.distance) * 8.0f;
    g.range2 = f32(s.distance) * f32(s.distance) * 256.0f;
    g.count = 0;
    engine::CollQuery& q = engine::g_coll_query;
    q._00 = 0x80000;
    q._10[5] = 0;
    q.flags = 2;
    q.mask = 0;
    q._10[4] = addr_of(&g);
    q._10[0] = 0;
    q._10[2] = 0;
    q._10[3] = 0;
    q.report = gaze_gather_report;
    q._10[1] = addr_of(in);
    const Vec4 center{std::fma(r, dx, jx), std::fma(r, dy, jy), std::fma(dz, r, jz), std::fma(dw, r, jw)};
    gowc::engine::level_touch_bounds(g_00563984.get(), center, f32(ea->settings->distance) * 8.0f);

    auto* hits = static_cast<be<u32>*>(mem::g_mem.scratch.get());   // 0x69dd64
    for (s32 i = 0; i < s16(g.count); ++i) {
        u8* c = ptr<u8>(u32(hits[i]));
        u8* cc = anim_ctl(c);
        if (u32(fld<be<u32>>(cc, 0x4c)) != 0) {
            const s32 frame = render::g_video.frame;
            if (s32(fld<be<s32>>(cc, 0x98)) != frame) {
                fld<be<s32>>(cc, 0x98) = frame;
                gowc::foe::combat_events_update(reinterpret_cast<gowc::foe::CombatCtl*>(cc));
            }
        }
        if (u32(fld<be<u32>>(cc, 0x1ac)) & 2) continue;
        if (::gowc::game::game_var0() != 0) continue;
        Instance* ci = instance_of(c);
        const f32 cx = ci->local.m[12], cw = ci->local.m[15], cz = ci->local.m[14], cy = ci->local.m[13];
        const f32 top = std::fma(engine::vcall<f32>(c, 23), 14.4f, cy);
        if (gaze_line_blocked(g.from, Vec4{cx + zero, top, cz + zero, cw + zero}) != 0) continue;
        foe::actor_set_stun(reinterpret_cast<engine::Actor*>(c), f32(u16(ea->settings->freeze_factor)));
        u8* pl = player();
        if (ptr<u8>(u32(fld<be<u32>>(pl, 4))) == c) fld<be<u16>>(pl, 0x72) = u16(ea->settings->player_freeze_move);
    }

    // the beam's frame: row 2 the beam's -direction, rows 0 / 1 from it and the y axis (the zeros multiplied
    // out as on the PS3), row 3 the eye
    const f32 fx = -dx, fy = -dy, fz = -dz, fw = -dw;
    m.m[3] = zero;
    m.m[7] = zero;
    m.m[8] = fx, m.m[9] = fy, m.m[10] = fz, m.m[11] = fw;
    const f32 r0y = std::fma(fx, zero, -(fz * zero));
    const f32 r0z = fy * zero - fx;
    const f32 r0x = fz - fy * zero;
    m.m[1] = r0y;
    m.m[2] = r0z;
    m.m[0] = r0x;
    m.m[4] = std::fma(r0z, fy, -(r0y * fz));
    m.m[5] = std::fma(fz, r0x, -(r0z * fx));
    m.m[6] = std::fma(r0y, fx, -(fy * r0x));
    Mat4 unused;
    engine::mat4_orthonormalize(&unused, &m);   // NB the result is not used
    if (beam) {
        Instance* bi = beam->instance.get();
        bi->local = m;
        engine::node_touch(bi);
    }

    ea->_18 = f32(ea->_18) + f32(g_0052b750);
    if (f32(ea->settings->length) <= f32(ea->_18)) return 1;
    u8* move = reinterpret_cast<u8*>(foe::combat_target(foe::combat_ctl(ctl)));
    if (!move) return 0;
    return engine::vcall<s32>(reinterpret_cast<u8*>(foe::combat_target(foe::combat_ctl(ctl))), 26) != 0 ? 1u : 0u;
}

// @gow1 000f22b0  SCR_ExplodeDeath: message 0x412 to the creature
void scr_explode_death(C4Obj* o) {
    void* creature = cmd_target(o);
    engine::InstanceEvent msg;
    msg.type = 0x412;
    msg.a = 0;
    msg.b = 0;
    msg.c = 0;
    msg.d = 0;
    // NB a dead creature's handle reads the instance of a null object
    engine::message_post(g_006cffd0[21].get(), instance_of(creature), &msg);
    o->delay = -1;
}

}  // namespace gowc::magic
