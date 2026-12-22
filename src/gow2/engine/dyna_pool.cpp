// SuperMedo God of War Collection PC - decompiled GOW2: the dyna pools. A dyna descriptor (dyna_desc.h: name
// hash, element size, alignment, tree +0xc, tree +0x10) keeps one mem::Pool per heap in its tree at +0xc
// (key: the heap, value: the pool). GOW2's frame registries take their 8-byte entries from the
// "stdDynaStringNode" descriptor (0x821e90) instead of the heap (GOW1 mem::alloc(8)).
#include "gow2/engine/dyna_desc.h"
#include <cstdio>
#include <cstdlib>
#include "gow1/mem/heap.h"

extern "C" {
extern gowc::u8 g_00821e80[0x24];    // +0x10 the "stdDynaStringNode" descriptor (data_static_init.cpp)
extern gowc::u8 g_00821ea4[0x108];   // +0x104 the tree of every dyna descriptor by name hash
}

namespace gowc::engine {

namespace {
u8* string_node_desc() { return g_00821e80 + 0x10; }

// (PC guard) a pool node whose value is not a live pool made for that heap (pool_create writes the heap and the
// magic; pool_destroy writes the dead magic). The PS3 uses whatever the node gives: a record written over (a
// heap reused while its pool was still listed, or the record's memory written by something else) crashed GOW2
// in pool_alloc on an arrow hit (Typhon's lair, v0.1.11).
bool pool_ok(u32 pool, u32 heap) {
    if (!pool || (pool & 3)) return false;
    const mem::Pool* p = ptr<mem::Pool>(pool);
    return (u32(p->magic) & ~1u) == mem::kPoolMagic && addr_of(p->heap.get()) == heap;
}
void pool_report(const char* what, u8* desc, u32 heap, u32 pool) {
    static int reported = 0;
    if (reported >= 16) return;
    ++reported;
    const mem::Heap* h = ptr<mem::Heap>(heap);
    std::fprintf(stderr, "[dyna] %s: descriptor %08x (hash %08x) heap %08x '%.16s' pool %08x (magic %08x, heap %08x)\n",
                 what, addr_of(desc), u32(gow2::word(desc, 0)), heap, heap ? h->name : "",
                 pool, pool ? u32(ptr<mem::Pool>(pool)->magic) : 0u, pool ? addr_of(ptr<mem::Pool>(pool)->heap.get()) : 0u);
}
}  // namespace

// @gow2 002abbb8  the descriptor's pool for the heap (null: none yet)
mem::Pool* dyna_pool_find(u8* desc, mem::Heap* heap) {
    RbNode* n = rb_find(reinterpret_cast<bep<RbNode>*>(desc + 0xc), addr_of(heap));
    if (!n || n == rb_nil()) return nullptr;
    const u32 pool = u32(n->value) & 0x7fffffff;
    if (!pool_ok(pool, addr_of(heap))) {   // (PC guard) no pool rather than a broken one
        pool_report("broken pool found", desc, addr_of(heap), pool);
        return nullptr;
    }
    return ptr<mem::Pool>(pool);
}

// @gow2 002aaf98  a pool of `count` elements made for the heap (growing by `grow`), unless it has one
void dyna_desc_add_pool(u8* desc, mem::Heap* heap, u32 count, u16 grow) {
    auto* root = reinterpret_cast<bep<RbNode>*>(desc + 0xc);
    if (RbNode* n = rb_find(root, addr_of(heap))) {
        const u32 pool = u32(n->value) & 0x7fffffff;
        if (pool_ok(pool, addr_of(heap))) return;
        // (PC guard) the heap's node is left from a pool that is gone: forgotten, and a new pool made
        pool_report("broken pool replaced", desc, addr_of(heap), pool);
        rb_erase(root, n);
    }
    mem::Pool* p = mem::pool_create(heap, gow2::word(desc, 4), count, grow, gow2::word(desc, 8));
    rb_node_create(root, addr_of(p), addr_of(heap));
}

// @gow2 002ab4f0  the same for the descriptor registered under `hash` (nothing when there is none)
void dyna_pool_create(u32 hash, mem::Heap* heap, u32 count, u16 grow) {
    RbNode* n = rb_find(reinterpret_cast<bep<RbNode>*>(g_00821ea4 + 0x104), hash);
    if (!n || n == rb_nil()) return;
    dyna_desc_add_pool(ptr<u8>(u32(n->value) & 0x7fffffff), heap, count, grow);
}

// @gow2 002aa9a8  an 8-byte registry entry from the current heap's string node pool (made on first use: 0x80
// elements, growing by 0x80)
void* string_node_alloc() {
    mem::Heap* h = mem::heap_current();
    mem::Pool* p = dyna_pool_find(string_node_desc(), h);
    if (!p) {
        dyna_pool_create(name_hash("stdDynaStringNode", 0), h, 0x80, 0x80);
        p = dyna_pool_find(string_node_desc(), h);
    }
    return mem::pool_alloc(p);
}

// @gow2 002aa8f0  an entry back to the pool of the heap it is in
void string_node_free(void* e) {
    mem::pool_free(dyna_pool_find(string_node_desc(), mem::heap_of(addr_of(e))), e);
}

// ---- reservations: a level's wad lists how many elements of each descriptor its heap needs; they are counted in
// the descriptor's tree at +0x10 (key: the heap, value: the count), then turned into pools and dropped

namespace {
RbNode* rb_at(u16 i) { return ptr<RbNode>(u32(rb_nodes().base) + u32(i) * 0x10); }

// every descriptor of the tree below `n` (in order), told about the heap
void dyna_walk(RbNode* n, u32 heap, void (*fn)(u8* desc, u32 heap)) {
    for (;;) {
        if (const u32 d = u32(n->value) & 0x7fffffff) fn(ptr<u8>(d), heap);
        if (rb_at(n->left) != rb_nil()) dyna_walk(rb_at(n->left), heap, fn);
        if (rb_at(n->right) == rb_nil()) break;
        n = rb_at(n->right);
    }
}
}  // namespace

// @gow2 002ab234  `count` more elements of the descriptor registered under `hash` reserved for the heap
void dyna_reserve(u32 hash, u32 heap, s32 count) {
    RbNode* d = rb_find(reinterpret_cast<bep<RbNode>*>(g_00821ea4 + 0x104), hash);
    if (!d) return;
    auto* root = ptr<bep<RbNode>>((u32(d->value) & 0x7fffffff) + 0x10);
    RbNode* n = rb_find(root, heap);
    if (!n) n = rb_node_create(root, 0, heap);
    const u32 v = n->value;
    n->value = ((v + u32(count)) & 0x7fffffff) | (v & 0x80000000);
}

// @gow2 002aaeb8  the descriptor's reservation for the heap dropped
void dyna_reserve_drop(u8* desc, u32 heap) {
    auto* root = reinterpret_cast<bep<RbNode>*>(desc + 0x10);
    if (RbNode* n = rb_find(root, heap)) rb_erase(root, n);
}

// @gow2 002ab05c  the descriptor's reservation for the heap made into its pool (not growing)
void dyna_reserve_make(u8* desc, u32 heap) {
    if (RbNode* n = rb_find(reinterpret_cast<bep<RbNode>*>(desc + 0x10), heap))
        dyna_desc_add_pool(desc, ptr<mem::Heap>(heap), u32(n->value) & 0x7fffffff, 0);
}

// @gow2 002ab2f0
void dyna_walk_drop(RbNode* n, u32 heap) { dyna_walk(n, heap, dyna_reserve_drop); }
// @gow2 002abcdc
void dyna_walk_make(RbNode* n, u32 heap) { dyna_walk(n, heap, dyna_reserve_make); }

// @gow2 002ab4e0  every descriptor's reservation for the heap dropped
void dyna_reserves_drop(u32 heap) {
    dyna_walk_drop(reinterpret_cast<bep<RbNode>*>(g_00821ea4 + 0x104)->get(), heap);
}
// @gow2 002abecc  every descriptor's reservation for the heap made into pools
void dyna_reserves_make(u32 heap) {
    dyna_walk_make(reinterpret_cast<bep<RbNode>*>(g_00821ea4 + 0x104)->get(), heap);
}

// @gow2 002ab884  the descriptor's pool for the heap destroyed and forgotten (its pools' tree +0xc)
void dyna_pool_drop(u8* desc, u32 heap) {
    auto* root = reinterpret_cast<bep<RbNode>*>(desc + 0xc);
    RbNode* n = rb_find(root, heap);
    if (!n || n == rb_nil()) return;
    mem::pool_destroy(ptr<mem::Pool>(u32(n->value) & 0x7fffffff));
    rb_erase(root, n);
}
// @gow2 002ab9ac
void dyna_walk_pool_drop(RbNode* n, u32 heap) { dyna_walk(n, heap, dyna_pool_drop); }
// @gow2 002abb9c  every descriptor's pool for the heap destroyed (a level's heap going away)
void dyna_pools_drop(u32 heap) {
    if (RbNode* root = reinterpret_cast<bep<RbNode>*>(g_00821ea4 + 0x104)->get()) dyna_walk_pool_drop(root, heap);
    // (PC test aid GOWC_HEAPLOG) every descriptor checked: none may still list a pool for the heap
    static const bool check = std::getenv("GOWC_HEAPLOG") != nullptr;
    if (check) {
        if (RbNode* root = reinterpret_cast<bep<RbNode>*>(g_00821ea4 + 0x104)->get())
            dyna_walk(root, heap, [](u8* desc, u32 h) {
                if (RbNode* n = rb_find(reinterpret_cast<bep<RbNode>*>(desc + 0xc), h))
                    pool_report("pool left after its heap's drop", desc, h, u32(n->value) & 0x7fffffff);
            });
        std::fprintf(stderr, "[heap] level heap %08x '%.16s' dropped\n", heap, ptr<mem::Heap>(heap)->name);
    }
}

}  // namespace gowc::engine
