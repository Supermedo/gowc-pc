// SuperMedo God of War Collection PC - the PS2-style packet writer's cursor, arena stack and DMA / VIF / GIF codes
// (see src/gow1/render/vif_packet.h): the part GOW1 and GOW2 share, split from src/gow1/render/vif_packet.cpp.
#include "gow1/render/vif_packet.h"
#include "gow1/render/video.h"
#include "gowc/game.h"

// (the size again here: the stub generator reads the shared .cpp files, not the header; the count at +0x10
// is past a 16-byte stub and overwrote the cursor next to it in gow2)
extern "C" gowc::u8 g_0069e1b4[0x14];
extern "C" {
extern gowc::u8 g_006d2120[0x14];            // frame-arena list head {next, prev}, then three arenas
extern gowc::be<gowc::u32> g_0052b878;       // set: the frame started (class 11 exists)
}

namespace gowc::render::vif {

namespace {
bep<mem::Arena>* arenas() { return reinterpret_cast<bep<mem::Arena>*>(g_0069e1f4); }
// the arena marks' count: an s32 in GOW1, a byte in GOW2 (lbz / stb)
#if GOWC_GAME == 1
be<s32>& marks_count() { return *reinterpret_cast<be<s32>*>(g_0069e1b4 + 0x10); }
#else
s8& marks_count() { return *reinterpret_cast<s8*>(g_0069e1b4 + 0x10); }
#endif
bep<void>* marks() { return reinterpret_cast<bep<void>*>(g_0069e1b4); }
}  // namespace

// @gow1 00170768 @gow2 00266528  writing continues where the arena's cursor (+8) stands
void use_arena(mem::Arena* a) {
    g_0069e1d0 = reinterpret_cast<be<u32>*>(a->lo_start.get());
    g_0069e1d8 = a->lo.get();
}

void push_arena(mem::Arena* a) {
    u32 top = g_0069e1dc;
    if (top < 0x100) arenas()[top]->lo_start = reinterpret_cast<u8*>(g_0069e1d0.get());
    top -= 1;
    g_0069e1dc = top;
    arenas()[top] = a;
    use_arena(a);
    const s32 n = s32(marks_count()) + 1;
    marks_count() = n;
    marks()[s32(marks_count())] = reinterpret_cast<u8*>(a) + 0x18;   // (GOW2: the byte count, sign-extended)
}

void pop_arena() {
    u32 top = g_0069e1dc;
    arenas()[top]->lo_start = reinterpret_cast<u8*>(g_0069e1d0.get());
    top += 1;
    g_0069e1dc = top;
    if (top < 0x100) use_arena(arenas()[top].get());
    marks_count() = s32(marks_count()) - 1;
}

void align16() {
    be<u32>* p = g_0069e1d0.get();
    while (addr_of(p) & 0xf) *p++ = 0u;
    g_0069e1d0 = p;
}

// @gow1 00170628 @gow2 00266380  the tag word, then a zero word; the next two words follow it in the same qword
void begin_dma(u32 tag) {
    align16();
    be<u32>* p = g_0069e1d0.get();
    g_0069e1d0 = p + 2;
    g_0069e1d4 = p;
    p[1] = 0u;
    p[0] = tag;
}

// @gow1 00170b18 @gow2 00266808  the same with the tag's second word given
void begin_dma2(u32 tag, u32 word1) {
    align16();
    be<u32>* p = g_0069e1d0.get();
    g_0069e1d0 = p + 2;
    g_0069e1d4 = p;
    p[1] = word1;
    p[0] = tag;
}

// @gow1 00170780 @gow2 00266540  a DMA REF of `qwc` qwords at `addr`, carrying the VIF codes that unpack them: ITOP `vu_addr`
// and UNPACK V4-32 of qwc to vu_addr + offset
void dma_ref_unpack(u32 addr, u32 qwc, u32 vu_addr, u32 offset) {
    align16();
    be<u32>* p = g_0069e1d0.get();
    g_0069e1d0 = p + 4;
    p[0] = qwc | 0x30000000u;
    p[1] = addr;
    p[2] = vu_addr | 0x04000000u;
    p[3] = (vu_addr + offset) | (qwc << 16) | 0x6c000000u;
}

// @gow1 00170ab0 @gow2 002663d0  padded to a qword, then the tag's qword count (the qwords after the tag)
u32 end_dma() {
    align16();
    be<u32>* tag = g_0069e1d4.get();
    *tag = u32(*tag) | ((addr_of(g_0069e1d0.get()) - addr_of(tag) - 0x10) >> 4);
    return addr_of(g_0069e1d0.get()) - addr_of(g_0069e1d8.get());
}

// @gow1 00170a08 @gow2 002667a0
void begin_direct() {
    g_0069e1e8 = g_0069e1d0.get();
    *g_0069e1d0.get() = 0x50000000u;
    g_0069e1d0 = g_0069e1d0.get() + 1;
}

// @gow1 001709e0 @gow2 00266854  the DIRECT code's size: the qwords from the code to the cursor (rounded down)
void end_direct() {
    be<u32>* code = g_0069e1e8.get();
    *code = u32(*code) | ((addr_of(g_0069e1d0.get()) - addr_of(code)) >> 4);
}

// @gow1 00170b94 @gow2 002668bc  a DMA END tag and two zero words
u32 end_packet() {
    align16();
    be<u32>* p = g_0069e1d0.get();
    p[1] = 0u;
    p[0] = 0x70000000u;
    p[2] = 0u;
    p[3] = 0u;
    g_0069e1d0 = p + 4;
    return addr_of(g_0069e1d0.get()) - addr_of(g_0069e1d8.get());
}

// @gow1 00170a2c @gow2 002667c4
void begin_unpack(u32 a, u32 code, u32 b) {
    g_0069e1ec = 0x20u >> ((code >> 24) & 3);
    g_0069e1f0 = ((code >> 26) & 3) + 1;
    g_0069e1e8 = g_0069e1d0.get();
    *g_0069e1d0.get() = code | a | b;
    g_0069e1d0 = g_0069e1d0.get() + 1;
}

// @gow1 00170b64
u32 end_gif() {
    const u32 q = (addr_of(g_0069e1d0.get()) - addr_of(g_0069e1e0.get()) - 0x10) / u32(g_0069e1e4);
    *g_0069e1e0.get() = u32(*g_0069e1e0.get()) | q;
    return q;
}

// @gow1 00170a70 @gow2 0026687c
void end_unpack() {
    const u32 bytes = (addr_of(g_0069e1d0.get()) - addr_of(g_0069e1e8.get()) - 4) & 0x1fffffff;
    const u32 n = (bytes << 3) / (u32(g_0069e1f0) * u32(g_0069e1ec));
    *g_0069e1e8.get() = u32(*g_0069e1e8.get()) | ((n << 16) & 0xff0000);
}

// @gow1 00170690 @gow2 00266450  empty in the release build
void packet_marker(s32 a, s32 b) {
    (void)a;
    (void)b;
}


// writing goes straight into a buffer: cursor and start both set to it
// @gow1 0017067c @gow2 0026643c
void use_buffer(u8* p) {
    g_0069e1d8 = p;
    g_0069e1d0 = reinterpret_cast<be<u32>*>(p);
}

// (native helpers, see vif_packet.h)
be<u32>* cursor() { return g_0069e1d0.get(); }
u8* arena_start() { return g_0069e1d8.get(); }
mem::Arena* top_arena() { return arenas()[u32(g_0069e1dc)].get(); }
mem::Arena* frame_arena_third() { return reinterpret_cast<bep<mem::Arena>*>(g_006d2120 + 0x10)->get(); }
void put_word(u32 v) {
    be<u32>* p = g_0069e1d0.get();
    *p = v;
    g_0069e1d0 = p + 1;
}
void open_gif(u32 w0, u32 w1, u32 w2, u32 w3, u32 loop_bytes) {
    be<u32>* t = g_0069e1d0.get();
    g_0069e1e0 = t;
    g_0069e1e4 = loop_bytes;
    t[0] = w0;
    t[1] = w1;
    t[2] = w2;
    t[3] = w3;
    g_0069e1d0 = t + 4;
}

// the open GIF tag gets its EOP bit
// @gow1 0017080c @gow2 002665cc
void gif_set_eop() { *g_0069e1e0.get() = u32(*g_0069e1e0.get()) | 0x8000u; }

namespace {
u32 nonzero_bit31(s32 v) { return v != 0 ? 0x80000000u : 0u; }
}  // namespace

// a GIF tag opened at the cursor (end_gif fills its loop count from loop_bytes): word 0 NLOOP/EOP, word 1
// NREG/FLG/PRIM/PRE with the low bits from nreg, word 2 the first register word, word 3 the last register
// descriptors with bit 31 from hi
// @gow1 00170910 @gow2 002666d0
void begin_gif(u32 r0, u32 r1, u32 regs, u32 nreg, u32 flg, u32 prim, u32 pre, u32 eop, u32 nloop,
               u32 loop_bytes, s32 hi) {
    be<u32>* t = g_0069e1d0.get();
    g_0069e1e0 = t;
    g_0069e1e4 = loop_bytes;
    t[0] = (eop << 15) | (nloop & 0x3fff);
    g_0069e1d0 = t + 1;
    t[1] = (pre << 14) | nreg | (nreg << 28) | (flg << 26) | (prim << 15);
    g_0069e1d0 = t + 2;
    t[2] = regs;
    g_0069e1d0 = t + 3;
    t[3] = nonzero_bit31(hi) | (r1 << 12) | (r0 << 2);
    g_0069e1d0 = t + 4;
}

// the same with 0x2000 in word 1, and with alt set 0x3000 plus bit 4
// @gow1 00170824 @gow2 002665e4
void begin_gif_ex(u32 r0, u32 r1, u32 regs, u32 nreg, u32 flg, u32 prim, u32 pre, u32 eop, u32 nloop,
                  u32 loop_bytes, s32 hi, s32 alt) {
    be<u32>* t = g_0069e1d0.get();
    g_0069e1e4 = loop_bytes;
    g_0069e1e0 = t;
    u32 hi_bits = (nreg << 28) | (flg << 26) | (prim << 15) | (pre << 14);
    u32 base = 0x2000;
    if (alt != 0) {
        hi_bits |= 0x10;
        base = 0x3000;
    }
    t[0] = (eop << 15) | (nloop & 0x3fff);
    g_0069e1d0 = t + 1;
    t[1] = base | nreg | hi_bits;
    g_0069e1d0 = t + 2;
    t[2] = regs;
    g_0069e1d0 = t + 3;
    t[3] = nonzero_bit31(hi) | (r1 << 12) | (r0 << 2);
    g_0069e1d0 = t + 4;
}

// (moved from src/gow1/render/vif_packet.cpp)
// a nested packet into arena `a`: the arena pushed, then a DMA REF tag, a VIF NOP and a DIRECT code
// @gow1 00146a7c @gow2 0023914c  (GOW2: the same code, the marks count a byte)
void nested_begin(mem::Arena* a) {
    push_arena(a);
    begin_dma(0x60000000u);
    *g_0069e1d0.get() = 0u;
    g_0069e1d0 = g_0069e1d0.get() + 1;
    begin_direct();
}

// the nested packet closed (DIRECT, DMA, padded to a qword) and its arena popped
// @gow1 001469c8 @gow2 00239098  (GOW2: the same code, the marks count a byte)
void nested_end() {
    end_direct();
    end_dma();
    align16();
    pop_arena();
}

// (moved from src/gow1/render/vif_packet.cpp; GOW2 inlines push / pop with its byte count)
namespace {
struct SwapListNode {
    bep<SwapListNode> next;
    bep<SwapListNode> prev;
    bep<mem::FrameArenaEntry> entry;
};
SwapListNode* swap_list_head() { return reinterpret_cast<SwapListNode*>(g_006d2120); }
}  // namespace

// @gow1 001ddb98 @gow2 002d690c  each registered arena without flag 2: swap (once, or twice if the frame flag is 2)
// (GOW2: push / pop inlined with the byte marks count; checked against the asm)
void frame_arena_swap() {
    SwapListNode* head = swap_list_head();
    for (SwapListNode* n = head->next.get(); n != head; n = n->next.get()) {
        mem::FrameArenaEntry* e = n->entry.get();
        if (u32(e->arg) & 2) continue;
        mem::Arena* a = e->arena.get();
        push_arena(a);
        const u32 started = u32(g_0052b878);
        if (started != 0) {
            a->vt->swap(a);
            use_arena(a);
        }
        if (started == 2) {
            a->vt->swap(a);
            use_arena(a);
        }
        align16();
        pop_arena();
    }
}

namespace {
// a registered arena has packets this frame to chain (its entry's flags 2 / 4 unset; vif_packet.cpp has a copy)
bool arena_packets_ready(mem::FrameArenaEntry* e) {
    if (u32(e->arg) & 6) return false;
    mem::Arena* a = e->arena.get();
    return a->lo.get() != a->lo_start.get();
}
}  // namespace

// the first registered arena with packets (and no flag 2/4) written to once more: the hook only, so it is
// closed again aligned (moved from src/gow1/render/vif_packet.cpp)
// @gow1 001dd9d4 @gow2 002d6744
void kick_first_ready() {
    SwapListNode* head = swap_list_head();
    for (SwapListNode* n = head->next.get(); n != head; n = n->next.get()) {
        if (!arena_packets_ready(n->entry.get())) continue;
        push_arena(n->entry->arena.get());
        packet_marker(1, 0);
        align16();
        pop_arena();
        return;
    }
}

// @gow1 001dde0c @gow2 002d6b84  each registered callback with its arena as the write target, then DMA NEXT
// tags chaining arenas that wrote packets (flag bits 2 and 4 skip)
void frame_arena_callbacks() {
    SwapListNode* head = swap_list_head();
    for (SwapListNode* n = head->next.get(); n != head; n = n->next.get()) {
        mem::FrameArenaEntry* e = n->entry.get();
        if (!e->callback) continue;
        push_arena(e->arena.get());
        e->callback.get()();
        align16();
        pop_arena();
    }

    SwapListNode* n = head->next.get();
    while (true) {
        while (n != head && !arena_packets_ready(n->entry.get())) n = n->next.get();
        if (n == head) return;
        mem::Arena* first = n->entry->arena.get();
        n = n->next.get();
        while (n != head && !arena_packets_ready(n->entry.get())) n = n->next.get();
        if (n == head) return;
        mem::Arena* second = n->entry->arena.get();
        push_arena(first);
        const u32 dest = addr_of(second->lo.get());
        align16();
        be<u32>* p = g_0069e1d0.get();
        p[0] = 0x20000000;   // DMA NEXT (QWC 0) to the next arena's packets
        p[1] = dest;
        g_0069e1d0 = p + 2;
        align16();
        pop_arena();
    }
}

}  // namespace gowc::render::vif

