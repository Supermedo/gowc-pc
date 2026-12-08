// SuperMedo God of War Collection PC - decompiled GOW2: class 4's levels (the script nodes' node level; GOW1
// src/gow1/engine/level_sets.cpp C4Level / c4_level_alloc 0x383734 / g_c4_obj_vt 0x4d4ab8). GOW2's node levels
// keep the node stack's top in a byte (+0x6c), set id bit 31, and the root node's definition is 0x50 bytes.
#include "gow1/engine/world_level.h"
#include "gow1/mem/heap.h"
#include "gow2/engine/node_walk2.h"

extern "C" gowc::be<gowc::u32> g_007eec6c;   // the script object whose first run / run is being called

extern "C" {
using gowc::engine::ObjClass;
using gowc::engine::ObjHdr;
using gowc::engine::ObjDef;
// not decompiled yet (GOW2): the class 4 level object's slots (vtable 0x5157e8)

}

namespace gowc::engine {

void c4_obj_shutdown(ObjClass* c);   // 0x41d180 (src/engine/engine/level_slots.cpp)

namespace {
// the class 4 node tree (the root at the class +0x28, children rings at a node's +0x24, a ring link is its node's
// header +8)
template <class F> void c4_walk2(ObjClass* c, F visit) {
    const u32 root = u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(c) + 0x28));
    node_tree_walk2(
        u32(*ptr<be<u32>>(root + 0x24)), [](ObjHdr* n) { return u32(*ptr<be<u32>>(addr_of(n) + 0x24)); },
        [](u32 link) { return ptr<ObjHdr>(link ? link - 8 : 0u); }, visit);
}
}  // namespace

// @gow2 0041d85c  (GOW1 c4_obj_pause_all 0x384f38) slot 0x30: every class 4 node paused if it is new
void c4_obj_pause_all2(ObjClass* c) { c4_walk2(c, node_pause2); }
// @gow2 0041d6a4  (GOW1 c4_obj_resume_all 0x384d94) slot 0x34: every class 4 node unpaused
void c4_obj_resume_all2(ObjClass* c) { c4_walk2(c, node_resume2); }

void node_level_dtor(ObjClass* c);   // 0x41ccc0 (src/engine/engine/level_slots.cpp)
void node_level_destroy_self(ObjClass* c);   // 0x41cd74 (src/engine/engine/level_slots.cpp)

ObjHdr* c4_level_record_load2(ObjClass*, void* rec, void* payload);   // 0x25137c (c4_record2.cpp)

bool pooled_construct(ObjClass* c, ObjHdr* o, const ObjDef*);   // render/texture_server.cpp
bool obj_class_can_free(ObjClass*);                              // obj_class.cpp
ObjHdr* obj_class_find_existing(ObjClass*, const ObjDef*);
void obj_class_slot_2c(ObjClass*);

namespace {
// a class 4 level (0x90 bytes, as GOW1)
struct C4Level2 : NodeLevel {
    bep<mem::Pool> pool;   // 0x8c class-4 objects
};
GOWC_SIZE(C4Level2, 0x90);

// a class 4 level's node (0x28 bytes, as GOW1)
struct C4NodeRing2 {
    bep<C4NodeRing2> next, prev;
    bep<void> node;   // (the head: itself)
};
struct C4Node2 {
    ObjHdr hdr;                     // 0x00
    be<u32> _14;                    // 0x14
    be<u32> _18;                    // 0x18
    bep<const ObjDef> def;          // 0x1c
    be<u32> _20;                    // 0x20
    bep<C4NodeRing2> children;      // 0x24
};
GOWC_SIZE(C4Node2, 0x28);

s8& node_top2(NodeLevel* l) { return reinterpret_cast<s8*>(l)[0x6c]; }

// @gow2 0024fd68 @gow2 0024fd1c  GOW1 c4_root_def_init 0x15bc34: GOW2's is 0x50 bytes; +0x08 .. +0x1f are left as they are
void c4_root_def_init2(u8* d) {
    auto w = [d](u32 off) -> be<u32>& { return *reinterpret_cast<be<u32>*>(d + off); };
    auto h = [d](u32 off) -> be<u16>& { return *reinterpret_cast<be<u16>*>(d + off); };
    w(4) = 0u;
    w(0) = 4u;
    w(0x4c) = 0u;
    h(0x20) = 0;
    h(0x22) = 0;
    h(0x42) = 0;
    h(0x40) = 0;
    for (u32 off = 0x24; off <= 0x3c; off += 4) w(off) = 0u;
    w(0x44) = 0u;
    w(0x48) = 0u;
}
}  // namespace

