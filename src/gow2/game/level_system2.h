// SuperMedo God of War Collection PC - decompiled GOW2: the level system's state (0x5761f8, 0x570 bytes) and its
// command queue (GOW1: src/gow1/game/level_system.h). GOW2 keeps the GOW1 command record (game::LevelCommand) and
// the hero slot (game::HeroSlot), but the slots are laid out anew and the slot flags moved up one bit: 2 loading,
// 4 loaded, 8 started (1: an item level not activated yet).
#pragma once
#include "gowc/types.h"
#include "gow1/game/level_system.h"

namespace gowc::mem { struct Heap; }
namespace gowc::engine { struct ObjClass; }

namespace gowc::game {

enum : u32 {
    kSlot2Pending = 1,   // (item slots) loaded but not activated yet
    kSlot2Loading = 2,
    kSlot2Loaded = 4,
    kSlot2Started = 8,   // (level slots) its start ran
};

// the GOW2 command kinds (the GOW1 numbers in level_system.h are different)
enum : u32 {
    kLvl2Activate = 1,        // a level slot's level made the current one, or the slot cleared
    kLvl2ActivateStep = 2,    // (internal) one frame later: the old level's leftovers dropped
    kLvl2Load = 3,            // a level into level slot `slot` by name
    kLvl2LoadPump = 4,
    kLvl2UnloadZone = 5,      // the zone level (the 0x44c slot)
    kLvl2UnloadZoneStep = 6,
    kLvl2LoadZone = 7,
    kLvl2LoadZonePump = 8,
    kLvl2UnloadArea = 9,      // area slot `slot` (0..15)
    kLvl2LoadArea = 10,
    kLvl2LoadAreaPump = 11,
    kLvl2UnloadHero = 12,
    kLvl2LoadHero = 13,       // "R_Hero%02d" with arg
    kLvl2LoadHeroPump = 14,
    kLvl2UnloadItem = 15,     // item slot `slot`
    kLvl2LoadItem = 16,       // "<item name><arg>"
    kLvl2LoadItemPump = 17,
    kLvl2Start = 18,          // a loaded level slot started
    kLvl2Named = 19,          // 0xcb14c(name, 0), then kLvl2NamedOn posted
    kLvl2NamedOn = 20,        // 0xcb14c(name, 1)
    kLvl2LoadShell = 21,      // the shell level (0x401b0 names it) into level slot 0
    kLvl2LoadShellPump = 22,
    kLvl2LoadSavePt = 23,     // "R_SavePt" into item slot 0
    kLvl2LoadSavePtPump = 24,
    kLvl2Call = 25,           // the function in arg called with slot
    kLvl2Tell = 26,           // on_level(slot, arg)
};

// an area slot (0x1c bytes, sixteen)
struct AreaSlot2 {
    char name[0x14];                // 0x00
    bep<engine::ObjClass> level;    // 0x14
    be<u32> flags;                  // 0x18 kSlot2*
};
GOWC_SIZE(AreaSlot2, 0x1c);

// a level slot (0x28 bytes, two)
struct LevelSlot2 {
    char name[0x14];                // 0x00
    bep<engine::ObjClass> level;    // 0x14
    be<u32> _18;                    // 0x18
    be<u16> area_count;             // 0x1c the area slots that go with it (0x3df88 numbers them)
    u8 _1e[2];
    be<s32> arg;                    // 0x20 the command's argument (-1 at first; 4: keep the old one loaded)
    be<u32> flags;                  // 0x24 kSlot2*
};
GOWC_SIZE(LevelSlot2, 0x28);

// the zone slot (+0x44c) and the item slots (0x20 bytes)
struct NamedSlot2 {
    char name[0x14];                // 0x00 (item slots: the item level's name stem)
    bep<engine::ObjClass> level;    // 0x14
    be<s32> arg;                    // 0x18
    be<u32> flags;                  // 0x1c kSlot2*
};
GOWC_SIZE(NamedSlot2, 0x20);

// 0x5761f8
struct LevelSystem2 {
    bep<AreaSlot2> areas[16];       // 0x000
    be<s32> head;                   // 0x040 the next command (0..31)
    be<s32> count;                  // 0x044 commands queued
    be<s32> _048;                   // 0x048 (the back of the queue)
    LevelCommand queue[32];         // 0x04c
    bep<NamedSlot2> zone;           // 0x44c
    bep<engine::ObjClass> hero_level;   // 0x450 the hero's level
    bep<LevelSlot2> levels[2];      // 0x454
    bep<engine::ObjClass> perm;     // 0x45c the permanent level R_Perm<language>
    bep<NamedSlot2> items[6];       // 0x460 [0] also the save point
    be<u32> savept_loaded;          // 0x478
    be<u32> cancel;                 // 0x47c set: the running load is dropped
    be<s32> current;                // 0x480 the slot the running command works on (-1 at set-up)
    be<u32> prefilling;             // 0x484 set while a wad's instances are made
    be<u32> _488;                   // 0x488 (handed to the game object's prompt page lookup 0x336c0)
    be<u32> shell_loaded;           // 0x48c
    be<u32> hero_restore;           // 0x490 set while hero_level_ready2 runs (its argument)
    u8 _494[4];
    u8 hero_saved[0x538 - 0x498];   // 0x498 the hero state put back after a hero load (0x95224)
    bep<HeroSlot> hero;             // 0x538
    u8 _53c[4];
    bep<mem::Heap> levels_heap;     // 0x540 "Levels" (24 MB)
    bep<mem::Heap> hero_heap;       // 0x544 "Hero"
    bep<mem::Heap> upgrade_heap;    // 0x548 "Upgrade"
    be<u32> paused;                 // 0x54c nonzero: the queue does not run (set once the save point is in)
    be<u32> command;                // 0x550 the command running (0: take the next)
    bfn<void(s32 slot, s32 arg)> on_level;   // 0x554 told when a level slot changes
    be<s32> wait;                   // 0x558 frames to wait before the next step
    bep<u8> icon;                   // 0x55c the memory card icon (R_MCIcon) read into the loader's ring
    u8 _560[0x56c - 0x560];
    be<s32> language;               // 0x56c (0x576764) the language index
};
GOWC_OFFSET(LevelSystem2, queue, 0x4c);
GOWC_OFFSET(LevelSystem2, zone, 0x44c);
GOWC_OFFSET(LevelSystem2, levels, 0x454);
GOWC_OFFSET(LevelSystem2, perm, 0x45c);
GOWC_OFFSET(LevelSystem2, items, 0x460);
GOWC_OFFSET(LevelSystem2, current, 0x480);
GOWC_OFFSET(LevelSystem2, prefilling, 0x484);
GOWC_OFFSET(LevelSystem2, shell_loaded, 0x48c);
GOWC_OFFSET(LevelSystem2, hero_restore, 0x490);
GOWC_OFFSET(LevelSystem2, hero_saved, 0x498);
GOWC_OFFSET(LevelSystem2, hero, 0x538);
GOWC_OFFSET(LevelSystem2, paused, 0x54c);
GOWC_OFFSET(LevelSystem2, on_level, 0x554);
GOWC_OFFSET(LevelSystem2, icon, 0x55c);
GOWC_OFFSET(LevelSystem2, language, 0x56c);
GOWC_SIZE(LevelSystem2, 0x570);

LevelSystem2& level_system2();   // 0x5761f8 (level_system.cpp)

void level_queue_frame2();       // 0x4227c (level_queue2.cpp)
void level_post2(u32 kind, s32 slot, s32 arg, const char* name);   // 0x3eee0 (level_queue2.cpp)
void level_item_load2(const char* name, s32 slot, s32 arg);   // 0x40964 (level_queue2.cpp)
void level_queue_drop2(s32 a, s32 b, s32 c);                       // 0x3dfcc
void hero_load2(s32 n);                                            // 0x40dd0
void level_load_cancel_except2(const char* a, const char* b);      // 0x3f4c4
void level_zone_load2(const char* name, s32 slot);                 // 0x3f2f0
void hero_level_ready2(u32 restore);                               // 0x40548
void level_checkpoint_restart2(const char* name);                   // 0x3f640
void level_zone_release2();                                        // 0x3f12c
void level_slot_reactivate2(s32 slot);                             // 0x403a0
void level_zone_enter2();                                          // 0x41290

}  // namespace gowc::game
