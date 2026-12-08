// SuperMedo God of War Collection PC - decompiled GOW1 / GOW2: a pad's motor request (rumble.h), moved here from
// src/gow1/engine/rumble.cpp (GOW2's rumble manager 0xca0b4 sets the motors too).
#include "gow1/engine/rumble.h"

namespace gowc::engine {

// @gow1 001c05c8 @gow2 002b503c  (PadState: +0x24 the small motor's flag, +0x10+which the request bytes, +0x28 the held bits
// where bit `which` marks a request)
void pad_set_actuator(void* pad, u32 which, u32 value) {
    auto* p = static_cast<u8*>(pad);
    auto& bits = *reinterpret_cast<be<u32>*>(p + 0x28);
    if (which == 0x14) {
        if (value == 0) {
            p[0x24] = 0;
            bits = u32(bits) & ~(1u << which);
            return;
        }
        p[0x24] = 1;
    } else {
        p[0x10 + which] = u8(value);
        if (value == 0) {
            bits = u32(bits) & ~(1u << (which & 31));
            return;
        }
    }
    bits = u32(bits) | (1u << which);
}

}  // namespace gowc::engine
