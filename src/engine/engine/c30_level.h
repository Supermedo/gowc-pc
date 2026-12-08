// SuperMedo God of War Collection PC - decompiled GOW1 and GOW2: class 30's levels (GOW2 class 25; moved from
// src/gow1/engine/world_class.cpp). GOW2's level object is 0x80 bytes; the fields named here are at the same
// places in both games.
#pragma once
#include "gow1/engine/world_level.h"
#include "gow1/mem/heap.h"

namespace gowc::engine {

struct C30Level {
    bep<const ObjClassVt> vt;       // 0x00
    ObjHdr hdr;                     // 0x04
    be<u32> max_active;             // 0x18
    be<u32> _1c;                    // 0x1c
    be<s32> _20;                    // 0x20 its slot in the level set
    be<u32> _24[14];                // 0x24
    bep<mem::Pool> nodes;           // 0x5c the world's shared class 30 pool (12-byte, 8-aligned)
    be<u32> _60;                    // 0x60
    be<u32> refs;                   // 0x64 definitions using it (1 when made)
    be<u32> active_refs;            // 0x68
    bep<LevelObjDef> def;           // 0x6c
    bep<LevelLinkRing> ring_next;   // 0x70 ring head (self-linked)
    bep<LevelLinkRing> ring_prev;   // 0x74
    bep<ObjClass> parent;           // 0x78 the world's level when it was made
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(C30Level, nodes, 0x5c);
GOWC_OFFSET(C30Level, ring_next, 0x70);
#pragma clang diagnostic pop
GOWC_SIZE(C30Level, 0x7c);

}  // namespace gowc::engine
