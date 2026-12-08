// SuperMedo God of War Collection PC - the collision sheets' face cache (GOW1 and GOW2 alike): a sheet's kd tree
// leaves are unpacked into 128 blocks of 16 faces, picked by the leaf node's address, and the segment test through
// one cached face. GOW1's sheet code: src/gow1/engine/coll_record.cpp; GOW2's: src/gow2/engine/coll_record2.cpp.
#pragma once
#include "gowc/types.h"
#include "gow1/engine/object.h"

namespace gowc::engine {

// a face unpacked (0x58 bytes)
struct SheetFace {
    Vec4 plane;         // 0x00
    Vec4 v[4];          // 0x10 corners (w 1); v[3] only for quads
    be<u32> flags;      // 0x50 bits 29-31: 0 triangle (or a quad that is one), 1 quad, 3 no face; bit 27 the face
                        //      word's 0x2000 (a zone face: only zone passes see it), bit 26 its 0x1000
    be<u32> material;   // 0x54 p70 + (face +2 >> 4) * _3c
};
GOWC_SIZE(SheetFace, 0x58);

struct SheetCacheBlock {
    bep<void> owner;        // 0x00 the sheet shape
    be<u32> node;           // 0x04 the leaf (its address)
    Vec4 min, max;          // 0x08 / 0x18 the bounds of the leaf's corners (first block of a leaf only)
    SheetFace faces[16];    // 0x28
};
GOWC_SIZE(SheetCacheBlock, 0x5a8);

constexpr u32 kFaceKindMask = 0xe0000000u;
constexpr u32 kFaceQuad = 0x20000000u;
constexpr u32 kFaceNone = 0x60000000u;
constexpr u32 kFaceZone = 0x08000000u;   // (GOW1 only)

extern SheetCacheBlock g_sheet_cache[128];

inline SheetFace& sheet_cached_face(u32 slot, u32 i) { return g_sheet_cache[(slot + (i >> 4)) & 0x7f].faces[i & 15]; }

void sheet_cache_clear();                                 // 0x1a66a4 / GOW2 0x29d108
void sheet_cache_forget(const void* self, const void* owner);   // 0x1a66c8 / GOW2 0x29d12c
bool sheet_face_hit(const void* sheet, Vec4 from, Vec4 to, const SheetFace* f, be<f32>* t_out, Vec4* normal,
                    Vec4* point);                         // 0x1a6ea4 / GOW2 0x29d864

}  // namespace gowc::engine
