// SuperMedo God of War Collection PC - decompiled GOW1: the asset map's subtree erase, split from
// loader_containers.cpp (verbatim) so the rest of that file is GOW2 code too: GOW2's handle
// destructor differs (0x3ae860 / GOW2 0x3a5d58), so this instantiation is GOW1's only.
#include "gow1/assets/asset_manager.h"
#include "gow1/assets/loader_containers.h"

#include "gow1/render/dinkum_tree.h"

namespace gowc::assets {

// @gow1 0041cff0 @gow2 0046bf28  map<string, AssetHandle>::_Erase(subtree): each handle let go (unlocked, released, the entry
// deleted with its last reference), then its name; every node freed
void name_map_erase_subtree(AssetNameMap* m, AssetNameMap::Node* n) { m->erase_subtree(n); }

}  // namespace gowc::assets
