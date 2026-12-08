// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: the collision records' named fields
// (moved from src/gow1/engine/coll_record.cpp). A BallHull / SheetHdr payload's fields are
// described by a table built once from a static list (GOW1 0x477140, 40 entries; GOW2 0x4bd228, 49 entries).
#pragma once
#include "gowc/types.h"
#include "sdk/ps3std/vector.h"

namespace gowc::engine {

// a named field of a BallHull / SheetHdr (0x4c bytes), filled from the 0x68-byte source table
struct FieldDesc {
    char name[0x20];   // 0x00
    be<u32> type;      // 0x20 0..4: how a payload word is laid out; 5+: skip
    u8 extra[0x18];    // 0x24
    be<u32> a, b, c, d;   // 0x3c  from the source's +0x58: a the byte offset (level_bitfield_offset adds
                          //       0x18), b 1: a bit of a word (not swapped by itself), c its bit, d its width
};
GOWC_SIZE(FieldDesc, 0x4c);

struct FieldSrc {
    char name[0x20];
    be<u32> type;
    u8 rest[0x44];
};
GOWC_SIZE(FieldSrc, 0x68);

struct FieldTable {
    ps3std::vector<FieldDesc> fields;   // 0x00
    be<u32> _10, _14;
    be<u32> extra_count;   // 0x18 starts as n, ends as 2n
};
GOWC_SIZE(FieldTable, 0x1c);

constexpr u32 kFieldMax = 0x35e50d8;   // max_size of a 0x4c-byte vector

void field_table_init(FieldTable* t, const FieldSrc* src, u32 n);   // GOW1 0x1d3a3c, GOW2 0x2c0c38
void field_payload_swap(FieldTable* t, u8* p);                      // GOW1 0x1d3988, GOW2 0x2c0b98
void level_note_resource(void* level, u32 tag);                     // GOW1 0x13d2b0, GOW2 0x22f740
u32 level_bitfield_offset(void* level, const char* name);           // GOW1 0x13d9d0, GOW2 0x22f88c
// the sheet payload's packed parts to the PS3's byte order
void packed_flag_swap(u8* p);   // GOW1 0x1d46e0, GOW2 0x2c18d4
void word3_swap(u8* p);         // GOW1 0x1d48a0, GOW2 0x2c1b0c
void packed8_swap(u8* p);       // GOW1 0x1d47d0, GOW2 0x2c1a3c

}  // namespace gowc::engine
