// SuperMedo God of War Collection PC - SDK replacement: C heap in the arena.
// The PS3 libc heap (malloc_lv2.c, a dlmalloc mspace over process memory) becomes one mspace in the
// arena. Its size follows the PS3 setup: what the games' own heaps leave of the process memory.
#include "sdk/libc.h"

#include "gowc/arena.h"
#include "sdk/mspace.h"

namespace gowc::sdk {

static u32 g_c_heap;

void libc_init() {
    constexpr u32 kSize = 320u << 20;   // the boot heaps alone take 124 MB of it
    g_c_heap = mspace_create(arena::alloc_block(kSize), kSize);
}

// @lib gow1 0032cf04 malloc @lib gow2 0037bcbc malloc
void* malloc(u32 size) { return mspace_malloc(g_c_heap, size); }
// @lib gow1 0032ce30 memalign @lib gow2 0037bbe8 memalign
void* memalign(u32 align, u32 size) { return mspace_memalign(g_c_heap, align, size); }
void* calloc(u32 n, u32 size) { return mspace_calloc(g_c_heap, n, size); }
void* realloc(void* p, u32 size) { return mspace_realloc(g_c_heap, p, size); }
// @lib gow1 0032ced8 free @lib gow2 0037bc90 free
void free(void* p) { mspace_free(g_c_heap, p); }

// ---- rand (thread-local state in the PS3 TLS block: seed, initialized flag, last value, table[32])
namespace {
struct RandState {
    u32 seed = 1;   // the TLS image's initial value
    bool ready = false;
    u32 last = 0;
    u32 table[32] = {};
};
thread_local RandState t_rand;
inline u32 lcg(u32 s) { return s * 1664525u + 1013904223u; }
}  // namespace

// @lib gow1 0031e884 rand @lib gow2 0036d63c rand
s32 rand() {
    RandState& r = t_rand;
    if (!r.ready) {
        u32 s = r.seed;
        for (int i = 0; i < 8; ++i) s = lcg(s);
        for (u32& e : r.table) e = s = lcg(s);
        r.ready = true;
        r.seed = s;
        r.last = r.table[31];
    }
    u32 s = lcg(r.seed);
    r.seed = s;
    u32& slot = r.table[r.last & 31];
    u32 v = slot;
    r.last = v;
    slot = s;
    return s32(v & 0x3fffffff);
}

// @lib gow1 00324498 strnicmp @lib gow2 00373250 strnicmp
s32 strnicmp(const char* a, const char* b, u32 n) {
    for (; n; --n, ++a, ++b) {
        int ca = u8(*a), cb = u8(*b);
        if (ca >= 'A' && ca <= 'Z') ca += 0x20;
        if (cb >= 'A' && cb <= 'Z') cb += 0x20;
        if (ca != cb) return ca - cb;
        if (!ca) break;
    }
    return 0;
}

// @lib gow1 003243d8 stricmp @lib gow2 00373190 stricmp
s32 stricmp(const char* a, const char* b) { return strnicmp(a, b, 0xffffffffu); }

}  // namespace gowc::sdk
