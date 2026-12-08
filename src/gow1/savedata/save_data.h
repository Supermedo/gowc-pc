// SuperMedo God of War Collection PC - decompiled GOW1: the save data (BCUS98229_GOW1): the six files of the
// save directory, the save manager the AUTO_LOAD / AUTO_SAVE / AUTO_RC_SAVE threads report to, MASTER.BIN's
// four slot records, and the memory card screens' texts (MemoryCard_Name1..4 / Date1..4 / PlayTime1..4).
//
// The file table, the manager and the load half (0xa84d4-0xa8de8, 0xfc6bc-0xfd92c's load callbacks) are in
// game/effects_misc.cpp; SaveFile / SaveManager below repeat its definitions exactly (A: include
// this header there and drop the copies).
#pragma once
#include "gowc/types.h"
#include "sdk/savedata.h"

namespace gowc::game {

struct SaveFile {
    bep<const char> name;    // +0x00
    bep<u8> buffer;          // +0x04 set by the static initializer for the DATA files
    be<u32> size;            // +0x08
    be<u32> kind;            // +0x0c 0 data, 1 master, 2 icon
    be<s64> mtime;           // +0x10 -1: the file's time in the save data directory
};
GOWC_SIZE(SaveFile, 0x18);

struct SaveManager {
    bep<SaveFile> files;     // +0x00 (0x53b188)
    be<u32> file_count;      // +0x04 6
    be<u32> thread_state;    // +0x08 1 the AUTO_LOAD thread runs, 2 it ended
    be<u32> result;          // +0x0c 0 loaded, 1 no save data, 2 no space, 3 broken, 4 failed
    be<u32> sdk_result;      // +0x10 cellSaveDataAutoLoad2's
    be<s32> slot;            // +0x14 the DATA file loaded with the master (-1: none)
    be<u32> file_cursor;     // +0x18 the file callback's next file
    be<u32> files_ok;        // +0x1c files of the directory that match
    be<u32> files_bad;       // +0x20 files missing or of the wrong size
    be<s32> need_kb;         // +0x24 the HDD space missing
    u8 bound_elsewhere;      // +0x28 the save data was made on another console / by another user
    u8 _pad_29[3];
    be<u32> no_space_notice; // +0x2c (0x53b1b4) the start shows the "no space" notice
    be<u32> bound_notice;    // +0x30 (0x53b1b8) ... the "made elsewhere" notice
};
GOWC_SIZE(SaveManager, 0x34);   // 0x53b1bc after it: the master's options (g_0053b1bc)

// the save status words (0x505730): each screen's step and the menu's answers
struct SaveStatus {
    be<s32> _0;   // 0x505730 the start's auto-load step
    be<s32> _4;   // 0x505734 the master check's step (save_master_check)
    be<s32> _8;   // 0x505738 the answer of the screen or dialog shown (-1: none yet, 0 no / back, 1 yes, n>0 a slot)
    be<s32> _c;   // 0x50573c the memory card screen's step
};
GOWC_SIZE(SaveStatus, 0x10);

// (game/effects_misc.cpp)
extern u8 g_save_data_buffer[0x14000];   // 0x54c840 the four DATA files' one buffer (last word: its checksum)
extern u8 g_save_master[0x44];           // 0x53b588 MASTER.BIN (see SaveMaster)
extern SaveFile g_save_files[6];         // 0x52ce48
extern SaveManager g_save_manager;       // 0x53b188
extern SaveStatus g_save_status;         // 0x505730
extern be<s32> g_save_slot_wanted;       // 0x505740 the slot the save / load screen works on (-1: none)
u32 save_status_reset();                 // 0xa84d4
s32 save_check_slots();                  // 0xa8c10
void save_apply_options(u32 options);    // 0xa8590
s32 save_auto_load_step();               // 0xa8de8 (1: done)
s32 save_auto_load_start(SaveManager* m);   // 0xfc6ec
void save_set_result(SaveManager* m, s32 ret);   // 0xfc6bc (savedata/save_load_cb.cpp)
// savedata/save_load_cb.cpp (shared with GOW2)
void save_auto_load_stat(CellSaveDataCBResult* cb, CellSaveDataStatGet* get, CellSaveDataStatSet* set);   // 0xfd5ec
void save_auto_load_file(CellSaveDataCBResult* cb, CellSaveDataFileGet* get, CellSaveDataFileSet* set);   // 0xfcd38

}  // namespace gowc::game

