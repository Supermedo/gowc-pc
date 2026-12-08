// SuperMedo God of War Collection PC - decompiled GOW1: the asset manager, asset directory and package loader
// (see asset_manager.h). Only their construction is decompiled so far; the other virtual methods are stubs.
#include "gow1/assets/asset_manager.h"
#include "gow1/assets/handle_set.h"
#include "gow1/assets/loader_containers.h"
#include "gow1/assets/regex_engine.h"
#include "gow1/core/log.h"
#include "gow1/render/dinkum_tree.h"

#include "gow1/mem/heap.h"
#include "gowc/arena.h"
#include "gow1/platform/media.h"
#include "sdk/libc.h"
#include "sdk/ps3_api.h"



namespace gowc::assets {
u8 asset_manager_always_true(AssetManager*);
void asset_manager_cancel_pending_named(AssetManager* m, const game::StdString* name);
void asset_manager_build_entry(AssetManager* m, AssetEntry* entry);
void asset_manager_add_to_build_list(AssetManager* m, AssetEntry* entry);
void asset_manager_destruct(AssetManager* m);
void asset_manager_destroy(AssetManager* m);
void package_loader_notify_existing(PackageLoader* l, const game::StdString* name);
void package_loader_destruct(PackageLoader* l);
}  // namespace gowc::assets

