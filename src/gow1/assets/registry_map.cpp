// SuperMedo God of War Collection PC - decompiled GOW1: the name-hash registry's map instantiations
// (map<u32, RegistryEntry>, engine/lazy_registry.h), emitted out of line at 0x402de0-0x404ab0. Each is the
// library algorithm (sdk/ps3std/tree.h) on the registry's map; lazy_registry.cpp calls the
// template members directly.
#include "gow1/engine/lazy_registry.h"

namespace gowc::assets {

using engine::RegistryMap;

// @gow1 00402de0 @gow2 003e1e90  _Erase(subtree): plain values, every node freed
void registry_map_erase_subtree(RegistryMap* m, RegistryMap::Node* n) { m->erase_subtree(n); }

// @gow1 004030b8 @gow2 003e2168  _Insert(addleft, where, value): a new red node, then the rebalance; "map/set<T> too long"
// at the size limit
RegistryMap::Node* registry_map_insert_at(RegistryMap* m, bool addleft, RegistryMap::Node* where,
                                          const ps3std::MapPair<be<u32>, engine::RegistryEntry>& v) {
    return m->insert_at(addleft, where, v);
}

// @gow1 00403938 @gow2 003e29e8  erase(where): unlinks and frees one node, returns its successor
RegistryMap::Node* registry_map_erase(RegistryMap* m, RegistryMap::Node* where) { return m->erase(where); }

}  // namespace gowc::assets
