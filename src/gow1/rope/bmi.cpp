// SuperMedo God of War Collection PC - decompiled GOW1: the BMI boss (0x8c77c-0x90764, see bmi.h). Damage
// is counted per stage (Bmi::damage): enough of it shuts the next steam vent (stages 0 / 1) or knocks off
// the next armour piece (stage 2) and plays a stagger, the fifth one a stun that ends the stage; without
// armour (stage 3) it is plain health down to the threshold. 1000 from the meter moves to the next stage,
// 999 asks for a dodge. Each frame (bmi_think) it picks its reaction to the player from where the player is
// in its frame: ahead (close / mid / far), to the left / centre / right (a cone of "Center Angle"), or, on the
// platform, the platform moves; the armour pieces knocked off play their break animation (bmi_pieces_update).
#include <bit>
#include <cmath>
#include <cstdio>
#include "gow1/foe/actor_util.h"
#include "gow1/foe/combat_ctl.h"
#include "gow1/rope/bmi.h"
#include "gow1/game/player.h"
#include "gow1/foe/foe.h"
#include "gow1/core/trig.h"
#include "gow1/engine/c4_object.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/instance.h"
#include "gow1/engine/model.h"
#include "gow1/engine/name_hash.h"
#include "gow1/engine/object.h"
#include "gow1/game/bmi.h"
#include "gow1/game/game_object.h"
#include "gow1/mem/heap.h"
#include "sdk/libc.h"
#include "gow1/game/combat_ctl.h"
#include "gow1/game/camera_target.h"
#include "gow1/game/script_entities.h"

namespace gowc::game { struct LevelScriptObj; engine::Vec4* handler_pos(engine::Vec4* out, LevelScriptObj* o); }   // 0x27cc8 (B)
extern "C" {
extern gowc::bep<void> g_0053a6b4;           // the object handle table (level_loader.cpp)
extern gowc::u8 g_005056ac[0x60];            // the BMI settings (rope::BmiTuning; script_commands.cpp)
extern gowc::be<gowc::s32> g_0053b080;       // the game flow state (0xb: playing)
extern gowc::be<gowc::u32> g_player_obj;       // the player object (+4 its creature)
extern gowc::be<gowc::f32> g_0052b750;       // the frame's scaled step
}

namespace gowc::game { u8* level_perm_or_innermost(); }
namespace gowc::engine {
struct C26Obj;
void* c24_named_find_or_make(const char* name);   // 0x1b35a4 c26_record.cpp
void c26_obj_play(C26Obj* o, u32 sound);          // 0x1af2f0 level_sets.cpp
}

namespace gowc::engine {
struct C26Obj;
void c26_obj_stop_sound(C26Obj* o, const ObjDef* sound);   // 0x1aea30 level_sets.cpp
}

