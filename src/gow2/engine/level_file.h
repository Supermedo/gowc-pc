// SuperMedo God of War Collection PC - decompiled GOW2: the level file loader (0x2b9640 .. 0x2ba978). GOW1 keeps
// the loader in a 0x5c-byte object of the level system and its read state in g_types (src/gow1/engine/level_file.h,
// record_types.h); GOW2 has one loader, and all of it (the record table, the file, the record being read, the read
// state, the level name) is one block at 0x8226f0. The record types are numbered 0..0x16 (record_types.cpp).
#pragma once
#include "gowc/types.h"
#include "gow1/engine/level_file.h"
#include "gow1/engine/record_types.h"
#include "gow1/platform/media.h"

namespace gowc::mem { struct Heap; }

namespace gowc::engine {

struct ObjClass;

// 0x8226f0
struct LevelLoader2 {
    bep<ObjClass> last_level;       // 0x000 the last level the file's records made current
    be<u32> material_loaded;        // 0x004 a material record was loaded (record_material_keep)
    bfn<RecordLoader> loaders[23];  // 0x008 by type number
    media::File file;               // 0x064
    RecordHeader rec;               // 0x07c the record being loaded
    u8 _09c[4];
    u8 material[0x100];             // 0x0a0 the last material record's data
    be<u32> material_size;          // 0x1a0
    be<s32> pending;                // 0x1a4 bytes of the file read in flight into the scratch ring
    bep<RingBuffer> scratch;        // 0x1a8 0x40000 bytes
    be<s32> file_left;              // 0x1ac file bytes not read into the ring yet
    be<u32> hold;                   // 0x1b0 set: the pump ignores its time slice
    be<u32> ready;                  // 0x1b4
    bep<mem::Heap> heap;            // 0x1b8 where level heaps come from (Root; "Levels" while R_Perm loads)
    bep<ObjClass> level;            // 0x1bc the world's current level when loading started (popped while pumping)
    bep<u8> big_cursor;             // 0x1c0
    bep<u8> big;                    // 0x1c4 a big payload's buffer
    be<u32> stop;                   // 0x1c8 loads holding the loader (sound banks): it returns at once
    be<u32> state;                  // 0x1cc 0 idle, 1 opening, 2 reading records, 3 gathering a big payload
    be<s32> file_size;              // 0x1d0
    be<s32> big_left;               // 0x1d4 a big payload's bytes still to gather
    char level_name[0x40];          // 0x1d8 the level file being loaded
    be<u32> next_size;              // 0x218 set: the next level heap's size (instead of its record's)
    be<u32> _21c;                   // 0x21c cleared with next_size
};
GOWC_OFFSET(LevelLoader2, file, 0x64);
GOWC_OFFSET(LevelLoader2, rec, 0x7c);
GOWC_OFFSET(LevelLoader2, material, 0xa0);
GOWC_OFFSET(LevelLoader2, scratch, 0x1a8);
GOWC_OFFSET(LevelLoader2, heap, 0x1b8);
GOWC_OFFSET(LevelLoader2, stop, 0x1c8);
GOWC_OFFSET(LevelLoader2, level_name, 0x1d8);
GOWC_OFFSET(LevelLoader2, next_size, 0x218);
GOWC_SIZE(LevelLoader2, 0x220);

LevelLoader2& level_loader2();   // 0x8226f0

// 0x822910: the level heaps of the levels being loaded (entries from [1], the top index in the byte at +0x40)
struct LevelStack2 {
    bep<LevelHeap> heaps[16];
    s8 top;            // 0x40
    u8 _41[3];
    be<u32> outer;     // 0x44 the level new levels are loaded inside (WorldLevel2 +0x1c0)
};

LevelStack2& level_stack2();
LevelHeap* level_heap_create2(s32 size, u32 unused, const char* name);   // 0x2bb520
void level_heap_leave2();                                              // 0x2bb340
void level_start_record2(void* rec, void* payload);                    // 0x2b9eac record 0x15
void level_done_record2(void* rec, void* payload);                     // 0x2b9b3c record 0x16

bool level_file_start2(const char* name, u32 flags);   // 0x2ba7cc (kFileSync: loads it all)
bool level_file_pump2();                               // 0x2ba228 true while loading
void level_file_abort2();                              // 0x2ba148 the load dropped

}  // namespace gowc::engine
