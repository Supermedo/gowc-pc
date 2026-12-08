// SuperMedo God of War Collection PC - decompiled GOW2: the FSWarp effect's draw (render command apply, g_fswarp_vt
// slot 2). The effect gate is Bloom's (bloom2.cpp): keys or second-list entries make it draw; unless paused the second
// list's ramps run and, on a later call in the same frame, the keys give the warp's buffers (warp_from_keys2) and enable
// it, else an enabled warp is reset (warp_buffers_reset2) and disabled. When rebuilt, the grid's packets go into the
// effect's arena (fswarp_draw2.cpp: start, animation, colours) and the draw (warp_draw2) follows the packet's DMA call.
#include "gowc/arena.h"
#include "gow1/render/vif_packet.h"
#include "gow1/render/video.h"
#include "gow2/render/effects.h"

extern "C" {
extern gowc::be<gowc::u32> g_008223e4;   // the "everything paused" flag (GOW1 0x6d03ec)
}

namespace gowc::render {
s32 warp_from_keys2(WarpBuffers* out, EffectKey* keys);   // 0x42d7a4 fswarp_blend2.cpp
// fswarp_draw2.cpp
void warp_grid_prepare2(FSWarp* e);                          // 0x2c9d40
void warp_grid_animate2(FSWarp* e);                          // 0x2cb9b8
void warp_colors2(FSWarp* e, View* view);                    // 0x2ca320
void warp_draw_setup2(FSWarp* e, View* view, const u8* p);   // 0x2ca50c
void warp_draw2(FSWarp* e);                                  // 0x246230

namespace {
struct V4 { float x, y, z, w; };   // a vector passed by value (in GPR pairs on the PS3)

void put(u8* b, u32 off, float v) { *reinterpret_cast<be<f32>*>(b + off) = v; }
void put3(u8* b, u32 off, const V4& v) { put(b, off, v.x); put(b, off + 4, v.y); put(b, off + 8, v.z); }
void put4(u8* b, u32 off, const V4& v) { put3(b, off, v); put(b, off + 12, v.w); }

// @gow2 002c7900  buffer 1 (0x1c bytes): two flag bytes and six floats
void warp_set1(u8* b, u8 a, u8 c, float f1, float f2, float f3, float f4, float f5, float f6) {
    put(b, 0x18, f6);
    b[0] = a;
    b[1] = c;
    put(b, 4, f1);
    put(b, 8, f2);
    put(b, 0xc, f3);
    put(b, 0x10, f4);
    put(b, 0x14, f5);
}
// @gow2 002c79b0  buffer 2 (8 bytes): two floats
void warp_set2(u8* b, float f1, float f2) {
    put(b, 4, f2);
    put(b, 0, f1);
}
// @gow2 002c79e8  buffer 3 (0x18 bytes): two halves and five floats
void warp_set3(u8* b, u16 a, u16 c, float f1, float f2, float f3, float f4, float f5) {
    put(b, 0x14, f5);
    *reinterpret_cast<be<u16>*>(b) = a;
    *reinterpret_cast<be<u16>*>(b + 2) = c;
    put(b, 4, f1);
    put(b, 8, f2);
    put(b, 0xc, f3);
    put(b, 0x10, f4);
}
// @gow2 002c7b00  buffer 4 (0x20 bytes): eight floats
void warp_set4(u8* b, float f1, float f2, float f3, float f4, float f5, float f6, float f7, float f8) {
    put(b, 0x1c, f8);
    put(b, 0, f1);
    put(b, 4, f2);
    put(b, 8, f3);
    put(b, 0xc, f4);
    put(b, 0x10, f5);
    put(b, 0x14, f6);
    put(b, 0x18, f7);
}
// @gow2 002c7be0  buffer 5 (0x20 bytes): two vectors
void warp_set5(u8* b, V4 a, V4 c) {
    put4(b, 0, a);
    put4(b, 0x10, c);
}
// @gow2 002c7ca0  buffer 6 (0x50 bytes): c, d, e at 0..0x2c, a's xyz at 0x30, f at 0x3c, b's xyz at 0x40 (0x4c kept)
void warp_set6(u8* b, float f, V4 a, V4 bb, V4 c, V4 d, V4 e) {
    put3(b, 0x30, a);
    put3(b, 0x40, bb);
    put4(b, 0, c);
    put4(b, 0x10, d);
    put4(b, 0x20, e);
    put(b, 0x3c, f);
}
// @gow2 002c7d8c  buffer 7 (0x40 bytes): three vectors, then three floats at 0x30 (0x3c kept)
void warp_set7(u8* b, float f1, float f2, float f3, V4 p, V4 q, V4 r) {
    put4(b, 0, p);
    put4(b, 0x10, q);
    put4(b, 0x20, r);
    put(b, 0x38, f3);
    put(b, 0x30, f1);
    put(b, 0x34, f2);
}
// @gow2 002c7e24  buffer 8 (8 bytes): four halves set to one value
void warp_set8(u8* b, u16 v) {
    auto* h = reinterpret_cast<be<u16>*>(b);
    h[3] = v;
    h[0] = v;
    h[2] = v;
    h[1] = v;
}
// @gow2 002c7f58  buffer 9 (0x20 bytes): -v, v four times
void warp_set9(u8* b, float v) {
    put(b, 0x1c, v);
    put(b, 4, v);
    put(b, 0xc, v);
    put(b, 0x14, v);
    put(b, 0x18, -v);
    put(b, 0, -v);
    put(b, 8, -v);
    put(b, 0x10, -v);
}
}  // namespace

// @gow2 002c80ec  the warp's buffers back to their defaults: blocks 1..9 set, the flag to 0x80, then the state
// (block 0) rebuilt (a tail call; a missing block is passed as null, as on the PS3)
void warp_buffers_reset2(WarpBuffers* w) {
    warp_set1(w->buf(1), 1, 1, 0.05f, 0.05f, 0.999f, 0.999f, 4.0f, 4.0f);
    warp_set2(w->buf(2), 1.0f, 1.0f);
    warp_set3(w->buf(3), 0x80, 0x10, 0.0f, 0.0f, 16.0f, 16.0f, 1.0f);
    warp_set4(w->buf(4), 0.0f, 0.0f, 16.0f, 16.0f, 1.0f, 0.0f, 3.25f, 1.0f);
    warp_set5(w->buf(5), {0.5f, 0.5f, 0.5f, 0.5f}, {0.625f, 0.625f, 0.625f, 0.5f});
    warp_set6(w->buf(6), 1.0f, {0.0f, 0.0f, 0.0f, 0.0f}, {1.0f, 2.5f, 4.0f, 0.0f}, {0.5f, 0.5f, 0.5f, 0.0f},
              {0.5f, 0.5f, 0.5f, 0.25f}, {0.5f, 0.5f, 0.0f, 0.5f});
    warp_set7(w->buf(7), 0.0f, 0.5f, 1.0f, {0.5f, 0.0f, 0.0f, 0.5f}, {0.5f, 0.5f, 0.0f, 0.25f},
              {0.5f, 0.5f, 0.5f, 0.0f});
    warp_set8(w->buf(8), 0);
    warp_set9(w->buf(9), 16.0f);
    w->ready = 0x80;
    warp_state_construct(w->buf(0));
}

// @gow2 002cca9c  the FSWarp command's apply: the gate (as Bloom's), the keys dropped and the pending bits (0..2)
// cleared; with nothing to draw it stops there. When the warp was keyed, reset or paused the grid is rebuilt into the
// arena (its start again when state bytes 0..2 changed; the blend word from the ready byte and state byte 3; the slots
// 0xec..0x100 set, each change marking flag 2) and flag 8 set; with flag 8 the packet is called and drawn.
void fswarp_apply2(RenderCmd* cmd, View* view) {
    auto* e = static_cast<FSWarp*>(cmd);
    const bool paused = u32(g_008223e4) != 0;
    bool active = e->keys.get() != nullptr || u32(e->list2) != 0;
    if (!active && e->enabled && paused) active = true;
    bool rebuild = true;
    if (!paused) {
        render_effect_ramps2(e);
        bool keyed = false;
        if (u32(e->_30) == u32(g_video.frame)) {
            if (EffectKey* k = e->keys.get()) {
                warp_from_keys2(&e->bufs, k);
                e->enabled = 1;
                keyed = true;
            }
        } else {
            e->_30 = u32(g_video.frame);
        }
        if (!keyed) {
            rebuild = e->enabled != 0;
            if (rebuild) {
                warp_buffers_reset2(&e->bufs);
                e->enabled = 0;
            }
        }
    }
    render_effect_keys_clear(e);
    e->flags = u32(e->flags) & ~7u;
    if (!active) return;
    if (rebuild) {
        const u8* st = e->bufs.buf(0);
        if (s16(e->_d8) != st[0] || s16(e->_dc) != st[2] || s16(e->_da) != st[1]) {
            e->_d8 = s16(st[0]);
            e->_dc = s16(st[2]);
            e->_da = s16(st[1]);
            warp_grid_prepare2(e);
        }
        const u64 hi = u64(e->bufs.ready) << 32;
        const u8 mode = e->bufs.buf(0)[3];
        const u64 key = hi | (mode == 1 ? 0x48u : mode == 2 ? 0x42u : 0x44u);
        if (u32(e->_ec) != 0) { e->_ec = 0; e->flags = u32(e->flags) | 2; }
        if (u32(e->_f0) != 1) { e->_f0 = 1; e->flags = u32(e->flags) | 2; }
        if (s32(e->_f4) != 0) { e->_f4 = 0; e->flags = u32(e->flags) | 2; }
        if (u64(e->_f8) != key) { e->_f8 = key; e->flags = u32(e->flags) | 2; }
        if (u32(e->_100) != 1) { e->_100 = 1; e->flags = u32(e->flags) | 2; }
        mem::DoubleArena* a = e->arena.get();
        vif::push_arena(a);
        a->vt->swap(a);
        vif::use_arena(a);
        vif::begin_dma(0x60000000u);
        vif::put_word(0u);
        vif::begin_direct();
        warp_draw_setup2(e, view, e->bufs.buf(6));
        warp_grid_animate2(e);
        warp_colors2(e, view);
        vif::end_direct();
        vif::end_dma();
        vif::align16();
        vif::pop_arena();
        e->flags = u32(e->flags) | 8;
    }
    if (u32(e->flags) & 8) {
        const u32 lo = addr_of(e->arena->lo.get());
        vif::align16();
        vif::put_word(0x50000000u);
        vif::put_word(lo);
        warp_draw2(e);
    }
}

}  // namespace gowc::render
