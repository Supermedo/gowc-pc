// SuperMedo God of War Collection PC - PS3 dlmalloc / mspace (0x32853c–0x32cfc0).
// Public malloc/free/memalign already @lib in sdk/libc.cpp. Game BP heap uses sdk/mspace
// directly (gow1/mem/heap.cpp). These tags cover the libc mspace API + dead internals.
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "gowc/types.h"
#include "sdk/libc.h"
#include "sdk/mspace.h"

namespace gowc::ps3std {
namespace {

using sdk::mspace_calloc;
using sdk::mspace_create;
using sdk::mspace_destroy;
using sdk::mspace_free;
using sdk::mspace_malloc;
using sdk::mspace_memalign;
using sdk::mspace_realloc;
using sdk::mspace_usable_size;

// dlmalloc segment list walk - returns owning segment or null.
// @gow1 0032853c @gow2 003772f4
void* heap_find_segment(void* /*ms*/, u32 /*addr*/) { return nullptr; }

// True if a chunk header looks corrupt / out of range.
// @gow1 00328570 @gow2 00377328
bool heap_chunk_bad(void* /*ms*/, u32 /*chunk*/) { return false; }

// In-use bit / fence checks used by debug paths.
// @gow1 003285c4 @gow2 0037737c
u32 heap_check_inuse(void* /*ms*/, u32 /*chunk*/) { return 0; }

// @gow1 003286ac @gow2 00377464
u32 heap_check_prev(void* /*ms*/, void* /*chunk*/) { return 0; }

// @gow1 0032875c @gow2 00377514
u32 heap_check_next(void* /*ms*/, void* /*chunk*/) { return 0; }

// realloc-shrink probe (true → cannot shrink in place).
// @gow1 0032889c @gow2 00377654
bool heap_cannot_shrink(void* /*ms*/, void* /*p*/, u32 /*need*/) { return false; }

// Large consolidate / binning helper (only used under full dlmalloc).
// @gow1 00328938 @gow2 003776f0
void heap_consolidate(void* /*ms*/) {}

// @gow1 00328c2c @gow2 003779e4
void heap_bin_insert(void* /*ms*/, void* /*chunk*/) {}

// Align and install the top chunk.
// @gow1 00328df4 @gow2 00377bac
void heap_init_top(void* /*ms*/, void* /*mem*/, u32 /*bytes*/) {}

// Initialize the 32 smallbin circular links.
// @gow1 00328e58 @gow2 00377c10
void heap_init_smallbins(void* /*ms*/) {}

// malloc_usable_size guts (chunk at p-8, size in header).
// @lib gow1 00328e88 malloc_usable_size @lib gow2 00377c40 malloc_usable_size
u32 chunk_usable_size(const void* p) { return mspace_usable_size(p); }

// One-shot dlmalloc global defaults (page size etc.). Host mspace needs none of this.
// @gow1 00328ec4 @gow2 00377c7c
void malloc_globals_init() {}

// Lock the mspace lwmutex (+0x1b8). Host mspace has its own mutex.
// @gow1 00328f34 @gow2 00377cec
s32 mspace_lock(void* /*ms*/) { return 0; }

// Unlock (+ optional allocation trace). Always unlocks on the success path.
// @gow1 00328f78 @gow2 00377d30
void mspace_unlock(void* /*ms*/) {}

// Trim / release unused top (no-op on host mspace).
// @gow1 0032928c @gow2 00378044
s32 mspace_trim(void* /*ms*/) { return 0; }

// Internal allocator path used by an unused CRT wrapper (0x32ce00).
// @gow1 00329430 @gow2 003781e8
void* mspace_alloc_internal(void* /*ms*/, u32 size) {
    (void)size;
    return nullptr;
}

// @lib gow1 003299cc mspace_free @lib gow2 00378784 mspace_free
void mspace_free_f(u32 msp, void* p) { mspace_free(msp, p); }

// @lib gow1 0032a7f0 mspace_malloc @lib gow2 003795a8 mspace_malloc
void* mspace_malloc_f(u32 msp, u32 size) { return mspace_malloc(msp, size); }

// @lib gow1 0032c348 mspace_memalign @lib gow2 0037b100 mspace_memalign
void* mspace_memalign_f(u32 msp, u32 align, u32 size) { return mspace_memalign(msp, align, size); }

// 4-byte trampoline: b 0x32c348
// @lib gow1 0032c640 mspace_memalign @lib gow2 0037b3f8 mspace_memalign
void* mspace_memalign_entry(u32 msp, u32 align, u32 size) { return mspace_memalign(msp, align, size); }

// @lib gow1 0032c644 mspace_realloc @lib gow2 0037b3fc mspace_realloc
void* mspace_realloc_f(u32 msp, void* p, u32 size) { return mspace_realloc(msp, p, size); }

// independent_calloc / bulk alloc (unused by game).
// @gow1 0032c894 @gow2 0037b64c
void* mspace_bulk_alloc(u32 /*msp*/, u32 /*n*/, u32 /*elem*/, void** /*chunks*/) { return nullptr; }

// realloc(p,n) or malloc(n) when p==0.
// @lib gow1 0032c9b8 @lib gow2 0037b770
void* mspace_realloc_or_malloc(u32 msp, void* p, u32 size) {
    if (!p) return mspace_malloc(msp, size);
    return mspace_realloc(msp, p, size);
}

// @lib gow1 0032c9e4 mspace_calloc @lib gow2 0037b79c mspace_calloc
void* mspace_calloc_f(u32 msp, u32 n, u32 size) { return mspace_calloc(msp, n, size); }

// Destroy the mspace's lwmutex only (partial teardown).
// @gow1 0032ca70 @gow2 0037b828
void mspace_mutex_destroy(void* /*ms*/) {}

// Destroy the default heap's mutex (crt).
// @gow1 0032cab0 @gow2 0037b868
void default_heap_mutex_destroy() {}

// create_mspace_with_base - game BP heap already inlines sdk::mspace_create.
// @lib gow1 0032caf4 create_mspace_with_base @lib gow2 0037b8ac create_mspace_with_base
u32 create_mspace_with_base(void* base, u32 size, s32 /*locked*/) { return mspace_create(base, size); }

// @lib gow1 0032cc50 destroy_mspace @lib gow2 0037ba08 destroy_mspace
void destroy_mspace_f(u32 msp) { mspace_destroy(msp); }

// @lib gow1 0032cd98 malloc_usable_size @lib gow2 0037bb50 malloc_usable_size
u32 malloc_usable_size_f(const void* p) { return mspace_usable_size(p); }

// Default-heap bulk alloc wrapper (unused).
// @gow1 0032cdc0 @gow2 0037bb78
void* libc_bulk_alloc(u32 n, u32 elem, void** chunks) {
    (void)n;
    (void)elem;
    (void)chunks;
    return nullptr;
}

// Unused CRT entry that called the internal allocator; keep as null.
// @gow1 0032ce00 @gow2 0037bbb8
s32 libc_unused_alloc(u32 /*arg*/) { return 0; }

// @lib gow1 0032ce68 realloc @lib gow2 0037bc20 realloc
void* realloc_f(void* p, u32 size) { return sdk::realloc(p, size); }

// @lib gow1 0032cea0 calloc @lib gow2 0037bc58 calloc
void* calloc_f(u32 n, u32 size) { return sdk::calloc(n, size); }

// @gow1 0032cf34 @gow2 0037bcec
void libc_heap_mutex_fini() { default_heap_mutex_destroy(); }

// Destroy the process default mspace (crt). Host C heap lives for process life.
// @gow1 0032cf58 @gow2 0037bd10
void libc_heap_destroy() {}

// Hex format helper for the malloc abort dump.
// @gow1 0032cf80 @gow2 0037bd38
char* hex_u64(u64 v, char* buf16) {
    for (int i = 15; i >= 0; --i) {
        u32 dig = u32(v & 0xf);
        // PS3: dig+'0', or dig+'W' when dig>9 ('W'+10 == 'a').
        buf16[i] = char(dig < 10 ? '0' + dig : 'W' + dig);
        v >>= 4;
    }
    return buf16;
}

// malloc corruption abort: print and exit.
// @lib gow1 0032cfc0 @lib gow2 0037bd78
[[noreturn]] void malloc_abort() {
    std::fputs("malloc: heap corruption\n", stderr);
    std::abort();
}

}  // namespace

}  // namespace gowc::ps3std

