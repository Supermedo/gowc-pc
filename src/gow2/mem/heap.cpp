// SuperMedo God of War Collection PC - decompiled GOW2: the memory manager GOW2 rewrote (see
// src/engine/mem/heap.h; the code both games share is in src/engine/mem/heap.cpp).
//
// GOW2's block header: size in words (26 bits) | pad << 26 (5 bits) | 0x80000000 (used); free blocks hold the
// bare size; heaps are framed by marker words 0x80000001. No handle tables: the free block list starts right
// after the heap's 0x30-byte header. Pools keep their free list at +4 and can count the elements of their
// extra chunks (pool_alloc_counted), so empty chunks can be given back (pool_trim).
#include <cstdio>
#include <cstring>

#include "engine/mem/heap.h"
#include "sdk/libc.h"
#include "sdk/mspace.h"

namespace gowc::mem {

namespace {

using W = be<u32>;   // a heap word

inline W* word(u32 addr) { return ptr<W>(addr); }
inline u32 A(const void* p) { return addr_of(p); }
// PPC divwu by zero: the games never pass align 0, keep the remainder well defined
inline u32 rem(u32 a, u32 b) { return b ? a % b : a; }

void unlink(FreeBlock* b) {
    FreeBlock* prev = b->prev;
    FreeBlock* next = b->next;
    prev->next = next;
    next->prev = prev;
}

// elements count..1 of a new chunk, linked through their first word; the last one gets tail
W* link_elements(u32 first, u32 count, u32 elem_size, u32 tail) {
    u32 stride = elem_size & ~3u;
    for (u32 i = 0; i + 1 < count; i++) *word(first + i * stride) = first + (i + 1) * stride;
    W* last = word(first + stride * (count - 1));
    *last = tail;
    return last;
}

}  // namespace

// The heap header is 0x2c bytes (no handle table); the low marker follows, then one free block.
// @gow2 00263484
Heap* heap_create(void* mem, u32 size, const char* name, u32, u32) {
    Heap* h = static_cast<Heap*>(mem);
    h->magic = kHeapMagic;
    if (!name) {
        h->name[0] = 0;
    } else {
        std::strncpy(h->name, name, 15);
        h->name[15] = 0;
    }
    h->next = g_mem.heaps;
    g_mem.heaps = h;
    h->last = word(A(h) + size - 4);
    h->first = &h->first_marker;
    h->lo = reinterpret_cast<u8*>(h);
    *h->first.get() = kMarker;
    *h->last.get() = kMarker;
    auto* blk = reinterpret_cast<FreeBlock*>(&h->first_marker + 1);
    h->free_next = blk;
    h->free_prev = blk;
    u32 n = u32(s32(A(h->last.get()) - A(blk)) >> 2);
    blk->size = n;
    reinterpret_cast<W*>(blk)[n - 1] = n;
    blk->prev = reinterpret_cast<FreeBlock*>(h);
    blk->next = reinterpret_cast<FreeBlock*>(h);

    // the new heap becomes the current one (replacing the top of the stack)
    s32 sp = g_mem.sp;
    if (s32(g_mem.sp_empty) != sp) sp++;
    g_mem.sp = sp - 1;
    g_mem.stack.get()[sp - 1] = h;

    if (std::strcmp(name, "BP") == 0) {
        u32 lo = A(h->first.get()) + 0x1000;
        u32 hi = A(h->last.get()) - 0x1000;
        g_bp_mspace = sdk::mspace_create(ptr(lo), hi - lo);   // @gow2-inline 00263458
    }
    return h;
}

// First fit, lowest address. A pad of 8 words or more stays a free block of its own in front.
// @gow2 00262c4c
void* heap_alloc(Heap* h, u32 size, u32 align) {
    if (is_bp_heap(h)) return sdk::mspace_memalign(g_bp_mspace, align, size);   // @gow2-inline 00262c18
    u32 nw = ((size + 3) >> 2) + 2;
    if (nw < 4) nw = 4;
    auto* sentinel = reinterpret_cast<FreeBlock*>(h);
    for (FreeBlock* b = h->free_next; b != sentinel; b = b->next) {
        u32 bsz = b->size & kSizeMask;
        if (nw > bsz) continue;
        u32 pad = 0;
        if (align > 4) {
            pad = rem(A(b) + 4, align);
            if (pad) pad = (align - pad) >> 2;
        }
        u32 need = nw + pad;
        if (need > bsz) continue;
        FreeBlock* next = b->next;
        FreeBlock* prev;     // the free block the allocation's place in the list follows
        W* w;                // the allocated block
        u32 pad_bits, pad_words;
        if (pad < 8) {
            prev = b->prev;
            w = reinterpret_cast<W*>(b);
            pad_bits = pad << kPadShift;
            pad_words = pad;
        } else {             // the pad words stay free (b keeps its place in the list)
            prev = b;
            w = reinterpret_cast<W*>(b) + pad;
            bsz -= pad;
            need -= pad;
            b->size = pad;
            w[-1] = pad;
            pad_bits = 0;
            pad_words = 0;
        }
        if (bsz - need < 4) {   // take the whole block
            prev->next = next;
            next->prev = prev;
            u32 hdr = bsz | kUsed | pad_bits;
            w[0] = hdr;
            w[pad_words] = hdr;
            w[bsz - 1] = hdr;
        } else {                // split; the remainder takes the block's place in the free list
            auto* r = reinterpret_cast<FreeBlock*>(w + need);
            u32 rsz = bsz - need;
            u32 hdr = need | kUsed | pad_bits;
            prev->next = r;
            next->prev = r;
            r->prev = prev;
            r->next = next;
            r->size = rsz;
            reinterpret_cast<W*>(r)[rsz - 1] = rsz;
            w[0] = hdr;
            w[pad_words] = hdr;
            reinterpret_cast<W*>(r)[-1] = hdr;
        }
        return w + pad_words + 1;
    }
    // (PC log) the first failures, so a crash report names the heap that ran out (issue #89)
    static int reported = 0;
    if (reported < 16) {
        ++reported;
        std::fprintf(stderr, "[heap] '%s' out of memory: %u bytes asked, %u free, %u in one piece\n", h->name, size,
                     heap_free_bytes(h, nullptr), heap_largest_free(h, 4));
    }
    return nullptr;
}

// Highest-addressed free block whose top end fits the (aligned) allocation; allocates from that end.
// @gow2 0026221c
void* heap_alloc_top(Heap* h, u32 size, u32 align) {
    u32 nw = ((size + 3) >> 2) + 2;
    if (nw < 4) nw = 4;
    auto* sentinel = reinterpret_cast<FreeBlock*>(h);
    // block start whose user pointer (start + 4) is aligned, at or below top
    auto aligned_start = [align](u32 top) { return top - (rem(top + 4, align) & ~3u); };
    u32 best = 0;
    for (FreeBlock* b = h->free_next; b != sentinel; b = b->next) {
        u32 s = b->size & kSizeMask;
        if (nw > s) continue;
        if (aligned_start(A(b) + s * 4 - nw * 4) >= A(b) && best < A(b)) best = A(b);
    }
    if (!best) return nullptr;
    auto* fb = ptr<FreeBlock>(best);
    u32 s = fb->size & kSizeMask;
    FreeBlock* prev = fb->prev;
    FreeBlock* next = fb->next;
    u32 start = aligned_start(best + s * 4 - nw * 4);
    u32 front = u32(s32(start - best) >> 2);
    FreeBlock* after;   // the free block a remainder above the allocation follows in the list
    u32 pad;
    if (front > 7) {    // the low part stays free in place
        fb->size = front;
        word(best)[front - 1] = front;
        s -= front;
        after = fb;
        pad = 0;
    } else {            // the whole block; the front words become the pad
        prev->next = next;
        next->prev = prev;
        after = prev;
        start = best;
        pad = front;
    }
    u32 n = s;
    if (s - pad - nw > 3) {   // words above the allocation become a free block
        n = nw + pad;
        u32 rs = s - n;
        auto* r = ptr<FreeBlock>(start + n * 4);
        r->size = rs;
        reinterpret_cast<W*>(r)[rs - 1] = rs;
        r->prev = after;
        r->next = next;
        next->prev = r;
        after->next = r;
    }
    W* w = word(start);
    u32 hdr = n | kUsed | pad << kPadShift;
    w[0] = hdr;
    w[pad] = hdr;
    w[n - 1] = hdr;
    return w + pad + 1;
}

// @gow2 00262944 @gow2 00262adc @gow2 00262be8 @gow2 00262bec
void free(void* p) {
    Heap* h = heap_of(A(p));
    if (is_bp_heap(h)) {   // @gow2-inline 00262914
        sdk::mspace_free(g_bp_mspace, p);
        return;
    }
    W* up = static_cast<W*>(p);
    u32 hdr = up[-1];
    u32 size = hdr & kSizeMask;
    W* blk = up - 1 - ((hdr >> kPadShift) & 0x1f);
    W* next = blk + size;
    u32 pf = blk[-1];
    if (s32(pf) >= 0) {   // merge with the free block below
        W* pb = blk - (pf & kSizeMask);
        size += pf & kSizeMask;
        unlink(reinterpret_cast<FreeBlock*>(pb));
        blk = pb;
    }
    u32 nh = *next;
    if (s32(nh) >= 0) {   // merge with the free block above
        size += nh & kSizeMask;
        unlink(reinterpret_cast<FreeBlock*>(next));
    }
    auto* b = reinterpret_cast<FreeBlock*>(blk);
    b->next = h->free_next;
    b->prev = reinterpret_cast<FreeBlock*>(h);
    h->free_next->prev = b;
    h->free_next = b;
    blk[0] = size;
    blk[size - 1] = size;
}

// usable bytes of a block
// @gow2 00262448
u32 block_size(const void* p) {
    u32 hdr = static_cast<const W*>(p)[-1];
    return ((hdr & kSizeMask) - ((hdr >> kPadShift) & 0x1f) - 2) << 2;
}

// @gow2 00262544
u32 heap_free_bytes(Heap* h, s32* blocks) {
    if (!h) h = heap_current();
    if (blocks) *blocks = 0;
    u32 words = 0;
    auto* sentinel = reinterpret_cast<FreeBlock*>(h);
    for (FreeBlock* b = h->free_next; b != sentinel; b = b->next) {
        if (blocks) ++*blocks;
        words += (b->size & kSizeMask) - 2;
    }
    return words << 2;
}

// @gow2 002627a0
u32 heap_largest_free(Heap* h, u32 align) {
    if (!h) h = heap_current();
    u32 best = 0;
    auto* sentinel = reinterpret_cast<FreeBlock*>(h);
    for (FreeBlock* b = h->free_next; b != sentinel; b = b->next) {
        u32 n = (b->size & kSizeMask) - 2;
        if (align >= 5) {
            u32 pad = rem(A(b) + 4, align);
            if (pad) pad = (align - pad) >> 2;
            if (pad >= n) continue;
            n -= pad;
        }
        if (best < n) best = n;
    }
    return best << 2;
}

// @gow2 002625ec
u32 heap_used_blocks(Heap* h) {
    if (!h) h = heap_current();
    u32 n = 0;
    W* w = h->first.get() + 1;
    do {
        u32 hdr = *w;
        w += hdr & kSizeMask;
        n += hdr >> 31;
    } while (u32(*w) != kMarker);
    return n;
}

// Debug walk of the free list and the blocks (its checks were compiled out on PS3).
// @gow2 002626c4
void heap_check(Heap* h) {
    Heap* sentinel = h;
    if (!h) h = sentinel = heap_current();
    for (FreeBlock* b = h->free_next; b != reinterpret_cast<FreeBlock*>(sentinel); b = b->next) {
    }
    W* w = h->first.get() + 1;
    do w += u32(*w) & kSizeMask;
    while (u32(*w) != kMarker);
}

// ---- pools

// @gow2 0026328c
Pool* pool_create(Heap* h, u32 elem_size, u32 count, u16 grow, u32 align) {
    auto* p = static_cast<Pool*>(heap_alloc(h, align + count * elem_size + 0x14, 8));
    p->heap = h;
    p->magic = kPoolMagic;
    p->elem_size = elem_size;
    p->grow = grow;
    p->chunks = nullptr;
    p->align = u16(align);
    if (count == 0) {
        p->free = nullptr;
        return p;
    }
    u32 e = A(p) + 0x18;
    e += rem(align - rem(e, align), align);
    p->free = word(e);
    link_elements(e, count, elem_size, 0);
    return p;
}

// @gow2 00263160
void* pool_alloc(Pool* p) {
    W* e = p->free;
    if (!e) {
        u32 grow = p->grow;
        if (!grow) return nullptr;
        // (PC guard) a pool whose header is not a pool's any more (its memory written over) gets nothing, where the
        // PS3 grows it from whatever its heap word says: a null heap here crashed GOW2 when an arrow hit
        if ((u32(p->magic) & ~1u) != kPoolMagic || !p->heap) {
            static int reported = 0;
            if (reported < 8) {
                ++reported;
                std::fprintf(stderr, "[heap] pool %08x is broken (magic %08x, heap %08x, grow %u): nothing allocated\n", A(p),
                             u32(p->magic), A(p->heap.get()), u32(p->grow));
            }
            return nullptr;
        }
        u32 elem = p->elem_size;
        W* c = static_cast<W*>(heap_alloc(p->heap, p->align + grow * elem, 8));
        if (!c) return nullptr;
        c[0] = A(p->chunks.get());
        p->chunks = c;
        u32 align = p->align;
        u32 first = A(c) + (rem(align - rem(A(c) + 4, align), align) & ~3u) + 4;
        link_elements(first, grow, elem, A(p->free.get()));
        p->free = word(first);
        e = word(first);
    }
    p->free = word(*e);
    return e;
}

// @gow2 002621c0
void pool_free(Pool* p, void* e) {
    *static_cast<W*>(e) = A(p->free.get());
    p->free = static_cast<W*>(e);
}

// Counted mode: extra chunk = {elements in use, free list, next chunk}, appended at the end of the chain.
// from_top: take the chunk from the top of the heap; min_free: fail rather than leave the heap with less.
// @gow2 00262f24
void* pool_alloc_counted(Pool* p, bool from_top, u32 min_free) {
    p->magic = u32(p->magic) | 1;
    W* c = reinterpret_cast<W*>(p);   // the pool itself or a chunk: [1] is the free list either way
    if (!p->free) {
        W* last = c;
        for (c = p->chunks; c; c = word(c[2])) {
            if (c[1]) goto found;
            last = c;
        }
        u32 grow = p->grow;
        if (!grow) return nullptr;
        u32 elem = p->elem_size;
        u32 bytes = p->align + grow * elem + 8;
        if (min_free && heap_free_bytes(p->heap, nullptr) - bytes < min_free) return nullptr;
        c = static_cast<W*>(from_top ? heap_alloc_top(p->heap, bytes, 8) : heap_alloc(p->heap, bytes, 8));
        if (!c) return nullptr;
        last[2] = A(c);
        u32 align = p->align;
        c[2] = 0;
        c[0] = 0;
        u32 first = A(c) + ((rem(align - rem(A(c) + 0xc, align), align) + 0xc) & ~3u);
        c[1] = first;
        link_elements(first, grow, elem, 0);
    }
found:
    W* e = word(c[1]);
    if (c != reinterpret_cast<W*>(p)) c[0] = u32(c[0]) + 1;
    c[1] = u32(*e);
    return e;
}

// @gow2 0026246c
void pool_free_counted(Pool* p, void* e) {
    u32 a = A(e);
    W* c = reinterpret_cast<W*>(p);
    while (A(c) > a || A(c) + block_size(c) < a) {
        c = word(c[2]);
        if (!c) return;
    }
    *static_cast<W*>(e) = u32(c[1]);
    c[1] = a;
    if (c != reinterpret_cast<W*>(p)) c[0] = u32(c[0]) - 1;
}

// gives back the extra chunks with no element in use (counted mode)
// @gow2 00262b7c
void pool_trim(Pool* p) {
    W* q = reinterpret_cast<W*>(p);
    for (;;) {
        W* c = word(q[2]);
        if (!c) return;
        if (u32(c[0]) == 0) {
            q[2] = u32(c[2]);
            free(c);
        } else {
            q = c;
        }
    }
}

// @gow2 00262ae0
void pool_destroy(Pool* p) {
    for (W* c = p->chunks; c;) {
        W* n = (u32(p->magic) & 1) ? word(c[2]) : word(c[0]);
        free(c);
        c = n;
    }
    p->magic = kPoolDead;
    free(p);
}

// ---- linear allocators

// @gow2 00262ebc
Linear* linear_create(Heap* h, u32 size) {
    auto* l = static_cast<Linear*>(heap_alloc(h, size + 0x10, 8));
    l->magic = kLinearMagic;
    l->heap = h;
    l->cur = A(l) + 0x10;
    l->end = A(l) + size + 0xf;
    return l;
}

}  // namespace gowc::mem