// @gow2 0041b888  slot 0x38 (GOW1 c4_level_root_def 0x383860): a definition for its root node
u32 c4_level_root_def2(ObjClass*) {
    auto* d = static_cast<u8*>(mem::alloc(0x50));
    c4_root_def_init2(d);
    return addr_of(d);
}

// @gow2 0041b62c  slot 8 (GOW1 c4_level_register 0x384c74): the root node, pushed on the node stack (its top a byte)
void c4_level_register2(ObjClass* c) {
    auto* l = reinterpret_cast<C4Level2*>(c);
    l->root_def = ptr<const ObjDef>(reinterpret_cast<u32 (*)(ObjClass*, u32)>(l->vt->slot_38)(c, 0));
    auto* n = static_cast<C4Node2*>(mem::alloc(sizeof(C4Node2)));
    const ObjDef* d = l->root_def;
    n->hdr.id = (u32(d->id) & 0x0fffffff) | 0x40000000;
    n->hdr.state = kObjStateNew;
    n->hdr.next = nullptr;
    n->hdr.prev = nullptr;
    n->_18 = 0;
    n->def = d;
    n->hdr.guard = 0xdeadbeef;
    n->children = nullptr;
    n->_20 = 0;
    l->root = n;
    auto* head = static_cast<C4NodeRing2*>(mem::alloc(sizeof(C4NodeRing2)));
    head->prev = head;
    head->next = head;
    head->node = head;
    n->children = head;
    s8& top = node_top2(l);
    top = s8(top + 1);
    l->nodes[s32(top)] = l->root.get();
}

u8* anim_first_frame2(u8* res);                                   // model2.cpp
void* class3_channel_open_track(u8* ch, u8* data, u32 mode);      // 0x210ae4
PoolRing* world_pools2(u8* l, u32 cls);                            // instance_level2.cpp
mem::Pool* world_pool_create2(u8* l, u32 cls, u32 size, u32 count, u16 grow, u32 align);

namespace {
u32 w32(const u8* p, u32 off) { return *reinterpret_cast<const be<u32>*>(p + off); }
void set32(u8* p, u32 off, u32 v) { *reinterpret_cast<be<u32>*>(p + off) = v; }
u16 h16(const u8* p, u32 off) { return *reinterpret_cast<const be<u16>*>(p + off); }
void set16(u8* p, u32 off, u16 v) { *reinterpret_cast<be<u16>*>(p + off) = v; }

// a channel of the object's animation player: its value is `value` (type 1), then a track at frame 0 of its clip
void c4_channel_bind(u8* ch, u32 value) {
    **reinterpret_cast<bep<be<u32>>*>(ch + 0x60) = value;
    **reinterpret_cast<bep<be<u32>>*>(ch + 0x64) = 1u;
    u8* data = anim_first_frame2(*reinterpret_cast<bep<u8>*>(ch + 0xc));
    vcall<void>(class3_channel_open_track(ch, data, 2), 3);
}
}  // namespace