namespace gowc::assets {

namespace {
template <class F>
F* slot(void (*f)()) { return reinterpret_cast<F*>(f); }

struct RawListNode {
    bep<RawListNode> next, prev;
    u8 value[8];
};
}  // namespace

bep<PackageLoader> g_package_loader;   // @gow1 0056272c @gow2 006b8a38

void raw_tree_construct(RawTree* t, u32 node_size, u32 color_offset) {
    u8* h = static_cast<u8*>(mem::alloc_aligned(node_size, 4));
    auto* links = reinterpret_cast<bep<u8>*>(h);   // left, parent, right
    links[0] = nullptr;
    links[1] = nullptr;
    links[2] = nullptr;
    h[color_offset] = ps3std::kBlack;
    h[color_offset + 1] = 1;   // isnil
    t->head = h;
    t->size = 0;
    links[1] = h;
    links[0] = h;
    links[2] = h;
}

// ---- AssetManager (vtable 0x4d98b0)
static void asset_manager_vt_cancel(AssetManager* m, game::StdString* name) {
    asset_manager_cancel_pending_named(m, name);
}
const AssetManagerVt g_asset_manager_vt = {   // @gow1 004d98b0 @gow2 005145c8
    asset_manager_destruct,
    asset_manager_destroy,
    reinterpret_cast<void (*)()>(asset_manager_build_entry),
    reinterpret_cast<void (*)()>(asset_manager_add_to_build_list),
    reinterpret_cast<void (*)()>(asset_manager_vt_cancel),
    reinterpret_cast<void (*)()>(asset_manager_always_true)};

// @gow1 002c1798 @gow2 001e4970
void asset_manager_construct(AssetManager* m) {
    m->vt = &g_asset_manager_vt;
    m->factories.construct();
    auto* head = static_cast<RawListNode*>(mem::alloc_aligned(sizeof(RawListNode), 4));
    m->pending.size = 0;
    head->prev = head;
    head->next = head;
    m->pending.head = head;
    cellFsAioInit(media::data_root());
}

// a factory around a plain function; the owner gets a count block for nothing
// @gow1 002c18e8 @gow2 001e4ac0
void asset_factory_make(AssetFactory* out, u32 zero, void (*fn)()) {
    out->owner.pn = nullptr;
    out->owner.px = nullptr;
    out->fn = fn;
    out->_00 = zero;
    out->owner.pn = render::shared_count_new(nullptr);
}

// map::insert: a type that already has a factory keeps it
// @gow1 002c21d0 @gow2 001e53a8
void asset_manager_add_factory(AssetManager* m, u32 type, const AssetFactory& f) {
    FactoryEntry e;
    e.type = type;
    new (&e.factory) AssetFactory(f);
    m->factories.insert_unique(e);
    if (e.factory.owner.pn) render::shared_release(e.factory.owner.pn.get());
}

// ---- AssetDirectory (vtable 0x4d9680)
const AssetHandleVt g_handle_directory_vt = {handle_derived_destruct, handle_derived_delete};   // @gow1 004d9878 @gow2 00514590

DirectoryEntry::DirectoryEntry(const DirectoryEntry& o) : stamp(o.stamp) {
    game::copy_construct(&name, &o.name);
    handle_copy(&handle, &g_handle_directory_vt, o.handle);
}

DirectoryEntry::~DirectoryEntry() {
    // StdString has no non-trivial destructor; tidy the SSO/heap buffer explicitly.
    handle_destruct(&handle);
    game::destruct(&name);
}

namespace {

// false (with an "AssetNotCached" message) when the whole name matches one of the refused patterns
// (boost::regex_match(name.c_str(), pattern), inlined: perl_matcher 0x42d3c0 / 0x415838)
// @gow1 002bf7ac @gow2 001e2984
bool name_allowed(AssetDirectory* d, const game::StdString* name) {
    for (DirectoryPattern* p = d->patterns.begin_ptr(); p != d->patterns.end_ptr(); ++p) {
        const auto* re = static_cast<const BasicRegex*>(p->px.get());
        if (!regex_match(name->myptr(), re, 0)) continue;
        // pattern.str(): the expression's text (empty for an invalid one)
        ps3std::string text;
        if (const RegexData* impl = re->impl.get())
            if (s32(impl->status) == 0) text.assign(impl->expression.get(), u32(impl->expression_len));
        core::game_log("AssetNotCached: %s - %s\n", name->myptr(), text.c_str());
        return false;
    }
    return true;
}

}  // namespace

// (external linkage: component/sync_stamp.cpp clears its date stamp through it too)
// @gow1 002f26d0 @gow2 00208648
void stamp_clear(DirectoryStamp* s) {
    for (auto& w : s->words) w = 0;
}

// a name that is already there keeps its asset
// @gow1 002bfb54 @gow2 001e2d2c
void asset_directory_add(AssetDirectory* d, AssetHandle* h, game::StdString* name) {
    if (!name_allowed(d, name)) return;
    DirectoryStamp stamp;
    stamp_clear(&stamp);
    alignas(4) u8 raw[sizeof(DirectoryEntry)];
    auto* e = reinterpret_cast<DirectoryEntry*>(raw);
    game::copy_construct(&e->name, name);
    e->stamp = stamp;
    handle_copy(&e->handle, &g_handle_directory_vt, *h);
    render::dinkum::tree_insert_unique_less(
        &d->entries, e->name, e, AssetNameLess{},
        [](DirectoryEntryMap* t, bool addleft, DirectoryEntryMap::Node* where, const DirectoryEntry* v) {
            DirectoryEntryMap::Node* n;
            directory_map_insert_at(&n, t, addleft, where, v);
            return n;
        });
    handle_destruct(&e->handle);
    game::destruct(&e->name);
}

// @gow1 002be150 @gow2 001e1328
static u32 asset_directory_type(AssetDirectory*) { return kDirectorySimple; }

// @gow1 004d9680 @gow2 00514380
const AssetDirectoryVt g_asset_directory_vt = {
    asset_directory_dtor,
    asset_directory_destroy,
    asset_directory_notify,
    asset_directory_register,
    asset_directory_add,
    asset_directory_type,
    asset_directory_find,
};

// @gow1 002be92c @gow2 001e1b04 @gow1 002bf6fc @gow2 001e28d4
void asset_directory_construct(AssetDirectory* d) {
    d->vt = &g_asset_directory_vt;
    d->entries.construct();
    d->patterns.construct();
    d->listeners.construct();
}

// adds the listener unless an equal one is there
// @gow1 002bf26c @gow2 001e2444
void asset_directory_add_listener(AssetDirectory* d, const DirectoryListener& l) {
    for (DirectoryListener* e = d->listeners.begin_ptr(); e != d->listeners.end_ptr(); ++e) {
        if (e->object.get() != l.object.get() || u32(e->fn.addr) != u32(l.fn.addr)) continue;
        if (u32(e->extra) == u32(l.extra) || !l.fn) return;
    }
    d->listeners.push_back(l);
}

// ---- PackageLoader (vtable 0x4d9930)
// takes ownership of the directory (shared_ptr reset)
// @gow1 002c47d0 @gow2 003299a0
static void package_loader_set_directory(PackageLoader* l, AssetDirectory* dir) {
    render::SharedCount* pn = render::shared_count_new(dir, &render::g_shared_count_ptr_vt2);
    render::shared_reset(l->directory, dir, pn);
}

// @gow1 0041b0c8 @gow2 0046a000
static AssetDirectory* package_loader_directory(PackageLoader* l) { return l->directory.px.get(); }
// @gow1 0041b0c0 @gow2 00469ff8
static AssetManager* package_loader_manager(PackageLoader* l) { return l->manager.get(); }

AssetNameEntry::AssetNameEntry(const AssetNameEntry& o) {
    game::copy_construct(&name, &o.name);
    handle_copy(&handle, &g_handle_base_vt, o.handle);
}

AssetNameEntry::~AssetNameEntry() {
    handle_destruct(&handle);
    game::destruct(&name);
}

bool AssetNameLess::operator()(const game::StdString& a, const game::StdString& b) const {
    const u32 la = a.size, lb = b.size;
    const s32 r = sdk::strnicmp(a.myptr(), b.myptr(), la < lb ? la : lb);
    if (r != 0) return r < 0;
    return la < lb;
}

// map insert: a name that is already there keeps its asset
// @gow1 002c490c @gow2 00329adc
static void package_loader_add_asset(PackageLoader* l, game::StdString* name, AssetHandle* h) {
    alignas(4) u8 raw[sizeof(AssetNameEntry)];
    auto* e = reinterpret_cast<AssetNameEntry*>(raw);
    game::copy_construct(&e->name, name);
    handle_copy(&e->handle, &g_handle_base_vt, *h);
    name_map_insert(&l->assets_by_name, e);
    handle_destruct(&e->handle);
    game::destruct(&e->name);
}

// the handle of a named asset; an unknown name gets a new, empty entry (loaded on its first lock)
// @gow1 002c528c @gow2 0032a45c
static void package_loader_find(AssetHandle* out, PackageLoader* l, game::StdString* name) {
    auto* node = l->assets_by_name.find(*name);
    if (node != l->assets_by_name.head.get()) {
        handle_copy(out, &g_handle_base_vt, node->value.handle);
        return;
    }
    auto* e = static_cast<AssetEntry*>(mem::alloc(sizeof(AssetEntry)));
    entry_construct_named(e, nullptr, l, name);
    AssetHandle h;
    handle_init(&h, &g_handle_base_vt, e);
    package_loader_add_asset(l, name, &h);
    handle_copy(out, &g_handle_base_vt, h);
    handle_destruct(&h);
}

const PackageLoaderVt g_package_loader_vt = {   // @gow1 004d9930 @gow2 005185f0
    package_loader_add_asset,
    package_loader_find,
    package_loader_open_set,
    package_loader_load_dependencies,
    reinterpret_cast<void (*)()>(package_loader_notify_existing),
    package_loader_set_directory,
    package_loader_directory,
    package_loader_manager};
// @gow1 002c440c @gow2 003295dc @gow1 002c42f8 @gow2 003294c8
void package_loader_construct(PackageLoader* l, AssetManager* m) {
    l->manager = m;
    l->vt = &g_package_loader_vt;
    l->assets_by_name.construct();
    l->assets.construct();
    l->directory.pn = nullptr;
    l->directory.px = nullptr;
}

}  // namespace gowc::assets
