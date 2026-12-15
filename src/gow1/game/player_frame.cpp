// SuperMedo God of War Collection PC - decompiled GOW1: the pieces of the hero's frame (player.cpp
// player_frame 0x7a3a4): the stats refresh, the stick-shake meter, the tutorial hints, the magic select on
// the d-pad.
#include "gow1/foe/combat_ctl.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <initializer_list>

#include "gow1/engine/channel_set.h"
#include "gow1/render/video.h"
#include "gow1/engine/coll_query.h"
#include "gow1/engine/collision.h"
#include "gow1/game/creature_aura.h"
#include "gow1/magic/berserk_blade.h"
#include "gow1/magic/magic.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/rumble.h"
#include "gow1/engine/object.h"
#include "gow1/engine/model.h"
#include "gow1/game/actor.h"
#include "gow1/game/game_object.h"
#include "gow1/game/player.h"
#include "gow1/game/level_system.h"
#include "gow1/game/script_entities.h"
#include "gow1/foe/actor_util.h"
#include "gow1/foe/fight_grid.h"
#include "gow1/platform/trophy.h"
#include "gow1/rope/creature.h"
#include "gow1/vfs/tweak_template.h"
#include "gow1/harness/harness_gow1.h"

extern "C" {
// not decompiled yet
extern gowc::u8 g_0052bbc0[0x2c];                          // +0x28: the float max
extern gowc::be<gowc::u32> g_00539c60;                     // offset of the second flag word in a collision material
extern gowc::bep<gowc::engine::ObjClass> g_00563984;       // the default level
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053afa0;   // the Sold (creature) template
extern gowc::u8 g_0053aaa4[0x294];                         // the player's state (0x53a710 + 0x394)
extern gowc::be<gowc::f32> g_0052b750;                     // the frame step (60ths)
extern gowc::be<gowc::s32> g_0053b080;                     // the game flow state (0xe: the death screen)
extern gowc::be<gowc::u32> g_player_obj;                   // the player object (player.cpp)
}

namespace gowc::game {

struct PlayerStatsTweaks;
extern PlayerStatsTweaks g_player_stats_tweaks;   // 0x53a710 effects_misc.cpp
f32 player_health_full(PlayerCtl* p);              // 0x72118 player.cpp
void prompt_queue_show(s32 id, f32 time, u32 flag, u32 arg);   // 0xa286c game_start.cpp
s32 game_msg_lookup(u32 id, be<u32>* first);                   // 0x2d054 game_object.cpp

}  // namespace gowc::game

namespace gowc::engine {
struct C26Obj;
void c26_obj_play(C26Obj* o, u32 sound);   // 0x1af2f0 level_sets.cpp
}  // namespace gowc::engine

namespace gowc::rope {
void creature_set_template(Creature* s, vfs::TemplateInstance* t);   // 0x80bb4 bar_soldier.cpp
}

namespace gowc::game {

namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
u8* stats() { return reinterpret_cast<u8*>(&g_player_stats_tweaks); }
// a byte of the PS3's player block at 0x53a710 + off (the stats tweaks, then the player's state at +0x394)
u8* sv(u32 off) { return player_block_at(off); }
template <class T>
T& svar(u32 off) { return *reinterpret_cast<T*>(sv(off)); }
Game* game() { return g_game_statics.game.get(); }
s16 load_s16(const u8* p) { return s16(*reinterpret_cast<const be<s16>*>(p)); }
}  // namespace

// @gow1 000765b0  the stats' levels changed (+0x38c): the hero creature put on its Sold entry again, its
// full health set, and its health cut down to it
void player_levels_refresh(PlayerCtl* p) {
    if (u32(svar<be<u32>>(0x38c)) == 0) return;
    svar<be<u32>>(0x38c) = 0u;
    rope::Creature* c = p->creature;
    vfs::TemplateInstance* t = vfs::template_instance(g_0053afa0.get(), u16(s32(svar<be<s32>>(0x48))), true);
    rope::creature_set_template(c, t);
    const f32 full = player_health_full(p);
    c->_168 = full;
    if (f32(c->_164) > full) engine::actor_set_164(c, full);
}

