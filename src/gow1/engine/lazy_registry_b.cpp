// SuperMedo God of War Collection PC - decompiled GOW1: lazy registry pieces with no
// caller left in GOW1 (see lazy_registry.h): the entry's second function called, a key removed, and a copy of
// the destructor with the map's node walk unrolled.
#include "gow1/engine/lazy_registry.h"

namespace gowc::engine {

// map[key]'s second word called as a function of `arg` when the key is there (0 otherwise; the key is left
// in the second argument register, which the functions do not read); the map must exist
// @gow1 0027049c @gow2 0018e694
u32 registry_call_extra(LazyRegistry* r, u32 key, void* arg) {
    RegistryMap* m = r->map;
    auto* n = m->find(key);
    if (n == m->head.get())
        return 0;
    auto* fn = reinterpret_cast<u32 (*)(void*)>(ptr<void>(u32(n->value.second.extra)));
    return fn(arg);
}

// @gow1 00270bc8 @gow2 0018edc0  (registry_destruct 0x270fe8 with erase_subtree's recursion inlined nine levels deep)
void registry_destruct_copy(LazyRegistry* r) { registry_destruct(r); }

// The key's entry erased when the map exists
// @gow1 00270f08 @gow2 0018f100
void registry_remove(LazyRegistry* r, u32 key) {
    if (u64(r->magic) != kRegistryMagic)
        return;
    RegistryMap* m = r->map;
    auto* n = m->find(key);
    if (n != m->head.get())
        m->erase(n);   // 0x403938 map::erase(iterator)
}

}  // namespace gowc::engine
