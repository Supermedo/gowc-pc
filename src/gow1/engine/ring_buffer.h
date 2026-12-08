// SuperMedo God of War Collection PC - decompiled GOW1: a byte ring buffer (0x14 bytes, 0x1e7b34-0x1e7e88).
// The level file loader streams the wad through one of 0x40000 bytes (record_types.cpp's scratch).
#pragma once
#include "gowc/types.h"

namespace gowc::engine {

struct RingBuffer {
    bep<u8> data;     // 0x00
    be<s32> write;    // 0x04 next byte written
    be<s32> read;     // 0x08 next byte read
    be<s32> size;     // 0x0c
    be<s32> count;    // 0x10 bytes held
};
GOWC_SIZE(RingBuffer, 0x14);

void ring_construct(RingBuffer* b, u32 size);              // 0x1e7d40 (copy 0x1e7ce4) data from the Root heap
void ring_destruct(RingBuffer* b);                         // 0x1e7c94 (copy 0x1e7cbc)
u8* ring_take(RingBuffer* b, s32 n);                       // 0x1e7b34 consume n bytes in place: their address
u8* ring_commit(RingBuffer* b, s32 n);                     // 0x1e7b70 n bytes were written at the write position
u8* ring_write(RingBuffer* b, s32 n, const void* src);     // 0x1e7bac
u8* ring_read(RingBuffer* b, s32 n, void* dst);            // 0x1e7d9c

}  // namespace gowc::engine
