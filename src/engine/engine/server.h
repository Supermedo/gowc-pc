// SuperMedo God of War Collection PC - decompiled GOW1 / GOW2: the server class (vtable GOW1 0x4d6360, GOW2
// 0x516f78), the class manager the "...Server" definitions make (src/engine/engine/server.cpp).
#pragma once
#include "gow1/engine/object.h"

namespace gowc::engine {

// a class manager with a ring of members instead of the active list
struct Server {
    bep<const ObjClassVt> vt;   // 0x00
    ObjHdr hdr;                 // 0x04
    be<u32> max_active;         // 0x18
    be<u32> _1c;                // 0x1c
    be<s32> _20;                // 0x20 -1
    ObjLink members;            // 0x24 a ring (empty: points at itself)
    bep<ObjLink> _2c;           // 0x2c cursor: the member added last
    be<u32> _30;                // 0x30
};
GOWC_SIZE(Server, 0x34);

extern const ObjClassVt g_server_vt;
ObjHdr* server_alloc(ObjClass*, const ObjDef* def);    // GOW1 0x1bd9bc, GOW2 0x2b24d0
ObjHdr* server_alloc_in(Server* s, const ObjDef* def);   // its construction, in place

}  // namespace gowc::engine
