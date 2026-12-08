// SuperMedo God of War Collection PC - decompiled GOW1: Zeus' Fury ("Thunderbolt") housekeeping (0xfa564-0xfab54):
// and the SCR_ commands (0xfaef0-0xfc120): the bolt and its charge-up glow in Kratos's hand (from the level "WAD_R_Thblt"), the player's thunderbolt
// clips, and the releases of SCR_TriggerThunderbolt / SCR_ChargeThunderbolt / SCR_ShowThunderbolt.
//
// The magic's block (0x5624bc): the bolt, the charge-up, a trigger count, the three 0x2c-byte stages
// (0x5624c8, script_commands.cpp's ThunderboltStage, under /Player/Thunderbolt), seven player clips, the
// charge and show counts, the keep flag.
#include "gow1/foe/actor_util.h"
#include "gow1/foe/combat_ctl.h"
#include "gow1/engine/world_level.h"
#include "gow1/magic/thunderbolt.h"
#include "gow1/magic/magic.h"
#include <cmath>
#include "gow1/engine/c4_object.h"
#include "gow1/engine/instance.h"
#include "gow1/engine/model.h"
#include "gow1/engine/name_hash.h"
#include "gow1/vfs/tweak_template.h"
#include "gow1/engine/level_set.h"
#include "gow1/orb/effect_handle.h"
#include "gow1/orb/arrow.h"
#include "gow1/engine/anim_swap.h"
#include "gow1/game/player.h"
#include "gow1/game/player_aim_b.h"

using gowc::engine::Instance;

extern "C" {
// not decompiled yet
extern gowc::u8 g_005624c8[];                                           // the three stages
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053b614;                  // the ArrowEmitter template
}