// @gow2 0024f134 @gow2 0024f728  GOW1 c4_obj_init 0x15b5c4 (level_sets.cpp): a 0x80-byte script object from its 0x50-byte definition
// (c4_record2.cpp C4ObjDef2): the header, the script type's description copied to +0x30, the data (+0x44) at +0x54.
// When the definition names an animation (+4: a handle whose record's +8 is its definition) a player is made (+0x60):
// channels without a slot drive the object's +0x4c word, those with a slot n (+0x28) of kinds 3 / 4 / 5 (the
// animation's channel table) drive the data's n-th word. Then the type's first run (+0x34), else its run (+0x3c), is
// called once with the object current (g_007eec6c) and flag 0x8000 held, when there is one and the object is due
// (+0x4c) and flagged 0x10.
void c4_obj_init2(u8* o, const ObjDef* def) {
    auto* d = reinterpret_cast<const u8*>(def);
    set32(o, 0, (w32(d, 0) & 0x0fffffff) | 0x40000000);
    set16(o, 4, 0x20);
    set32(o, 0xc, 0);
    set32(o, 8, 0);
    set32(o, 0x10, 0xdeadbeef);
    set32(o, 0x18, 0);
    *reinterpret_cast<bep<const ObjDef>*>(o + 0x1c) = def;
    set32(o, 0x20, 0);
    set32(o, 0x24, 0);
    set16(o, 0x28, h16(d, 0x22));
    for (u32 off = 0; off < 0x1c; off += 4) set32(o, 0x30 + off, w32(d, 0x24 + off));
    set32(o, 0x50, 0);
    set16(o, 0x2a, 0);
    set32(o, 0x10, h16(d, 0x20));
    set16(o, 0x2c, h16(d, 0x42));
    set16(o, 0x2e, h16(d, 0x40));
    set32(o, 0x60, 0);
    for (u32 off = 0x64; off < 0x80; off += 4) set32(o, off, 0);
    if (w32(d, 0x44)) {
        set32(o, 0x58, w32(d, 0x48));
        set32(o, 0x5c, w32(d, 0x4c));
        set32(o, 0x54, w32(d, 0x44));
    } else {
        set32(o, 0x54, 0);
        set32(o, 0x58, 0);
        set32(o, 0x5c, 0);
    }
    set32(o, 0x4c, ((h16(o, 0x2c) ^ 4u) >> 2) & 1);
    if (const u32 handle = w32(d, 4)) {
        u8* anim_def = ptr<u8>(w32(ptr<u8>(w32(ptr<u8>(handle), 0)), 8));
        ObjClass* c = class_by_type(h16(anim_def, 2));
        auto* player = reinterpret_cast<u8*>(c->vt->create(c, reinterpret_cast<const ObjDef*>(anim_def)));
        set32(o, 0x60, addr_of(player));
        u32 index = 0;
        for (u32 link = w32(player, 0x20); link != addr_of(player) + 0x20; link = w32(ptr<u8>(link), 0), ++index) {
            u8* ch = link ? ptr<u8>(link - 4) : nullptr;
            const u32 slot = w32(ch, 0x28);
            if (slot == 0) {
                c4_channel_bind(ch, addr_of(o) + 0x4c);
                continue;
            }
            const u32 kind = h16(anim_def, 0x18 + (h16(anim_def, 0x12) + index * 2) * 4);
            if (kind != 3 && kind != 4 && kind != 5) continue;
            u8* data = ptr<u8>(w32(o, 0x54));
            c4_channel_bind(ch, addr_of(data) + w32(data, 4 + (slot - 1) * 4));
        }
    }
    u32 first = w32(o, 0x34);
    if (!first && !(w32(o, 0x4c) && (h16(o, 0x2c) & 0x10))) return;
    u8* top = reinterpret_cast<u8*>(class_by_type(1)) + 0xd8;
    set32(o, 0x18, w32(top, s32(reinterpret_cast<s8*>(top)[0x40]) * 4));
    g_007eec6c = addr_of(o);
    set16(o, 0x2c, u16(h16(o, 0x2c) | 0x8000));
    first = w32(o, 0x34);
    if (!first) first = w32(o, 0x3c);
    if (first) reinterpret_cast<void (*)(u8*)>(ptr<void>(first))(o);
    set16(o, 0x2c, u16(h16(o, 0x2c) & 0x7fff));
    g_007eec6c = 0;
    set32(o, 0x18, 0);
}

