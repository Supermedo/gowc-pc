// SuperMedo God of War Collection PC - decompiled GOW2: class 1's levels (instance levels; GOW1:
// src/gow1/engine/world_class.cpp instance_level_alloc 0x386a70, instance_level_construct 0x15e66c, the pools
// 0x37f774 / 0x1ceb58). GOW2's instances are 0x110 bytes, the level's node stack index is a byte, and the pool
// rings are in the GOW2 world level (world_level2.cpp: pools at +0xac, outer at +0x1c0, heap at +0x9c).
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "gow1/engine/level_set.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/model.h"
#include "gow1/render/view.h"
#include "gow1/engine/object.h"
#include "gow1/engine/world_level.h"
#include "gow1/mem/heap.h"
#include "gow2/engine/node_walk2.h"

extern "C" gowc::be<gowc::u32> g_007eec70[];   // +4.. the child slots by class (GOW1 g_child_slot 0x698648)
extern "C" {
// not decompiled yet (GOW2): the instance level object's slots (vtable 0x515b88; GOW1 g_instance_level_obj_vt)
using gowc::engine::ObjClass;
using gowc::engine::ObjHdr;
using gowc::engine::ObjDef;
// anim_player_update2 0x20e67c: class3_track2.cpp
}

#ifdef _WIN32
extern "C" __declspec(dllimport) unsigned short __stdcall RtlCaptureStackBackTrace(unsigned long, unsigned long, void**, unsigned long*);
#else
#include <execinfo.h>
#endif

namespace gowc::engine {

namespace {
// the instance tree (the root at the class +0x28, children rings at a node's +0xb4, a ring link's +8 its node)
template <class F> void instance_walk2(ObjClass* c, F visit) {
    const u32 root = u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(c) + 0x28));
    node_tree_walk2(
        u32(*ptr<be<u32>>(root + 0xb4)), [](ObjHdr* n) { return u32(*ptr<be<u32>>(addr_of(n) + 0xb4)); },
        [](u32 link) { return ptr<ObjHdr>(u32(*ptr<be<u32>>(link + 8))); }, visit);
}
}  // namespace

// @gow2 00420dbc  slot 0x30: every instance node paused if it is new (as class 4's 0x41d85c, over +0xb4 rings)
void instance_pause_all2(ObjClass* c) { instance_walk2(c, node_pause2); }
// @gow2 00420c24  slot 0x34: every instance node unpaused
void instance_resume_all2(ObjClass* c) { instance_walk2(c, node_resume2); }
void instance_attach2(Instance* in, Instance* child, s32 joint);   // 0x24caa0 (instance2.cpp)
void anim_player_update2(Obj* anim);   // 0x20e67c (class3_track2.cpp)

void model_alloc_world_joints2(Model* m);   // 0x257a44 (model2.cpp)

ObjHdr* instance_obj_alloc2(ObjClass* c, const ObjDef* def);   // 0x252654 (instance2.cpp)
bool instance_obj_construct2(ObjClass* c, ObjHdr* o, const ObjDef* def);   // 0x253e5c (instance2.cpp)
void node_level_dtor(ObjClass* c);   // 0x420a08 (src/engine/engine/level_slots.cpp)
void node_level_destroy_self(ObjClass* c);   // 0x41fe7c (src/engine/engine/level_slots.cpp)
bool instance_obj_deactivate(ObjClass* c, ObjHdr* o);   // 0x41e970 (src/engine/engine/level_slots.cpp)
void instance_obj_destroy(ObjClass* c, ObjHdr* o);   // 0x41de34 (src/engine/engine/level_slots.cpp)

void instance_level_obj_shutdown(ObjClass* c);   // 0x421164 (src/engine/engine/instance_level.cpp)

ObjHdr* instance_record_load2(ObjClass*, void* rec, void* payload);   // 0x25484c (instance_record2.cpp)
void instance_level_end2(ObjClass*, void*, ObjHdr* o);              // 0x252ce8

namespace {
// the GOW2 world level's pool table and outer level (WorldLevel2 in world_level2.cpp)
inline be<u32>& pools_of(u8* l, u32 cls) { return *reinterpret_cast<be<u32>*>(l + 0xac + cls * 4); }
inline u8* outer_of(u8* l) { return ptr<u8>(u32(*reinterpret_cast<be<u32>*>(l + 0x1c0))); }
inline mem::Heap* heap_of(u8* l) { return ptr<mem::Heap>(u32(*reinterpret_cast<be<u32>*>(l + 0x9c))); }
}  // namespace

