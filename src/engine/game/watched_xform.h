// SuperMedo God of War Collection PC - decompiled GOW1 / GOW2: the watched transforms (the fight grids,
// game::WatchedXform in gow1/game/player.h) and the combat files block that lists them. Moved from
// src/gow1/game/player.cpp (watched_xform_construct / watched_xform_dtor) and src/gow1/game/behaviours.cpp
// (g_combat_files, watched_xform_register / unregister); GOW2 builds it too.
#pragma once
#include "gow1/game/player.h"
#include "gowc/game.h"

namespace gowc::mem {
struct Pool;
}

namespace gowc::game {

// GOW1 0x560a48 (0x24 bytes), GOW2 0x58bb3c (0x34): the count and the watched transforms are the same; GOW2
// keeps a dyna descriptor ("tValidityDisk", 0x14 bytes) before the entry array and has no pool word
struct CombatFileStatics {
    u8 xform_count;                // 0x00 the watched transforms registered (watched_xform_register)
    u8 _unk_01[3];
    bep<WatchedXform> xforms[4];   // 0x04
#if GOWC_GAME == 2
    u8 disk_desc[0x14];            // 0x14 GOW2: the "tValidityDisk" dyna descriptor (unit_inits.cpp)
#endif
    bep<u8> entries;               // 0x14 / GOW2 0x28: 121 * 8 bytes
    be<u32> capacity;              // 0x18 / 0x2c 121
    be<u32> unk_1c;                // 0x1c / 0x30 121
#if GOWC_GAME == 1
    bep<mem::Pool> pool;           // 0x20
#endif
};
GOWC_SIZE(CombatFileStatics, GOWC_PICK(0x24, 0x34));
GOWC_OFFSET(CombatFileStatics, entries, GOWC_PICK(0x14, 0x28));
extern CombatFileStatics g_combat_files;

void watched_xform_register(WatchedXform* w);     // 0xd8dd4 / gow2 0xf1398
void watched_xform_unregister(WatchedXform* w);   // 0xd8df4 / gow2 0xf13b8
void watched_xform_construct(WatchedXform* w);    // 0xd97b8 / gow2 0xf18b4
void watched_xform_dtor(WatchedXform* w);         // 0xd90d4 / gow2 0xf1604

}  // namespace gowc::game
