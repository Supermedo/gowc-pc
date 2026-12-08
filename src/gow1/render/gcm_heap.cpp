// SuperMedo God of War Collection PC - decompiled GOW1: the video-memory heaps (see gcm_heap.h).
#include "gow1/render/gcm_heap.h"

#include <cstring>

#include "sdk/libc.h"

namespace gowc::render {

namespace {

// the index of the highest set bit (the size class)
u32 size_class(u32 v) {
    u32 r = v > 0xffff ? 16 : 0;
    v >>= r;
    u32 s = v > 0xff ? 8 : 0;
    v >>= s;
    r |= s;
    s = v > 0xf ? 4 : 0;
    v >>= s;
    r |= s;
    s = v > 3 ? 2 : 0;
    v >>= s;
    r |= s;
    return r | (v >> 1);
}

be<u16>& free_list(GcmHeap* h, u32 cls) { return h->free_lists[cls - 2]; }

// takes an index from the front of an unused-index list, whose last unused entry fills the gap
u16 take_index(be<u16>* list, u32 capacity, be<u32>& used) {
    const u32 n = u32(used) + 1;
    const u16 idx = list[0];
    list[0] = u16(list[capacity - n]);
    used = n;
    return idx;
}

}  // namespace

// @gow1 00225c54 @gow2 00175994  @gow1 00224ca4 @gow2 001749e4
void gcm_heap_construct(GcmHeap* h, void* base, u32 size, u32 max_blocks, u32 location) {
    h->base = static_cast<u8*>(base);
    h->size = size;
    h->location = location;
    h->max_blocks = max_blocks;
    h->allocated = 0;
    h->frame = 0;
    h->blocks_used = 0;
    h->nodes_used = 0;
    h->pending_count = 0;

    auto* blocks = static_cast<GcmHeapBlock*>(sdk::memalign(0x10, (max_blocks * 12) & ~3u));
    h->blocks = blocks;
    std::memset(blocks, 0, u32(h->max_blocks) * 12);
    for (u32 i = 0; i < u32(h->max_blocks); ++i) blocks[i].location = location;

    auto* fb = static_cast<be<u16>*>(sdk::memalign(0x10, u32(h->max_blocks) * 2));
    h->free_blocks = fb;
    for (u32 i = 0; i < u32(h->max_blocks); ++i) fb[i] = u16(i);

    h->max_nodes = u32(h->max_blocks) * 2 + 1;
    auto* nodes = static_cast<GcmHeapNode*>(sdk::memalign(0x10, u32(h->max_nodes) * 16));
    h->nodes = nodes;
    std::memset(nodes, 0, u32(h->max_nodes) * 16);
    auto* fn = static_cast<be<u16>*>(sdk::memalign(0x10, u32(h->max_nodes) * 2));
    h->free_nodes = fn;
    for (u32 i = 0; i < u32(h->max_nodes); ++i) fn[i] = u16(i);
    for (auto& l : h->free_lists) l = 0xffff;

    // one free node for the whole heap
    const u16 idx = take_index(fn, u32(h->max_nodes), h->nodes_used);
    GcmHeapNode* n = &nodes[idx];
    n->offset_flags = u32(n->offset_flags) & 3;
    h->first_node = idx;
    n->size = u32(h->size);
    n->phys_prev = 0xffff;
    n->phys_next = 0xffff;
    n->free_prev = 0xffff;
    be<u16>& head = free_list(h, size_class(u32(h->size)));
    const u16 old = head;
    head = idx;
    if (old != 0xffff) nodes[old].free_prev = idx;
    n->free_next = old;

    auto* pending = static_cast<u8*>(sdk::memalign(0x10, u32(h->max_blocks) * 8));
    h->pending = pending;
    std::memset(pending, 0, u32(h->max_blocks) * 8);
}

// moves a free node to the list of its new size class and sets the size
// @gow1 00224ffc @gow2 00174d3c
static void gcm_heap_resize_free(GcmHeap* h, GcmHeapNode* n, u32 size) {
    const u32 from = size_class(u32(n->size)), to = size_class(size);
    if (from == to) return;
    GcmHeapNode* nodes = h->nodes;
    if (n->free_prev == 0xffff) free_list(h, from) = u16(n->free_next);
    else nodes[u16(n->free_prev)].free_next = u16(n->free_next);
    if (n->free_next != 0xffff) nodes[u16(n->free_next)].free_prev = u16(n->free_prev);
    n->free_prev = 0xffff;
    n->size = size;
    const u16 idx = u16(n - nodes);
    be<u16>& head = free_list(h, to);
    const u16 old = head;
    head = idx;
    if (old != 0xffff) nodes[old].free_prev = idx;
    n->free_next = old;
}

// best fit: the free node (of the request's size class or a larger one) that leaves the least space, the
// lowest offset on a tie within a class; the allocation takes the bottom of the node
// @gow1 002251d4 @gow2 00174f14
GcmHeapBlock* gcm_heap_alloc(GcmHeap* h, u32 size, u32 align) {
    if (u32(h->max_blocks) == u32(h->blocks_used)) return nullptr;
    const u32 mask = align - 1;
    const u32 size4 = (size + 3) & ~3u;
    const u32 first = size_class(size4) - 2;
    if (first > 0x1c) return nullptr;
    GcmHeapNode* nodes = h->nodes;
    u16 best = 0xffff;
    u32 best_rest = 0xffffffffu, best_need = 0, best_pad = 0;
    for (u32 cls = first;; ++cls) {
        u32 best_off = 0xffffffffu;
        for (u16 idx = h->free_lists[cls]; idx != 0xffff;) {
            GcmHeapNode* n = &nodes[idx];
            const u32 off = u32(n->offset_flags) & ~3u;
            u32 pad = off & mask;
            if (pad) pad = align - pad;
            const u32 need = pad + size4;
            if (need <= u32(n->size)) {
                const u32 rest = u32(n->size) - need;
                if (best_rest > rest || (best_rest == rest && off < best_off)) {
                    best_need = need;
                    best_pad = pad;
                    best = idx;
                    best_rest = rest;
                    best_off = off;
                }
            }
            idx = n->free_next;
        }
        if (cls == 0x1c) break;
    }
    if (best == 0xffff) return nullptr;

    GcmHeapNode* n = &nodes[best];
    const u16 bi = take_index(h->free_blocks, u32(h->max_blocks), h->blocks_used);
    GcmHeapBlock* blk = &h->blocks.get()[bi];
    blk->address = h->base.get() + (u32(n->offset_flags) & ~3u) + best_pad;
    const u32 rest = u32(n->size) - best_need;
    if (rest != 0) {
        // the allocation becomes a new node below what stays free
        const u16 mi = take_index(h->free_nodes, u32(h->max_nodes), h->nodes_used);
        GcmHeapNode* m = &nodes[mi];
        blk->node = mi;
        m->offset_flags = (u32(n->offset_flags) & ~3u) | (u32(m->offset_flags) & 3) | 2;
        m->phys_prev = u16(n->phys_prev);
        m->phys_next = best;
        m->free_next = 0xffff;
        m->size = best_need;
        m->free_prev = 0xffff;
        if (n->phys_prev == 0xffff) h->first_node = mi;
        gcm_heap_resize_free(h, n, rest);
        const u16 below = n->phys_prev;
        n->size = rest;
        n->offset_flags = best_need + u32(n->offset_flags);
        if (below != 0xffff) nodes[below].phys_next = mi;
        n->phys_prev = mi;
    } else {
        // the whole node: off its free list
        if (n->free_prev == 0xffff) free_list(h, size_class(u32(n->size))) = u16(n->free_next);
        else nodes[u16(n->free_prev)].free_next = u16(n->free_next);
        if (n->free_next != 0xffff) nodes[u16(n->free_next)].free_prev = u16(n->free_prev);
        blk->node = best;
        n->offset_flags = u32(n->offset_flags) | 2;
    }
    h->allocated = best_need + u32(h->allocated);
    return blk;
}

// @gow1 00224838 @gow2 00174578
void gcm_heap_free_deferred(GcmHeap* h, GcmHeapBlock* b, u32 delay) {
    const u32 n = h->pending_count;
    u8* e = h->pending.get() + n * 8;
    *reinterpret_cast<be<u32>*>(e) = u32(h->frame) + delay;
    *reinterpret_cast<be<u16>*>(e + 4) = u16(b->node);
    b->node = 0xffff;
    const u32 used = h->blocks_used;
    h->free_blocks.get()[u32(h->max_blocks) - used] = u16(b - h->blocks.get());
    h->blocks_used = used - 1;
    h->pending_count = n + 1;
    b->address = nullptr;
}

// @gow1 00224a38 @gow2 00174778  takes a free node off its size class's list
void gcm_heap_unlink_free(GcmHeap* h, GcmHeapNode* n) {
    GcmHeapNode* nodes = h->nodes;
    if (n->free_prev == 0xffff) free_list(h, size_class(u32(n->size))) = u16(n->free_next);
    else nodes[u16(n->free_prev)].free_next = u16(n->free_next);
    if (n->free_next != 0xffff) nodes[u16(n->free_next)].free_prev = u16(n->free_prev);
}

// @gow1 00224bc8 @gow2 00174908  a free node to the front of its size class's list
void gcm_heap_push_free(GcmHeap* h, GcmHeapNode* n) {
    GcmHeapNode* nodes = h->nodes;
    n->free_prev = 0xffff;
    be<u16>& head = free_list(h, size_class(u32(n->size)));
    const u16 old = head;
    const u16 self = u16(n - nodes);
    head = self;
    if (old != 0xffff) nodes[old].free_prev = self;
    n->free_next = old;
}

namespace {

// a node's index back to the unused list (the reverse of take_index)
void put_index(GcmHeap* h, u16 idx) {
    const u32 used = h->nodes_used;
    h->nodes_used = used - 1;
    h->free_nodes.get()[u32(h->max_nodes) - used] = idx;
}

}  // namespace

// @gow1 002256dc @gow2 0017541c  the node below absorbs it when free and adjacent, then it absorbs the node above under
// the same condition; the result goes to the front of its size class's free list
void gcm_heap_release_node(GcmHeap* h, u16 idx) {
    GcmHeapNode* nodes = h->nodes;
    GcmHeapNode* n = &nodes[idx];
    h->allocated = u32(h->allocated) - u32(n->size);
    const u16 below = n->phys_prev;
    if (below != 0xffff) {
        GcmHeapNode* b = &nodes[below];
        if (!(u32(b->offset_flags) & 2) &&
            (u32(b->offset_flags) & ~3u) + u32(b->size) == (u32(n->offset_flags) & ~3u)) {
            gcm_heap_unlink_free(h, b);
            b->phys_next = u16(n->phys_next);
            const u16 above = n->phys_next;
            b->size = u32(b->size) + u32(n->size);
            if (above != 0xffff) nodes[above].phys_prev = u16(n->phys_prev);
            put_index(h, idx);
            idx = n->phys_prev;
            n = b;
        }
    }
    const u16 above = n->phys_next;
    if (above != 0xffff) {
        GcmHeapNode* a = &nodes[above];
        if (!(u32(a->offset_flags) & 2) &&
            (u32(n->offset_flags) & ~3u) + u32(n->size) == (u32(a->offset_flags) & ~3u)) {
            gcm_heap_unlink_free(h, a);
            n->phys_next = u16(a->phys_next);
            const u16 next = a->phys_next;
            n->size = u32(n->size) + u32(a->size);
            if (next != 0xffff) nodes[next].phys_prev = idx;
            put_index(h, above);
        }
    }
    n->offset_flags = u32(n->offset_flags) & ~2u;
    gcm_heap_push_free(h, n);
}

// @gow1 00225b14 @gow2 00175854
void gcm_heap_end_frame(GcmHeap* h) {
    h->frame = u32(h->frame) + 1;
    u32 i = 0;
    while (i < u32(h->pending_count)) {
        u8* e = h->pending.get() + i * 8;
        if (s32(*reinterpret_cast<be<u32>*>(e)) != s32(u32(h->frame))) {
            ++i;
            continue;
        }
        gcm_heap_release_node(h, *reinterpret_cast<be<u16>*>(e + 4));
        // the last entry fills the gap
        const u32 last = u32(h->pending_count) - 1;
        h->pending_count = last;
        e = h->pending.get() + i * 8;
        const u8* l = h->pending.get() + last * 8;
        *reinterpret_cast<be<u32>*>(e) = u32(*reinterpret_cast<const be<u32>*>(l));
        *reinterpret_cast<be<u16>*>(e + 4) = u16(*reinterpret_cast<const be<u16>*>(l + 4));
    }
}

// @gow1 002248e8 @gow2 00174628
void gcm_heap_stats(GcmHeap* h, GcmHeapStats* s) {
    s->max_blocks = 0;
    s->pending_free = 0;
    s->total = 0;
    s->blocks_used = 0;
    s->pending_blocks = 0;
    const u32 count = h->pending_count;
    s->allocated = u32(h->allocated);
    u32 pending = 0;
    for (u32 i = 0; i < count; ++i) {
        const u16 node = *reinterpret_cast<be<u16>*>(h->pending.get() + i * 8 + 4);
        pending += u32(h->nodes.get()[node].size);
    }
    s->pending_free = pending;
    s->max_blocks = u32(h->max_blocks);
    s->total = u32(h->size);
    s->blocks_used = u32(h->blocks_used);
    s->pending_blocks = count;
}

// @gow1 002248b4 @gow2 001745f4  whether b is one of the heap's block slots
bool gcm_heap_owns_block(const GcmHeap* h, const GcmHeapBlock* b) {
    return u32(b - h->blocks.get()) < u32(h->max_blocks);
}

// @gow1 00224970 @gow2 001746b0  @gow1 002249d4 @gow2 00174714
void gcm_heap_destruct(GcmHeap* h) {
    sdk::free(h->pending.get());
    sdk::free(h->free_nodes.get());
    sdk::free(h->blocks.get());
    sdk::free(h->nodes.get());
    sdk::free(h->free_blocks.get());
}

// @gow1 00225bf8 @gow2 00175938  the block's node released now, the block slot back on the unused list
void gcm_heap_free(GcmHeap* h, GcmHeapBlock* b) {
    const u16 node = b->node;
    b->node = 0xffff;
    b->address = nullptr;
    const u32 used = h->blocks_used;
    h->blocks_used = used - 1;
    h->free_blocks.get()[u32(h->max_blocks) - used] = u16(b - h->blocks.get());
    gcm_heap_release_node(h, node);
}

}  // namespace gowc::render
