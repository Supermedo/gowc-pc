// SuperMedo God of War Collection PC - decompiled GOW1: a skip list keyed by a float, highest key first
// (0x354f94-0x3555c0; the u32-keyed sibling is engine/instance.h's SkipMap). Nodes come from the tiny pools
// by level count (mem::g_heaps.tiny_pools). The rope and the thing on a spring sort joints with it.
#pragma once
#include "gowc/types.h"

namespace gowc::rope {

struct FloatSkipNode {
    bep<void> value;              // 0x00
    be<f32> key;                  // 0x04
    be<u32> level;                // 0x08
    bep<FloatSkipNode> next[1];   // 0x0c level + 1 links
};

struct FloatSkipList {
    be<s32> level;                // 0x00 the highest level in use
    be<u32> max_level;            // 0x04
    be<u32> finger;               // 0x08 1 once made: searches start from the last search's path
    bep<FloatSkipNode> head;      // 0x0c
    bep<FloatSkipNode> update;    // 0x10 the last search's predecessors, one per level
};
GOWC_SIZE(FloatSkipList, 0x14);

void float_skiplist_init(FloatSkipList* l, u32 max_level);                     // 0x355380 nothing once made
void float_skiplist_insert(FloatSkipList* l, const be<f32>* key, void* value);  // 0x355264
void float_skiplist_free(FloatSkipList* l);                                    // 0x3554b4

}  // namespace gowc::rope
