// SuperMedo God of War Collection PC - decompiled GOW1: boot-time heap layout and the small-object pools.
#include "gow1/mem/heap.h"
#include "sdk/libc.h"

// not decompiled yet

namespace gowc::mem {

be<u32> g_root_size = 0x3000000;    // @gow1 0052b254  48 MB
be<u32> g_debug_size = 0x1000000;   // @gow1 0052b258  16 MB
be<u32> g_bp_size = 0x3c00000;      // @gow1 0052b25c  60 MB

// __static_initialization_and_destruction(1, 101): runs before every other static initializer, so the
// heaps exist when the other files' globals are constructed.
// @gow1-inline 001663e0
// @gow1 00166548 @gow2-open 0025c280
void setup_static_init() {
    u32 root_size = g_root_size;
    init();
    u8* base = static_cast<u8*>(sdk::malloc(root_size + g_debug_size + g_bp_size));
    g_heaps.root_base = base;
    g_heaps.root_end = base + root_size;
    g_heaps.root = heap_create(base, root_size, "Root", 0x40);
    g_root_heap = g_heaps.root;
    Heap* cur = heap_current();
    g_heaps.bp = heap_create(g_heaps.root_end, g_bp_size, "BP", 0x40);
    heap_set_current(cur);
    g_heaps.debug = heap_create(g_heaps.root_end.get() + g_bp_size, g_debug_size, "Debug", 0x40);
    heap_set_current(cur);
}

// __static_initialization_and_destruction(1, 0xffff)
// @gow1 00166538 @gow2-open 0025c270
void setup_static_init_late() {
    g_heaps.tiny_pools = nullptr;
    g_heaps.pool_12 = nullptr;
    g_heaps.small_pools = nullptr;
}

// @gow1 00166554
void setup_pools() {
    g_heaps.pool_12 = pool_create(heap_current(), 0xc, 0x1000, 0, 8);
    node_pool_init(0x80, 0x80);

    g_heaps.small_pool_first = 0x1000;
    g_heaps.small_pool_count = 12;
    g_heaps.small_pools = static_cast<bep<Pool>*>(heap_alloc(heap_current(), 12 * 4, 8));
    u32 count = g_heaps.small_pool_first;
    for (u32 i = 0; i < g_heaps.small_pool_count; ++i) {
        g_heaps.small_pools.get()[i] = pool_create(heap_current(), i * 4 + 0x10, count, 0, 8);
        count >>= 1;
    }

    g_heaps.tiny_pool_first = 0x100;
    g_heaps.tiny_pool_count = 7;
    g_heaps.tiny_pools = static_cast<bep<Pool>*>(heap_alloc(heap_current(), 7 * 4, 8));
    count = g_heaps.tiny_pool_first;
    for (u32 i = 0; i < g_heaps.tiny_pool_count; ++i) {
        g_heaps.tiny_pools.get()[i] = pool_create(heap_current(), i * 4 + 0x10, count, 0, 8);
        count >>= 1;
    }
}

}  // namespace gowc::mem
