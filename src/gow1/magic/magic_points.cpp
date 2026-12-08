// SuperMedo God of War Collection PC - decompiled GOW1: whether the player can pay for a magic (0x71e08) and
// whether the selected magic can be cast now (0x71e98). The player's magic (the stats' +0x3f0, i.e.
// g_0053aaa4 +0x5c) is compared with the cost; a difficulty's "free magic" record (the stats' +0x80 + d * 72,
// +0xc) or the game mode's record (+0x200 + mode * 32, +0xc) let it through anyway.
#include "gow1/game/game_object.h"
#include "gow1/magic/magic.h"
#include "gow1/magic/raise_dead.h"
#include "gow1/game/lightning.h"
#include "gow1/game/medusa_head.h"
#include "gow1/game/player.h"

extern "C" {
extern gowc::u8 g_005624c8[];            // the Thunderbolt's three stages (0x2c bytes; +4 the cost)
extern gowc::u8 g_005622d0[];            // the Army of Hades' three stages (0x20 bytes; +0 count, +4 cost each)
extern gowc::u8 g_0053aaa4[0x294];       // the player's state (the stats + 0x394)
}

namespace gowc::game {
struct PlayerStatsTweaks;
extern PlayerStatsTweaks g_player_stats_tweaks;   // 0x53a710 effects_misc.cpp
}

namespace gowc::magic {

namespace {

// the stats (0x53a710) as the PS3 reaches them through one base register: offsets from 0x394 on are the
// player's state g_0053aaa4 (0x53aaa4), a separate global in the port (s88: the magic +0x3f0, difficulty
// +0x411 and selected magic +0x412 were read past the end of g_player_stats_tweaks, so the Gaze's hold
// was refused: "no magic" with a full bar)
template <class T> T& pst(u32 off) {
    if (off >= 0x394) return *reinterpret_cast<T*>(g_0053aaa4 + (off - 0x394));
    return *reinterpret_cast<T*>(reinterpret_cast<u8*>(&game::g_player_stats_tweaks) + off);
}

f32 stage_cost(u8* table, u32 stride, u32 level) { return fld<be<f32>>(table + level * stride, 4); }

}  // namespace

// @gow1 00071e08  nonzero: the player has `points` of magic, or magic is free (the player's flag 2 with the
// difficulty's record, or the game mode's record)
s32 magic_affordable(void* player, f32 points) {
    if (f32(pst<be<f32>>(0x3f0)) >= points) return 1;
    if (u32(fld<be<u32>>(player, 0xc)) & 2) {
        const u32 d = pst<u8>(0x411);
        if (s32(pst<be<s32>>(0x80 + d * 72 + 0xc)) != 0) return 1;
    }
    const s32 mode = fld<be<s32>>(ptr<u8>(gowc::addr_of(gowc::game::g_game_statics.game.get())), 0x1c4);
    return s32(pst<be<s32>>(u32(0x200 + mode * 32 + 0xc))) != 0 ? 1 : 0;
}

// @gow1 00071e98  the selected magic (the stats' +0x412: 3 Poseidon's Rage, 4 Medusa's Gaze, 5 Zeus' Fury,
// 6 Army of Hades, 7 the next one) can be cast now: the creature stands, walks or is in the air and the player
// has the stage's cost. *ready is 1 when the magic is usable (also when only the Gaze's flash is refused,
// which returns 0)
s32 magic_ready(void* player, be<u32>* ready) {
    *ready = 0;
    const u32 st = fld<be<u32>>(ptr<u8>(u32(fld<be<u32>>(player, 4))), 0x160);
    if (!(st & 1) && !(st & 2) && !(st & 0x4c)) return 0;
    auto* pl = ptr<game::PlayerCtl>(u32(g_player_obj));
    switch (pst<u8>(0x412)) {
    case 3: {
        const u32 lvl = game::player_item_level(pl, 3);
        if (!magic_affordable(player, game::g_sub_track_params[lvl].unk_00[1])) return 0;
        break;
    }
    case 4: {
        const u32 lvl = game::player_item_level(pl, 4);
        const game::GazeEffectSettings& g = game::g_gaze_effects[lvl];
        if (!magic_affordable(player, f32(g.drain) * 0.05f)) return 0;
        if (!(st & 0x4c)) break;
        if (!u32(g.allow_flash_freeze)) {
            *ready = 1;
            return 0;
        }
        if (!magic_affordable(player, g.flash_points)) return 0;
        break;
    }
    case 5: {
        const u32 lvl = game::player_item_level(pl, 5);
        if (!magic_affordable(player, stage_cost(g_005624c8, 0x2c, lvl))) return 0;
        break;
    }
    case 6: {
        const u32 lvl = game::player_item_level(pl, 6);
        u8* s = g_005622d0 + lvl * 0x20;
        if (!magic_affordable(player, f32(s32(fld<be<s32>>(s, 0))) * f32(fld<be<f32>>(s, 4)))) return 0;
        if (g_raise_dead_cmd.get()) return 0;
        break;
    }
    case 7:
        if (!magic_affordable(player, 0.01f)) return 0;
        break;
    default:
        break;
    }
    *ready = 1;
    return 1;
}

}  // namespace gowc::magic
