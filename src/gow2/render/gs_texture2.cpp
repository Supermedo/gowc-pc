// SuperMedo God of War Collection PC - decompiled GOW2: the PS2-style texture's constructor (GOW1
// src/gow1/render/gs_texture.cpp gs_texture_construct 0x1e0938). The same code as GOW1's but for 8 x 8 PSMT8
// textures without alpha, which GOW2 sends as they are (PSMT8, full size) instead of as half-size PSMCT32; the
// layout tables are GOW2's (g_gs_vram, gs_layout.h). gs_texture.cpp is not built for gow2.
#include <cstdio>
#include <cstring>

#include "gow1/mem/heap.h"
#include "gow1/render/gs_layout.h"
#include "gow1/render/gs_texture.h"
#include "gow1/mem/frame_arena.h"
#include "gow1/render/vif_packet.h"

extern "C" {
extern gowc::be<gowc::u32> g_00823d3c;   // set: the next image transfer starts with a VIF FLUSH (cleared by it)
extern gowc::be<gowc::u32> g_008226c4;   // set: an immediate upload went out (GOW1 0x6d0a18; class_manager.cpp)
}

namespace gowc::boot { void lock_print(const char* name); }   // 0x2b70d0 (a profiler marker, empty)

namespace gowc::render {

namespace {

// floor(log2(v)) + 1, and 1 for v <= 0 (the cntlzw sequence)
u8 bits_of(s32 v) {
    const u32 x = u32(v ^ (v >> 31));
    s32 l = x ? 31 - __builtin_clz(x) : -1;
    if (l < 0) l = 0;
    return u8(l + 1);
}

}  // namespace

// callers pass a name as well (r5); the constructor never reads it
// @gow2 002d9748 @gow2 002d9108 (true twin: the same code with its own switch table, checked against the asm)
void gs_texture_construct(GsTexture* t, const GsTextureDef* def) {
    t->id = (u32(def->id) & 0x0fffffff) | 0x40000000;
    t->state = 0x20;
    t->next = 0u;
    t->prev = 0u;
    t->w = u16(u32(def->w));
    t->h = u16(u32(def->h));
    const u32 nf = def->frames;
    t->frame_h = u16(nf ? u32(def->h) / nf : 0);   // divwu by 0 is undefined on the PPU
    t->frames = u16(nf);
    t->_54 = 0u;
    t->_34 = 0u;
    t->data = nullptr;
    t->_48 = 0u;
    t->_4c = 0u;
    t->flags = kGsTexOwnsData;
    t->_31 = 0xff;
    t->bpp = u8(u32(def->bpp));
    t->_42 = 0;
    t->_40 = 0;
    t->uploads = 0u;
    t->sent_frame = 0;
    t->frame = 0;
    t->vram = nullptr;
    t->_3c = 0u;

    const u32 w = t->w;
    const u32 pixels = w * u32(u16(t->frame_h));
    s32 frame_bytes;
    if (t->bpp == 4) {
        frame_bytes = s32(pixels) >> 1;
        t->row_bytes = u16(w >> 1);
    } else {
        const u32 bytes = t->bpp >> 3;
        frame_bytes = s32(pixels * bytes);
        t->row_bytes = u16(w * bytes);
    }
    t->log2_w = bits_of(s32(u16(t->w)) - 1);
    t->log2_h = bits_of(s32(u16(t->frame_h)) - 1);
    t->tbw = u8((s32(u16(t->w)) + 0x3f) >> 6);
    if (u32(def->flags) & 2) t->flags = t->flags | kGsTexAlpha;
    const bool tiny = u16(t->w) == 8 && u16(t->frame_h) == 8;   // GOW2: 8 x 8 PSMT8 goes as it is

    switch (t->bpp) {
    case 4: t->upload_psm = 0x14; t->psm = 0x14; break;
    case 8:
        if (!(t->flags & kGsTexAlpha)) {
            t->psm = 0x13;
            t->upload_psm = tiny ? 0x13 : 0;   // else sent as PSMCT32
        } else {
            t->flags = t->flags | kGsTexHeapTop;
            t->upload_psm = 0x1b;   // PSMT8H
            t->psm = 0x1b;
        }
        break;
    case 16: t->upload_psm = 2; t->psm = 2; break;
    case 24: t->upload_psm = 1; t->psm = 1; break;
    case 32: t->upload_psm = 0; t->psm = 0; break;
    default: break;
    }

    // the frames: a GIF IMAGE tag (frame_bytes / 16 quadwords) and the pixels
    const u32 size = u32(frame_bytes + 0x10) * u32(u16(t->frames));
    u8* d = static_cast<u8*>(t->flags & kGsTexHeapTop ? mem::heap_alloc_top(mem::heap_current(), size, 0x10)
                                                       : mem::heap_alloc(mem::heap_current(), size, 0x10));
    t->data = d;
    const u8* src = reinterpret_cast<const u8*>(def) + 0x18;
    const u32 step = u32(frame_bytes) & ~3u;
    for (s32 f = 0; f < s32(u16(t->frames)); ++f) {
        gif_tag(reinterpret_cast<be<u32>*>(d), 0, 0, 0, 2, 0, 0, 1, u32(frame_bytes >> 4));
        std::memcpy(d + 0x10, src, u32(frame_bytes));   // 0x36ade0, the libc copy
        src += step;
        d += step + 0x10;
    }

    // the buffer width of 8/4-bit textures: 2 pages for narrow tall ones, one more when not a power of two
    u16 uw = t->w, uh = t->h;
    u8 tbw = t->tbw;
    const u8 bpp = t->bpp;
    if (bpp <= 8 && u16(t->psm) != 0x1b) {
        if (uw <= 0x40 && uh > 0x40) t->tbw = 2;
        if (uw & (uw - 1)) t->tbw = u8(t->tbw + 1);
        tbw = t->tbw;
    }
    if (bpp == 8 && !(t->flags & kGsTexAlpha) && !tiny) {   // PSMT8 sent as 32-bit: half the size
        t->upload_w = u16((uw >> 1) & 0x7fff);
        t->upload_h = u16((uh >> 1) & 0x7fff);
        t->upload_frame_h = u16(u16(t->frame_h) >> 1);
        t->upload_tbw = u8((tbw >> 1) & 0x7f);
    } else {
        t->upload_w = uw;
        t->upload_h = uh;
        t->upload_frame_h = t->frame_h;
        t->upload_tbw = tbw;
    }
    u8 kind = 0;
    if (bpp < sizeof g_gs_vram.kind_of_bpp) kind = g_gs_vram.kind_of_bpp[bpp];   // (PS3: indexed by bpp, any)
    const auto* grid = reinterpret_cast<const be<u32>*>(g_gs_vram.table_index);
    t->block_table = u16(u32(grid[(t->log2_w * 10 + t->log2_h) * 4 + kind]));
}

// @gow2 002d8728  GOW1 gs_texture_release 0x1df9a4: its VRAM slot given up; GOW2 also forgets a slot it no longer
// owns (or has none) while it is still marked in VRAM
void gs_texture_release2(GsTexture* t, s32 force, s32 all) {
    t->_40 = 0;
    t->_42 = 0;
    u8* slot = t->vram.get();
    if (!slot || u32(*reinterpret_cast<be<u32>*>(slot + 4)) != addr_of(t)) {
        if (t->flags & kGsTexInVram) {
            t->vram = nullptr;
            t->flags = u8(t->flags & ~kGsTexInVram);
        }
        return;
    }
    if (!all && (t->flags & kGsTexHeapTop)) return;
    if (force || !(t->flags & kGsTexAlpha)) {
        vram_slot_free(slot);
        t->vram = nullptr;
    }
    t->flags = u8(t->flags & ~kGsTexInVram);
}

// @gow2 002d9644  back from PSMT8H: flags 1|8 dropped; a 0x1b upload becomes PSMT8 (0x13) with its pixels moved to
// a fresh block of the same heap (GOW1 gs_texture_unmake_psmt8h 0x1e0838; GOW2's heap_of takes a second, zero argument)
void gs_texture_unmake_psmt8h2(GsTexture* t) {
    t->flags = u8(t->flags & 0xf6);
    if (t->upload_psm != 0x1b) return;
    t->upload_psm = 0x13;
    t->psm = 0x13;
    mem::heap_push(mem::heap_of(addr_of(t->data.get())));
    const u32 bytes = u32(t->w) * u32(t->frame_h) * u32(t->bpp >> 3) + 0x10;
    void* d = mem::heap_alloc(mem::heap_current(), bytes, 0x10);
    std::memcpy(d, t->data.get(), bytes);   // 0x36ade0, the libc copy
    mem::free(t->data.get());
    t->data = static_cast<u8*>(d);
    mem::heap_pop();
}

// @gow2 002d8924 @gow2 002d89a0  GOW1 gs_texture_dtor 0x1dfcc4 (gs_texture.cpp is not built for gow2)
void gs_texture_dtor(GsTexture* t) {
    if (t->data && (t->flags & kGsTexOwnsData)) mem::free(t->data.get());
    gs_texture_release2(t, 1, 1);
}

namespace {
void put64(u64 v) {
    vif::put_word(u32(v >> 32));
    vif::put_word(u32(v));
}
}  // namespace

// @gow2 002d8a1c  GOW1 gs_begin_image_transfer 0x1dfa60: a DMA CNT packet (its first VIF word a FLUSH when 0x823d3c asks
// for one, which clears it) with a GIF A+D list: BITBLTBUF (dbp / dbw / dpsm), TRXPOS 0, TRXREG w x h, TRXDIR host
// to local. GOW2 leaves out GOW1's TEXFLUSH (NLOOP 4).
void gs_begin_image_transfer2(u32 dbp, u32 dbw, u32 dpsm, u32 w, u32 h) {
    vif::begin_dma(0x10000000u);
    const u32 flush = g_00823d3c;
    g_00823d3c = 0;
    vif::put_word(flush != 0 ? 0x11000000u : 0u);   // FLUSH, or a NOP
    vif::begin_direct();
    vif::put_word(4u);             // NLOOP 4
    vif::put_word(0x10000000u);    // NREG 1
    vif::put_word(0xeu);           // A+D
    vif::put_word(0u);
    put64((u64(dbp) << 32) | (u64(dbw) << 48) | (u64(dpsm) << 56));
    put64(0x50u);   // BITBLTBUF
    put64(0u);
    put64(0x51u);   // TRXPOS
    put64((u64(h) << 32) | u64(w));
    put64(0x52u);   // TRXREG
    put64(0u);
    put64(0x53u);   // TRXDIR
    vif::end_direct();
    vif::end_dma();
}

// @gow2 002d8b7c  GOW1 gs_texture_send_frame 0x1dfdbc: the current frame sent to the texture's VRAM slot (the transfer
// setup, a DMA REF to the frame's GIF IMAGE tag + pixels), then TEXFLUSH writes padding the transfer to 0x80 bytes
// (at least one; GOW2 adds them for every frame, GOW1 only for frames under 0x80 bytes)
void gs_texture_send_frame2(GsTexture* t) {
    gs_begin_image_transfer2(u32(s32(s16(u16(*reinterpret_cast<const be<u16>*>(t->vram.get()))))), t->upload_tbw,
                             t->upload_psm, t->upload_w, t->upload_frame_h);
    u8* data = t->data.get();
    const u32 frame = t->frame;
    const u32 qwc = (u32(*reinterpret_cast<const be<u32>*>(data)) & 0x7fff) + 1;   // the tag's NLOOP + the tag
    vif::align16();
    vif::put_word(qwc | 0x30000000u);   // REF
    vif::put_word(addr_of(data) + frame * 0x10 + frame * u32(t->row_bytes) * u32(t->frame_h));
    vif::put_word(0u);
    vif::put_word(qwc | 0x50000000u);   // DIRECT
    s32 pad = ((0x70 - s32(u32(t->row_bytes) * u32(t->frame_h))) >> 4) - 1;
    u32 nloop;
    if (pad > 0) {
        nloop = u32(pad) | 0x8000;
    } else {
        pad = 1;
        nloop = 0x8001;
    }
    vif::begin_dma(0x10000000u);
    vif::put_word(0u);
    vif::begin_direct();
    vif::put_word(nloop);
    vif::put_word(0x10000000u);
    vif::put_word(0xeu);
    vif::put_word(0u);
    for (s32 i = 0; i < pad; ++i) {
        put64(0xffffffffull);
        put64(0x3fu);   // TEXFLUSH
    }
    vif::end_direct();
    vif::end_dma();
}

// @gow2 002d8e80  GOW1 gs_texture_upload_immediate 0x1e05b4 (the same code; the frame goes by gs_texture_send_frame2):
// the texture sent at once through its own 1 KB packet arena (then destroyed); the pixels are freed afterwards, the
// texture stays resident
void gs_texture_upload_immediate2(GsTexture* t) {
    auto* a = static_cast<mem::Arena*>(mem::alloc(sizeof(mem::Arena)));
    a->vt = &mem::g_arena_vt;
    a->flags = 0;
    for (auto& m : a->marks) m = -1;
    a->_648 = 0;
    a->_650 = 0;
    u8* buf = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), 0x400, 0x40));
    a->hi = buf + 0x400;
    a->flags = u32(a->flags) | mem::kArenaOwnsBuffer;
    a->base = buf;
    a->lo_start = buf;
    a->lo = buf;
    vif::push_arena(a);
    gs_texture_send_frame2(t);
    gs_finish_packet();
    vif::end_packet();
    boot::lock_print("Pre-Immediate Upload error");
    g_008226c4 = 1u;
    vif::packet_marker(1, 0);
    boot::lock_print("Immediate Upload error");
    vif::align16();
    vif::pop_arena();
    a->vt->destroy(a);
    t->flags = t->flags | kGsTexInVram;
    mem::free(t->data.get());
    t->data = nullptr;
}

}  // namespace gowc::render
