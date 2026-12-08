// SuperMedo God of War Collection PC - decompiled GOW1 / GOW2: the GS/VU packet's scratch command buffer (moved from
// src/gow1/render/gs_packet.cpp: GOW2's gs_packet_build2 uses it; the same code in both games).
#include <cstring>

#include "gow1/render/gfx.h"
#include "gow1/render/mesh.h"
#include "sdk/gcm_inline.h"
#include "sdk/ps3_api.h"

namespace gowc::render {

namespace {
// @gow1 00234bc0 @gow2 002ef590  a context over a local buffer (compiled_shader.cpp has the shared copy file-local)
void scratch_context_init(ps3::CellGcmContextData* c, be<u32>* buffer, u32 size) {
    size &= ~3u;
    c->callback = nullptr;
    c->begin = buffer;
    c->current = buffer;
    c->end = reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(buffer) + size - 4);
}
}  // namespace

// @gow1 00237044  VU scratch words (GOW2 0x2f1a14 is tagged @lib cellGcmSetDrawArraysMeasureSize in gcm_inline.h) for (count-1)>>8 packets in groups of 2047
void vu_scratch_words(be<u32>* rec, u32, u32, s32 count) {
    const u32 n = u32(count - 1) >> 8;
    const u32 t = u32((u64(n) * 0x200401ull) >> 32);
    const u32 mid = (n - t) / 2 + t;
    const u32 q = mid >> 10;
    const u32 groups = (mid << 1) & 0xfffff800u;
    const u32 rem = n - q * 2047u;
    const u32 extra = rem ? rem + 1 : 0;
    rec[2] = u32(rec[2]) + ((extra + groups) << 2) + 0x28;
}

// @gow1 001f6d34 @gow2 0015036c  a main-memory command buffer of JUMP-to-self holes (0x80 apart) ending in RETURN
GcmHeapBlock* gs_packet_scratch(Gfx* g, s32 count, be<u32>* size) {
    be<u32> rec[3];
    rec[0] = 0;
    rec[1] = 0x400000;
    rec[2] = 0;
    vu_scratch_words(rec, 5, 0, count);
    const u32 bytes = (u32(rec[2]) - u32(rec[0]) + 0x8b) & ~0x7fu;
    GcmHeapBlock* block = gfx_vram_alloc(g, bytes, 0x80, 1, 1);
    auto* words = reinterpret_cast<be<u32>*>(block->address.get());
    ps3::CellGcmContextData ctx;
    scratch_context_init(&ctx, words, bytes);
    std::memset(block->address.get(), 0, bytes);
    while (ctx.current.get() < ctx.end.get()) {
        be<u32> offset;
        cellGcmAddressToOffset(ctx.current.get(), &offset);
        be<u32>* at = ctx.current.get();
        ctx.current = reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(at) + 0x80);
        *at = CELL_GCM_JUMP(u32(offset));
    }
    *size = bytes;
    ctx.end.get()[-1] = CELL_GCM_RETURN;
    return block;
}

}  // namespace gowc::render