// @gow2 0025099c  GOW1 c4_obj_alloc 0x15c218: GOW2's objects are 0x80 bytes, and the pool ring is the outer world's
// (+0x1c0) when there is one, else the world's own (+0xbc)
ObjHdr* c4_obj_alloc2(ObjClass* c, const ObjDef* def) {
    auto* lvl = reinterpret_cast<C4Level2*>(c);
    mem::Pool* pool = lvl->pool.get();
    if (!pool) {
        ObjClass* wc = world_class();
        auto* w = ptr<u8>(wc->vt->slot_48(wc));
        const u32 outer = w32(w, 0x1c0);
        PoolRing* ring = outer ? world_pools2(ptr<u8>(outer), 4) : ptr<PoolRing>(w32(w, 0xbc));
        if (ring) pool = ring->next->pool.get();
        else pool = world_pool_create2(w, 4, 0x80, 0x20, 0x20, 8);
        lvl->pool = pool;
    }
    auto* o = static_cast<u8*>(mem::pool_alloc(pool));
    c4_obj_init2(o, def);
    return reinterpret_cast<ObjHdr*>(o);
}

namespace {
// sort key at object+0x10 (the definition's joint); a null link reads 0x10
u32 c4_ring_key2(ObjLink* link) {
    auto* p = link ? reinterpret_cast<u8*>(obj_from_active_link(link)) : nullptr;
    return u32(*reinterpret_cast<be<u32>*>(p + 0x10));
}
}  // namespace

// @gow2 0041b3f0  GOW1 c4_obj_activate 0x383bc8: sorted insert onto the current node's child ring (descending by
// +0x10). GOW2 has no limit on the active count and keeps the node stack's top in a byte.
bool c4_obj_activate2(ObjClass* c, ObjHdr* o) {
    auto* l = reinterpret_cast<C4Level2*>(c);
    if (!c->vt->can_activate(c, o)) return false;
    l->_70 = u32(l->_70) + 1;
    auto* node = static_cast<C4Node2*>(l->nodes[s32(node_top2(l))].get());
    auto* ring = node->children.get();
    auto* head = reinterpret_cast<ObjLink*>(ring);
    const u32 key = u32(o->guard);
    ObjLink* link = o ? obj_link(o) : nullptr;
    ObjLink* first = head->next.get();
    if (first != head && c4_ring_key2(first) > key) {
        ObjLink* last = head->prev.get();
        if (c4_ring_key2(last) > key) {
            ObjLink* old = head->prev.get();
            head->prev = link;
            link->next = head;
            link->prev = old;
            old->next = link;
        } else {
            ObjLink* p = static_cast<ObjLink*>(ring->node.get());
            while (p && c4_ring_key2(p) > key) p = p->next.get();
            while (p && c4_ring_key2(p) <= key) p = p->prev.get();
            ObjLink* nxt = p->next.get();
            link->prev = p;
            p->next = link;
            link->next = nxt;
            nxt->prev = link;
        }
    } else {
        ObjLink* old = head->next.get();
        head->next = link;
        link->prev = head;
        link->next = old;
        old->prev = link;
    }
    ring->node = link;
    o->state = u16(u16(o->state) | kObjStateActive);
    *reinterpret_cast<bep<void>*>(reinterpret_cast<u8*>(o) + 0x20) = l->nodes[s32(node_top2(l))].get();
    return true;
}

// @gow2 00250950  GOW1 c4_obj_can_activate 0x15c1cc: the script type's activate function (+0x38 of the object; GOW1's
// +0x34), when there is one, called with the object; always yes
bool c4_obj_can_activate2(ObjClass*, ObjHdr* o) {
    if (const u32 f = *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(o) + 0x38))
        reinterpret_cast<void (*)(ObjHdr*)>(ptr<void>(f))(o);
    return true;
}

