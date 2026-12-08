// SuperMedo God of War Collection PC - SDK replacement: memory spaces.
//
// Not decompiled: the PS3 libc's mspaces are dlmalloc 2.8. This is our own allocator with the same
// contract (any alignment, 8-byte granularity, ~8 bytes overhead per chunk, thread safe) and the same
// placement policy as dlmalloc for the sizes that matter: a request takes the smallest free chunk that
// holds it (best fit; among equal sizes the lowest address), split at its low end, the rest staying free.
// (The earlier first fit over a LIFO free list let small blocks settle in every freed hole, so
// the BP heap's largest free chunk shrank with each level stream until a 1.4 MB gather buffer found no room
// with 34 MB free. dlmalloc's bins keep those holes for blocks of their size.)
// Chunk: [u32 size|flags][payload...][u32 size]. The free chunks are indexed by (size, address) in a
// host-side set the control block points to.
#include "sdk/mspace.h"

#include <cstring>
#include <mutex>
#include <set>
#include <utility>

#include "gowc/arena.h"

namespace gowc::sdk {

namespace {

constexpr u32 kInUse = 1, kMagic = 0x6d737063;   // 'mspc'

using FreeSet = std::set<std::pair<u32, u32>>;   // (chunk size, chunk address)

struct Space {
    u32 magic;
    u32 lo, hi;          // chunk area [lo, hi)
    u32 _unused;
    std::mutex* lock;
    FreeSet* free;
};

inline u32& hdr(u32 c) { return *ptr<u32>(c); }
inline u32 csize(u32 c) { return hdr(c) & ~7u; }
inline u32& ftr(u32 c) { return *ptr<u32>(c + csize(c) - 4); }

void set_chunk(u32 c, u32 size, u32 flags) {
    *ptr<u32>(c) = size | flags;
    *ptr<u32>(c + size - 4) = size | flags;
}

// (a free chunk's size must not change while it is in the set: pop, resize, push)
void push_free(Space* s, u32 c) { s->free->emplace(csize(c), c); }
void pop_free(Space* s, u32 c) { s->free->erase({csize(c), c}); }

Space* space(u32 msp) {
    auto* s = ptr<Space>(msp);
    if (!s || s->magic != kMagic) fatal("bad mspace %08x", msp);
    return s;
}

// split chunk c (free, already unlinked) so that it holds `size` bytes; the tail goes back to the list
void carve(Space* s, u32 c, u32 size) {
    u32 have = csize(c);
    if (have - size >= 16) {
        set_chunk(c + size, have - size, 0);
        push_free(s, c + size);
        have = size;
    }
    set_chunk(c, have, kInUse);
}

}  // namespace

u32 mspace_create(void* base, u32 size) {
    u32 b = (addr_of(base) + 7) & ~7u;
    u32 e = (addr_of(base) + size) & ~7u;
    auto* s = ptr<Space>(b);
    s->magic = kMagic;
    // chunks start at 4 mod 8 so payloads (chunk + 4) are 8-aligned; the word below lo is the low fence
    s->lo = ((b + sizeof(Space) + 4 + 7) & ~7u) + 4;
    s->hi = e - 4;                                // high fence word
    s->lock = new std::mutex;
    s->free = new FreeSet;
    *ptr<u32>(s->lo - 4) = kInUse;                // fences look like in-use chunks of size 0
    *ptr<u32>(s->hi) = kInUse;
    set_chunk(s->lo, s->hi - s->lo, 0);
    push_free(s, s->lo);
    return b;
}

void mspace_destroy(u32 msp) {
    Space* s = space(msp);
    delete s->lock;
    delete s->free;
    s->magic = 0;
}

void* mspace_memalign(u32 msp, u32 align, u32 size) {
    Space* s = space(msp);
    std::lock_guard lk(*s->lock);
    if (align < 8) align = 8;
    u32 need = ((size + 7) & ~7u) + 8;
    if (need < 16) need = 16;
    // best fit: the smallest chunk that holds the request with its alignment lead
    for (auto it = s->free->lower_bound({need, 0}); it != s->free->end(); ++it) {
        u32 c = it->second;
        u32 have = it->first;
        u32 user = (c + 4 + align - 1) & ~(align - 1);
        u32 lead = user - 4 - c;
        if (lead && lead < 16) {   // too small to be a chunk: move to the next aligned slot
            user += ((16 - lead + align - 1) / align) * align;
            lead = user - 4 - c;
        }
        if (lead + need > have) continue;
        s->free->erase(it);
        if (lead) {   // give the leading gap back as its own free chunk
            set_chunk(c, lead, 0);
            push_free(s, c);
            c += lead;
            set_chunk(c, have - lead, 0);
        }
        carve(s, c, need);
        return ptr(c + 4);
    }
    return nullptr;
}

void* mspace_malloc(u32 msp, u32 size) { return mspace_memalign(msp, 8, size); }

void* mspace_calloc(u32 msp, u32 n, u32 size) {
    void* p = mspace_malloc(msp, n * size);
    if (p) std::memset(p, 0, n * size);
    return p;
}

void mspace_free(u32 msp, void* p) {
    if (!p) return;
    Space* s = space(msp);
    std::lock_guard lk(*s->lock);
    u32 c = addr_of(p) - 4;
    u32 size = csize(c);
    u32 before = *ptr<u32>(c - 4);
    if (!(before & kInUse)) {   // merge down
        u32 pc = c - (before & ~7u);
        pop_free(s, pc);
        size += csize(pc);
        c = pc;
    }
    u32 after = c + size;
    if (!(hdr(after) & kInUse)) {   // merge up
        pop_free(s, after);
        size += csize(after);
    }
    set_chunk(c, size, 0);
    push_free(s, c);
}

void* mspace_realloc(u32 msp, void* p, u32 size) {
    if (!p) return mspace_malloc(msp, size);
    u32 old = mspace_usable_size(p);
    if (size <= old) return p;
    void* n = mspace_malloc(msp, size);
    if (n) {
        std::memcpy(n, p, old);
        mspace_free(msp, p);
    }
    return n;
}

u32 mspace_usable_size(const void* p) { return csize(addr_of(p) - 4) - 8; }

void mspace_walk(u32 msp, void (*fn)(void* ctx, u32 user, u32 size, bool used), void* ctx) {
    Space* s = space(msp);
    std::lock_guard lk(*s->lock);
    for (u32 c = s->lo; c < s->hi && csize(c);) {
        fn(ctx, c + 4, csize(c) - 8, (hdr(c) & kInUse) != 0);
        c += csize(c);
    }
}

void mspace_stats(u32 msp, MspaceStats* out) {
    *out = {};
    out->total = space(msp)->hi - space(msp)->lo;
    mspace_walk(
        msp,
        [](void* ctx, u32, u32 size, bool used) {
            auto* o = static_cast<MspaceStats*>(ctx);
            if (used) {
                o->used_bytes += size;
                o->used_chunks++;
            } else {
                o->free_bytes += size;
                o->free_chunks++;
                if (size > o->largest_free) o->largest_free = size;
            }
        },
        out);
}

}  // namespace gowc::sdk
