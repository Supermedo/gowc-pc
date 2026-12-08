// SuperMedo God of War Collection PC - decompiled GOW1 (P22): the pool of 12-byte nodes main's pool setup
// creates next to the general 12-byte pool.
#include "gow1/mem/heap.h"

namespace gowc::mem {

bep<Pool> g_node_pool;   // @gow1 006cffbc @gow2 00821fb8

// @gow1 001bba48 @gow2 002b083c
Pool* node_pool_create(u32 count, u32 grow) { return pool_create(heap_current(), 0xc, count, u16(grow), 8); }

// @gow1 001bbaa4 @gow2 002b0898
void node_pool_init(u32 count, u32 grow) { g_node_pool = node_pool_create(count, grow); }

}  // namespace gowc::mem