// @gow1 0007222c  the stick-shake meter (+0x50): each stick's travel since the last frame, weighted more the
// nearer the stick is to its centre ((1 - |s|) * 0.6 + 1) * 0.2, the larger of the two added; the meter then
// drains by the stats' rate (+0x4c) a frame and stays at 0 or above
void player_stick_shake(PlayerCtl* p) {
    if (game_var0() != 0 || u32(at<be<u32>>(p, 0x10)) != 0) return;
    const u8* pad = ptr<u8>(u32(at<be<u32>>(ptr<u8>(u32(at<be<u32>>(ptr<u8>(u32(g_player_obj)), 8))), 4)));
    const f32 lx = at<be<f32>>(const_cast<u8*>(pad), 0x38), ly = at<be<f32>>(const_cast<u8*>(pad), 0x3c);
    const f32 rx = at<be<f32>>(const_cast<u8*>(pad), 0x58), ry = at<be<f32>>(const_cast<u8*>(pad), 0x5c);
    const f32 dlx = lx - f32(at<be<f32>>(p, 0x54));
    at<be<f32>>(p, 0x54) = lx;
    const f32 dly = ly - f32(at<be<f32>>(p, 0x58));
    at<be<f32>>(p, 0x58) = ly;
    const f32 drx = rx - f32(at<be<f32>>(p, 0x5c));
    at<be<f32>>(p, 0x5c) = rx;
    const f32 dry = ry - f32(at<be<f32>>(p, 0x60));
    at<be<f32>>(p, 0x60) = ry;
    const f32 wl = std::fmaf(1.0f - std::sqrt(std::fmaf(lx, lx, ly * ly)), 0.6f, 1.0f) * 0.2f;
    const f32 wr = std::fmaf(1.0f - std::sqrt(std::fmaf(rx, rx, ry * ry)), 0.6f, 1.0f) * 0.2f;
    f32 a = wl * std::sqrt(std::fmaf(dlx, dlx, dly * dly));
    const f32 b = wr * std::sqrt(std::fmaf(drx, drx, dry * dry));
    if (!(a > b)) a = b;
    // port debug aid (GOWC_AUTOQTE=1 / harness var "auto_qte"): the stick shaken full left / full right every frame (the
    // travel 2 at weight 0.2), so the shake-out links (Medusa's stone, move 121 -> 122) pass at once
    const bool auto_shake = harness::g_var_auto_qte.get() != 0;
    if (auto_shake && !(a > 0.4f)) a = 0.4f;
    f32 m = a + f32(at<be<f32>>(p, 0x50));
    at<be<f32>>(p, 0x50) = m;
    m = m - f32(svar<be<f32>>(0x4c)) * f32(g_0052b750);
    at<be<f32>>(p, 0x50) = m;
    if (m < 0.0f) at<be<f32>>(p, 0x50) = 0.0f;
}

// @gow1 00072670  tutorial hint `n` (message 500 + n) queued once, after two seconds of play (+0x3e0): each
// hint has its bit in +0x3e4; hint 1 waits for its third call (+0x3e8), hint 19 for its eighth (+0x3e9)
void player_hint(PlayerCtl*, u32 n) {
    const u32 bit = (n & 0x20) ? 0u : (1u << (n & 0x1f));
    if (f32(svar<be<f32>>(0x3e0)) < 2.0f) return;
    if (bit & u32(svar<be<u32>>(0x3e4))) return;
    if (n == 1) {
        svar<u8>(0x3e8) = u8(svar<u8>(0x3e8) + 1);
        if (svar<u8>(0x3e8) <= 2) return;
    } else if (n == 0x13) {
        svar<u8>(0x3e9) = u8(svar<u8>(0x3e9) + 1);
        if (svar<u8>(0x3e9) <= 7) return;
    }
    svar<be<u32>>(0x3e4) = bit | u32(svar<be<u32>>(0x3e4));
    const s32 id = s32(n + 500);
    if (game_msg_lookup(u32(id), nullptr) > 0) prompt_queue_show(id, 0.0f, 0, 0);
}

// @gow1 00072764  hint 10 while the creature's +0x28c is between 0.7 and 0.8 (and inside 0..8)
void player_hint_10(PlayerCtl* p) {
    const f32 v = p->creature->_28c;
    if (!(v > 0.0f)) return;
    if (!(v < 8.0f)) return;
    if (!(v > 0.7f)) return;
    if (!(v < 0.8f)) return;
    player_hint(p, 10);
}

namespace {
const char* const k_magic_select_sounds[4] = {   // @gow1 004d03f4 (magic 3..6)
    "SND_SELECT_LIGHTNING", "SND_SELECT_MEDUSA", "SND_SELECT_BOLT", "SND_SELECT_RTD",
};
}  // namespace

// @gow1 000728c8  magic `m` (3..6) picked: owned (+0x416 bit m-1): its sound when it was not the one
// selected (+0x412), then selected; not owned: the null sound. The HUD is redrawn (+0x1b0)
void player_magic_pick(PlayerCtl* p, u32 m) {
    if ((s32(u16(svar<be<u16>>(0x416))) >> ((m - 1) & 0x3f)) & 1) {
        if (u32(svar<u8>(0x412)) != m) {
            game_play_sound(game(), 0, k_magic_select_sounds[s32(m * 4 - 12) / 4]);
            svar<u8>(0x412) = u8(m);
        }
    } else {
        game_play_sound(game(), 0, "SND_SELECT_NULL");
    }
    at<be<u32>>(p, 0x1b0) = 1u;
}

// @gow1 0007299c  the d-pad's new presses (the controls' +0x14 less +0x18) pick a magic: bit 26 → 3, bit 27
// → 4, bit 29 → 5, bit 28 → 6
void player_magic_select(PlayerCtl* p) {
    if (game_var0() != 0 || u32(at<be<u32>>(p, 0x10)) != 0) return;
    u8* js = static_cast<u8*>(p->joints.get());
    const u32 pressed = u32(at<be<u32>>(js, 0x14)) & ~u32(at<be<u32>>(js, 0x18));
    if (pressed & 0x04000000u) {
        player_magic_pick(p, 3);
    } else if (pressed & 0x08000000u) {
        player_magic_pick(p, 4);
    } else if (pressed & 0x20000000u) {
        player_magic_pick(p, 5);
    } else if (pressed & 0x10000000u) {
        player_magic_pick(p, 6);
    }
}