// @gow2 00252194  GOW1 instance_node_push 0x15d57c: the instance becomes the top of its level's node stack (GOW2's
// top is a byte)
void instance_node_push2(ObjClass* instances, ObjHdr* in) {
    auto* lvl = static_cast<NodeLevel*>(instances->vt->slot_50(instances, in));
    const s8 top = s8(node_top2(lvl) + 1);
    node_top2(lvl) = top;
    lvl->nodes[top] = in;
}
// @gow2 00252204  GOW1 instance_node_pop 0x15d5e8 (a byte top)
void instance_node_pop2(ObjClass* instances, ObjHdr* in) {
    auto* lvl = static_cast<NodeLevel*>(instances->vt->slot_50(instances, in));
    node_top2(lvl) = s8(node_top2(lvl) - 1);
}

// @gow2 00250648  GOW1 c4_update_all 0x15ca28: the objects in tree order (depth first from the root node's children,
// a 16-frame stack of {ring head, position} with a byte index); each not paused and due (+0x4c) runs once its
// delay (+0x2a) is over: its run (+0x3c) with it current (g_007eec6c), its instance on top of the instance's node
// stack while it runs when that stack's ring (+0xb4) is not empty. GOW2 has no script branch, and its object
// layout differs from GOW1's (run +0x3c, due +0x4c).
void c4_update_all2(ObjClass* c) {
    struct Frame {
        C4NodeRing2* head;
        C4NodeRing2* pos;
    };
    Frame stack[16];
    s8 top = -1;
    const u32 skip_children = 0;   // (a local the PS3 code clears and never sets)
    C4NodeRing2* root = static_cast<C4Node2*>(reinterpret_cast<NodeLevel*>(c)->root.get())->children.get();
    if (root && root->next.get() != root) {
        top = 0;
        stack[0] = {root, root->next.get()};
    }
    while (top >= 0) {
        C4NodeRing2* pos = stack[top].pos;
        u8* o = pos ? reinterpret_cast<u8*>(pos) - 8 : nullptr;
        auto* kids = ptr<C4NodeRing2>(w32(o, 0x24));
        if (!skip_children && kids && kids->next.get() != kids) {
            ++top;
            stack[top] = {kids, kids->next.get()};
        } else {
            stack[top].pos = stack[top].pos->next.get();
            while (stack[top].pos == stack[top].head) {
                if (--top < 0) break;
                stack[top].pos = stack[top].pos->next.get();
            }
        }
        auto* h = reinterpret_cast<ObjHdr*>(o);
        const u16 st = h->state;
        if (st & kObjStatePaused) continue;
        if (st & (kObjStateKill | kObjStateDestroy)) {
            c->vt->deactivate(c, h);
            continue;
        }
        const s16 d = s16(h16(o, 0x2a));
        if (d != 0) {
            if (d > 0) set16(o, 0x2a, u16(d - 1));
            continue;
        }
        if (!w32(o, 0x4c)) continue;
        g_007eec6c = addr_of(o);
        bool pushed = false;
        if (const u32 in = w32(o, 0x18)) {
            const u32 ring = w32(ptr<u8>(in), 0xb4);
            if (ring && w32(ptr<u8>(ring), 0) != ring) {
                pushed = true;
                instance_node_push2(engine::obj_class_by_index(1), ptr<ObjHdr>(in));
            }
        }
        if (const u32 run = w32(o, 0x3c)) reinterpret_cast<void (*)(u8*)>(ptr<void>(run))(o);
        if (const u16 reset = h16(o, 0x28)) set16(o, 0x2a, reset);
        if (pushed) instance_node_pop2(engine::obj_class_by_index(1), ptr<ObjHdr>(w32(o, 0x18)));
        g_007eec6c = 0;
    }
}