extern "C" {
void* fn_0032853c(void* ms, gowc::u32 addr) { return gowc::ps3std::heap_find_segment(ms, addr); }
bool fn_00328570(void* ms, gowc::u32 chunk) { return gowc::ps3std::heap_chunk_bad(ms, chunk); }
gowc::u32 fn_003285c4(void* ms, gowc::u32 chunk) { return gowc::ps3std::heap_check_inuse(ms, chunk); }
gowc::u32 fn_003286ac(void* ms, void* chunk) { return gowc::ps3std::heap_check_prev(ms, chunk); }
gowc::u32 fn_0032875c(void* ms, void* chunk) { return gowc::ps3std::heap_check_next(ms, chunk); }
bool fn_0032889c(void* ms, void* p, gowc::u32 need) { return gowc::ps3std::heap_cannot_shrink(ms, p, need); }
void fn_00328938(void* ms) { gowc::ps3std::heap_consolidate(ms); }
void fn_00328c2c(void* ms, void* chunk) { gowc::ps3std::heap_bin_insert(ms, chunk); }
void fn_00328df4(void* ms, void* mem, gowc::u32 bytes) { gowc::ps3std::heap_init_top(ms, mem, bytes); }
void fn_00328e58(void* ms) { gowc::ps3std::heap_init_smallbins(ms); }
gowc::u32 fn_00328e88(const void* p) { return gowc::ps3std::chunk_usable_size(p); }
void fn_00328ec4() { gowc::ps3std::malloc_globals_init(); }
gowc::s32 fn_00328f34(void* ms) { return gowc::ps3std::mspace_lock(ms); }
void fn_00328f78(void* ms) { gowc::ps3std::mspace_unlock(ms); }
gowc::s32 fn_0032928c(void* ms) { return gowc::ps3std::mspace_trim(ms); }
void* fn_00329430(void* ms, gowc::u32 size) { return gowc::ps3std::mspace_alloc_internal(ms, size); }
void fn_003299cc(gowc::u32 msp, void* p) { gowc::ps3std::mspace_free_f(msp, p); }
void* fn_0032a7f0(gowc::u32 msp, gowc::u32 size) { return gowc::ps3std::mspace_malloc_f(msp, size); }
void* fn_0032c348(gowc::u32 msp, gowc::u32 align, gowc::u32 size) {
    return gowc::ps3std::mspace_memalign_f(msp, align, size);
}
void* fn_0032c640(gowc::u32 msp, gowc::u32 align, gowc::u32 size) {
    return gowc::ps3std::mspace_memalign_entry(msp, align, size);
}
void* fn_0032c644(gowc::u32 msp, void* p, gowc::u32 size) {
    return gowc::ps3std::mspace_realloc_f(msp, p, size);
}
void* fn_0032c894(gowc::u32 msp, gowc::u32 n, gowc::u32 elem, void** chunks) {
    return gowc::ps3std::mspace_bulk_alloc(msp, n, elem, chunks);
}
void* fn_0032c9b8(gowc::u32 msp, void* p, gowc::u32 size) {
    return gowc::ps3std::mspace_realloc_or_malloc(msp, p, size);
}
void* fn_0032c9e4(gowc::u32 msp, gowc::u32 n, gowc::u32 size) {
    return gowc::ps3std::mspace_calloc_f(msp, n, size);
}
void fn_0032ca70(void* ms) { gowc::ps3std::mspace_mutex_destroy(ms); }
void fn_0032cab0() { gowc::ps3std::default_heap_mutex_destroy(); }
gowc::u32 fn_0032caf4(void* base, gowc::u32 size, gowc::s32 locked) {
    return gowc::ps3std::create_mspace_with_base(base, size, locked);
}
void fn_0032cc50(gowc::u32 msp) { gowc::ps3std::destroy_mspace_f(msp); }
gowc::u32 fn_0032cd98(const void* p) { return gowc::ps3std::malloc_usable_size_f(p); }
void* fn_0032cdc0(gowc::u32 n, gowc::u32 elem, void** chunks) {
    return gowc::ps3std::libc_bulk_alloc(n, elem, chunks);
}
gowc::s32 fn_0032ce00(gowc::u32 arg) { return gowc::ps3std::libc_unused_alloc(arg); }
void* fn_0032ce68(void* p, gowc::u32 size) { return gowc::ps3std::realloc_f(p, size); }
void* fn_0032cea0(gowc::u32 n, gowc::u32 size) { return gowc::ps3std::calloc_f(n, size); }
void fn_0032cf34() { gowc::ps3std::libc_heap_mutex_fini(); }
void fn_0032cf58() { gowc::ps3std::libc_heap_destroy(); }
char* fn_0032cf80(gowc::u64 v, char* buf) { return gowc::ps3std::hex_u64(v, buf); }
void fn_0032cfc0() { gowc::ps3std::malloc_abort(); }
}
