// SuperMedo God of War Collection PC - decompiled GOW1: tweak templates. A template describes the tweakable
// fields of a game structure (a member list of {variable, offset}); it shows in the VFS as
// "/TweakTemplates/<name>" with its "InstanceRefNum" and a "Create Instance" action. Instances made from it
// get the same variables over their own copy of the structure.
#include <cstring>

#include "sdk/cxxrt.h"
#include "gow1//vfs/tweak_template.h"
#include "gowc/arena.h"
#include "gow1/vfs/variables.h"
#include "gow1/mem/heap.h"
#include "gow1/engine/name_hash.h"
#include "gow1/engine/rb_tree.h"
#include <cstdio>

namespace gowc::vfs { void tweak_template_destruct(TweakTemplate* t); }   // tweak_template_b.cpp
namespace gowc::vfs { void template_make_instance(TweakTemplate* t); }   // 0x1ca2c8 vfs_b.cpp: makes the instance InstanceRefNum names
extern "C" {
// not decompiled yet
extern gowc::bep<gowc::mem::Pool> g_006d086c;    // u16 variables
extern gowc::bep<gowc::mem::Pool> g_006d0890;    // f32 members
extern gowc::bep<gowc::mem::Pool> g_006d0870;    // u8 members
extern gowc::bep<gowc::mem::Pool> g_006d0884;    // s16 members
extern gowc::bep<gowc::mem::Pool> g_006d087c;    // string members
extern gowc::bep<gowc::mem::Pool> g_006d09a4;    // member links
extern gowc::bep<gowc::mem::Pool> g_006d0888;    // s32 members
extern gowc::bep<gowc::mem::Pool> g_006d0880;    // s8 members
extern gowc::bep<gowc::mem::Pool> g_006d0898;    // bits members
extern gowc::bep<gowc::mem::Pool> g_006d089c;    // u16 bits members
extern gowc::bep<gowc::mem::Pool> g_006d0920;    // u8 choice members
extern gowc::bep<gowc::mem::Pool> g_006d0894;    // flag members
extern gowc::bep<gowc::mem::Pool> g_006d088c;    // u32 members
extern gowc::bep<gowc::mem::Pool> g_006d0878;    // choice members
}

namespace gowc::vfs {

namespace {

void slot_empty(TweakTemplate*) { gowc::sdk::pure_virtual_called(); }
void slot_0c(TweakTemplate*) { template_slot_nothing(); }

}  // namespace

extern const TweakTemplateVt k_template_base_vt;

// @gow1 0034cfc0  the base template's destructor
void template_base_destruct(TweakTemplate* t) { t->vt = &k_template_base_vt; }

// @gow1 0034cf90  the base template's deleting destructor (from the heap)
void template_base_destroy(TweakTemplate* t) {
    t->vt = &k_template_base_vt;
    mem::free_checked(t);
}

const TweakTemplateVt k_template_base_vt = {template_base_destruct, template_base_destroy, slot_empty, slot_0c};   // @gow1 004d0e58

namespace {
const TweakTemplateVt& k_base_vt = k_template_base_vt;
const TweakTemplateVt k_template_vt = {reinterpret_cast<void (*)(gowc::vfs::TweakTemplate* t)>(gowc::vfs::tweak_template_destruct), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate* t)>(gowc::vfs::tweak_template_destruct), slot_empty, slot_0c,
                                       slot_empty, slot_empty, slot_empty};      // @gow1 004d6e90

extern const ObjectVt k_template_dir_vt;

// @gow1 0034d670  (the template directory's own destructor only resets its table)
void template_dir_destruct(Object* o) {
    o->vt = &k_template_dir_vt;
    dir_destruct(o);
}
// @gow1 0034d5d4
void template_dir_destroy(Object* o) {
    template_dir_destruct(o);
    mem::pool_free(pool_for(sizeof(TemplateDir)), o);   // (0x1c4408)
}

// the template's directory: a Dir that knows its template
const ObjectVt k_template_dir_vt = {template_dir_destruct, template_dir_destroy, object_set_name, object_set_hash, dir_remove_at,
                                    dir_remove, dir_open, dir_child, dir_count, dir_erase_at, dir_erase_quiet};   // @gow1 004d0eb8


// @gow1 001c859c
void link_pool_init() {
    if (!g_006d09a4) g_006d09a4 = pool_for(0x10);
}

// a member's link on the template's list (at the tail)
void member_link(TweakTemplate* t, Var* v, u32 offset) {
    if (!g_006d09a4) link_pool_init();
    auto* l = static_cast<TemplateMember*>(mem::pool_alloc(g_006d09a4.get()));
    l->var = v;
    l->offset = offset;
    l->prev = nullptr;
    auto* head = reinterpret_cast<TemplateMember*>(&t->members);   // the head is a member's first two words
    TemplateMember* tail = t->members.prev.get();
    l->next = head;
    t->members.prev = l;
    l->prev = tail;
    tail->next = l;
}

}  // namespace

