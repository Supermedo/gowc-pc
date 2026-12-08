// SuperMedo God of War Collection PC - decompiled GOW1: the level system's state (0x539770, 0x47c bytes):
// the queue of level commands the game posts (load / unload / activate a level, the hero, an area, a
// weapon or upgrade, the shell, the save point), run one at a time by level_queue_frame (0x37e48), and the
// slots the loaded levels sit in. level_loader.cpp owns it; level_queue.cpp runs the queue.
#pragma once
#include "gowc/types.h"
#include "gow1/engine/level_file.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"

namespace gowc::game {

// the commands (LevelCommand::kind; 0 none)
enum : u16 {
    kLevelCmdActivate = 1,       // a level slot's level made the current one (or the slot just cleared)
    kLevelCmdUnloadStep = 2,     // (internal) the activated level's leftovers dropped
    kLevelCmdLoad = 3,           // a level into slot `slot` by name
    kLevelCmdLoadPump = 4,       // (internal)
    kLevelCmdUnloadHero = 5,
    kLevelCmdLoadHero = 6,       // "R_Hero%d" with arg
    kLevelCmdLoadHeroPump = 7,   // (internal)
    kLevelCmdUnloadArea = 8,
    kLevelCmdLoadArea = 9,       // an area level into area slot `slot` by name
    kLevelCmdLoadAreaPump = 10,  // (internal)
    kLevelCmdUnloadItem = 11,
    kLevelCmdLoadItem = 12,      // weapon / upgrade `slot` (R_Wpn..) number arg
    kLevelCmdLoadItemPump = 13,  // (internal)
    kLevelCmdStart = 14,         // a loaded level slot started (its scripts, the game's level change)
    kLevelCmd15 = 15,            // 0xb7148(name, 0) and 0x35be0(0x10, 0, 0, name)
    kLevelCmd16 = 16,            // 0xb7148(name, 1)
    kLevelCmdLoadShell = 17,     // "R_Shell" into level slot 0 (the main menu)
    kLevelCmdLoadShellPump = 18, // (internal)
    kLevelCmdLoadSavePt = 19,    // "R_SavePt" into item slot 0
    kLevelCmdLoadSavePtPump = 20,// (internal)
};

// one queued command (0x20 bytes)
struct LevelCommand {
    be<u16> kind;       // 0x00
    be<u16> slot;       // 0x02
    be<s32> arg;        // 0x04
    char name[0x18];    // 0x08
};
GOWC_SIZE(LevelCommand, 0x20);

// LevelSlot::flags / AreaSlot::flags / HeroSlot::flags / ItemSlot::flags
enum : u32 {
    kSlotLoading = 1,
    kSlotLoaded = 2,
    kSlotActive = 4,   // (level slots)
};

// a level slot (0x6c bytes, two)
struct LevelSlot {
    char name[10];                  // 0x00
    char names_a[4][10];            // 0x0a (cleared with the slot)
    char names_b[4][10];            // 0x32
    u8 _5a[2];
    bep<engine::ObjClass> level;    // 0x5c the loaded level
    bep<engine::ObjClass> _60;      // 0x60 an object of the level deactivated when it is activated (0x3701c)
    be<s32> arg;                    // 0x64 the command's argument (-1 at first; 4: keep the old one loaded)
    be<u32> flags;                  // 0x68 kSlot*
};
GOWC_SIZE(LevelSlot, 0x6c);

// an area slot (0x14 bytes, four)
struct AreaSlot {
    char name[10];                  // 0x00
    u8 _0a[2];
    bep<engine::ObjClass> level;    // 0x0c
    be<u32> flags;                  // 0x10
};
GOWC_SIZE(AreaSlot, 0x14);

// an item slot (0x0c bytes, six): weapons / upgrades, [0] also the save point
struct ItemSlot {
    bep<engine::ObjClass> level;    // 0x00
    be<u16> number;                 // 0x04 the command's argument (0xffff none)
    be<u16> _06;                    // 0x06 0xffff; the number of the load posted (0xffff none)
    be<u32> flags;                  // 0x08
};
GOWC_SIZE(ItemSlot, 0x0c);

// the hero slot (0x0c bytes)
struct HeroSlot {
    bep<engine::ObjClass> level;    // 0x00
    be<s32> index;                  // 0x04 the R_Hero number (-1 none)
    be<u32> flags;                  // 0x08
};
GOWC_SIZE(HeroSlot, 0x0c);

struct LevelSystem {
    be<u32> paused;                     // 0x000 nonzero: the queue does not run
    be<s32> head;                       // 0x004 the next command (0..31)
    be<s32> count;                      // 0x008 commands queued
    be<s32> tail;                       // 0x00c where the next command at the back goes
    LevelCommand queue[32];             // 0x010
    be<u32> shell_loaded;               // 0x410 (0x539b80) R_Shell is in
    be<u32> command;                    // 0x414 (0x539b84) the command running (0: take the next)
    be<u32> savept_loaded;              // 0x418 (0x539b88)
    bep<LevelSlot> levels[2];           // 0x41c (0x539b8c)
    be<u32> cancel;                     // 0x424 (0x539b94) set: the running load is dropped
    bep<AreaSlot> areas[4];             // 0x428 (0x539b98)
    bep<engine::ObjClass> hero_level;   // 0x438 (0x539ba8) the hero's level (loads nest in it)
    bep<ItemSlot> items[6];             // 0x43c (0x539bac)
    be<s32> current;                    // 0x454 (0x539bc4) the slot the running command works on (-1)
    bep<engine::LevelFile> loader;      // 0x458 (0x539bc8)
    bep<engine::ObjClass> perm;         // 0x45c (0x539bcc) the permanent level R_Perm
    bep<HeroSlot> hero;                 // 0x460 (0x539bd0)
    bep<mem::Heap> levels_heap;         // 0x464 "Levels" (16 MB)
    bep<mem::Heap> hero_heap;           // 0x468 "Hero"
    bep<mem::Heap> slots_heap;          // 0x46c "Slots"
    bep<mem::Heap> upgrade_heap;        // 0x470 "Upgrade"
    be<u32> first_load;                 // 0x474 1 until the first level slot load ends (0x3724c)
    bfn<void(s32 slot, s32 arg)> on_level;   // 0x478 (0x539be8) told when a level slot changes (0x2971c)
};
GOWC_OFFSET(LevelSystem, queue, 0x10);
GOWC_OFFSET(LevelSystem, shell_loaded, 0x410);
GOWC_OFFSET(LevelSystem, levels, 0x41c);
GOWC_OFFSET(LevelSystem, items, 0x43c);
GOWC_OFFSET(LevelSystem, current, 0x454);
GOWC_OFFSET(LevelSystem, hero, 0x460);
GOWC_OFFSET(LevelSystem, on_level, 0x478);
GOWC_SIZE(LevelSystem, 0x47c);
extern LevelSystem g_level_system;   // 0x539770

void level_activate(engine::ObjClass* level);   // 0x37348
void level_slot_enter(s32 slot);                 // 0x37960
void level_slot_leave(s32 slot);                 // 0x3701c
void level_slot_activate(s32 slot);              // 0x37d4c
void level_unload(engine::ObjClass* level);     // 0x37788
void level_deactivate(engine::ObjClass* level); // 0x35384 (src/engine/game/level_helpers.cpp)
void level_materials_ready();                    // 0x1bd83c
void level_queue_frame();                        // 0x37e48
void level_queue_resume();                       // 0x351c4
void level_post(u32 kind, u32 slot, s32 arg, const char* name);   // 0x35be0
void level_queue_drop(s32 a, s32 b, s32 c);      // 0x351d4
void level_cancel_loads(const char* keep_a, const char* keep_b);   // 0x35484
void level_back_to_shell();                      // 0x36cb0
void level_unload_areas();                       // 0x3622c
void level_checkpoint_restart(const char* name); // 0x3617c
void level_slot_reactivate(s32 slot);            // 0x36b14
void level_slot_post_activate(s32 slot, s32 arg);   // 0x36b4c
void level_load_fresh(const char* a, const char* b, s32 arg);   // 0x36b8c
void level_items_forget();                       // 0x3668c
void level_shell_enter(u32 buttons);             // 0x398c0
void level_savept_reload();                      // 0x361c0
void level_hero_load(s32 index);                 // 0x36d54
bool level_savept_loading();                     // 0x35350 R_SavePt is loading
void level_item_load(s32 slot, s32 number);       // 0x36e70 an item slot's level (R_Wpn..)
s32 level_slot_find(const char* name);             // 0x35568 the level slot holding `name` or -1
s32 level_load_pair(const char* a, const char* b, s32 arg);   // 0x362a4 1: both already in
s32 level_load_with_shell(const char* name);       // 0x364a4
void hud_movie_start();                            // 0x365b8
void level_shell_leave();                          // 0x3660c

}  // namespace gowc::game
