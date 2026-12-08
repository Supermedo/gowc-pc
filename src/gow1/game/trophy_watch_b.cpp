// SuperMedo God of War Collection PC - decompiled GOW1: the trophies the hero's stats give (// the unit 0xfe370-0xff110 after the trophy system, see trophy_watch.cpp). player.cpp calls them when an item
// or stat count changes.
#include "gow1/game/player.h"
#include "gow1/game/player_aim_b.h"
#include "gow1/platform/trophy.h"

namespace gowc::game {

// @gow1 000fe614  a magic (stats 3..7) got a new level (`new_level`): its trophy (stat 3 -> 1, 4 -> 2, 5 -> 3,
// 6 -> 5, 7 -> 4). The stat and its level are read first, unused.
void trophy_stat_raised(PlayerCtl* p, u32 stat, u32 /*count*/, u32 /*b*/, u32 new_level) {
    if (!p) return;
    player_stat_get(p, stat);
    player_item_level(p, stat);
    if (!new_level || stat - 3 > 4) return;
    static const s32 kMagicTrophy[5] = {1, 2, 3, 5, 4};
    platform::trophy_unlock(kMagicTrophy[stat - 3]);
}

// @gow1 000fe71c  a stat reached its top: stat 0xb gives trophy 0x16, 0xe gives 0x23, 0xa gives 0x15
void trophy_stat_topped(PlayerCtl* p, u32 stat, u32 /*count*/, u32 /*b*/) {
    const u32 got = player_stat_get(p, stat);
    player_item_level(p, stat);
    const u32 top = player_stat_max(p, stat);
    const bool full = got == top;
    s32 trophy;
    if (stat == 0xb) trophy = 0x16;
    else if (stat == 0xe) trophy = 0x23;
    else if (stat == 0xa) trophy = 0x15;
    else return;
    if (full) platform::trophy_unlock(trophy);
}

}  // namespace gowc::game