// @gow2 00410e58  GOW1 world_pools 0x37f774: from l, the outermost level's pool ring for a class
PoolRing* world_pools2(u8* l, u32 cls) {
    while (u8* o = outer_of(l)) l = o;
    return ptr<PoolRing>(u32(pools_of(l, cls)));
}

// @gow2 002bac6c  GOW1 world_pool_create 0x1ceb58: a pool made on the outermost level's heap, added at the end
// of the class's ring there
mem::Pool* world_pool_create2(u8* l, u32 cls, u32 size, u32 count, u16 grow, u32 align) {
    if (u8* outer = outer_of(l)) {
        mem::heap_push(heap_of(outer));
        mem::Pool* p = world_pool_create2(outer, cls, size, count, grow, align);
        mem::heap_pop();
        return p;
    }
    if (!u32(pools_of(l, cls))) {
        auto* head = static_cast<PoolRing*>(mem::alloc(8));
        head->prev = head;
        head->next = head;
        pools_of(l, cls) = addr_of(head);
    }
    mem::Pool* p = mem::pool_create(mem::heap_current(), size, count, grow, align);
    auto* head = ptr<PoolRing>(u32(pools_of(l, cls)));
    auto* n = static_cast<PoolRing*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
    n->prev = nullptr;
    n->pool = p;
    PoolRing* last = head->prev;
    n->next = head;
    head->prev = n;
    n->prev = last;
    last->next = n;
    return p;
}

// GOW1 world_shared_pool (inlined in the managers that share a pool through the world): the first pool of a class's ring on the outermost
// world level, else a new one made on the current world level
mem::Pool* world_shared_pool2(u32 cls, u32 size, u32 count, u16 grow, u32 align) {
    ObjClass* wc = world_class();
    auto* w = ptr<u8>(wc->vt->slot_48(wc));
    PoolRing* ring = outer_of(w) ? world_pools2(outer_of(w), cls) : ptr<PoolRing>(u32(pools_of(w, cls)));
    return ring ? ring->next->pool.get() : world_pool_create2(w, cls, size, count, grow, align);
}

// @gow2 002525c8  slot 0x38 (GOW1 instance_level_obj_root_def 0x15e89c): a definition for its root node: class
// 1, an empty buffer on the current heap; GOW2's is 0x40 bytes (no word +8: the buffer at +0x20)
u32 instance_level_obj_root_def2(ObjClass*) {
    auto* d = static_cast<be<u32>*>(mem::alloc(0x40));
    d[0] = 1u;
    d[1] = 0u;
    auto* b = reinterpret_cast<HeapBuffer*>(d + 8);
    b->heap = mem::heap_current();
    b->size = 0;
    b->vt = &g_heap_buffer_vt;
    b->data = nullptr;
    return addr_of(d);
}

// @gow2 00420878  slot 8 (GOW1 instance_level_obj_register 0x385c24): the root node, made on the current heap and
// pushed on the node stack (its top a byte)
void instance_level_obj_register2(ObjClass* c) {
    auto* l = reinterpret_cast<InstanceLevel*>(c);
    l->root_def = ptr<const ObjDef>(reinterpret_cast<u32 (*)(ObjClass*, u32)>(l->vt->slot_38)(c, 0));
    auto* n = static_cast<LevelNode*>(mem::heap_alloc(mem::heap_current(), sizeof(LevelNode), 0x10));
    world_node_init_identity(n, l->root_def);
    n->children = nullptr;
    n->_b0 = 0;
    l->root = n;
    auto* head = static_cast<LevelNodeRing*>(mem::alloc(8));
    head->next = head;
    head->prev = head;
    n->children = head;
    auto& top = reinterpret_cast<s8*>(l)[0x6c];
    top = s8(top + 1);
    l->nodes[s32(top)] = l->root.get();
}