namespace gowc::magic {

bep<Instance> g_thunderbolt_bolt;      // @gow1 005624bc @gow2 0058de34 "goBolt"
bep<Instance> g_thunderbolt_charge;    // @gow1 005624c0 "goBoltChargeUp"
u8 g_thunderbolt_triggers;             // @gow1 005624c4
be<s16> g_thunderbolt_clips[7];        // @gow1 0056254c
s8 g_thunderbolt_charging;             // @gow1 0056255a
s8 g_thunderbolt_showing;              // @gow1 0056255b
be<u32> g_thunderbolt_kept;            // @gow1 0056255c
s8 g_thunderbolt_state;                // @gow1 00562560
s8 g_thunderbolt_count;                // @gow1 00562561
be<f32> g_thunderbolt_time;            // @gow1 00562564

namespace {

// the player's animation (its navigation, vtable slot 11, +0xa4)
engine::Obj* player_anim() {
    u8* nav = engine::vcall<u8*>(player_creature(), 11);
    return fld<bep<engine::Obj>>(nav, 0xa4).get();
}

}  // namespace

// @gow1 000fa564  nonzero with the bolt and the charge-up both in the hand
s32 thunderbolt_shown() { return g_thunderbolt_bolt && g_thunderbolt_charge ? 1 : 0; }

// @gow1 000fa594 @gow2 00142a94  (C4Obj::release) of SCR_TriggerThunderbolt
void thunderbolt_trigger_release(engine::C4Obj*) { --g_thunderbolt_triggers; }

// @gow1 000fa64c  a clip of the player's animation played, at `weight` when that is not negative
void thunderbolt_clip_play(s32 clip, f32 weight) {
    if (!player()) return;
    u8* nav = engine::vcall<u8*>(player_creature(), 11);
    if (clip == -1) return;
    engine::Obj* anim = fld<bep<engine::Obj>>(nav, 0xa4).get();
    bep<u8> evals[4];
    if (engine::anim_player_clip_evals(anim, u32(clip), 0, evals, 1) == 0) return;
    if (weight >= 0.0f) foe::anim_player_clip_rate(anim, clip, weight);
    engine::anim_play_clip(anim, u32(clip), nullptr, 0, 1, 0);
}

// @gow1 000fa740  the thunderbolt clips back: the first and the last four played as they are, the second and
// third at weight 0
void thunderbolt_clips_reset() {
    thunderbolt_clip_play(s16(g_thunderbolt_clips[0]), -1.0f);
    thunderbolt_clip_play(s16(g_thunderbolt_clips[1]), 0.0f);
    thunderbolt_clip_play(s16(g_thunderbolt_clips[2]), 0.0f);
    thunderbolt_clip_play(s16(g_thunderbolt_clips[3]), -1.0f);
    thunderbolt_clip_play(s16(g_thunderbolt_clips[4]), -1.0f);
    thunderbolt_clip_play(s16(g_thunderbolt_clips[5]), -1.0f);
    thunderbolt_clip_play(s16(g_thunderbolt_clips[6]), -1.0f);
}

// @gow1 000fa7ec  (C4Obj::release) of SCR_ChargeThunderbolt: the last one puts the clips back
void thunderbolt_charge_release(engine::C4Obj*) {
    if (--g_thunderbolt_charging == 0) thunderbolt_clips_reset();
}

// @gow1 000fa80c  a player clip (started if needed) at `weight`, and at `phase` of its length when that is
// not negative
void thunderbolt_clip_set(s32 clip, f32 weight, f32 phase) {
    // NB the player object is not checked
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

// @gow1 000fa95c  the bolt and the charge-up taken out of the hand
void thunderbolt_remove() {
    if (!thunderbolt_shown()) return;
    engine::instance_def_release(g_thunderbolt_bolt.get());
    engine::instance_def_release(g_thunderbolt_charge.get());
    g_thunderbolt_charge = nullptr;
    g_thunderbolt_bolt = nullptr;
}

// @gow1 000fa9b4  (C4Obj::release) of SCR_ShowThunderbolt: the last one removes the bolt
void thunderbolt_show_release(engine::C4Obj*) {
    if (--g_thunderbolt_showing == 0) thunderbolt_remove();
}

// @gow1 000fa9d4  the magic's level ("WAD_R_Thblt") under the world's current default level
engine::ObjClass* thunderbolt_level() {
    auto* world = static_cast<engine::World*>(static_cast<engine::ClassSet*>(
        static_cast<void*>(engine::world_class())));
    const engine::Bank& bank = world->banks.get()[u32(world->bank)];
    engine::ObjHdr* h = bank.items.get()[u32(world->base_slot)].get();
    auto* base = h ? reinterpret_cast<engine::ObjClass*>(reinterpret_cast<u8*>(h) - 4) : nullptr;
    return reinterpret_cast<engine::ObjClass*>(
        engine::level_class_find(reinterpret_cast<engine::LevelClass*>(base), "WAD_R_Thblt"));
}

// @gow1 000faa50  (unless kept) the bolt and the charge-up spawned in the magic's level
void thunderbolt_spawn() {
    if (u32(g_thunderbolt_kept)) return;
    engine::ObjHdr* h = &thunderbolt_level()->hdr;
    engine::ObjClass* c = engine::obj_class_of(h);
    c->vt->slot_40(c, h);
    g_thunderbolt_bolt = static_cast<Instance*>(engine::instance_from_name("goBolt"));
    g_thunderbolt_charge = static_cast<Instance*>(engine::instance_from_name("goBoltChargeUp"));
    engine::ObjClass* world = engine::world_class();
    world->vt->slot_44(world);
}

// @gow1 000fab14  keeping the magic (a cut scene owns it) removes the bolt and the handles of its level
void thunderbolt_keep(u32 keep) {
    g_thunderbolt_kept = keep;
    if (!keep) return;
    thunderbolt_remove();
    orb::handles_release_level(thunderbolt_level());
}

namespace {

u32 cmd_word(engine::C4Obj* o, u32 off) { return fld<be<u32>>(o, off); }

// the magic's stage now (game::player_item_level(static_cast<game::PlayerCtl*>(static_cast<void*>(player)), 5): 0..2)
const ThunderboltStage& tb_stage() {
    return reinterpret_cast<const ThunderboltStage*>(g_005624c8)[game::player_item_level(static_cast<game::PlayerCtl*>(static_cast<void*>(player())), 5)];
}

// the player's pad (player +8, its +4): +0x28 the buttons held, +0x2c the ones held the frame before
u8* player_pad() { return ptr<u8>(u32(fld<be<u32>>(ptr<u8>(u32(fld<be<u32>>(player(), 8))), 4))); }

}  // namespace

// @gow1 000faef0  SCR_PlaybackThunderbolt: the creature's navigation plays at the stage's playback speed
// (the creature is not checked)
void scr_playback_thunderbolt(engine::C4Obj* o) {
    void* creature = handle_obj(cmd_word(o, 0x60));
    u8* nav = engine::vcall<u8*>(creature, 11);
    foe::stance_rate(nav, tb_stage().playback_speed);
    o->delay = -1;
}

// @gow1 000fafd4  SCR_TriggerThunderbolt (every frame it runs): its first run counts it in (the first one also
// clears the state). Unless the pad is taken (::gowc::game::game_var0), a fresh press of the attack button (0x80) makes it
// a throw (state 3; pressed again while one is queued: two, at most); holding the magic button (0x10) with the
// stage allowing it starts a charge (state 1). A throw queued starts the cast (foe::actor_ctl_set_400), else it is held
// (foe::actor_ctl_clear_400). No delay: it runs on.
void scr_trigger_thunderbolt(engine::C4Obj* o) {
    if (!(u16(o->flags) & 0x4000)) {
        o->flags = 0x4000;
        o->release = thunderbolt_trigger_release;
        if (s8(++g_thunderbolt_triggers) == 1) g_thunderbolt_state = 0;
    }
    u8* pad = player_pad();
    if (::gowc::game::game_var0() == 0) {
        const u32 held = fld<be<u32>>(pad, 0x28);
        if ((held & ~u32(fld<be<u32>>(pad, 0x2c))) & 0x80) {
            if (g_thunderbolt_state == 3) {
                if (!(g_thunderbolt_count > 1)) ++g_thunderbolt_count;
            } else {
                g_thunderbolt_state = 3;
                g_thunderbolt_count = 1;
            }
        }
        if (u32(tb_stage().allow_charging) != 0 && (u32(fld<be<u32>>(pad, 0x28)) & 0x10)) g_thunderbolt_state = 1;
    }
    void* creature = player_creature();
    if (g_thunderbolt_state == 3) foe::actor_ctl_set_400(reinterpret_cast<engine::Actor*>(creature));
    else foe::actor_ctl_clear_400(reinterpret_cast<engine::Actor*>(creature));
}

// @gow1 000fb190  SCR_ThrowThunderbolt: a bolt (an arrow emitter) from the creature at its target. The aim: the
// creature's target object (anim controller +0x80) at its aim point (vtable slot 29) moving with its velocity
// (+0xd8); a target that is only an instance at the joint its model part (class 15, +0xe8 -> +0x34) names,
// standing; none: along the creature's -z. A record reference of 1 throws the stage's own emitter; else the
// state picks it: 2 the second charge, 1 the first (both clear the state), 3 a queued throw (the last one
// clears the state). It costs the emitter's magic.
void scr_throw_thunderbolt(engine::C4Obj* o) {
    void* creature = handle_obj(cmd_word(o, 0x60));   // NB not checked
    const u8* rec = ptr<u8>(cmd_word(o, 0x64));
    const ThunderboltStage& st = tb_stage();
    u8* ctl = engine::vcall<u8*>(creature, 12);
    void* tobj = handle_obj(fld<be<u32>>(ctl, 0x80));
    const engine::Instance* ci = instance_of(creature);
    f32 dx = -f32(ci->local.m[8]), dy = -f32(ci->local.m[9]);
    f32 dz = -f32(ci->local.m[10]), dw = -f32(ci->local.m[11]);
    f32 vx, vy, vz, vw;
    Instance* tinst = nullptr;
    if (tobj) {
        vx = fld<be<f32>>(tobj, 0xd8), vy = fld<be<f32>>(tobj, 0xdc);
        vz = fld<be<f32>>(tobj, 0xe0), vw = fld<be<f32>>(tobj, 0xe4);
        tinst = instance_of(tobj);
        engine::Vec4 aim;   // slot 29 writes through a result pointer (Vec4* out, self, arg)
        reinterpret_cast<void (*)(engine::Vec4*, void*, u32)>(static_cast<bep<void* const>*>(tobj)->get()[29])(&aim, tobj, 1);
        const be<f32>* tp = position(instance_of(tobj));
        dx = f32(aim.x) - f32(tp[0]), dy = f32(aim.y) - f32(tp[1]);
        dz = f32(aim.z) - f32(tp[2]), dw = f32(aim.w) - f32(tp[3]);
    } else {
        vx = vy = vz = vw = 0.0f;
        u8* ctl2 = engine::vcall<u8*>(creature, 12);
        const u32 h = fld<be<u32>>(ctl2, 0x80);
        HandleEntry* e = handle_entry(h);   // NB no kind check here
        if (u32(e->handle) == h) tinst = e->instance.get();
        if (tinst) {
            void* link = tinst->children[engine::child_slot(15)].get();
            engine::Obj* part = link ? engine::obj_from_link(link) : nullptr;
            const u8* def = ptr<u8>(u32(fld<be<u32>>(ptr<u8>(u32(fld<be<u32>>(part, 0xe8))), 0)));
            const s32 joint = s32(u32(fld<be<u32>>(const_cast<u8*>(def), 0x34)));
            engine::Model* model = tinst->model.get();
            engine::Mat4 m;
            if (u64(model->stamp) == u64(engine::g_xform_stamp)) m = model->world_joints.get()[joint];
            else engine::model_joint_world(&m, model, joint);
            const be<f32>* tp = position(tinst);
            dx = f32(m.m[12]) - f32(tp[0]), dy = f32(m.m[13]) - f32(tp[1]);
            dz = f32(m.m[14]) - f32(tp[2]), dw = f32(m.m[15]) - f32(tp[3]);
        }
    }
    f32 drain = st.magic_drain;
    s32 emitter;
    if (u16(fld<be<u16>>(const_cast<u8*>(rec), 0xc)) == 1) {
        emitter = st.arrow_emitter;
    } else if (g_thunderbolt_state == 2) {
        drain = st.charge[1].magic_drain;
        emitter = st.charge[1].arrow_emitter;
        g_thunderbolt_state = 0;
    } else if (g_thunderbolt_state == 3) {
        if (g_thunderbolt_count <= 0) { o->delay = -1; return; }
        emitter = st.arrow_emitter;
        if (--g_thunderbolt_count <= 0) g_thunderbolt_state = 0;
    } else if (g_thunderbolt_state == 1) {
        drain = st.charge[0].magic_drain;
        emitter = st.charge[0].arrow_emitter;
        g_thunderbolt_state = 0;
    } else {
        o->delay = -1;
        return;
    }
    if (emitter != -1 && g_thunderbolt_bolt) {
        void* t = vfs::template_instance(g_0053b614.get(), u16(emitter), true);
        engine::ObjClass* level = thunderbolt_level();
        orb::arrow_emitter_fire(static_cast<orb::ArrowEmitterTemplate*>(t), level, instance_of(creature), tinst, engine::Vec4{dx, dy, dz, dw},
                    engine::Vec4{vx, vy, vz, vw}, s16(g_thunderbolt_bolt->joint));
        game::player_magic_spend(reinterpret_cast<game::PlayerCtl*>(player()), drain);
    }
    o->delay = -1;
}

// @gow1 000fb738  SCR_ShowThunderbolt: (the first one spawns the bolt) the bolt and its charge-up move to the
// player's hand ("LWEAPIH" for a record reference of 1, else "RWEAPIH"), the charge-up put out
void scr_show_thunderbolt(engine::C4Obj* o) {
    o->release = thunderbolt_show_release;
    if (s8(++g_thunderbolt_showing) == 1) thunderbolt_spawn();
    if (thunderbolt_shown()) {
        const u8* rec = ptr<u8>(cmd_word(o, 0x64));
        Instance* pi = instance_of(player_creature());
        const char* name = u16(fld<be<u16>>(const_cast<u8*>(rec), 0xc)) == 1 ? "LWEAPIH" : "RWEAPIH";
        const s32 j = engine::model_find_joint(pi->model.get(), engine::name_hash(name, 0));
        Instance* bolt = g_thunderbolt_bolt.get();
        if (s16(bolt->joint) != j) {
            if (s16(bolt->joint) != -1) {
                engine::instance_detach(pi, bolt);
                engine::instance_detach(pi, g_thunderbolt_charge.get());
            }
            engine::instance_attach(pi, g_thunderbolt_bolt.get(), s16(j));
            engine::instance_attach(pi, g_thunderbolt_charge.get(), s16(j));
            engine::ObjClass* c = engine::obj_class_of(g_thunderbolt_charge.get());
            c->vt->deactivate(c, g_thunderbolt_charge.get());
        }
    }
    o->delay = -1;
}

// @gow1 000fb8c8  the player's seven thunderbolt clips looked up by name
void thunderbolt_find_clips() {
    void* clips = fld<bep<u8>>(instance_of(player_creature())->model->anim.get(), 0x1c).get();
    static const char* const kNames[7] = {"boltLoop",       "boltTurnLeft",       "boltTurnRight",
                                          "boltCharge",     "boltChargeIdle",     "boltChargeTurnLeft",
                                          "boltChargeTurnRight"};
    for (int i = 0; i < 7; ++i) g_thunderbolt_clips[i] = s16(engine::anim_record_find_anim(static_cast<u8*>(clips), engine::name_hash(kNames[i], 0), 0));
}

// @gow1 000fba2c  SCR_ChargeThunderbolt (every frame, with the bolt shown): its first run counts it in (the
// first one finds the clips) and restarts the charge time. A queued throw (state 3) plays the navigation at the
// stage's playback speed, puts the clips back and ends; idle (state 0) stops the navigation. Charging (1, 2):
// the charge time runs up to the stage's (the navigation goes at that fraction of the record's speed /65535
// and stops otherwise), the charge-up glow lit and played to it (once full, its last second loops) with the
// "boltCharge" clip at the fraction; letting go of the magic button picks the throw (a queued one below the
// first charge's threshold, the first charge below the second's, else the second), plays the navigation,
// puts the clips back and ends. While it runs the turn clips follow the creature's turning (+0x1b8: 0.08 dead
// zone, weight 0.25..1.5 over the next 0.52): idle the plain ones with "boltLoop", charging the charge ones
// with "boltChargeIdle" once full.
void scr_charge_thunderbolt(engine::C4Obj* o) {
    if (!thunderbolt_shown()) return;
    void* creature = handle_obj(cmd_word(o, 0x60));   // NB not checked
    u8* nav = engine::vcall<u8*>(creature, 11);
    if (!(u16(o->flags) & 0x4000)) {
        o->flags = 0x4000;
        o->release = thunderbolt_charge_release;
        g_thunderbolt_time = 0.0f;
        if (s8(++g_thunderbolt_charging) == 1) thunderbolt_find_clips();
    }
    const u8* rec = ptr<u8>(cmd_word(o, 0x64));
    const ThunderboltStage& st = tb_stage();
    const s8 state = g_thunderbolt_state;
    bool idle = false, full = false;
    if (state == 3) {
        foe::stance_rate(nav, st.playback_speed);
        thunderbolt_clips_reset();
        o->delay = -1;
        return;
    }
    if (state == 0) {
        foe::stance_rate(nav, 0.0f);
        idle = true;
    } else if (state == 1 || state == 2) {
        const f32 t = f32(g_0052b750) + f32(g_thunderbolt_time);
        g_thunderbolt_time = t;
        f32 frac = t / f32(st.charge_time);
        if (frac <= 0.0f) frac = 0.0f;
        if (!(frac < 1.0f)) frac = 1.0f;
        const f32 speed = f32(u32(u16(fld<be<u16>>(const_cast<u8*>(rec), 0xa))));
        foe::stance_seek(nav, frac * (speed / 65535.0f));
        foe::stance_rate(nav, 0.0f);
        Instance* glow = g_thunderbolt_charge.get();
        if (!(u16(glow->state) & 4)) {
            engine::ObjClass* c = engine::obj_class_of(glow);
            c->vt->activate(c, glow);
            glow = g_thunderbolt_charge.get();
        }
        engine::Obj* anim = glow->model->anim.get();
        fld<be<f32>>(anim, 0x3c) = 0.0f;
        if (!(frac < 1.0f)) {
            f32 over = f32(g_thunderbolt_time) - f32(st.charge_time);
            if (over >= 1.0f) {
                over = 0.0f;
                g_thunderbolt_time = st.charge_time;
            }
            full = true;
            const f32 len = engine::anim_player_length(anim);
            engine::anim_player_seek(anim, over + (len - 1.0f));
        } else {
            const f32 len = engine::anim_player_length(anim);
            engine::anim_player_seek(anim, frac * (len - 1.0f));
            thunderbolt_clip_set(s16(g_thunderbolt_clips[3]), 0.0f, frac);
        }
        if (::gowc::game::game_var0() == 0 && !(u32(fld<be<u32>>(player_pad(), 0x28)) & 0x10)) {
            // let go
            if (f32(st.charge[0].threshold) > frac) {
                g_thunderbolt_state = 3;
                g_thunderbolt_count = 1;
            } else if (!(f32(st.charge[1].threshold) <= frac)) {
                g_thunderbolt_state = 1;
            } else {
                g_thunderbolt_state = 2;
            }
            foe::stance_rate(nav, st.playback_speed);
            thunderbolt_clips_reset();
            o->delay = -1;
            return;
        }
    }

    // the turn clips
    const auto clip = [](int i) { return s32(s16(g_thunderbolt_clips[i])); };
    const f32 turn = fld<be<f32>>(engine::vcall<u8*>(creature, 12), 0x1b8);
    f32 k = (std::fabs(turn) - 0.08f) / 0.52f;
    f32 weight;
    if (!(k <= 0.0f)) weight = k < 1.0f ? std::fma(k, 1.25f, 0.25f) : 1.5f;
    else weight = std::fma(0.0f, 1.25f, 0.25f);
    if (turn >= 0.08f) {
        if (idle) {
            thunderbolt_clip_play(clip(1), 0.0f);
            thunderbolt_clip_set(clip(2), weight, -1.0f);
            thunderbolt_clip_play(clip(5), 0.0f);
            thunderbolt_clip_play(clip(6), 0.0f);
        } else {
            thunderbolt_clip_play(clip(1), 0.0f);
            thunderbolt_clip_play(clip(2), 0.0f);
            thunderbolt_clip_play(clip(5), 0.0f);
            thunderbolt_clip_set(clip(6), weight, -1.0f);
        }
    } else if (turn <= -0.08f) {
        if (idle) {
            thunderbolt_clip_set(clip(1), weight, -1.0f);
            thunderbolt_clip_play(clip(2), 0.0f);
            thunderbolt_clip_play(clip(5), 0.0f);
            thunderbolt_clip_play(clip(6), 0.0f);
        } else {
            thunderbolt_clip_play(clip(1), 0.0f);
            thunderbolt_clip_play(clip(2), 0.0f);
            thunderbolt_clip_set(clip(5), weight, -1.0f);
            thunderbolt_clip_play(clip(6), 0.0f);
        }
    } else {
        // facing still
        thunderbolt_clip_play(clip(1), 0.0f);
        thunderbolt_clip_play(clip(2), 0.0f);
        if (idle) {
            thunderbolt_clip_set(clip(0), 1.0f, -1.0f);
            thunderbolt_clip_play(clip(4), -1.0f);
        } else if (full) {
            thunderbolt_clip_play(clip(0), -1.0f);
            thunderbolt_clip_set(clip(4), 1.0f, -1.0f);
        }
        return;
    }
    thunderbolt_clip_play(clip(0), -1.0f);
    thunderbolt_clip_play(clip(4), -1.0f);
}

}  // namespace gowc::magic