// an action (type 1): calls its function on its target
namespace {
// @gow1 0034d568
void action_base_destruct(Object* o) {
    o->vt = &k_action_base_vt;
    object_destruct(o);
}
// @gow1 0034d518
void action_base_destroy(Object* o) {
    action_base_destruct(o);
    mem::pool_free(pool_for(sizeof(Action)), o);   // (0x1c4400)
}
// @gow1 0034d598  (the action's own destructor resets the table, then the base's)
void action_destruct(Object* o) {
    o->vt = &k_action_vt;
    action_base_destruct(o);
}
// @gow1 0034d4b8
void action_destroy(Object* o) {
    action_destruct(o);
    mem::pool_free(pool_for(sizeof(Action)), o);
}
}  // namespace
const ObjectVt k_action_base_vt = {action_base_destruct, action_base_destroy, object_set_name, object_set_hash};   // @gow1 004d0f48
const ObjectVt k_action_vt = {action_destruct, action_destroy, object_set_name, object_set_hash};                  // @gow1 004d0f30

// inlined: a template directory (type 5) under 'parent', not added to it yet
TemplateDir* template_dir_new(Dir* parent, const char* name) {
    auto* d = static_cast<TemplateDir*>(mem::pool_alloc(pool_for(sizeof(TemplateDir))));
    object_construct(d, name, kTypeDir5);
    d->parent = parent;
    d->vt = &g_dir_vt;
    d->_1c = -1;
    d->children = nullptr;
    d->child_count = 0;
    d->capacity = 0;
    d->cursor = -1;
    d->dirty = 0;
    auto* owner = reinterpret_cast<bep<ListNode>*>(g_vfs.owner.get());
    d->owner = owner;
    if (owner) list_push(owner, d);
    d->vt = &k_template_dir_vt;
    d->_30 = 0;
    d->action = nullptr;
    d->ref_num = nullptr;
    d->tmpl = nullptr;
    return d;
}

// @gow1 001ca4b4
void tweak_template_construct(TweakTemplate* t, const char* name) {
    t->vt = &k_base_vt;
    auto* head = reinterpret_cast<TemplateMember*>(&t->members);
    t->members.prev = head;
    t->members.next = head;
    t->vt = &k_template_vt;
    t->_34 = 0;
    t->_0c = 0;
    t->ref_num = 0;
    std::strcpy(t->name, name);

    auto* parent = static_cast<Dir*>(find("/TweakTemplates"));
    TemplateDir* d = template_dir_new(parent, t->name);
    t->dir = d;
    dir_add(parent, d);

    if (!g_006d086c) g_006d086c = pool_for(sizeof(Var));
    auto* v = static_cast<Var*>(mem::pool_alloc(g_006d086c.get()));
    object_construct(v, "InstanceRefNum", 4);
    v->vt = reinterpret_cast<const ObjectVt*>(&g_u16_vt);
    v->kind = 0;
    v->_10 = 0;
    v->kind = (u32(v->kind) & 0x0fffffff) | 0x40000000;   // u16
    v->value = &t->ref_num;
    t->dir->tmpl = t;
    dir_add(t->dir.get(), v);
    t->dir->ref_num = v;

    auto* a = static_cast<Action*>(mem::pool_alloc(pool_for(sizeof(Action))));
    object_construct(a, "Create Instance", 1);
    a->vt = &k_action_base_vt;
    a->fn = reinterpret_cast<void (*)(void*)>(template_create_instance);
    a->_1c = 0;
    a->target = t;
    a->_18 = 0;
    a->vt = &k_action_vt;
    dir_add(t->dir.get(), a);
    t->dir->action = a;
}

