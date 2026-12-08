// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: a texture cloned for a material clone
// (moved from src/gow1/render/material.cpp).
#include "gow1/engine/object.h"
#include "gow1/engine/pooled_server.h"
#include "gow1/mem/heap.h"
#include "gow1/render/material.h"

namespace gowc::render {

// @gow1 001e729c @gow2 002e029c  a texture cloned into a level's texture server: a pool object built from the source
// (0x1a0cb0) and activated in the server
u32 texture_clone(void* level, u32 texture, CloneMap* map) {
    auto* server = static_cast<engine::ObjClass*>(level);
    void* t = mem::pool_alloc(*reinterpret_cast<bep<mem::Pool>*>(static_cast<u8*>(level) + 0x48));
    engine::c12_texture_clone(static_cast<u8*>(t), texture, reinterpret_cast<u8*>(map));
    server->vt->activate(server, static_cast<engine::ObjHdr*>(t));
    return addr_of(t);
}

}  // namespace gowc::render