// @gow2 00251878  GOW1 c4_obj_can_deactivate 0x15c88c (slot 0x60): an object being destroyed first takes its
// children (+0x24) down with it (those whose class's current bank still has a level at their slot: marked active |
// destroy and deactivated); its +0x60 object (GOW1 +0x5c) is marked (active, plus destroy when this one is
// destroyed); then its +0x44 callback (GOW1 +0x38)
bool c4_obj_can_deactivate2(ObjClass* c, ObjHdr* o) {
    u8* raw = reinterpret_cast<u8*>(o);
    if ((u16(o->state) & kObjStateDestroy) && w32(raw, 0x24)) {
        auto* head = ptr<ObjLink>(u32(w32(raw, 0x24)));
        ObjLink* l = head->next.get();
        while (l != head) {
            ObjHdr* k = l ? obj_from_active_link(l) : nullptr;
            l = l->next.get();
            const u8* set = reinterpret_cast<const u8*>(obj_class_by_index(u16(*reinterpret_cast<be<u16>*>(
                reinterpret_cast<u8*>(k) + 2))));
            const u32 bank = *reinterpret_cast<const be<u32>*>(set + 0x44);
            const u32 slots = *ptr<be<u32>>(u32(*reinterpret_cast<const be<u32>*>(set + 0x24)) + bank * 0xc);
            if (u32(*ptr<be<u32>>(slots + u32(u16(k->slot)) * 4)) == 0) continue;
            k->state = u16(u16(k->state) | 3);
            c->vt->deactivate(c, k);
        }
    }
    if (const u32 other = w32(raw, 0x60)) {
        auto* oh = ptr<ObjHdr>(other);
        oh->state = u16(u16(oh->state) | ((u16(o->state) & kObjStateDestroy) ? 3 : 1));
    }
    if (const u32 f = w32(raw, 0x44)) reinterpret_cast<void (*)(ObjHdr*)>(ptr<void>(f))(o);
    return true;
}

// @gow2 0041ba58  GOW1 c4_obj_deactivate 0x383a08: (when it may) taken off its node's child ring (the ring's cursor
// moved off it first: to the next one, or back when it was the last), the active count lowered, active and kill
// cleared, and destroyed when it was to be
bool c4_obj_deactivate2(ObjClass* c, ObjHdr* o) {
    if (!c->vt->can_deactivate(c, o)) return false;
    auto* l = reinterpret_cast<C4Level2*>(c);
    auto* node = reinterpret_cast<bep<C4Node2>*>(reinterpret_cast<u8*>(o) + 0x20);
    C4NodeRing2* ring = node->get()->children.get();
    ObjLink* link = obj_link(o);
    if (static_cast<ObjLink*>(ring->node.get()) == link) {
        ObjLink* nxt = link->next.get();
        ring->node = reinterpret_cast<ObjLink*>(ring) == nxt ? link->prev.get() : nxt;
    }
    ObjLink* prev = link->prev.get();
    ObjLink* next = link->next.get();
    prev->next = next;
    link->next = nullptr;
    next->prev = prev;
    link->prev = nullptr;
    *node = nullptr;
    l->_70 = u32(l->_70) - 1;
    const u16 st = o->state;
    o->state = u16(st & 0xfffa);
    if (st & kObjStateDestroy) c->vt->destroy(c, o);
    return true;
}

// @gow2 0024f030 @gow2 0024ef2c  (GOW1 c4_obj_destruct 0x15aeb8 with GOW2's 0x80-byte object) a class 4 object taken down: its
// release (+0x48) run as the current one (g_007eec6c), its +0x60 object destroyed by its class, +0x64..+0x7f cleared,
// its child ring (+0x24) freed, and it detached
void c4_obj_destruct2(ObjHdr* o) {
    u8* b = reinterpret_cast<u8*>(o);
    auto w = [b](u32 off) -> be<u32>& { return *reinterpret_cast<be<u32>*>(b + off); };
    if (const u32 rel = w(0x48)) {
        g_007eec6c = addr_of(o);
        reinterpret_cast<void (*)(ObjHdr*)>(ptr<void>(rel))(o);
    }
    if (const u32 other = w(0x60)) {
        auto* h = ptr<ObjHdr>(other);
        ObjClass* oc = obj_class_by_index(u16(*reinterpret_cast<be<u16>*>(ptr<u8>(other) + 2)));
        oc->vt->destroy(oc, h);
    }
    for (u32 off = 0x64; off < 0x80; off += 4) w(off) = 0u;
    if (const u32 ch = w(0x24)) mem::free_checked(ptr<void>(ch));
    obj_detach(reinterpret_cast<Obj*>(o));
}

