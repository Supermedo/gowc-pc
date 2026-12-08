// SuperMedo God of War Collection PC - decompiled GOW1: two move events of the combat controller that make
// objects: event 8 runs a script (a class-4 handle) held by the controller while its window lasts (0xcdb2c),
// event 23 puts the level's "goCamera" on the creature's tie joint, playing the camera clip that looks at the
// creature most from the player's side (0xcf578). Both work with the creature's level set pushed.
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "gow1/foe/combat_ctl.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/anim_swap.h"
#include "gow1/engine/instance.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/model.h"
#include "gow1/engine/name_hash.h"
#include "gow1/game/actor.h"
#include "gow1/game/c4_handle.h"
#include "gow1/game/camera_target.h"
#include "gow1/mem/heap.h"

extern "C" {
extern gowc::be<gowc::u32> g_hero_cam;   // the hero camera (hero_camera.cpp): +8 its node
}

namespace gowc::foe {

using engine::Actor;
using engine::Instance;
using engine::ObjClass;
using engine::ObjHdr;


namespace {

template <typename T>
T& fld(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }

// the level set the creature's instance lives in (class 1's slot 20, its +0x88)
ObjClass* creature_set(Actor* cr) {
    ObjClass* c1 = g_006cffd0[1];
    u8* lvl = static_cast<u8*>(c1->vt->slot_50(c1, cr->instance.get()));
    return ptr<ObjClass>(u32(fld<be<u32>>(lvl, 0x88)));
}

// push the set when it is not the world's current one; returns whether it was pushed
bool push_set(ObjClass* set) {
    ObjClass* world = engine::world_class();
    if (world->vt->slot_48(world) == addr_of(set)) return false;
    ObjClass* c = engine::obj_class_of(&set->hdr);
    c->vt->slot_40(c, &set->hdr);
    return true;
}

void pop_set() {
    ObjClass* world = engine::world_class();
    world->vt->slot_44(world);
}

// a node's world matrix (its local one when it follows no joint)
const be<f32>* node_matrix(engine::WorldNode* n) {
    if (s16(n->joint) == -1) return n->local.m;
    if (u64(n->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(n, engine::g_xform_stamp);
    return n->world.m;
}

}  // namespace

// @gow1 000cdb2c  event 8: the script `hash` (looked up with the creature's set pushed) run by a class-4 handle
// that is given the creature's first live handle (+0x60), the event (+0x64) and its parameter (+0x68),
// activated and held by the controller until the event's window passes
void combat_event_script(CombatCtl* c, u32 hash, const CombatEvent* e, s32 param) {
    void* script = engine::find_hashed(hash);
    {   // TEMP s70: which script a move's event 8 runs (GOWC_HITLOG)
        static const bool lg = std::getenv("GOWC_HITLOG") != nullptr;
        if (lg) {
            static const char* const names[] = {"SCR_TimedPress", "SCR_RepeatPress", "SCR_PlayEffect", "SCR_Sound",
                "SCR_ResetHUD", "SCR_Spawn", "SCR_SendBreakEvent", "SCR_SubTrack", "SCR_ConcussionBurst",
                "SCR_GrowTimer", "SCR_BalanceMeter", "SCR_BalanceMeterRight", "SCR_RegenHealthBar", "SCR_FlashSprite",
                "SCR_Teleport", "SCR_SwitchNavBanks", "SCR_HideAttachments", "SCR_ShowAttachments", "SCR_Commend",
                "SCR_FirstTimeMsg", "SCR_ClearRadius", "SCR_NoPlayerBars", "SCR_GlowEnemyMeter", "SCR_DetachFromWall"};
            const char* nm = "?";
            for (const char* n : names)
                if (engine::name_hash(n, 0) == hash) nm = n;
            Actor* cr = c->creature;
            std::fprintf(stderr, "s70scr lid %d move %d hash %08x %s param %d found %d\n",
                         cr->listener ? s32(s16(engine::vcall<u32>(cr->listener.get(), 3))) : -1, s32(c->move_id), hash, nm,
                         param, script ? 1 : 0);
        }
    }
    if (!script) return;
    const bool pushed = push_set(creature_set(c->creature.get()));
    game::C4HandleDef def;
    game::c4_handle_def_init(&def, 0x1000, 0, 0, 0, script, nullptr, nullptr, 0, 0);
    ObjClass* c4 = g_006cffd0[4];
    ObjHdr* h = c4->vt->create(c4, reinterpret_cast<const engine::ObjDef*>(&def));
    if (def.buf) mem::free_checked(def.buf.get());
    u32 first = 0;
    auto* head = ptr<engine::ObjLink>(u32(fld<be<u32>>(c->creature->instance.get(), 0xf4)));
    if (head) {
        for (engine::ObjLink* l = head->next.get(); l != head; l = l->next.get()) {
            const u32 v = fld<be<u32>>(l, 8);
            if (!(v & 0xe0000000u)) {
                first = v;
                break;
            }
        }
    }
    fld<be<u32>>(h, 0x60) = first;
    fld<be<u32>>(h, 0x64) = addr_of(e);
    fld<be<s32>>(h, 0x68) = param;
    ObjClass* hc = engine::obj_class_of(h);
    hc->vt->activate(hc, h);
    if (pushed) pop_set();
    // held: a 12-byte node (next, prev, object) at the ring's tail
    auto* n = static_cast<engine::ObjLink*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
    engine::ObjLink* ring = &c->held;
    fld<be<u32>>(n, 8) = addr_of(h);
    n->prev = nullptr;
    engine::ObjLink* tail = ring->prev.get();
    n->next = ring;
    ring->prev = n;
    n->prev = tail;
    tail->next = n;
}

// @gow1 000cf578  event 23: the level's "goCamera" (kept in held_def) attached to the creature's tie joint
// (its stance +0xe2), playing the camera clip "<n>" (hashed with the event's hash) whose camera position, seen
// from the creature, points most along the player-camera-to-creature direction. Without the camera, its
// animation or any clip the camera is let go again
void combat_event_camera(CombatCtl* c, const CombatEvent* e) {
    if (c->held_def) return;
    Actor* cr = c->creature;
    Instance* in = cr->instance;
    const bool pushed = push_set(creature_set(cr));
    auto* cam = engine::instance_from_name("goCamera");
    c->held_def = reinterpret_cast<engine::InstanceDef*>(cam);
    if (cam) {
        engine::Model* cm = cam->model.get();
        engine::Obj* anim = cm ? cm->anim.get() : nullptr;
        bool keep = false;
        if (anim) {
            const be<f32>* cp = node_matrix(in);
            const f32 cx = cp[12], cz = cp[14];
            auto* hero = u32(g_hero_cam) ? ptr<engine::WorldNode>(u32(fld<be<u32>>(ptr<u8>(u32(g_hero_cam)), 8)))
                                         : nullptr;
            const be<f32>* hp = node_matrix(hero);
            const f32 dx0 = cx - f32(hp[12]), dz0 = cz - f32(hp[14]);
            f32 dx = dx0, dy = 0.0f, dz = dz0;
            const f32 dl = std::sqrt(std::fmaf(dz0, dz0, std::fmaf(dx0, dx0, 0.0f)));
            if (dl != 0.0f) {
                const f32 inv = 1.0f / dl;
                dz = dz0 * inv;
                dx = dx0 * inv;
                dy = inv * 0.0f;
            }
            game::cam_focus_set(&game::g_cam_focus, c->held_def.get());
            u8* stance = vcall<u8*>(cr, 11);
            engine::Model* m = in->model.get();
            const s16 joint = fld<be<s16>>(stance, 0xe2);
            const s16 parent = m->joints.get()[joint].parent;
            if (u64(m->stamp) != u64(engine::g_xform_stamp)) engine::model_update(m, engine::g_xform_stamp);
            const be<f32>* pw = m->world_joints.get()[parent].m;
            const be<f32>* jl = m->local_joints.get()[joint].m;
            const f32 tz = f32(pw[14]) + f32(jl[14]);
            const f32 tx = f32(pw[12]) + f32(jl[12]);
            const f32 m10 = pw[10], m8 = pw[8], m6 = pw[6], m4 = pw[4], m2 = pw[2], m0 = pw[0];
            u8* record = ptr<u8>(u32(fld<be<u32>>(anim, 0x1c)));
            if (record) {
                s32 best = -1;
                f32 best_dot = -2.0f;
                for (s32 i = 0;; ++i) {
                    char name[32];
                    std::snprintf(name, sizeof name, "%d", i);
                    const s32 clip = engine::anim_record_find_anim(record, engine::name_hash_cased(name, e->hash), 0);
                    if (clip == -1) break;
                    engine::anim_play_clip(anim, u32(clip), nullptr, 0, 1, 0);
                    engine::anim_player_seek(anim, 0.0f);
                    engine::anim_player_update(anim);
                    be<f32> fp[4];
                    game::cam_focus_campos(fp, &game::g_cam_focus);
                    const f32 x = fp[0], y = fp[1], z = fp[2], w = fp[3];
                    const be<f32>* q = node_matrix(in);
                    const f32 vx0 = std::fmaf(tx, w, std::fmaf(m8, z, std::fmaf(m0, x, m4 * y))) - f32(q[12]);
                    const f32 vz0 = std::fmaf(tz, w, std::fmaf(m10, z, std::fmaf(m2, x, m6 * y))) - f32(q[14]);
                    f32 vx = vx0, vy = 0.0f, vz = vz0;
                    const f32 vl = std::sqrt(std::fmaf(vz0, vz0, std::fmaf(vx0, vx0, 0.0f)));
                    if (vl != 0.0f) {
                        const f32 inv = 1.0f / vl;
                        vz = vz0 * inv;
                        vx = vx0 * inv;
                        vy = inv * 0.0f;
                    }
                    const f32 dot = std::fmaf(dz, vz, std::fmaf(dx, vx, dy * vy));
                    if (best_dot < dot) {
                        best_dot = dot;
                        best = clip;
                    }
                }
                if (best != -1) {
                    engine::anim_play_clip(anim, u32(best), nullptr, 0, 1, 0);
                    engine::anim_player_seek(anim, 0.0f);
                    engine::instance_attach(in, reinterpret_cast<engine::Node*>(c->held_def.get()), joint);
                    keep = true;
                }
            }
            if (!keep) game::cam_focus_set(&game::g_cam_focus, nullptr);
        }
        if (!keep) {
            engine::instance_def_release(c->held_def.get());
            c->held_def = nullptr;
        }
    }
    if (pushed) pop_set();
}

}  // namespace gowc::foe