// GOW2 0x515b88 (GOW1 g_instance_level_obj_vt 0x4d4df0)
// @gow2 0024c2d8  GOW1 instance_activate_children 0x159090: every inactive child of the first 13 lists (GOW2's at
// +0xb8) activated; the animation players only when +0xf0 bit 0
void instance_activate_children2(Instance* in) {
    auto* raw = reinterpret_cast<u8*>(in);
    const u32 anim_slot = child_slot(3);
    for (u32 slot = 0; slot < 13; slot++) {
        if (slot == anim_slot && !(u16(*reinterpret_cast<be<u16>*>(raw + 0xf0)) & 1)) continue;
        for (u32 link = *reinterpret_cast<be<u32>*>(raw + 0xb8 + slot * 4); link;) {
            auto* o = ptr<ObjHdr>(link - 0x14);
            link = *ptr<be<u32>>(link);
            if (u16(o->state) & kObjStateActive) continue;
            ObjClass* c = obj_class_of(o);
            c->vt->activate(c, o);
        }
    }
}

// @gow2 00252db4  GOW1 instance_obj_can_activate 0x15dcfc: its children and its scene list's instances (+0xb4, each
// told kEventActivate) activated, then it is told
bool instance_obj_can_activate2(ObjClass*, ObjHdr* o) {
    auto* in = static_cast<Instance*>(o);
    if (static const char* al = std::getenv("GOWC_ACTLOG"); al && *al) {   // (n1 test aid: which instances come in, and why)
        const u32 d = *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(in) + 0x1c);
        const char* nm = d ? ptr<const char>(d + 8) : "?";
        if (std::strstr(nm, al)) {
            std::fprintf(stderr, "[act] inst %08x [%s] state %04x\n", addr_of(in), nm, u16(o->state));
            void* bt[12];
#ifdef _WIN32
            const unsigned short n = RtlCaptureStackBackTrace(0, 12, bt, nullptr);
#else
            const unsigned short n = static_cast<unsigned short>(::backtrace(bt, 12));
#endif
            std::fprintf(stderr, "[act] bt");
            for (unsigned short i = 0; i < n; i++) std::fprintf(stderr, " %p", bt[i]);
            std::fprintf(stderr, "\n");
        }
    }
    instance_activate_children2(in);
    if (u32 head = *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(in) + 0xb4)) {
        for (u32 n = *ptr<be<u32>>(head); n != head; n = *ptr<be<u32>>(n)) {
            auto* child = ptr<Instance>(*ptr<be<u32>>(n + 8));
            instance_activate_children2(child);
            InstanceEvent ev{};
            ev.type = kEventActivate;
            instance_notify(child, addr_of(&ev));
        }
    }
    InstanceEvent ev{};
    ev.type = kEventActivate;
    instance_notify(in, addr_of(&ev));
    return true;
}

void instance_deactivate_children2(Instance* in);   // 0x24d7e0 (instance2.cpp)

void message_forget2(ObjClass* sys, void* instance);   // 0x2346f4 (instance_put2.cpp)
void instance_destroy_children(Instance* owner, u32 slot);   // 0x24bf60 (src/engine/engine/object.cpp)

// @gow2 0024c26c  GOW1 instance_destroy_all_children 0x15840c (data: GOW2's child slot table is 0x7eec74 and its
// classes are renumbered: GOW1 23 -> 20, script 4 stays): the list class's children first, then the scripts', then
// slots 0..12
void instance_destroy_all_children2(Instance* owner) {
    instance_destroy_children(owner, u32(g_007eec70[1 + 20]));
    instance_destroy_children(owner, u32(g_007eec70[1 + 4]));
    for (u32 slot = 0; slot < 13; slot++) instance_destroy_children(owner, slot);
}

// @gow2 0025701c @gow2 0025708c  GOW1 model_free 0x161580 (shape: GOW2's Model keeps world_joints at +0x54, model.h): the world
// joints, the joint flags and the local joints freed
void model_free2(Model* m) {
    if (m->world_joints) mem::free(m->world_joints);
    if (m->joint_flags) mem::free(m->joint_flags);
    if (m->local_joints) mem::free(m->local_joints);
}

