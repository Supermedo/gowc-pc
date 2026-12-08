// SuperMedo God of War Collection PC - decompiled: the memory manager of both games (moved from src/gow1/mem/heap.h).
//
// GOW1 and GOW2 share the heap stack, the heap list and the BP heap; GOW2 rewrote the block format (used bit
// 31, pad << 26), dropped the handle tables and reordered the pools (src/gow2/mem/heap.cpp). Layouts that differ
// are selected with GOWC_GAME (the SDK library, built once, sees the GOW1 layout and only calls functions).
// Shared functions: src/engine/mem/heap.cpp; GOW1 only: src/gow1/mem/heap.cpp; GOW2 only: src/gow2/mem/heap.cpp.
//
// Boundary-tag heaps with a "current heap" stack, relocatable handles, fixed-size pools and linear
// (bump) allocators. One special heap (the "BP" heap, Bluepoint's) hands its interior to a dlmalloc mspace.
//
// Block layout (all words big-endian, sizes in 32-bit words):
//   header  = size | pad << 25 | 0x40000000 (used)      free blocks: header = size, no flags
//   [pad words, the last one repeats the header]          user pointer follows the repeated header
//   footer  = last word of the block, a copy of the header
// Heaps are framed by marker words 0x40000001 so coalescing stops at the ends.
#pragma once
#include "gowc/types.h"

#if defined(GOWC_GAME) && GOWC_GAME == 2
#define GOWC_MEM_GOW2 1
#else
#define GOWC_MEM_GOW2 0
#endif