namespace {
// the numeric members: one pool per kind, the variable points into the template's sample instance
Var* template_add_number(TweakTemplate* t, u32 hash, const void* base, const void* field, bep<mem::Pool>& pool,
                         const VarVt* vt, u32 kind) {
    if (!pool) pool = pool_for(sizeof(Var));
    auto* v = static_cast<Var*>(mem::pool_alloc(pool.get()));
    object_construct_hashed(v, hash, 4);
    v->vt = reinterpret_cast<const ObjectVt*>(vt);
    v->kind = 0;
    v->_10 = 0;
    v->value = const_cast<void*>(field);
    v->kind = (u32(v->kind) & 0x0fffffff) | (kind << 28);
    member_link(t, v, u32(static_cast<const u8*>(field) - static_cast<const u8*>(base)));
    return v;
}
}  // namespace

// @gow1 001c960c  an f32 field at (field - base) of the structure
Var* template_add_f32(TweakTemplate* t, u32 hash, const void* base, const void* field) {
    return template_add_number(t, hash, base, field, g_006d0890, &g_f32_vt, 0);
}
// @gow1 001c9870  a u16 field
Var* template_add_u16(TweakTemplate* t, u32 hash, const void* base, const void* field) {
    return template_add_number(t, hash, base, field, g_006d086c, &g_u16_vt, 4);
}
// @gow1 001c9ca4  a u8 field
Var* template_add_u8(TweakTemplate* t, u32 hash, const void* base, const void* field) {
    return template_add_number(t, hash, base, field, g_006d0870, &g_u8_vt, 6);
}
// @gow1 001c9e14  an s16 field
Var* template_add_s16(TweakTemplate* t, u32 hash, const void* base, const void* field) {
    return template_add_number(t, hash, base, field, g_006d0884, &g_s16_vt, 3);
}
// @gow1 001c9f84  an s32 field
Var* template_add_s32(TweakTemplate* t, u32 hash, const void* base, const void* field) {
    return template_add_number(t, hash, base, field, g_006d0888, &g_s32_vt, 1);
}
// @gow1 001c9b34  an s8 field
Var* template_add_s8(TweakTemplate* t, u32 hash, const void* base, const void* field) {
    return template_add_number(t, hash, base, field, g_006d0880, &g_s8_vt, 5);
}
// @gow1 001c8c14  a half-float field (kind 0, from the u16 pool)
Var* template_add_f16(TweakTemplate* t, u32 hash, const void* base, const void* field) {
    return template_add_number(t, hash, base, field, g_006d086c, &g_f16_vt, 0);
}

// @gow1 001c2aa0 @gow1 001c2b2c  a variable over the bits 'mask' of the u32 at 'value', named by a hash
// @gow1 001c2cd0 @gow1 001c2d5c  (the same over a u16, vt = &g_bits16_vt)
void bits_var_construct_hashed(BitsVar* v, u32 hash, void* value, u32 mask, const VarVt* vt = &g_bits_vt) {
    object_construct_hashed(v, hash, 4);
    v->vt = reinterpret_cast<const ObjectVt*>(vt);
    v->kind = 0;
    v->_10 = 0;
    v->mask = mask;
    v->value = value;
    v->kind = (u32(v->kind) & 0x0fffffff) | 0x10000000;
}

// @gow1 001c8d68  some bits of a u32 field
Var* template_add_bits(TweakTemplate* t, u32 hash, const void* base, const void* field, u32 mask) {
    if (!g_006d0898) g_006d0898 = pool_for(sizeof(BitsVar));
    auto* v = static_cast<BitsVar*>(mem::pool_alloc(g_006d0898.get()));
    bits_var_construct_hashed(v, hash, const_cast<void*>(field), mask);
    member_link(t, v, u32(static_cast<const u8*>(field) - static_cast<const u8*>(base)));
    return v;
}

