// SuperMedo God of War Collection PC - decompiled GOW1: Poseidon's Rage ("Lightning"), see lightning.h.
#include <bit>
#include <cmath>

#include "gow1/game/game_object.h"
#include "gow1/foe/actor_util.h"
#include "gow1/foe/combat_ctl.h"
#include "gow1/foe/ai_brain.h"
#include "gow1/engine/world_level.h"
#include "gow1/magic/lightning.h"
#include "gow1/magic/magic.h"
#include "gow1/core/quat.h"
#include "gow1/core/trig.h"
#include "gow1/engine/c4_object.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/model.h"
#include "gow1/engine/model_obj.h"
#include "gow1/engine/name_hash.h"
#include "gow1/engine/util_rng.h"
#include "gow1/game/actor.h"
#include "gow1/game/light_target.h"
#include "gow1/game/lightning.h"
#include "gow1/game/sub_track.h"
#include "gow1/render/view.h"
#include "gow1/render/video.h"
#include "gow1/vfs/tweak_template.h"
#include "gow1/engine/instance.h"
#include "gow1/game/player.h"
#include "gow1/game/player_aim_b.h"

using gowc::engine::Vec4;
using gowc::engine::Mat4;

extern "C" {
// not decompiled yet
extern gowc::u8 g_0050e898[0x2c];                                 // the Lightning settings (data)
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053a6b0;           // the Fog template (game_templates.cpp)
}

namespace gowc::game {
u8* level_perm_or_innermost();   // 0x36de8 level_loader.cpp
}