namespace gowc::mem {

struct Heap;

// free block / free-list node; a Heap is the list sentinel (its +4/+8 are next/prev)
struct FreeBlock {
    be<u32> size;           // words, no flags while free
    bep<FreeBlock> next;
    bep<FreeBlock> prev;
};

struct Heap {
    be<u32> magic;              // 0x00 kHeapMagic, kHeapDead after destroy
    bep<FreeBlock> free_next;   // 0x04
    bep<FreeBlock> free_prev;   // 0x08
    bep<Heap> next;             // 0x0c next heap in g_mem.heaps
    bep<u8> lo;                 // 0x10 lowest address owned (the heap itself)
    bep<be<u32>> first;         // 0x14 low marker word (after the handle table)
    bep<be<u32>> last;          // 0x18 high marker word
#if !GOWC_MEM_GOW2
    bep<be<u32>> handle_chunks; // 0x1c extra handle tables, linked through their first word
    bep<be<u32>> free_handles;  // 0x20 free handle list
    be<u32> handles_per_chunk;  // 0x24
    char name[16];              // 0x28
    be<u32> chunk_link;         // 0x38 link word of the built-in handle table (always 0)
    be<u32> handles[1];         // 0x3c handles_per_chunk entries
#else
    char name[16];              // 0x1c GOW2: no handle tables
    be<u32> first_marker;       // 0x2c
#endif
};
GOWC_OFFSET(Heap, free_next, 0x04);
#if !GOWC_MEM_GOW2
GOWC_OFFSET(Heap, handles_per_chunk, 0x24);
GOWC_OFFSET(Heap, name, 0x28);
GOWC_OFFSET(Heap, handles, 0x3c);
#else
GOWC_OFFSET(Heap, name, 0x1c);
GOWC_OFFSET(Heap, first_marker, 0x2c);
#endif

#if !GOWC_MEM_GOW2
// fixed-size element pool (magic 0x31415927)
struct Pool {
    be<u32> magic;        // 0x00
    bep<Heap> heap;       // 0x04
    be<u32> elem_size;    // 0x08
    be<u16> align;        // 0x0c
    be<u16> grow;         // 0x0e elements added per extra chunk (0 = fixed)
    bep<be<u32>> free;    // 0x10 free element list (linked through the first word)
    bep<be<u32>> chunks;  // 0x14 extra chunks, linked through their first word
};
#else
// fixed-size element pool (GOW2 magic 0x27182818; bit 0 set once pool_alloc_counted used it: then every extra
// chunk counts its elements in use in its first word and the chunks link through their third word)
struct Pool {
    be<u32> magic;        // 0x00
    bep<be<u32>> free;    // 0x04 free element list (linked through the first word)
    bep<be<u32>> chunks;  // 0x08 extra chunks
    bep<Heap> heap;       // 0x0c
    be<u32> elem_size;    // 0x10
    be<u16> align;        // 0x14
    be<u16> grow;         // 0x16 elements added per extra chunk (0 = fixed)
};
GOWC_OFFSET(Pool, heap, 0x0c);
GOWC_OFFSET(Pool, grow, 0x16);
#endif
GOWC_SIZE(Pool, 0x18);

// bump allocator (magic 0x27182818)
struct Linear {
    be<u32> magic;  // 0x00
    bep<Heap> heap; // 0x04
    be<u32> cur;    // 0x08 next free address
    be<u32> end;    // 0x0c last usable address
};
GOWC_SIZE(Linear, 0x10);

constexpr u32 kHeapMagic = 0xc0de1111, kHeapDead = 0x1e73cfbc;
#if !GOWC_MEM_GOW2
constexpr u32 kPoolMagic = 0x31415927, kPoolDead = 0xefec878a;
constexpr u32 kLinearMagic = 0x27182818;
constexpr u32 kUsed = 0x40000000, kMarker = 0x40000001, kSizeMask = 0x1ffffff;
#else
// GOW2 block header: size (26 bits) | pad << 26 (5 bits) | 0x80000000 (used)
constexpr u32 kPoolMagic = 0x27182818, kPoolDead = 0xf9b52818;
constexpr u32 kLinearMagic = 0x31415927;
constexpr u32 kUsed = 0x80000000, kMarker = 0x80000001, kSizeMask = 0x3ffffff;
constexpr u32 kPadShift = 26;
#endif

// globals at 0x69dd54 (GOW1) / 0x7f0328 (GOW2)
struct MemGlobals {
    bep<bep<Heap>> stack;     // 0x00 -> stack_storage
    be<s32> sp;               // 0x04 top index; stack grows down from sp_empty
    be<s32> sp_empty;         // 0x08
    bep<Heap> heaps;          // 0x0c all live heaps
    bep<void> scratch;        // 0x10 0x4000-byte block from the C heap
    bep<Heap> stack_storage[0x80];
};
extern MemGlobals g_mem;
extern bep<Heap> g_root_heap;   // 0x69df68: the "Root" heap, the default for most allocations
extern be<u32> g_bp_mspace;     // 0x52b260

// the boot-time heap layout (0x699500 GOW1, 0x7efb80 GOW2)
struct HeapSetup {
    bep<void> boot_args;            // 0x00 never set in this build (main hands it to the media check)
    bep<Pool> pool_12;              // 0x04 12-byte elements, 0x1000 of them
    be<u32> small_pool_count;       // 0x08 12
    be<u32> small_pool_first;       // 0x0c 0x1000 elements in the first, halving each step
    bep<bep<Pool>> small_pools;     // 0x10 elements of 0x10, 0x14, ... bytes
    be<u32> tiny_pool_count;        // 0x14 7
    be<u32> tiny_pool_first;        // 0x18 0x100
    bep<bep<Pool>> tiny_pools;      // 0x1c
    bep<u8> root_base;              // 0x20 one C-heap block holds Root, BP and Debug
    bep<u8> root_end;               // 0x24
    bep<Heap> root;                 // 0x28
    bep<Heap> bp;                   // 0x2c the heap whose interior is a dlmalloc mspace (Bluepoint's)
    bep<Heap> debug;                // 0x30
};
GOWC_OFFSET(HeapSetup, bp, 0x2c);
extern HeapSetup g_heaps;

// sizes of the boot heaps (initialized data at 0x52b254)
extern be<u32> g_root_size, g_debug_size, g_bp_size;

void setup_static_init();       // 0x166548 (priority 101: before every other static initializer)
void setup_static_init_late();  // 0x166538
void setup_pools();             // 0x166554 (main)
void set_boot_args(void* p);    // 0x1663d4

void init();                                            // 0x16d100
#if !GOWC_MEM_GOW2
Heap* heap_create(void* mem, u32 size, const char* name, u32 handles);   // 0x16da04
#else
// GOW2 0x263484: the boot passes two more words (0, 0 / 0x800000 for Debug) that it never reads
Heap* heap_create(void* mem, u32 size, const char* name, u32 unused4, u32 unused5);
#endif
void heap_destroy(Heap* h);                             // 0x16dd30
Heap* heap_current();                                   // 0x16c94c
void heap_push(Heap* h);                                // 0x16ce3c
Heap* heap_pop();                                       // 0x16ce64
Heap* heap_set_current(Heap* h);                        // 0x16dc98
bool is_bp_heap(const Heap* h);                         // 0x16c884
Heap* heap_of(u32 addr);                                // 0x16cb18 / 0x16cb60

void* heap_alloc(Heap* h, u32 size, u32 align);         // 0x16d440
void* heap_alloc_top(Heap* h, u32 size, u32 align);     // 0x16ce9c
void free(void* p);                                     // 0x16d174
void free_checked(void* p);                             // 0x16d3e4 / 0x16d3f8 (ignore null)
void* alloc(u32 size);                                  // 0x16d964 and its copies
void* alloc_aligned(u32 size, u32 align);               // 0x16df9c
u32 block_size(const void* p);                          // 0x16ca08 usable bytes
u32 heap_free_bytes(Heap* h, s32* blocks);              // 0x16dbf0
u32 heap_largest_free(Heap* h, u32 align);              // 0x16cd6c
u32 heap_used_blocks(Heap* h);                          // 0x16cba8
u32 used_blocks_all();                                  // 0x16cc30
void heap_check(Heap* h);                               // 0x16cc90
void check_all();                                       // 0x16cd20

be<u32>* handle_new(void* p);                           // 0x16c908
be<u32>* alloc_handle(Heap* h, u32 size, u32 align);    // 0x16d64c
void handle_free(be<u32>* handle);                      // 0x16d310
u32 handle_size(const be<u32>* handle);                 // 0x16caf0
void handle_toggle_lock(be<u32>* handle);               // 0x16c980 / 0x16c9c4
void heap_add_handles();                                // 0x16de10

Pool* pool_create(Heap* h, u32 elem_size, u32 count, u16 grow, u32 align);   // 0x16d80c
extern bep<Pool> g_node_pool;                           // 0x6cffbc 12-byte nodes
void node_pool_init(u32 count, u32 grow);               // 0x1bbaa4
void* pool_alloc(Pool* p);                              // 0x16d6e0
Pool* node_pool_create(u32 count, u32 grow);            // 0x1bba48 12-byte nodes on the current heap
void pool_free(Pool* p, void* e);                       // 0x16c8ac
bool pool_owns(Pool* p, const void* e);                 // 0x16ca2c
void pool_destroy(Pool* p);                             // 0x16d36c

Linear* linear_create(Heap* h, u32 size);               // 0x16d678
void* linear_alloc(Linear* l, u32 size, u32 align);     // 0x16c8bc

#if GOWC_MEM_GOW2
// GOW2 only: pools whose extra chunks count their elements in use, so empty chunks can be given back
void* pool_alloc_counted(Pool* p, bool from_top, u32 min_free);   // 0x262f24
void pool_free_counted(Pool* p, void* e);                         // 0x26246c
void pool_trim(Pool* p);                                          // 0x262b7c
#endif

}  // namespace gowc::mem
