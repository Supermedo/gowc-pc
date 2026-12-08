// SuperMedo God of War Collection PC - decompiled GOW1: the PS2-style texture (see gs_texture.h).
#include "gow1/render/gs_texture.h"

#include <bit>
#include <cstring>
#include <cstdio>
#include <cstdlib>

#include "gow1/mem/frame_arena.h"
#include "gow1/mem/heap.h"
#include "gow1/render/gs_layout.h"
#include "gow1/render/gs_swizzle.h"
#include "gow1/render/vif_packet.h"

extern "C" {
// the table kind of each bpp (0x6a0fa0 + bpp; set at level setup, the rest of the table stays 0)
// not decompiled yet (texture server)
extern gowc::be<gowc::u32> g_006d0a18;               // set: an immediate upload went out
}

namespace gowc::boot { void lock_print(const char* name); }   // app_init.cpp 0x1cb254 (a profiler marker, empty)

namespace gowc::render {

namespace {

u8 table_kind(u8 bpp) {
    switch (bpp) {
    case 4: return render::g_gs_vram.kind_of_bpp[4];
    case 8: return render::g_gs_vram.kind_of_bpp[8];
    case 16: return render::g_gs_vram.kind_of_bpp[16];
    case 24: return render::g_gs_vram.kind_of_bpp[24];
    case 32: return render::g_gs_vram.kind_of_bpp[32];
    default: return 0;
    }
}

// floor(log2(v)) + 1, and 1 for v <= 0 (the cntlzw sequence)
u8 bits_of(s32 v) {
    const u32 x = u32(v ^ (v >> 31));
    s32 l = x ? 31 - __builtin_clz(x) : -1;   // cntlzw of 0 is 32
    if (l < 0) l = 0;
    return u8(l + 1);
}

}  // namespace

// gif_tag (0x1df830): moved to src/engine/render/gif_tag.cpp (GOW2 uses it)

// callers pass a name as well (r5); the constructor never reads it
// @gow1 001e0938
// @gow1 001e00cc  unused clone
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

