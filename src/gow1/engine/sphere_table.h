// SuperMedo God of War Collection PC - decompiled GOW1: sphere tables (0x1b63e4-0x1b6928), a fixed array
// of bounding spheres with an owner and two bit masks, searched by brute force for overlaps. The default
// level keeps four of them (one per collision shape type) for its collision pairs; the lights level one.
#pragma once
#include "gowc/types.h"
#include "gow1/engine/object.h"

namespace gowc::engine {

struct SphereEntry {
    Vec4 sphere;            // 0x00 x, y, z, radius
    be<u32> owner;          // 0x10 what the sphere stands for (the collision object, a light)
    be<u32> collides_with;  // 0x14 mask of the categories this entry looks for
    be<u32> category;       // 0x18 owner's category mask, refreshed by sphere_table_find_pairs
};
GOWC_SIZE(SphereEntry, 0x1c);

struct SphereTable {
    bep<SphereEntry> entries;   // 0x00
    be<u32> capacity;           // 0x04
    be<s32> used;               // 0x08
};
GOWC_SIZE(SphereTable, 0xc);

void sphere_table_clear(SphereTable* t);                                                    // 0x1b63e4
void sphere_table_add(SphereTable* t, const Vec4& sphere, u32 owner, u32 collides_with);    // 0x1b63f0
s32 sphere_table_query(SphereTable* t, const Vec4& sphere, be<u32>* out, s32 max);          // 0x1b644c
// the same for the entries that look for *mask (with *mask 0: sphere_table_query's result written, 0 back)
s32 sphere_table_query_masked(SphereTable* t, const Vec4& sphere, be<u32>* out, s32 max,
                              const be<u32>* mask);                                         // 0x1b6760
void sphere_table_free(SphereTable* t);                                                     // 0x1b64f8
s32 sphere_table_find_pairs(SphereTable* t, be<u32>* out, s32 max_words);                   // 0x1b65b4
void sphere_table_init(SphereTable* t, const char* name, u32 capacity);                     // 0x1b68bc

}  // namespace gowc::engine