// @gow2 0024cf38 @gow2 0024c850  GOW1 instance_destruct 0x158d8c (open there only for model_free): the +0xf4 list's nodes back to
// pool_12 and its head to the level's pool (+0x94), the model freed, the scene list's nodes back and the head
// freed, then off its owner
void instance_destruct2(Instance* in) {
    auto* list = static_cast<DList*>(in->_f4.get());
    if (list) {
        for (DList* p = list->next; p != list;) {
            DList* next = p->next;
            mem::pool_free(mem::g_heaps.pool_12, p);
            p = next;
        }
        list->prev = list;
        list->next = list;
        ObjClass* c = obj_class_by_index(kClassInstance);
        u8* level = static_cast<u8*>(c->vt->slot_50(c, in));
        mem::pool_free(*reinterpret_cast<bep<mem::Pool>*>(level + 0x94), list);
    }
    if (in->model) model_free2(in->model);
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

// @gow2 00252a6c  GOW1 instance_obj_free 0x15db84, slot 0x54: destructed, its model and itself back to the level's pools
void instance_obj_free2(ObjClass* c, ObjHdr* o) {
    auto* l = reinterpret_cast<InstanceLevel*>(c);
    auto* in = static_cast<Instance*>(o);
    instance_destruct2(in);
    if (in->model) mem::pool_free(l->pools[1].get(), in->model.get());
    mem::pool_free(l->pools[0].get(), in);
}

// @gow2 002529f4  GOW1 instance_obj_can_free 0x15d734 (data: class 21 is 19 in GOW2): message 0x7b (going), its
// children destroyed, the message class forgets it
bool instance_obj_can_free2(ObjClass*, ObjHdr* o) {
    auto* in = static_cast<Instance*>(o);
    InstanceEvent m{};
    m.type = 0x7b;
    instance_notify(in, addr_of(&m));
    instance_destroy_all_children2(in);
    message_forget2(obj_class_by_index(19), in);
    return true;
}

// @gow2 00254560  GOW1 instance_obj_can_deactivate 0x15ecd0: message 0x7a (leaving), its children deactivated; one
// being destroyed takes the scene-list instances (+0xb4) still in their managers' banks with it
bool instance_obj_can_deactivate2(ObjClass* c, ObjHdr* o) {
    auto* in = static_cast<Instance*>(o);
    if (static const char* dl = std::getenv("GOWC_DEACTLOG"); dl) {   // (n1 test aid: which instances leave, and why)
        const u32 d = *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(in) + 0x1c);
        const char* nm = d ? ptr<const char>(d + 8) : "?";
        std::fprintf(stderr, "[deact] inst %08x [%s] state %04x\n", addr_of(in), nm, u16(o->state));
        if (*dl && std::strstr(nm, dl)) {
            void* bt[12];
#ifdef _WIN32
            const unsigned short n = RtlCaptureStackBackTrace(0, 12, bt, nullptr);
#else
            const unsigned short n = static_cast<unsigned short>(::backtrace(bt, 12));
#endif
            std::fprintf(stderr, "[deact] bt");
            for (unsigned short i = 0; i < n; i++) std::fprintf(stderr, " %p", bt[i]);
            std::fprintf(stderr, "\n");
        }
    }
    InstanceEvent m{};
    m.type = 0x7a;
    instance_notify(in, addr_of(&m));
    instance_deactivate_children2(in);
    if (!(u16(o->state) & kObjStateDestroy)) return true;
    const u32 head = *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(in) + 0xb4);
    if (!head) return true;
    for (u32 n = *ptr<be<u32>>(head); n != head;) {
        auto* ch = ptr<ObjHdr>(*ptr<be<u32>>(n + 8));
        n = *ptr<be<u32>>(n);
        if (cur_bank(set(class_by_type(obj_class(ch->id)))).items.get()[u16(ch->slot)]) {
            ch->state = u16(u16(ch->state) | kObjStateKill | kObjStateDestroy);
            c->vt->deactivate(c, ch);
        }
    }
    return true;
}

