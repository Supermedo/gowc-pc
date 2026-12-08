// SuperMedo God of War Collection PC - decompiled GOW2: class 3's level object (the animation players' pooled server)
#pragma once
#include "gow1/engine/pooled_server.h"

namespace gowc::engine {

// a class 3 level (GOW2: 0x130 bytes)
struct Class3Level2 : PooledServer {
    u8 _4c[0xc8];                    // 0x4c the per-size pools: 3 x 17 from 0x48 (over the base's pool word; GOW1 3 x 15)
    bep<mem::Pool> objects;          // 0x114 the 0x3c-byte animation players
    be<u32> stride;                  // 0x118 0x80
    be<u32> n_sized;                 // 0x11c 0x44
    be<u32> _120;                    // 0x120 0x2200
    be<u32> grow;                    // 0x124 4
    be<u32> align;                   // 0x128 0x10
    bep<bep<mem::Pool>> sized;       // 0x12c 0 until the pools are made
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(Class3Level2, objects, 0x114);
GOWC_OFFSET(Class3Level2, sized, 0x12c);
#pragma clang diagnostic pop
GOWC_SIZE(Class3Level2, 0x130);

void class3_ensure_pools2(Class3Level2* l);                          // 0x227f2c (class3_player2.cpp)
ObjHdr* class3_obj_alloc2(ObjClass* c, const ObjDef* def);           // 0x410f4c slot 0x4c
u32* class3_sized_info2(void* obj);                                  // 0x20e258
u8* class3_alloc_type2(void* obj, s32 type);                         // 0x20e2d0

// what a pose channel's frame (0x218990) learns from its tracks (their slot 4): a 16-bit hash (and byte sum) of the
// clip ids played and the first 100 ids (host-side only, GOW1's PoseClipSet)
struct PoseClipSet2 {
    u16 hash;          // starts 0xd971
    u16 mul;           // 0xce6d
    u16 add;           // 0x58bf
    u16 _06;
    u32 sum;           // the hashed bytes added up
    u32 ids[100];
    u32 count;
};

}  // namespace gowc::engine
