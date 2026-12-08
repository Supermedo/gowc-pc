// SuperMedo God of War Collection PC - decompiled GOW2: the class-4 handles game systems make (a script object
// running a callback every frame; GOW1: src/gow1/game/c4_handle.h). Moved here from game_init.cpp.
#pragma once
#include "gowc/game.h"
#include "gowc/types.h"
#include "gow1/engine/object.h"

namespace gowc::game {

// what a class-4 handle is made from (0x24; only +0x1c..+0x22 are read)
struct C4HandleParams {
    be<u32> id;            // 0x00 4
    char name[0x18];       // 0x04
    be<u16> _1c, _1e, _20, _22;
};
GOWC_SIZE(C4HandleParams, 0x24);

// GOW2's class-4 definition (0x50; GOW1's is 0x30, game/c4_handle.h)
struct C4HandleDef2 {
    be<u32> id;            // 0x00 4
    be<u32> _04;
    char name[0x18];       // 0x08 the default name (0x4c8f18, empty)
    be<u16> _20, _22;      // 0x20 params +0x1e, +0x1c
    be<u32> _24, _28, _2c;
    bep<void> cb;          // 0x30 the per-frame callback
    be<u32> _34, _38, _3c;
    be<u16> _40, _42;      // 0x40 params +0x22, +0x20
    bep<void> buf;         // 0x44 freed by the caller after the create
    be<u32> _48, _4c;
};
GOWC_SIZE(C4HandleDef2, 0x50);

void c4_handle_def_init2(C4HandleDef2* d, const C4HandleParams* p, void* cb);   // 0x250e3c (game_init.cpp)
// a handle (params +0x1e = f1e, empty name) running cb every frame, made (game_init.cpp) / made and activated
engine::ObjHdr* c4_handle_create2(u16 f1e, void* cb);
engine::ObjHdr* c4_handle_spawn2(u16 f1e, void* cb);

}  // namespace gowc::game
