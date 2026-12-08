// SuperMedo God of War Collection PC - SDK replacement: memory spaces (the PS3 libc's dlmalloc mspaces).
// An mspace manages a caller-provided range inside the arena; its handle is the 32-bit address of its
// control block (placed at the start of the range, as dlmalloc does).
#pragma once
#include "gowc/types.h"

namespace gowc::sdk {

u32 mspace_create(void* base, u32 size);              // create_mspace_with_base
void mspace_destroy(u32 msp);                         // destroy_mspace
void* mspace_malloc(u32 msp, u32 size);
void* mspace_memalign(u32 msp, u32 align, u32 size);
void* mspace_calloc(u32 msp, u32 n, u32 size);
void* mspace_realloc(u32 msp, void* p, u32 size);
void mspace_free(u32 msp, void* p);
u32 mspace_usable_size(const void* p);

// port debug aid (not PS3 code): walk the chunks in address order; fn gets the payload address, the payload
// size and whether the chunk is in use. Totals: free bytes, the largest free payload, used bytes, counts.
struct MspaceStats {
    u32 free_bytes, largest_free, used_bytes, free_chunks, used_chunks, total;
};
void mspace_stats(u32 msp, MspaceStats* out);
void mspace_walk(u32 msp, void (*fn)(void* ctx, u32 user, u32 size, bool used), void* ctx);

}  // namespace gowc::sdk