// @gow1 001c8e8c  some bits of a u16 field
Var* template_add_bits16(TweakTemplate* t, u32 hash, const void* base, const void* field, u32 mask) {
    if (!g_006d089c) g_006d089c = pool_for(sizeof(BitsVar));
    auto* v = static_cast<BitsVar*>(mem::pool_alloc(g_006d089c.get()));
    bits_var_construct_hashed(v, hash, const_cast<void*>(field), mask, &g_bits16_vt);
    member_link(t, v, u32(static_cast<const u8*>(field) - static_cast<const u8*>(base)));
    return v;
}

// @gow1 001c99e0  a u16 fraction field (kind 0, from the u16 pool)
Var* template_add_unorm16(TweakTemplate* t, u32 hash, const void* base, const void* field) {
    return template_add_number(t, hash, base, field, g_006d086c, &g_unorm16_vt, 0);
}

// @gow1 001c90d4  a u8 choice field; its two value lists are not kept (0x39708c drops them)
Var* template_add_choice8(TweakTemplate* t, u32 hash, const void* base, const void* field, const void*, const void*) {
    if (!g_006d0920) g_006d0920 = pool_for(sizeof(Var));
    auto* v = static_cast<Var*>(mem::pool_alloc(g_006d0920.get()));
    object_construct_hashed(v, hash, 4);   // 0x39708c
    v->vt = reinterpret_cast<const ObjectVt*>(&g_choice8_vt);
    v->kind = 0;
    v->_10 = 0;
    v->kind = (u32(v->kind) & 0x0fffffff) | 0x70000000;
    v->value = const_cast<void*>(field);
    member_link(t, v, u32(static_cast<const u8*>(field) - static_cast<const u8*>(base)));
    return v;
}

// @gow1 001c9208  a choice field; its two value lists are not kept in this build (0x397108 drops them)
Var* template_add_choice(TweakTemplate* t, u32 hash, const void* base, const void* field, const void*, const void*) {
    if (!g_006d0878) g_006d0878 = pool_for(sizeof(Var));
    auto* v = static_cast<Var*>(mem::pool_alloc(g_006d0878.get()));
    object_construct_hashed(v, hash, 4);   // 0x397108
    v->vt = reinterpret_cast<const ObjectVt*>(&g_choice_vt);
    v->kind = 0;
    v->_10 = 0;
    v->kind = (u32(v->kind) & 0x0fffffff) | 0x70000000;
    v->value = const_cast<void*>(field);
    member_link(t, v, u32(static_cast<const u8*>(field) - static_cast<const u8*>(base)));
    return v;
}

// @gow1 001c933c  a flag field
Var* template_add_flag(TweakTemplate* t, u32 hash, const void* base, const void* field) {
    return template_add_number(t, hash, base, field, g_006d0894, &g_flag_vt, 7);
}
// @gow1 001c949c  a u32 field
Var* template_add_u32(TweakTemplate* t, u32 hash, const void* base, const void* field) {
    return template_add_number(t, hash, base, field, g_006d088c, &g_u32_vt, 2);
}
// @gow1 001c9778  up to four f32 fields in a row, one per bit of 'mask', named "<name>:<letter>" with the
// letters of 'letters' ("RGBA"); the PS3 also passes a range in f1..f3 that it does not use
Var* template_add_f32_vec(TweakTemplate* t, u32 hash, const void* base, const void* field, u32 mask,
                          const char* letters) {
    const u8* f = static_cast<const u8*>(field);
    for (int i = 0; i < 4; ++i, f += 4) {
        if (!((mask >> i) & 1)) continue;
        const char name[3] = {':', letters[i], 0};
        template_add_f32(t, engine::name_hash_cased(name, hash), base, f);
    }
    return nullptr;
}

// @gow1 001c84e8  (nothing)
void template_end_group(TweakTemplate*) {}

