// SuperMedo God of War Collection PC - decompiled GOW1: asset entries and handles (see asset_handle.h).
#include "gow1/assets/asset_handle.h"

#include "gow1/mem/heap.h"
#include "sdk/libc.h"

namespace gowc::assets {

void handle_destruct_vt(void* h) { handle_destruct(static_cast<AssetHandle*>(h)); }

// the deleting destructor of the base handle (handle_destruct inlined, then the handle is freed)
// @gow1 00370c08
void handle_delete(void* h) {
    handle_destruct(static_cast<AssetHandle*>(h));
    mem::free_checked(h);
}

// The derived handles' destructors: each stores its own vtable (and, for the font handle, its base's)
// before the base destructor stores 0x4d39e0; those stores are dead, so only the base destructor is left.
// @gow1 003ace3c @gow2 003b78e4  @gow1 003ad114 @gow2 003b7bbc  @gow1 003acfa8 @gow2 003b7a50  @gow1 003ad288 @gow2 003b7e60  @gow1 0040bb98 @gow2 003e8168  @gow1 003ae860 @gow2 003b9628 (mesh)
void handle_derived_destruct(void* h) { handle_destruct(static_cast<AssetHandle*>(h)); }
// @gow1 003acd80 @gow2 003b7828  @gow1 003ad058 @gow2 003b7b00  @gow1 003aceec @gow2 003b7994  @gow1 003ad1c4 @gow2 003b7c6c  @gow1 0040b5bc @gow2 003e7b8c  @gow1 003ae7a4 @gow2 003b956c (mesh)  @gow2 003a5e00 (a GOW2-only handle, base table only)
void handle_derived_delete(void* h) {
    handle_destruct(static_cast<AssetHandle*>(h));
    mem::free_checked(h);
}

const AssetHandleVt g_handle_base_vt = {handle_destruct_vt, handle_delete};             // @gow1 004d39e0 @gow2 00511e60
const AssetHandleVt g_handle_ctxr_vt = {handle_derived_destruct, handle_derived_delete};   // @gow1 004d7d08 @gow2 00512d70
const AssetHandleVt g_handle_cfon_vt = {handle_derived_destruct, handle_derived_delete};   // @gow1 004d7ce0 @gow2 00512d18
const AssetHandleVt g_handle_cfx_vt = {handle_derived_destruct, handle_derived_delete};    // @gow1 004d7d18 @gow2 00512d80
const AssetHandleVt g_handle_font_vt = {handle_derived_destruct, handle_derived_delete};   // @gow1 004d7cd0 @gow2 00512d08

namespace {

// the owner's loader: owner->vt[0x1c]() returns it; its slot 0xc requests a load, 0x10 cancels one
struct Loader;
struct LoaderVt {
    void* _00[2];
    void (*load)(Loader* self, AssetEntry* e);      // 0x08 synchronous
    void (*request)(Loader* self, AssetEntry* e);   // 0x0c
    void (*cancel)(Loader* self, AssetEntry* e);    // 0x10
};
struct Loader {
    bep<const LoaderVt> vt;
};
struct Owner;
struct OwnerVt {
    void* _00[7];
    Loader* (*loader)(Owner* self);   // 0x1c
};
struct Owner {
    bep<const OwnerVt> vt;
};
Loader* loader_of(AssetEntry* e) {
    auto* o = static_cast<Owner*>(e->owner.get());
    return o->vt->loader(o);
}

// the last reference or lock is gone: destroy the object, or cancel the load
void drop(AssetEntry* e) {
    if (AssetObject* obj = e->object.get()) {
        if (u32(e->flags) & 2) sdk::free(obj);
        else obj->vt->destroy(obj);
        e->object = nullptr;
        e->flags = u32(e->flags) & ~1u;
    } else if (u32(e->flags) & 1) {
        Loader* l = loader_of(e);
        l->vt->cancel(l, e);
        e->flags = u32(e->flags) & ~1u;
    }
}

}  // namespace

// @gow1 00106b58 @gow2 001e7970  a loaded object reloaded: destroyed (or freed), the request bit cleared and the loader's
// synchronous load run on the entry (nothing when no object is loaded; the stale pointer stays until the load
// replaces it, as on the PS3)
void entry_reload(AssetEntry* e) {
    AssetObject* obj = e->object.get();
    if (!obj) return;
    if (u32(e->flags) & 2) sdk::free(obj);
    else obj->vt->destroy(obj);
    e->flags = u32(e->flags) & ~1u;
    Loader* l = loader_of(e);
    l->vt->load(l, e);
}

// the name starts as a copy of the global empty string (0x5626dc)
// @gow1 001099fc @gow2 001ea814
void entry_construct(AssetEntry* e, AssetObject* object) {
    e->refs = 0;
    e->locks = 0;
    e->owner = nullptr;
    e->object = object;
    e->flags = 0;
    e->name.size = 0;
    e->name.res = game::StdString::kBufSize - 1;
    e->name.bx.buf[0] = 0;
}

// @gow1 00107f30 @gow2 001e8d48
void entry_construct_named(AssetEntry* e, AssetObject* object, void* owner, const game::StdString* name) {
    e->refs = 0;
    e->locks = 0;
    e->owner = owner;
    e->object = object;
    e->flags = 0;
    e->name.size = 0;
    e->name.res = game::StdString::kBufSize - 1;
    e->name.bx.buf[0] = 0;
    game::assign(&e->name, name);
}

// @gow1 00106b00 @gow2 001e7918  @gow1 00106b2c @gow2 001e7944
void entry_destruct(AssetEntry* e) { game::destruct(&e->name); }

// @gow1 001065f0 @gow2 001e7408
void entry_lock(AssetEntry* e) {
    e->locks = s32(e->locks) + 1;
    if (e->object || (u32(e->flags) & 1)) return;
    Loader* l = loader_of(e);
    l->vt->request(l, e);
    if (!e->object) e->flags = (u32(e->flags) & ~1u) | 1;
}

// @gow1 00106ed0 @gow2 001e7ce8
void entry_unlock(AssetEntry* e) {
    const s32 n = s32(e->locks) - 1;
    e->locks = n;
    if (n == 0) drop(e);
}

// @gow1 001066c8 @gow2 001e74e0  @gow1 00106e00 @gow2 001e7c18
AssetObject* entry_get(AssetEntry* e) {
    if (!e->object) {
        Loader* l = loader_of(e);
        l->vt->load(l, e);
    }
    e->flags = u32(e->flags) & ~1u;
    return e->object.get();
}

// @gow1 001070d0 @gow2 001e7ee8
s32 entry_release(AssetEntry* e) {
    const s32 n = s32(e->refs) - 1;
    e->refs = n;
    if (n != 0) return n;
    drop(e);
    return s32(e->refs);
}

void handle_init(AssetHandle* h, const AssetHandleVt* vt, AssetEntry* e) {
    h->vt = &g_handle_base_vt;
    h->entry = e;
    h->locked = 0;
    e->refs = s32(e->refs) + 1;
    h->vt = vt;
}

void handle_copy(AssetHandle* h, const AssetHandleVt* vt, const AssetHandle& from) {
    h->vt = &g_handle_base_vt;
    AssetEntry* e = from.entry.get();
    h->entry = e;
    h->locked = 0;
    e->refs = s32(e->refs) + 1;
    if (from.locked) {
        entry_lock(e);
        h->locked = 1;
    }
    h->vt = vt;
}

// the base class destructor (the derived ones are inline)
// @gow1 00370dbc @gow2 003a5d58
void handle_destruct(AssetHandle* h) {
    h->vt = &g_handle_base_vt;
    if (h->locked) {
        entry_unlock(h->entry.get());
        h->locked = 0;
    }
    AssetEntry* e = h->entry.get();
    const s32 left = entry_release(e);
    if (left == 0) {
        if (e) {
            entry_destruct(e);
            mem::free_checked(e);
        }
        h->entry = nullptr;
    }
}

}  // namespace gowc::assets
