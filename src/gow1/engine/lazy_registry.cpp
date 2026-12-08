// SuperMedo God of War Collection PC - decompiled GOW1: lazily created name-hash registry (see the header).
#include "gow1/engine/lazy_registry.h"

#include "sdk/ps3std/alloc.h"

namespace gowc::engine {

static_assert(sizeof(ps3std::TreeNode<ps3std::MapPair<be<u32>, RegistryEntry>>) == 0x1c);

// @gow1 002702fc @gow2 0018e4f4 @gow1 00270158 @gow2 0018e350  (inlined at the top of 0x270570 too)
void registry_ensure(LazyRegistry* r) {
    if (u64(r->magic) == kRegistryMagic)
        return;
    auto* m = static_cast<RegistryMap*>(ps3std::op_new(sizeof(RegistryMap)));
    m->construct();
    r->magic = kRegistryMagic;
    r->map = m;
}

// @gow1 00270fe8 @gow2 0018f1e0
void registry_destruct(LazyRegistry* r) {
    RegistryMap* m = r->map;
    r->magic = 0;
    if (!m)
        return;
    m->destruct();
    ps3std::op_delete(m);
}

// @gow1 00270570 @gow2 0018e768 @gow1-inline 00270584  map[key] = {fn, extra}
void registry_set(LazyRegistry* r, u32 key, RegistryFn* fn, u32 extra) {
    registry_ensure(r);
    ps3std::MapPair<be<u32>, RegistryEntry> v;
    v.first = key;
    v.second.fn = nullptr;
    v.second.extra = 0;
    auto* n = r->map->insert_unique(v);
    n->value.second.fn = fn;
    n->value.second.extra = extra;
}

// @gow1 0027022c @gow2 0018e424  calls map[key].fn(arg, 0) when the key is there (0 otherwise); the map must exist
u32 registry_call(LazyRegistry* r, u32 key, void* arg) {
    RegistryMap* m = r->map;
    auto* n = m->find(key);
    if (n == m->head.get())
        return 0;
    auto* fn = reinterpret_cast<u32 (*)(void*, u32)>(n->value.second.fn.get());
    return fn(arg, 0);
}

// @gow1 002703d0 @gow2 0018e5c8  the map must exist
bool registry_contains(LazyRegistry* r, u32 key) {
    RegistryMap* m = r->map;
    return m->find(key) != m->head.get();
}

// @gow1 00270b78 @gow2 0018ed70 @gow1 00270ba0 @gow2 0018ed98
void registrar_construct(LazyRegistrar* g, LazyRegistry* r, u32 key, RegistryFn* fn, u32 extra) {
    g->key = key;
    g->registry = r;
    registry_set(r, key, fn, extra);
}

// @gow1 002710c8 @gow2 0018f2c0 @gow1 002711ac @gow2 0018f3a4
void registrar_destruct(LazyRegistrar* g) {
    LazyRegistry* r = g->registry;
    if (u64(r->magic) != kRegistryMagic)
        return;
    RegistryMap* m = r->map;
    auto* n = m->find(g->key);
    if (n != m->head.get())
        m->erase(n);   // 0x403938 map::erase(iterator)
}

}  // namespace gowc::engine