// @gow1 001c84ec  drop every member (destroy the variable, free the 0x10 link)
void template_members_clear(TweakTemplate* t) {
    auto* head = reinterpret_cast<TemplateMember*>(&t->members);
    TemplateMember* n = t->members.next.get();
    while (n != head) {
        TemplateMember* next = n->next.get();
        if (auto* v = n->var.get()) v->vt->destroy(v);
        mem::pool_free(g_006d09a4.get(), n);
        n = next;
    }
    t->members.prev = head;
    t->members.next = head;
}

// @gow1 001c2ed0 @gow1 001c2970  a text variable named by a hash
void string_var_construct_hashed(StringVar* v, u32 hash, char* buf, u32 size, u32 flag) {
    object_construct_hashed(v, hash, 4);
    v->vt = reinterpret_cast<const ObjectVt*>(&g_string_vt);
    v->kind = 0;
    v->_10 = 0;
    v->size_flag = (size << 1) | (flag & 1);
    v->value = buf;
    v->kind = (u32(v->kind) & 0x0fffffff) | 0xa0000000;
}

// @gow1 001c89c4  a text field of 'size' chars
Var* template_add_string(TweakTemplate* t, u32 hash, const void* base, const void* field, u32 size) {
    if (!g_006d087c) g_006d087c = pool_for(sizeof(StringVar));
    auto* v = static_cast<StringVar*>(mem::pool_alloc(g_006d087c.get()));
    string_var_construct_hashed(v, hash, static_cast<char*>(const_cast<void*>(field)), size, 1);
    member_link(t, v, u32(static_cast<const u8*>(field) - static_cast<const u8*>(base)));
    return v;
}

// @gow1 001c8aec  a text field of 'size' chars, its variable made with flag 0
Var* template_add_string_nf(TweakTemplate* t, u32 hash, const void* base, const void* field, u32 size) {
    if (!g_006d087c) g_006d087c = pool_for(sizeof(StringVar));
    auto* v = static_cast<StringVar*>(mem::pool_alloc(g_006d087c.get()));
    string_var_construct_hashed(v, hash, static_cast<char*>(const_cast<void*>(field)), size, 0);
    member_link(t, v, u32(static_cast<const u8*>(field) - static_cast<const u8*>(base)));
    return v;
}

// @gow1 001caf30  every template's first member: "Instance Name", 16 chars at +4 of the instance
void template_add_instance_name(TweakTemplate* t) {
    // the PS3 builds a scratch instance on the stack to take the field's offset
    alignas(16) static u8 scratch[0x20];
    template_add_string(t, engine::name_hash_cased("Instance Name", 0), scratch, scratch + 4, 0x10);
}

// @gow1 001ca8ac  inorder of t->_34: the instance whose hashed Instance Name at +4 is name
static TemplateInstance* template_find_named_walk(engine::RbNode* n, u32 h) {
    engine::RbNode* nil = engine::rb_nil();
    const u32 base = u32(engine::rb_nodes().base);
    auto at = [base](u16 i) { return ptr<engine::RbNode>(base + u32(i) * 0x10); };
    while (n && n != nil) {
        u32 inst = u32(n->value) & 0x7fffffff;
        if (inst && u32(*reinterpret_cast<be<u32>*>(ptr<u8>(inst) + 4)) == h)
            return ptr<TemplateInstance>(inst);
        engine::RbNode* left = at(u16(n->left));
        if (left != nil) {
            if (TemplateInstance* found = template_find_named_walk(left, h)) return found;
        }
        n = at(u16(n->right));
    }
    return nullptr;
}

// @gow1 001cab80  the instance of t whose Instance Name hashes to name
TemplateInstance* template_find_named(TweakTemplate* t, const char* name) {
    if (!u32(t->_34)) return nullptr;
    return template_find_named_walk(ptr<engine::RbNode>(u32(t->_34)), engine::name_hash(name, 0));
}

