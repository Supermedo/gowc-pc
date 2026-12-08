// SuperMedo God of War Collection PC - decompiled GOW1: small VFS pieces: the object pools of
// three node types, the constructors' re-typing, a frame's instance notes, and a template's instances made from
// their .twk data and dropped.
#include <cstdio>

#include "gow1/vfs/vfs.h"
#include "gow1/vfs/tweak_template.h"
#include "gow1/vfs/variables.h"
#include "gow1/engine/object.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/rb_tree.h"
#include "gow1/mem/heap.h"

namespace gowc::vfs {

mem::Pool* list_pool_small();   // vfs.cpp (g_list_pools.small, 0x6d0970)

// @gow1 001c4400  the pool of 0x20-byte objects (an Action)
mem::Pool* pool_0x20() { return pool_for(0x20); }
// @gow1 001c4408  the pool of 0x34-byte objects (a TemplateDir)
mem::Pool* pool_0x34() { return pool_for(0x34); }
// @gow1 001c4410  the pool of 0x24-byte objects (a Dir)
mem::Pool* pool_0x24() { return pool_for(0x24); }

// @gow1 001c4e7c  1 when the circular list at `head` (its own sentinel; nodes {next, value}) holds `value`
s32 list_has(ListNode* head, u32 value) {
    for (ListNode* n = head->next.get(); n != head; n = n->next.get())
        if (u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(n) + 4)) == value) return 1;
    return 0;
}

// @gow1 001c4ed4  the {template, instance} note frame_add_instance (0x1c50f0) made on a level's frame taken off
// its list (+0x08) and freed; nothing when there is none
void frame_remove_instance(ListNode* frame, void* tmpl, void* instance) {
    struct Node {
        be<u32> next;
        be<u32> tmpl;
        be<u32> instance;
    };
    auto* head = ptr<be<u32>>(addr_of(frame) + 8);
    const u32 end = addr_of(frame) + 8;
    be<u32>* prev = head;
    for (u32 cur = *head; cur != end; cur = *prev) {
        auto* n = ptr<Node>(cur);
        if (u32(n->tmpl) == addr_of(tmpl) && u32(n->instance) == addr_of(instance)) {
            *prev = u32(n->next);
            mem::pool_free(list_pool_small(), n);
            return;
        }
        prev = &n->next;
    }
}

// @gow1 001c746c  an object (its derived table already in place) marked constructed with `type` and named
// through its own table's set_name
void object_retype_named(Object* o, const char* name, u32 type) {
    o->flags = (u32(o->flags) & 0x07ffffffu) | ((type << 27) & 0x78000000u) | 0x80000000u;
    o->vt->set_name(o, name);
}

// @gow1 001c74e4  the same named by a hash (set_hash)
void object_retype_hashed(Object* o, u32 hash, u32 type) {
    o->flags = (u32(o->flags) & 0x07ffffffu) | ((type << 27) & 0x78000000u) | 0x80000000u;
    o->vt->set_hash(o, hash);
}

// @gow1 001ca2c8  the instance InstanceRefNum (+0x10) names made ("Create Instance"); for a template that loads
// its own data (+0x0c clear) and outside a level's VFS payload, "<name>_<%03d>.twk" then loaded into
// "/TweakTemplates/<name>/<%03d>"
// @lib gow1 00324880 sprintf
void template_make_instance(TweakTemplate* t) {
    template_create_instance(t);
    if (u32(t->_0c) != 0) return;
    char dir[0x80];
    char file[0x80];
    std::snprintf(dir, sizeof dir, "/TweakTemplates/%s/%03d", t->name, u32(u16(t->ref_num)));
    std::snprintf(file, sizeof file, "%s_%03d.twk", t->name, u32(u16(t->ref_num)));
    if (u32(g_vfs_loading) != 0) return;
    load_tweaks(file, dir, -1);   // (the PS3 passes a fourth argument, 1, load_tweaks does not read)
}

// @gow1 001ca738  instance `ref` of the template dropped (its uses gone to 0): its directory "<%03d>" taken out
// of the template's directory, its note taken off the current level's frame, then the template's slot 0x18
// given it and its tree node freed
void template_instance_drop_ref(TweakTemplate* t, u16 ref) {
    char name[0x10];
    std::snprintf(name, sizeof name, "%03d", u32(ref));
    if (Object* d = dir_find(t->dir.get(), name, 0, nullptr)) t->dir->vt->remove(t->dir.get(), d);
    auto* tree = reinterpret_cast<bep<engine::RbNode>*>(&t->_34);
    engine::RbNode* n = engine::rb_find(tree, ref);
    if (!n) return;
    engine::ObjClass* w = engine::world_class();
    const u32 level = w->vt->slot_48(w);
    if (const u32 frame = *ptr<be<u32>>(level + 0x48))
        frame_remove_instance(ptr<ListNode>(frame), t, ptr<void>(u32(n->value) & 0x7fffffff));
    reinterpret_cast<void (*)(TweakTemplate*, u32)>(t->vt->slot_18)(t, u32(n->value) & 0x7fffffff);
    engine::rb_erase(tree, n);
}

// @gow1 001c4974  `o` added to the directory at `path` (walked from the cursor), the cursor's directory kept
// (0x1c2940, variables.cpp's add_object, calls it with its two arguments swapped)
void add_object_at(const char* path, Object* o) {
    Cursor* c = g_vfs.cursor.get();
    Dir* was = c->dir.get();
    cursor_walk_all(c, path);
    dir_add(g_vfs.cursor->dir.get(), o);
    cursor_set_dir(g_vfs.cursor.get(), was);
}

// @gow1 0039708c  a u8 choice variable over `field`, named by `hash` (the two value lists are not kept;
// tweak_template.cpp's template_add_choice8 has it inlined)
void var_choice8_construct(Var* v, u32 hash, void* field, const void*, const void*) {
    object_construct_hashed(v, hash, 4);
    v->vt = reinterpret_cast<const ObjectVt*>(&g_choice8_vt);   // (over the variable base 0x4d6a30)
    v->kind = 0;
    v->_10 = 0;
    v->kind = (u32(v->kind) & 0x0fffffff) | 0x70000000;
    v->value = field;
}

// @gow1 00397108  the same for a u16 choice (template_add_choice)
void var_choice_construct(Var* v, u32 hash, void* field, const void*, const void*) {
    object_construct_hashed(v, hash, 4);
    v->vt = reinterpret_cast<const ObjectVt*>(&g_choice_vt);
    v->kind = 0;
    v->_10 = 0;
    v->kind = (u32(v->kind) & 0x0fffffff) | 0x70000000;
    v->value = field;
}

}  // namespace gowc::vfs

