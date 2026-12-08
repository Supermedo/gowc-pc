// SuperMedo God of War Collection PC - decompiled GOW1: the VU microcode table (0x81c bytes), made once by the
// draw system's constructor (microcode.cpp; loaded by draw_passes_b.cpp).
#pragma once
#include "gowc/types.h"

namespace gowc::render {

struct MicrocodeEntry {
    be<u32> qwords;   // 0x00 the program's length in 8-byte words (microcode_load adds it to the VU address when asked)
    be<u32> size;     // 0x04 ... rounded up to an even count
    be<u32> data;     // 0x08 its copy
    be<s32> slot;     // 0x0c the VU slot it sits in, -1 when none
    be<u32> program;  // 0x10 the program number that first used it
};
GOWC_SIZE(MicrocodeEntry, 0x14);

struct MicrocodeTable {
    be<u32> slots;                 // 0x000 0x5f6 / max_size
    be<u32> max_size;              // 0x004
    be<u32> base;                  // 0x008 0x20a: the VU address of slot 0
    be<u32> last_slot;             // 0x00c the slot loaded last (slots 1.. are used in turn)
    be<s32> entry_of[0x80];        // 0x010 per program (programs n and n|0x20 share one)
    be<s32> slot_entry[0x40];      // 0x210 -1 for each slot
    MicrocodeEntry entries[0x40];  // 0x310
    be<u32> first_extra;           // 0x810 the first entry of programs 0x80 and up
    be<u32> count;                 // 0x814
    be<u32> data;                  // 0x818 all the copies
};
GOWC_SIZE(MicrocodeTable, 0x81c);

void microcode_table_construct(MicrocodeTable* t);   // 0x1a630c
u32 microcode_load(MicrocodeTable* t, u32 program, u32 with_offset);   // 0x1a5c38 (GOW2 0x29c72c)
void microcode_reload_all(MicrocodeTable* t);                         // 0x1a5de8 (GOW2 0x29c8dc)

}  // namespace gowc::render