namespace gowc::boot {
void frame_finish_hook();   // app_init.cpp 0x1c42e8 (empty; GOW1 only)
}

// ---- the frame arenas' GS packets (moved from src/gow1/render/vif_packet.cpp: GOW2 registers
// the same callbacks)
namespace gowc::render {

namespace {
// an A+D pair
void gs_frame_ad(be<u64>* p, u64 data, u64 reg) {
    p[0] = data;
    p[1] = reg;
}
}  // namespace

// @gow1 001dd348 @gow2 002d60bc  a DMA CNT packet: VIF MARK 0x1234, then a GIF A+D write of FINISH
void gs_finish_packet() {
    vif::begin_dma(0x10000000u);
    *g_0069e1d0.get() = 0x07001234u;   // MARK 0x1234
    g_0069e1d0 = g_0069e1d0.get() + 1;
    vif::begin_direct();
    be<u32>* p = g_0069e1d0.get();
    p[0] = 0x8001u;   // NLOOP 1, EOP
    p[3] = 0u;
    p[2] = 0xeu;      // A+D
    p[1] = 0x10000000u;
    p += 4;
    g_0069e1d0 = p;
    p[2] = 0x61u;     // FINISH
    p[3] = 0u;
    p[1] = 0x00010001u;
    p[0] = 0x00010001u;
    g_0069e1d0 = p + 4;
    vif::end_direct();
    vif::end_dma();
}

// The per-frame GS state packet (the callback of the first frame arena): a DMA CNT with a VIF NOP, then a
// DIRECT GIF A+D list of 14 registers: FRAME/ZBUF/XYOFFSET/SCISSOR/TEST of both contexts, TEXA, PRMODECONT,
// COLCLAMP, DTHE.
// @gow1 001dd068 @gow2 002d5ddc
void gs_frame_state_packet() {
    vif::begin_dma(0x10000000u);
    *g_0069e1d0.get() = 0u;   // VIF NOP
    g_0069e1d0 = g_0069e1d0.get() + 1;
    vif::begin_direct();
    be<u32>* tag = g_0069e1d0.get();
    tag[3] = 0u;
    tag[0] = 0x800eu;       // NLOOP 14, EOP
    tag[1] = 0x10000000u;   // NREG 1
    tag[2] = 0xeu;          // A+D
    const u32 w = g_video.render_w, h = g_video.render_h;
    const u64 frame = u64(u32(g_video.offsets[0])) | u64(u32(g_video.fmt_18)) << 24 | u64((w << 10) & 0x3f0000);   // FBW = w / 64
    const u64 zbuf = u64(u32(g_video.offsets[1])) | u64(u32(g_video.color_fmt)) << 24;
    const u64 xyoffset = u64(u32((0x800 - (w >> 1)) << 4)) | (u64(0x800) - u64(h >> 1)) << 36;
    const u64 scissor = ((u64(w) - 1) << 16 & 0xffffffff0000ull) | (u64(h) - 1) << 48;
    be<u64>* p = reinterpret_cast<be<u64>*>(tag + 4);
    g_0069e1d0 = reinterpret_cast<be<u32>*>(p);
    for (u32 ctx = 0; ctx < 2; ++ctx) {
        be<u64>* q = p + ctx * 10;
        gs_frame_ad(q + 0, frame, 0x4c + ctx);      // FRAME_n
        gs_frame_ad(q + 2, zbuf, 0x4e + ctx);       // ZBUF_n
        gs_frame_ad(q + 4, xyoffset, 0x18 + ctx);   // XYOFFSET_n: the 4096-wide primitive space centred
        gs_frame_ad(q + 6, scissor, 0x40 + ctx);    // SCISSOR_n
        gs_frame_ad(q + 8, 0x50000, 0x47 + ctx);    // TEST_n: ZTE, ZTST GEQUAL
    }
    gs_frame_ad(p + 20, 0x8000008080ull, 0x3b);     // TEXA: TA0 0x80, TA1 0x80
    gs_frame_ad(p + 22, 1, 0x1a);                   // PRMODECONT
    gs_frame_ad(p + 24, 1, 0x46);                   // COLCLAMP
    gs_frame_ad(p + 26, 0, 0x45);                   // DTHE off
    g_0069e1d0 = reinterpret_cast<be<u32>*>(p + 28);
    vif::end_direct();
    vif::end_dma();
}

// the callback of the second frame arena: the frame's FINISH, then the DMA END
// @gow1 001dd410 @gow2 002d6184
void gs_frame_end_packet() {
#if GOWC_GAME == 1
    boot::frame_finish_hook();   // (GOW2 0x2d6184 has no such hook)
#endif
    gs_finish_packet();
    vif::end_packet();
}

}  // namespace gowc::render