// @gow1 0007a094  the hero's fight grid (+0x98) placed where he stands (as the AI's 0x3ce3c does for a group),
// unless he dangles or flies (state 0x4c): on the joint he stands on (+0x238's model, joint +0x23c), upright
// at his instance's position, or climbing / swimming along the wall normal (+0x20c, as row 1) with the
// centre raised to his middle (slot 23 x8)
void player_grid_place(PlayerCtl* p) {
    rope::Creature* c = p->creature;
    const u32 st0 = c->state;
    if (st0 & 0x4c) return;
    alignas(16) engine::Mat4 jl;
    const engine::Mat4* joint = nullptr;
    if (u32 n = at<be<u32>>(c, 0x238)) {
        if (auto* m = ptr<engine::Model>(u32(at<be<u32>>(ptr<u8>(n), 0xfc)))) {
            const s32 j = at<be<s32>>(c, 0x23c);
            if (u64(m->stamp) != u64(engine::g_xform_stamp)) engine::model_update(m, engine::g_xform_stamp);
            jl = m->world_joints.get()[j];
            joint = &jl;
        }
    }
    engine::Mat4 b;
    const u32 st = c->state;
    u8* in = reinterpret_cast<u8*>(c->instance.get());
    auto set = [&b](int i, f32 v) { b.m[i] = v; };
    if ((st & 0x20) || (st & 0x10)) {
        const f32 nx = at<be<f32>>(c, 0x20c), ny = at<be<f32>>(c, 0x210);
        const f32 nz = at<be<f32>>(c, 0x214), nw = at<be<f32>>(c, 0x218);
        const f32 x0 = nx * 0.0f, y0 = ny * 0.0f;
        const f32 x = f32(at<be<f32>>(in, 0x50)) + 0.0f, y = at<be<f32>>(in, 0x54);
        const f32 z = f32(at<be<f32>>(in, 0x58)) + 0.0f, w = f32(at<be<f32>>(in, 0x5c)) + 0.0f;
        const f32 h = engine::vcall<f32>(c, 23);
        const f32 v[16] = {y0 - nz, std::fmaf(nz, 0.0f, -x0), nx - y0, 0.0f, nx, ny, nz, nw,
                           0.0f, 1.0f, 0.0f, 0.0f, x, std::fmaf(h, 8.0f, y), z, w};
        for (int i = 0; i < 16; ++i) set(i, v[i]);
    } else {
        const f32 v[16] = {1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f,
                           at<be<f32>>(in, 0x50), at<be<f32>>(in, 0x54), at<be<f32>>(in, 0x58), at<be<f32>>(in, 0x5c)};
        for (int i = 0; i < 16; ++i) set(i, v[i]);
    }
    foe::grid_place(&p->xform, joint, b);
}

// @gow1 00072a74  the low-health heartbeat: below the stats' threshold (+0x300) "SND_LOWHEALTH" plays on the
// hero's sound node, the wait between beats (+0x78) going from +0x30c towards +0x304 and the volume from 1024
// towards +0x308 as health falls; once dead the beat slows from +0x30c to +0x310 over +0x314 seconds of the
// death time (+0x7c) and then stops
void player_low_health(PlayerCtl* p) {
    if (s32(g_0053b080) != 0xe) {
        if (game_var0() != 0) return;
        if (u32(at<be<u32>>(p, 0x10)) != 0) return;
    }
    const f32 hp = p->creature->_164;
    be<f32>& wait = at<be<f32>>(p, 0x78);
    be<f32>& dead_time = at<be<f32>>(p, 0x7c);
    if (hp == 0.0f) dead_time = f32(dead_time) + f32(g_0052b750);
    const f32 thr = svar<be<f32>>(0x300);
    if (!(hp < thr)) {
        wait = 0.0f;
        return;
    }
    wait = f32(wait) - f32(g_0052b750);
    if (!(f32(wait) <= 0.0f)) return;
    f32 period, volume;
    const f32 slow = svar<be<f32>>(0x30c);
    if (hp == 0.0f) {
        const f32 r = f32(dead_time) / f32(svar<be<f32>>(0x314));
        if (r > 1.0f) return;
        period = slow - r * (slow - f32(svar<be<f32>>(0x310)));
        volume = 1024.0f;
    } else {
        f32 r = hp / thr;
        if (r < 0.0f) r = 0.0f;
        period = slow - r * (slow - f32(svar<be<f32>>(0x304)));
        volume = 1024.0f - r * (1024.0f - f32(svar<be<f32>>(0x308)));
    }
    wait = 1.0f / period;
    void* snd = engine::find_named("SND_LOWHEALTH");
    if (!snd) return;
    auto* node = reinterpret_cast<engine::C26Obj*>(p->body.get());
    engine::c26_obj_play(node, addr_of(snd));
    engine::c26_obj_set_flags(p->body.get(), u32(s32(volume)));
}

