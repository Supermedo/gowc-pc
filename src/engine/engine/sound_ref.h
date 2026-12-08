// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: sound definitions and references
// (moved from src/gow1/engine/level_sets.cpp).
#pragma once
#include "gow1/engine/object.h"

namespace gowc::engine {

// a sound definition (type 1: the sound itself; type 2: a reference to one by name hash, resolved once)
struct SoundRef {
    be<u32> id;            // 0x00
    be<u32> handle;        // 0x04 the SCREAM handle (type 2: copied from the resolved sound)
    be<u32> hash;          // 0x08 type 2: the name hash of the sound
    bep<SoundRef> target;  // 0x0c type 2: the resolved sound (0: not yet)
};

bool sound_handle_alive(const be<u32>* handle);   // 0x1b2754 / GOW2 0x2a6500
bool sound_is_ref(const SoundRef* s);              // 0x1b2804 / GOW2 0x2a662c
bool sound_ref_resolve(SoundRef* s);               // 0x1b328c / GOW2 0x2a689c

}  // namespace gowc::engine
