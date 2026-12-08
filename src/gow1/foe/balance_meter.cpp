// SuperMedo God of War Collection PC - decompiled GOW1: SCR_BalanceMeter / SCR_BalanceMeterRight (0xe2634-0xe2e24,
// ). Kratos balancing (a beam, a rope): a shared balance value g_balance in -1..1 falls further the more
// it leans ("Meter Fall Rate") and the left stick's x pushes it back ("Input Sensitivity", outside the
// "Dead Zone"); SCR_BalanceMeterRight pushes it by its argument a second. The creature's animation controller
// gets two blend weights: its own animation's phase (-1..1) and the balance; leaning past the "Threshold" the
// creature is let go (0x5f990). The meter commands running are counted (g_balance_meters_running); the last one to end
// stops the creature (0x5fa1c).
#include "gow1/foe/actor_util.h"
#include "gow1/foe/combat_ctl.h"
#include <bit>
#include <cmath>
#include "gow1/foe/foe.h"
#include "gow1/engine/c4_object.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"
#include "gow1/vfs/tweak_template.h"
#include "gow1/vfs/vfs.h"

extern "C" {
// not decompiled yet
extern gowc::u8 g_006d0754[];                            // the pads
extern gowc::be<gowc::f32> g_0052b750;                   // the frame time

gowc::be<gowc::f32> g_balance;                          // @gow1 00561e98 the balance (-1..1)
gowc::be<gowc::f32> g_balance_speed;                          // @gow1 00561e9c its speed
gowc::be<gowc::s32> g_balance_meters_running;                          // @gow1 00561ea0 the meter commands running
gowc::bep<gowc::vfs::TweakTemplate> g_balance_meter_template;   // @gow1 00561ea4 the BalanceMeter template
}

namespace gowc::game {
extern mem::Pool* g_regen_bar_pool;   // 0x561e94 behaviours.cpp: really the BalanceMeter instances' pool
}

