// SuperMedo God of War Collection PC - decompiled GOW1: Instance construction, attaching children, activation
// and the per-definition instance cache (see object.h).
#include <cstdio>
#include <initializer_list>
#include "gow1/engine/instance.h"

#include "gow1/engine/frame_registry.h"
#include "gow1/engine/model.h"
#include "gow1/engine/model_obj.h"
#include "gow1/engine/c13_part.h"
#include "gow1/engine/world_level.h"
#include "gow1/mem/heap.h"
#include "sdk/libc.h"

// not decompiled yet
extern "C" {
}

namespace gowc::engine {

be<s32> g_instance_cache_max;   // @gow1 00698438 instances a cache entry may create beyond its prefill

namespace {
inline ObjClass* mgr(u32 cls) { return g_006cffd0[cls]; }
inline void* next_link(void* link) { return *static_cast<bep<void>*>(link); }
}  // namespace

// ---------------------------------------------------------------------------------------------------------
// construction

// mgr is the Instance class manager (its pool +0x90 holds the models).
// @gow1 00158a5c @gow1 00158bf4
void instance_construct(Instance* in, const ObjDef* def, ObjClass* mgr) {
    world_node_init_identity(in, def);
    in->scene_list = nullptr;
    in->_b0 = 0;
    for (int i = 0; i < 13; i++) in->children[i] = nullptr;
    in->flags = 0;
    in->model = nullptr;
    mem::Pool* pool = *reinterpret_cast<bep<mem::Pool>*>(reinterpret_cast<u8*>(mgr) + 0x90);
    u32 type = obj_type(def->id);
    if (type == 2) {
        auto* idef = reinterpret_cast<InstanceDef*>(const_cast<ObjDef*>(def));
        in->flags = u32(u16(idef->flags));
        idef->instance = in;
        auto* mdef = reinterpret_cast<const ModelDef*>(idef->model_def.get());
        if (mdef && obj_type(mdef->id) == 4) {
            auto* m = static_cast<Model*>(mem::pool_alloc(pool));
            model_construct(m, in, mdef);
            in->model = m;
        }
    } else if (type == 4) {
        auto* m = static_cast<Model*>(mem::pool_alloc(pool));
        model_construct(m, in, reinterpret_cast<const ModelDef*>(def));
        in->model = m;
    }
    in->callback_arg = 0;
    in->children[13] = nullptr;
    in->_f4 = nullptr;
    in->callback = nullptr;
}

// @gow1 00158d8c @gow2-open 0024cf38 @gow1 001595a0
void instance_destruct(Instance* in) {
    auto* list = static_cast<DList*>(in->_f4.get());
    if (list) {
        for (DList* p = list->next; p != list;) {
            DList* next = p->next;
            mem::pool_free(mem::g_heaps.pool_12, p);
            p = next;
        }
        list->prev = list;
        list->next = list;
        ObjClass* c = mgr(kClassInstance);
        u8* level = static_cast<u8*>(c->vt->slot_50(c, in));
        mem::pool_free(*reinterpret_cast<bep<mem::Pool>*>(level + 0x94), list);
    }
    if (in->model) model_free(in->model);
    auto* scene = static_cast<DList*>(in->scene_list.get());
    if (scene) {
        if (scene != scene->next.get()) {
            DList* p = scene->next;
            do {
                DList* next = p->next;
                mem::pool_free(mem::g_heaps.pool_12, p);
                p = next;
            } while (scene != p);
        }
        scene->prev = scene;
        scene->next = scene;
        mem::free_checked(scene);
    }
    obj_detach(in);
}

// @gow1 00382c98  the node re-placed under `parent` (null: its level's root): an active node is deactivated
// and activated again by its level with `parent` on top of the level's node stack
void node_reparent(Instance* parent, Node* child) {
    auto* hdr = reinterpret_cast<ObjHdr*>(child);
    ObjClass* c = mgr(u32(hdr->id) & 0xffff);
    auto* lvl = static_cast<NodeLevel*>(c->vt->slot_50(c, hdr));
    void* under = parent ? static_cast<void*>(parent) : lvl->root.get();
    auto* lc = reinterpret_cast<ObjClass*>(lvl);
    if (u16(hdr->state) & kObjStateActive) lc->vt->deactivate(lc, hdr);
    const s32 top = s32(lvl->node_top) + 1;
    lvl->node_top = top;
    lvl->nodes[top] = under;
    lc->vt->activate(lc, hdr);
    lvl->node_top = s32(lvl->node_top) - 1;
}

// @gow1 00382dc0  the node put back under its level's root, when its class's current set holds it (the
// set record (12 bytes) at class +0x24 indexed by class +0x44: +0 the per-slot words); `in` unused
void node_unparent(Instance*, Node* child) {
    auto* hdr = reinterpret_cast<ObjHdr*>(child);
    ObjClass* c = mgr(u32(hdr->id) & 0xffff);
    const u8* cb = reinterpret_cast<const u8*>(c);
    const u32 sets = *reinterpret_cast<const be<u32>*>(cb + 0x24);
    const u32 cur = *reinterpret_cast<const be<u32>*>(cb + 0x44);
    const u32 words = *ptr<be<u32>>(sets + cur * 12);
    if (u32(*ptr<be<u32>>(words + u32(u16(hdr->slot)) * 4)) == 0) return;
    auto* lvl = static_cast<NodeLevel*>(c->vt->slot_50(c, hdr));
    void* under = lvl->root.get();
    auto* lc = reinterpret_cast<ObjClass*>(lvl);
    if (u16(hdr->state) & kObjStateActive) lc->vt->deactivate(lc, hdr);
    const s32 top = s32(lvl->node_top) + 1;
    lvl->node_top = top;
    lvl->nodes[top] = under;
    lc->vt->activate(lc, hdr);
    lvl->node_top = s32(lvl->node_top) - 1;
}

// Hangs child under the instance, following one of its joints. The first child also registers the
// instance with its level's scene (class 27 manager).
// @gow1 00158ef4
void instance_attach(Instance* in, Node* child, s16 joint) {
    child->joint = joint;
    node_touch(child);
    instance_add_child(in, child);
    if (in->scene_list) {
        node_reparent(in, child);
        return;
    }
    ObjClass* c = mgr(kClassInstance);
    u8* level = static_cast<u8*>(c->vt->slot_50(c, in));
    u8* owner = *reinterpret_cast<bep<u8>*>(level + 0x88);   // C++ object, ObjHdr at +4
    auto* hdr = reinterpret_cast<ObjHdr*>(owner + 4);
    ObjClass* oc = mgr(obj_class(hdr->id));
    oc->vt->slot_40(oc, hdr);
    auto* l = static_cast<DList*>(mem::alloc(8));
    l->prev = l;
    l->next = l;
    in->scene_list = l;
    ObjClass* scene = mgr(27);
    scene->vt->slot_44(scene);
    node_reparent(in, child);
}

// @gow1 001593f8
void instance_detach(Instance* in, Node* child) {
    child->joint = -1;
    node_touch(child);
    node_unparent(in, child);
    instance_remove_child(in, child);
}

// ---------------------------------------------------------------------------------------------------------
// activation

// Activates every inactive child in the first 13 lists; the animation players only when flags bit 0.
// @gow1 00159090
void instance_activate_children(Instance* in) {
    u32 anim_slot = child_slot(kClassAnim);
    for (u32 slot = 0; slot < 13; slot++) {
        if (slot == anim_slot && !(u32(in->flags) & 1)) continue;
        for (void* link = in->children[slot]; link;) {
            Obj* o = obj_from_link(link);
            link = next_link(link);
            if (u16(o->state) & kObjStateActive) continue;
            ObjClass* c = obj_class_of(o);
            c->vt->activate(c, o);
        }
    }
}

// Deactivates the children; child instances are detached instead.
// @gow1 00159488
void instance_deactivate_children(Instance* in) {
    u32 inst_slot = child_slot(kClassInstance);
    for (u32 slot = 0; slot < 13; slot++) {
        for (void* link = in->children[slot]; link;) {
            Obj* o = obj_from_link(link);
            link = next_link(link);
            if (slot == inst_slot) {
                instance_detach(in, static_cast<Node*>(o));
            } else if (u16(o->state) & kObjStateActive) {
                ObjClass* c = obj_class_of(o);
                c->vt->deactivate(c, o);
            }
        }
    }
}

// @gow1 001591b4 @gow2-twin 0024cb80
void instance_deactivate_class(Instance* in, u32 cls) {
    for (void* link = in->children[child_slot(cls)]; link;) {
        Obj* o = obj_from_link(link);
        link = next_link(link);
        if (!(u16(o->state) & kObjStateActive)) continue;
        ObjClass* c = obj_class_of(o);
        c->vt->deactivate(c, o);
    }
}

// @gow1 00159278 @gow2-twin 0024cc44
void instance_deactivate_anims(Instance* in) { instance_deactivate_class(in, kClassAnim); }

// @gow1 00159334  (GOW2's 0x24cd00 is instance_activate_class2, src/gow2/engine/instance2.cpp)
void instance_activate_class(Instance* in, u32 cls) {
    for (void* link = in->children[child_slot(cls)]; link;) {
        Obj* o = obj_from_link(link);
        link = next_link(link);
        if (u16(o->state) & kObjStateActive) continue;
        ObjClass* c = obj_class_of(o);
        c->vt->activate(c, o);
    }
}

// ---------------------------------------------------------------------------------------------------------
// instance cache: free instances per definition, kept in a skip list keyed by the definition address

// instance_cache_init: src/engine/engine/skipmap.cpp

// skipmap_init: src/engine/engine/skipmap.cpp

// skipmap_free: src/engine/engine/skipmap.cpp

// skipmap_search / skipmap_random_level / skipmap_find / skipmap_remove / skipmap_insert: src/engine/engine/skipmap.cpp

namespace {
CacheEntry* cache_entry(SkipMap* cache, const ObjDef* def) {
    be<u32> key = addr_of(def);
    auto* e = static_cast<CacheEntry*>(skipmap_find(cache, &key));
    if (!e) {
        e = static_cast<CacheEntry*>(mem::alloc(sizeof(CacheEntry)));
        e->free_count = 0;
        e->created = 0;
        e->max = g_instance_cache_max;
        e->list.prev = &e->list;
        e->list.next = &e->list;
        be<u32> key2 = addr_of(def);
        skipmap_insert(cache, &key2, e);
    }
    return e;
}

void list_push_front(DList* head, DList* n) {
    n->next = nullptr;
    DList* first = head->next;
    n->prev = head;
    head->next = n;
    n->next = first;
    first->prev = n;
}

// list_pop_front moved to src/engine/engine/instance_cache.cpp
}  // namespace

// @gow1 0015aac8  the hashed Extra/GO name: prefills the world's current level cache
void instance_cache_prefill_hash(u32 hash, s32 count) {
    auto* def = static_cast<const ObjDef*>(find_hashed(hash));
    if (!def) return;
    ObjClass* world = g_006cffd0[27].get();
    auto* wl = ptr<WorldLevel>(world->vt->slot_48(world));
    instance_cache_prefill(&wl->instances, def, count);
}

// @gow1 0015a908  the named definition: prefills the world's current level cache
void instance_cache_prefill_named(const char* name, s32 count) {
    auto* def = static_cast<const ObjDef*>(find_named(name));
    if (!def) return;
    ObjClass* world = g_006cffd0[27].get();
    auto* wl = ptr<WorldLevel>(world->vt->slot_48(world));
    instance_cache_prefill(&wl->instances, def, count);
}

// @gow1 0015a7e0  the named definition's cache entry: looked up in the world's current level, then each level
// it was made under (+0x50) in turn; null when none has one (or no such name)
CacheEntry* instance_cache_find_named(const char* name) {
    auto* def = static_cast<const ObjDef*>(find_named(name));
    if (!def) return nullptr;
    ObjClass* world = g_006cffd0[27].get();
    auto* wl = ptr<WorldLevel>(world->vt->slot_48(world));
    while (wl) {
        be<u32> key = addr_of(def);
        if (auto* e = static_cast<CacheEntry*>(skipmap_find(&wl->instances, &key))) return e;
        wl = ptr<WorldLevel>(u32(wl->_50[0]));
    }
    return nullptr;
}

// @gow1 0015a8a0  (GOW2: instance_cache_free_named2 0x24dd14, src/gow2/engine/instance2.cpp) the named definition's cached free instances (0: no entry)
s32 instance_cache_free_named(const char* name) {
    const CacheEntry* e = instance_cache_find_named(name);
    return e ? s32(e->free_count) : 0;
}

// @gow1 0015a8d4 @gow2-open 0024dd48  the named definition has a cache entry somewhere up the level chain
s32 instance_cache_has_named(const char* name) {
    return instance_cache_find_named(name) != nullptr ? 1 : 0;
}

// @gow1 0015a9a0  an instance of the definition can be had: some level's entry has a free one or room to make
// one (created below max)
s32 instance_cache_available(const ObjDef* def) {
    ObjClass* world = g_006cffd0[27].get();
    auto* wl = ptr<WorldLevel>(world->vt->slot_48(world));
    while (wl) {
        be<u32> key = addr_of(def);
        if (auto* e = static_cast<CacheEntry*>(skipmap_find(&wl->instances, &key))) {
            if (s32(e->free_count) > 0) return 1;
            return s32(e->created) < s32(e->max) ? 1 : 0;
        }
        wl = ptr<WorldLevel>(u32(wl->_50[0]));
    }
    return 0;
}

// Creates count instances of def up front (inactive, children deactivated).
// @gow1 00159a84
void instance_cache_prefill(SkipMap* cache, const ObjDef* def, s32 count) {
    CacheEntry* e = cache_entry(cache, def);
    e->max = s32(e->max) + count;
    for (s32 i = 0; i < count; i++) {
        ObjClass* c = mgr(obj_class(def->id));
        auto* in = static_cast<Instance*>(static_cast<ObjHdr*>(c->vt->create(c, def)));
        in->flags = u32(in->flags) | 2;
        instance_deactivate_children(in);
        auto* n = static_cast<DList*>(mem::pool_alloc(mem::g_heaps.pool_12));
        n->value = in;
        list_push_front(&e->list, n);
        e->created = s32(e->created) + 1;
        e->free_count = s32(e->free_count) + 1;
    }
}

// An instance of def: a free cached one (reset, restarted) or a new one while the entry allows it.
// relink: give the instance and its children the slots of their managers again.
// @gow1 00159c38
Instance* instance_cache_get(SkipMap* cache, const ObjDef* def, u32 relink) {
    CacheEntry* e = cache_entry(cache, def);
    if (s32(e->free_count) < 1) {
        if (s32(e->created) >= s32(e->max)) return nullptr;
        ObjClass* c = mgr(obj_class(def->id));
        ObjHdr* o = c->vt->create(c, def);
        ObjClass* oc = obj_class_of(o);
        oc->vt->activate(oc, o);
        e->created = s32(e->created) + 1;
        return static_cast<Instance*>(o);
    }
    DList* n = e->list.next;
    auto* in = static_cast<Instance*>(n->value.get());
    e->free_count = s32(e->free_count) - 1;
    list_pop_front(&e->list);
    mem::pool_free(mem::g_heaps.pool_12, n);
    if (relink) {
        ObjClass* c = mgr(kClassInstance);
        in->slot = u16(s32(*reinterpret_cast<be<s32>*>(ptr<u8>(c->vt->slot_48(c)) + 0x20)));
    }
    for (int slot = 0; slot < 13; slot++) {
        for (void* link = in->children[slot]; link; link = next_link(link)) {
            Obj* o = obj_from_link(link);
            if (obj_class(o->id) == kClassAnim) anim_player_reset(o, 0, 0);
            if (obj_class(o->id) == 0xf) {
                u8* set = *reinterpret_cast<bep<u8>*>(reinterpret_cast<u8*>(o) + 0xd0);
                s32 n = *reinterpret_cast<be<s32>*>(set + 4);
                for (s32 i = 0; i < n; i++) {
                    u8* item = reinterpret_cast<bep<u8>*>(reinterpret_cast<bep<u8>*>(set + 8)->get())[i];
                    void* x = *reinterpret_cast<bep<void>*>(item + 0x44);
                    if (x && !(anim_player_flags(static_cast<Obj*>(x)) & 1)) {
                        *reinterpret_cast<be<u32>*>(item + 0x30) = u32(*reinterpret_cast<be<u32>*>(item + 0x34));
                        anim_player_restart(static_cast<Obj*>(x));
                    }
                }
            }
            if (relink) {
                ObjClass* c = obj_class_of(o);
                o->slot = u16(s32(*reinterpret_cast<be<s32>*>(ptr<u8>(c->vt->slot_48(c)) + 0x20)));
            }
        }
    }
    instance_reset(in, 0);
    ObjClass* c = obj_class_of(in);
    c->vt->activate(c, in);
    return in;
}

// An instance of def from the cache of the first level that knows def: the world's current level, then the
// levels current when it was made (_50[0], outward). A known def whose entry is used up gives none; a def no
// level knows yet gets an entry in the current level. Only the current level's instances are relinked.
// @gow1 0015ab60
Instance* instance_from_def(const ObjDef* def) {
    ObjClass* world = g_006cffd0[27].get();
    for (auto* wl = ptr<WorldLevel>(world->vt->slot_48(world)); wl; wl = ptr<WorldLevel>(u32(wl->_50[0]))) {
        const be<u32> key = addr_of(def);
        auto* e = static_cast<CacheEntry*>(skipmap_find(&wl->instances, &key));
        if (!e) continue;
        if (s32(e->free_count) < 1 && s32(e->created) >= s32(e->max)) return nullptr;
        const u32 current = world->vt->slot_48(world);
        return instance_cache_get(&wl->instances, def, addr_of(wl) == current ? 1 : 0);
    }
    auto* wl = ptr<WorldLevel>(world->vt->slot_48(world));
    return instance_cache_get(&wl->instances, def, 1);
}

// An instance of the named definition (instance_from_def), or null when no frame names it.
// @gow1 0015ad04
Instance* instance_from_name(const char* name) {
    auto* def = static_cast<const ObjDef*>(find_named(name));
    if (!def) return nullptr;
    ObjClass* world = g_006cffd0[27].get();
    world->vt->slot_48(world);   // (the result is not used)
    return instance_from_def(def);
}

// c4_obj_parent_level (0x15ad84) moved to src/engine/engine/instance_level.cpp (GOW2 0x24eed8 shares it)

// instance_cache_destroy (0x159ff4) moved to src/engine/engine/instance_cache.cpp (GOW2 0x24e324 shares it)

// @gow1 0015a188  an instance handed back to its definition's cache entry: off its parent and inactive, its
// children deactivated, its first model back to full colour, its messages forgotten, its plain particle
// systems released and class 26 objects emptied; the instances hanging from it are let go where they are
// (their world matrix becomes their local one); its animation players reset; then it joins the free list
void instance_cache_put(SkipMap* cache, Instance* in) {
    if (Instance* owner = in->owner.get()) instance_detach(owner, in);
    if (u16(in->state) & kObjStateActive) {
        ObjClass* c = obj_class_of(in);
        c->vt->deactivate(c, in);
    }
    instance_deactivate_children(in);
    if (void* link = in->children[child_slot(15)].get()) {
        if (auto* model = reinterpret_cast<ModelObj*>(static_cast<u8*>(link) - 0x14)) model_obj_reset_color(model);
    }
    message_forget(g_006cffd0[21].get(), in);
    for (void* link = in->children[child_slot(19)].get(); link; link = *static_cast<bep<void>*>(link)) {
        Obj* o = obj_from_link(link);
        if (obj_type(u32(o->id)) == 0) c13_part_release(o);
    }
    for (void* link = in->children[child_slot(26)].get(); link; link = *static_cast<bep<void>*>(link))
        c26_obj_release(obj_from_link(link));

    // the PS3 walks the ring with its 16-deep tree iterator but never enters a child's ring
    auto* head = static_cast<LevelNodeRing*>(in->scene_list.get());
    if (head && head->next.get() != head) {
        LevelNodeRing* cursor = head->next;
        for (;;) {
            Instance* child = cursor->node;
            cursor = cursor->next;
            const bool last = cursor == head;
            if (child->owner) {
                const be<f32>* src;
                if (s16(child->joint) == kJointNone) {
                    src = child->local.m;
                } else {
                    if (u64(child->stamp) != u64(g_xform_stamp)) node_update_world(child, g_xform_stamp);
                    src = child->world.m;
                }
                Mat4 m;
                for (int k = 0; k < 16; ++k) m.m[k] = f32(src[k]);
                instance_detach(in, child);
                child->local = m;
                node_touch(child);
            }
            if (last) break;
        }
    }

    const be<u32> key = u32(addr_of(in->def.get()));
    auto* entry = static_cast<CacheEntry*>(skipmap_find(cache, &key));
    for (u32 k = 0; k < 13; ++k) {
        for (void* link = in->children[k].get(); link; link = *static_cast<bep<void>*>(link)) {
            Obj* o = obj_from_link(link);
            if (obj_class(u32(o->id)) == kClassAnim) anim_player_reset(o, 0, 0);
        }
    }
    entry->free_count = s32(entry->free_count) + 1;
    auto* n = static_cast<DList*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
    n->next = nullptr;
    n->value = in;
    DList* first = entry->list.next;
    n->prev = &entry->list;
    entry->list.next = n;
    n->next = first;
    first->prev = n;
}

// @gow1 0015a774  an instance handed back to the cache of the level it lives in (+0x88, +0x188)
void instance_def_release(void* def) {
    ObjClass* c = mgr(kClassInstance);
    auto* level = static_cast<u8*>(c->vt->slot_50(c, static_cast<ObjHdr*>(def)));
    instance_cache_put(reinterpret_cast<SkipMap*>(reinterpret_cast<bep<u8>*>(level + 0x88)->get() + 0x188),
                       static_cast<Instance*>(def));
}

}  // namespace gowc::engine