// @gow1 001ca3a0
TemplateInstance* template_instance(TweakTemplate* t, u16 ref_num, bool make) {
    auto* tree = reinterpret_cast<bep<engine::RbNode>*>(&t->_34);
    for (;;) {
        if (engine::RbNode* n = engine::rb_find(tree, ref_num))
            return ptr<TemplateInstance>(u32(n->value) & 0x7fffffff);
        if (!make) return nullptr;
        make = false;
        const u16 was = t->ref_num;
        t->ref_num = ref_num;
        template_make_instance(t);
        t->ref_num = was;
    }
}

// @gow1 001ca0f4
TemplateInstance* template_create_instance(TweakTemplate* t) {
    char path[0x40];
    char name[0x10];
    std::snprintf(path, sizeof path, "/TweakTemplates/%s", t->name);
    std::snprintf(name, sizeof name, "%03d", u16(t->ref_num));
    TemplateInstance* inst = template_instance(t, t->ref_num, false);
    Dir* dir = static_cast<Dir*>(dir_find(t->dir.get(), name, 0, nullptr));
    if (!inst) {
        using Make = TemplateInstance* (*)(TweakTemplate*, const char*, const char*, u32);
        inst = reinterpret_cast<Make>(t->vt->slot_10)(t, path, name, u16(t->ref_num));
        engine::rb_node_create(reinterpret_cast<bep<engine::RbNode>*>(&t->_34), addr_of(inst), u16(t->ref_num));
    } else if (!dir) {
        inst->vt->set_dir(inst, nullptr);
        using Remake = void (*)(TweakTemplate*, const char*, const char*, TemplateInstance*);
        reinterpret_cast<Remake>(t->vt->slot_14)(t, path, name, inst);
    } else {
        inst->vt->set_dir(inst, dir);
        inst->uses = u16(u16(inst->uses) + 1);
    }
    frame_add_instance(g_vfs.owner, t, inst);
    return inst;
}

// ---- instance directories

// @gow1 0034c7e4
void instance_nothing(TemplateInstance*, Dir*) {}
// @gow1 0034c7e8
void instance_apply_none(TemplateInstance*, void*, s32) { fatal("template instance apply (trap 0x34c7e8)"); }

// @gow1 0034c840 @gow1 0034c97c  the base instance's destructor (both of its first two slots): its
// directory block (if any) given back to its pool
void instance_destruct(TemplateInstance* inst) {
    inst->vt = &g_template_instance_vt;
    if (inst->dir_block) mem::pool_free(inst->dir_pool.get(), inst->dir_block.get());
}
const TemplateInstanceVt g_template_instance_vt = {instance_destruct, instance_destruct, instance_nothing};   // @gow1 004d0dc8

namespace {

[[noreturn]] void instance_dir_pure(InstanceDir*) { fatal("pure virtual call (InstanceDir)"); }

s32 member_count(const TweakTemplate* t) {
    auto* head = reinterpret_cast<const TemplateMember*>(&t->members);
    s32 n = 0;
    for (const TemplateMember* m = t->members.next; m != head; m = m->next) ++n;
    return s16(n);
}

TweakTemplate* dir_template(Dir* d) { return static_cast<InstanceDir*>(d)->tmpl; }

// @gow1 00396b70  a bound member changed
void instance_var_changed(Var* v) {
    auto* d = static_cast<InstanceDir*>(v->parent.get());
    static_cast<const InstanceDirVt*>(d->vt.get())->changed(d);
}

}  // namespace

// @gow1 001c8364
void template_bind(TweakTemplate* t, InstanceDir* d, TemplateInstance* inst) {
    auto* head = reinterpret_cast<TemplateMember*>(&t->members);
    for (TemplateMember* m = t->members.next; m != head; m = m->next) {
        if (s32(u32(m->offset)) < 0) continue;
        Var* v = m->var;
        using SetValue = void (*)(Var*, void*);
        reinterpret_cast<SetValue>(reinterpret_cast<const VarVt*>(v->vt.get())->set_value)(
            v, reinterpret_cast<u8*>(inst) + u32(m->offset));
        set_handler(v, instance_var_changed);
        v->parent = d;
    }
}