namespace gowc::foe {

using engine::C4Obj;
using engine::vcall;

namespace {
template <class T>
T& fld(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }

// the BalanceMeter template's fields
struct BalanceMeter {
    u8 _00[0x14];
    be<f32> sensitivity;    // 0x14 "Input Sensitivity" (8)
    be<f32> fall_rate;      // 0x18 "Meter Fall Rate" (4)
    be<f32> dead_zone;      // 0x1c "Dead Zone" (0.25)
    be<f32> threshold;      // 0x20 "Threshold" (0.5)
};

// The creature's animation controller (and the one of the creature it holds, +0x84) takes the weights
// a (+0x20) and b (+0x24), +0x28 = 1.
// @gow1 000e2710
void set_weights(f32 a, f32 b, void* creature) {
    u8* ctl = vcall<u8*>(creature, 12);
    fld<be<f32>>(ctl, 0x20) = a;
    fld<be<f32>>(ctl, 0x24) = b;
    fld<be<u32>>(ctl, 0x28) = 1;
    combat_apply_blend(combat_ctl(ctl));
    void* other = handle_obj(fld<be<u32>>(ctl, 0x84));
    if (!other) return;
    u8* oc = vcall<u8*>(other, 12);
    if (!oc) return;
    fld<be<f32>>(oc, 0x20) = a;
    fld<be<f32>>(oc, 0x24) = b;
    fld<be<u32>>(oc, 0x28) = 1;
    combat_apply_blend(combat_ctl(oc));
}

// One frame of the balance: the stick's x (-1..1, the dead zone cut out and the rest stretched back to
// -1..1) speeds it up by the sensitivity, the lean by the fall rate; at the edge (|balance| >= 0.99) the lean
// no longer adds and the stick only counts when it pushes back. NB the original then computes the sine and
// cosine of balance * pi/2 and drops them.
// @gow1 000e2850
void balance_step(const BalanceMeter* t) {
    const f32 s = (f32(g_006d0754[0x20]) / 255.0f - 0.5f);
    const f32 stick = s + s;
    const f32 dz = t->dead_zone;
    f32 in;
    if (std::fabs(stick) < dz) {
        in = 0.0f / (1.0f - dz);
    } else {
        const f32 sign = stick < 0.0f ? -1.0f : f32(s32(stick > 0.0f));
        in = (stick - dz * sign) / (1.0f - dz);
    }
    const f32 x = g_balance;
    const f32 dt = g_0052b750;
    if (std::fabs(x) < 0.99f) {
        g_balance_speed = std::fmaf(x * f32(t->fall_rate), dt, g_balance_speed);
    } else if (in * x >= 0.0f) {
        in = 0.0f;
    }
    const f32 v = std::fmaf(in * f32(t->sensitivity), f32(g_0052b750), g_balance_speed);
    g_balance_speed = v;
    f32 nx = std::fmaf(f32(g_0052b750), v, x);
    if (nx <= -1.0f) nx = -1.0f;
    else if (!(nx < 1.0f)) nx = 1.0f;
    g_balance = nx;
}

// @gow1 000e2afc  (C4Obj::release) one meter command fewer; the last one stops the creature (unless the
// command is being torn down)
void balance_meter_release(C4Obj* o) {
    g_balance_meters_running = s32(g_balance_meters_running) - 1;
    if (s32(g_balance_meters_running) != 0) return;
    if (u32(fld<be<u16>>(reinterpret_cast<gowc::u8*>(gowc::engine::c4_obj_parent_level(reinterpret_cast<gowc::engine::ObjHdr*>(o))), 8)) & 2) return;
    if (void* c = cmd_obj(o)) foe::actor_ctl_clear_400(reinterpret_cast<engine::Actor*>(c));
}
}  // namespace

// @gow1 000e2634  a BalanceMeter template instance's defaults
void balance_meter_defaults(u8* t) {
    fld<be<f32>>(t, 0x20) = 0.5f;
    fld<be<f32>>(t, 0x14) = 8.0f;
    fld<be<f32>>(t, 0x18) = 4.0f;
    fld<be<f32>>(t, 0x1c) = 0.25f;
}

// @gow1 000e2a50  a BalanceMeter template instance freed
void balance_meter_free(void* p) { mem::pool_free(game::g_regen_bar_pool, p); }

// @gow1 000e2a80  a BalanceMeter template instance (0x24 bytes; the pool made on first use)
void* balance_meter_alloc() {
    if (!game::g_regen_bar_pool) game::g_regen_bar_pool = vfs::pool_for(0x24);
    return mem::pool_alloc(game::g_regen_bar_pool);
}

// @gow1 000e2bb4  SCR_BalanceMeterRight: the balance's speed grows by the argument (data +6) a second
void scr_balance_meter_right(C4Obj* o) {
    g_balance_speed = std::fmaf(cmd_half(o, 6), f32(g_0052b750), g_balance_speed);
}

// @gow1 000e2c04  SCR_BalanceMeter (each frame): on its first run the command is counted (the first one zeroes
// the balance), its release set and the weights put at -1 / the balance; then one balance step, the creature
// let go past the threshold, and the weights: its animation's phase (2 * time / length - 1, clamped to -1..1)
// and the balance (NB the handle is not checked)
void scr_balance_meter(C4Obj* o) {
    void* c = cmd_obj(o);
    if (!(u16(o->flags) & 0x4000)) {
        o->flags = 0x4000;
        o->release = balance_meter_release;
        g_balance_meters_running = s32(g_balance_meters_running) + 1;
        if (s32(g_balance_meters_running) == 1) {
            g_balance_speed = 0.0f;
            g_balance = 0.0f;
        }
        set_weights(-1.0f, g_balance, c);
    }
    auto* t = reinterpret_cast<BalanceMeter*>(vfs::template_instance(g_balance_meter_template.get(), s32(fld<be<u32>>(o, 0x68)), true));
    balance_step(t);
    if (f32(t->threshold) <= std::fabs(f32(g_balance))) foe::actor_ctl_set_400(reinterpret_cast<engine::Actor*>(c));
    u8* e = fld<bep<u8>>(vcall<u8*>(c, 12), 0x5c).get();
    f32 len = 0.0f;
    if (u8* src = fld<bep<u8>>(e, 0x3c).get()) len = fld<be<f32>>(src, 0x1c);
    const f32 ph = f32(fld<be<f32>>(e, 0xc)) / len;
    f32 w = (ph + ph) - 1.0f;
    if (w <= -1.0f) w = -1.0f;
    else if (!(w < 1.0f)) w = 1.0f;
    set_weights(w, g_balance, c);
}

}  // namespace gowc::foe
