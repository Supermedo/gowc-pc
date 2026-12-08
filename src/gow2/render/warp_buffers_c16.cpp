// SuperMedo God of War Collection PC - decompiled GOW2: the warp buffer set built for a given state
// (the per-use variant of warp_buffers_construct in effects.cpp). Checked against the asm.
#include "gow2/render/effects.h"

#include "gow1/mem/heap.h"

namespace gowc::render {

void warp_block_construct(be<f32>* w);   // 0x2c7c38 (effects.cpp)

namespace {
template <class T>
void rel_set(be<s32>& field, T* p) {   // 0x42d684..0x42d6f0, one per field
    field = s32(addr_of(p) - addr_of(&field));
}
void* heap16(u32 size) { return mem::heap_alloc(mem::heap_current(), size, 0x10); }
}  // namespace

// @gow2 002cd340 @gow2 002cd60c (true twin, same callees)  rel[0] the caller's state (its +1 and +2 pick the buffers);
// rel[1..7] none, rel[8] 8 and rel[9] 0x20 bytes (16-aligned), ready 0; state +1: 1 rel[1] 0x1c bytes, 2 rel[2] 8,
// 3 rel[3] 0x18 (alloc), 4 rel[4] 0x20 (16-aligned); state +2: 1 rel[5] 0x20, 2 rel[6] the 0x50 block, 3 rel[7] 0x40
void warp_buffers_construct_for_c16(WarpBuffers* w, const u8* state) {
    rel_set(w->rel[0], state);
    for (int i = 1; i < 8; i++) w->rel[i] = 0;
    rel_set(w->rel[8], heap16(8));
    rel_set(w->rel[9], heap16(0x20));
    w->ready = 0;
    switch (state[1]) {
    case 1: rel_set(w->rel[1], mem::alloc(0x1c)); break;
    case 2: rel_set(w->rel[2], mem::alloc(8)); break;
    case 3: rel_set(w->rel[3], mem::alloc(0x18)); break;
    case 4: rel_set(w->rel[4], heap16(0x20)); break;
    default: break;
    }
    switch (state[2]) {
    case 2: {
        auto* b = static_cast<be<f32>*>(heap16(0x50));
        warp_block_construct(b);
        rel_set(w->rel[6], b);
        break;
    }
    case 3: rel_set(w->rel[7], heap16(0x40)); break;
    case 1: rel_set(w->rel[5], heap16(0x20)); break;
    default: break;
    }
}

}  // namespace gowc::render
