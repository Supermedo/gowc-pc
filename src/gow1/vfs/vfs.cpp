// SuperMedo God of War Collection PC - decompiled GOW1: the VFS core (see vfs.h).
#include "gow1/vfs/vfs.h"
#include "gow1/vfs/tweak_template.h"

#include <cstring>

// not decompiled yet
extern "C" {
}

namespace gowc::vfs {

State g_vfs;   // @gow1 006d0924
be<u32> g_vfs_loading;   // @gow1 006d0964 set while a level record VFS payload is parsed

void sound_vars_init();   // system_vars.cpp
void flash_vars_init();

namespace {

const char kDebugDir[] = "/Debug";   // (0x5316f4 points at it)

struct ListPools {
    bep<mem::Pool> small;   // 0x6d0970 12-byte entries
    bep<mem::Pool> nodes;   // 0x6d0974 list nodes
};
ListPools g_list_pools;   // @gow1 006d0970

// the child arrays: 4, 8, 16, 32, 64, 128, 270 and 650 entries
bep<mem::Pool> g_child_pools[8];   // @gow1 006d097c
const u16 kChildCapacity[8] = {4, 8, 16, 32, 64, 128, 270, 650};
const u16 kChildBytes[8] = {0x10, 0x20, 0x40, 0x80, 0x100, 0x200, 0x438, 0xa28};

const u32 kClassSize[12] = {12, 24, 36, 128, 256, 800, 2800, 6144, 10240, 14336, 26952, 53100};   // 0x478238
const u16 kClassCount[12] = {1000, 1950, 2900, 635, 80, 62, 21, 8, 9, 2, 6, 1};                    // 0x478268

bool names_fold(const Object* o) {
    const u32 t = o->type();
    return t == kTypeDir || t == kTypeGroup || t == kTypeDir5;
}




}  // namespace

// @gow1 001c795c  the next path element into 'out'; what follows its '/', or null at the end
const char* path_element(char* out, const char* path) {
    for (;; ++path, ++out) {
        *out = *path;
        if (*path == '/') {
            *out = 0;
            return path + 1;
        }
        if (*path == 0) return nullptr;
    }
}

namespace {

// @gow1 001c51a8
void list_pools_init() {
    g_list_pools.nodes = pool_for(8);
    g_list_pools.small = pool_for(0xc);
}
// @gow1 001c5bf4
void child_pools_init() {
    for (int i = 0; i < 8; ++i) g_child_pools[i] = pool_for(kChildBytes[i]);
}

Dir* new_dir(Dir* parent, const char* name, u32 type) {
    auto* d = static_cast<Dir*>(mem::pool_alloc(pool_for(sizeof(Dir))));
    dir_construct(d, parent, name, type);
    dir_add(parent, d);
    return d;
}

// @gow1 001c82fc  the system directories and their variables
void system_dirs_init() {
    g_vfs.owner = nullptr;
    make_dir("/System");
    make_group(kDebugDir);
    sound_vars_init();
    flash_vars_init();
    g_vfs.owner = nullptr;
}

}  // namespace

// ---- Dir (vtable 0x4d6d70)
// @gow1 0034d024
void dir_open(Dir*) {}
// @gow1 0034d028
Object* dir_child(Dir* d, s32 i) { return d->children.get()[i].get(); }
// @gow1 0034d040
s16 dir_count(Dir* d) { return s16(u16(d->child_count)); }

// @gow1 001c5b8c  child i taken out of the list (the later ones move down), nothing else told
void dir_erase_quiet(Dir* d, s32 i) {
    bep<Object>* at = d->children.get() + i;
    std::memmove(at, at + 1, u32((s32(u16(d->child_count)) - i) * 4 - 4));   // @lib gow1 0031c5ec memmove
    d->child_count = u16(u16(d->child_count) - 1);
}

const ObjectVt g_object_vt = {object_destruct, object_destruct, object_set_name, object_set_hash};   // @gow1 004d6dc0
const ObjectVt g_dir_vt = {dir_destruct, dir_destroy, object_set_name, object_set_hash, dir_remove_at,
                           dir_remove, dir_open, dir_child, dir_count, dir_erase_at, dir_erase_quiet};   // @gow1 004d6d70

// ---- Object (vtable 0x4d6dc0)
// @gow1 001c757c
void object_set_name(Object* o, const char* name) {
    if (!name) {
        o->hash = 0xffffffffu;
        return;
    }
    o->hash = names_fold(o) ? name_hash_nocase(name, 0) : name_hash(name, 0);
}
// @gow1 001c755c @gow1 00034eb0 @gow2 0003dc7c
void object_set_hash(Object* o, u32 hash) { o->hash = hash; }

// @gow1 001b6928
u32 name_hash(const char* s, u32 h) {
    for (; *s; ++s) h = h * 0x7f + u32(s32(s8(*s)));
    return h;
}
// @gow1 001b695c
u32 name_hash_nocase(const char* s, u32 h) {
    for (; *s; ++s) {
        s8 c = s8(*s);
        if (u8(c - 'a') < 26) c = s8(c - 0x20);
        h = h * 0x7f + u32(s32(c));
    }
    return h;
}

// @gow1 001c42ec  the pool of the smallest class holding 'size' (all twelve made on first use)
mem::Pool* pool_for(u32 size) {
    for (int i = 0; i < 12; ++i) {
        if (size > kClassSize[i]) continue;
        if (!g_vfs.pools[i]) {
            for (int k = 11; k >= 0; --k)
                g_vfs.pools[k] = mem::pool_create(g_vfs.heap.get(), kClassSize[k], kClassCount[k], 0, 0x10);
        }
        return g_vfs.pools[i].get();
    }
    return nullptr;
}

// @gow1 001c5154
void list_push(bep<ListNode>* list, Object* o) {
    auto* n = static_cast<ListNode*>(mem::pool_alloc(g_list_pools.nodes.get()));
    n->value = o;
    n->next = *list;
    *list = n;
}

// @gow1 001c74d4 @gow1 001c74c4 (and 0x1c746c)
void object_construct(Object* o, const char* name, u32 type) {
    o->vt = &g_object_vt;
    o->flags = (u32(o->flags) & 0x07ffffffu) | ((type << 27) & 0x78000000u) | 0x80000000u;
    o->vt->set_name(o, name);
}

// @gow1 001c754c @gow1 001c753c (and 0x1c74e4)  named by a hash
void object_construct_hashed(Object* o, u32 hash, u32 type) {
    o->vt = &g_object_vt;
    o->flags = (u32(o->flags) & 0x07ffffffu) | ((type << 27) & 0x78000000u) | 0x80000000u;
    o->vt->set_hash(o, hash);
}

// the Dir constructor as 0x1c4678 / 0x1c65d4 / 0x1c6744 inline it
void dir_construct(Dir* d, Dir* parent, const char* name, u32 type) {
    object_construct(d, name, type);
    d->children = nullptr;
    d->child_count = 0;
    d->capacity = 0;
    d->vt = &g_dir_vt;
    d->parent = parent;
    d->_1c = -1;
    d->dirty = 0;
    d->cursor = -1;
    auto* owner = reinterpret_cast<bep<ListNode>*>(g_vfs.owner.get());
    d->owner = owner;
    if (owner) list_push(owner, d);
}

// @gow1 001c5060  an object off a registration list (self-terminated, singly linked)
void list_remove(bep<ListNode>* list, Object* o) {
    auto* end = reinterpret_cast<ListNode*>(list);
    bep<ListNode>* link = list;
    for (ListNode* n = *list; n != end; n = n->next) {
        if (n->value.get() == o) {
            *link = n->next;
            mem::pool_free(g_list_pools.nodes.get(), n);
            return;
        }
        link = &n->next;
    }
}

// @gow1 001c7460 @gow1 001c7570 @gow1 001c7564
void object_destruct(Object* o) { o->vt = &g_object_vt; }

// @gow1 001c557c  -1 if not a child
s16 dir_index_of(Dir* d, Object* child) {
    const s32 n = d->vt->count(d);
    for (s32 i = 0; i < n; ++i)
        if (d->vt->child(d, i) == child) return s16(i);
    return -1;
}

// @gow1 001c66ac
void dir_erase_at(Dir* d, s32 i) {
    d->dirty = u32(d->dirty) | 1;
    if (d->parent) mark_dirty(d->parent.get());
    bep<Object>* at = d->children.get() + i;
    std::memmove(at, at + 1, (u32(u16(d->child_count)) - u32(i)) * 4 - 4);
    d->child_count = u16(u16(d->child_count) - 1);
}

// @gow1 001c53f8  erased and destroyed
void dir_remove_at(Dir* d, s32 i) {
    if (i <= -1) return;
    Object* o = d->vt->child(d, i);
    d->vt->erase_at(d, i);
    if (o) o->vt->destroy(o);
}

// @gow1 001c5688  the child's index (-1: not one), erased and destroyed
s16 dir_remove(Dir* d, Object* child) {
    const s16 i = dir_index_of(d, child);
    if (i > -1) {
        d->vt->erase_at(d, i);
        if (child) child->vt->destroy(child);
    }
    return i;
}

// @gow1 001c54cc  every child, from the last
void dir_clear(Dir* d) {
    for (s32 i = d->vt->count(d) - 1; i >= 0; --i) d->vt->remove_at(d, s16(i));
}

// @gow1 001c57ac  the children array back to its pool
void dir_free_children(Dir* d) {
    for (int k = 0; k < 8; ++k) {
        if (u16(d->capacity) == kChildCapacity[k]) {
            mem::pool_free(g_child_pools[k].get(), d->children.get());
            return;
        }
    }
}

// @gow1 003966f0
void dir_destruct(Object* o) {
    auto* d = static_cast<Dir*>(o);
    d->vt = &g_dir_vt;
    dir_clear(d);
    dir_free_children(d);
    if (d->owner) list_remove(d->owner, d);
    object_destruct(d);
}

// @gow1 0039694c
void dir_destroy(Object* o) {
    dir_destruct(o);
    mem::pool_free(pool_for(sizeof(Dir)), o);   // (0x1c4410)
}

// @gow1 00396850
void mark_dirty(Dir* d) {
    for (; d; d = d->parent.get()) d->dirty = u32(d->dirty) | 1;
}

// @gow1 001c61a8  appended; the array moves to the next pool when it fills
void dir_add(Dir* d, Object* child) {
    d->dirty = u32(d->dirty) | 1;
    if (d->parent) mark_dirty(d->parent.get());
    const u16 n = u16(u16(d->child_count) + 1);
    d->child_count = n;
    if (!d->children) {
        d->capacity = 4;
        d->children = static_cast<bep<Object>*>(mem::pool_alloc(g_child_pools[0].get()));
    }
    for (int k = 1; k < 8; ++k) {
        if (n != u32(kChildCapacity[k - 1]) + 1) continue;
        if (u16(d->capacity) < kChildCapacity[k]) {
            auto* grown = static_cast<bep<Object>*>(mem::pool_alloc(g_child_pools[k].get()));
            d->capacity = kChildCapacity[k];
            std::memcpy(grown, d->children.get(), kChildBytes[k - 1]);
            mem::pool_free(g_child_pools[k - 1].get(), d->children.get());
            d->children = grown;
        }
        break;
    }
    d->children.get()[u16(d->child_count) - 1] = child;
    child->parent = d;
}

// @gow1 001c58f0  a child by name ("..": the parent), searched from 'start' and wrapping around
Object* dir_find(Dir* d, const char* name, s16 start, be<u16>* index) {
    if (index) *index = 0;
    if (std::strcmp("..", name) == 0) return d->parent.get();
    const u32 hash = name_hash(name, 0);
    const u32 folded = name_hash_nocase(name, 0);
    const s32 count = d->vt->count(d);
    s32 from = start > 0 ? start : 0;
    if (count <= from) from = count;
    auto match = [&](Object* o) { return u32(o->hash) == (names_fold(o) ? folded : hash); };
    for (s32 i = from; i < count; ++i) {
        Object* o = d->vt->child(d, i);
        if (match(o)) {
            if (index) *index = u16(i);
            return o;
        }
    }
    for (s32 i = 0; i < from; ++i) {
        Object* o = d->vt->child(d, i);
        if (match(o)) {
            if (index) *index = u16(i);
            return o;
        }
    }
    return nullptr;
}

// @gow1 001c65d4
Dir* dir_create(Dir* parent, const char* name) { return new_dir(parent, name, kTypeDir); }
// @gow1 001c6744
Dir* group_create(Dir* parent, const char* name) { return new_dir(parent, name, kTypeGroup); }

// @gow1 001c7628  into a directory: its remembered child, else its first
void cursor_set_dir(Cursor* c, Dir* d) {
    c->dir = d;
    d->vt->open(d);
    if (!c->root) c->root = d;
    Dir* cur = c->dir.get();
    const s16 at = cur->cursor;
    if (at >= 0 && at < cur->vt->count(cur)) {
        c->current = cur->vt->child(cur, at);
        return;
    }
    c->current = cur->vt->count(cur) == 0 ? nullptr : cur->vt->child(cur, 0);
}

// @gow1 001c77ac
void cursor_set_root(Cursor* c, Dir* d) {
    c->root = d;
    if (!c->dir) cursor_set_dir(c, d);
}

// @gow1 001c7ad4
void cursor_enter(Cursor* c, const char* name) {
    cursor_set_dir(c, static_cast<Dir*>(dir_find(c->dir.get(), name, 0, nullptr)));
}

// @gow1 001c7b18  through every directory of 'path' ('/' first: from the root), the last element too
// when 'last'; returns the last element's text
const char* cursor_walk(Cursor* c, const char* path, bool last) {
    if (*path == '/') {
        cursor_set_dir(c, c->root.get());
        return cursor_walk(c, path + 1, last);
    }
    char element[0x200];
    for (;;) {
        const char* next = path_element(element, path);
        if (!element[0]) return path;
        if (!next) break;
        cursor_enter(c, element);
        path = next;
    }
    if (last) cursor_enter(c, element);
    return path;
}

// @gow1 001c7c50
const char* cursor_walk_all(Cursor* c, const char* path) { return cursor_walk(c, path, true); }

// @gow1 001c8124  the directory at 'path', made when missing (the cursor left where it was)
Dir* cursor_make_dir(Cursor* c, const char* path) {
    Dir* was = c->dir.get();
    const char* name = cursor_walk(c, path, false);
    auto* d = static_cast<Dir*>(dir_find(c->dir.get(), name, 0, nullptr));
    if (!d) d = dir_create(c->dir.get(), name);
    cursor_set_dir(c, was);
    return d;
}
// @gow1 001c804c
Dir* cursor_make_group(Cursor* c, const char* path) {
    Dir* was = c->dir.get();
    const char* name = cursor_walk(c, path, false);
    auto* d = static_cast<Dir*>(dir_find(c->dir.get(), name, 0, nullptr));
    if (!d) d = group_create(c->dir.get(), name);
    cursor_set_dir(c, was);
    return d;
}

// @gow1 001c4644
// @gow1 001c7e48
Object* cursor_find(Cursor* c, const char* path) {
    const char* last = cursor_walk(c, path, false);
    return dir_find(c->dir.get(), last, 0, nullptr);
}

// @gow1 001c50f0  a template's instance noted on a level's frame (g_vfs.owner): its list at +0x08 of
// {next, template, instance}
void frame_add_instance(ListNode* frame, void* tmpl, void* instance) {
    struct Node {
        be<u32> next;
        bep<void> tmpl;
        bep<void> instance;
    };
    auto* n = static_cast<Node*>(mem::pool_alloc(g_list_pools.small.get()));
    auto& head = *ptr<be<u32>>(addr_of(frame) + 8);
    n->tmpl = tmpl;
    n->next = u32(head);
    n->instance = instance;
    head = addr_of(n);
}

// @gow1 001c4f58 @gow1 001c51f0  a level's frame torn down: each directory registered on it taken out of its parent (the
// removal takes it off the list too), then each {template, instance} note freed and handed to the template's
// slot 8 (the instance released)
void frame_release(ListNode* frame) {
    auto* head = reinterpret_cast<bep<ListNode>*>(frame);
    auto* end = frame;
    for (ListNode* n = *head; n != end; n = *head) {
        Object* o = n->value.get();
        Dir* parent = o->parent.get();
        parent->vt->remove(parent, o);
    }
    struct Node {
        be<u32> next;
        bep<TweakTemplate> tmpl;
        be<u32> instance;
    };
    auto& notes = *ptr<be<u32>>(addr_of(frame) + 8);
    const u32 notes_end = addr_of(frame) + 8;
    while (u32(notes) != notes_end) {
        auto* n = ptr<Node>(u32(notes));
        notes = u32(n->next);
        TweakTemplate* t = n->tmpl.get();
        const u32 inst = n->instance;
        mem::pool_free(g_list_pools.small.get(), n);
        reinterpret_cast<void (*)(TweakTemplate*, u32)>(t->vt->slot_08)(t, inst);
    }
}

// @gow1 001c4448
Object* find(const char* path) { return cursor_find(g_vfs.cursor.get(), path); }

Dir* make_dir(const char* path) { return cursor_make_dir(g_vfs.cursor.get(), path); }
// @gow1 001c4610
Dir* make_group(const char* path) { return cursor_make_group(g_vfs.cursor.get(), path); }
// @gow1 001c4418 (0x1c7c50)
void change_dir(const char* path) { cursor_walk(g_vfs.cursor.get(), path, true); }

// @gow1 001c4678
void init() {
    mem::Heap* previous = mem::heap_current();
    void* block = mem::heap_alloc(mem::g_root_heap.get(), 0x4c4b40, 8);
#if GOWC_GAME == 2   // (gow2: GOW2 heaps take two more unused words; GOW2 has no such init)
    g_vfs.heap = mem::heap_create(block, 0x4c4b40, "VFS", 0x40, 0);
#else
    g_vfs.heap = mem::heap_create(block, 0x4c4b40, "VFS", 0x40);
#endif
    mem::heap_set_current(previous);
    mem::heap_push(g_vfs.heap.get());
    list_pools_init();
    child_pools_init();
    g_vfs.owner = nullptr;
    auto* root = static_cast<Dir*>(mem::pool_alloc(pool_for(sizeof(Dir))));
    dir_construct(root, nullptr, nullptr, kTypeDir);
    g_vfs.root = root;
    auto* c = static_cast<Cursor*>(mem::heap_alloc(g_vfs.heap.get(), sizeof(Cursor), 8));
    c->dir = nullptr;
    c->current = nullptr;
    c->root = nullptr;
    g_vfs.cursor = c;
    mem::heap_pop();
    cursor_set_dir(g_vfs.cursor.get(), g_vfs.root.get());
    cursor_set_root(g_vfs.cursor.get(), g_vfs.root.get());
    system_dirs_init();
    change_dir("/");
}

}  // namespace gowc::vfs

// (the small-entry pool for vfs_b.cpp, g_list_pools being file-local)
namespace gowc::vfs {
mem::Pool* list_pool_small() { return g_list_pools.small.get(); }
}  // namespace gowc::vfs