namespace gowc::magic {

using engine::Instance;

LightningBeam g_lightning_beams[5];        // @gow1 00561fc8
LightningStrikes g_lightning_strikes;      // @gow1 00562004
LightningRun g_lightning_run;              // @gow1 005620d4

namespace {

game::SubTrackState& state() { return game::g_sub_track_state; }
bep<Instance>& main_bolt() { return fld<bep<Instance>>(&game::g_sub_track_state, 0); }
be<u32>& cancel() { return fld<be<u32>>(&game::g_sub_track_ranges, 0); }
const LightningStage& stage_settings(u32 stage) {
    static_assert(sizeof(LightningStage) == sizeof(game::SubTrackParams));
    return reinterpret_cast<const LightningStage&>(game::g_sub_track_params[stage]);
}
const LightningTuning& tuning() { return *reinterpret_cast<const LightningTuning*>(g_0050e898); }

const Vec4 k_white = {1.0f, 1.0f, 1.0f, 1.0f};
// the PS3's pi (0x40490fd8, a few ulps under the float nearest pi)
const f32 k_pi = std::bit_cast<f32>(0x40490fd8u);

void push_level(engine::ObjClass* level) {
    engine::ObjHdr* h = &level->hdr;
    engine::ObjClass* c = engine::obj_class_of(h);
    c->vt->slot_40(c, h);
}
void pop_level() {
    engine::ObjClass* world = engine::world_class();
    world->vt->slot_44(world);
}

}  // namespace

// @gow1 000e9d9c @gow2-twin 00115ea0
bool lightning_active() { return main_bolt() != nullptr; }

// @gow1 000e9eac  the flash: `time` seconds between filters `on` (at a flash) and `off`, `rate` flashes a
// second; with a fog template the flash lights that fog's colour (the light target is made if missing)
void lightning_flash_start(s16 fog, s16 on, s16 off, s16 rate, f32 time) {
    if (!game::light_target()) game::light_target_create(game::level_perm_or_innermost());
    game::SubTrackState& s = state();
    if (fog != -1) {
        u8* t = reinterpret_cast<u8*>(vfs::template_instance(g_0053a6b0.get(), u16(fog), true));
        const Vec4 colour = fld<Vec4>(t, 0x14);
        game::light_set_colour(reinterpret_cast<game::LightSet*>(&s.vectors), colour, u32(fld<be<s32>>(t, 0x4c)),
                               fld<be<u32>>(t, 0x44), s16(fld<be<s16>>(t, 0x48)));
    }
    s.flash_left = time;
    s.flash_rate = rate;
    s.flash_on = on;
    s.flash_off = off;
    s.flash_light = fog;
    s.flash_time = 0.0f;
}

// @gow1 000e9fd4  a bolt on a plain object (no creature): a damage message (0x40f) to its instance on each
// hit; the previous target's tint is taken off when the bolt moves on
void lightning_beam_hit_object(LightningBeam* b, Instance* in, u32 handle, f32 damage) {
    const u32 old = b->target;
    if (old != handle) {
        if (void* o = handle_obj(old)) foe::instance_tint_models(instance_of(o), k_white);
    }
    b->target = handle;
    b->timer = f32(b->timer) - f32(g_0052b750);
    if (!(f32(b->timer) <= 0.0f)) return;

    const LightningTuning& tune = tuning();
    engine::InstanceEvent msg;
    msg.type = 0x40f;
    msg.a = u32(s32(s64(damage / f32(s16(tune.damage_freq)))));
    msg.b = 0;
    msg.c = 0;
    msg.d = 0;
    engine::message_post(g_006cffd0[21].get(), in, &msg);
    b->timer = f32(b->timer) + 1.0f / f32(s16(tune.damage_freq));
}

// @gow1 000ea1ac @gow2-open 00116118
void lightning_beam_free(LightningBeam* b) {
    if (b->bolt) engine::instance_def_release(b->bolt.get());
    b->bolt = nullptr;
}

// @gow1 000ea1f4  every bolt, strike, the main bolt and the sphere removed; the targets' tints taken off
void lightning_stop() {
    for (LightningBeam& b : g_lightning_beams) {
        if (u32 h = b.target) {
            if (void* o = handle_obj(h)) foe::instance_tint_models(instance_of(o), k_white);
            b.target = 0;
        }
        lightning_beam_free(&b);
    }
    for (bep<Instance>& s : g_lightning_strikes.strike) {
        if (s) {
            engine::instance_def_release(s.get());
            s = nullptr;
        }
    }
    if (main_bolt()) {
        engine::instance_def_release(main_bolt().get());
        main_bolt() = nullptr;
    }
    if (g_lightning_strikes.radius) {
        engine::instance_def_release(g_lightning_strikes.radius.get());
        g_lightning_strikes.radius = nullptr;
    }
}

// @gow1 000ea394  while set, SCR_Lightning ends at once; setting it stops the running one
void lightning_set_cancel(u32 on) {
    cancel() = on;
    if (on) lightning_stop();
}

// @gow1 000ea3a8  the lightning's level ("WAD_R_Lghtn") under the world's current default level
engine::ObjClass* lightning_level() {
    auto* world = static_cast<engine::World*>(static_cast<engine::ClassSet*>(
        static_cast<void*>(engine::world_class())));
    const engine::Bank& bank = world->banks.get()[u32(world->bank)];
    engine::ObjHdr* h = bank.items.get()[u32(world->base_slot)].get();
    auto* base = h ? reinterpret_cast<engine::ObjClass*>(reinterpret_cast<u8*>(h) - 4) : nullptr;
    return reinterpret_cast<engine::ObjClass*>(
        engine::level_class_find(reinterpret_cast<engine::LevelClass*>(base), "WAD_R_Lghtn"));
}

// @gow1 000ea424  bolt i, its "goLightningSingleBolt" spawned (in the lightning's level) on first use
LightningBeam* lightning_beam(u32 i) {
    LightningBeam* b = &g_lightning_beams[i];
    if (b->bolt) return b;
    push_level(lightning_level());
    b->bolt = static_cast<Instance*>(engine::instance_from_name("goLightningSingleBolt"));
    pop_level();
    return b;
}

// @gow1 000eac64  (C4Obj::release) the last SCR_Lightning gone: the flash filter back, everything removed,
// the player's tint off
void lightning_release(engine::C4Obj* o) {
    g_lightning_run.users = s32(g_lightning_run.users) - 1;
    if (s32(g_lightning_run.users) != 0) return;
    if (gowc::addr_of(gowc::game::g_game_statics.game.get())) game::prompt_set(4, -1);
    if (u32(fld<be<u16>>(reinterpret_cast<gowc::u8*>(gowc::engine::c4_obj_parent_level(reinterpret_cast<gowc::engine::ObjHdr*>(o))), 8)) & 2) return;
    lightning_stop();
    if (!player()) return;
    u8* creature = player_creature();
    foe::actor_ctl_clear_400(reinterpret_cast<engine::Actor*>(creature));
    foe::instance_tint_models(instance_of(creature), k_white);
}

// @gow1 000ead48  a bolt on a creature: tinted while targeted, hit `damage_freq` times a second (the hit
// sound, a hit reaction, a knock-back away from the player: the ground or the air impulse)
void lightning_beam_hit_creature(LightningBeam* b, void* target, u32 handle, f32 damage) {
    const u32 stage = game::player_item_level(static_cast<game::PlayerCtl*>(static_cast<void*>(player())), 3);
    if (u32(b->target) != handle) {
        if (void* o = handle_obj(b->target)) foe::instance_tint_models(instance_of(o), k_white);
        const LightningStage& st = stage_settings(stage);
        foe::instance_tint_models(instance_of(target), Vec4{st.tint[0], st.tint[1], st.tint[2], 1.0f});
    }
    b->target = handle;
    b->timer = f32(b->timer) - f32(g_0052b750);
    if (!(f32(b->timer) <= 0.0f)) return;

    const LightningTuning& tune = tuning();
    u8* anim = engine::vcall<u8*>(target, 12);
    if (fld<be<u32>>(anim, 0x4c) != 0u && u32(fld<be<u32>>(anim, 0x98)) != u32(render::g_video.frame)) {
        fld<be<u32>>(anim, 0x98) = u32(render::g_video.frame);
        gowc::foe::combat_events_update(reinterpret_cast<gowc::foe::CombatCtl*>(anim));
    }
    if (!(u32(fld<be<u32>>(anim, 0x1ac)) & 2) && ::gowc::game::game_var0() == 0) {
        gowc::foe::player_hit_count(player());
        foe::actor_play_sound_named(reinterpret_cast<engine::Actor*>(target), tune.hit_sound);
        gowc::foe::combat_hit(gowc::foe::combat_ctl(anim), damage / f32(s16(tune.damage_freq)), s32(tune.hit_context), -1, -1,
                    Vec4{0.0f, 0.0f, 0.0f, 0.0f}, 1, 0);
        const be<f32>* t = position(instance_of(target));
        const be<f32>* p = position(instance_of(player_creature()));
        f32 dy = f32(t[1]) - f32(p[1]);
        f32 dx = f32(t[0]) - f32(p[0]);
        f32 dz = f32(t[2]) - f32(p[2]);
        const f32 dw = f32(t[3]) - f32(p[3]);
        const f32 len = std::sqrt(std::fma(dz, dz, std::fma(dx, dx, dy * dy)));
        if (len != 0.0f) {
            const f32 inv = 1.0f / len;
            dz *= inv;
            dx *= inv;
            dy *= inv;
        }
        // on the ground (state bits 0..1) the ground impulse, else the air one
        const game::SubTrackRanges& r = game::g_sub_track_ranges;
        if (u32(fld<be<u32>>(target, 0x160)) & 3) foe::combat_push_apply(foe::combat_ctl(anim), Vec4{dx, dy, dz, dw}, r.range_a);
        else foe::combat_push_apply(foe::combat_ctl(anim), Vec4{dx, dy, dz, dw}, r.range_b);
    }
    b->timer = f32(b->timer) + 1.0f / f32(s16(tune.damage_freq));
}

// @gow1 000eb118  a bolt drawn from 56 above the player to its target: the bolt sits at that point, its
// "sourceJoint" and "targetJoint" turned along the line and the target joint moved onto the target
void lightning_beam_update(LightningBeam* b) {
    Instance* bolt = b->bolt.get();
    if (!bolt) return;
    const s32 src = engine::model_find_joint(bolt->model.get(), engine::name_hash("sourceJoint", 0));
    const s32 dst = engine::model_find_joint(b->bolt->model.get(), engine::name_hash("targetJoint", 0));
    bolt = b->bolt.get();
    const be<f32>* p = position(instance_of(player_creature()));
    const f32 ow = f32(p[3]) + 0.0f;
    const f32 ox = f32(p[0]) + 0.0f;
    const f32 oy = f32(p[1]) + 56.0f;
    const f32 oz = f32(p[2]) + 0.0f;
    set_identity_at(bolt, ox, oy, oz, ow);
    engine::node_touch(bolt);

    void* target = handle_obj(b->target);
    if (!target) return;
    const be<f32>* t = position(instance_of(target));
    f32 ny = f32(t[1]) - oy;
    f32 nx = f32(t[0]) - ox;
    f32 nz = f32(t[2]) - oz;
    const f32 len = std::sqrt(std::fma(nz, nz, std::fma(nx, nx, ny * ny)));
    if (len != 0.0f) {
        const f32 inv = 1.0f / len;
        nz *= inv;
        nx *= inv;
        ny *= inv;
    }
    // rows: side = forward x (0, 0, 1), forward, forward x side; the row orthonormalized by 0x1cc4f0 is
    // not used (the joints take the rows as built)
    Mat4 m;
    be<f32>* r = m.m;
    r[0] = ny - nz * 0.0f;
    r[1] = nz * 0.0f - nx;
    r[2] = std::fma(nx, 0.0f, -(ny * 0.0f));
    r[3] = 0.0f;
    r[4] = nx, r[5] = ny, r[6] = nz, r[7] = f32(t[3]) - ow;
    r[8] = std::fma(f32(r[2]), ny, -(f32(r[1]) * nz));
    r[9] = std::fma(f32(r[0]), nz, -(f32(r[2]) * nx));
    r[10] = std::fma(f32(r[1]), nx, -(f32(r[0]) * ny));
    r[11] = 0.0f;
    r[12] = 0.0f, r[13] = 0.0f, r[14] = 0.0f, r[15] = 1.0f;
    Mat4 unused;
    gowc::engine::mat4_orthonormalize(&unused, &m);

    Mat4* joints = b->bolt->model->local_joints.get();
    joints[src] = m;
    joints[dst] = m;
    const be<f32>* tp = position(instance_of(target));
    joints[dst].m[12] = f32(tp[0]) - ox;
    joints[dst].m[13] = f32(tp[1]) - oy;
    joints[dst].m[14] = f32(tp[2]) - oz;
    joints[dst].m[15] = 1.0f;

    // the bolt's model (its class 15 part): the first mesh's length parameter 1600
    u8* part = nullptr;
    if (void* link = b->bolt->children[engine::child_slot(15)].get())
        part = reinterpret_cast<u8*>(engine::obj_from_link(link));
    u8* mesh = ptr<u8>(u32(*ptr<be<u32>>(u32(fld<be<u32>>(part, 0xe8)))));
    u8* params = part + 0x124;
    if (u32(fld<be<u32>>(mesh, 0x20)) & 0x10) params = mesh + (u32(fld<be<u32>>(mesh, 8)) + 5) * 4 + 0x3c;
    fld<be<f32>>(params, 4) = 1600.0f;
    engine::g_xform_stamp = u64(engine::g_xform_stamp) + 1;
    b->bolt->model->stamp = 0;
}

// @gow1 000eb644  SCR_Lightning, run each frame while the magic lasts
void scr_lightning(engine::C4Obj* o) {
    u8* pl = player();
    u8* creature = player_creature();
    auto* actor = reinterpret_cast<engine::Actor*>(creature);
    if (u32(cancel()) != 0) {
        foe::actor_ctl_set_400(reinterpret_cast<engine::Actor*>(creature));
        o->delay = -1;
        return;
    }
    engine::ObjClass* level = lightning_level();
    const u32 stage = game::player_item_level(static_cast<game::PlayerCtl*>(static_cast<void*>(pl)), 3);
    const LightningStage& st = stage_settings(stage);
    LightningRun& run = g_lightning_run;

    // the first run of this object; the first object starts it all
    if (!(u32(o->flags) & 0x4000)) {
        o->flags = 0x4000;
        o->release = lightning_release;
        run.users = s32(run.users) + 1;
        if (s32(run.users) == 1) {
            push_level(level);
            main_bolt() = static_cast<Instance*>(engine::instance_from_name("goLightningAttackMain"));
            g_lightning_strikes.radius = static_cast<Instance*>(engine::instance_from_name("goLightningRadius"));
            pop_level();
            for (LightningBeam& b : g_lightning_beams) {
                b.timer = 0.0f;
                b.bolt = nullptr;
                b.target = 0;
            }
            run.strike_timer = 1.0f;
            run.next_strike = 0;
            for (bep<Instance>& s : g_lightning_strikes.strike) s = nullptr;
            run.mash = 0.0f;
            run.time = 0.0f;
            run.radius_scale = 1.0f;
            game::player_magic_spend(reinterpret_cast<game::PlayerCtl*>(pl), st.magic_drain);
            foe::instance_tint_models(instance_of(creature), Vec4{st.tint[0], st.tint[1], st.tint[2], 1.0f});
            lightning_flash_start(st.fog_template, st.bright_filter, st.dark_filter, st.flash_freq, 0.0f);
        }
    }
    if (!lightning_active()) {
        foe::actor_ctl_set_400(reinterpret_cast<engine::Actor*>(creature));
        return;
    }
    game::sub_track_flash_update();

    // the mashometer: drains, a press (button 0x20 just down) adds one
    const f32 step = g_0052b750;
    if (u32(st.allow_mashing) != 0) {
        if (gowc::addr_of(gowc::game::g_game_statics.game.get())) game::prompt_set(4, 10);
        f32 m = f32(run.mash) - step * f32(st.mashometer_drain);
        run.mash = m;
        if (m <= 0.0f) m = 0.0f;
        if (!(m < f32(st.mashometer_max))) m = st.mashometer_max;
        run.mash = m;
        u8* input = ptr<u8>(u32(fld<be<u32>>(ptr<u8>(u32(fld<be<u32>>(pl, 8))), 4)));
        if (u32(fld<be<u32>>(input, 0x28)) & ~u32(fld<be<u32>>(input, 0x2c)) & 0x20) run.mash = m + 1.0f;
    }
    const f32 mash = f32(run.mash) / f32(st.mashometer_max);
    const f32 damage = std::fma(mash, f32(st.mash_damage_scale) - 1.0f, 1.0f) * f32(st.damage_per_second);
    const f32 reach = std::fma(mash, f32(st.mash_reach_scale) - 1.0f, 1.0f) * f32(st.reach);

    Instance* self = instance_of(creature);
    const f32 px = position(self)[0], py = position(self)[1], pz = position(self)[2], pw = position(self)[3];
    if (Instance* bolt = main_bolt().get()) {
        set_identity_at(bolt, px, py, pz, pw);
        engine::node_touch(bolt);
    }

    // a strike falls somewhere in the reach (nearer the middle more often) every so often
    const LightningTuning& tune = tuning();
    run.strike_timer = f32(run.strike_timer) - mash * step * f32(s16(tune.from_above_bolt_freq));
    if (f32(run.strike_timer) <= 0.0f) {
        bep<Instance>& slot = g_lightning_strikes.strike[s16(run.next_strike)];
        if (slot) {
            engine::instance_def_release(slot.get());
            slot = nullptr;
        }
        slot = static_cast<Instance*>(engine::instance_from_name("goStrikeGrp"));
        if (Instance* s = slot.get()) {
            const f32 u = engine::rng_next(&engine::g_rng);
            const f32 uu = u * u;
            f32 angle = engine::rng_next(&engine::g_rng) * k_pi;
            angle = angle + angle;
            const f32 dist = reach * (1.0f - uu) * 16.0f;
            const f32 c = math::sin_cos(angle, 1);
            const f32 sn = math::sin_cos(angle, 0);
            set_identity_at(s, std::fma(dist, c, px), py + 0.0f, std::fma(dist, sn, pz), pw + 0.0f);
            engine::node_touch(s);
        }
        run.strike_timer = 1.0f;
        run.next_strike = s16(s16(run.next_strike) + 1);
        if (s16(run.next_strike) > 3) run.next_strike = 0;
    }

    // facing: with "Allow Movement" and on the ground he turns towards the stick (more than half pushed)
    // and drifts with it; then he spins faster the fuller the mashometer
    Mat4 m = actor->xf;
    be<f32>* r = m.m;
    if (u32(game::g_sub_track_ranges.allow_movement) != 0 && (u32(actor->state) & 3)) {
        u8* input = ptr<u8>(u32(fld<be<u32>>(pl, 8)));
        const f32 push = fld<be<f32>>(input, 0xfc);
        const f32 iz = fld<be<f32>>(input, 0xf8);
        const f32 iy = fld<be<f32>>(input, 0xf4);
        const f32 ix = fld<be<f32>>(input, 0xf0);
        if (push > 0.5f) {
            r[8] = -ix, r[9] = -iy, r[10] = -iz, r[11] = -0.0f;
        }
        const f32 fx = r[8], fy = r[9], fz = r[10];
        r[4] = 0.0f, r[5] = 1.0f, r[6] = 0.0f, r[7] = 0.0f;
        // side = up x forward
        f32 sy = std::fma(fx, 0.0f, -(fz * 0.0f));
        f32 sx = fz - fy * 0.0f;
        f32 sz = fy * 0.0f - fx;
        const f32 len = std::sqrt(std::fma(sz, sz, std::fma(sx, sx, sy * sy)));
        if (len != 0.0f) {
            const f32 inv = 1.0f / len;
            sz *= inv;
            sx *= inv;
            sy *= inv;
        }
        r[0] = sx, r[1] = sy, r[2] = sz, r[3] = 0.0f;
        const f32 speed = tune.movement_speed;
        r[15] = f32(r[15]) + 0.0f;
        r[14] = std::fma(speed * iz * 16.0f * push, step, f32(r[14]));
        r[12] = std::fma(speed * ix * 16.0f * push, step, f32(r[12]));
        r[13] = std::fma(speed * iy * 16.0f * push, step, f32(r[13]));

        // ease the actor's rotation towards it: a tenth of the way per 1/60 s at full speed
        f32 rate = engine::vcall<f32>(creature, 25);
        rate = std::fma(rate, 0.25f, 0.75f) * f32(actor->_158);
        const f32 k = step * rate / 0.0166666675f;
        f32 t;
        if (k <= 0.0f) t = 0.0f * 0.1f;
        else if (k < 1.0f) t = k * 0.1f;
        else t = 0.1f;
        be<f32> want[4], now[4], q[4];
        math::mat3_to_quat(want, r);
        math::mat3_to_quat(now, actor->xf.m);
        math::quat_slerp(t, 0.0f, q, now, want);
        f32 x = q[0], y = q[1], z = q[2], w = q[3];
        const f32 ql = std::sqrt(std::fma(w, w, std::fma(z, z, std::fma(x, x, y * y))));
        if (ql != 0.0f) {
            y = y / ql;
            z = z / ql;
            w = w / ql;
            x = x / ql;
        }
        const f32 z2 = z + z, y2 = y + y, x2 = x + x;
        const f32 zz = z * z2, yy = y * y2, xx = x * x2, wz = w * z2, xz = x * z2, wx = w * x2;
        const f32 yz = y * z2, wy = w * y2, xy = x * y2;
        r[0] = 1.0f - (zz + yy), r[1] = wz + xy, r[2] = xz - wy, r[3] = 0.0f;
        r[4] = xy - wz, r[5] = 1.0f - (zz + xx), r[6] = yz + wx, r[7] = 0.0f;
        r[8] = xz + wy, r[9] = yz - wx, r[10] = 1.0f - (yy + xx), r[11] = 0.0f;
    } else {
        fld<be<u32>>(engine::vcall<u8*>(creature, 12), 0x30) = 0;
    }
    const f32 yaw = f32(tune.mash_max_spin) / 180.0f * k_pi * mash * step;
    Mat4 spin, out;
    engine::mat_from_angles(0.0f, yaw, 0.0f, &spin);
    render::mat4_mul(&out, &spin, &m);
    actor->xf = out;

    // up to five targets in reach get a bolt each; the bolts left over are taken down
    const s32 count = game::player_find_around(reinterpret_cast<game::PlayerCtl*>(pl), reach, 0x100002, nullptr);
    u32 used = 0;
    for (s32 i = 0; i < count;) {
        be<u32> h;
        game::player_found(&h, reinterpret_cast<game::PlayerCtl*>(pl), i);
        Instance* in = nullptr;
        HandleEntry* e = handle_entry(h);
        if (u32(e->handle) == u32(h)) in = e->instance.get();
        void* obj = handle_obj(h);
        f32 x, z, radius;
        if (obj) {
            Vec4 at;
            auto where = reinterpret_cast<void (*)(Vec4*, void*, u32)>(
                static_cast<bep<void* const>*>(obj)->get()[29]);
            where(&at, obj, 0);
            z = at.z;
            x = at.x;
            radius = engine::vcall<f32>(obj, 24);
        } else {
            Mat4 mm;
            engine::instance_model_matrix(&mm, in);
            z = mm.m[14];
            x = mm.m[12];
            radius = 0.0f;
        }
        const f32 lim = (radius + reach) * 16.0f;
        const f32 dx = x - f32(position(self)[0]);
        const f32 dz = z - f32(position(self)[2]);
        const f32 dist = std::sqrt(std::fma(dz, dz, std::fma(dx, dx, 0.0f)));
        if (!(lim <= dist)) {
            if (!obj || engine::vcall<u32>(obj, 12) == 0) {
                lightning_beam_hit_object(lightning_beam(used++), in, h, damage);
            } else if (engine::vcall<u32>(obj, 30) == 0) {
                lightning_beam_hit_creature(lightning_beam(used++), obj, h, damage);
            }
        }
        ++i;
        if (i == count || used > 4) break;
    }
    for (; used <= 4; ++used) {
        LightningBeam& b = g_lightning_beams[used];
        if (b.bolt) engine::instance_def_release(b.bolt.get());
        b.bolt = nullptr;
        if (u32 h = b.target) {
            if (void* t = handle_obj(h)) foe::instance_tint_models(instance_of(t), k_white);
            b.target = 0;
        }
    }

    // the sphere: eases to the reach, follows the player; its animations run over the duration
    const f32 rs = std::fma(reach - f32(run.radius_scale), 0.05f, f32(run.radius_scale));
    run.radius_scale = rs;
    const f32 z0 = rs * 0.0f;
    Instance* sphere = g_lightning_strikes.radius.get();
    be<f32>* sm = sphere->local.m;
    const be<f32>* sp = position(instance_of(creature));
    sm[0] = rs, sm[1] = z0, sm[2] = z0, sm[3] = 0.0f;
    sm[4] = z0, sm[5] = rs, sm[6] = z0, sm[7] = 0.0f;
    sm[8] = z0, sm[9] = z0, sm[10] = rs, sm[11] = 0.0f;
    sm[12] = f32(sp[0]), sm[13] = f32(sp[1]), sm[14] = f32(sp[2]), sm[15] = f32(sp[3]);
    engine::node_touch(sphere);
    void* link = g_lightning_strikes.radius->children[engine::child_slot(15)].get();
    u8* part = link ? reinterpret_cast<u8*>(engine::obj_from_link(link)) : nullptr;
    if (part) {
        f32 phase = f32(run.time) / f32(st.duration);
        if (phase >= 1.0f) phase = 1.0f;
        const s32 n = s32(fld<be<s32>>(ptr<u8>(u32(fld<be<u32>>(part, 0xd0))), 4));
        for (s32 j = 0; j < n; ++j) {
            u8* arr = ptr<u8>(u32(fld<be<u32>>(part, 0xd0)));
            u8* mesh = ptr<u8>(u32(ptr<be<u32>>(u32(fld<be<u32>>(arr, 8)))[j]));
            auto* anim = ptr<engine::Obj>(u32(fld<be<u32>>(mesh, 0x44)));
            if (!anim) continue;
            engine::anim_player_seek(anim, phase * engine::anim_player_length(anim));
            fld<be<f32>>(anim, 0x3c) = 0.0f;
        }
    }
    for (LightningBeam& b : g_lightning_beams) lightning_beam_update(&b);

    run.time = step + f32(run.time);
    if (f32(st.duration) <= f32(run.time)) foe::actor_ctl_set_400(reinterpret_cast<engine::Actor*>(creature));
}

}  // namespace gowc::magic
