// SuperMedo God of War Collection PC - decompiled GOW1: the script commands of the "CombatFile" unit
// (0xd3d34-0xd4880; registered by game/game_start.cpp aim_script_types_init 0xd3c8c): SCR_Sound,
// SCR_NoShadow, SCR_NoPlayerBars and the aim blends SCR_RightAim / SCR_LeftAim / SCR_LeftRightAim.
//
// The first three last as long as the creature's move: they put themselves in the controller's command ring
// (combat_cmd_add) and their release takes them out again (combat_cmd_remove); the effect (a sound, the
// creature's class 0x27 shadow objects off, the player's bars hidden) is only started by the first command of
// its kind (data word 0, combat_cmd_find_like flags 2) and only undone by the last.
//
// The aim commands blend the creature's stance animation towards its target each frame (combat_apply_blend):
// x follows the playing move's point (-1..1), y the angle between where the creature faces and its target
// mapped into the command's [left, right] window (half-float degrees at data +6), eased by 0.1 a frame.
#include <bit>
#include <cmath>

#include "gow1/engine/pc_frames.h"
#include "gow1/foe/foe.h"
#include "gow1/foe/combat_ctl.h"
#include "gow1/foe/actor_util.h"
#include "gow1/core/trig.h"
#include "gow1/engine/c4_object.h"
#include "gow1/engine/instance.h"
#include "gow1/engine/object.h"

extern "C" {
extern gowc::be<gowc::u32> g_player_obj;   // the player object (player.cpp; +0x1b8: its bars shown)
}