// @gow2 0041e59c  GOW1 instance_level_obj_activate: the instance (when it may) at the tail of the current node's
// list (+0xb4, 12-byte nodes {next, prev, instance}); its node at +0xb0. GOW2 has no limit on the active count.
bool instance_level_activate2(ObjClass* c, ObjHdr* o) {
    auto* l = reinterpret_cast<NodeLevel*>(c);
    if (!c->vt->can_activate(c, o)) return false;
    l->_70 = u32(l->_70) + 1;
    const s8 top = reinterpret_cast<s8*>(l)[0x6c];
    u8* node = static_cast<u8*>(l->nodes[s32(top)].get());
    u8* head = ptr<u8>(*reinterpret_cast<be<u32>*>(node + 0xb4));
    auto* n = static_cast<u8*>(mem::pool_alloc(mem::g_heaps.pool_12));
    auto w = [](u8* p, u32 off) -> be<u32>& { return *reinterpret_cast<be<u32>*>(p + off); };
    w(n, 4) = 0u;
    w(n, 8) = addr_of(o);
    const u32 old = w(head, 4);
    w(n, 0) = addr_of(head);
    w(head, 4) = addr_of(n);
    w(n, 4) = old;
    w(ptr<u8>(old), 0) = addr_of(n);
    o->state = u16(u16(o->state) | kObjStateActive);
    *reinterpret_cast<bep<void>*>(reinterpret_cast<u8*>(o) + 0xb0) = l->nodes[s32(reinterpret_cast<s8*>(l)[0x6c])].get();
    return true;
}

// @gow2 00255744  GOW1 instance_level_obj_update_all 0x15f924: the instances of its tree (depth first from the root
// node's (+0x28) children ring (+0xb4), a 16-frame stack of {ring head, position} with a byte index; each
// instance's own children ring is its +0xb4) that are being killed or destroyed (state bits 0/1, not bit 4) are
// collected and then deactivated through slot 0x20
void instance_level_obj_update_all2(ObjClass* c) {
    auto rd = [](u32 a, u32 off) { return u32(*ptr<be<u32>>(a + off)); };
    struct Frame {
        u32 head, pos;
    };
    Frame stack[16];
    s32 top = -1;
    ObjHdr* dying[64];
    s32 count = 0;
    const u32 root = rd(rd(addr_of(c), 0x28), 0xb4);
    if (root && rd(root, 0) != root) {
        top = 0;
        stack[0] = {root, rd(root, 0)};
    }
    while (top >= 0) {
        const u32 in = rd(stack[top].pos, 8);
        const u32 kids = rd(in, 0xb4);
        if (kids && rd(kids, 0) != kids) {
            ++top;
            stack[top] = {kids, rd(kids, 0)};
        } else {
            stack[top].pos = rd(stack[top].pos, 0);
            while (stack[top].pos == stack[top].head) {
                if (--top < 0) break;
                stack[top].pos = rd(stack[top].pos, 0);
            }
        }
        auto* o = ptr<ObjHdr>(in);
        const u16 st = o->state;
        if (!(st & 0x10) && (st & 3)) dying[count++] = o;
    }
    for (s32 i = 0; i < count; ++i) c->vt->deactivate(c, dying[i]);
}

const ObjClassVt g_instance_level_obj_vt2 = {
    node_level_dtor, node_level_destroy_self, instance_level_obj_register2, instance_level_obj_update_all2, instance_level_obj_shutdown, obj_class_create, instance_level_activate2,
    obj_class_update, instance_obj_deactivate, instance_obj_destroy, reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(instance_record_load2), reinterpret_cast<void (*)(ObjClass*)>(instance_level_end2), instance_pause_all2, instance_resume_all2, instance_level_obj_root_def2,
    obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44, obj_class_slot_48, instance_obj_alloc2, obj_class_slot_50,
    instance_obj_free2, instance_obj_construct2, reinterpret_cast<bool (*)(ObjClass*)>(instance_obj_can_free2), instance_obj_can_deactivate2, instance_obj_can_activate2,
    reinterpret_cast<ObjHdr* (*)(ObjClass*, const ObjDef*)>(obj_class_slot_50),   // 0x41e168: the same "return 0"
};

