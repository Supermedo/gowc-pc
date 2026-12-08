// SuperMedo God of War Collection PC - decompiled GOW1: kind 1 model data (the payload of a class 15 level
// record of kind 1, engine/model_record.cpp). It is stored little-endian and turned to the PS3's byte order
// in place; the set-up then walks its groups, tracks and channels (descriptive names: the binary has none).
//
//   header (0x50 bytes): +0x08 group count, +0x18 entry count, +0x30 word count, ten more words
//   +0x50: the group offsets (from the payload), then the 0x14-byte entries, then the words
//   group: u16 extra count, u16 track count, the track offsets (from the group), the extra words
//   track: u32, u32 channel count n, u32 flags, n channel offsets (from the track), n more words, and with
//          flag bit 0 n 16-byte records
//   channel: u32 type, u32 keys per set, u16, u16, u32 sets; types 0x0e and 0x1d go on with u32 +0x10,
//          u32 +0x14, u8 +0x18 (a set multiplier), u16 +0x1c, u16 +0x1e and the 16-byte keys at +0x20,
//          whose second word is an offset from the channel that the set-up makes a pointer
#pragma once
#include "gowc/types.h"

namespace gowc::engine {

// to_native 1: from the file's byte order (counts swapped before they are used); 0: back
void model_data_swap(u8* data, s32 to_native);       // 0x1e4b04
void model_data_entry_swap(u8* entry);               // 0x1e46c8
void model_group_swap(u8* group, s32 to_native);     // 0x1e502c
void model_track_swap(u8* track, s32 to_native);     // 0x1e479c
// the groups, tracks and channels of swapped data to the PS3's byte order, the key offsets made pointers
void model_data_setup(u8* data);                     // 0x18fcdc

}  // namespace gowc::engine
