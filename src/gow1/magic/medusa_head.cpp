// SuperMedo God of War Collection PC - decompiled GOW1: Medusa's Gaze (see medusa_head.h).
#include <cmath>

#include "gow1/foe/actor_util.h"
#include "gow1/magic/medusa_head.h"
#include "gow1/magic/magic.h"
#include "gow1/core/trig.h"
#include "gow1/engine/c4_object.h"
#include "gow1/engine/instance.h"
#include "gow1/engine/object.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/model.h"
#include "gow1/engine/name_hash.h"
#include "gow1/game/medusa_head.h"
#include "gow1/engine/anim_swap.h"
#include "gow1/game/player.h"

using gowc::engine::Instance;

extern "C" {
// not decompiled yet
extern gowc::u8 g_0053aaa4[0x294];         // +0x5c read against the stage's drain (not typed yet)
}

namespace gowc::magic {

bep<Instance> g_medusa_head;       // @gow1 005620ec @gow2 0058cfc4
be<s32> g_medusa_aimers;           // @gow1 005620f0
be<s32> g_medusa_users;            // @gow1 005620fc
be<u32> g_medusa_state_100;        // @gow1 00562100
be<u32> g_medusa_head_kept;        // @gow1 00562104
be<s16> g_medusa_turn_clip[2];     // @gow1 00562108
be<u32> g_medusa_beam;           // @gow1 0056210c
MedusaCones g_medusa_cones;        // @gow1 00562230

namespace {

const char* head_name() { return medusa_head_tuning().head_name; }
const char* joint_name() { return medusa_head_tuning().joint_name; }

void push_level(engine::ObjClass* level) {
    engine::ObjHdr* h = &level->hdr;
    engine::ObjClass* c = engine::obj_class_of(h);
    c->vt->slot_40(c, h);
}
void pop_level() {
    engine::ObjClass* world = engine::world_class();
    world->vt->slot_44(world);
}

// a model's animation player (model +0x88) and its clip set (+0x1c)
engine::Obj* anim_of(Instance* in) { return fld<bep<engine::Obj>>(in->model.get(), 0x88).get(); }
void* clips_of(engine::Obj* anim) { return fld<bep<void>>(anim, 0x1c).get(); }

}  // namespace

// @gow1 000ec9c4
bool medusa_head_shown() { return g_medusa_head != nullptr; }

// @gow1 000ec9e4 @gow2 001080ec  (C4Obj::release) of the aiming command
void medusa_aim_release(engine::C4Obj*) { g_medusa_aimers = s32(g_medusa_aimers) - 1; }

// @gow1 000ee450  the head spawned in its level and attached to the player's hand joint (unless kept)
void medusa_head_spawn() {
    if (u32(g_medusa_head_kept)) return;
    push_level(medusa_level());
    Instance* pl = instance_of(player_creature());
    const s16 joint = s16(engine::model_find_joint(pl->model.get(), engine::name_hash(joint_name(), 0)));
    g_medusa_head = static_cast<Instance*>(engine::instance_from_name(head_name()));
    engine::instance_attach(pl, g_medusa_head.get(), joint);
    pop_level();
}

// @gow1 000ee570  the player's head-turn clips
void medusa_head_find_turn_clips() {
    void* clips = clips_of(anim_of(instance_of(player_creature())));
    g_medusa_turn_clip[0] = s16(engine::anim_record_find_anim(static_cast<u8*>(clips), engine::name_hash("useHeadTurnLeft", 0), 0));
    g_medusa_turn_clip[1] = s16(engine::anim_record_find_anim(static_cast<u8*>(clips), engine::name_hash("useHeadTurnRight", 0), 0));
}

// @gow1 000ee60c  a clip of the head's own animation, by name
void medusa_head_play(const char* clip) {
    if (!g_medusa_head) return;
    engine::Obj* anim = anim_of(g_medusa_head.get());
    const s32 id = engine::anim_record_find_anim(static_cast<u8*>(clips_of(anim)), engine::name_hash(clip, 0), 0);
    if (id != -1) engine::anim_play_clip(anim, u32(id), nullptr, 0, 1, 0);
}

// @gow1 000ee0fc  aiming: watches the flash and nuke buttons, lights the nuke when it is affordable, and drops
// the target (player +0x84) once it has been held long enough or is out of range
void scr_medusa_aim(engine::C4Obj* o) {
    if (!(u16(o->flags) & 0x4000)) {
        o->flags = 0x4000;
        o->release = medusa_aim_release;
        g_medusa_aimers = s32(g_medusa_aimers) + 1;
        if (s32(g_medusa_aimers) == 1) g_medusa_cones.flash_pressed = 0;
    }
    u8* pl = player();
    u8* pad = ptr<u8>(u32(fld<be<u32>>(ptr<u8>(u32(fld<be<u32>>(pl, 8))), 4)));
    const u32 pressed = u32(fld<be<u32>>(pad, 0x28)) & ~u32(fld<be<u32>>(pad, 0x2c));
    const game::GazeEffectSettings& s = game::g_gaze_effects[game::player_item_level(static_cast<game::PlayerCtl*>(static_cast<void*>(pl)), 4)];
    if (u32(s.allow_flash_freeze) && (pressed & 0x10)) g_medusa_cones.flash_pressed = 1;

    u8* creature = player_creature();
    if (u32(s.allow_nuke) && magic_affordable(pl, f32(s.nuke_points))) foe::actor_ctl_set_1000(reinterpret_cast<engine::Actor*>(creature));
    else foe::actor_ctl_clear_1000(reinterpret_cast<engine::Actor*>(creature));
    if ((pressed & 0x20) && u32(s.allow_nuke) && !magic_affordable(pl, f32(s.nuke_points))) medusa_nuke_refused();

    // the creature's anim control (vtable slot 12) holds the target's handle at +0x80
    // (s54: a native vtable call; it read the table as 4-byte PS3 words, which is the wrong slot in the port)
    u8* ctl = engine::vcall<u8*>(creature, 12);
    u8* target = static_cast<u8*>(handle_obj(u32(fld<be<u32>>(ctl, 0x80))));
    if (!target || !(u32(fld<be<u32>>(instance_of(target), 0xec)) & 0x80000)) return;

    const f32 held = f32(fld<be<f32>>(target, 0x274));
    const f32 stone = f32(fld<be<f32>>(target, 0x270));
    if (60000.0f <= held ||
        f32(fld<be<f32>>(g_0053aaa4, 0x5c)) / f32(s.drain) < stone * 0.016666668f / f32(u32(u16(s.freeze_factor)))) {
        fld<be<u32>>(pl, 0x84) = 0;
    }
    Instance* head = g_medusa_head.get();
    if (!head) return;
    Instance* me = instance_of(creature);
    const f32 mx = f32(me->local.m[12]), mz = f32(me->local.m[14]);
    const engine::Mat4* m = &head->local;
    if (s16(head->joint) != -1) {
        if (u64(head->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(head, engine::g_xform_stamp);
        m = &head->world;
    }
    Instance* t = instance_of(target);
    // NB the height is the head's, the ground position the player's
    const f32 dy = f32(m->m[13]) - f32(t->local.m[13]);
    const f32 dx = mx - f32(t->local.m[12]);
    const f32 dz = mz - f32(t->local.m[14]);
    const f32 reach = f32(s.distance) * 16.0f;
    if (reach * reach < dz * dz + dx * dx + dy * dy) fld<be<u32>>(pl, 0x84) = 0;
}

// @gow1 000ee6a8  the first user shows the head, closed
void scr_medusa_head(engine::C4Obj* o) {
    o->release = medusa_head_release;
    g_medusa_users = s32(g_medusa_users) + 1;
    if (s32(g_medusa_users) == 1) {
        medusa_head_spawn();
        medusa_head_play("Off");
        g_medusa_state_100 = 0;
    }
    o->delay = -1;
}

// @gow1 000eeab0  the head joint (on the actor's model) and the stage's two cones
void medusa_cones_init(void* actor) {
    g_medusa_cones.joint = s16(engine::model_find_joint(instance_of(actor)->model.get(), engine::name_hash(joint_name(), 0)));
    const game::GazeEffectSettings& s = game::g_gaze_effects[game::player_item_level(static_cast<game::PlayerCtl*>(static_cast<void*>(player())), 4)];
    f32 slope = (f32(s.cone_base_radius) - f32(s.cone_top_radius)) / f32(s.distance);
    g_medusa_cones.gaze_cos = math::sin_cos(math::atan_poly(slope), 1);
    g_medusa_cones.gaze_apex = f32(s.cone_top_radius) / slope;
    slope = (f32(s.flash_cone_base_radius) - f32(s.flash_cone_top_radius)) / f32(s.flash_distance);
    g_medusa_cones.flash_cos = math::sin_cos(math::atan_poly(slope), 1);
    g_medusa_beam = 0;
    g_medusa_cones.flash_apex = f32(s.flash_cone_top_radius) / slope;
}

}  // namespace gowc::magic
