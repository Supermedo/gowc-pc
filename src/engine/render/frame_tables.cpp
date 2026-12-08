// SuperMedo God of War Collection PC - decompiled GOW1 + GOW2: the frame's draw tables emptied and the frame's GS
// state packet (moved from src/gow1/render/gs_packet.cpp and draw_system.cpp).
#include "engine/render/frame_tables.h"
#include "gow1/render/video.h"
#include "gow1/render/vif_packet.h"

namespace gowc::render {

// @gow1 001e54c8 @gow2 002de1b0  one list emptied
void frame_table_clear(u8* tables, s32 group, s32 kind, s32 slot) {
    auto* head = reinterpret_cast<be<u32>*>(tables + 0x118 + 8 * (kind * 7 + group * 0x23 + slot));
    head[0] = 0;
    head[1] = 0;
}

// @gow1 001e54fc @gow2 002de1e4  the counters of both groups zeroed
void frame_tables_reset_counts(u8* tables) {
    for (u32 group = 0; group < 2; ++group)
        for (u32 row = 0; row < 5; ++row) {
            auto* w = reinterpret_cast<be<u32>*>(tables + group * 0x8c + row * 0x1c);
            for (u32 k = 0; k < 7; ++k) w[k] = 0;
        }
}

// @gow1 0019b4f8 @gow2 00292a50  the frame's GS state: XYOFFSET_2 centred on the render size, FRAME_2 the frame buffer,
// and register 8 (CLAMP_1) = 5, in one DMA CNT packet
void draw_gs_state_packet() {
    vif::begin_dma(0x10000000);
    *g_0069e1d0.get() = 0u;
    g_0069e1d0 = g_0069e1d0.get() + 1;
    vif::begin_direct();
    be<u32>* p = g_0069e1d0.get();
    p[3] = 0u;
    p[0] = 0x8003;   // GIF tag: 3 loops, EOP, A+D
    p[1] = 0x10000000;
    p[2] = 0xe;
    auto* q = reinterpret_cast<be<u64>*>(p + 4);
    const u32 w = g_video.render_w, h = g_video.render_h;
    const u64 ofx = u32((0x800 - (w >> 1)) << 4);
    const u64 ofy = u64(u32((0x800 - (h >> 1)) << 4)) + 8;
    q[0] = ofx | ofy << 32;
    q[1] = 0x19;     // XYOFFSET_2
    q[2] = u64(u32(g_video.offsets[0])) | u64((w >> 6) & 0x3ffffff) << 16 | u64(u32(g_video.fmt_18)) << 24;
    q[3] = 0x4d;     // FRAME_2
    q[4] = 5;
    q[5] = 8;        // CLAMP_1
    g_0069e1d0 = p + 0x10;
    vif::end_direct();
    vif::end_dma();
}


// every listed draw of the draw system's rings (5 groups x 8 slots at +0x2c) gets flag 2 at +0x10 (GOW1 the
// frame start, after a display mode change)
// @gow1 0019b790 @gow2 0029213c
void draw_rings_mark_pending(engine::ObjClass* c) {
    u8* s = reinterpret_cast<u8*>(c);
    for (u32 group = 0; group < 5; ++group)
        for (u32 slot = 0; slot < 8; ++slot) {
            const u32 ring = addr_of(s) + ((group * 8 + slot) << 3) + 0x2c;
            for (u32 l = u32(*ptr<be<u32>>(ring)); l != ring; l = u32(*ptr<be<u32>>(l))) {
                auto* flags = ptr<be<u32>>((l != 0 ? l - 4 : 0) + 0x10);
                *flags = u32(*flags) | 2;
            }
        }
}
}  // namespace gowc::render
