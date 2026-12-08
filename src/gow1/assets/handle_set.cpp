// SuperMedo God of War Collection PC - decompiled GOW1: package handle sets (see handle_set.h).
#include "gow1/assets/handle_set.h"

#include <new>

#include "gow1/assets/asset_manager.h"
#include "gow1/mem/heap.h"
#include "gow1/render/dinkum_vector.h"
#include "sdk/libc.h"
#include "sdk/ps3std/exception.h"

namespace gowc::assets {

namespace {

// the list's element as the game's inline members treat it: always the base handle class
struct BaseHandle : AssetHandle {
    BaseHandle(const BaseHandle& from) { handle_copy(this, &g_handle_base_vt, from); }
    // operator=: the old entry unlocked and released (deleted with its last reference), the new one
    // referenced and, when `from` holds a lock, locked (no self-assignment check)
    BaseHandle& operator=(const BaseHandle& from) {
        if (locked) {
            entry_unlock(entry.get());
            locked = 0;
        }
        AssetEntry* old = entry.get();
        if (entry_release(old) == 0 && old) {
            entry_destruct(old);
            mem::free_checked(old);
        }
        AssetEntry* e = from.entry.get();
        entry = e;
        e->refs = s32(e->refs) + 1;
        if (from.locked && !locked) {
            entry_lock(e);
            locked = 1;
        }
        return *this;
    }
    ~BaseHandle() { handle_destruct(this); }
};
static_assert(sizeof(BaseHandle) == sizeof(AssetHandle));

ps3std::vector<BaseHandle>* as_base(ps3std::vector<AssetHandle>* v) {
    return reinterpret_cast<ps3std::vector<BaseHandle>*>(v);
}

// vector<AssetHandle>::_Xlen (inline in 0x371820)
void handle_vec_xlen() { ps3std::throw_length_error("vector<T> too long"); }

// the strings compare equal ignoring case (the library's compare: the common length, then the lengths)
bool same_name(const game::StdString& a, const game::StdString& b) {
    const u32 na = a.size, nb = b.size;
    const u32 n = na < nb ? na : nb;
    if (n != 0 && sdk::strnicmp(a.myptr(), b.myptr(), n) != 0) return false;
    return na == nb;
}

// a handle in the list is the named package's
bool listed(HandleSet* s, const game::StdString& name) {
    for (AssetHandle* h = s->list.first.get(), *e = s->list.last.get(); h != e; ++h)
        if (same_name(h->entry->name, name)) return true;
    return false;
}

}  // namespace

// @gow1 00371820 @gow2 003f7a68
void handle_vec_insert_n(ps3std::vector<AssetHandle>* v, AssetHandle* where, u32 count, const AssetHandle* val) {
    render::dinkum::insert_n(as_base(v), static_cast<BaseHandle*>(where), count, *static_cast<const BaseHandle*>(val),
                             handle_vec_xlen);
}

// @gow1 001081c8 @gow2 001e8fe0  @gow1 00108334 @gow2 001e914c  the package's handle (as a base handle), and the list with it alone
void handle_set_construct(HandleSet* s, const AssetHandle* h) {
    s->vt = &g_handle_set_vt;
    handle_copy(&s->main, &g_handle_base_vt, *h);
    s->collected = 0;
    s->locked = 0;
    s->ready = 0;
    s->list.construct();
    handle_vec_insert_n(&s->list, nullptr, 1, h);
}

// @gow1 00107c10 @gow2 001e8a28  @gow1 001075bc @gow2 001e83d4  the list's handles destroyed through their vtables, then the package's
void handle_set_destruct(HandleSet* s) {
    s->vt = &g_handle_set_vt;
    if (AssetHandle* f = s->list.first.get()) {
        for (AssetHandle *h = f, *e = s->list.last.get(); h != e; ++h) h->vt->dtor(h);
        mem::free_checked(s->list.first.get());
    }
    s->list.construct();
    handle_destruct(&s->main);
}

// @gow1 001078e0 @gow2 001e86f8
void handle_set_delete(HandleSet* s) {
    handle_set_destruct(s);
    mem::free_checked(s);
}

const HandleSetVt g_handle_set_vt = {handle_set_destruct, handle_set_delete};   // @gow1 004d39d0 @gow2 00514648

// @gow1 001084a0 @gow2 001e92b8  for each package in name's dependency list (asked of the package entry's owner, the
// loader) that is not in the list yet: its own dependencies first, then (still missing) its handle appended
void handle_set_collect(HandleSet* s, const game::StdString* name) {
    auto* loader = static_cast<PackageLoader*>(s->main.entry->owner.get());
    ps3std::vector<ps3std::string>* deps = loader->vt->load_dependencies(loader, name);
    for (ps3std::string* d = deps->first.get(); d != deps->last.get(); ++d) {
        auto* dep = reinterpret_cast<game::StdString*>(d);
        if (listed(s, *dep)) continue;
        handle_set_collect(s, dep);
        if (listed(s, *dep)) continue;
        AssetHandle tmp;
        loader->vt->find(&tmp, loader, dep);
        render::dinkum::push_back(as_base(&s->list), static_cast<const BaseHandle&>(tmp),
                                  [](ps3std::vector<BaseHandle>* v, BaseHandle* where, u32 n, const BaseHandle* val) {
                                      handle_vec_insert_n(reinterpret_cast<ps3std::vector<AssetHandle>*>(v), where, n, val);
                                  });
        handle_destruct(&tmp);
    }
}

// @gow1 00108c4c @gow2 001e9a64
void handle_set_collect_once(HandleSet* s, const game::StdString* name) {
    if (s->collected) return;
    s->collected = 1;
    handle_set_collect(s, name);
}

// @gow1 00108c6c @gow2 001e9a84  the dependencies collected (once), then every handle not locked yet locked
void handle_set_lock(HandleSet* s) {
    if (s->locked) return;
    handle_set_collect_once(s, &s->main.entry->name);
    for (AssetHandle* h = s->list.first.get(); h != s->list.last.get(); ++h) {
        if (h->locked) continue;
        entry_lock(h->entry.get());
        h->locked = 1;
    }
    s->locked = 1;
}

// @gow1 00107020 @gow2 001e7e38
void handle_set_unlock(HandleSet* s) {
    if (!s->locked) return;
    for (AssetHandle* h = s->list.first.get(); h != s->list.last.get(); ++h) {
        if (!h->locked) continue;
        entry_unlock(h->entry.get());
        h->locked = 0;
    }
    s->ready = 0;
    s->locked = 0;
}

// @gow1 001067a8 @gow2 001e75c0
u8 handle_set_locked(const HandleSet* s) { return s->locked; }

namespace {
// every entry in the list holds its object (remembered in `ready`)
u8 check_ready(HandleSet* s) {
    u8 r = 1;
    for (AssetHandle* h = s->list.first.get(); h != s->list.last.get(); ++h)
        if (!h->entry->object) {
            r = 0;
            break;
        }
    s->ready = r;
    return r;
}
}  // namespace

// @gow1 001067b0 @gow2 001e75c8  locked and every object loaded
u8 handle_set_ready(HandleSet* s) {
    if (!s->locked) return 0;
    if (s->ready) return 1;
    return check_ready(s);
}

// @gow1 00106c4c @gow2 001e7a64  locked, but not every object loaded yet (0 when not locked)
u8 handle_set_loading(HandleSet* s) {
    if (!s->locked || s->ready) return 0;
    return check_ready(s) ^ 1;
}

// @gow1 002c51b0 @gow2 0032a380
HandleSet* package_loader_open_set(HandleSet* out, PackageLoader* self, game::StdString* name) {
    AssetHandle tmp;
    self->vt->find(&tmp, self, name);
    handle_set_construct(out, &tmp);
    handle_destruct(&tmp);
    return out;
}

// @gow1 00106d48 @gow2 001e7b60  @gow1 00106cdc @gow2 001e7af4  an entry for `object` (a plain allocation) owned by `owner`
void entry_construct_owned(AssetEntry* e, AssetObject* object, void* owner, const game::StdString* name) {
    entry_construct_copy(e, object, owner, name);
    e->flags = u32(e->flags) | 2;
}

// @gow1 00106db4 @gow2 001e7bcc
void entry_construct_copy(AssetEntry* e, AssetObject* object, void* owner, const game::StdString* name) {
    e->object = object;
    e->flags = 0;
    e->refs = 0;
    e->locks = 0;
    e->owner = owner;
    game::copy_construct(&e->name, name);
}

// @gow1 00106a3c @gow2 001e7854  the object destroyed (or freed) and the load-requested bit cleared
void entry_unload(AssetEntry* e) {
    if (u32(e->flags) & 2) {
        sdk::free(e->object.get());
    } else if (AssetObject* obj = e->object.get()) {
        obj->vt->destroy(obj);
    }
    e->object = nullptr;
    e->flags = u32(e->flags) & ~1u;
}

}  // namespace gowc::assets