namespace gowc::foe {

using engine::Actor;
using engine::C4Obj;
using engine::Instance;
using engine::vcall;

namespace {

template <class T>
T& fld(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }

CombatCtl* ctl_of(u8* obj) { return combat_ctl(vcall<u8*>(obj, 12)); }
u8* inst_of(u8* obj) { return ptr<u8>(u32(fld<be<u32>>(obj, 4))); }
void player_bars(u32 on) { fld<be<u32>>(ptr<u8>(u32(g_player_obj)), 0x1b8) = on; }

constexpr f32 kTurn = std::bit_cast<f32>(0x40c90fd8u);   // 6.28318 (a little under 2 pi, as the PS3 constant)

}  // namespace

// @gow1 000d3d34  (C4Obj::release) of SCR_Sound: out of the ring; the last one stops the sound
void scr_sound_release(C4Obj* o) {
    u8* obj = cmd_obj(o);
    if (!obj) return;
    u8* data = cmd_data(o);
    CombatCtl* c = ctl_of(obj);
    combat_cmd_remove(c, o);
    if (!combat_cmd_find_like(c, o, 2)) actor_stop_sound(reinterpret_cast<Actor*>(obj), fld<be<u32>>(data, 0));
}

// @gow1 000d3e34  (C4Obj::release) of SCR_NoPlayerBars: out of the ring; the last one shows the bars again
void scr_no_player_bars_release(C4Obj* o) {
    u8* obj = cmd_obj(o);
    if (!obj) return;
    CombatCtl* c = ctl_of(obj);
    combat_cmd_remove(c, o);
    if (!combat_cmd_find_like(c, o, 2)) player_bars(1);
}

// @gow1 000d3f1c  (C4Obj::release) of SCR_NoShadow: out of the ring; the last one turns class 0x27 back on
void scr_no_shadow_release(C4Obj* o) {
    u8* obj = cmd_obj(o);
    if (!obj) return;
    CombatCtl* c = ctl_of(obj);
    combat_cmd_remove(c, o);
    if (!combat_cmd_find_like(c, o, 2))
        engine::instance_activate_class(reinterpret_cast<Instance*>(inst_of(obj)), 0x27);
}

// @gow1 000d400c  SCR_NoShadow: the creature's class 0x27 objects off while its move lasts (NB with a stale
// handle the PS3 searches a null controller and goes on through the null object)
void scr_no_shadow(C4Obj* o) {
    u8* obj = cmd_obj(o);
    C4Obj* like = combat_cmd_find_like(obj ? ctl_of(obj) : nullptr, o, 2);
    if (!like) engine::instance_deactivate_class(reinterpret_cast<Instance*>(inst_of(obj)), 0x27);
    o->delay = -1;
    o->release = scr_no_shadow_release;
    combat_cmd_add(ctl_of(obj), o);
}

// @gow1 000d4160  SCR_Sound: the data's sound played on the creature while its move lasts (NB the handle is
// not checked)
void scr_sound(C4Obj* o) {
    u8* obj = cmd_obj(o);
    u8* data = cmd_data(o);
    if (!combat_cmd_find_like(ctl_of(obj), o, 2)) actor_play_sound(reinterpret_cast<Actor*>(obj), fld<be<u32>>(data, 0));
    o->delay = -1;
    o->release = scr_sound_release;
    combat_cmd_add(ctl_of(obj), o);
}

// @gow1 000d4294  SCR_NoPlayerBars: the player's bars hidden while the creature's move lasts (NB with a stale
// handle the ring of a null controller is searched and the add goes through the null object)
void scr_no_player_bars(C4Obj* o) {
    u8* obj = cmd_obj(o);
    if (!combat_cmd_find_like(obj ? ctl_of(obj) : nullptr, o, 2)) player_bars(0);
    o->release = scr_no_player_bars_release;
    o->delay = -1;
    combat_cmd_add(ctl_of(obj), o);
}

// @gow1 000d43c8 @gow1-inline 000d45b4  the aim blend (its tail at 0xd45b4 is a block of this function that
// the function table lists on its own). left / right: the window's ends in radians (left negative)
void aim_blend(f32 left, f32 right, C4Obj* o) {
    u8* obj = cmd_obj(o);
    if (!obj) return;
    CombatCtl* c = ctl_of(obj);
    if (!(u16(fld<be<u16>>(o, 0x44)) & 0x4000)) {
        fld<be<u16>>(o, 0x44) = 0x4000;
        c->_24 = 0.0f;
        c->_28 = 1;
        c->_20 = -1.0f;
    }
    const f32 prev = c->_24;
    u8* ev = c->eval.get();
    f32 len = 0.0f;
    if (u8* clip = ptr<u8>(u32(fld<be<u32>>(ev, 0x3c)))) len = fld<be<f32>>(clip, 0x1c);
    f32 frac = f32(fld<be<f32>>(ev, 0xc)) / len;
    frac = (frac + frac) - 1.0f;
    f32 x;
    if (frac <= -1.0f)   // NaN: 1
        x = -1.0f;
    else if (!(frac < 1.0f))
        x = 1.0f;
    else
        x = frac;

    f32 y = 0.0f;
    u8* target = handle_obj(u32(c->target));
    if (target) {
        u8* me = inst_of(obj);
        u8* it = inst_of(target);
        f32 dx = f32(fld<be<f32>>(it, 0x50)) - f32(fld<be<f32>>(me, 0x50));
        f32 dz = f32(fld<be<f32>>(it, 0x58)) - f32(fld<be<f32>>(me, 0x58));
        f32 dy = 0.0f;
        f32 l = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, 0.0f)));
        if (l != 0.0f) {
            const f32 inv = 1.0f / l;
            dz = dz * inv;
            dx = dx * inv;
            dy = inv * 0.0f;
        }
        // where the creature faces: the negated row 1 of its matrix (+0x40)
        f32 fy = -f32(fld<be<f32>>(me, 0x44));
        f32 fx = -f32(fld<be<f32>>(me, 0x40));
        f32 fz = -f32(fld<be<f32>>(me, 0x48));
        l = std::sqrt(std::fmaf(fz, fz, std::fmaf(fx, fx, fy * fy)));
        if (l != 0.0f) {
            const f32 inv = 1.0f / l;
            fz = fz * inv;
            fx = fx * inv;
            fy = fy * inv;
        }
        const f32 angle = math::acos_poly(std::fmaf(dz, fz, std::fmaf(dx, fx, dy * fy)));
        u8* m = inst_of(obj);
        // which side: the target along row 0 (+0x20)
        const f32 side = std::fmaf(dz, f32(fld<be<f32>>(m, 0x28)),
                                   std::fmaf(dx, f32(fld<be<f32>>(m, 0x20)), dy * f32(fld<be<f32>>(m, 0x24))));
        f32 sign = -1.0f;
        if (!(side < 0.0f)) sign = side > 0.0f ? 1.0f : 0.0f;
        const f32 mid = (right + left) * -0.5f;
        const f32 half = (right - left) * -0.5f;
        const f32 v = std::fmaf(sign, angle, mid) / half;
        if (v <= -1.0f)   // NaN stays NaN
            y = -1.0f;
        else if (v >= 1.0f)
            y = 1.0f;
        else
            y = v;
    }
    c->_20 = x;
    c->_28 = 1;
    c->_24 = std::fmaf(y - prev, engine::pc_ease(0.1f), prev);   // (PC: a tenth a 60 Hz frame)
    combat_apply_blend(c);
}

// @gow1 000d4720  SCR_RightAim: the window from 0 to the data's angle
void scr_right_aim(C4Obj* o) { aim_blend(0.0f, cmd_half(o, 6) / 360.0f * kTurn, o); }

// @gow1 000d4788  SCR_LeftAim: the window from minus the data's angle to 0
void scr_left_aim(C4Obj* o) { aim_blend(cmd_half(o, 6) / -360.0f * kTurn, 0.0f, o); }

// @gow1 000d47f0  SCR_LeftRightAim: the window from minus the data's angle to the angle
void scr_left_right_aim(C4Obj* o) { aim_blend(cmd_half(o, 6) / -360.0f * kTurn, cmd_half(o, 6) / 360.0f * kTurn, o); }

}  // namespace gowc::foe
