// SuperMedo God of War Collection PC - decompiled GOW1: the package loader's container instantiations
// (loader_containers.cpp).
#pragma once
#include "gow1/assets/asset_manager.h"

namespace gowc::assets {

[[noreturn]] void deps_vec_xlen();                                                         // 0x41b798
void deps_vec_tidy(ps3std::vector<ps3std::string>* v);                                     // 0x41b278
ps3std::string* deps_string_assign(ps3std::string* s, const ps3std::string* right, u32 roff, u32 count);   // 0x41b308
void deps_vec_insert_n(ps3std::vector<ps3std::string>* v, ps3std::string* where, u32 count,
                       const ps3std::string* val);                                         // 0x41d760
void deps_vec_push_back(ps3std::vector<ps3std::string>* v, const ps3std::string* val);

void deps_map_erase_subtree(PackageDepsMap* m, PackageDepsMap::Node* n);                   // 0x41c998
void deps_map_insert_at(PackageDepsMap::Node** out, PackageDepsMap* m, bool addleft, PackageDepsMap::Node* where,
                        const PackageDeps* value);                                         // 0x41c1d0
PackageDepsMap::Node* deps_map_insert(PackageDepsMap* m, const PackageDeps* value);       // insert(value), inlined
void deps_map_destruct(PackageDepsMap* m);

void name_map_erase_subtree(AssetNameMap* m, AssetNameMap::Node* n);                       // 0x41cff0
void name_map_insert_at(AssetNameMap::Node** out, AssetNameMap* m, bool addleft, AssetNameMap::Node* where,
                        const AssetNameEntry* value);                                      // 0x41bad0
AssetNameMap::Node* name_map_insert(AssetNameMap* m, const AssetNameEntry* value);       // insert(value), inlined
void name_map_destruct(AssetNameMap* m);

}  // namespace gowc::assets
