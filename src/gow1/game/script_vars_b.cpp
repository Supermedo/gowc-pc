// SuperMedo God of War Collection PC - decompiled GOW1: the hero's script variables
// 0x21..0x39 (the internal3 variable table, ai_scripts.cpp 0x4d0fb0): health, magic, the items, the red
// orbs, the item levels, the difficulty and the selected magic, read and written by the scripts.
#include "gow1/engine/script_vm.h"
#include "gow1/game/actor.h"
#include "gow1/game/game_object.h"
#include "gow1/game/player.h"
#include "gow1/game/player_aim_b.h"
#include "gow1/rope/creature.h"

extern "C" {
extern gowc::be<gowc::u32> g_player_obj;   // the player object (player.cpp 0x53ad38)
extern gowc::u8 g_00505050[];              // the difficulty (s16)
}

namespace gowc::game {
void player_item_add(PlayerCtl* p, u32 stat, s32 count, s32 b);   // 0x7346c player.cpp

namespace {

template <class T>
T& svar(u32 off) { return *reinterpret_cast<T*>(player_block_at(off)); }
u8& sbyte(u32 off) { return *player_block_at(off); }
PlayerCtl* hero() { return ptr<PlayerCtl>(u32(g_player_obj)); }
f32 as_f32(u32 bits) { be<u32> w = bits; return *reinterpret_cast<be<f32>*>(&w); }
u32 word_at(const void* p, u32 off) { return *reinterpret_cast<const be<u32>*>(static_cast<const u8*>(p) + off); }

// an item variable: given (1) or taken (0)
void item_set(PlayerCtl* p, u32 item, u32 v) {
    if (v != 0) player_item_add(p, item, 1, 0);
    else player_item_take(p, item, 1, 0);
}
// a stat variable: the difference added
void stat_set(PlayerCtl* p, u32 stat, u32 v) { player_item_add(p, stat, s32(v - player_stat_get(p, stat)), 0); }

}  // namespace

// @gow1 0001bd38  the hero's variables read (0 for the unused ones)
void hero_vars_read(engine::ScriptVarTable*, u16 index, be<u32>* out) {
    *out = 0u;
    PlayerCtl* p = hero();
    const u32 owned = u16(svar<be<u16>>(0x416));
    switch (u16(index - 0x21)) {
    case 0x00: *out = word_at(p->creature.get(), 0x164); break;   // health (f32 bits)
    case 0x01: *out = word_at(p->creature.get(), 0x168); break;   // its top
    case 0x02: *out = u32(svar<be<u32>>(0x3f0)); break;            // magic
    case 0x03: *out = u32(svar<be<u32>>(0x14 + u32(sbyte(0x40b)) * 4)); break;   // its top
    case 0x04: *out = owned & 0x100; break;   // item 9
    case 0x05: *out = owned & 0x04; break;    // items 3..7
    case 0x06: *out = owned & 0x08; break;
    case 0x07: *out = owned & 0x10; break;
    case 0x08: *out = owned & 0x20; break;
    case 0x09: *out = owned & 0x40; break;
    case 0x0a: *out = u32(u16(svar<be<u16>>(0x3fc))); break;     // red orbs
    case 0x0b: *out = player_stat_get(p, 10); break;
    case 0x0c: *out = player_stat_get(p, 11); break;
    case 0x0f: *out = u32(s32(*reinterpret_cast<be<s16>*>(g_00505050))); break;   // the difficulty
    case 0x11: *out = u32(sbyte(0x411)) + 1; break;               // the selected magic
    case 0x18: *out = player_stat_get(p, 14); break;
    default: break;
    }
}

// @gow1 0001b958  the hero's variables written (the empty texture_set_visit 0xfe34c on the player object
// first, a no-op)
void hero_vars_write(engine::ScriptVarTable*, u16 index, u32 value) {
    PlayerCtl* p = hero();
    switch (u16(index - 0x21)) {
    case 0x00: engine::actor_set_164(p->creature.get(), as_f32(value)); break;   // health
    case 0x02: {                                                                   // magic, 0 up to its top
        f32 v = as_f32(value);
        const f32 top = svar<be<f32>>(0x14 + u32(sbyte(0x40b)) * 4);
        if (v <= 0.0f) v = 0.0f;
        if (!(v < top)) v = top;
        svar<be<f32>>(0x3f0) = v;
        break;
    }
    case 0x04: item_set(p, 9, value); break;
    case 0x05: item_set(p, 3, value); break;
    case 0x06: item_set(p, 4, value); break;
    case 0x07: item_set(p, 5, value); break;
    case 0x08: item_set(p, 6, value); break;
    case 0x09: item_set(p, 7, value); break;
    case 0x0a: player_set_orbs(p, s32(value)); break;
    case 0x0b: stat_set(p, 10, value); break;
    case 0x0c: stat_set(p, 11, value); break;
    case 0x11: {                                                                   // the selected magic (1..)
        const u32 m = value > 5 ? 5u : value - 1;
        sbyte(0x411) = u8(m);
        if (Game* g = g_game_statics.game.get()) *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(g) + 0x200) = m;
        break;
    }
    case 0x18: stat_set(p, 14, value); break;
    default: break;
    }
}

}  // namespace gowc::game