// @gow1 00073a8c  the pads' button bits (the controls' channel set) turned into the hero's commands (+0x30
// of its move input, slot 10): the commands kept are masked to 0x1ff7; while the hero hangs or climbs
// (state 0x380) the climb bits, otherwise the attack / grab / jump bits with two-frame repeats held in the
// player's state (+0x634 grab, +0x65c light attack) while the combat control is busy (+0x4c); in a swim or
// float (state 0x400) the dive bit, and the "can grab" hint when the creature's grab target is free
void player_commands(PlayerCtl* p) {
    if (u32(at<be<u32>>(p, 0x10)) != 0) return;
    rope::Creature* c = p->creature;
    be<u32>& cmd = at<be<u32>>(engine::vcall<u8*>(c, 10), 0x30);
    cmd = u32(cmd) & 0xffffe008u;
    auto* js = reinterpret_cast<engine::ChannelSet*>(p->joints.get());
    auto held = [js] { return u32(js->bits); };
    auto pressed = [js] { return u32(js->bits) & ~u32(js->prev_bits); };
    auto set = [&cmd](u32 b) { cmd = u32(cmd) | b; };
    if (game_var0() != 0) {
        if (pressed() & 0x100000) set(0x80);
        return;
    }
    if (u32(c->state) & 0x380) {
        player_hint(p, 6);
        if (held() & 0x1000) set(0x40);
        if ((held() & 0x2000) || (held() & 0x4000)) set(0x20);
        if ((u32(c->state) & 0x200) && (held() & 0x800)) set(0x800);
    }
    if (!(u32(c->state) & 0x400)) {
        be<u32>& rumble_hint = svar<be<u32>>(0x658);
        if (u32(rumble_hint) != 0) {
            if (!(u32(c->state) & 4) && !(u32(c->state) & 8))
                rumble_hint = 0u;
            else
                engine::pad_set_actuator(js->owner.get(), 5, 0);
        }
        if (held() & 0x100000) set(0x100);
        be<u32>& grab_repeat = svar<be<u32>>(0x634);
        if (pressed() & 0x100000) {
            if (u32(at<be<u32>>(engine::vcall<u8*>(c, 12), 0x4c)) != 0) grab_repeat = 2u;
            set(0x80);
        } else if (u32(grab_repeat) != 0) {
            if (!(u32(c->state) & 0x4000)) set(0x80);
            grab_repeat = u32(grab_repeat) - 1;
        }
        if (pressed() & 0x80000) set(0x1000);
    } else {
        if (held() & 0x40000) set(0x10);
        u8* m = engine::vcall<u8*>(c, 6);
        if (u32(at<be<u32>>(ptr<u8>(u32(at<be<u32>>(m, 0x2b0))), 8)) != 0 && !(u32(at<be<u32>>(m, 0x2a0)) & 1) &&
            !(u32(at<be<u32>>(m, 0x2a0)) & 4)) {
            player_hint(p, 0x11);
            svar<be<u32>>(0x658) = 1u;
        }
    }
    if (pressed() & 0x200000) set(0x200);
    if (!(u32(c->state) & 0x4000)) {
        be<u32>& attack_repeat = svar<be<u32>>(0x65c);
        if (pressed() & 0x200) {
            if (u32(at<be<u32>>(engine::vcall<u8*>(c, 12), 0x4c)) != 0) attack_repeat = 2u;
            set(1);
        } else if (u32(attack_repeat) != 0) {
            if (!(u32(c->state) & 4)) set(1);
            attack_repeat = u32(attack_repeat) - 1;
        }
    } else {
        if (u32(c->_180) & 2)
            player_hint(p, 0);
        else if (u32(c->_180) == 1)
            player_hint(p, 3);
        if (held() & 0x400) set(0x400);
    }
}

// @gow1 000727a4  the red orbs (+0x3fc) set to n (at most 60000); with orbs and the next level's cost
// (+0x408) past 1499 and no upgrade screen up (+0x40c, +0x410, +0x411) the "level up" hint (0x12) is shown,
// with its sound the first time
void player_set_orbs(PlayerCtl* p, s32 n) {
    const u32 v = n > 59999 ? 60000u : u32(n);
    svar<be<u16>>(0x3fc) = u16(v);
    if (s32(u16(svar<be<u16>>(0x408))) + s32(u16(v)) <= 0x5db) return;
    if (*sv(0x411) != 0 || u32(svar<be<u32>>(0x40c)) != 0 || *sv(0x410) != 0) return;
    if (!(u32(svar<be<u32>>(0x3e4)) & 0x40000)) game_play_sound(game(), 0, "SND_LEVELUPCARD");
    player_hint(p, 0x12);
}

// @gow1 00072874  orbs given for something (+0x1bc the amount, +0x1c0 the message shown with it)
void player_give_orbs(PlayerCtl* p, s32 n, s32 msg) {
    at<be<s32>>(p, 0x1c0) = msg;
    at<be<s32>>(p, 0x1bc) = n;
    player_set_orbs(p, s32(u16(svar<be<u16>>(0x3fc))) + n);
}

// @gow1 00072898  a combo reward entry: +0x14 the orbs, +0x18 its message
void player_combo_reward(vfs::TemplateInstance* t) {
    u8* e = reinterpret_cast<u8*>(t);
    player_give_orbs(ptr<PlayerCtl>(u32(svar<be<u32>>(0x628))), s32(f32(at<be<f32>>(e, 0x14))),
                     s32(at<be<s32>>(e, 0x18)));
}

// @gow1 00074994  a stat given (a breakable's or a chest's): 0 nothing, 0xf the actor's +0x164 filled to its
// +0x168, 0x10 the stats' +0x3f0 set from their table at +0x14 by the byte at +0x40b, any other one more
// of item `stat` (0x7346c, with `arg`)
void player_stat_give(PlayerCtl* p, s32 stat, u32 arg) {
    if (stat == 0xf) {
        auto* a = ptr<engine::Actor>(u32(at<be<u32>>(ptr<u8>(u32(svar<be<u32>>(0x628))), 4)));
        engine::actor_set_164(a, f32(a->_168));
        return;
    }
    if (stat == 0x10) {
        svar<be<f32>>(0x3f0) = f32(svar<be<f32>>(0x14 + u32(svar<u8>(0x40b)) * 4));
        return;
    }
    if (stat == 0) return;
    player_item_add(p, u32(stat), 1, s32(arg));
}