// @gow2 002537b8 @gow2 00252ebc  GOW1 instance_level_construct 0x15e66c (node_level_init inlined): class 1's three pools from the
// world (0x110-, 0xa0- and 8-byte objects); the definition's +0x50 at +0x98
void instance_level_construct2(InstanceLevel* l, const ObjDef* def) {
    auto* d = reinterpret_cast<const be<u32>*>(def);
    l->hdr.id = (u32(def->id) & 0x0fffffff) | 0x40000000;
    l->hdr.state = kObjStateNew;
    l->hdr.next = nullptr;
    l->hdr.prev = nullptr;
    l->hdr.guard = 0xdeadbeef;
    l->max_active = u32(d[3]);
    l->_1c = u32(d[2]);
    l->_20 = -1;
    reinterpret_cast<u8*>(l)[0x6c] = 0xff;   // the node stack's top: a byte in GOW2
    l->root = nullptr;
    l->_70 = 0;
    l->hdr.guard = u32(d[4]);
    auto* head = reinterpret_cast<LevelLinkRing*>(&l->ring_next);
    l->ring_prev = head;
    l->ring_next = head;
    const u32 h = u32(l->hdr.id) | 0x80000000u;
    l->hdr.id = (h & 0xf000ffff) | (u32(*reinterpret_cast<const be<u16>*>(reinterpret_cast<const u8*>(def) + 2)) << 16);
    l->_78 = 0;
    l->_74 = 1;
    l->vt = &g_instance_level_obj_vt2;
    l->hdr.slot = 0xffff;
    ObjClass* wc = world_class();
    auto* w = ptr<u8>(wc->vt->slot_48(wc));
    PoolRing* ring = outer_of(w) ? world_pools2(outer_of(w), 1) : ptr<PoolRing>(u32(pools_of(w, 1)));
    if (!ring) {
        l->pools[0] = world_pool_create2(w, 1, 0x110, 0, 0x20, 0x10);
        l->pools[1] = world_pool_create2(w, 1, 0xa0, 0, 0x20, 0x10);
        l->pools[2] = world_pool_create2(w, 1, 8, 0, 0x20, 4);
    } else {
        PoolRing* n = ring->next;
        l->pools[0] = n->pool;
        l->pools[1] = n->next->pool;
        l->pools[2] = n->next->next->pool;
    }
    l->_98 = u32(d[0x14]);
    l->_a0 = 0;
    l->_9c = 0;
}

// @gow2 0041ef20  slot 0x4c (GOW1 instance_level_alloc 0x386a70)
ObjHdr* instance_level_alloc2(ObjClass*, const ObjDef* def) {
    auto* l = static_cast<InstanceLevel*>(mem::alloc(sizeof(InstanceLevel)));
    instance_level_construct2(l, def);
    return l ? &l->hdr : nullptr;
}

void level_construct_obj2(ObjClass* c, ObjHdr* o, const ObjDef* def, u32 ring_off, u32 def_off, u32 parent_off);
void c0f_sphere_tree_alloc2(ObjClass* c);   // model_server2.cpp

namespace {
// GOW2's instance definitions: node_id at +0x20, attach_to at +0x68, attach_joint at +0x6a (GOW1 0x24/0x60/0x62)
inline u16 def_node_id2(Instance* n) { return *ptr<be<u16>>(addr_of(n->def.get()) + 0x20); }
inline s16 def_attach_to2(Instance* n) { return s16(*ptr<be<u16>>(addr_of(n->def.get()) + 0x68)); }
inline u16 def_attach_joint2(Instance* n) { return *ptr<be<u16>>(addr_of(n->def.get()) + 0x6a); }

// the PS3's pre-order walk of a level's tree (byte stack top; GOW1 NodeWalk, world_class.cpp)
struct NodeWalk2 {
    struct Frame { LevelNodeRing* head; LevelNodeRing* cursor; };
    Frame stack[32];
    s32 top = -1;
    explicit NodeWalk2(InstanceLevel* l) { enter(ptr<LevelNode>(addr_of(l->root.get()))->children.get()); }
    bool done() const { return top < 0; }
    Instance* node() const { return stack[top].cursor->node.get(); }
    bool enter(LevelNodeRing* r) {
        if (!r || r->next.get() == r) return false;
        ++top;
        stack[top] = {r, r->next.get()};
        return true;
    }
    void advance() {
        if (enter(ptr<LevelNodeRing>(addr_of(node()->scene_list.get())))) return;
        stack[top].cursor = stack[top].cursor->next.get();
        while (stack[top].cursor == stack[top].head) {
            if (--top < 0) return;
            stack[top].cursor = stack[top].cursor->next.get();
        }
    }
};

extern "C" gowc::be<gowc::u32> g_007eec70[];   // GOW2 g_child_slot
}  // namespace

