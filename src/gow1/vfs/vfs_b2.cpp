// SuperMedo God of War Collection PC - decompiled GOW1: VFS pieces next to vfs.cpp that
// nothing in GOW1 calls: the global cursor's wrappers, a variable lookup, removing objects by path, the
// cursor's first / last / next / previous constructed child, a child by name hash, the "VFS/GameArt" name,
// and the tweak member-link pool's teardown.
#include <cstring>

#include "gow1/vfs/vfs.h"

extern "C" {
extern char g_0052b768[12];                            // "VFS/GameArt", written on first use (0xff before)
extern gowc::bep<gowc::mem::Pool> g_006d09a4;          // the tweak templates' member links (tweak_template.cpp)
}

namespace gowc::vfs {

namespace {
Cursor* cur() { return g_vfs.cursor.get(); }
// the remove slot of a directory (slot 0x14)
void dir_remove_child(Dir* d, Object* child) { d->vt->remove(d, child); }
}  // namespace

// @gow1 001c77cc  the cursor's current object: its directory's first child (none: null)
void cursor_first(Cursor* c) {
    Dir* d = c->dir.get();
    c->current = d->vt->count(d) > 0 ? d->vt->child(d, 0) : nullptr;
}

// @gow1 001c7874  ... its last child
void cursor_last(Cursor* c) {
    Dir* d = c->dir.get();
    if (d->vt->count(d) > 0) {
        Dir* e = c->dir.get();
        c->current = e->vt->child(e, e->vt->count(e) - 1);
    } else {
        c->current = nullptr;
    }
}

// @gow1 001c7c58  the cursor moves to the next constructed child (flags bit 31) after the current one; at
// the end with `wrap` it goes to the first child (not checked), else it stays
void cursor_next(Cursor* c, s32 wrap) {
    const s16 from = s16(dir_index_of(c->dir.get(), c->current.get()) + 1);
    Dir* d = c->dir.get();
    const s16 n = d->vt->count(d);
    if (n <= from) {
        if (wrap != 0) cursor_first(c);
        return;
    }
    for (s16 i = from; i < n; i++) {
        Dir* e = c->dir.get();
        Object* o = e->vt->child(e, i);
        if (s32(u32(o->flags)) < 0) {
            c->current = o;
            return;
        }
    }
}

// @gow1 001c81fc  ... the previous one; before the first with `wrap` it goes to the last child
void cursor_prev(Cursor* c, s32 wrap) {
    const s16 from = s16(dir_index_of(c->dir.get(), c->current.get()) - 1);
    if (from < 0) {
        if (wrap != 0) cursor_last(c);
        return;
    }
    for (s16 i = from; i >= 0; i--) {
        Dir* e = c->dir.get();
        Object* o = e->vt->child(e, i);
        if (s32(u32(o->flags)) < 0) {
            c->current = o;
            return;
        }
    }
}

// @gow1 001c52f8  every non-directory below `d` removed (directories (types 3, 5, 6) are kept, emptied the
// same way), last child first
void dir_remove_leaves(Dir* d) {
    for (s32 i = d->vt->count(d) - 1; i >= 0; i--) {
        Object* o = d->vt->child(d, i);
        const u32 t = o->type();
        if (t == kTypeDir || t == kTypeGroup || t == kTypeDir5)
            dir_remove_leaves(static_cast<Dir*>(o));
        else
            d->vt->remove(d, o);
    }
}

// @gow1 001c5c9c  a child by name hash (the hash of "..": the parent), searched from `start` and wrapping
// around like dir_find (the hashes compared as they are)
Object* dir_find_hashed(Dir* d, u32 hash, s16 start, be<u16>* index) {
    if (index) *index = 0;
    if (name_hash("..", 0) == hash) return d->parent.get();
    const s32 count = d->vt->count(d);
    s32 from = start > 0 ? start : 0;
    if (count <= from) from = count;
    for (s32 i = from; i < count; ++i) {
        Object* o = d->vt->child(d, i);
        if (u32(o->hash) == hash) {
            if (index) *index = u16(i);
            return o;
        }
    }
    for (s32 i = 0; i < from; ++i) {
        Object* o = d->vt->child(d, i);
        if (u32(o->hash) == hash) {
            if (index) *index = u16(i);
            return o;
        }
    }
    return nullptr;
}

// @gow1 001c7da0  the variable (type 4) at `path`, or null
Object* cursor_find_var(Cursor* c, const char* path) {
    if (cursor_find_from(c, path, c->dir.get(), 0, nullptr) == nullptr) return nullptr;
    const char* name = cursor_walk(c, path, false);
    Object* o = dir_find(c->dir.get(), name, 0, nullptr);
    if (o != nullptr && (u32(o->flags) & 0x78000000u) == 0x20000000u) return o;
    return nullptr;
}

// @gow1 001c7e94  the directory at `path` emptied of everything but directories (its parent looked up and
// not used)
void cursor_remove_leaves(Cursor* c, const char* path) {
    cursor_walk(c, path, true);
    Dir* d = c->dir.get();
    dir_find(d, "..", 0, nullptr);
    dir_remove_leaves(d);
}

// @gow1 001c7ef4  the directory at `path` removed from its parent; the cursor back at the root's first
// child
void cursor_remove_dir(Cursor* c, const char* path) {
    const char* name = cursor_walk(c, path, true);
    auto* parent = static_cast<Dir*>(dir_find(c->dir.get(), "..", 0, nullptr));
    Object* o = dir_find(parent, name, 0, nullptr);
    dir_remove_child(parent, o);
    cursor_set_dir(c, c->root.get());
    cursor_first(c);
}

// @gow1 001c7fb0  the object at `path` removed from its directory
void cursor_remove(Cursor* c, const char* path) {
    const char* name = cursor_walk(c, path, false);
    Object* o = dir_find(c->dir.get(), name, 0, nullptr);
    dir_remove_child(c->dir.get(), o);
}

// @gow1 001c8024  (GOW2 0x3a0fe4 is a different function: game/reactive2.cpp reactive8_set_byte_3e8_2) an object added to the cursor's directory
void cursor_add(Cursor* c, Object* o) { dir_add(c->dir.get(), o); }

// ---- the same on the global cursor (0x6d0958)

// @gow1 001c447c
Object* find_var(const char* path) { return cursor_find_var(cur(), path); }
// @gow1 001c44b0
void remove_leaves(const char* path) { cursor_remove_leaves(cur(), path); }
// @gow1 001c44e0
void remove_dir(const char* path) { cursor_remove_dir(cur(), path); }
// @gow1 001c4510
void remove(const char* path) { cursor_remove(cur(), path); }
// @gow1 001c4540  the object at `path` from the cursor's directory
Object* find_here(const char* path) {
    Cursor* c = cur();
    return cursor_find_from(c, path, c->dir.get(), 0, nullptr);
}

// @gow1 001c4580  the object `name` in directory `path` ("path/name")
Object* find_in(const char* path, const char* name) {
    char buf[0x88];
    std::strcpy(buf, path);
    const size_t n = std::strlen(buf);
    buf[n + 1] = 0;
    buf[n] = '/';
    std::strcat(buf, name);   // @lib gow1 00323894 strcat
    return find_here(buf);
}

// @gow1 001c4808  "VFS/GameArt" (built in its buffer on first use)
const char* game_art_root() {
    if (g_0052b768[0] != char(-1)) return g_0052b768;
    std::memcpy(g_0052b768, "VFS/GameArt", 12);
    return g_0052b768;
}

// @gow1 001c85f4  the tweak templates' member-link pool destroyed
void tweak_links_pool_destroy() {
    mem::pool_destroy(g_006d09a4.get());
    g_006d09a4 = nullptr;
}

}  // namespace gowc::vfs
