// SuperMedo God of War Collection PC - decompiled GOW1: the level file loader (0x1cd534-0x1ce90c).
//
// A level file is a wad ("/wad/<name>.wad_ps3") of records: a 0x20-byte little-endian header (type, flags,
// payload size, name) and the payload padded to 16 bytes. The loader streams the file into the scratch ring
// (g_types.scratch, 0x40000 bytes) in reads of up to 0x20000 bytes and hands every record to the loader of
// its type (record_types.cpp). A payload that fits in the ring is used in place; a bigger one (or one that
// wraps) is gathered into a buffer of its own, which is freed after its loader unless the loader cleared
// kRecordOwnBuffer (it keeps it) or set kRecordKeep. The pump works for about 1.7 ms of PS2 time per call
// (0x781ec cycles) and the world's current level is pushed/popped around each call.
#pragma once
#include "gowc/types.h"
#include "gow1/platform/media.h"

namespace gowc::mem { struct Heap; }

namespace gowc::engine {

struct ObjClass;

// LevelFile::rec.flags
enum : u16 {
    kRecordOwnBuffer = 0x2000,   // the payload is in a buffer of its own (the loader may clear it: keeps it)
    kRecordKeep = 0x4000,        // the loader keeps the payload's buffer
    kRecordHeld = 0x1000,        // set with kRecordOwnBuffer by a loader still reading the buffer (sounds)
};

struct RecordHeader {
    be<u16> type;          // 0x00
    be<u16> flags;         // 0x02
    be<u32> size;          // 0x04 payload bytes (padded to 16 in the file)
    char name[0x18];       // 0x08 '~' first: the payload's buffer comes from the BP heap
};
GOWC_SIZE(RecordHeader, 0x20);

// the loader object (0x5c bytes; the level system keeps one at 0x539770 + 0x458)
struct LevelFile {
    be<u32> state;          // 0x00 0 idle, 1 opening, 2 reading records, 3 gathering a big payload
    media::File file;       // 0x04
    be<u32> flags;          // 0x1c open flags (0x10000210 at construction)
    RecordHeader rec;       // 0x20 the record being loaded
    bep<u8> big;            // 0x40 a big payload's buffer
    bep<u8> big_cursor;     // 0x44
    be<s32> big_left;       // 0x48 its bytes still to gather
    be<s32> file_left;      // 0x4c file bytes not read into the ring yet
    be<s32> file_size;      // 0x50
    bep<ObjClass> level;    // 0x54 the world's current level when loading started (popped while pumping)
    bep<ObjClass> last_level;   // 0x58 the last level the file's records made current
};
GOWC_OFFSET(LevelFile, rec, 0x20);
GOWC_OFFSET(LevelFile, big, 0x40);
GOWC_SIZE(LevelFile, 0x5c);

void level_file_construct(LevelFile* l);                                  // 0x1ce0a0
void level_file_abort(LevelFile* l);                                      // 0x1cdfb8
bool level_file_start(LevelFile* l, const char* name, u32 flags);        // 0x1ce714 (kFileSync: loads it all)
bool level_file_pump(LevelFile* l);                                       // 0x1ce18c true while loading

// a level's memory (0x10 bytes, from the world's pool): made by record 0x378 when the level starts loading
struct LevelHeap {
    bep<u8> registry;       // 0x00 its name registry (a 0x14-byte header from the vfs pool): the frame
    bep<u8> sounds;         // 0x04 8 bytes (+4 cleared): pushed on the sound context stack
    bep<u8> memory;         // 0x08 the heap's block (null: the level uses the current heap)
    bep<mem::Heap> heap;    // 0x0c
};
GOWC_SIZE(LevelHeap, 0x10);

// 0x6d0c40: the levels being loaded and the registry frames entered (both count up from -1)
struct LevelStacks {
    bep<LevelHeap> heaps[16];   // 0x00
    be<s32> heap_top;           // 0x40
    be<u32> frames[16];         // 0x44
    be<s32> frame_top;          // 0x84
    be<u32> outer;              // 0x88 the world level new ones nest in (their +0x184), while one loads
};
GOWC_SIZE(LevelStacks, 0x8c);
extern LevelStacks g_level_stacks;   // 0x6d0c40

// size -1: no heap of its own; "WAD_R_Hero" always gets 0x1f5000 bytes. The block comes from g_types.heap
// (its top end once the boot set g_types.ready), clipped to the largest free block.
LevelHeap* level_heap_create(s32 size, const char* name);   // 0x1cf368

void sound_context_push(u32 v);   // 0x1b6b08 (sound_bank_loader.cpp)
void sound_context_pop();         // 0x1b6b30
void sound_banks_service();   // 0x1b47d4 (sound_bank_loader.cpp) run between pumps

}  // namespace gowc::engine
