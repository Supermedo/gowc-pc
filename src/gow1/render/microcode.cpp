// SuperMedo God of War Collection PC - decompiled GOW1: the VU microcode table (split from draw_system.cpp;
// GOW2 has it with its copies' block made first, so the file is shared).
#include "gow1/render/microcode.h"

#include <cstring>

#include "gowc/game.h"
#include "gow1/mem/heap.h"
#include "gow1/render/vif_packet.h"

extern "C" {
extern gowc::be<gowc::u32> g_00811e04[0x88];   // the microcode programs' offsets (0x80 + 8 extra)
}

namespace gowc::render {

struct ListLink {
    bep<ListLink> next;   // 0x00
    bep<ListLink> prev;   // 0x04
    be<u32> value;        // 0x08
};

namespace {

// @gow1 001a5ba0 @gow2 0029c694  copies the microcode blocks (a count of 8-byte pairs in byte 2 of each header word, 0 = 256)
// from [src, end) to dst; the remaster calls it with an empty range
void copy_microcode(MicrocodeTable*, u32 src, u8* dst, u32 end) {
    if (end <= src) return;
    for (;;) {
        while (*ptr<be<u32>>(src) == 0u) src += 4;
        const u32 n = (u32(*ptr<be<u32>>(src)) >> 16) & 0xff;
        const u32 words = n ? n * 2 : 0x200;
        std::memcpy(dst, ptr<u8>(src + 4), words * 4);
        src += words * 4 + 4;
        if (end <= src) break;
        dst += words * 4;
    }
}

// @gow1 001a5ed8 @gow2 0029c9cc  one entry per distinct program offset; each program's length is the gap to the next
// offset (in sorted order)
void microcode_build(MicrocodeTable* t, const be<u32>* offsets) {
    static be<s32> entry_at[0x200];   // by offset / 32
    static u32 first_of[0x40];        // each entry's offset
    static ListLink head;             // the sorted offsets (on the PS3 stack)
    for (auto& e : entry_at) e = -1;
    t->first_extra = 0;
    t->count = 0;
    head.next = &head;
    head.prev = &head;
    for (u32 i = 0; i < 0x88; ++i) {
        const u32 v = offsets[i];
        ListLink* at = head.next.get();
        while (at != &head && at->value < v) at = at->next.get();
        if (at == &head || at->value != v) {   // insert before the first larger one
            auto* l = static_cast<ListLink*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
            l->value = v;
            l->next = at;
            l->prev = at->prev.get();
            at->prev->next = l;
            at->prev = l;
        }
        be<s32>& e = entry_at[(v >> 5) & 0x1ff];
        if (i < 0x80) {
            if (i & 0x20) continue;
            if (s32(e) < 0) {
                const u32 k = t->count;
                e = s32(k);
                first_of[k] = v;
                t->entries[k].program = i;
                t->count = k + 1;
            }
            t->entry_of[i] = s32(e);
            t->entry_of[i | 0x20] = s32(e);
        } else {
            if (t->first_extra == 0u) t->first_extra = u32(t->count);
            if ((i & 1) == 0 && s32(e) < 0) {
                const u32 k = t->count;
                e = s32(k);
                t->count = k + 1;
                first_of[k] = v;
            }
        }
    }
    t->max_size = 0;
    for (ListLink* l = head.next.get(); l != &head && l->next.get() != &head; l = l->next.get()) {
        const u32 gap = u32(l->next->value) - u32(l->value);
        const u32 size = ((gap + 0xf) >> 3) & 0x1ffffffe;
        if (t->max_size < size) t->max_size = size;
        MicrocodeEntry& m = t->entries[s32(entry_at[(u32(l->value) >> 5) & 0x1ff])];
        m.size = size;
        m.qwords = gap >> 3;
    }
    t->max_size = 0x46;
#if GOWC_GAME == 2
    // GOW2 makes the copies' block first, 0x230 bytes an entry rounded down to 16
    t->data = addr_of(mem::heap_alloc(mem::heap_current(), (u32(t->count) * 0x230) & ~0xfu, 0x10));
    auto* blob = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), 0x10000, 8));
    copy_microcode(t, 0x1040, blob, 0x1040);
#else
    auto* blob = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), 0x10000, 8));
    copy_microcode(t, 0x1040, blob, 0x1040);
    t->data = addr_of(mem::heap_alloc(mem::heap_current(), (u32(t->max_size) * 8 * u32(t->count)) & ~7u, 0x10));
