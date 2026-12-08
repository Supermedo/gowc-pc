// SuperMedo God of War Collection PC - decompiled GOW2: channel sets (GOW1 src/gow1/engine/channel_set.h). GOW2's
// base is 0x28 bytes: the button bits are 64-bit (+0x18 now, +0x20 the update before) and the description keeps
// its channel count at +0x14 (GOW1 +0x1c). The destructors are shared (channel_set_destruct 0x2b2fbc / destroy 0x2b2f44).
#pragma once
#include "gowc/types.h"

namespace gowc::engine {

struct ChannelSet2 {
    bep<const void> vt;      // 0x00 (table 0x517370: destruct, destroy, update 0x2b2c6c)
    bep<u8> owner;           // 0x04 the bytes read (the pads)
    bep<const u8> desc;      // 0x08 (+0x14 the channel count)
    bep<be<f32>> value;      // 0x0c channels this update
    bep<be<f32>> prev;       // 0x10 the update before
    be<u32> _14;             // 0x14
    be<u64> bits;            // 0x18 button bits this update
    be<u64> prev_bits;       // 0x20 the update before
};
GOWC_SIZE(ChannelSet2, 0x28);

void channel_set_construct2(ChannelSet2* s, void* owner, const void* desc);   // 0x2b3124

}  // namespace gowc::engine