// @gow1 00072c20  the hit counter: hits (+0x64) count while hits keep coming (bit 2 of +0xc each hit; the
// time since the last, +0x6c, past the stats' +0x38 ends the run); every threshold of the stats' table
// (+0x318, 20 pairs of hits and reward entry) passed gives its reward; the HUD shows the count (or the orbs
// given) and 100 / 200 hits unlock their trophies
void player_hit_counter(PlayerCtl* p) {
    if (game_var0() != 0 || u32(at<be<u32>>(p, 0x10)) != 0) return;
    if (f32(p->creature->_164) < 1.0f) return;
    be<u32>& flags = p->_0c;
    be<f32>& since = at<be<f32>>(p, 0x6c);
    be<s32>& hits = at<be<s32>>(p, 0x64);
    be<s32>& shown = at<be<s32>>(p, 0x68);
    const bool hit = (u32(flags) & 4) != 0;
    flags = u32(flags) & ~4u;
    if (!hit) since = f32(since) + f32(g_0052b750);
    s32 n;
    if (f32(since) >= f32(svar<be<f32>>(0x38))) {
        n = 0;
        hits = 0;
    } else {
        n = hits;
        const s32 last = shown;
        if (n > last) {
            s32 reward = -1;
            const u8* t = sv(0x318);
            for (int i = 0; i < 20; ++i, t += 4) {
                const s32 at_hits = s16(load_s16(t));
                if (n < at_hits) break;
                if (last < at_hits) reward = s16(load_s16(t + 2));
            }
            if (reward >= 0) {
                player_combo_reward(vfs::template_instance(ptr<vfs::TweakTemplate>(u32(svar<be<u32>>(0x638))),
                                                           u16(reward), true));
                n = hits;
            }
        }
    }
    const s32 given = at<be<s32>>(p, 0x1bc);
    if (given != 0 || n != 1) {
        game_hit_counter(game(), given != 0 ? 2u : 1u, n, given, at<be<s32>>(p, 0x1c0));
        n = hits;
        if (n > 199)
            platform::trophy_unlock(0x1c);
        else if (n > 99)
            platform::trophy_unlock(0x13);
        n = hits;
    }
    shown = n;
    at<be<s32>>(p, 0x1bc) = 0;
    at<be<s32>>(p, 0x1c0) = 0;
}

