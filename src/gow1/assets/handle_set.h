// SuperMedo God of War Collection PC - decompiled GOW1: a package handle with the handles of everything it
// depends on (assets/handle_set.cpp). The package loader's slot 0x08 makes one for a named package:
// the package's own handle (+0x04), and a list of handles (+0x10) that starts with the package and gets
// the packages its ".assets" dependency list names (recursively, each after its own dependencies) the
// first time the set is locked. Locking the set locks every handle in the list; "ready" is every entry in
// it holding its object.
#pragma once
#include "gow1/assets/asset_handle.h"
#include "sdk/ps3std/vector.h"

namespace gowc::assets {

struct PackageLoader;

struct HandleSet;
struct HandleSetVt {
    void (*dtor)(HandleSet* self);
    void (*destroy)(HandleSet* self);   // 0x04 deleting destructor
};

struct HandleSet {
    bep<const HandleSetVt> vt;                 // 0x00 0x4d39d0
    AssetHandle main;                          // 0x04 the package (base handle class)
    ps3std::vector<AssetHandle> list;          // 0x10 the package and its dependencies
    u8 locked;                                 // 0x20 every handle in the list is locked
    u8 ready;                                  // 0x21 every entry in the list was seen loaded
    u8 collected;                              // 0x22 the dependencies were added to the list
    u8 _23;
};
GOWC_OFFSET(HandleSet, list, 0x10);
GOWC_OFFSET(HandleSet, locked, 0x20);
GOWC_SIZE(HandleSet, 0x24);

extern const HandleSetVt g_handle_set_vt;   // 0x4d39d0

void handle_set_construct(HandleSet* s, const AssetHandle* h);   // 0x1081c8 (0x108334)
void handle_set_destruct(HandleSet* s);                          // 0x107c10 (0x1075bc)
void handle_set_delete(HandleSet* s);                            // 0x1078e0
// the dependencies of the package `name` added to the list, depth first (each once)
void handle_set_collect(HandleSet* s, const game::StdString* name);        // 0x1084a0
void handle_set_collect_once(HandleSet* s, const game::StdString* name);   // 0x108c4c
void handle_set_lock(HandleSet* s);      // 0x108c6c
void handle_set_unlock(HandleSet* s);    // 0x107020
u8 handle_set_locked(const HandleSet* s);   // 0x1067a8
u8 handle_set_ready(HandleSet* s);          // 0x1067b0
u8 handle_set_loading(HandleSet* s);        // 0x106c4c locked and not ready yet

// the package loader's slot 0x08: the set of the named package (found through slot 0x04)
HandleSet* package_loader_open_set(HandleSet* out, PackageLoader* self, game::StdString* name);   // 0x2c51b0

// vector<AssetHandle>::_Insert_n (the handles copied as base handles)
void handle_vec_insert_n(ps3std::vector<AssetHandle>* v, AssetHandle* where, u32 count, const AssetHandle* val);   // 0x371820

// more entry members (asset_handle.h has the rest)
void entry_construct_owned(AssetEntry* e, AssetObject* object, void* owner, const game::StdString* name);   // 0x106d48 (plain allocation)
void entry_construct_copy(AssetEntry* e, AssetObject* object, void* owner, const game::StdString* name);    // 0x106db4
void entry_unload(AssetEntry* e);   // 0x106a3c

}  // namespace gowc::assets
