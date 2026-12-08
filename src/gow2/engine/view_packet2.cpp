// SuperMedo God of War Collection PC - decompiled GOW2: a view's per-frame packet (0xf0 bytes from the top of the
// frame arena; GOW1 view_packet.cpp). The render server's frame makes one per live view, twice (the second with
// the near plane 0.005 further out). GOW2 keeps GOW1's projection terms, scissor and XY offset, but builds only the
// GIF packet (one A+D tag with SCISSOR_1 and XYOFFSET_1 under a VIF UNPACK), and notes the view at +0xe8. A view's
// matrices count as stale when its camera's +0x100 has bit 0 or 1 (GOW1: +0x100 or +0x104 nonzero).
#include <cstring>

#include "gow1/engine/view_packet.h"
#include "gow1/mem/frame_arena.h"
#include "gow1/mem/heap.h"
#include "gow1/render/video.h"
#include "gow1/render/view.h"
#include "gow1/render/vif_packet.h"

extern "C" {
extern gowc::be<gowc::u32> g_007f4388;      // which of the two VU buffer addresses is next (GOW1 0x6a24b0)
extern gowc::be<gowc::u32> g_007f438c[2];   // the two VU buffer addresses, reset to 0x24b, 0xf6 (GOW1 0x6a24b4)
}

namespace gowc::engine {

using render::View;

namespace {

// the view's matrices are current (its camera's too)
void view_refresh2(View* v) {
    auto* head = reinterpret_cast<render::ViewLink*>(&v->cameras);
    render::ViewLink* l = v->cameras.next.get();
    const u8* cam = l != head ? reinterpret_cast<const u8*>(l->camera.get()) : nullptr;
    if (u32(v->dirty) != 0 || (cam && (u32(*reinterpret_cast<const be<u32>*>(cam + 0x100)) & 3) != 0)) {
        render::view_update(v);
    }
}

// clamped into [0, n - 1] (a negative value first to 0; signed compares)
s32 clamp_index(s32 v, s32 n) {
    if (v < 0) v = 0;
    return v < n ? v : n - 1;
}

// the arena the packet is written through (a stack object on the PS3; static here so the arena stack's 32-bit
// pointers can hold it)
mem::DoubleArena g_gif_arena2;

// the next VU buffer address (the two alternate)
u32 next_vu_buffer() {
    const u32 t = 1 - u32(g_007f4388);
    g_007f4388 = t;
    return g_007f438c[t];
}

}  // namespace

// @gow2 0029bd54 @gow2 0029b4b4  (GOW1 view_packet_build 0x1a4f5c)
void view_packet_build2(ViewPacket* p, View* v) {
    p->view = v;
    view_refresh2(v);
    view_packet_set_offset(p, v->screen_offset);
    view_refresh2(v);
    view_packet_set_scale(p, v->screen_scale);
    view_refresh2(v);
    view_packet_set_proj(p, v->proj);
    view_refresh2(v);
    view_refresh2(v);
    view_packet_set_cull(p, &v->tan_x, v->screen_scale);

    // the viewport in frame pixels
    const u32 w = render::g_video.render_w, h = render::g_video.render_h;
    const f32 fw = f32(w), fh = f32(h);
    const s32 x0 = s32(fw * f32(v->vp_x0));
    const s32 x1 = s32(fw * f32(v->vp_x1));
    const s32 y0 = s32(fh * f32(v->vp_y0));
    const s32 y1 = s32(fh * f32(v->vp_y1));
    const u32 ox = u32(0x800 - ((x0 + 1 + (x1 - 1)) >> 1)) << 4;
    const s64 oy = s64(0x800 - ((y1 + y0) >> 1));
    p->xyoffset = u64(ox) | (u64(oy) << 36);
    s32 sx0, sx1, sy0, sy1;
    if (u32(v->_3a4) != 0) {   // the whole frame
        sx0 = 0;
        sx1 = s32(w) - 1;
        sy0 = 0;
        sy1 = s32(h) - 1;
    } else {
        sx0 = clamp_index(x0, s32(w));
        sx1 = clamp_index(x1 - 1, s32(w));
        sy0 = clamp_index(y0, s32(h));
        sy1 = clamp_index(y1 - 1, s32(h));
    }
    p->scissor = u64(u32(sx0)) | (u64(u32(sx1)) << 16) | (u64(u32(sy0)) << 32) | (u64(u32(sy1)) << 48);

    // the GIF packet: one A+D tag (EOP, NREG 1) with SCISSOR_1 (0x40) and XYOFFSET_1 (0x18), under an UNPACK
    g_007f438c[0] = 0x24b;
    g_007f438c[1] = 0xf6;
    g_007f4388 = 0;
    mem::DoubleArena* a = &g_gif_arena2;   // (inlined DoubleArena constructor over the packet's 0x80 bytes)
    a->vt = &mem::g_arena_vt;
    a->flags = 0;
    for (auto& m : a->marks) m = -1;
    a->_648 = 0;
    a->_650 = 0;
    a->vt = &mem::g_double_arena_vt;
    a->half_words = 0x80 >> 2;
    a->half = 1;
    a->free_words = 0;
    a->max_free_words = 0;
    a->lo = p->gif_area;
    a->lo_start = p->gif_area;
    a->hi = p->gif_area + 0x80;
    a->base = p->gif_area;
    render::vif::push_arena(a);
    render::vif::begin_unpack(next_vu_buffer(), 0x6c000000, 0);
    render::vif::open_gif(0x8000u, 0x10000000u, 0xeu, 0u, 0x10);
    render::vif::put_word(u32(u64(p->scissor)));
    render::vif::put_word(u32(u64(p->scissor) >> 32));
    render::vif::put_word(0x40);
    render::vif::put_word(0);
    render::vif::put_word(u32(u64(p->xyoffset)));
    render::vif::put_word(u32(u64(p->xyoffset) >> 32));
    render::vif::put_word(0x18);
    render::vif::put_word(0);
    render::vif::end_gif();
    render::vif::end_unpack();
    render::vif::align16();
    std::memcpy(p->gif, render::vif::arena_start(), addr_of(render::vif::cursor()) - addr_of(render::vif::arena_start()));   // 0x36ade0 memcpy
    render::vif::align16();
    render::vif::pop_arena();
    p->gif_data = p->gif;
    p->gif_head = p->gif_area;
    *reinterpret_cast<be<u16>*>(p->gif_area) = u16(next_vu_buffer());

    // (inlined DoubleArena destructor)
    a->vt = &mem::g_double_arena_vt;
    a->vt = &mem::g_arena_vt;
    if (u32(a->flags) & mem::kArenaOwnsBuffer) mem::free(a->base.get());
}

// @gow2 0029c5f4  (GOW1 view_packet_new 0x1a5afc) a new packet for the view, from the top of the frame arena
u32 view_packet_new2(View* v) {
    view_refresh2(v);
    mem::Arena* a = render::g_video.arena.get();
    auto* p = reinterpret_cast<ViewPacket*>(a->hi.get() - sizeof(ViewPacket));
    a->hi = reinterpret_cast<u8*>(p);
    view_packet_build2(p, v);
    return addr_of(p);
}

}  // namespace gowc::engine
