// SuperMedo God of War Collection PC - decompiled GOW1: byte order of animation data.
//
// Animation records (class 3) come out of the level files in the PS2's little-endian order. Before
// use the loader turns them around in place: the record's group table (0x1336e4), each group
// (0x1333fc) and each animation in a group (0x1327fc) with its channels, keys and key data.
// `to_native` 1 swaps file order to the PS3's order; 0 is the way back (only partly, see the .cpp).
#pragma once
#include "gowc/types.h"

namespace gowc::engine {

void anim_swap_u16(void* p, s32 unused);                     // 0x132464
void anim_swap(u8* anim, s32 to_native);                     // 0x1327fc
u8* anim_record_find_group(u8* record, u32 hash);              // 0x13247c
s32 anim_record_find_anim(u8* record, u32 hash, s32 any_kind);   // 0x1324dc -1 if none
void anim_record_tween_vars(u8* record, const char* dir);    // 0x1325dc
void anim_group_swap(u8* group, s32 to_native);              // 0x1333fc
void anim_record_group_swap(u8* record, s32 to_native);      // 0x1336d8: the group at +8
void anim_record_swap(u8* record, s32 to_native);            // 0x1336e4
void anim_group_link(u8* record, u8* group);                 // a group record (kind != 0) into a record's chain

}  // namespace gowc::engine
