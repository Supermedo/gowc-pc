// SuperMedo God of War Collection PC - decompiled GOW1: the 0x30-byte class-4 definition the game code builds
// on the stack to make a class-4 "handle" object (an object that only runs a callback each frame).
#pragma once
#include "gowc/types.h"
#include "gow1/engine/object.h"

namespace gowc::game {

struct C4HandleDef {
    be<u32> id;            // 0x00 4
    be<u32> _04;           // 0x04
    be<u16> a;             // 0x08 (copied to the object's +0x10: its update order)
    be<u16> b;             // 0x0a
    be<u32> xform[4];      // 0x0c
    bep<void> cb;          // 0x1c the per-frame callback (PS3: an OPD; native: a function pointer)
    be<u16> d;             // 0x20
    be<u16> c;             // 0x22
    bep<void> buf;         // 0x24
    be<u32> buf_size;      // 0x28
    be<u32> buf_cap;       // 0x2c
};
GOWC_SIZE(C4HandleDef, 0x30);

// 0x15be1c blood_spots.cpp
void c4_handle_def_init(C4HandleDef* d, u16 a, u16 b, u16 c, u16 e, void* cb, const u32* xform, const void* src,
                        u32 src_size, u32 cap);

// The pattern every caller inlines: a default definition with order `a` and callback `cb`, created by the
// class-4 manager, the definition's buffer freed, the new object activated.
engine::ObjHdr* c4_handle_spawn(u16 a, void* cb);

}  // namespace gowc::game