// @gow2 00253564  (GOW1 instance_level_find_node 0x160004) the instance of the level's tree (pre-order) whose
// definition's node id (GOW2 +0x20) is `node_id`, when the level belongs to `parent` (null otherwise). Checked
// against the asm (tools/gow2_diff.py: the stack top a byte, the id at +0x20).
Instance* instance_level_find_node2(InstanceLevel* l, ObjClass* parent, u32 node_id) {
    if (l->parent.get() != parent) return nullptr;
    for (NodeWalk2 w(l); !w.done(); w.advance())
        if (def_node_id2(w.node()) == u16(node_id)) return w.node();
    return nullptr;
}

// @gow2 0025527c  GOW1 instance_level_collect_def 0x160ad0: every instance of the level's tree made from `def`
// appended to `list` (12-byte nodes {next, prev, instance} from the 12-byte pool); sub: then the same through its
// sub-levels (the +0x80 ring) that are instance levels (type 1)
void instance_level_collect_def2(InstanceLevel* l, const ObjDef* def, be<u32>* list, s32 sub) {
    for (NodeWalk2 w(l); !w.done(); w.advance()) {
        Instance* in = w.node();
        if (in->def.get() != def) continue;
        auto* n = static_cast<be<u32>*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
        n[2] = addr_of(in);
        n[1] = 0u;
        const u32 prev = list[1];
        n[0] = addr_of(list);
        list[1] = addr_of(n);
        n[1] = prev;
        *ptr<be<u32>>(prev) = addr_of(n);
    }
    if (sub == 0) return;
    const u32 head = addr_of(l) + 0x80;
    for (u32 link = *ptr<be<u32>>(head); link != head; link = *ptr<be<u32>>(link)) {
        const u32 o = *ptr<be<u32>>(link + 8);
        if (*ptr<be<u16>>(o + 6) != 1) continue;
        instance_level_collect_def2(ptr<InstanceLevel>(o), def, list, sub);
    }
}

// @gow2 00255504  GOW1 level_class_collect_def 0x160cd0: the same through every level of the class (no sub-levels)
void level_class_collect_def2(ObjClass* c, const ObjDef* def, be<u32>* list) {
    for (u32 link = addr_of(c->active.get()); link != 0; link = u32(*ptr<be<u32>>(link)))
        instance_level_collect_def2(link == 8 ? nullptr : ptr<InstanceLevel>(link - 0xc), def, list, 0);
}

// @gow2 00255e60  GOW1 instance_level_place 0x160238: each instance with an attach_to hangs from that instance
// of the level (else of the default context's level) at its joint, its local matrix made relative to the joint;
// then every instance, and those placed outside the level, hears it is placed (0x78)
void instance_level_place2(InstanceLevel* l) {
    Instance* outside[32];
    s32 outside_count = 0;
    for (NodeWalk2 w(l); !w.done();) {
        Instance* n = w.node();
        w.advance();
        if (n->owner) continue;
        const s16 to = def_attach_to2(n);
        if (to < 0) continue;
        Instance* target = nullptr;
        for (NodeWalk2 f(l); !f.done(); f.advance()) {
            Instance* m = f.node();
            if (m != n && def_node_id2(m) == u16(to)) {
                target = m;
                break;
            }
        }
        if (!target) {
            auto* d = ptr<LevelObjDef>(frame_find(current_frame(), "CXT_Default"));
            if (d && d->level) {
                auto* cxt = reinterpret_cast<InstanceLevel*>(sub_of_hdr(d->level.get()));
                target = instance_level_find_node2(cxt, l->parent.get(), u16(to));
                outside[outside_count++] = n;
            }
        }
        const u16 joint = def_attach_joint2(n);
        if (static const bool pl = std::getenv("GOWC_PLACELOG") != nullptr; pl) {   // (n1 test aid: each attach of a level's placing)
            auto nm = [](Instance* x) {
                const u32 d = x ? u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(x) + 0x1c)) : 0u;
                return d ? ptr<const char>(d + 8) : "?";
            };
            std::fprintf(stderr, "[place] level %08x %s to %d joint %d -> %s (outside %d, walk depth %d)\n",
                         addr_of(l), nm(n), to, joint, nm(target), outside_count, w.top);
        }
        // (port) a node whose children the walk went into is that level's place in the walk (its ring entry). The
        // attach unlinks that entry, gives it back to pool_12 and takes it straight back for the node's place in
        // the target's list, so climbing back the walk would go on along the target's list and take its 8-byte
        // head for an entry (rhod25: gopyramidcoll -> gobreakablebird -> gopushpullblock1). That place moves back
        // to the entry before it, whose next is the node's old next sibling once the entry is out.
        if (u16(n->state) & 4) {
            for (s32 i = 0; i < w.top; ++i)
                if (w.stack[i].cursor->node.get() == n) w.stack[i].cursor = w.stack[i].cursor->prev.get();
        }
        instance_attach2(target, n, s16(joint));
        // the target's class 3 object updated with its +0x2c cleared, then put back
        if (u32 link = addr_of(target->children[u32(g_007eec70[4])].get())) {
            if (link != 0x14) {
                auto& v = *ptr<be<f32>>(link - 0x14 + 0x2c);
                const f32 keep = v;
                v = 0.0f;
                anim_player_update2(ptr<Obj>(link - 0x14));
                v = keep;
            }
        }
        model_alloc_world_joints2(target->model.get());
        Model* model = target->model.get();
        if (u64(model->stamp) != u64(g_xform_stamp)) model_update(model, g_xform_stamp);
        const Mat4 at = model->world_joints.get()[joint];
        const Mat4 local = n->local;
        Mat4 to_joint, rel;
        render::mat4_inverse_affine(&to_joint, &at);
        render::mat4_mul(&rel, &local, &to_joint);
        n->local = rel;
        node_touch(n);
    }
    for (NodeWalk2 w(l); !w.done();) {
        Instance* n = w.node();
        w.advance();
        InstanceEvent ev{};
        ev.type = kEventPlaced;
        instance_notify(n, addr_of(&ev));
    }
    for (s32 i = 0; i < outside_count; ++i) {
        InstanceEvent ev{};
        ev.type = kEventPlaced;
        instance_notify(outside[i], addr_of(&ev));
    }
}

