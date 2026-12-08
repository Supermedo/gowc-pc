// SuperMedo God of War Collection PC - decompiled GOW1: the pooled manager (table 0x4d4380 over the class
// manager base). Its objects come from a pool of its own; a ring of 12-byte nodes (from the 12-byte pool)
// lists what it loaded. Several level classes allocate one of these per level (cameras, textures, ...).
#pragma once
#include "gow1/engine/instance.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"

namespace gowc::engine {

struct PooledServer : ObjClass {
    be<u32> _30;               // 0x30 1
    be<u32> _34;               // 0x34 0
    u8 _38[4];
    bep<void> nodes_next;      // 0x3c list of 12-byte nodes (sentinel = &nodes_next)
    bep<void> nodes_prev;      // 0x40
    u8 _44[4];
    bep<mem::Pool> pool;       // 0x48 the objects
};
GOWC_SIZE(PooledServer, 0x4c);

// (elem 0: no pool is made)
// the inlined constructor (tables 0x4d1770, 0x4d16f8, 0x4d4380): the header from def, the type becomes the
// manager's own class index, then vt and a pool of elem-byte objects (growing by 0x20)
void pooled_server_init(PooledServer* s, const ObjDef* def, const ObjClassVt* vt, u32 elem, u32 align = 8,
                        u16 grow = 0x20);
// the destructor's shared part (0x4d4380): destroys the pool, frees the node ring, back to the root table
void pooled_server_release(PooledServer* s);
// ... without the pool (servers whose +0x48 is not a pool of their own)
void pooled_server_release_nodes(PooledServer* s);

// a class 12 texture copied for a clone; map: a render::CloneMap (its pairs from +0xc, count +4)
void c12_texture_clone(u8* d, u32 source, u8* map);   // 0x1a0cb0


}  // namespace gowc::engine