namespace gowc::savedata {

constexpr u32 kSlotMagic = 0xcafebad1;   // 0x474678: a master slot record in use

// one slot of MASTER.BIN: what the memory card screens show without reading the DATA file
struct SaveSlotRecord {
    be<s32> index;           // +0x00 the slot's number
    be<u32> magic;           // +0x04 kSlotMagic when used
    be<f32> play_time;       // +0x08 seconds
    be<s16> save_point;      // +0x0c the save altar (its name is text 600 + n; <= 0: not a save point)
    u8 difficulty;           // +0x0e 0..3
    u8 _0f;
};
GOWC_SIZE(SaveSlotRecord, 0x10);

struct SaveMaster {
    SaveSlotRecord slots[4]; // +0x00
    be<u32> options;         // +0x40 the options word (save_apply_options)
};
GOWC_SIZE(SaveMaster, 0x44);
inline SaveMaster* master() { return reinterpret_cast<SaveMaster*>(game::g_save_master); }

// the memory card screens' state after the manager (0x53b1c0)
struct SaveScreens {
    be<u32> busy;            // +0x000 (0x53b1c0) a save screen runs
    be<u32> pick_slot;       // +0x004 (0x53b1c4) 0: save the options only (no slot screen)
    char name[4][0x30];      // +0x008 (0x53b1c8) MemoryCard_Name1..4
    char date[4][0x30];      // +0x0c8 (0x53b288) MemoryCard_Date1..4
    char time[4][0x30];      // +0x188 (0x53b348) MemoryCard_PlayTime1..4
    char detail[4][0x60];    // +0x248 (0x53b408) the difficulty and the play time
};
GOWC_SIZE(SaveScreens, 0x3c8);   // up to the master (0x53b588)
extern SaveScreens g_save_screens;   // 0x53b1c0

// the save screens' timer and the slot record kept while it is rewritten (0x53b5f4)
struct SaveScreenTimer {
    be<f32> wait;            // +0x00 (0x53b5f4) seconds a message stays up
    SaveSlotRecord backup;   // +0x04 (0x53b5f8) the slot's record before the save
};
GOWC_SIZE(SaveScreenTimer, 0x14);
extern SaveScreenTimer g_save_timer;   // 0x53b5f4

// the AUTO_SAVE thread's time and "the directory exists" flag (0x562570)
struct SaveClock {
    be<s64> now;             // +0x00 time() when the file callback starts
    u8 exists;               // +0x08 the save directory was there (first DATA file deleted, then written)
    u8 _pad[7];
};
GOWC_SIZE(SaveClock, 0x10);
extern SaveClock g_save_clock;   // 0x562570

// save_flow.cpp
s64 save_file_mtime(s32 i);                 // 0xa84f4
void save_data_checksum_set();              // 0xa85e4
u32 save_data_checksum_ok();                // 0xa861c
void save_screens_done();                   // 0xa86b0
u32 save_screens_begin(u32 pick_slot);      // 0xa86cc
void save_slot_describe(s32 slot);          // 0xa8720
s32 save_master_check();                    // 0xa8c88 (1: done)
s32 save_start_check();                     // 0xa9104 (1 loaded, -1 none, 0 running)
s32 save_screen_step();                     // 0xa9324
s32 load_screen_step();                     // 0xa9b40

// save_threads.cpp
void save_dump_list(const void* list_get);  // 0xfc760 (debug, unused)
s32 save_auto_save_start(game::SaveManager* m);       // 0xfc81c
s32 save_auto_recreate_start(game::SaveManager* m);   // 0xfc89c

// save_dialogs.cpp
void save_dialog_notice_other_user(be<s32>* answer);  // 0x102e4c
s32 save_dialog_no_space(s32 need_kb);                // 0x102f3c (the system quits the game)
void save_dialog_retry_load(be<s32>* answer);         // 0x1034a0

}  // namespace gowc::savedata
