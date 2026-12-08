// SuperMedo God of War Collection PC - decompiled GOW1: a class-4 object (a level's script object: run each
// frame through its script type's callback or its script).
#pragma once
#include "gowc/types.h"
#include "gow1/engine/object.h"

namespace gowc::engine {

struct C4Node;
struct C4NodeRing;

// a class 4 object (0x70 bytes, from its level's pool): run each frame through a callback or its script,
// with a reload delay; its children hang off a ring like the nodes'
struct C4Obj : Obj {
    bep<C4Node> node;                 // 0x20
    bep<C4NodeRing> children;         // 0x24
    be<u16> delay_reset;              // 0x28 frames to skip after each run (0: none)
    be<s16> delay;                    // 0x2a frames still to skip
    bfn<void(C4Obj*)> run;            // 0x2c
    bfn<void(C4Obj*)> release;        // 0x30 set by a script type that owns state (0: none)
    bep<void> enter;                  // 0x34 called when the level is entered (an OPD)
    be<u32> _38;                      // 0x38
    bfn<void(C4Obj*)> reset;          // 0x3c set by a script type that can be reset
    bep<void> script;                 // 0x40
    be<u16> flags;                    // 0x44 bit 0: run the script instead of `run`
    be<u16> _46;
    be<u32> enabled;                  // 0x48
    bep<void> type_state;             // 0x4c the script type's own state (made on its first run)
    bep<u8> data;                     // 0x50 the definition's data (heap)
    be<u32> data_size;                // 0x54
    be<u32> data_offset;              // 0x58 where the type's words start in `data`
    u8 _5c[0x14];
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(C4Obj, run, 0x2c);
GOWC_OFFSET(C4Obj, type_state, 0x4c);
GOWC_OFFSET(C4Obj, data_offset, 0x58);
#pragma clang diagnostic pop
GOWC_SIZE(C4Obj, 0x70);

}  // namespace gowc::engine
