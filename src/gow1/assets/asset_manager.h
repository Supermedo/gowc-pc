// SuperMedo God of War Collection PC - decompiled GOW1: the asset manager (0x1c, at renderer state +0x34628)
// keeps one factory per asset type (a fourcc: 'ctxr' textures, 'cfon' fonts, '.cfx' effects, 'cmdl' models,
// 'cgmd' game models) and a list of pending loads; the package loader (0x28, at +0x134974 and in
// g_package_loader) reads "<name>.assets" packages through it, with an asset directory (0x30) that it owns.
#pragma once
#include "gow1/assets/asset_handle.h"
#include "gow1/render/shared_count.h"
#include "sdk/ps3std/string.h"
#include "sdk/ps3std/tree.h"
#include "sdk/ps3std/vector.h"

namespace gowc::assets {

struct HandleSet;   // handle_set.h

// a factory: a function (boost::function-like, with an owner that is always empty here)
struct AssetFactory {
    be<u32> _00;                       // 0x00 0
    bfn<void()> fn;                    // 0x04 the factory function (its signature is not decoded yet)
    render::SharedPtr<void> owner;     // 0x08 px null, a count block nonetheless

    AssetFactory() = default;
    AssetFactory(const AssetFactory& o) : _00(o._00), fn(o.fn), owner(o.owner) {   // shared_ptr copy
        if (owner.pn) render::shared_add_ref(owner.pn.get());
    }
};
GOWC_SIZE(AssetFactory, 0x10);

struct FactoryEntry {   // std::pair<const u32, AssetFactory>
    be<u32> type;
    AssetFactory factory;
};
struct FactoryKey {
    u32 operator()(const FactoryEntry& e) const { return e.type; }
};

// a std::list head (Dinkumware: allocator pad, head node, size); the element type is not decoded yet
struct RawList {
    u8 alloc_pad[4];
    bep<void> head;
    be<u32> size;
};
// a std::map / std::set whose element type is not decoded yet
struct RawTree {
    u8 alloc_pad[4];
    bep<void> head;
    be<u32> size;
};
// the constructor of a tree whose nodes are node_size bytes (color and isnil are the last two bytes used)
void raw_tree_construct(RawTree* t, u32 node_size, u32 color_offset);

struct AssetManager;
struct AssetManagerVt {
    void (*dtor)(AssetManager* self);      // 0x00 0x2c355c
    void (*destroy)(AssetManager* self);   // 0x04 0x2c312c
    void (*slot_08)();                     // 0x08 0x2c1964
    void (*slot_0c)();                     // 0x0c 0x2c3b2c (finds the factory, "No factory for asset %s")
    void (*slot_10)();                     // 0x10 0x2c1634 cancel pending by name
    void (*slot_14)();                     // 0x14 0x2c0e18 always true
};

using FactoryMap = ps3std::Tree<FactoryEntry, FactoryKey>;   // 0x24-byte nodes (isnil +0x21)

struct AssetManager {
    bep<const AssetManagerVt> vt;                           // 0x00
    FactoryMap factories;                                   // 0x04
    RawList pending;                                        // 0x10 list<shared_ptr<AsyncLoad>> (16-byte nodes)
};
GOWC_SIZE(AssetManager, 0x1c);

extern const AssetManagerVt g_asset_manager_base_vt;              // 0x4d98f0 the manager's base class
extern const render::SharedCountVt g_async_load_count_vt;         // 0x4d98d0 sp_counted_impl_p<AsyncLoad>
void factory_map_erase_subtree(FactoryMap* m, FactoryMap::Node* n);                   // 0x419a48
void factory_map_erase(FactoryMap::Node** out, FactoryMap* m, FactoryMap::Node* where);   // 0x41a3a8
void asset_manager_remove_factory(AssetManager* m, u32 type);                          // 0x2c34b0

struct AssetDirectory;
struct DirectoryEntry;
struct AssetDirectoryVt {
    void (*dtor)(AssetDirectory* self);      // 0x00 0x2bebdc
    void (*destroy)(AssetDirectory* self);   // 0x04 0x2be9dc
    void (*notify)(AssetDirectory* self);    // 0x08 0x2be4a0
    void (*slot_0c)(AssetDirectory* self, AssetHandle* handle);  // 0x0c 0x2c046c
    void (*add)(AssetDirectory* self, AssetHandle* handle, game::StdString* name);   // 0x10 0x2bfb54
    u32 (*type)(AssetDirectory* self);       // 0x14 0x2be150: 'SMPL'
    DirectoryEntry* (*find)(AssetDirectory* self, const game::StdString* name);  // 0x18 0x2be6c4
};

// a callback the directory calls (a bound member function: object, function, and a third word that only
// matters when the function is set)
struct DirectoryListener {
    bep<void> object;
    bfn<void()> fn;      // (its signature is not decoded yet)
    be<u32> extra;
};

// the loader's map of assets by name (case-insensitive): std::map<std::string, AssetHandle>
struct AssetNameEntry {
    game::StdString name;    // 0x00
    AssetHandle handle;      // 0x1c (the base handle class)
    AssetNameEntry(const AssetNameEntry& o);   // pair copy: string 0x3708e8, handle copy
    ~AssetNameEntry();                         // the handle (unlock, release), then the name
};
struct AssetNameKeyOf {
    const game::StdString& operator()(const AssetNameEntry& e) const { return e.name; }
};
// a < b: strnicmp over the shorter length, then the shorter string first
struct AssetNameLess {
    bool operator()(const game::StdString& a, const game::StdString& b) const;
};
using AssetNameMap = ps3std::Tree<AssetNameEntry, AssetNameKeyOf, AssetNameLess>;

// what the directory records for a name: when it was added (zero so far) and the asset
struct DirectoryStamp {
    be<u32> words[6];
};
struct DirectoryEntry {
    game::StdString name;      // 0x00
    DirectoryStamp stamp;      // 0x1c
    AssetHandle handle;        // 0x34 (handle vtable 0x4d9878)
    DirectoryEntry() = default;
    DirectoryEntry(const DirectoryEntry& o);
    ~DirectoryEntry();
};
static_assert(sizeof(DirectoryEntry) == 0x40);
struct DirectoryEntryKey {
    const game::StdString& operator()(const DirectoryEntry& e) const { return e.name; }
};
// boost::shared_ptr<boost::regex> (the regex is a shared pointer to its implementation): the inline copy,
// assignment and destructor of the shared_ptr
struct DirectoryPattern {
    bep<void> px;                    // 0x00 the basic_regex (8 bytes)
    bep<render::SharedCount> pn;     // 0x04
    DirectoryPattern() = default;
    DirectoryPattern(const DirectoryPattern& o) : px(o.px), pn(o.pn) {
        if (pn) render::shared_add_ref(pn.get());
    }
    DirectoryPattern& operator=(const DirectoryPattern& o) {   // shared_ptr(o).swap(*this)
        render::SharedCount* n = o.pn.get();
        if (n) render::shared_add_ref(n);
        render::SharedCount* old = pn.get();
        px = o.px;
        pn = n;
        if (old) render::shared_release_out(old);
        return *this;
    }
    ~DirectoryPattern() {
        if (pn) render::shared_release_out(pn.get());
    }
};
static_assert(sizeof(DirectoryPattern) == 8);

using DirectoryEntryMap = ps3std::Tree<DirectoryEntry, DirectoryEntryKey, AssetNameLess>;   // 0x50-byte nodes

struct AssetDirectory {
    bep<const AssetDirectoryVt> vt;            // 0x00
    DirectoryEntryMap entries;                 // 0x04
    ps3std::vector<DirectoryPattern> patterns;   // 0x10 names matching one of these are refused
    ps3std::vector<DirectoryListener> listeners;   // 0x20
};
GOWC_SIZE(AssetDirectory, 0x30);


// the loader's dependency lists by package name (case-insensitive):
// std::map<std::string, std::vector<std::string>> (0x3c-byte nodes)
struct PackageDeps {
    game::StdString name;                     // 0x00
    ps3std::vector<ps3std::string> deps;      // 0x1c the cookedAsset names the package lists
    PackageDeps(const PackageDeps& o);        // pair copy: string 0x3708e8, vector copy (exact size)
    ~PackageDeps();
};
static_assert(sizeof(PackageDeps) == 0x2c);
struct PackageDepsKeyOf {
    const game::StdString& operator()(const PackageDeps& e) const { return e.name; }
};

using PackageDepsMap = ps3std::Tree<PackageDeps, PackageDepsKeyOf, AssetNameLess>;   // 0x3c-byte nodes

struct PackageLoader;
struct PackageLoaderVt {
    // 0x00 0x2c490c: registers an asset under a name
    void (*add_asset)(PackageLoader* self, game::StdString* name, AssetHandle* handle);
    // 0x04 0x2c528c: the handle of a named asset (returned in *out)
    void (*find)(AssetHandle* out, PackageLoader* self, game::StdString* name);
    // 0x08 0x2c51b0: the named package's handle set (handle_set.h)
    HandleSet* (*open_set)(HandleSet* out, PackageLoader* self, game::StdString* name);
    // 0x0c 0x2c5a04: a package's dependency list (read from "<name>.assets" once, each loaded in turn)
    ps3std::vector<ps3std::string>* (*load_dependencies)(PackageLoader* self, const game::StdString* name);
    void (*slot_10)();                      // 0x10 0x2c4520
    void (*set_directory)(PackageLoader* self, AssetDirectory* dir);   // 0x14 0x2c47d0
    AssetDirectory* (*directory)(PackageLoader* self);   // 0x18 0x41b0c8
    AssetManager* (*manager)(PackageLoader* self);       // 0x1c 0x41b0c0
};

struct PackageLoader {
    bep<const PackageLoaderVt> vt;              // 0x00
    bep<AssetManager> manager;                  // 0x04
    AssetNameMap assets_by_name;                // 0x08 (0x38-byte nodes)
    PackageDepsMap assets;                      // 0x14 dependency lists
    render::SharedPtr<AssetDirectory> directory;   // 0x20
};
GOWC_SIZE(PackageLoader, 0x28);

extern bep<PackageLoader> g_package_loader;   // 0x56272c
extern const PackageLoaderVt g_package_loader_vt;   // 0x4d9930
extern const AssetManagerVt g_asset_manager_vt;     // 0x4d98b0

void asset_manager_construct(AssetManager* m);                                    // 0x2c1798
void asset_factory_make(AssetFactory* out, u32 zero, void (*fn)());               // 0x2c18e8
void asset_manager_add_factory(AssetManager* m, u32 type, const AssetFactory& f);   // 0x2c21d0
extern const AssetDirectoryVt g_asset_directory_vt;                               // 0x4d9680
extern const AssetHandleVt g_handle_directory_vt;                                 // 0x4d9878
extern const AssetDirectoryVt g_asset_directory_base_vt;                          // 0x4d9888 the base class
void directory_map_erase_subtree(DirectoryEntryMap* m, DirectoryEntryMap::Node* n);   // 0x40c2a8
void directory_map_insert_at(DirectoryEntryMap::Node** out, DirectoryEntryMap* m, bool addleft,
                             DirectoryEntryMap::Node* where, const DirectoryEntry* value);   // 0x4121a8
void pattern_vec_insert(DirectoryPattern** out, ps3std::vector<DirectoryPattern>* v, DirectoryPattern* where,
                        const DirectoryPattern* val);                              // 0x4146a8
void asset_directory_construct(AssetDirectory* d);                                // 0x2be92c / 0x2bf6fc
void asset_directory_dtor(AssetDirectory* d);                                     // 0x2bebdc / 0x2bedd0
void asset_directory_destroy(AssetDirectory* d);                                  // 0x2be9dc
void asset_directory_notify(AssetDirectory* d);                                   // 0x2be4a0
void asset_directory_register(AssetDirectory* d, AssetHandle* handle);            // 0x2c046c
void asset_directory_add(AssetDirectory* d, AssetHandle* handle, game::StdString* name);  // 0x2bfb54
void asset_directory_add_pattern(AssetDirectory* d, const game::StdString* pattern);  // 0x2bf020
bool asset_directory_reload_dollar(AssetDirectory* d, const game::StdString* name);  // 0x2be220
void asset_directory_add_listener(AssetDirectory* d, const DirectoryListener& l);   // 0x2bf26c
void asset_directory_remove_listener(AssetDirectory* d, const DirectoryListener* key);  // 0x2be15c
DirectoryEntry* asset_directory_find(AssetDirectory* d, const game::StdString* name);  // 0x2be6c4
constexpr u32 kDirectorySimple = 0x534d504c;   // 'SMPL': the type slot_14 returns
void package_loader_construct(PackageLoader* l, AssetManager* m);                 // 0x2c440c
ps3std::vector<ps3std::string>* package_loader_load_dependencies(PackageLoader* self,
                                                                 const game::StdString* name);   // 0x2c5a04

}  // namespace gowc::assets