// @gow1 001c87e4  only its own children
void instance_dir_remove_at(Dir* d, s32 i) {
    if (member_count(dir_template(d)) > s16(i)) return;
    dir_remove(d, d->vt->child(d, i));
}

// @gow1 001c8744
s16 instance_dir_remove(Dir* d, Object* child) {
    const s32 members = member_count(dir_template(d));
    const s16 i = dir_index_of(d, child);
    if (!(members > i)) dir_remove_at(d, i);
    return i;
}

// @gow1 0034c8d8
void instance_dir_open(Dir* d) {
    auto* id = static_cast<InstanceDir*>(d);
    template_bind(id->tmpl, id, id->instance);
}

// @gow1 001c8904
Object* instance_dir_child(Dir* d, s32 i) {
    TweakTemplate* t = dir_template(d);
    const s32 members = member_count(t);
    if (members <= i) return d->children.get()[i - members];
    auto* head = reinterpret_cast<TemplateMember*>(&t->members);
    s32 k = 0;
    for (TemplateMember* m = t->members.next; m != head; m = m->next, ++k)
        if (k == s16(i)) return m->var;
    return nullptr;
}

// @gow1 0034c79c
s16 instance_dir_count(Dir* d) { return s16(u16(d->child_count) + member_count(dir_template(d))); }

// @gow1 001c888c
void instance_dir_erase_at(Dir* d, s32 i) {
    const s32 members = member_count(dir_template(d));
    if (members <= i) dir_erase_at(d, i - members);
}

// @gow1 0034c798  (a template slot that does nothing)
void template_slot_nothing() {}

// @gow1 00396bbc  the template hears first (its slot 0x0c)
void instance_dir_destruct(Object* o) {
    auto* d = static_cast<InstanceDir*>(o);
    d->vt = &k_instance_dir_vt;
    TweakTemplate* t = d->tmpl;
    reinterpret_cast<void (*)(TweakTemplate*, InstanceDir*)>(t->vt->slot_0c)(t, d);
    dir_destruct(d);
}

// @gow1 00396fb8  the block (with its size word) back to its pool
void instance_dir_destroy(Object* o) {
    instance_dir_destruct(o);
    auto* block = reinterpret_cast<u8*>(o) - 4;
    mem::pool_free(pool_for(*reinterpret_cast<be<u32>*>(block)), block);
}

const InstanceDirVt k_instance_dir_vt = {
    {instance_dir_destruct, instance_dir_destroy, object_set_name, object_set_hash, instance_dir_remove_at,
     instance_dir_remove, instance_dir_open, instance_dir_child, instance_dir_count, instance_dir_erase_at,
     dir_erase_quiet},
    instance_dir_pure};   // @gow1 004d6dd8

// inlined in each template's slot 0x10
InstanceDir* instance_dir_create(Dir* parent, const char* name, TweakTemplate* t, TemplateInstance* inst,
                                 const InstanceDirVt* vt) {
    auto* block = static_cast<u8*>(mem::pool_alloc(pool_for(0x30)));
    *reinterpret_cast<be<u32>*>(block) = 0x30;
    auto* d = reinterpret_cast<InstanceDir*>(block + 4);
    object_construct(d, name, kTypeGroup);
    d->vt = &g_dir_vt;
    d->parent = parent;
    d->_1c = -1;
    d->dirty = 0;
    d->children = nullptr;
    d->child_count = 0;
    d->capacity = 0;
    d->cursor = -1;
    auto* owner = reinterpret_cast<bep<ListNode>*>(g_vfs.owner.get());
    d->owner = owner;
    if (owner) list_push(owner, d);
    d->vt = &k_instance_dir_vt;
    d->tmpl = t;
    dir_add(parent, d);
    d->vt = vt;
    d->instance = inst;
    return d;
}

InstanceDir* instance_dir_create(const char* path, const char* name, TweakTemplate* t, TemplateInstance* inst,
                                 const InstanceDirVt* vt) {
    return instance_dir_create(static_cast<Dir*>(find(path)), name, t, inst, vt);
}

}  // namespace gowc::vfs