// @gow2 00250384  GOW1 c4_obj_free 0x15bdcc: slot 0x54: taken down and given back to its level's pool
void c4_obj_free2(ObjClass* c, ObjHdr* o) {
    c4_obj_destruct2(o);
    mem::pool_free(reinterpret_cast<C4Level2*>(c)->pool.get(), o);
}

// @gow2 0041af3c  GOW1 c4_obj_destroy 0x3831d4: freed when the class allows it
void c4_obj_destroy2(ObjClass* c, ObjHdr* o) {
    if (c->vt->can_free(c)) c->vt->free(c, o);
}

// GOW2 0x5157e8 (GOW1 g_c4_obj_vt 0x4d4ab8)
const ObjClassVt g_c4_obj_vt2 = {
    node_level_dtor, node_level_destroy_self, c4_level_register2, c4_update_all2, c4_obj_shutdown, obj_class_create, c4_obj_activate2,
    obj_class_update, c4_obj_deactivate2, c4_obj_destroy2, reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(c4_level_record_load2), obj_class_slot_2c, c4_obj_pause_all2, c4_obj_resume_all2,
    c4_level_root_def2, obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44, obj_class_slot_48, c4_obj_alloc2,
    reinterpret_cast<void* (*)(ObjClass*, ObjHdr*)>(obj_class_slot_50),   // 0x41b33c: "return 0"
    c4_obj_free2, pooled_construct, obj_class_can_free, c4_obj_can_deactivate2, c4_obj_can_activate2, obj_class_find_existing,
};

// @gow2 0041b750  class 4's levels' slot 0x4c (GOW1 c4_level_alloc 0x383734, node_level_init inlined)
ObjHdr* c4_level_alloc2(ObjClass*, const ObjDef* def) {
    auto* l = static_cast<C4Level2*>(mem::alloc(sizeof(C4Level2)));
    auto* d = reinterpret_cast<const be<u32>*>(def);
    l->hdr.id = (u32(def->id) & 0x0fffffff) | 0x40000000;
    l->hdr.state = kObjStateNew;
    l->hdr.next = nullptr;
    l->hdr.prev = nullptr;
    l->hdr.guard = 0xdeadbeef;
    l->max_active = u32(d[3]);
    l->_1c = u32(d[2]);
    l->_20 = -1;
    node_top2(l) = -1;
    l->root = nullptr;
    l->_70 = 0;
    l->hdr.guard = u32(d[4]);
    auto* head = reinterpret_cast<LevelLinkRing*>(&l->ring_next);
    l->ring_prev = head;
    l->ring_next = head;
    const u32 h = u32(l->hdr.id) | 0x80000000u;
    l->hdr.id = (h & 0xf000ffff) | (u32(*reinterpret_cast<const be<u16>*>(reinterpret_cast<const u8*>(def) + 2)) << 16);
    l->hdr.slot = 0xffff;
    l->_74 = 1;
    l->_78 = 0;
    l->vt = &g_c4_obj_vt2;
    l->pool = nullptr;
    return &l->hdr;
}

namespace {
// the class-4 tree walked pre-order (a 16-frame stack, a byte index), each node's handler at `off` called
// (c4_level_enter2 and c4_level_leave2 are this walk, each with its own offset)
void c4_level_walk2(NodeLevel* l, u32 off) {
    auto* root = static_cast<C4Node2*>(l->root.get());
    C4NodeRing2* ring = root->children.get();
    if (!ring || ring->next.get() == ring) return;
    struct Frame {
        C4NodeRing2* head;
        C4NodeRing2* cursor;
    };
    Frame stack[16];
    s32 top = 0;
    stack[0] = {ring, ring->next.get()};
    while (top >= 0) {
        ObjHdr* o = stack[top].cursor ? obj_from_active_link(reinterpret_cast<ObjLink*>(stack[top].cursor)) : nullptr;
        if (const u32 p = *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(o) + off))
            reinterpret_cast<void (*)(ObjHdr*)>(uintptr_t(p))(o);   // (a PS3 function descriptor: here the function)
        C4NodeRing2* kids = *reinterpret_cast<bep<C4NodeRing2>*>(reinterpret_cast<u8*>(o) + 0x24);
        if (kids && kids->next.get() != kids) {
            ++top;
            stack[top] = {kids, kids->next.get()};
            continue;
        }
        stack[top].cursor = stack[top].cursor->next.get();
        while (stack[top].cursor == stack[top].head) {
            if (--top < 0) return;
            stack[top].cursor = stack[top].cursor->next.get();
        }
    }
}
}  // namespace

