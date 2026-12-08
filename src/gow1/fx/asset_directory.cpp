// SuperMedo God of War Collection PC - decompiled GOW1: AssetDirectory methods in the FX range
// (vt 0x4d9680). Construction / add / type remain in assets/asset_manager.cpp.
#include "gow1/assets/asset_manager.h"

#include <cstring>

#include "gow1/assets/regex_compiler.h"
#include "gow1/core/log.h"
#include "gow1/mem/heap.h"
#include "gow1/platform/sysutil_manager.h"
#include "gow1/render/shared_count.h"
#include "gow1/render/dinkum_vector.h"
#include "sdk/cxxrt.h"
#include "sdk/ps3std/alloc.h"
#include "sdk/ps3std/exception.h"

namespace gowc::assets {
namespace {

// force-reload a loaded AssetEntry (destroy object, sync load again).

// SharedCount for a heap-allocated basic_regex (8 bytes): dispose frees its guts then the blob.
// @gow1 0040b488 @gow2 003e7a58
void pattern_count_dtor(render::SharedCount* c) { c->vt = &render::g_shared_count_base_vt; }
// @gow1 0040b458 @gow2 003e7a28
void pattern_count_destroy_self(render::SharedCount* c) {
    pattern_count_dtor(c);
    mem::free_checked(c);
}
// @gow1 0040b500 @gow2 003e7ad0
void pattern_count_dispose(render::SharedCount* c) {
    void* regex = static_cast<render::SharedCountPtr*>(c)->px.get();
    if (!regex) return;
    u32 guts = *reinterpret_cast<be<u32>*>(static_cast<u8*>(regex) + 4);
    if (guts) render::shared_release_out(ptr<render::SharedCount>(guts));   // the compiled guts' count
    mem::free_checked(regex);
}
void pattern_count_destroy(render::SharedCount* c) {
    if (c) c->vt->destroy_self(c);
}
// @gow1 0040a444
void* pattern_count_get_deleter(render::SharedCount*) { return nullptr; }
// @gow1 004d96e8 @gow2 005143e8
const render::SharedCountVt g_pattern_count_vt = {
    pattern_count_dtor,
    pattern_count_destroy_self,
    pattern_count_dispose,
    pattern_count_destroy,
    pattern_count_get_deleter,
};

// @gow1 00103c68 @gow2 001de9a0  the name's first character is '$' (name.at(0): an empty name is out of range)
bool name_starts_with_dollar(const game::StdString* name) {
    if (u32(name->size) == 0) ps3std::xran();
    return u8(name->myptr()[0]) == u8('$');
}

void invoke_directory_listener(const DirectoryListener& l) {
    auto* self = reinterpret_cast<u8*>(l.object.get()) + u32(l.extra);
    const u32 fnw = u32(l.fn.addr);
    using Fn = void (*)(void*);
    if (fnw & 1u) {
        auto* vt = *reinterpret_cast<u8**>(self);
        auto* slot = reinterpret_cast<Fn*>(vt + (fnw - 1u));
        (*slot)(self);
    } else if (l.fn) {
        reinterpret_cast<Fn>(l.fn.get())(self);
    }
}

}  // namespace

// The base class (vtable 0x4d9888: the two destructors, five pure virtual slots).
// @gow1 0040a4a4 @gow2 003e6a34
void asset_directory_base_dtor(AssetDirectory* self) { self->vt = &g_asset_directory_base_vt; }
// @gow1 0040a474 @gow2 003e6a04
void asset_directory_base_destroy(AssetDirectory* self) {
    asset_directory_base_dtor(self);
    mem::free_checked(self);
}
// @gow1 004d9888 @gow2 005145a0
const AssetDirectoryVt g_asset_directory_base_vt = {
    asset_directory_base_dtor,
    asset_directory_base_destroy,
    reinterpret_cast<void (*)(AssetDirectory*)>(sdk::pure_virtual_called),
    reinterpret_cast<void (*)(AssetDirectory*, AssetHandle*)>(sdk::pure_virtual_called),
    reinterpret_cast<void (*)(AssetDirectory*, AssetHandle*, game::StdString*)>(sdk::pure_virtual_called),
    reinterpret_cast<u32 (*)(AssetDirectory*)>(sdk::pure_virtual_called),
    reinterpret_cast<DirectoryEntry* (*)(AssetDirectory*, const game::StdString*)>(sdk::pure_virtual_called),
};

// @gow1 0040c2a8 @gow2 003e8930  map<string, DirectoryEntry>::_Erase(subtree): each entry destroyed (handle, name), every
// node freed
void directory_map_erase_subtree(DirectoryEntryMap* m, DirectoryEntryMap::Node* n) { m->erase_subtree(n); }

// @gow1 004121a8 @gow2 003ee830  map<string, DirectoryEntry>::_Insert(addleft, where, value); *out = the new node
void directory_map_insert_at(DirectoryEntryMap::Node** out, DirectoryEntryMap* m, bool addleft,
                             DirectoryEntryMap::Node* where, const DirectoryEntry* value) {
    *out = m->insert_at(addleft, where, *value);
}

[[noreturn]] static void pattern_vec_xlen() { ps3std::throw_length_error("vector<T> too long"); }

// vector<shared_ptr<regex>>::_Insert_n(where, count, val)
static void pattern_vec_insert_n(ps3std::vector<DirectoryPattern>* v, DirectoryPattern* where, u32 count,
                                 const DirectoryPattern* val) {
    render::dinkum::insert_n(v, where, count, *val, pattern_vec_xlen);
}

// @gow1 004146a8 @gow2 003f0d30  vector<shared_ptr<regex>>::insert(where, val): _Insert_n(where, 1, val); *out = the
// inserted element (the offset kept across a reallocation)
void pattern_vec_insert(DirectoryPattern** out, ps3std::vector<DirectoryPattern>* v, DirectoryPattern* where,
                        const DirectoryPattern* val) {
    const u32 off = v->size() == 0 ? 0u : u32(where - v->begin_ptr());
    pattern_vec_insert_n(v, where, 1, val);
    *out = v->begin_ptr() + off;
}

// The listeners' buffer freed, every pattern let go and its buffer freed, the entry map erased and its head
// freed, then the base vtable.
// @gow1 002bebdc @gow2 001e1db4 @gow1 002bedd0 @gow2 001e1fa8
void asset_directory_dtor(AssetDirectory* self) {
    self->vt = &g_asset_directory_vt;
    if (DirectoryListener* p = self->listeners.first.get()) mem::free_checked(p);
    self->listeners.end = nullptr;
    self->listeners.first = nullptr;
    self->listeners.last = nullptr;

    if (DirectoryPattern* f = self->patterns.first.get()) {
        for (DirectoryPattern* p = f; p != self->patterns.last.get(); ++p)
            if (render::SharedCount* pn = p->pn.get()) render::shared_release_out(pn);
        mem::free_checked(self->patterns.first.get());
    }
    self->patterns.first = nullptr;
    self->patterns.last = nullptr;
    self->patterns.end = nullptr;

    DirectoryEntryMap::Node* h = self->entries.head.get();
    directory_map_erase_subtree(&self->entries, h->parent.get());
    self->entries.size = 0;
    h->parent = h;
    h->left = h;
    h->right = h;
    mem::free_checked(self->entries.head.get());
    self->entries.head = nullptr;
    self->entries.size = 0;

    self->vt = &g_asset_directory_base_vt;
}

// @gow1 002be9dc @gow2 001e1bb4
void asset_directory_destroy(AssetDirectory* self) {
    asset_directory_dtor(self);
    mem::free_checked(self);
}

// @gow1 002be15c @gow2 001e1334
void asset_directory_remove_listener(AssetDirectory* d, const DirectoryListener* key) {
    DirectoryListener* begin = d->listeners.begin_ptr();
    DirectoryListener* end = d->listeners.end_ptr();
    if (!begin || begin == end) return;

    const void* key_obj = key->object.get();
    const u32 key_fn = u32(key->fn.addr);
    const u32 key_extra = u32(key->extra);

    for (DirectoryListener* it = begin; it != end; ++it) {
        if (it->object.get() != key_obj || u32(it->fn.addr) != key_fn) continue;
        if (u32(it->extra) != key_extra && key_fn != 0) continue;

        DirectoryListener* dst = it;
        for (DirectoryListener* src = it + 1; src != end; ++src, ++dst) {
            dst->object = src->object;
            dst->fn = src->fn;
            dst->extra = src->extra;
        }
        d->listeners.last = d->listeners.last.get() - 1;
        return;
    }
}

// @gow1 002be6c4 @gow2 001e189c
DirectoryEntry* asset_directory_find(AssetDirectory* d, const game::StdString* name) {
    auto* n = d->entries.find(*name);
    if (!n || n->isnil) return nullptr;
    return &n->value;
}

// If `name` starts with '$' and is registered, log and force-reload its entry.
// @gow1 002be220 @gow2 001e13f8
bool asset_directory_reload_dollar(AssetDirectory* d, const game::StdString* name) {
    if (!name_starts_with_dollar(name)) return false;
    DirectoryEntry* e = asset_directory_find(d, name);
    if (!e) return false;
    core::game_log("%s has been updated, reloading.\n", name->myptr());
    if (AssetEntry* ae = e->handle.entry.get()) entry_reload(ae);
    return true;
}

// Walk every entry; when any '$' name reloads, invoke every directory listener.
// Gated on sysutil._14 == 0 && sysutil._15 != 0 (media/cache notify window).
// @gow1 002be4a0 @gow2 001e1678
void asset_directory_notify(AssetDirectory* d) {
    platform::SysutilBase* sys = platform::g_sysutil.get();
    if (!sys || sys->_14 != 0 || sys->_15 == 0) return;

    bool any = false;
    using Node = decltype(d->entries)::Node;
    Node* head = d->entries.head.get();
    for (Node* n = head->left.get(); n != head; n = decltype(d->entries)::next(n)) {
        if (asset_directory_reload_dollar(d, &n->value.name)) any = true;
    }
    if (!any) return;

    DirectoryListener* begin = d->listeners.begin_ptr();
    DirectoryListener* end = d->listeners.end_ptr();
    if (!begin || begin == end) return;
    for (DirectoryListener* it = begin; it != end; ++it) invoke_directory_listener(*it);
}

// Compile `pattern` as a boost::regex and push it onto the refused-name list.
// @gow1 002bf020 @gow2 001e21f8
void asset_directory_add_pattern(AssetDirectory* d, const game::StdString* pattern) {
    const char* s = pattern->myptr();
    void* regex = mem::alloc(8);
    reinterpret_cast<be<u32>*>(regex)[0] = 0;
    reinterpret_cast<be<u32>*>(regex)[1] = 0;
    assets::basic_regex_do_assign(static_cast<assets::BasicRegex*>(regex), s, s + std::strlen(s),
                                  0x310300u);   // extended | icase | collate | no_escape_in_lists ...

    DirectoryPattern p;
    p.px = regex;
    p.pn = render::shared_count_new(regex, &g_pattern_count_vt);
    DirectoryPattern* at;
    pattern_vec_insert(&at, &d->patterns, d->patterns.end_ptr(), &p);
}   // ~p lets go of the local reference

// Register (or keep) the handle under its entry's name - AssetDirectory vt+0x0c.
// @gow1 002c046c @gow2 001e3644
void asset_directory_register(AssetDirectory* d, AssetHandle* h) {
    AssetEntry* e = h->entry.get();
    AssetHandle tmp;
    handle_copy(&tmp, &g_handle_directory_vt, *h);
    if (!tmp.locked) {
        entry_lock(tmp.entry.get());
        tmp.locked = 1;
    }
    asset_directory_add(d, &tmp, &e->name);
    handle_destruct(&tmp);
}

}  // namespace gowc::assets

