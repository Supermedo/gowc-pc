// SuperMedo God of War Collection PC - decompiled GOW1: the VU1 batch packet builder (see vu_batch.h).
#include "gow1/render/vu_batch.h"
#include "gowc/game.h"
#include "gow1/render/video.h"

#include "gow1/engine/object.h"
#include "gow1/mem/frame_arena.h"
#include "gow1/mem/heap.h"
#include "gow1/render/vif_packet.h"

namespace gowc::engine {
struct C13Part;
void c13_part_base(C13Part* o, const ObjDef* def, void* class8);   // 0x1872fc (c13_record.cpp)
}
namespace gowc::render {
u32 gs_packet_handle_create();   // 0x21fba4 (mesh.h)
void render_handle_free(u32 handle);   // 0x21fb74 (render_node.cpp)
}

extern "C" {
}

namespace gowc::render {

namespace {
s32 words_from(const be<u32>* start, const be<u32>* p) { return s32(addr_of(p) - addr_of(start)) >> 2; }

// kind 3's STMOD: offset mode (1) when any part of the batch's model has flag bit 0 at +0x54
u32 kind3_stmod(const VuBatch* b) {
    const u32 model = *ptr<const be<u32>>(u32(*ptr<const be<u32>>(u32(b->source) + 8)));
#if GOWC_GAME == 1
    const s32 parts = s16(*ptr<const be<u16>>(model + 0x40));
#else
    const s32 parts = s8(*ptr<const u8>(model + 0x40));   // GOW2: a byte count (lbz + extsb)
#endif
    if (parts <= 0) return 0x05000000u;
    u32 offset_mode = 0;
    for (s32 k = 0; k < parts; ++k) {
        const u32 part = *ptr<const be<u32>>(model + GOWC_PICK(0x64, 0x54) + u32(k) * 4);
        if (u32(*ptr<const be<u32>>(part + GOWC_PICK(0x54, 0x3c))) & 1) offset_mode = 1;
    }
    return 0x05000000u | offset_mode;
}
}  // namespace

// (the PS3 has two identical copies)
// @gow1 001716d4  @gow1 00171978 @gow2 002673fc @gow2 002676a0
void vu_batch_construct(VuBatch* b, const VuBatchInfo* def) {
    engine::c13_part_base(reinterpret_cast<engine::C13Part*>(b), reinterpret_cast<const engine::ObjDef*>(def),
                          reinterpret_cast<u8*>(const_cast<VuBatchInfo*>(def)) + 0x14);
    b->_148 = 0u;
    mem::heap_push(mem::g_heaps.bp.get());   // 0x69952c
    b->handle = gs_packet_handle_create();
    mem::heap_pop();
    for (auto& f : b->_dc) f = 0.0f;
    b->single = 1;
    b->_141 = 0xff;
    b->slot = 0;
    const u32 records = u32(def->records);
    b->record = static_cast<VuRecord*>(mem::heap_alloc(mem::heap_current(), (records * 0x1c) & ~3u, 8));
    b->cycle = 1u;
    for (auto& a : b->unpack_addr) a = 1u;
    b->chain_bytes = records * 0x80 + u32(def->_2c) * u32(def->block_qwords) * records + 0x44;
    if (u32(def->flags) & 2) {
        b->cycle = 2u;
        b->unpack_addr[0] = 2u;
    }
    if (u32(def->flags) & 4) {
        b->unpack_addr[0] = u32(b->unpack_addr[0]) + 1;
        b->unpack_addr[1] = u32(b->unpack_addr[1]) + 1;
        b->cycle = u32(b->cycle) + 1;
    }
    if (u32(def->flags) & 8) {
        b->unpack_addr[0] = u32(b->unpack_addr[0]) + 1;
        b->unpack_addr[1] = u32(b->unpack_addr[1]) + 1;
        b->unpack_addr[2] = u32(b->unpack_addr[2]) + 1;
        b->cycle = u32(b->cycle) + 1;
    }
    vu_batch_init_codes(b);
    if (u32(def->flags) & 0x20) {   // the chains come later, in the frame arena
        b->chain[1] = nullptr;
        b->chain[0] = nullptr;
        return;
    }
    b->chain[0] = vu_batch_alloc_chain(b);
    vu_batch_build_all(b, 0);
    if (u32(def->flags) & 0x40) {   // slot 1 shares slot 0's chain and packets
        b->chain[1] = b->chain[0].get();
        for (u32 i = 0; u32(def->records) > i; ++i) b->record.get()[i].start[1] = b->record.get()[i].start[0].get();
        return;
    }
    b->chain[1] = vu_batch_alloc_chain(b);
    vu_batch_build_all(b, 1);
}

// @gow1 00170ca0 @gow2 002669c8
void vu_batch_init_codes(VuBatch* b) {
    const VuBatchInfo* info = b->info.get();
    const u32 cycle = b->cycle;
    b->head = cycle | 0x01000100u;
    b->head_codes[0] = u32(info->block_qwords) | 0x8000u;
    b->head_codes[1] = cycle | cycle << 28 | u32(info->head_field) << 15 | 0x4000u;
    b->head_codes[3] = 0u;
    b->head_codes[2] = u32(info->head_code2);
    const u32 num = u32(info->block_qwords) & 0xff;   // the UNPACK count: the low byte
    b->unpack[0] = (u32(b->unpack_addr[0]) | 0x6c008000u) | num << 16;
    b->unpack[1] = (u32(b->unpack_addr[1]) | 0x6c00c000u) | num << 16;
    b->unpack[2] = (u32(b->unpack_addr[2]) | 0x6c008000u) | num << 16;
    b->tail = 0x01000101u;   // STCYCL 1,1
    b->unpack[3] = (u32(b->unpack_addr[3]) | 0x6c008000u) | num << 16;
}

// @gow1 001714ec @gow2 00267214
VuChain* vu_batch_alloc_chain(VuBatch* b) {
    const VuBatchInfo* info = b->info.get();
    const u32 flags = info->flags;
    const s32 lo = (flags & 2) ? -0x11 : -1;
    const s32 hi = (flags & 2) ? 0x10 : 0;
    const s32 records = info->records;
    VuChain* c;
    if (flags & 0x20) {
        mem::Arena* a = g_video.arena.get();
        u8* at = a->lo_start.get();
        a->lo = at;
        a->lo_start = at;
        c = reinterpret_cast<VuChain*>(at);
    } else {
        c = static_cast<VuChain*>(mem::heap_alloc(mem::heap_current(), b->chain_bytes, 0x10));
    }
    c->kind = GOWC_PICK(0x1du, 0x18u);
    c->builds = u32(records + 1);
    c->_0c = 1u;
    c->_14 = lo;
    c->_10 = hi;
    c->_18 = 1;
    c->_19 = 0;
    c->_1e = 0;
    c->_0a = 1;
    c->_1c = 0;
    // the word after the last tag (the count, times _0c and _18, qwords past +0x20)
    const u32 qwords = u32(c->_0c) * u32(c->builds) * c->_18;
    *ptr<be<u32>>(addr_of(c) + 0x20 + qwords * 16) = 0u;
    c->_08 = 0;
    c->builds = 0u;
    return c;
}

// @gow1 00171664 @gow2 0026738c
void vu_batch_new_chain(VuBatch* b) {
    const u32 slot = b->single == 0 ? 1 : 0;
    b->chain[1] = nullptr;
    b->chain[0] = nullptr;
    VuChain* c = vu_batch_alloc_chain(b);
    b->chain[slot] = c;
    vu_batch_reset(b, b->single == 0 ? 1 : 0);
}

// one UNPACK block: padded so the code is a qword's last word, the code with the VU base added, then room
// for the info's block qwords; the record keeps where the data starts
// @gow1 00170d6c @gow2 00266a94
be<u32>* vu_batch_block(VuBatch* b, be<u32>* p, s32 kind, s32 record, s32 slot) {
    while ((addr_of(p) & 0xf) != 0xc) *p++ = 0u;
    *p = u32(b->unpack[kind]) + u32(b->vu_base);
    be<u32>* data = p + 1;
    VuRecord* rec = b->record.get() + record;
    rec->block_word[kind] = words_from(rec->start[slot].get(), data);
    return data + u32(b->info->block_qwords) * 4;
}

// @gow1 00170e18 @gow2 00266b40  one record's packet at the cursor and its REF in the slot's chain
void vu_batch_build(VuBatch* b, s32 record, s32 slot) {
    VuChain* chain = b->chain[slot].get();
    chain->builds = u32(chain->builds) + 1;
    VuRecord* rec = b->record.get() + record;
    be<u32>* p = b->cursor.get();
    rec->start[slot] = p;
    p[0] = u32(b->head);
    p[1] = u32(b->vu_base) | 0x6c01c000u;   // UNPACK V4-32, 1 qword to the VU base
    rec->head_words = words_from(rec->start[slot].get(), p + 2);
    for (u32 k = 0; k < 4; ++k) p[2 + k] = u32(b->head_codes[k]);
    p += 6;

    if (u32(b->info->flags) & 1) p = vu_batch_block(b, p, 0, record, slot);
    if (u32(b->info->flags) & 4) p = vu_batch_block(b, p, 2, record, slot);
    if (u32(b->info->flags) & 2) p = vu_batch_block(b, p, 1, record, slot);
    if (u32(b->info->flags) & 8) {
        *p = kind3_stmod(b);
        p = vu_batch_block(b, p + 1, 3, record, slot);
        *p++ = 0x05000000u;   // STMOD 0
    }

    *p = u32(b->tail);
    be<u32>* end = p + 1;
    while ((addr_of(rec->start[slot].get()) & 0xf) != (addr_of(end) & 0xf)) *end++ = 0u;

    chain = b->chain[slot].get();
    chain->phase = u16(u32(chain->builds) % 3);
    const s32 entry = record % 3;
    be<u32>* tag = ptr<be<u32>>(addr_of(chain) + 0x20 + u32(record) * 16);
    tag[0] = 0x30000000u | u32(s32(addr_of(end) - addr_of(rec->start[slot].get())) >> 4);   // DMA REF, QWC
    tag[1] = addr_of(rec->start[slot].get());
    tag[4] = 0x60000000u;                              // DMA RET (the next record's REF overwrites it)
    tag[7] = 0u;
    tag[6] = 0x14000000u | (u32(entry * 24) >> 3);     // MSCAL: the entry for this record's VU buffer
    tag[5] = 0u;

    const u32 base = b->vu_base;
    b->cursor = end;
    b->vu_base = base == 0 ? 0x155u : (base == 0x155 ? 0x2abu : 0u);
    b->built = u8(b->built + 1);
}

// @gow1 001711d0 @gow2 00266ef8  the VU base and count back to 0, the cursor past the slot's chain, which is a lone RET
void vu_batch_reset(VuBatch* b, s32 slot) {
    const VuBatchInfo* info = b->info.get();
    b->vu_base = 0u;
    b->built = 0;
    VuChain* chain = b->chain[slot].get();
    b->cursor = ptr<be<u32>>((u32(info->records) * 16 + addr_of(chain) + 0x43) & ~0xfu);
    be<u32>* tag = chain->tags[0];
    tag[3] = 0u;
    tag[0] = 0x60000000u;   // DMA RET
    tag[1] = 0u;
    tag[2] = 0u;
}

// @gow1 0017122c @gow2 00266f54
void vu_batch_build_all(VuBatch* b, s32 slot) {
    vu_batch_reset(b, slot);
    const s32 n = b->info->records;
    for (s32 i = 0; i < n; ++i) vu_batch_build(b, i, slot);
}

// @gow1 001712a4 @gow2 00266fcc
be<u32>* vu_batch_data(VuBatch* b, s32 kind, s32 qword, s32 record, s32 slot) {
    b->slot = u8(slot);
    if (!(u32(b->built) > u32(record))) vu_batch_build(b, record, slot);
    const VuRecord* rec = b->record.get() + record;
    return ptr<be<u32>>(addr_of(rec->start[slot].get()) + u32(qword * 4 + s32(rec->block_word[kind])) * 4);
}

// @gow1 001713fc @gow2 00267124
void vu_batch_commit(VuBatch* b) {
    const u32 chain = addr_of(b->chain[b->single == 0 ? 1 : 0].get());
    mem::Arena* a = g_video.arena.get();
    const s32 used = s32(addr_of(b->cursor.get()) - chain + 0xf) / 16 * 16;
    u8* end = ptr<u8>(addr_of(a->lo_start.get()) + u32(used));
    a->lo = end;
    a->lo_start = end;
}

// (the PS3 has two copies; 0x171450 is the one the derived destructors call)
// @gow1 00171450 @gow2 00267178  @gow1 00171360 @gow2 00267088
void vu_batch_destruct(VuBatch* b) {
    render_handle_free(b->handle);
    if (!(u32(b->info->flags) & 0x20)) {
        mem::free(b->chain[0].get());
        if (!(u32(b->info->flags) & 0x40)) mem::free(b->chain[1].get());
    }
    mem::free(b->record.get());
    engine::obj_detach(reinterpret_cast<engine::Obj*>(b));
}

}  // namespace gowc::render

namespace gowc::render::vif {

// @gow1 00170c18 @gow2 00266940
void ref_unpack(u32 addr, u32 qwc, u32 vu_addr) {
    be<u32>* p = g_0069e1d0.get();
    while (addr_of(p) & 0xf) *p++ = 0u;
    p[0] = qwc | 0x30000000u;   // DMA REF
    p[1] = addr;
    p[2] = 0x01000101u;         // STCYCL 1,1
    p[3] = vu_addr | qwc << 16 | 0x6c000000u;   // UNPACK V4-32
    g_0069e1d0 = p + 4;
}

}  // namespace gowc::render::vif