// @gow2 00251db4  GOW1 c4_level_enter 0x15c360: the class-4 tree walked pre-order, each node's enter handler called
// (GOW2 +0x38, GOW1 +0x34)
void c4_level_enter2(NodeLevel* l) { c4_level_walk2(l, 0x38); }

// @gow2 00251a14  GOW1 c4_level_leave 0x15cd38: the same walk calling each node's leave handler (GOW2 +0x44, GOW1 +0x38)
void c4_level_leave2(NodeLevel* l) { c4_level_walk2(l, 0x44); }

// @gow2 00251c08  slot 0x60 (GOW1 c4_level_can_deactivate 0x15cf10): let go only by its last user (_78): its active
// objects deactivated and the tree's leave handlers run; while others use it: false (a level marked for
// destruction: _74 one less)
bool c4_level_can_deactivate2(ObjClass*, ObjHdr* o) {
    auto* l = o ? reinterpret_cast<NodeLevel*>(sub_of_hdr(o)) : nullptr;
    l->_78 = u32(l->_78) - 1;
    if (u32(l->_78) != 0) {
        if (u16(o->state) & kObjStateDestroy) l->_74 = u32(l->_74) - 1;
        return false;
    }
    auto* head = reinterpret_cast<LevelLinkRing*>(&l->ring_next);
    for (LevelLinkRing* n = head->next; n != head;) {
        LevelLinkRing* next = n->next;
        ObjClass* child = n->object.get();
        ObjHdr* h = child ? &child->hdr : nullptr;
        if (h && (u16(h->state) & kObjStateActive)) {   // (the PS3 reads a null one at 4)
            ObjClass* m = obj_class_of(h);
            m->vt->deactivate(m, h);
        }
        n = next;
    }
    c4_level_leave2(l);
    return true;
}

// @gow2 00251fa8  slot 0x64 (GOW1 c4_level_can_activate 0x15c760): one more user (_78); the first activates its
// ring's objects and runs the tree's enter handlers
bool c4_level_can_activate2(ObjClass*, ObjHdr* o) {
    auto* l = o ? reinterpret_cast<NodeLevel*>(sub_of_hdr(o)) : nullptr;
    l->_78 = u32(l->_78) + 1;
    if (u16(o->state) & kObjStateActive) return false;
    auto* head = reinterpret_cast<LevelLinkRing*>(&l->ring_next);
    for (LevelLinkRing* n = head->next; n != head;) {
        ObjClass* child = n->object.get();
        n = n->next;
        ObjHdr* h = child ? &child->hdr : nullptr;   // (the PS3 uses a null one at 4)
        ObjClass* m = obj_class_of(h);
        m->vt->activate(m, h);
    }
    c4_level_enter2(l);
    return true;
}

}  // namespace gowc::engine

namespace gowc::engine {

void level_construct_obj2(ObjClass* c, ObjHdr* o, const ObjDef* def, u32 ring_off, u32 def_off, u32 parent_off);

// @gow2 0041c45c @gow2 0041f744  class 4's levels' slot 0x58 (GOW1 node_level_construct_obj 0x383e30): level_construct_obj2 over
// a node level (ring +0x80, definition +0x7c, parent +0x88). 0x41f744 is an identical copy in another unit (own
// TOC slots, same contents; tools/gow2_dups.py --toc)
bool node_level_construct_obj2(ObjClass* c, ObjHdr* o, const ObjDef* def) {
    level_construct_obj2(c, o, def, 0x80, 0x7c, 0x88);
    return true;
}

}  // namespace gowc::engine