// @gow1 000784d0  the berserk blade in Kratos's hand (only with ctl +0x0c bit 0x20): made on the first frame,
// put away for good in some attack states (state 0x400 with 0x20000; 0x20 without 0x400000 / 0x300000),
// hidden (deactivated, the aura's two slots shown) while the creature is in a state that hides it, else shown
// (the aura hidden). While shown and the combat channel 10 is on, a segment 32 units back along the blade's
// row 2 against the level makes the hit effect where it touches.
void player_berserk_blade(PlayerCtl* p) {
    if (!(u32(p->_0c) & 0x20)) return;
    engine::Instance* blade = magic::g_berserk_blade.get();
    if (!blade) {
        magic::berserk_blade_enable(1);
        blade = magic::g_berserk_blade.get();
        if (!blade) return;
    }
    rope::Creature* c = p->creature.get();
    const u32 st = c->state;
    const bool put_away = ((st & 0x400) && (st & 0x20000)) || ((st & 0x20) && !(st & 0x400000) && !(st & 0x300000));
    if (put_away) {
        magic::berserk_blade_enable(0);
    } else if (u32(magic::g_berserk_blade_hidden) != 0 || (st & 0x4000) || (st & 0x400) || (st & 0x10) || (st & 0x380) ||
               (st & 0x80000) || (st & 0x20) || (u32(c->flags) & 0x800000)) {
        if (!(u16(blade->state) & engine::kObjStateActive)) return;
        engine::ObjClass* k = engine::obj_class_of(blade);
        k->vt->deactivate(k, blade);
        auto* aura = engine::vcall<CreatureAura*>(c, 13);
        aura_show(aura, 0);
        aura_show(aura, 1);
    } else if (!(u16(blade->state) & engine::kObjStateActive)) {
        engine::ObjClass* k = engine::obj_class_of(blade);
        k->vt->activate(k, blade);
        auto* aura = engine::vcall<CreatureAura*>(c, 13);
        aura_hide(aura, 0);
        aura_hide(aura, 1);
    }
    // (the blade read before a put-away, as the PS3 keeps it in a register)
    if (!(u16(blade->state) & engine::kObjStateActive)) return;
    if (foe::combat_move_damage(engine::vcall<foe::CombatCtl*>(c, 12), 10) == 0.0f) return;
    const engine::Mat4* m = &blade->local;
    if (s16(blade->joint) != -1) {
        if (u64(blade->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(blade, engine::g_xform_stamp);
        m = &blade->world;
    }
    const engine::Mat4 t = *m;
    const engine::Vec4 from{t.m[12], t.m[13], t.m[14], t.m[15]};
    const engine::Vec4 to{f32(t.m[12]) - (f32(t.m[8]) + f32(t.m[8])) * 16.0f,
                          f32(t.m[13]) - (f32(t.m[9]) + f32(t.m[9])) * 16.0f,
                          f32(t.m[14]) - (f32(t.m[10]) + f32(t.m[10])) * 16.0f,
                          f32(t.m[15]) - (f32(t.m[11]) + f32(t.m[11])) * 16.0f};
    engine::CollQuery& q = engine::g_coll_query;
    q._00 = 0xff9ce00fu;
    q._10[5] = 0;
    q.mask = 0x0b130000u;
    q.flags = 2;
    q._10[1] = addr_of(c->instance.get());
    q.report = nullptr;
    q._10[0] = 0;
    q._10[2] = 0;
    q._10[3] = 0;
    q._10[4] = 0;
    if (engine::level_hit_segment(g_00563984.get(), from, to) == 0) return;
    u8* aura = engine::vcall<u8*>(c, 13);
    const engine::CollHit& h = engine::g_coll_hit;
    const s32 mat = s32(u32(*ptr<be<u32>>(u32(h.material) + u32(g_00539c60))));
    foe::weapon_slot_spark(aura + 0x38, reinterpret_cast<u8*>(c), mat, h.point, h.normal, ptr<engine::ObjClass>(u32(h.group)));
}

// @gow1 00072148  the meter bar is to come up: the stats changed this frame (+0x1b0), not with ctl bit 8
s32 player_bar_changed(PlayerCtl* p) {
    if (u32(p->_0c) & 8) return 0;
    return s32(at<be<u32>>(p, 0x1b0));
}

namespace {
// fctiwz: truncation toward 0, saturating (NaN gives the minimum)
s32 trunc_s32(f32 v) {
    if (v != v) return INT32_MIN;
    if (v >= 2147483648.0f) return INT32_MAX;
    if (v < -2147483648.0f) return INT32_MIN;
    return s32(v);
}
be<u32>& gw(Game* g, u32 off) { return *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(g) + off); }
// the meter bar (+0x157c, MeterBar_Event +0x210) taken down
void meter_bar_hide(Game* g) {
    gw(g, 0x210) = 0u;
    gw(g, 0x157c) = 0u;
    game_prompts_redraw(g);
    gw(g, 0x1580) = 0u;
}
}  // namespace

// @gow1 00076928  the HUD fed from the hero (only with the game's interface (+0x1574 2) and no interface event
// pending): without a hero to show (game var 0, ctl +0x10, health below 1) the HUD comes down. Any change of
// health, its top, magic, its top, red orbs or the selected magic (or the magic charging +0x3f8) brings the
// meter bar up for the stats' +0x3c seconds (ctl +0x1b4 counts down while it is up); then HealthMeter_Value,
// MagicMeter_Value, PowerOrb_Count, the magic bar's light, CoolMeter (the rage of the gods meter, mode 3/2 while
// ctl bit 2, 1 with a charged god power), the magic pick-up icon, the shard / statue counts and the magics owned.
void player_hud(PlayerCtl* p) {
    if (s32(gw(game(), 0x20c)) != -1) return;     // InterfaceStyle_Event
    if (u32(gw(game(), 0x1574)) != 2) return;
    rope::Creature* c = p->creature.get();
    if (game_var0() != 0 || u32(at<be<u32>>(p, 0x10)) != 0 || f32(c->_164) < 1.0f) {
        game_hud_off(game(), 1);
        return;
    }
    const f32 health = c->_164;
    const f32 health_top = c->_168;
    const f32 magic = svar<be<f32>>(0x3f0);
    const u32 orbs = svar<be<u16>>(0x3fc);
    const f32 magic_top = svar<be<f32>>(0x14 + 4 * u32(*sv(0x40b)));
    u8* cc = engine::vcall<u8*>(c, 12);
    const bool same = u32(at<be<u32>>(cc, 0x4c)) == 0 && f32(svar<be<f32>>(0x3f8)) == 0.0f &&
                      u32(at<be<u32>>(p, 0x1b0)) == 0 && s32(*sv(0x412)) == s32(svar<be<u32>>(0x6d4)) &&
                      health == f32(svar<be<f32>>(0x6d8)) && health_top == f32(svar<be<f32>>(0x6dc)) &&
                      magic == f32(svar<be<f32>>(0x6e0)) && magic_top == f32(svar<be<f32>>(0x6e4)) &&
                      s32(orbs) == s32(svar<be<u32>>(0x6e8));
    if (!same) {
        svar<be<u32>>(0x6d4) = u32(*sv(0x412));
        svar<be<f32>>(0x6dc) = health_top;
        svar<be<f32>>(0x6e4) = magic_top;
        svar<be<f32>>(0x6d8) = health;
        svar<be<f32>>(0x6e0) = magic;
        svar<be<u32>>(0x6e8) = orbs;
        at<be<f32>>(p, 0x1b4) = f32(svar<be<f32>>(0x3c));
        at<be<u32>>(p, 0x1b0) = 1u;
    } else if (u32(gw(game(), 0x157c)) == 0) {
        at<be<f32>>(p, 0x1b4) = 0.0f;
    } else {
        const f32 t = at<be<f32>>(p, 0x1b4);
        if (t > 0.0f) {
            const f32 left = t - f32(g_0052b750);
            at<be<f32>>(p, 0x1b4) = left;
            if (left <= 0.0f && u32(gw(game(), 0x157c)) != 0) meter_bar_hide(game());
        }
    }

    bool bar_raised = false;
    if (u32(at<be<u32>>(p, 0x1b8)) != 0) {
        if (player_bar_changed(p) != 0 && u32(gw(game(), 0x157c)) == 0) {
            Game* g = game();
            gw(g, 0x157c) = 1u;
            gw(g, 0x210) = 1u;
            bar_raised = true;
            game_prompts_redraw(g);
            gw(g, 0x1580) = 0u;
        }
    } else if (u32(gw(game(), 0x157c)) != 0) {
        meter_bar_hide(game());
    }
    at<be<u32>>(p, 0x1b0) = 0u;

    Game* g = game();
    if (s32(gw(g, 0x14)) != trunc_s32(health)) {   // HealthMeter_Value
        gw(g, 0x14) = u32(trunc_s32(health));
        gw(g, 0x214) = 2u;
        game_prompts_redraw(g);
    }
    g = game();
    if (s32(gw(g, 0x18)) != trunc_s32(magic)) {    // MagicMeter_Value
        gw(g, 0x18) = u32(trunc_s32(magic));
        gw(g, 0x218) = 2u;
        game_prompts_redraw(g);
    }
    g = game();
    if (s32(gw(g, 0x1d0)) != s32(orbs)) {          // PowerOrb_Count
        gw(g, 0x1d0) = orbs;
        gw(g, 0x21c) = 2u;
        game_prompts_redraw(g);
    }
    g = game();
    const u32 lit = f32(svar<be<f32>>(0x3f8)) != 0.0f ? 1u : 0u;
    if (u32(gw(g, 0x1580)) != lit) {
        gw(g, 0x218) = lit;   // (MagicMeter_Event)
        gw(g, 0x1580) = lit;
        game_prompts_redraw(g);
    }
    g = game();
    const s32 cool = trunc_s32(svar<be<f32>>(0x3f4));
    u32 mode = 0;
    if (u32(gw(g, 0x152c)) == 0 && u32(gw(g, 0x1528)) == 0) {
        if (u32(p->_0c) & 2) {
            const f32 lo = svar<be<f32>>(0x2c8);
            const f32 mark = std::fmaf(f32(svar<be<f32>>(0x2c4)) - lo, 0.25f, lo);
            mode = mark > f32(cool) ? 3u : 2u;
        } else if (u32(gw(g, 0x157c)) != 0 && cool > 0) {
            const u32 b = *sv(0x411);
            mode = s32(svar<be<u32>>(b * 0x48 + 0x88)) != 0 ? 1u : 0u;
        }
    }
    if (u32(gw(g, 0x159c)) != mode || s32(gw(g, 0x34)) != cool) {   // CoolMeter_Value
        gw(g, 0x34) = u32(cool);
        gw(g, 0x159c) = mode;
        gw(g, 0x244) = mode;   // CoolMeter_Event
        game_prompts_redraw(g);
    }
    u32 pick = *sv(0x412);
    if (pick != 0) {
        be<u32> ready;
        magic::magic_ready(p, &ready);
        pick = pick * 2 - (u32(ready) != 0 ? 1u : 0u);
    }
    g = game();
    if (bar_raised || u32(gw(g, 0x1570)) != pick) {
        gw(g, 0x224) = pick;   // PickUp_Event
        gw(g, 0x1570) = pick;
        game_prompts_redraw(g);
    }
    gw(game(), 0x60) = u32(*sv(0x413));   // HealthShard_Count
    gw(game(), 0x64) = u32(*sv(0x414));   // MagicShard_Count
    gw(game(), 0x68) = u32(*sv(0x415));   // SirenPiece_Count
    gw(game(), 0x6c) = (u32(svar<be<u16>>(0x416)) >> 8) & 1;   // Trident_Status
    gw(game(), 0x70) = (u32(svar<be<u16>>(0x416)) >> 2) & 1;   // Lightning_Status
    gw(game(), 0x74) = (u32(svar<be<u16>>(0x416)) >> 3) & 1;   // Medusa_Status
    gw(game(), 0x78) = (u32(svar<be<u16>>(0x416)) >> 4) & 1;   // Thunderbolt_Status
    gw(game(), 0x7c) = (u32(svar<be<u16>>(0x416)) >> 5) & 1;   // RaiseDead_Status
    gw(game(), 0x80) = (u32(svar<be<u16>>(0x416)) >> 6) & 1;   // BerserkBlade_Status
    if (player_all_upgraded(p)) platform::trophy_unlock(0x1e);
}

// @gow1 00077f08  the rage of the gods meter a frame. Off (ctl bit 2 clear): L3+R3 (pad bits 0x400 + 0x200, one
// of them new) start it when the meter (+0x3f4) is at least the stats' +0x2c4 and a god power is owned (the
// "Rage" hint 0xc, "SND_MI_RAGEMIME" once after a frame without the power), else the hint 0x10 and
// "SND_IG_MAGICOUT". On: the meter drains by the power's rate (+0x90 of its 0x48-byte entry) a frame (the
// stats' +0x2e4 sound when its fraction crosses +0x2fc) and the rage ends at +0x2c8. Then the two nodes at
// ctl +0x44 / +0x48 follow the hero's position.
void player_rage_frame(PlayerCtl* p) {
    if (game_var0() != 0 || u32(at<be<u32>>(p, 0x10)) != 0) return;
    const u32 flags = p->_0c;
    if (!(flags & 2)) {
        const u8* pad = ptr<u8>(u32(at<be<u32>>(ptr<u8>(u32(at<be<u32>>(p, 8))), 4)));
        const u32 held = at<be<u32>>(const_cast<u8*>(pad), 0x28);
        bool start = false;
        if ((held & 0x400) && (held & 0x200)) {
            start = true;
            const u32 fresh = held & ~u32(at<be<u32>>(const_cast<u8*>(pad), 0x2c));
            if (!(fresh & 0x400)) start = ((fresh >> 9) & 1) != 0;
        }
        auto power = [] { return u32(svar<be<u32>>(u32(*sv(0x411)) * 0x48 + 0x88)); };
        if (power() == 0) p->_0c = flags | 0x40;
        bool ready = false;
        if (f32(svar<be<f32>>(0x3f4)) >= f32(svar<be<f32>>(0x2c4))) ready = power() != 0;
        if (ready) {
            if (u32(p->_0c) & 0x40) {
                game_play_sound(game(), 0, "SND_MI_RAGEMIME");
                p->_0c = u32(p->_0c) & ~0x40u;
            }
            player_hint(p, 0xc);
            if (start && game_var0() == 0 && f32(p->creature->_164) > 0.0f && !(u32(p->_0c) & 8))
                player_rage_set(p, 1);
        } else if (start && game_var0() == 0 && f32(p->creature->_164) > 0.0f) {
            player_hint(p, 0x10);
            game_play_sound(game(), 0, "SND_IG_MAGICOUT");
        }
    } else {
        if (game_var0() == 0) {
            const f32 old = svar<be<f32>>(0x3f4);
            const f32 rate = svar<be<f32>>(u32(*sv(0x411)) * 0x48 + 0x90);
            f32 v = old - rate * f32(g_0052b750);
            svar<be<f32>>(0x3f4) = v;
            if (v < 0.0f) {
                svar<be<f32>>(0x3f4) = 0.0f;
                v = 0.0f;
            }
            const f32 mark = svar<be<f32>>(0x2fc);
            if (old / rate > mark && v / rate <= mark)
                foe::actor_play_sound_named(p->creature.get(), reinterpret_cast<const char*>(sv(0x2e4)));
        }
        if (f32(svar<be<f32>>(0x3f4)) <= f32(svar<be<f32>>(0x2c8))) player_rage_set(p, 0);
    }
    const engine::Instance* in = p->creature->instance.get();
    const f32 x = in->local.m[12], y = in->local.m[13], z = in->local.m[14], w = in->local.m[15];
    for (u32 off : {0x44u, 0x48u}) {
        engine::Node* n = at<bep<engine::Node>>(p, off).get();
        if (!n) continue;
        n->local.m[12] = x;
        n->local.m[13] = y;
        n->local.m[14] = z;
        n->local.m[15] = w;
        engine::node_touch(n);
    }
}

// @gow1 00072370  the context button (R1 / circle) a frame. A save altar in reach (ctl +0x8c its id, +0x90 its
// distance, +0x94 its glow) is used with the button (within 4 units); else the grab the hero would make picks
// the icon (0xe, -1: none) of HUD slot 0 and the button posts script event 0x400 (slot 1 icon off). After a
// hidden HUD (state 0x4000, or item slot 0 not active) the icons stay off for two frames.
void player_context_prompt(PlayerCtl* p) {
    be<s32>& quiet = svar<be<s32>>(0x630);
    if ((u32(p->creature->state) & 0x4000) || !(u32(g_level_system.items[0]->flags) & kSlotActive)) quiet = 2;
    bool altar_used = false;
    u32 icon = 0;
    if (game_var0() == 0 && u32(at<be<u32>>(p, 0x10)) == 0 && s32(quiet) == 0) {
        rope::Creature* c = p->creature.get();
        const u8* in = engine::vcall<u8*>(c, 10);
        const auto pressed = [&] {
            return (u32(at<be<u32>>(const_cast<u8*>(in), 0x30)) & 0x80) && u32(svar<be<u32>>(0x634)) == 0;
        };
        const s32 altar = at<be<s32>>(p, 0x8c);
        if (altar > 0) {
            if (f32(at<be<f32>>(p, 0x90)) < 4.0f) {
                if (pressed()) {
                    checkpoint_reach(altar);
                    altar_used = true;
                } else {
                    icon = 1;
                }
            }
            if (u8* glow = at<bep<u8>>(p, 0x94).get()) {
                const f32 d = f32(at<be<f32>>(p, 0x90)) - 2.0f;
                f32 v;
                if (d < 0.0f) {
                    v = 1.0f - 0.0f;
                } else {
                    const f32 k = d * 0.125f;
                    v = k > 1.0f ? 0.0f : 1.0f - k;
                }
                at<be<f32>>(glow, 0x30) = v;
            }
        }
        if (!altar_used) {
            if (u32 g = rope::creature_grab_search(c)) {
                const u32 kind = *ptr<be<u32>>(u32(*ptr<be<u32>>(g + 4)) + 0xec);
                if (kind & 0x31800) {
                    icon = *ptr<be<u32>>(u32(*ptr<be<u32>>(g + 0x248)) + 0x104) & 8;
                } else if (kind & 0x200000) {
                    icon = *ptr<be<u32>>(u32(*ptr<be<u32>>(g + 0x1ac)) + 0x154) & 2;
                } else if (kind & 0x400000) {
                    const u32 o = *ptr<be<u32>>(g + 0x1ac);
                    at<be<u32>>(p, 0x1b0) = u32(*ptr<be<u16>>(o + 0x9a)) != 0 ? 1u : 0u;
                    icon = *ptr<be<u32>>(o + 0xb4) & 4;
                }
            }
            if (pressed()) {
                script_event_post(0x400, 0, 0, 0, c->instance.get());
                prompt_set(1, -1);
            }
        }
    }
    if (s32(quiet) > 0) quiet = s32(quiet) - 1;
    at<be<s32>>(p, 0x8c) = 0;
    at<be<f32>>(p, 0x90) = *reinterpret_cast<const be<f32>*>(g_0052bbc0 + 0x28);
    at<be<u32>>(p, 0x94) = 0u;
    if (altar_used) {
        prompts_reset();
        return;
    }
    prompt_set(0, icon != 0 ? 0xe : -1);
}

}  // namespace gowc::game
