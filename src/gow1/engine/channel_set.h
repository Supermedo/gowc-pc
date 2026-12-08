// SuperMedo God of War Collection PC - decompiled GOW1: channel sets (0x1be160-0x1be774): a set of float
// channels fed each update from an owner's bytes (the pads) by a description; derived sets (the hero's
// joint set, rope.cpp) build on it.
#pragma once
#include "gowc/types.h"

namespace gowc::engine {

// a description's records
struct ChannelInput {        // 0x10: channel += clamp(owner[0x10 + byte] - bias, 0, range) * scale / range + offset
    u8 byte, channel, bias, range;
    be<f32> offset, scale;
    be<u32> table;           // 0x0c nonzero: channel = table[owner byte - bias] instead
};
struct ChannelButton {       // 0x08: bit `bit` of ChannelSet::bits from pad bit `pad_bit` (held bits +0x28)
    u8 pad_bit, bit, _2[2];
    be<u32> kind;            // 0x04 0 held, 1 newly pressed
};
struct ChannelRange {        // 0x0c: a channel's clamp
    be<f32> lo, hi;
    be<u32> _8;
};
GOWC_SIZE(ChannelInput, 0x10);
GOWC_SIZE(ChannelButton, 0x8);
GOWC_SIZE(ChannelRange, 0xc);

// the description: input bytes -> channels
struct ChannelDesc {
    be<u32> inputs;          // 0x00 16-byte input records (byte, channel, bias, range; scale, offset, ...)
    be<u32> input_count;     // 0x04
    be<u32> combos;          // 0x08 8-byte records
    be<u32> combo_count;     // 0x0c
    be<u32> codes;           // 0x10 8-byte records (pad code, bit)
    be<u32> code_count;      // 0x14
    be<u32> ranges;          // 0x18 12-byte records per channel (min, max, -)
    be<u32> channels;        // 0x1c channel count
};

// the base (0x20 bytes, vtable 0x4d68a0: dtor, destroy, update)
struct ChannelSet {
    bep<const void> vt;          // 0x00
    bep<u8> owner;               // 0x04 the bytes read (the pads)
    bep<const ChannelDesc> desc; // 0x08
    bep<be<f32>> value;          // 0x0c channels this update
    bep<be<f32>> prev;           // 0x10 the update before
    be<u32> bits;                // 0x14 button bits this update
    be<u32> prev_bits;           // 0x18 the update before
    be<u32> code_bits;           // 0x1c pad codes entered
};
GOWC_SIZE(ChannelSet, 0x20);

void channel_set_construct(ChannelSet* s, void* owner, const void* desc);   // 0x1be6cc
void channel_set_destruct(ChannelSet* s);                                   // 0x1be560 / 0x1be5c0
void channel_set_destroy(ChannelSet* s);                                    // 0x1be4e8
void channel_set_set_desc(ChannelSet* s, const void* desc);                 // 0x1be158 (the channel count kept)
void channel_set_update(ChannelSet* s);                                     // 0x1be160

}  // namespace gowc::engine
