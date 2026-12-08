// SuperMedo God of War Collection PC - decompiled: the memory manager code GOW1 and GOW2 share (see heap.h):
// the heap stack, the heap list, the BP heap test and the bump allocator. Moved verbatim from
// src/gow1/mem/heap.cpp and src/gow1/mem/setup.cpp.
#include "engine/mem/heap.h"

#include "sdk/libc.h"
#include "sdk/mspace.h"

namespace gowc::mem {

MemGlobals g_mem;        // @gow1 0069dd54 @gow2 007f0328
bep<Heap> g_root_heap;   // @gow1 0069df68 @gow2 007f053c
be<u32> g_bp_mspace;     // @gow1 0052b260 @gow2 0056b8e8
HeapSetup g_heaps;               // @gow1 00699500

namespace {

inline u32 A(const void* p) { return addr_of(p); }
// PPC divwu by zero leaves a quotient the code then multiplies back; the games never pass align 0, but
// keep the remainder well defined
inline u32 rem(u32 a, u32 b) { return b ? a % b : a; }

inline bool stack_empty() { return s32(g_mem.sp) == s32(g_mem.sp_empty); }
inline Heap* stack_top() { return g_mem.stack.get()[s32(g_mem.sp)]; }

}  // namespace

// @gow1 001663d4 @gow2 00428c2c @gow2 0025c100
void set_boot_args(void* p) { g_heaps.boot_args = p; }

// @gow1 0016d100 @gow2 002628d0
void init() {
    g_mem.scratch = sdk::malloc(0x4000);
    g_mem.sp = 0x80;
    g_mem.stack = g_mem.stack_storage;
    g_mem.sp_empty = 0x80;
}

// @gow1 0016c884 @gow2 00262198
bool is_bp_heap(const Heap* h) { return A(h) == u32(g_heaps.bp.addr); }

// @gow1 0016c94c @gow2 00262414
Heap* heap_current() { return stack_empty() ? nullptr : stack_top(); }

// @gow1 0016ce3c @gow2 00262870
void heap_push(Heap* h) {
    g_mem.sp = s32(g_mem.sp) - 1;
    g_mem.stack.get()[s32(g_mem.sp)] = h;
}

// @gow1 0016ce64 @gow2 00262898
Heap* heap_pop() {
    Heap* h = stack_top();
    g_mem.sp = s32(g_mem.sp) + 1;
    return h;
}

// Replace the current heap with h (h == null: just pop). Returns the previous current heap.
// @gow1 0016dc98 @gow2 00263604
Heap* heap_set_current(Heap* h) {
    bool nonempty = !stack_empty();
    Heap* old = nonempty ? stack_top() : nullptr;
    if (!h) {
        if (nonempty) {
            g_mem.sp = s32(g_mem.sp) + 1;
            return old;
        }
    } else if (nonempty) {
        g_mem.sp = s32(g_mem.sp) + 1;
    }
    heap_push(h);
    return old;
}

// @gow1 0016cb18 @gow2 002624fc  @gow1 0016cb60
Heap* heap_of(u32 addr) {
    for (Heap* h = g_mem.heaps; h; h = h->next)
        if (addr >= u32(h->lo.addr) && addr <= u32(h->last.addr)) return h;
    return nullptr;
}

// @gow1 0016dd30 @gow2 0026369c
void heap_destroy(Heap* h) {
    if (is_bp_heap(h)) {   // @gow1-inline 0016d99c @gow2-inline 0026341c
        sdk::mspace_destroy(g_bp_mspace);
        g_bp_mspace = 0xffffffff;
    }
    if (h == heap_current()) heap_set_current(h->next);
    if (g_mem.heaps.get() == h) {
        g_mem.heaps = h->next;
    } else {
        Heap* p = g_mem.heaps;
        while (p->next.get() != h) {
            p = p->next;
            if (!p) return;
        }
        p->next = h->next;
    }
    h->magic = kHeapDead;
}

// @gow1 0016c8bc @gow2 002621d0
void* linear_alloc(Linear* l, u32 size, u32 align) {
    u32 cur = l->cur;
    u32 r = rem(cur, align);
    if (r) cur += align - r;
    if (cur + size > u32(l->end)) return nullptr;
    l->cur = cur + size;
    return ptr(cur);
}

// ---- moved after GOW2 got its own free / heap_alloc / heap_used_blocks / heap_check (src/gow2/mem/heap.cpp)

// @gow1 0016d3e4 @gow2 00262bf0  @gow1 0016d3f8 @gow2 00262c04
void free_checked(void* p) {
    if (p) free(p);
}

// operator new / malloc style entry points: current heap, 8-byte aligned
// @gow1 0016d964 @gow2 002633e4  @gow1 0016df2c @gow2 002637b4 @gow2 0026377c  @gow1 0016df64 @gow2 002637ec  @gow1 0016dfe4
void* alloc(u32 size) { return heap_alloc(heap_current(), size, 8); }

// @gow1 0016df9c @gow2 00263824
void* alloc_aligned(u32 size, u32 align) { return heap_alloc(heap_current(), size, (align + 3) & ~3u); }

// @gow1 0016cc30 @gow2 00262664
u32 used_blocks_all() {
    u32 n = 0;
    for (Heap* h = g_mem.heaps; h; h = h->next) n += heap_used_blocks(h);
    return n;
}

// @gow1 0016cd20 @gow2 00262754
void check_all() {
    for (Heap* h = g_mem.heaps; h; h = h->next) heap_check(h);
}

}  // namespace gowc::mem
