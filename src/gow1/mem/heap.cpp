// SuperMedo God of War Collection PC - decompiled: the game's memory manager (see heap.h).
#include "gow1/mem/heap.h"

#include <cstring>

#include "sdk/libc.h"
#include "sdk/mspace.h"

namespace gowc::mem {


namespace {

using W = be<u32>;   // a heap word

inline W* word(u32 addr) { return ptr<W>(addr); }
inline u32 A(const void* p) { return addr_of(p); }
// PPC divwu by zero leaves a quotient the code then multiplies back; the games never pass align 0, but
// keep the remainder well defined
inline u32 rem(u32 a, u32 b) { return b ? a % b : a; }

inline bool stack_empty() { return s32(g_mem.sp) == s32(g_mem.sp_empty); }
inline Heap* stack_top() { return g_mem.stack.get()[s32(g_mem.sp)]; }

void unlink(FreeBlock* b) {
    FreeBlock* prev = b->prev;
    FreeBlock* next = b->next;
    prev->next = next;
    next->prev = prev;
}

}  // namespace

// @gow1 0016da04
Heap* heap_create(void* mem, u32 size, const char* name, u32 handles) {
    if (heap_watch_on()) heap_watch_claim(addr_of(mem), addr_of(mem) + size, "heap_create");   // port debug aid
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
    h->lo = reinterpret_cast<u8*>(h);
    h->handles_per_chunk = handles;
    h->handle_chunks = &h->chunk_link;
    h->chunk_link = 0;
    h->free_handles = &h->handles[0];
    W* hs = &h->handles[0];
    for (u32 i = 0; i + 1 < handles; i++) hs[i] = A(&hs[i + 1]);
    hs[handles - 1] = 0;

    W* first = hs + handles;
    h->first = first;
    *first = kMarker;
    *h->last.get() = kMarker;
    auto* blk = reinterpret_cast<FreeBlock*>(first + 1);
    h->free_next = blk;
    h->free_prev = blk;
    u32 n = (A(h->last.get()) - A(blk)) >> 2;
    blk->size = n;
    reinterpret_cast<W*>(blk)[n - 1] = n;
    blk->next = reinterpret_cast<FreeBlock*>(h);
    blk->prev = reinterpret_cast<FreeBlock*>(h);

    // the new heap becomes the current one (replacing the top of the stack)
    s32 sp = g_mem.sp;
    if (s32(g_mem.sp_empty) != sp) sp++;
    g_mem.sp = sp - 1;
    g_mem.stack.get()[sp - 1] = h;

    if (std::strcmp(name, "BP") == 0) {
        u32 lo = A(h->first.get()) + 0x1000;
        u32 hi = A(h->last.get()) - 0x1000;
        g_bp_mspace = sdk::mspace_create(ptr(lo), hi - lo);   // @gow1-inline 0016d9d8 @gow2-twin 00263458
    }
    return h;
}

// First fit, lowest address. Splits the front of the block.
// @gow1 0016d440
void* heap_alloc(Heap* h, u32 size, u32 align) {
    if (is_bp_heap(h)) {
        void* p = sdk::mspace_memalign(g_bp_mspace, align, size);   // @gow1-inline 0016d40c @gow2-twin 00262c18
        if (bp_watch_on()) bp_watch_alloc(p, size);   // port debug aid (GOWC_BPLOG)
        return p;
    }
    u32 nw = ((size + 3) >> 2) + 2;
    if (nw < 4) nw = 4;
    auto* sentinel = reinterpret_cast<FreeBlock*>(h);
    for (FreeBlock* b = h->free_next; b != sentinel; b = b->next) {
        W* w = reinterpret_cast<W*>(b);
        u32 bsz = b->size & kSizeMask;
        if (nw > bsz) continue;
        u32 pad = 0;
        if (align > 4) {
            pad = rem(A(b) + 4, align);
            if (pad) pad = (align - pad) >> 2;
        }
        u32 need = nw + pad;
        if (need > bsz) continue;
        u32 hdr;
        if (bsz - need < 4) {   // take the whole block
            unlink(b);
            hdr = bsz | pad << 25 | kUsed;
            w[bsz - 1] = hdr;
        } else {                // split; the remainder takes the block's place in the free list
            auto* r = reinterpret_cast<FreeBlock*>(w + need);
            u32 rsz = bsz - need;
            FreeBlock* prev = b->prev;
            FreeBlock* next = b->next;
            prev->next = r;
            next->prev = r;
            r->next = next;
            r->prev = prev;
            hdr = need | pad << 25 | kUsed;
            w[need - 1] = hdr;
            r->size = rsz;
            reinterpret_cast<W*>(r)[rsz - 1] = rsz;
        }
        w[0] = hdr;
        w[pad] = hdr;
        if (heap_watch_on()) heap_watch_alloc(w + pad + 1, size);   // port debug aid
        return w + pad + 1;
    }
    return nullptr;
}

// Highest-addressed free block that fits; allocates from its top end.
// @gow1 0016ce9c
void* heap_alloc_top(Heap* h, u32 size, u32 align) {
    u32 nw = ((size + 3) >> 2) + 2;
    if (nw < 4) nw = 4;
    auto* sentinel = reinterpret_cast<FreeBlock*>(h);
    // extra words so that the user pointer of a block starting at s - 4*extra is aligned
    auto extra_words = [align](u32 s) -> u32 {
        if (align < 5 || rem(s + 4, align) == 0) return 0;
        u32 n = 0, t;
        do {
            n++;
            t = s;
            s -= 4;
        } while (rem(t, align) != 0);
        return n;
    };
    FreeBlock* best = nullptr;
    u32 bsz = 0;
    if (h->free_next.get() != sentinel) {
        for (FreeBlock* b = h->free_next; b != sentinel; b = b->next) {
            u32 s = b->size & kSizeMask;
            if (nw > s) continue;
            u32 extra = extra_words(A(b) + s * 4 - nw * 4);
            if (nw + extra <= s && A(best) < A(b)) best = b;
        }
        bsz = best ? (best->size & kSizeMask) : 0;
    }
    if (nw > bsz) return nullptr;
    W* w = reinterpret_cast<W*>(best);
    if (align > 4) nw += extra_words(A(best) + bsz * 4 - nw * 4);
    u32 left = bsz - nw;
    if (left > 3) {   // the low part stays free in place, the top becomes the allocation
        W* a = w + left;
        u32 hdr = nw | kUsed;
        w[0] = left;
        w[left - 1] = left;
        a[0] = hdr;
        a[nw - 1] = hdr;
        if (heap_watch_on()) heap_watch_alloc(a + 1, size);   // port debug aid
        return a + 1;
    }
    u32 padw = 0, pad_hdr = kUsed;
    if (rem(A(w) + 4, align) != 0) {
        u32 t, q = A(w) + 8;
        do {
            padw++;
            t = q;
            q += 4;
        } while (rem(t, align) != 0);
        pad_hdr = padw << 25 | kUsed;
    }
    unlink(best);
    u32 hdr = bsz | pad_hdr;
    w[0] = hdr;
    w[padw] = hdr;
    w[bsz - 1] = hdr;
    if (heap_watch_on()) heap_watch_alloc(w + padw + 1, size);   // port debug aid
    return w + padw + 1;
}

// @gow1 0016d174  (also the thunks 0016d368 0016d3dc 0016d3e0)
void free(void* p) {
    Heap* h = heap_of(A(p));
    if (is_bp_heap(h)) {   // @gow1-inline 0016d144 @gow2-twin 00262914
        if (bp_watch_on()) bp_watch_free(p);   // port debug aid (GOWC_BPLOG)
        sdk::mspace_free(g_bp_mspace, p);
        return;
    }
    if (heap_watch_on()) heap_watch_free(p);   // port debug aid
    W* up = static_cast<W*>(p);
    u32 hdr = up[-1];
    u32 size = hdr & kSizeMask;
    W* blk = up - 1 - ((hdr >> 25) & 0x1f);
    W* next = blk + size;
    u32 pf = blk[-1];
    if ((pf & 0xc0000000) == 0) {   // merge with the free block below
        W* pb = blk - (pf & kSizeMask);
        size += pf & kSizeMask;
        unlink(reinterpret_cast<FreeBlock*>(pb));
        blk = pb;
    }
    u32 nh = *next;
    if ((nh & 0xc0000000) == 0) {   // merge with the free block above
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

// @gow1 0016ca08
u32 block_size(const void* p) {
    u32 hdr = static_cast<const W*>(p)[-1];
    return ((hdr & kSizeMask) - ((hdr >> 25) & 0x1f) - 2) << 2;
}

// @gow1 0016dbf0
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

// @gow1 0016cd6c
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

// @gow1 0016cba8
u32 heap_used_blocks(Heap* h) {
    if (!h) h = heap_current();
    u32 n = 0;
    W* w = h->first.get() + 1;
    do {
        u32 hdr = *w;
        w += hdr & kSizeMask;
        n += (hdr & 0xc0000000) != 0;
    } while (u32(*w) != kMarker);
    return n;
}

// Debug walk of the free list and the blocks (its checks were compiled out on PS3).
// @gow1 0016cc90
void heap_check(Heap* h) {
    Heap* sentinel = h;
    if (!h) h = sentinel = heap_current();
    for (FreeBlock* b = h->free_next; b != reinterpret_cast<FreeBlock*>(sentinel); b = b->next) {
    }
    W* w = h->first.get() + 1;
    do w += u32(*w) & kSizeMask;
    while (u32(*w) != kMarker);
}

// ---- handles: a handle is a word in a heap's handle table holding the block's address

// @gow1 0016c908
be<u32>* handle_new(void* p) {
    if (!p) return nullptr;
    Heap* cur = stack_top();
    W* hd = cur->free_handles;
    cur->free_handles = word(*hd);
    *hd = A(p);
    return hd;
}

// @gow1 0016d64c @gow2-open 000c9e9c @gow2-open 00232d94
be<u32>* alloc_handle(Heap* h, u32 size, u32 align) { return handle_new(heap_alloc(h, size, align)); }

// @gow1 0016d310
void handle_free(be<u32>* hd) {
    free(ptr(*hd));
    Heap* h = heap_of(A(hd));
    *hd = A(h->free_handles.get());
    h->free_handles = hd;
}

// @gow1 0016caf0
u32 handle_size(const be<u32>* hd) { return block_size(ptr(*hd)); }

// Flips the two top header bits (lock) in the header copies. The footer/pad copies are addressed from
// the user header, which is only right for unpadded blocks; kept as the game does it.
// @gow1 0016c980  @gow1 0016c9c4
void handle_toggle_lock(be<u32>* hd) {
    W* uh = word(u32(*hd) - 4);
    u32 hdr = *uh;
    u32 v = hdr ^ 0xc0000000;
    uh[(hdr & kSizeMask) - 1] = v;
    uh[(hdr >> 25) & 0x1f] = v;
    *uh = v;
}

// @gow1 0016de10
void heap_add_handles() {
    u32 n = stack_top()->handles_per_chunk;
    W* chunk = static_cast<W*>(heap_alloc(heap_current(), n * 4 + 4, 8));
    chunk[0] = A(stack_top()->handle_chunks.get());
    stack_top()->handle_chunks = chunk;
    W* hs = chunk + 1;
    for (u32 i = 0; i + 1 < n; i++) hs[i] = A(&hs[i + 1]);
    hs[n - 1] = A(stack_top()->free_handles.get());
    stack_top()->free_handles = hs;
}

// ---- pools

static W* link_elements(u32 first, u32 count, u32 elem_size, u32 tail) {
    u32 stride = elem_size & ~3u;
    for (u32 i = 0; i + 1 < count; i++) *word(first + i * stride) = first + (i + 1) * stride;
    W* last = word(first + stride * (count - 1));
    *last = tail;
    return last;
}

// @gow1 0016d80c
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

// @gow1 0016d6e0
void* pool_alloc(Pool* p) {
    W* e = p->free;
    if (!e) {
        u32 grow = p->grow;
        if (!grow) return nullptr;
        u32 elem = p->elem_size, align = p->align;
        W* c = static_cast<W*>(heap_alloc(p->heap, align + grow * elem, 8));
        if (!c) return nullptr;
        c[0] = A(p->chunks.get());
        p->chunks = c;
        u32 first = A(c) + (rem(align - rem(A(c) + 4, align), align) & ~3u) + 4;
        link_elements(first, grow, elem, A(p->free.get()));
        p->free = word(first);
        e = word(first);
    }
    p->free = word(*e);
    return e;
}

// @gow1 0016c8ac
void pool_free(Pool* p, void* e) {
    *static_cast<W*>(e) = A(p->free.get());
    p->free = static_cast<W*>(e);
}

// @gow1 0016ca2c
bool pool_owns(Pool* p, const void* e) {
    u32 a = A(e);
    if (a >= A(p) && a <= A(p) + block_size(p)) return true;
    for (W* c = p->chunks; c; c = word(*c))
        if (A(c) <= a && a < A(c) + block_size(c)) return true;
    return false;
}

// @gow1 0016d36c
void pool_destroy(Pool* p) {
    for (W* c = p->chunks; c;) {
        W* n = word(*c);
        free(c);
        c = n;
    }
    p->magic = kPoolDead;
    free(p);
}

// ---- linear allocators

// @gow1 0016d678
Linear* linear_create(Heap* h, u32 size) {
    auto* l = static_cast<Linear*>(heap_alloc(h, size + 0x10, 8));
    l->magic = kLinearMagic;
    l->heap = h;
    l->cur = A(l) + 0x10;
    l->end = A(l) + size + 0xf;
    return l;
}

}  // namespace gowc::mem
