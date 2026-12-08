// SuperMedo God of War Collection PC - decompiled GOW1: the video-memory heaps (0x78 bytes each). The renderer
// makes two: main memory mapped for the RSX (location 1) and local video memory (location 0). Free space is
// kept as nodes (16 bytes) in 29 free lists, one per power of two of the node size; allocations are
// blocks (12 bytes) from a fixed table.
#pragma once
#include "gowc/types.h"

namespace gowc::render {

struct GcmHeapNode {
    be<u16> phys_next, phys_prev;   // 0x00 the neighbours above / below in address order (0xffff: none)
    be<u16> free_next, free_prev;   // 0x04 links in the size class's free list
    be<u32> size;                   // 0x08
    be<u32> offset_flags;           // 0x0c offset from the heap base; bit 1: allocated
};
static_assert(sizeof(GcmHeapNode) == 16);

// an allocation: what the heap's alloc returns
struct GcmHeapBlock {
    bep<u8> address;                // 0x00
    be<u32> location;               // 0x04 the heap's
    be<u16> node;                   // 0x08 the node it occupies
    be<u16> _0a;
};
static_assert(sizeof(GcmHeapBlock) == 12);

struct GcmHeap {
    bep<u8> base;                   // 0x00
    be<u32> size;                   // 0x04
    be<u32> frame;                  // 0x08 the frame counter pending frees are timed by
    be<u32> location;               // 0x0c CELL_GCM_LOCATION_LOCAL 0 / MAIN 1
    be<u32> max_blocks;             // 0x10
    be<u32> blocks_used;            // 0x14
    bep<be<u16>> free_blocks;       // 0x18 indices of unused blocks
    bep<GcmHeapBlock> blocks;       // 0x1c
    be<u32> max_nodes;              // 0x20 2 * max_blocks + 1
    be<u32> nodes_used;             // 0x24
    bep<be<u16>> free_nodes;        // 0x28 indices of unused nodes
    bep<GcmHeapNode> nodes;         // 0x2c
    be<u16> first_node;             // 0x30 the node at the lowest address
    be<u16> free_lists[29];         // 0x32 heads of the lists of size classes 2..30 (0xffff: empty)
    be<u32> pending_count;          // 0x6c
    bep<u8> pending;                // 0x70 max_blocks entries of 8 bytes (+4: the node)
    be<u32> allocated;              // 0x74 bytes
};
GOWC_SIZE(GcmHeap, 0x78);

struct GcmHeapStats {
    be<u32> allocated;       // 0x00 bytes
    be<u32> pending_free;    // 0x04 bytes in blocks freed but not released yet
    be<u32> total;           // 0x08 bytes
    be<u32> blocks_used;     // 0x0c
    be<u32> pending_blocks;  // 0x10
    be<u32> max_blocks;      // 0x14
};

void gcm_heap_construct(GcmHeap* h, void* base, u32 size, u32 max_blocks, u32 location);   // 0x225c54
GcmHeapBlock* gcm_heap_alloc(GcmHeap* h, u32 size, u32 align);   // 0x2251d4 (null when full)
// frees a block once `delay` more frames have passed (its node goes on the pending list)
void gcm_heap_free_deferred(GcmHeap* h, GcmHeapBlock* b, u32 delay);   // 0x224838
void gcm_heap_stats(GcmHeap* h, GcmHeapStats* s);                // 0x2248e8
// a node back to free space, merged with free neighbours
void gcm_heap_release_node(GcmHeap* h, u16 node);                // 0x2256dc
// the next frame: the pending frees due now are released
void gcm_heap_end_frame(GcmHeap* h);                             // 0x225b14
void gcm_heap_free(GcmHeap* h, GcmHeapBlock* b);                 // 0x225bf8 (released at once)
void gcm_heap_destruct(GcmHeap* h);                              // 0x224970
bool gcm_heap_owns_block(const GcmHeap* h, const GcmHeapBlock* b);   // 0x2248b4
void gcm_heap_unlink_free(GcmHeap* h, GcmHeapNode* n);           // 0x224a38
void gcm_heap_push_free(GcmHeap* h, GcmHeapNode* n);             // 0x224bc8

}  // namespace gowc::render