#endif
    t->count = u32(t->count) - 1;   // (the PS3 drops the last entry here)
    u32 off = 0;
    for (u32 k = 0; k < u32(t->count); ++k) {
        MicrocodeEntry& m = t->entries[k];
        m.slot = -1;
        m.data = u32(t->data) + off;
        std::memcpy(ptr<u8>(u32(m.data)), blob + first_of[k], u32(m.size) * 8);
        off = (off + u32(m.size) * 8 + 0xf) & ~0xfu;
    }
    mem::free(blob);
    for (ListLink* l = head.next.get(); l != &head;) {
        ListLink* next = l->next.get();
        mem::pool_free(mem::g_heaps.pool_12.get(), l);
        l = next;
    }
}

}  // namespace

// @gow1 001a630c @gow2 0029cdf8 @gow1 001a63d4 @gow2 0029cec0  (0x1a63d4: the other constructor copy, the same code)
void microcode_table_construct(MicrocodeTable* t) {
    t->count = 0;
    t->data = 0;   // (+0x818: the PS3 writes +0x814 and +0x810 here: 0x205, 0x204 words)
    t->first_extra = 0;
    std::memset(t->entries, 0, sizeof(t->entries));
    microcode_build(t, g_00811e04);
    t->last_slot = 0;
    t->base = 0x20a;
    t->slots = 0x5f6 / u32(t->max_size);
    for (u32 i = 0; i < u32(t->slots); ++i) t->slot_entry[i] = -1;
}

namespace {
// writes `v` at the cursor and moves it on
void put_word(u32 v) {
    *g_0069e1d0.get() = v;
    g_0069e1d0 = g_0069e1d0.get() + 1;
}
}  // namespace

// The VU address of microcode `program` (plus its entry's word 0 when `with_offset`), loading it first
// when it is in no slot: slots are used in turn from 1, the program in the next one loses it, and an MPG
// of the program goes out behind a DMA REF of its copy. (Moved here from draw_passes_b.cpp: GOW2 has it as it is.)
// @gow1 001a5c38 @gow2 0029c72c
u32 microcode_load(MicrocodeTable* t, u32 program, u32 with_offset) {
    MicrocodeEntry* e = &t->entries[program];
    if (s32(e->slot) >= 0) {
        const u32 at = u32(e->slot) * u32(t->max_size) + u32(t->base);
        return with_offset ? at + u32(e->qwords) : at;
    }
    u32 slot = u32(t->last_slot) + 1;
    t->last_slot = slot;
    if (u32(t->slots) <= slot) {
        slot = 1;
        t->last_slot = 1;
    }
    const s32 old = t->slot_entry[slot];
    if (old >= 0) {
        t->entries[old].slot = -1;
        slot = t->last_slot;
    }
    e->slot = s32(slot);
    t->slot_entry[u32(t->last_slot)] = s32(program);
    const u32 size = e->size;
    const u32 data = e->data;
    vif::align16();
    be<u32>* p = g_0069e1d0.get();
    g_0069e1d0 = p + 2;
    p[1] = data;
    p[0] = (size >> 1) | 0x30000000u;   // DMA REF
    put_word(0);
    put_word((u32(t->last_slot) * u32(t->max_size) + u32(t->base)) | (size << 16) | 0x4a000000u);   // MPG
    const u32 at = u32(t->last_slot) * u32(t->max_size) + u32(t->base);
    return with_offset ? at + u32(e->qwords) : at;
}

// Every program that has a slot loaded into it again (after the VU memory was overwritten).
// @gow1 001a5de8 @gow2 0029c8dc
void microcode_reload_all(MicrocodeTable* t) {
    u32 n = t->count;
    if (n == 0) return;
    for (u32 i = 0; i < n; ++i) {
        MicrocodeEntry* e = &t->entries[i];
        if (s32(e->slot) > 0) {
            const u32 size = e->size;
            const u32 data = e->data;
            vif::align16();
            be<u32>* p = g_0069e1d0.get();
            g_0069e1d0 = p + 2;
            p[1] = data;
            p[0] = (size >> 1) | 0x30000000u;
            put_word(0);
            put_word((u32(e->slot) * u32(t->max_size) + u32(t->base)) | (size << 16) | 0x4a000000u);
            n = t->count;
        }
    }
}

}  // namespace gowc::render