    // the PSM; other depths leave both unset
    switch (t->bpp) {
    case 4: t->upload_psm = 0x14; t->psm = 0x14; break;
    case 8:
        if (!(t->flags & kGsTexAlpha)) {
            t->upload_psm = 0;      // sent as PSMCT32
            t->psm = 0x13;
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
    if (mem::heap_watch_on()) {   // port debug aid (GOWC_HEAPWATCH)
        mem::heap_watch_tag(d, size, addr_of(t));
        mem::heap_watch_unmark((u64(1) << 32) | addr_of(t));
        mem::heap_watch_mark((u64(3) << 32) | addr_of(t), addr_of(d));
        // GOWC_TEXDR=n: a hardware write watch on the n-th id-0xc texture's data pointer
        static const int texdr = [] { const char* e = std::getenv("GOWC_TEXDR"); return e ? std::atoi(e) : 0; }();
        static int nth = 0;
        if (texdr && u32(t->id) == 0x4000000cu) {
            ++nth;
            std::fprintf(stderr, "heapwatch: id-c texture #%d at %08x data %08x\n", nth, addr_of(t), addr_of(d));
            if (nth == texdr) mem::heap_watch_hw(addr_of(&t->data));
        }
    }
    const u8* src = reinterpret_cast<const u8*>(def) + 0x18;
    const u32 step = u32(frame_bytes) & ~3u;
    for (s32 f = 0; f < s32(u16(t->frames)); ++f) {
        gif_tag(reinterpret_cast<be<u32>*>(d), 0, 0, 0, 2, 0, 0, 1, u32(frame_bytes >> 4));
        std::memcpy(d + 0x10, src, u32(frame_bytes));   // 0x31c028, the libc copy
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
    if (bpp == 8 && !(t->flags & kGsTexAlpha)) {   // PSMT8 sent as 32-bit: half the size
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
    const auto* grid = reinterpret_cast<const be<u32>*>(render::g_gs_vram.table_index);
    t->block_table = u16(u32(grid[(t->log2_w * 10 + t->log2_h) * 4 + table_kind(bpp)]));
}

// the VRAM slot goes back unless the texture shares it (alpha textures, unless forced; heap-top ones
// unless all)
// @gow1 001df9a4
void gs_texture_release(GsTexture* t, s32 force, s32 all) {
    t->_40 = 0;
    t->_42 = 0;
    u8* slot = t->vram.get();
    if (!slot || u32(*reinterpret_cast<be<u32>*>(slot + 4)) != addr_of(t)) return;
    if (!all && (t->flags & kGsTexHeapTop)) return;
    if (force || !(t->flags & kGsTexAlpha)) {
        vram_slot_free(slot);
        t->vram = nullptr;
    }
    t->flags = t->flags & ~kGsTexInVram;
}

namespace {
// port diagnostic (not PS3 code): before a texture's data block goes back, its header and its free
// neighbours are checked; a bad one is printed (texture, data, header words) so a heap corruption shows
// which block it hit before mem::free trips over it
void check_data_block(const GsTexture* t) {
    const auto* up = reinterpret_cast<const be<u32>*>(t->data.get());
    if (mem::is_bp_heap(mem::heap_of(addr_of(up)))) return;   // not a block of ours
    const u32 hdr = up[-1];
    const u32 size = hdr & mem::kSizeMask;
#if !GOWC_MEM_GOW2
    const u32 pad = (hdr >> 25) & 0x1f;
#else
    const u32 pad = (hdr >> mem::kPadShift) & 0x1f;
#endif
    const auto* blk = up - 1 - pad;
    bool bad = !(hdr & mem::kUsed) || size < 4 || size > 0x1000000 || u32(blk[0]) != hdr ||
               u32(blk[size - 1]) != hdr;
    const char* why = bad ? "header" : "";
    if (!bad) {
        const u32 pf = blk[-1];
        if ((pf & 0xc0000000) == 0) {   // a free block below: its links must be set
            const auto* pb = reinterpret_cast<const mem::FreeBlock*>(blk - (pf & mem::kSizeMask));
            if (!pb->next || !pb->prev || u32(pb->size) != pf) bad = true, why = "free block below";
        }
        const u32 nh = blk[size];
        if (!bad && (nh & 0xc0000000) == 0) {
            const auto* nb = reinterpret_cast<const mem::FreeBlock*>(blk + size);
            if (!nb->next || !nb->prev) bad = true, why = "free block above";
        }
    }
    if (bad)
        std::fprintf(stderr, "[gs_texture] bad data block (%s): tex %08x id %08x flags %02x data %08x hdr %08x\n",
                     why, addr_of(t), u32(t->id), unsigned(t->flags), addr_of(up), hdr);
    if (bad && mem::heap_watch_on()) {   // GOWC_HEAPWATCH history
        mem::heap_watch_stack("this dtor");
        if (!mem::heap_watch_marked((u64(1) << 32) | addr_of(t), "earlier dtor of this texture"))
            std::fprintf(stderr, "heapwatch:   no earlier dtor of this texture\n");
        if (!mem::heap_watch_marked((u64(2) << 32) | addr_of(up), "data tagged"))
            std::fprintf(stderr, "heapwatch:   this data was never tagged\n");
        if (!mem::heap_watch_marked((u64(3) << 32) | addr_of(t), "construct of this texture"))
            std::fprintf(stderr, "heapwatch:   no construct of this texture seen\n");
    }
}
}  // namespace

// @gow1 001dfcc4 @gow1 001dfd40  (GOW2 0x2d8924 / 0x2d89a0: src/gow2/render/gs_texture2.cpp; its release 0x2d8728 differs)
void gs_texture_dtor(GsTexture* t) {
    if (t->data && (t->flags & kGsTexOwnsData)) check_data_block(t);
    if (mem::heap_watch_on()) {   // port debug aid
        if (t->data) mem::heap_watch_untag(t->data.get());
        mem::heap_watch_mark((u64(1) << 32) | addr_of(t), addr_of(t->data.get()));
    }
    if (t->data && (t->flags & kGsTexOwnsData)) mem::free(t->data.get());
    gs_texture_release(t, 1, 1);
}

// ---- the VRAM slot pool's bitmaps (256 slots, one bit each, LSB first in each word): +0x00, +0x20,
// +0x40 and +0x60. A slot is {u16 _00, u16 index, u32 owner, VramPool* pool}.
namespace {
bool owns_slot(const GsTexture* t) {
    return t->vram && u32(*reinterpret_cast<const be<u32>*>(t->vram.get() + 4)) == addr_of(t);
}
}  // namespace

// vram_pool_clear_60_40 0x1e0e20, vram_pool_clear_20_40 0x1e0e70, vram_pool_copy_60_to_20 0x1e0ec0, vram_pool_set_40_60 0x1e0ee8,
// vram_pool_set_60 0x1e0f38, gs_texture_lock_42 0x1df95c, gs_texture_lock_40 0x1dfc58, gs_texture_unlock 0x1dfba4: moved to
// src/engine/render/vram_slot.cpp (GOW2 0x2d9c84.. / 0x2d86e0.. are the same)

// @gow1 001df86c  an 8-bit texture (PSM 0x13 / 0x1b) made PSMT8H: pixels rearranged once (upload psm 0),
// uploaded at its own size, alpha + heap-top flags
void gs_texture_make_psmt8h(GsTexture* t) {
    const u16 psm = t->psm;
    if (psm != 0x13 && psm != 0x1b) return;
    if (t->upload_psm == 0) {
        u8* px = t->data.get() + 0x10;
        gs_reswizzle_32_to_8(t->w, t->frame_h, px, px);
    }
    t->upload_w = u16(t->w);
    t->flags = t->flags | 9;
    t->upload_h = u16(t->h);
    t->upload_frame_h = u16(t->frame_h);
    t->upload_tbw = t->tbw;
    t->upload_psm = 0x1b;
    t->psm = 0x1b;
}

// @gow1 001e0838  back from PSMT8H: flags 1|8 dropped; a 0x1b upload becomes PSMT8 (0x13) with its pixels
// moved to a fresh block of the same heap (w * frame_h * bpp/8 + 0x10 bytes)
void gs_texture_unmake_psmt8h(GsTexture* t) {
    t->flags = t->flags & 0xf6;
    if (t->upload_psm != 0x1b) return;
    t->upload_psm = 0x13;
    t->psm = 0x13;
    mem::heap_push(mem::heap_of(addr_of(t->data.get())));
    const u32 bytes = u32(t->w) * u32(t->frame_h) * u32(t->bpp >> 3) + 0x10;
    void* d = mem::heap_alloc(mem::heap_current(), bytes, 0x10);
    std::memcpy(d, t->data.get(), bytes);
    if (mem::heap_watch_on()) {   // port debug aid: the watch follows the move
        mem::heap_watch_untag(t->data.get());
        mem::heap_watch_tag(d, bytes, addr_of(t));
    }
    mem::free(t->data.get());
    t->data = static_cast<u8*>(d);
    mem::heap_pop();
}

namespace {
struct VramSlot {
    be<s16> base;            // 0x00 its GS block
    be<u16> index;           // 0x02 its bit in the pool's maps
    bep<GsTexture> owner;    // 0x04
    bep<u8> pool;            // 0x08
};
static_assert(sizeof(VramSlot) == 0xc);

be<u32>* pool_map(u8* pool, u32 map) { return reinterpret_cast<be<u32>*>(pool + map); }
be<u32>& pool_u32(u8* pool, u32 off) { return *reinterpret_cast<be<u32>*>(pool + off); }
VramSlot* pool_slots(u8* pool) { return ptr<VramSlot>(u32(pool_u32(pool, 0x88))); }

void map_clear(u8* pool, u32 map) {
    for (u32 i = 0; i < 8; ++i) pool_map(pool, map)[i] = 0u;
}
void map_copy(u8* pool, u32 to, u32 from) {
    for (u32 i = 0; i < 8; ++i) pool_map(pool, to)[i] = u32(pool_map(pool, from)[i]);
}
void map_set(u8* pool, u32 map, u32 index) {
    be<u32>& w = pool_map(pool, map)[(index >> 5) & 0x7ffffff];
    w = u32(w) | (1u << (index & 0x1f));
}
}  // namespace

// @gow1 001e0fdc  a pool of 'count' VRAM slots (room for 'capacity'), each a w x h psm buffer placed in GS
// memory now; all of them free in every map
void vram_pool_construct(u8* pool, u32 count, s16 w, s16 h, u16 psm, u32 capacity) {
    pool_u32(pool, 0x88) = addr_of(mem::alloc((capacity * 0xc) & ~3u));
    pool_u32(pool, 0x80) = count;
    pool_u32(pool, 0x84) = capacity;
    map_clear(pool, 0x00);
    map_clear(pool, 0x60);
    map_clear(pool, 0x20);
    *reinterpret_cast<be<s16>*>(pool + 0x8c) = w;
    *reinterpret_cast<be<s16>*>(pool + 0x8e) = h;
    *reinterpret_cast<be<u16>*>(pool + 0x90) = psm;
    for (u32 i = 0; i != count; ++i) {
        map_set(pool, 0x00, i);
        VramSlot* s = &pool_slots(pool)[i];
        s->index = u16(i);
        s->base = s16(vram_place(*reinterpret_cast<be<s16>*>(pool + 0x8c), *reinterpret_cast<be<s16>*>(pool + 0x8e),
                                 *reinterpret_cast<be<u16>*>(pool + 0x90), nullptr));
        s->pool = pool;
        s->owner = nullptr;
    }
    map_copy(pool, 0x20, 0x00);
    map_copy(pool, 0x60, 0x00);
    map_copy(pool, 0x40, 0x00);
}

// vram_pool_reset 0x1e1398 and vram_pool_take 0x1e1508: moved to src/engine/render/vram_slot.cpp (GOW2
// 0x2da1f0 / 0x2da360 are the same)

// @gow1 001e1248  @gow1 001e12f0  the pool's slots (12 bytes each at +0x88, count at +0x80) handed back with
// the pool's three parameters (+0x8c / +0x8e / +0x90), then the slot array freed
void vram_pool_destruct(u8* pool) {
    auto h16 = [pool](u32 off) { return *reinterpret_cast<be<u16>*>(pool + off); };
    for (u32 i = 0; i < u32(*reinterpret_cast<be<u32>*>(pool + 0x80)); ++i) {
        const auto* slot = ptr<u8>(u32(*reinterpret_cast<be<u32>*>(pool + 0x88)) + i * 0xc);
        vram_release(s16(u16(*reinterpret_cast<const be<u16>*>(slot))), s16(u16(h16(0x8c))), s16(u16(h16(0x8e))),
                    u16(h16(0x90)));
    }
    if (u32 a = *reinterpret_cast<be<u32>*>(pool + 0x88)) mem::free_checked(ptr<void>(a));
}

// @gow1 001dfa60  a DMA CNT packet with a GIF A+D list: BITBLTBUF (dbp / dbw / dpsm), TRXPOS 0, TRXREG
// w x h, TRXDIR host to local, TEXFLUSH
void gs_begin_image_transfer(u32 dbp, u32 dbw, u32 dpsm, u32 w, u32 h) {
    vif::begin_dma(0x10000000u);
    *g_0069e1d0.get() = 0u;
    g_0069e1d0 = g_0069e1d0.get() + 1;
    vif::begin_direct();
    be<u32>* p = g_0069e1d0.get();
    p[0] = 5u;              // NLOOP 5
    p[1] = 0x10000000u;     // NREG 1
    p[2] = 0xeu;            // A+D
    p[3] = 0u;
    auto* ad = reinterpret_cast<be<u64>*>(p + 4);
    ad[0] = (u64(dbp) << 32) | (u64(dbw) << 48) | (u64(dpsm) << 56);
    ad[1] = 0x50u;          // BITBLTBUF
    ad[2] = 0u;
    ad[3] = 0x51u;          // TRXPOS
    ad[4] = (u64(h) << 32) | u64(w);
    ad[5] = 0x52u;          // TRXREG
    ad[6] = 0u;
    ad[7] = 0x53u;          // TRXDIR
    ad[8] = 0xffffffffull;
    ad[9] = 0x3fu;          // TEXFLUSH
    g_0069e1d0 = p + 0x18;
    vif::end_direct();
    vif::end_dma();
}

// @gow1 001dfdbc  the current frame sent to the texture's VRAM slot: the transfer setup, a DMA REF to the
// frame's GIF IMAGE tag + pixels, then (for frames under 0x80 bytes) TEXFLUSH writes padding the transfer
void gs_texture_send_frame(GsTexture* t) {
    gs_begin_image_transfer(u32(s32(s16(u16(*reinterpret_cast<const be<u16>*>(t->vram.get()))))), t->upload_tbw,
                            t->upload_psm, t->upload_w, t->upload_frame_h);
    u8* data = t->data.get();
    const u32 frame = t->frame;
    const u32 qwc = (u32(*reinterpret_cast<const be<u32>*>(data)) & 0x7fff) + 1;   // the tag's NLOOP + the tag
    vif::align16();
    be<u32>* p = g_0069e1d0.get();
    p[0] = qwc | 0x30000000u;   // REF
    p[1] = addr_of(data) + frame * 0x10 + frame * u32(t->row_bytes) * u32(t->frame_h);
    p[2] = 0u;
    p[3] = qwc | 0x50000000u;   // DIRECT
    g_0069e1d0 = p + 4;
    const s32 bytes = s32(u32(t->row_bytes) * u32(t->frame_h) + 0x10);
    if (bytes > 0x7f) return;
    s32 pad = ((0x80 - bytes) >> 4) - 1;
    u32 nloop;
    if (pad > 0) {
        nloop = u32(pad) | 0x8000;
    } else {
        pad = 1;
        nloop = 0x8001;
    }
    vif::begin_dma(0x10000000u);
    *g_0069e1d0.get() = 0u;
    g_0069e1d0 = g_0069e1d0.get() + 1;
    vif::begin_direct();
    p = g_0069e1d0.get();
    p[3] = 0u;
    p[0] = nloop;
    p[1] = 0x10000000u;
    p[2] = 0xeu;
    g_0069e1d0 = p + 4;
    for (s32 i = 0; i < pad; ++i) {
        auto* ad = reinterpret_cast<be<u64>*>(g_0069e1d0.get());
        ad[0] = 0xffffffffull;
        ad[1] = 0x3fu;   // TEXFLUSH
        g_0069e1d0 = g_0069e1d0.get() + 4;
    }
    vif::end_direct();
    vif::end_dma();
}

// @gow1 001dffd4 @gow2-twin 002d8d88  the texture made resident: a slot and its current frame sent the first time, later
// only when the frame changed; 1 when something was sent
s32 gs_texture_upload(GsTexture* t) {
    if (!(t->flags & kGsTexInVram)) {
        t->uploads = u32(t->uploads) + 1;
        if (!owns_slot(t)) t->vram = vram_slot_take(t);
        t->sent_frame = u16(t->frame);
        gs_texture_send_frame(t);
        t->flags = t->flags | kGsTexInVram;
        return 1;
    }
    vram_slot_touch(t);
    if (u16(t->frame) == u16(t->sent_frame)) return 0;
    t->sent_frame = u16(t->frame);
    t->uploads = u32(t->uploads) + 1;
    gs_texture_send_frame(t);
    return 1;
}

// @gow1 001e05b4  the texture sent at once through its own 1 KB packet arena (then destroyed); the pixels
// are freed afterwards, the texture stays resident
void gs_texture_upload_immediate(GsTexture* t) {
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
    gs_texture_send_frame(t);
    gs_finish_packet();
    vif::end_packet();
    boot::lock_print("Pre-Immediate Upload error");
    g_006d0a18 = 1u;
    vif::packet_marker(1, 0);
    boot::lock_print("Immediate Upload error");
    vif::align16();
    vif::pop_arena();
    a->vt->destroy(a);
    t->flags = t->flags | kGsTexInVram;
    if (mem::heap_watch_on()) mem::heap_watch_untag(t->data.get());   // port debug aid
    mem::free(t->data.get());
    t->data = nullptr;
}

}  // namespace gowc::render
