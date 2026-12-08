// SuperMedo God of War Collection PC - GOW2's collision object and shape table (moved from coll_record2.cpp,
// For the collision level's pair code in coll_level.cpp).
#pragma once
#include "gow1/engine/collision.h"
#include "gow1/engine/object.h"

namespace gowc::engine {

// GOW2's collision object (0x4c bytes; GOW1 CollisionObj 0x50 has a word more before the shape)
struct CollisionObj2 : Obj {
    be<u32> _20[3];          // 0x20
    be<u32> _2c;             // 0x2c 2
    be<u32> _30[4];          // 0x30
    be<u32> _40;             // 0x40
    bep<CollShape> shape;    // 0x44
    be<u32> group;           // 0x48 slot 0x48 of the world
};
GOWC_SIZE(CollisionObj2, 0x4c);

// GOW2's shape table (15 slots, GOW1 CollShapeVt 0x5c bytes)
struct CollShapeVt2 {
    void (*slot[15])();
};

// a GOW2 shape: its table and its object (GOW1 CollShape)
struct CollShape2 {
    bep<const CollShapeVt2> vt;   // 0x00
    bep<CollisionObj2> owner;     // 0x04
};

}  // namespace gowc::engine
