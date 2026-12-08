// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: class 26's (GOW2 0x15's) nodes, the 0xd0-byte
// sound listener / emitter frames (GOW1: src/gow1/engine/level_sets.cpp C26Node, c26_node_make). Moved here: GOW2's game_init makes the root node with it.
#include "gow1/engine/object.h"

namespace gowc::engine {

struct C26Node {
    ObjLink link;      // 0x00
    be<u32> _08;       // 0x08 0x400
    be<u32> owner;     // 0x0c
    Mat4 m[3];         // 0x10 identity
};
GOWC_SIZE(C26Node, 0xd0);

// @gow1 001b1e50 @gow1 001b2578 @gow2 002a6108 @gow2 002a6274
void c26_node_construct(C26Node* n, u32 owner) {
    n->link.prev = nullptr;
    n->link.next = nullptr;
    n->owner = owner;
    n->_08 = 0x400;
    for (Mat4& m : n->m)
        for (int i = 0; i < 16; ++i) m.m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
}

// @gow1 001aebc8 @gow2 002a3684  a class 26 object's flags word (+0xa0) set (moved from src/gow1/game/actor.cpp: GOW2's lifts set their moving loop's with it)
void c26_obj_set_flags(Obj* o, u32 flags) { *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(o) + 0xa0) = flags; }

}  // namespace gowc::engine
