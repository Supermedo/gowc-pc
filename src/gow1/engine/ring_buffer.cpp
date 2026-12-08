// SuperMedo God of War Collection PC - decompiled GOW1: the byte ring buffer (see ring_buffer.h).
#include "gow1/engine/ring_buffer.h"

#include <cstring>

#include "gow1/mem/heap.h"

namespace gowc::engine {

// @gow1 001e7d40 @gow2 002e0d58  @gow1 001e7ce4 @gow2 002e0cfc
void ring_construct(RingBuffer* b, u32 size) {
    b->write = 0;
    b->count = 0;
    b->read = 0;
    b->size = s32(size);
    b->data = static_cast<u8*>(mem::heap_alloc(mem::g_root_heap.get(), size, 0x40));
}

// @gow1 001e7c94 @gow2 002e0cac  @gow1 001e7cbc @gow2 002e0cd4
void ring_destruct(RingBuffer* b) { mem::free(b->data); }

// @gow1 001e7b34 @gow2 002e0b20  (the caller makes sure the n bytes do not wrap)
u8* ring_take(RingBuffer* b, s32 n) {
    const s32 r = b->read;
    b->count = s32(b->count) - n;
    b->read = (r + n) % s32(b->size);
    return b->data.get() + r;
}

// @gow1 001e7b70 @gow2 002e0b88
u8* ring_commit(RingBuffer* b, s32 n) {
    const s32 w = b->write;
    b->count = s32(b->count) + n;
    b->write = (w + n) % s32(b->size);
    return b->data.get() + w;
}

// @gow1 001e7bac @gow2 002e0bc4  PS3 bug kept: when the bytes wrap, the second part is copied from the buffer itself
// (data + the first part's length), not from src
u8* ring_write(RingBuffer* b, s32 n, const void* src) {
    const s32 w = b->write;
    const s32 to_end = s32(b->size) - w;
    u8* dst = b->data.get() + w;
    if (w + n > s32(b->size)) {
        std::memcpy(dst, src, u32(to_end));
        std::memmove(b->data.get(), b->data.get() + to_end, u32(n - to_end));
    } else {
        std::memcpy(dst, src, u32(n));
    }
    b->count = s32(b->count) + n;
    b->write = (w + n) % s32(b->size);
    return dst;
}

// @gow1 001e7d9c @gow2 002e0db4
u8* ring_read(RingBuffer* b, s32 n, void* dst) {
    const s32 r = b->read;
    const s32 to_end = s32(b->size) - r;
    u8* src = b->data.get() + r;
    if (r + n > s32(b->size)) {
        std::memcpy(dst, src, u32(to_end));
        std::memcpy(static_cast<u8*>(dst) + to_end, b->data.get(), u32(n - to_end));
    } else {
        std::memcpy(dst, src, u32(n));
    }
    b->count = s32(b->count) - n;
    b->read = (r + n) % s32(b->size);
    return src;
}

}  // namespace gowc::engine