// @gow2 00256728  slot 0x58 (GOW1 instance_level_construct_obj 0x160d48, with node_level_construct_obj inlined):
// its instances placed, then the first class-15 object of its ring has its sphere-tree buffers made (0x287e28)
bool instance_level_construct_obj2(ObjClass* c, ObjHdr* o, const ObjDef* def) {
    level_construct_obj2(c, o, def, 0x80, 0x7c, 0x88);
    auto* l = o ? reinterpret_cast<InstanceLevel*>(sub_of_hdr(o)) : nullptr;
    instance_level_place2(l);
    auto* head = reinterpret_cast<LevelLinkRing*>(&l->ring_next);
    for (LevelLinkRing* n = head->next; n != head; n = n->next) {
        if (u16(n->object->hdr.id) == 0xf) {
            c0f_sphere_tree_alloc2(n->object.get());
            break;
        }
    }
    return true;
}

void instance_detach2(Instance* in, Instance* child, u32 keep);   // 0x24d574 (instance_put2.cpp)

// @gow2 00255bf0  (GOW1 instance_level_detach_all 0x15fdac) an instance level's attached instances (attach_to set,
// +0x1c +0x68, and an owner +0x18) let go of their owners (collected first, in the tree's pre-order; at most 32),
// then the same for each instance level (type 1) of its ring (+0x80)
void instance_level_detach_all2(InstanceLevel* l) {
    Instance* attached[32];
    s32 count = 0;
    for (NodeWalk2 w(l); !w.done();) {
        Instance* n = w.node();
        w.advance();
        const u32 na = addr_of(n);
        if (def_attach_to2(n) >= 0 && u32(*ptr<be<u32>>(na + 0x18)) != 0 && count < 32) attached[count++] = n;
    }
    for (s32 i = 0; i < count; ++i)
        instance_detach2(ptr<Instance>(u32(*ptr<be<u32>>(addr_of(attached[i]) + 0x18))), attached[i], 0);
    const u32 head = addr_of(l) + 0x80;
    for (u32 link = *ptr<be<u32>>(head); link != head;) {
        const u32 o = *ptr<be<u32>>(link + 8);
        link = *ptr<be<u32>>(link);
        if (*ptr<be<u16>>(o + 6) == 1) instance_level_detach_all2(ptr<InstanceLevel>(o));
    }
}

}  // namespace gowc::engine