namespace gowc::rope {

using engine::C4Obj;

bep<mem::Pool> g_bmi_pool;   // @gow1 0053aec8 (anchor 0x53ae38 + 0x90, past game::g_spring_anim_sets)
bep<const char> g_bmi_camera_joint = "BMI01JOCHEA1";   // @gow1 0052cdb4 the joint the camera target follows

// the armour: the joints the pieces sit on, and the breakable objects ("go*BRK") put there
const bep<const char> g_bmi_armor_joints[8] = {   // @gow1 004d0424
    "BMI01JOLULN1", "BMI01JOLHUM1", "BMI01JORULN1", "BMI01JORHUM1",
    "BMI01JOCVEB1", "BMI01JOCVEC1", "BMI01JOCHEA1", "BMI01JOCNEC1",
};
const bep<const char> g_bmi_armor_pieces[8] = {   // @gow1 004d0404
    "goLeftArmShatterBRK", "goLeftShouldBRK", "goRArm2BRK", "goRightShouldBRK",
    "goAbdomenBRK", "goChestBRK", "goHelmetBRK", "goCollarBRK",
};

namespace {

template <class T>
T& fld(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }

const BmiTuning& tune() { return *reinterpret_cast<const BmiTuning*>(g_005056ac); }
s32 move_of(u32 i) { return s16(tune().moves[i]); }

// the object of a script command's handle (+0x60; null: stale)
u8* cmd_obj(C4Obj* o) {
    const u32 h = fld<be<u32>>(o, 0x60);
    if (h & 0xe0000000) return nullptr;
    const u32 e = addr_of(g_0053a6b4.get()) + 8 + (h & 0x1ff) * 12;
    if (u32(*ptr<be<u32>>(e)) != h) return nullptr;
    return ptr<u8>(u32(*ptr<be<u32>>(e + 8)));
}

// the command's half-float argument (data +6) as an integer
s32 cmd_count(C4Obj* o) {
    const u16 hb = fld<be<u16>>(ptr<u8>(u32(fld<be<u32>>(o, 0x64))), 6);
    const u32 bits = (u32(hb) << 16 & 0x80000000u) | (u32(hb) << 13 & 0x0fffe000u);
    return s32(std::bit_cast<f32>(bits) / std::bit_cast<f32>(0x07800000u));
}

// the sound of `name`: the level's own entry, else the shared one
u32 find_sound(Bmi* b, const char* name) {
    u32 s = engine::level_find(fld<bep<u8>>(b, 0x1a0).get(), name);
    if (!s) s = addr_of(engine::c24_named_find_or_make(name));
    return s;
}

void plain_hurt(f32 amount, Bmi* b) { foe::actor_hurt(b, amount); }

// a reaction move right now (the wait cleared first)
void react_now(Bmi* b, s32 move) {
    b->move_timer = 0.0f;
    bmi_react(0.0f, b, move);
    bar_meter_hide(reinterpret_cast<u8*>(b));
}

// the camera target follows the tuning ("Camera Target Radius" in units of 16, "... Weight")
void tune_camera_target(Bmi* b) {
    fld<be<f32>>(b->camera_target.get(), 0x3c) = f32(tune().camera_target_radius) * 16.0f;
    fld<be<f32>>(b->camera_target.get(), 0x44) = tune().camera_target_weight;
}

// the HUD's enemy meters (game object): Game::vars 5..7 EnemyState_Value1..3, 137..139 EnemyState_Event1..3
// (1: the meter comes up, 2: it is up already), +0x1590 the meters shown
constexpr u32 kVarEnemyState1 = 5;
constexpr u32 kVarEnemyStateEvent1 = 137;
game::Game* game_obj() { return ptr<game::Game>(gowc::addr_of(gowc::game::g_game_statics.game.get())); }
be<u32>& meter_shown(game::Game* g, s32 i) { return fld<be<u32>>(g, 0x1590 + 4 * i); }

// the command object's enemy meter (its listener's +0x20 record, +0x97)
s32 meter_index(u8* o) {
    u8* rec = fld<bep<u8>>(reinterpret_cast<engine::Actor*>(o)->listener.get(), 0x20).get();
    return s8(rec[0x97]);
}

// meter `i` raised (or pulsed when it is up) and its state set to `on` (foe/regen_bar.cpp)
void enemy_meter_glow(game::Game* g, s32 i, u32 on) { foe::enemy_meter_set(g, i, on); }

engine::Instance* player_instance() {
    return ptr<engine::Actor>(u32(fld<be<u32>>(ptr<u8>(u32(g_player_obj)), 4)))->instance.get();
}
f32 player_health() { return ptr<engine::Actor>(u32(fld<be<u32>>(ptr<u8>(u32(g_player_obj)), 4)))->_164; }

// the class manager of an object activates / deactivates it (ObjHdr::state bit 2: active)
bool obj_active(engine::ObjHdr* h) { return u16(h->state) & 4; }
void obj_activate(engine::ObjHdr* h) {
    engine::ObjClass* c = engine::obj_class_of(h);
    c->vt->activate(c, h);
}
void obj_deactivate(engine::ObjHdr* h) {
    engine::ObjClass* c = engine::obj_class_of(h);
    c->vt->deactivate(c, h);
}

}  // namespace

// @gow1 0008ce80  the vent sound node stops looping `name` (its voices playing it)
void bmi_sound_loop(Bmi* b, const char* name) {
    if (const u32 s = find_sound(b, name)) engine::c26_obj_stop_sound(reinterpret_cast<engine::C26Obj*>(b->vent_sound.get()), ptr<engine::ObjDef>(s));
}

// @gow1 0008cef8  the vents lit up to the meter's level, the others dark; the loops of the vents still open
// (all five once the vents are done with)
void bmi_vents_show(Bmi* b) {
    u8* o = reinterpret_cast<u8*>(b);
    const s32 level = s32(bar_meter_level(o));
    for (s32 i = 0; i < 8; ++i) instance_set_c30_value(level > i ? 1.0f : 0.0f, o, b->vents[i].get());
    s32 from;
    if (s32(b->stage) > 1) from = 0;
    else {
        from = b->broken;
        if (from > 4) return;
    }
    char name[0x40];
    for (s32 i = from; i < 5; ++i) {
        std::sprintf(name, "SND_MB_VENT%d_LP", i + 1);
        bmi_sound_loop(b, name);
    }
}

// @gow1 0008d00c  the vent sound node plays `name` once
void bmi_sound_play(Bmi* b, const char* name) {
    if (const u32 s = find_sound(b, name)) engine::c26_obj_play(reinterpret_cast<engine::C26Obj*>(b->vent_sound.get()), s);
}

// @gow1 0008d084  1: the clip playing is the walk forward's
u32 bmi_walking(Bmi* b) {
    const u32 cur = fld<be<u32>>(engine::vcall<u8*>(b, 12), 0x4c);
    u8* ctl = engine::vcall<u8*>(b, 12);
    return cur == addr_of(game::combat_file_link(ptr<u8>(u32(fld<be<u32>>(ctl, 0x3c))), u16(move_of(kBmiWalkForward)))) ? 1 : 0;
}

// @gow1 0008d130  the animation control starts `move`'s clip (blend 1)
void bmi_play_move(Bmi* b, s32 move) {
    u8* ctl = engine::vcall<u8*>(b, 12);
    ctl[0x1c6] = 0;
    ctl[0x1c5] = 0xff;
    if (const u32 clip = addr_of(game::combat_file_link(ptr<u8>(u32(fld<be<u32>>(ctl, 0x3c))), u16(move)))) gowc::foe::combat_queue_link(gowc::foe::combat_ctl(ctl), ptr<const gowc::foe::CombatLink>(clip), 1.0f);
    gowc::foe::combat_play_queued(gowc::foe::combat_ctl(ctl));
}

// @gow1 0008d1dc  a reaction: the stage-done flag cleared; `move` (if any) plays when no wait is pending and
// the boss is alive, and the next waits `wait`
void bmi_react(f32 wait, Bmi* b, s32 move) {
    b->flags = u32(b->flags) & ~kBmiStageDone;
    if (move < 0) return;
    if (!(f32(b->move_timer) <= 0.0f)) return;
    if (!(fld<be<f32>>(b, 0x164) > 0.0f)) return;
    bmi_play_move(b, move);
    b->move_timer = wait;
}

// @gow1 0008d26c  stage 3 (no armour): plain damage, but not below the threshold; reaching it stuns
void bmi_hurt_no_armor(f32 amount, Bmi* b) {
    const f32 h = fld<be<f32>>(b, 0x164);
    const f32 thr = tune().no_armor_health_threshold;
    if (h - amount >= thr) {
        plain_hurt(amount, b);
        return;
    }
    plain_hurt(h - thr, b);
    react_now(b, move_of(u32(b->flags) & kBmiOnPlatform ? kBmiPlatformNoArmorStunned : kBmiNoArmorStunned));
    b->flags = u32(b->flags) | kBmiStageDone;
}

// @gow1 0008d340  stage 2: an armour piece off per "Damage Per Armor Stage"; the fifth stuns and moves the
// meter on
void bmi_hurt_armor(Bmi* b) {
    u8* o = reinterpret_cast<u8*>(b);
    if (!(f32(b->damage) >= f32(tune().damage_per_armor_stage))) {
        bar_meter_pick_prompt(o, 0);
        return;
    }
    const bool platform = u32(b->flags) & kBmiOnPlatform;
    b->broken = s32(b->broken) + 1;
    if (s32(b->broken) <= 4) {
        react_now(b, move_of(platform ? kBmiPlatformArmorStagger : kBmiArmorStagger));
    } else {
        const s32 move = move_of(platform ? kBmiPlatformArmorStunned : kBmiArmorStunned);
        bar_meter_next_stage(o);
        react_now(b, move);
        b->flags = u32(b->flags) | kBmiStageDone;
    }
    b->damage = 0.0f;
    bar_meter_pick_prompt(o, 1);
}

// @gow1 0008d468  stages 0 / 1: a vent shut per "Damage Per Vent Stage" (its shot and its loop sounds); the
// fifth stuns
void bmi_hurt_vents(Bmi* b) {
    u8* o = reinterpret_cast<u8*>(b);
    if (f32(b->damage) >= f32(tune().damage_per_vent_stage)) {
        if (s32(b->broken) <= 4) {
            char name[0x40];
            bmi_sound_play(b, "SND_MB_VENTSHOT");
            std::sprintf(name, "SND_MB_VENT%d_LP", s32(b->broken) + 1);
            bmi_sound_play(b, name);
        }
        b->broken = s32(b->broken) + 1;
        const u32 f = b->flags;
        const bool platform = f & kBmiOnPlatform;
        if (s32(b->broken) <= 4) {
            s32 move;
            if (f & kBmiFirstStagger) {
                move = move_of(platform ? kBmiPlatformStaggerFirstTime : kBmiStaggerFirstTime);
                b->flags = f & ~kBmiFirstStagger;
            } else {
                move = move_of(platform ? kBmiPlatformStagger : kBmiStagger);
            }
            react_now(b, move);
        } else {
            react_now(b, move_of(platform ? kBmiPlatformStunned : kBmiStunned));
            b->flags = u32(b->flags) | kBmiStageDone;
        }
        b->damage = 0.0f;
    }
    bar_meter_pick_prompt(o, 0);
}

// @gow1 0008d600  the vents' and the armour's instances released
void bmi_release_parts(Bmi* b) {
    for (u32 i = 0; i < 8; ++i) engine::instance_def_release(b->vents[i].get());
    for (u32 i = 0; i < 8; ++i) engine::instance_def_release(b->armor[i].get());
}

// @gow1 0008d678
void bmi_pool_destroy() {
    mem::pool_destroy(g_bmi_pool.get());
    g_bmi_pool = nullptr;
}

// @gow1 0008d6b4  one boss on the level's heap
void bmi_pool_create() {
    if (g_bmi_pool) return;
    u8* level = game::level_perm_or_innermost();
    g_bmi_pool = mem::pool_create(*reinterpret_cast<bep<mem::Heap>*>(level + 0x74), 0x3d0, 1, 0, 0x10);
}

// @gow1 0008d724
void bmi_free(void* p) { mem::pool_free(g_bmi_pool.get(), p); }

// @gow1 0008d754
void* bmi_alloc() {
    if (!g_bmi_pool) bmi_pool_create();
    return mem::pool_alloc(g_bmi_pool.get());
}

// @gow1 0008d7c4 @gow1 0008ddc0  its camera target dropped; the parts released unless its level is going
// (the level's +8 bit 1), then the creature's destruct
void bmi_destruct(Bmi* b) {
    b->vt = k_bmi_vt;
    ::gowc::game::cam_target_free(reinterpret_cast<::gowc::game::CamTarget*>(b->camera_target.get()));
    u8* lv = engine::vcall<u8*>(g_006cffd0[1].get(), 20, ptr<void>(u32(fld<be<u32>>(b, 4))));
    if (!(u16(fld<be<u16>>(ptr<u8>(u32(fld<be<u32>>(lv, 0x88))), 8)) & 2)) bmi_release_parts(b);
    creature_destruct(b);
}

// @gow1 0008dd00  (vtable slot 1) the destruct, then back to the pool
void bmi_delete(Bmi* b) {
    bmi_destruct(b);
    bmi_free(b);
}

// @gow1 0008db28  (vtable slot 8) hurt: 1000 (and more) from the meter: the next stage; 999: a dodge (unless
// SCR_BMINoDodge); else the stage's damage unless a stage just ended
u32 bmi_hurt(Bmi* b, f32 amount) {   // PC (issue #44): (object, amount) as vcall passes them; (amount, object) read a stray pointer on x64
    u8* o = reinterpret_cast<u8*>(b);
    if (amount >= 1000.0f) {
        bar_meter_next_stage(o);
        bar_meter_pick_prompt(o, 1);
        return 0;
    }
    if (amount == 999.0f) {
        if (!(u32(b->flags) & kBmiNoDodge)) react_now(b, move_of(kBmiDodge));
        return 0;
    }
    if (u32(b->flags) & kBmiStageDone) return 0;
    b->damage = amount + f32(b->damage);
    switch (s32(b->stage)) {
    case 0:
    case 1: bmi_hurt_vents(b); break;
    case 2: bmi_hurt_armor(b); break;
    case 3: bmi_hurt_no_armor(amount, b); break;
    default: break;
    }
    return 0;
}

// @gow1 0008d87c  SCR_BMINoDodge: no dodges while the command's move waits (NB the handle is not checked)
void scr_bmi_no_dodge(C4Obj* o) {
    o->release = scr_bmi_no_dodge_release;
    auto* b = reinterpret_cast<Bmi*>(cmd_obj(o));
    foe::combat_cmd_add(foe::combat_ctl(engine::vcall<u8*>(b, 12)), o);
    b->flags = u32(b->flags) | kBmiNoDodge;
    o->delay = -1;
}

// @gow1 0008d964  (its release) the move ends; dodges again once no move waits
void scr_bmi_no_dodge_release(C4Obj* o) {
    auto* b = reinterpret_cast<Bmi*>(cmd_obj(o));
    if (!b || !engine::vcall<u8*>(b, 12)) return;
    foe::combat_cmd_remove(foe::combat_ctl(engine::vcall<u8*>(b, 12)), o);
    if (foe::combat_cmd_find_like(foe::combat_ctl(engine::vcall<u8*>(b, 12)), o, 2) != 0) return;
    b->flags = u32(b->flags) & ~kBmiNoDodge;
}

// @gow1 0008da9c  SCR_BMIOnPlatform: the meter shown
void scr_bmi_on_platform(C4Obj* o) {
    bar_meter_show(cmd_obj(o));
    o->delay = -1;
}

// @gow1 0008dc5c  SCR_BMIBrokenPieces (data +6: the count; NB the handle is not checked)
void scr_bmi_broken_pieces(C4Obj* o) {
    reinterpret_cast<Bmi*>(cmd_obj(o))->pieces = cmd_count(o);
    o->delay = -1;
}

// @gow1 0008de78  SCR_BMITurnOffVents (data +6: how many the meter loses)
void scr_bmi_turn_off_vents(C4Obj* o) {
    bar_meter_lose(cmd_obj(o), cmd_count(o));
    o->delay = -1;
}


// @gow1 0008e224 @gow1 0008e648  where it stands is home; eight "goSteamVent01" on the "steamAttach01".."08"
// joints (dark), the eight armour pieces looked up (the active ones deactivated until they are shown), the
// camera target on "BMI01JOCHEA1", the "RSE_SNDVents" class 26 node of its instance for the vent sounds
void bmi_construct(Bmi* b, engine::Obj* owner, vfs::TemplateInstance* t, u8* brain) {
    creature_construct(b, owner, t, brain, 0);
    b->vt = k_bmi_vt;
    const be<f32>* lm = b->instance->local.m;
    b->home = engine::Vec4{lm[12], lm[13], lm[14], lm[15]};
    b->_35c = -1;
    b->pieces = 4;
    b->flags = kBmiFresh | kBmiFirstStagger;
    b->broken = 0;
    b->move_timer = 0.0f;
    b->damage = 0.0f;
    b->stage = 0;
    fld<be<u16>>(b->model.get(), 0x118) = 2;
    be<u32>& c39 = fld<be<u32>>(b->c39.get(), 0x138);
    c39 = u32(c39) & ~2u;
    engine::Instance* in = b->instance;
    s32 joint = -1;
    if (const char* name = g_bmi_camera_joint.get()) joint = engine::model_find_joint(in->model, engine::name_hash(name, 0));
    b->camera_target = static_cast<u8*>(static_cast<void*>(game::cam_target_create(in, joint)));
    tune_camera_target(b);
    engine::Model* m = b->instance->model;
    char name[0x28];
    for (s32 i = 0; i < 8; ++i) {
        std::sprintf(name, "steamAttach%02d", i + 1);
        b->vent_joints[i] = s16(engine::model_find_joint(m, engine::name_hash(name, 0)));
        b->vents[i] = static_cast<engine::Instance*>(engine::instance_from_name("goSteamVent01"));
        engine::instance_attach(b->instance, b->vents[i].get(), b->vent_joints[i]);
        instance_set_c30_value(0.0f, b, b->vents[i].get());
    }
    for (s32 i = 0; i < 8; ++i) {
        b->piece_joints[i] = s16(engine::model_find_joint(m, engine::name_hash(g_bmi_armor_joints[i].get(), 0)));
        engine::Instance* piece = static_cast<engine::Instance*>(engine::instance_from_name(g_bmi_armor_pieces[i].get()));
        b->armor[i] = piece;   // NB a missing piece is not checked
        if (obj_active(piece)) obj_deactivate(piece);
    }
    bar_meter_pick_prompt(reinterpret_cast<u8*>(b), 1);
    for (void* link = b->instance->children[engine::child_slot(26)].get(); link;
         link = static_cast<bep<void>*>(link)->get()) {
        engine::Obj* c = engine::obj_from_link(link);
        const u8* def = reinterpret_cast<const u8*>(c->def.get());
        if (def && sdk::stricmp(reinterpret_cast<const char*>(def + 0x50), "RSE_SNDVents") == 0) {
            b->vent_sound = c;
            break;
        }
    }
}

// @gow1 0008df4c  from the armour stage on: the first bar_meter_count pieces play their break animation (at
// speed 1) and are deactivated once it has run; the others are held on their joints (animation at 0) and
// kept active
void bmi_pieces_update(Bmi* b) {
    if (!(s32(b->stage) > 1)) return;
    const s32 n = s32(bar_meter_count(reinterpret_cast<u8*>(b)));
    for (s32 i = 0; i < 8; ++i) {
        engine::Instance* piece = b->armor[i];
        engine::Model* m = b->instance->model;
        engine::Obj* anim = piece->model->anim;
        if (n > i) {
            fld<be<f32>>(anim, 0x3c) = 1.0f;
            if (::gowc::engine::anim_player_time(anim) >= engine::anim_player_length(anim)) {
                if (obj_active(piece)) obj_deactivate(piece);
                continue;
            }
        } else {
            fld<be<f32>>(anim, 0x3c) = 0.0f;
            engine::anim_player_seek(anim, 0.0f);
            const s16 j = b->piece_joints[i];
            if (u64(m->stamp) != u64(engine::g_xform_stamp)) engine::model_update(m, engine::g_xform_stamp);
            piece->local = m->world_joints.get()[j];
            engine::node_touch(piece);
        }
        if (!obj_active(piece)) obj_activate(piece);
    }
}

// @gow1 0008eee0  the frame's thinking. Distances are in the tuning's units of 16 in the boss's frame:
// `ahead` (the player along its facing, -row 2), `side` (along row 1), `lat` (along -row 0) and `back` (how
// far it was pushed back from home). It walks up, leaps back or retreats; standing it plays the stage's
// spring move (game::g_spring_anim_sets) for where the player is; pushed back past "Platform Dist" it is held
// there and mounts the platform.
void bmi_think(Bmi* b) {
    u8* o = reinterpret_cast<u8*>(b);
    const BmiTuning& t = tune();
    if (u32(b->flags) & kBmiFresh) {
        if (const u32 x = addr_of(game::script_instance_handler(b->instance.get()))) {
            engine::Vec4 p;
            game::handler_pos(&p, ptr<game::LevelScriptObj>(x));
            b->home = p;
            b->flags = u32(b->flags) & ~kBmiFresh;
        }
    }
    constexpr f32 u = 16.0f;
    Creature* c = b;
    c->flags = u32(c->flags) | 0x80000000u;
    tune_camera_target(b);
    if (::gowc::game::game_var0() == 0) {
        if (const s32 v = b->_35c; v != -1) {
            if (s32(g_0053b080) == 0xb) enemy_meter_glow(game_obj(), 0, u32(v));
            b->_35c = -1;
        }
        game::Game* g = game_obj();
        const u32 keep = g->vars[kVarEnemyState1];
        if (s32(g_0053b080) == 0xb) {
            if (u32(meter_shown(g, 0)) != 1) {
                meter_shown(g, 0) = 1;
                g->vars[kVarEnemyStateEvent1] = 1;
                game::game_prompts_redraw(g);
            }
            g->vars[kVarEnemyState1] = keep;
        }
    }
    bmi_vents_show(b);
    bar_meter_set_model_mode(o);

    const engine::Mat4 mx = b->instance->local;
    const engine::Mat4 pl = player_instance()->local;
    const f32 x = mx.m[12], y = mx.m[13], z = mx.m[14];
    const f32 hx = b->home.x, hy = b->home.y, hz = b->home.z;
    const f32 dx = f32(pl.m[12]) - x, dy = f32(pl.m[13]) - y, dz = f32(pl.m[14]) - z;
    const f32 fx = -f32(mx.m[8]), fy = -f32(mx.m[9]), fz = -f32(mx.m[10]);
    const f32 side = std::fmaf(dz, mx.m[6], std::fmaf(dx, mx.m[4], dy * f32(mx.m[5])));
    f32 back = std::fmaf(fz, z - hz, std::fmaf(fx, x - hx, fy * (y - hy)));
    const f32 ahead = std::fmaf(dz, fz, std::fmaf(dx, fx, dy * fy));
    const f32 deg = u32(b->flags) & kBmiOnPlatform ? f32(t.dists[8]) : f32(t.dists[4]);
    const f32 a = deg / 180.0f * std::bit_cast<f32>(0x40490fd8u);   // the PS3's pi
    const f32 cos_a = math::sin_cos(a, 1);
    const f32 slope = math::sin_cos(a, 0) / cos_a;   // the centre cone's tangent

    if (engine::Obj* body = b->body) engine::c26_obj_set_switch(body, 1, s32(b->stage) > 2 ? 1 : 0);
    const s32 st = b->stage;
    const s32 set = st <= 0 ? 0 : st > 2 ? 3 : st;

    if (!(u32(b->flags) & kBmiStageDone)) {
        u8* ctl = engine::vcall<u8*>(b, 12);
        if (fld<be<u32>>(ctl, 0x4c) == 0) {
            foe::actor_ctl_clear_400(reinterpret_cast<engine::Actor*>(b));
        } else if (ahead < f32(t.dists[0]) * u ||
                   (bmi_walking(b) && ahead < f32(t.dists[1]) * u && side < 96.0f) ||
                   ((u32(b->flags) & kBmiOnPlatform) && side < 96.0f)) {
            foe::actor_ctl_set_400(reinterpret_cast<engine::Actor*>(b));
            b->move_timer = 0.0f;
        }
    }

    if (fld<be<u32>>(engine::vcall<u8*>(b, 12), 0x4c) == 0) {
        b->move_timer = f32(b->move_timer) - f32(g_0052b750);
        const f32 h = player_health();
        if (!(u32(b->flags) & kBmiOnPlatform)) {
            if (h <= 0.0f) bmi_react(0.0f, b, move_of(kBmiVictory));
            if (f32(t.dists[5]) * u < back && side < 96.0f) bmi_react(0.0f, b, move_of(kBmiRetreat));
            if (f32(t.dists[3]) * u < ahead || side > 96.0f) bmi_react(0.0f, b, move_of(kBmiWalkForward));
            else if (f32(t.dists[0]) * u > ahead) bmi_react(0.0f, b, move_of(kBmiLeapBack));
        } else {
            if (h <= 0.0f) bmi_react(0.0f, b, move_of(kBmiPlatformVictory));
            if (f32(t.dists[0]) * u > ahead || side < 96.0f) {
                bmi_react(0.0f, b, move_of(kBmiPlatformDismount));
                bar_meter_hide(o);
            }
        }
        if (fld<be<u32>>(engine::vcall<u8*>(b, 12), 0x4c) == 0) {
            const game::SpringAnimSet& s = game::g_spring_anim_sets[set];
            const f32 lat = std::fmaf(dz, -f32(mx.m[2]), std::fmaf(dy, -f32(mx.m[1]), -(f32(mx.m[0]) * dx)));
            if (!(u32(b->flags) & kBmiOnPlatform)) {
                // ids_a: close left / centre / right, mid ..., far left / centre; far right is id_10
                const s32 col = slope * std::fabs(ahead) > std::fabs(lat) ? 1 : lat > 0.0f ? 0 : 2;
                const s32 row = f32(t.dists[1]) * u > ahead ? 0 : f32(t.dists[2]) * u > ahead ? 1 : 2;
                const s32 k = row * 3 + col;
                bmi_react(s.weight_14, b, s16(k < 8 ? u16(s.ids_a[k]) : u16(s.id_10)));
            } else {
                // ids_b: platform left / centre / right / back
                const f32 pb = std::fmaf(fz, f32(pl.m[14]) - hz,
                                         std::fmaf(fx, f32(pl.m[12]) - hx, fy * (f32(pl.m[13]) - hy)));
                s32 k;
                if (f32(t.dists[7]) * u < pb) k = 3;
                else if (slope * std::fabs(pb - 1056.0f) > std::fabs(lat)) k = 1;
                else k = lat > 0.0f ? 0 : 2;
                bmi_react(s.weight_20, b, s16(u16(s.ids_b[k])));
            }
        }
    }

    // pushed out of [0, "Platform Dist"] (health above the no-armour threshold): held at the nearer end
    if (f32(b->_164) > f32(t.no_armor_health_threshold) && (back < 0.0f || f32(t.dists[6]) * u < back)) {
        const f32 pd = f32(t.dists[6]) * u;
        if (back <= 0.0f) back = 0.0f;
        if (back >= pd) back = pd;
        be<f32>* r = b->xf.m;
        r[12] = f32(b->home.x) - back * f32(mx.m[8]);
        r[13] = f32(b->home.y) - back * f32(mx.m[9]);
        r[14] = f32(b->home.z) - back * f32(mx.m[10]);
        r[15] = f32(b->home.w) - back * f32(mx.m[11]);
    }
    if (f32(t.dists[6]) * u <= back) {
        if (!bmi_walking(b)) return;
        game::combat_ctl_stop(reinterpret_cast<game::CombatCtl*>(engine::vcall<u8*>(b, 12)));
        bmi_react(0.0f, b, move_of(kBmiPlatformMount));
        bar_meter_show(o);
        return;
    }
    if ((f32(t.dists[6]) - 0.2f) * u > back) bar_meter_hide(o);
}

// @gow1 0008fb78  (vtable slot 2) think, the creature's update, then the armour pieces
u32 bmi_update(Bmi* b, u32 arg) {
    bmi_think(b);
    const u32 r = creature_update(b, arg);
    bmi_pieces_update(b);
    return r;
}

// @gow1 0008ea6c  SCR_GlowEnemyMeter: while the game plays, the command object's enemy meter is raised and
// glows until the command's move ends (NB the handle is not checked)
void scr_glow_enemy_meter(C4Obj* o) {
    u8* a = cmd_obj(o);
    u8* ctl = engine::vcall<u8*>(a, 12);
    o->release = scr_glow_enemy_meter_release;
    if (foe::combat_cmd_find_like(foe::combat_ctl(ctl), o, 2) == 0 && s32(g_0053b080) == 0xb) enemy_meter_glow(game_obj(), meter_index(a), 1);
    foe::combat_cmd_add(foe::combat_ctl(ctl), o);
    o->delay = -1;
}

// @gow1 0008ecd4  (its release) the move ends; once no move waits the meter stops glowing
void scr_glow_enemy_meter_release(C4Obj* o) {
    u8* a = cmd_obj(o);
    if (!a) return;
    u8* ctl = engine::vcall<u8*>(a, 12);
    foe::combat_cmd_remove(foe::combat_ctl(ctl), o);
    if (foe::combat_cmd_find_like(foe::combat_ctl(ctl), o, 2) != 0) return;
    if (s32(g_0053b080) != 0xb) return;
    enemy_meter_glow(game_obj(), meter_index(a), 0);
}

}  // namespace gowc::rope
