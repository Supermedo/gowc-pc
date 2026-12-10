// SuperMedo God of War Collection PC - decompiled GOW1: the level-set managers built on the 0x4d17c8
// template (level_set.h), one section per class, and their default levels.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>

#include "gow1/engine/camera.h"
#include "gow1/engine/collision.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/model.h"
#include "gow1/render/view.h"
#include "gow1/render/material.h"
#include "gow1/render/gs_texture.h"
#include "gow1/libm/libm.h"
#include "gow1/core/trig.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/light.h"
#include "gow1/engine/c4_object.h"
#include "gow1/engine/script_vm.h"
#include "gow1/engine/material_pages.h"
#include "gow1/engine/pooled_server.h"
#include "gow1/engine/sphere_table.h"
#include "gow1/engine/sound_voice.h"
#include "engine/engine/sound_ref.h"
#include "gow1/engine/script_registry.h"
#include "gow1/mem/heap.h"
#include "gow1/engine/world_level.h"
#include "gow1/render/video.h"
#include "gow1/render/vif_packet.h"
#include "gow1/render/gs_layout.h"
#include "gow1/scream/voice.h"
#include "gow1/scream/system.h"
#include "gow1/engine/level_file.h"
#include "gow1/sound/sound_init.h"
#include "gow1/scream/plugin.h"
#include "gow1/scream/volume.h"

namespace gowc::render {
engine::ObjHdr* texture_server_make(engine::ObjClass*, const engine::ObjDef* def);   // texture_server.cpp
}
namespace gowc::engine {
ObjHdr* collision_record_load(ObjClass*, void* rec, void* payload);   // 0x140624 coll_record.cpp
ObjHdr* c4_server_make(ObjClass*, const ObjDef* def);   // pooled_server.cpp
ObjHdr* c8_server_make(ObjClass*, const ObjDef* def);
ObjHdr* line_server_make(ObjClass*, const ObjDef*); ObjHdr* c21_server_make(ObjClass*, const ObjDef*); ObjHdr* c0f_server_make(ObjClass*, const ObjDef*); ObjHdr* c1c_server_make(ObjClass*, const ObjDef*); ObjHdr* c27_server_make(ObjClass*, const ObjDef*); ObjHdr* c13_server_make(ObjClass*, const ObjDef*); ObjHdr* lights_server_make(ObjClass*, const ObjDef*); ObjHdr* sound_server_make(ObjClass*, const ObjDef* def);
}
namespace gowc::engine {

// a definition built on the stack for a default level: the set's own limits
struct LevelDef {
    be<u32> id, _04, _08, max_active, _10, _14, _18;
};
LevelDef default_level_def(ObjClass* c) {
    LevelSet* w = lset(c);
    const u32 type = obj_type(c->hdr.id);
    LevelDef d{};
    d.id = (type << 16) | type;
    d._04 = 0;
    d._08 = u32(c->_1c);
    d.max_active = u32(c->max_active);
    d._10 = 0;
    d._14 = u32(w->_cc);
    d._18 = u32(w->_d0);
    return d;
}

}  // namespace gowc::engine

// ==== class 17, the levels (0x4d46a8 over 0x4d17c8); the default level is a Level (0x4d4710)
extern "C" {
extern gowc::bep<gowc::engine::ObjClass> g_00563984;   // the default level
extern gowc::be<gowc::u32> g_00563a00;                  // the same value as Level+0x1064
extern const gowc::be<gowc::u16> g_0052b210[];          // the default level's table sizes (from [1])
}
namespace {
// the default level's sphere table names ([0] "None", then the four tables). The PS3 table holds string
// addresses (0x483168..); here host pointers.
// @gow1 0052d038
const char* const k_level_table_names[5] = {"None", "Collision", "Camera", "Entity", "Sound"};
// a class slot that makes nothing (the PS3 shares one "return 0" body)
void* obj_class_alloc_none(gowc::engine::ObjClass*, gowc::engine::ObjHdr*) { return nullptr; }
}


namespace gowc::engine {

struct Level : LevelClass {
    // LevelClass::_3c and this array are one array: bep<CollisionObj>[0x400] at 0x3c (coll_objs())
    u8 _40[0x103c - 0x40];
    bep<SphereTable> tables[4];   // 0x103c the collision objects' spheres, one table per shape type
    be<s32> coll_count;     // 0x104c entries of coll_objs
    be<u32> _1050;          // 0x1050
    bep<SphereTable> table; // 0x1054 the first (the one searched for pairs)
    be<u32> pairs_dirty;    // 0x1058 the tables are rebuilt before the next pair search
    be<u32> _105c;          // 0x105c
    be<s32> _1060;          // 0x1060
    be<u32> _1064;          // 0x1064
    be<u32> _1068;          // 0x1068
    be<u32> _106c;          // 0x106c
    be<u32> _1070;          // 0x1070
};
GOWC_SIZE(Level, 0x1074);
inline bep<CollisionObj>* coll_objs(Level* l) { return reinterpret_cast<bep<CollisionObj>*>(reinterpret_cast<u8*>(l) + 0x3c); }

// @gow1 001402a4 @gow1 0013f560  @gow1 00140204 (with the free)
void level_dtor(ObjClass* c) { level_base_dtor(c); }

// ---- a Level's objects (vtable 0x4d4788, over the pooled manager 0x4d4380): its collision objects

namespace {
// level_server_dtor (0x381004) moved to src/engine/engine/level_slots.cpp (GOW2 shares it)
}  // namespace
void level_server_dtor(ObjClass* c);
namespace {

// level_server_destroy (0x381128) moved to src/engine/engine/level_slots.cpp (GOW2 shares it)
}  // namespace
void level_server_destroy(ObjClass* c);
namespace {

// level_server_slot_1c (0x380f88) moved to src/engine/engine/level_slots.cpp (GOW2 shares it)
}  // namespace
void level_server_slot_1c(ObjClass*, ObjHdr*);
namespace {

// @gow1 0013e190 @gow2-open 002301f0  slot 0x54: a collision object, only for a definition without a parent joint/sub word
ObjHdr* level_coll_alloc(ObjClass*, const ObjDef* def) {
    // (the PS3 reads joint and sub as one word)
    if (s16(def->joint) != 0 || s16(def->sub) != 0) return nullptr;
    return collision_obj_create(def);
}

// @gow1 0013e11c  slot 0x5c: the shape, then the object
void level_coll_free(ObjClass*, ObjHdr* o) {
    auto* co = static_cast<CollisionObj*>(o);
    if (CollShape* sh = co->shape.get()) sh->vt->destroy(sh);
    obj_detach(co);
    mem::free(co);
}

// @gow1 0013e918  @gow1 0013e930  slots 0x6c / 0x68: the default level must re-sort (pairs_dirty)
bool level_server_mark_dirty(ObjClass*, ObjHdr*);
}  // namespace

const ObjClassVt g_level_server_vt = {   // @gow1 004d4788 @gow2-twin 00515490
    level_server_dtor, level_server_destroy, pooled_register, obj_class_update_all, obj_class_shutdown, obj_class_create,
    obj_class_activate, level_server_slot_1c, obj_class_deactivate, obj_class_destroy,
    reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(collision_record_load), obj_class_slot_2c,
    obj_class_pause_all, obj_class_resume_all, obj_class_slot_38, obj_class_slot_3c, obj_class_slot_40,
    obj_class_slot_44, obj_class_slot_48, level_coll_alloc, obj_class_slot_50, level_coll_free, pooled_construct,
    obj_class_can_free, level_server_mark_dirty, level_server_mark_dirty, obj_class_find_existing,
};

// @gow1 0013eca0 @gow2-open 002312a4  slot 0x4c: a Level's object, a pooled manager without a pool (0x48 bytes)
// (@gow1 0013eba0 @gow1 0013f1c8 the constructor)
ObjHdr* level_server_make(ObjClass*, const ObjDef* def) {
    auto* s = static_cast<PooledServer*>(mem::alloc(0x48));   // (PooledServer::pool is not there)
    pooled_server_init(s, def, &g_level_server_vt, 0);
    return &s->hdr;
}

namespace {
bool level_server_mark_dirty(ObjClass*, ObjHdr*) {
    static_cast<Level*>(g_00563984.get())->pairs_dirty = 1;
    return true;
}
}  // namespace

// @gow1 0013f3d8  the base's deactivate (inlined), then Level+0x1058
bool level_can_deactivate(ObjClass* c, ObjHdr* o) {
    if (!level_base_can_deactivate(c, o)) return false;
    static_cast<Level*>(c)->pairs_dirty = 1;
    return true;
}

// @gow1 0013f2c8  the base's activate, then Level+0x1058
bool level_can_activate(ObjClass* c, ObjHdr* o) {
    if (!level_base_can_activate(c, o)) return false;
    static_cast<Level*>(c)->pairs_dirty = 1;
    return true;
}

void levels_update_all(ObjClass* c, u32 has_off, u32 parent_off);   // world_class.cpp

// @gow1 00140338  the default level's update_all: each sub-level's objects (inside its parent), then the
// re-sort flag (pairs_dirty) is set
void default_level_update_all(ObjClass* c) {
    levels_update_all(c, 0x2c, 0x44);
    static_cast<Level*>(c)->pairs_dirty = 1;
}

const ObjClassVt g_level_vt = {   // @gow1 004d4710
    level_dtor, level_base_destroy_self, level_base_register, default_level_update_all, obj_class_shutdown,
    obj_class_create, obj_class_activate, obj_class_update, obj_class_deactivate, obj_class_destroy,
    reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(level_base_make_def), obj_class_slot_2c, obj_class_pause_all, obj_class_resume_all, level_base_slot_38,
    obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44, obj_class_slot_48, level_server_make,
    obj_class_slot_50, level_server_free, level_base_construct_obj, reinterpret_cast<bool (*)(ObjClass*)>(level_base_can_free), level_can_deactivate, level_can_activate,
    level_base_find_existing,
};

// @gow1 0013d98c  takes the lowest free id of the level's mask (0 when none is left)
u32 level_take_id(void* level) {
    auto* l = static_cast<Level*>(level);
    const u32 m = u32(l->_1060);
    const u32 low = m & (0u - m);
    l->_1060 = s32(m ^ low);
    if (low == 0) return 0;
    u32 i = 0;
    while (!(low >> i & 1)) ++i;
    return i;
}

// the level base's constructor (0x4d16f8, then 0x4d1680; inlined in each level's)
void level_base_construct(LevelClass* l, const LevelDef* d) {
    l->hdr.state = kObjStateNew;
    l->hdr.id = (u32(d->id) & 0x0fffffff) | 0x40000000;
    l->hdr.prev = nullptr;
    l->hdr.next = nullptr;
    l->hdr.guard = 0xdeadbeef;
    l->max_active = u32(d->max_active);
    l->_1c = u32(d->_08);
    l->_20 = -1;
    l->active_tail = nullptr;
    l->active = nullptr;
    l->active_count = 0;
    l->hdr.guard = u32(d->_10);
    l->_34 = u32(d->_18);
    l->_38 = u32(d->_14);
    l->hdr.state = u16(l->hdr.state) & ~kObjStateNew;
}

// @gow1 0013ed00 @gow1 0013e9e8
void level_construct(Level* l, const LevelDef* d) {
    level_base_construct(l, d);
    l->vt = &g_level_vt;
    l->_1060 = -1;
    const u32 v = level_take_id(l);
    l->_1064 = v;
    g_00563a00 = v;
    for (int i = 0; i < 4; ++i) {
        auto* t = static_cast<SphereTable*>(mem::alloc(sizeof(SphereTable)));
        sphere_table_init(t, k_level_table_names[i + 1], g_0052b210[i + 1]);
        l->tables[i] = t;
    }
    l->_106c = 0;
    l->pairs_dirty = 1;
    l->table = l->tables[0].get();
    l->coll_count = 0;
    l->_1050 = 0;
    l->_105c = 0;
    l->_1068 = 0;
    l->_1070 = 0;
}

// @gow1 0013eeb8 @gow2-open 00230c60  slot 0x58: the default level, a Level kept in 0x563984
ObjClass* levels_make_default(ObjClass* c) {
    const LevelDef d = default_level_def(c);
    auto* l = static_cast<Level*>(mem::alloc(sizeof(Level)));
    level_construct(l, &d);
    g_00563984 = l;
    return l;
}
// @gow1 00380f8c @gow2-twin 0041272c  @gow1 003810a4 @gow2-twin 00412608 (the class set's)
void levels_set_destroy_self(ObjClass* c) {
    set_dtor(c);
    mem::free_checked(c);
}
const ObjClassVt g_levels_set_vt = GOWC_LEVEL_SET_VT(set_dtor, levels_set_destroy_self, world_update_all,
                                                     levels_make_default);   // @gow1 004d46a8 @gow2-twin 005153b0

// @gow1 0013ef58 @gow1 0013daa4  (class 17 in 0x1bbf84; two identical C1/C2 copies)
void levels_set_construct(void* obj, const ObjDef* def) {
    auto* w = static_cast<LevelSet*>(obj);
    level_set_construct(w, def, &g_levels_set_vt);
    child_slot_assign(0x11);
    g_00563984 = nullptr;
}

// ---- the default level's collision pairs: every frame the time-scale hook (game_start.cpp) asks for the
// pairs of collision objects whose bounding spheres touch and lets the shapes collide

// @gow1 0013dd14  a level server's collision objects with a bounding sphere: into coll_objs and into the
// table of their shape's type (their owner's +0xec mask, 0x80000000 when it is 0, is what they look for)
void level_server_gather(ObjClass* server, bep<SphereTable>* tables, bep<CollisionObj>* objs, be<s32>* count) {
    for (ObjLink* l = server->active.get(); l; l = l->next.get()) {
        auto* o = static_cast<CollisionObj*>(obj_from_active_link(l));
        Vec4 sphere;
        if (!o->shape->vt->bounds(o->shape.get(), &sphere)) continue;
        const u32 type = o->shape->vt->type(o->shape.get());
        objs[s32(*count)] = o;
        *count = s32(*count) + 1;
        // (Instance+0xec, the word after the child lists)
        u32 wants = *reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(o->owner.get()) + 0xec);
        if (wants == 0) wants = 0x80000000u;
        sphere_table_add(tables[type].get(), sphere, addr_of(o), wants);
    }
}

// @gow1 0013de94  the tables are filled again from every server of the level
void level_rebuild_pairs(Level* l) {
    l->_105c = 0;
    l->pairs_dirty = 0;
    for (auto& t : l->tables) sphere_table_clear(t.get());
    l->coll_count = 0;
    for (ObjLink* n = l->active.get(); n; n = n->next.get()) {
        ObjClass* server = addr_of(n) == 8 ? nullptr : reinterpret_cast<ObjClass*>(reinterpret_cast<u8*>(n) - 0xc);
        level_server_gather(server, l->tables, coll_objs(l), &l->coll_count);
    }
}

// @gow1 0013e4e8  (from the second frame on) the touching pairs of the first table collide (shape slot 0x24,
// with both objects' queries)
void level_collide_pairs(ObjClass* level) {
    if (u32(render::g_video.frame) <= 1) return;
    auto* l = static_cast<Level*>(level);
    if (u32(l->pairs_dirty) != 0) level_rebuild_pairs(l);
    be<u32> pairs[0x400];
    const s32 n = sphere_table_find_pairs(l->table.get(), pairs, 0x400);
    for (s32 i = 0; i < n; i += 2) {
        auto* a = ptr<CollisionObj>(u32(pairs[i]));
        auto* b = ptr<CollisionObj>(u32(pairs[i + 1]));
        CollShape* sa = a->shape.get();
        sa->vt->collide(sa, b->shape.get(), a->query(), b->query());
    }
}

// @gow1 0013df5c  the collision objects whose spheres touch `sphere` (a null-terminated list after the
// level's first _1050 query slots). The table in use is searched; when it is the first one, only for the
// entries that look for *mask (and with no mask the query's result is written but counts as none).
bep<CollisionObj>* level_candidates(Level* l, Vec4 sphere, const be<u32>* mask) {
    if (u32(l->pairs_dirty) != 0) level_rebuild_pairs(l);
    bep<CollisionObj>* list = coll_objs(l) + 0x200;
    const u32 cached = l->_105c;
    if (cached != 0) return list;
    const u32 pre = l->_1050;
    auto* out = reinterpret_cast<be<u32>*>(list + pre);
    SphereTable* t = l->table.get();
    if (l->tables[0].get() != t) {
        const s32 n = sphere_table_query(t, sphere, out, s32(0x200 - pre));
        list[pre + n] = ptr<CollisionObj>(cached);
        return list + pre;
    }
    const s32 n = sphere_table_query_masked(t, sphere, out, s32(0x200 - pre), mask);
    list[pre + n] = ptr<CollisionObj>(cached);
    return s32(u32(*mask)) > 0 ? list + pre : list;
}

// The render frame tells the shapes the level always lists (the first _1050 candidate slots) about the
// frame and each view (the sheet shapes do their visibility there).
namespace {
template <class F> void each_listed_shape(Level* l, F f) {
    bep<CollisionObj>* list = coll_objs(l) + 0x200;
    for (s32 i = 0; i < s32(u32(l->_1050)); ++i) {
        CollShape* sh = list[i]->shape.get();
        f(sh);
    }
}
}  // namespace

// @gow1 0013d6dc
void level_view_begin(ObjClass* level) {
    each_listed_shape(static_cast<Level*>(level), [](CollShape* sh) { sh->vt->view_begin(sh); });
}
// @gow1 0013d768
void level_view_pass(ObjClass* level, u32 view_bits) {
    each_listed_shape(static_cast<Level*>(level), [&](CollShape* sh) { sh->vt->view_pass(sh, view_bits); });
}
// @gow1 0013d804
void level_view_no_camera(ObjClass* level, u32 view_bits) {
    each_listed_shape(static_cast<Level*>(level), [&](CollShape* sh) { sh->vt->view_no_camera(sh, view_bits); });
}
// @gow1 0013d8a0
void level_view_at(ObjClass* level, Vec4 eye, u32 view_bits) {
    each_listed_shape(static_cast<Level*>(level), [&](CollShape* sh) { sh->vt->view_at(sh, eye, view_bits); });
}

// @gow1 0013f940  the level's collision objects at a point (radius 0.5 for the candidates): each one's
// shape hit_point, skipping g_coll_query._10[1]'s instance. With query flag 2 the nearest contact (by
// CollHit::t) is left in g_coll_hit. Returns the or of the shapes' results (12 when one stopped).
s32 level_hit_point(ObjClass* level, Vec4 p) {
    CollHit& h = g_coll_hit;
    CollQuery& q = g_coll_query;
    f32 best = 3.40282347e38f;   // (the float at 0x52bbe8)
    h.group = 0;
    h.t = best;
    const bool nearest = (u32(q.flags) & 2) != 0;
    h.instance = nullptr;
    h.material = 0;
    h.joint = 0;
    h._30 = 0;
    h.joint2 = 0;
    Vec4 sphere;
    sphere.x = p.x;
    sphere.y = p.y;
    sphere.z = p.z;
    sphere.w = 0.5f;
    bep<CollisionObj>* list = level_candidates(static_cast<Level*>(level), sphere, &q._00);
    const u32 skip = q._10[1];
    s32 r = 0;
    CollHit kept = h;   // (PS3: registers, unset until the first nearer contact)
    for (; CollisionObj* o = list->get(); ++list) {
        const u32 inst = addr_of(o->owner.get());
        if (skip != 0 && skip == inst) continue;
        h.instance = o->owner.get();
        h.group = u32(o->group);
        CollShape* sh = o->shape.get();
        Vec4 pt;
        pt.x = p.x;
        pt.y = p.y;
        pt.z = p.z;
        pt.w = 1.0f;
        const s32 hit = sh->vt->hit_point(sh, pt);
        r |= hit;
        if (hit == 0) continue;
        if (nearest && !(f32(h.t) >= best)) {
            best = h.t;
            kept = h;
        }
        if (hit == kCollStop) {
            r = kCollStop;
            break;
        }
    }
    if (nearest && r != 0) {
        h = kept;
        h.t = best;
    }
    return r;
}

}  // namespace gowc::engine

// ==== class 4, c4 (0x4d63d8 over 0x4d17c8)
namespace gowc::engine { void c4_obj_pause_all(ObjClass* c); }   // level_sets_b.cpp
namespace gowc::engine { void c4_obj_resume_all(ObjClass* c); }   // level_sets_b.cpp
extern "C" {
// class 4's levels (vtable 0x4d4ab8, over 0x4d4b30)
extern gowc::u8 g_00698640[];   // the class-4 object being run (just after the script type registry 0x69843c)
}
namespace gowc::engine {
// a class 4 level (0x90 bytes)
struct C4Level : NodeLevel {
    bep<mem::Pool> pool;   // 0x8c class-4 objects (0x70)
};
GOWC_SIZE(C4Level, 0x90);

// a class 4 level's root node definition (0x30 bytes): class 4, the rest zero
struct C4RootDef {
    be<u32> id;            // 0x00 4
    be<u32> _04;           // 0x04
    be<u16> _08, _0a;      // 0x08
    be<u32> _0c[5];        // 0x0c
    be<u16> _20, _22;      // 0x20
    be<u32> _24, _28, _2c; // 0x24
};
GOWC_SIZE(C4RootDef, 0x30);

// @gow1 0015bc34 @gow1 0015bbf0
void c4_root_def_init(C4RootDef* d) {
    d->_04 = 0;
    d->id = 4;
    d->_2c = 0;
    d->_08 = 0;
    d->_0a = 0;
    for (auto& w : d->_0c) w = 0;
    d->_20 = 0;
    d->_22 = 0;
    d->_24 = 0;
    d->_28 = 0;
}

// @gow1 00383860  slot 0x38: a definition for its root node
u32 c4_level_root_def(ObjClass*) {
    auto* d = static_cast<C4RootDef*>(mem::alloc(sizeof(C4RootDef)));
    c4_root_def_init(d);
    return addr_of(d);
}

// a class 4 level's node (0x28 bytes): a bare object header, its definition and a ring of children
struct C4NodeRing {
    bep<C4NodeRing> next, prev;
    bep<void> node;   // (the head: itself)
};
struct C4Node {
    ObjHdr hdr;                     // 0x00
    be<u32> _14;                    // 0x14
    be<u32> _18;                    // 0x18
    bep<const ObjDef> def;          // 0x1c
    be<u32> _20;                    // 0x20
    bep<C4NodeRing> children;       // 0x24
};
GOWC_SIZE(C4Node, 0x28);

// @gow1 00384c74  slot 8: the root node, pushed on the node stack
void c4_level_register(ObjClass* c) {
    auto* l = reinterpret_cast<C4Level*>(c);
    l->root_def = ptr<const ObjDef>(l->vt->slot_38(c));   // (the PS3 passes a second argument, 0)
    auto* n = static_cast<C4Node*>(mem::alloc(sizeof(C4Node)));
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
    auto* head = static_cast<C4NodeRing*>(mem::alloc(sizeof(C4NodeRing)));
    head->prev = head;
    head->next = head;
    head->node = head;
    n->children = head;
    l->node_top = s32(l->node_top) + 1;
    l->nodes[s32(l->node_top)] = l->root.get();
}

bep<C4Obj>& c4_current();   // below (0x698640)

// @gow1 0015b5c4 @gow1 0015af98  a 0x70-byte class-4 object from its 0x30-byte definition (the named-def path is not
// taken from BloodSpots' synthetic handle)
void c4_obj_init(u8* o, const ObjDef* def) {
    auto* d = reinterpret_cast<const u8*>(def);
    const u16 joint = *reinterpret_cast<const be<u16>*>(d + 8);
    const u16 sub = *reinterpret_cast<const be<u16>*>(d + 0xa);
    const u16 flags = *reinterpret_cast<const be<u16>*>(d + 0x22);
    *reinterpret_cast<be<u32>*>(o) = (u32(*reinterpret_cast<const be<u32>*>(d)) & 0x0fffffff) | 0x40000000;
    *reinterpret_cast<be<u16>*>(o + 4) = 0x20;
    *reinterpret_cast<be<u32>*>(o + 8) = 0;
    *reinterpret_cast<be<u32>*>(o + 0xc) = 0;
    *reinterpret_cast<be<u32>*>(o + 0x10) = joint;
    *reinterpret_cast<be<u32>*>(o + 0x18) = 0;
    *reinterpret_cast<bep<const ObjDef>*>(o + 0x1c) = def;
    *reinterpret_cast<be<u32>*>(o + 0x20) = 0;
    *reinterpret_cast<be<u32>*>(o + 0x24) = 0;
    *reinterpret_cast<be<u16>*>(o + 0x28) = sub;
    *reinterpret_cast<be<u16>*>(o + 0x2a) = 0;
    std::memset(o + 0x30, 0, 0x10);
    *reinterpret_cast<be<u32>*>(o + 0x4c) = 0;
    *reinterpret_cast<be<u16>*>(o + 0x44) = flags;
    *reinterpret_cast<be<u16>*>(o + 0x46) = *reinterpret_cast<const be<u16>*>(d + 0x20);
    if (!(flags & 1)) {
        *reinterpret_cast<be<u32>*>(o + 0x40) = flags & 1;
        *reinterpret_cast<be<u32>*>(o + 0x2c) = *reinterpret_cast<const be<u32>*>(d + 0x1c);
        *reinterpret_cast<be<u32>*>(o + 0x5c) = 0;
        std::memcpy(o + 0x60, d + 0x0c, 0x10);
    } else {
        *reinterpret_cast<be<u32>*>(o + 0x2c) = *reinterpret_cast<const be<u32>*>(d + 0x1c);
        *reinterpret_cast<be<u32>*>(o + 0x5c) = 0;
        std::memcpy(o + 0x60, d + 0x0c, 0x10);
        auto* p = mem::alloc(4);
        *reinterpret_cast<be<u32>*>(o + 0x40) = addr_of(p);
        script_code_set(static_cast<be<u32>*>(p), u32(*reinterpret_cast<const be<u32>*>(d + 0x1c)));
    }
    if (!*reinterpret_cast<const be<u32>*>(d + 0x24)) {
        *reinterpret_cast<be<u32>*>(o + 0x50) = 0;
        *reinterpret_cast<be<u32>*>(o + 0x54) = 0;
        *reinterpret_cast<be<u32>*>(o + 0x58) = 0;
    } else {
        *reinterpret_cast<be<u32>*>(o + 0x54) = *reinterpret_cast<const be<u32>*>(d + 0x28);
        *reinterpret_cast<be<u32>*>(o + 0x58) = *reinterpret_cast<const be<u32>*>(d + 0x2c);
        *reinterpret_cast<be<u32>*>(o + 0x50) = *reinterpret_cast<const be<u32>*>(d + 0x24);
    }
    *reinterpret_cast<be<u32>*>(o + 0x48) = u32(((u32(flags) ^ 4) >> 2) & 1);
    // (0x15b86c) an enabled object whose flags ask for it (0x10) runs once now, inside its construction:
    // owned meanwhile by the instance being built (class 1's +0xd8), as the current object, flags +0x8000.
    // SCR_Entities relies on it: its handlers, enter callback and 0x78 instance callback exist before its
    // instance is activated and placed, so the class-4 level's enter walk reaches it (level-in, message 1).
    auto* co = reinterpret_cast<C4Obj*>(o);
    if (u32(co->enabled) == 0 || !(u16(co->flags) & 0x10)) return;
    co->owner = ptr<Instance>(u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(g_006cffd0[1].get()) + 0xd8)));
    c4_current() = co;
    co->flags = u16(u16(co->flags) | 0x8000);
    if (u16(co->flags) & 1)
        script_eval(static_cast<be<u32>*>(co->script.get()), 0, kScriptNone);
    else if (co->run)
        co->run(co);
    co->flags = u16(u16(co->flags) & 0x7fff);
    c4_current() = nullptr;
    co->owner = nullptr;
}

// a class-4 object's definition, made by the level from its record (0x30 bytes; c4_obj_init reads it)
struct C4ObjDef {
    be<u32> id;            // 0x00 4
    be<u32> _04;           // 0x04
    be<u16> joint;         // 0x08
    be<u16> sub;           // 0x0a
    u8 _0c[0x10];          // 0x0c
    be<u32> run;           // 0x1c the script type's run function (OPD), else c4_no_run's
    be<u16> _20;           // 0x20
    be<u16> flags;         // 0x22
    bep<u8> data;          // 0x24 the record's data after its header (heap)
    be<u32> data_size;     // 0x28
    be<u32> _2c;           // 0x2c flags & 8: 4 + 4 * the data's first word
};
GOWC_SIZE(C4ObjDef, 0x30);

// a class-4 object's record payload: its script type's name, then its words (little-endian halves)
struct C4ObjRecord {
    be<u32> _00;
    char type_name[0x18];  // 0x04
    be<u16> sub;           // 0x1c
    be<u16> joint;         // 0x1e
    be<u16> flags;         // 0x20
    be<u16> _22;           // 0x22
    u8 data[4];            // 0x24 ...
};

struct C4Obj;

// @gow1 001d93d0 @gow2-twin 002d22a4 @gow2-twin 002d22a8  the run of an object whose script type is not registered
void c4_no_run(C4Obj*) {}

// @gow1 0015c538 @gow1 0015c054  a class-4 object's definition from its record: the script type found by name, its data
// copied to the heap and handed to the type
void c4_obj_def_init(C4ObjDef* d, ObjHdr* record, C4ObjRecord* p) {
    d->id = 4;
    d->_04 = 0;
    d->joint = u16(p->joint);
    d->sub = u16(p->sub);
    d->_20 = u16(p->_22);
    d->flags = u16(p->flags);
    void* run = find_named(p->type_name);
    d->run = run ? addr_of(run) : bfn<void(C4Obj*)>::to_addr(c4_no_run);
    std::memset(d->_0c, 0, sizeof(d->_0c));
    const u32 size = u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(record) + 4)) - 0x24;
    d->data = nullptr;
    d->_2c = 0;
    d->data_size = size;
    if (size == 0) return;
    if (u16(p->flags) & 8) d->_2c = u32(*reinterpret_cast<const be<u32>*>(p->data)) * 4 + 4;
    d->data = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), u32(d->data_size), 0x10));
    std::memcpy(d->data.get(), p->data, u32(d->data_size));
    script_type_setup(p->type_name, d->data.get(), u16(d->flags));
}

// @gow1 0015c6b0  slot 0x28: a class-4 object's record made into its definition (its halves byte-swapped)
void* c4_level_record_load(ObjClass*, ObjHdr* record, void* payload) {
    auto* p = static_cast<C4ObjRecord*>(payload);
    for (be<u16>* h : {&p->sub, &p->joint, &p->flags, &p->_22}) {
        h->raw = bswap(h->raw);
    }
    auto* d = static_cast<C4ObjDef*>(mem::alloc(sizeof(C4ObjDef)));
    c4_obj_def_init(d, record, p);
    return d;
}

// @gow1 003835d0 @gow2-twin 0041b338  slot 0x2c: nothing after a record
void c4_level_record_done(ObjClass*) {}

// @gow1 0015c218
ObjHdr* c4_obj_alloc(ObjClass* c, const ObjDef* def) {
    auto* lvl = reinterpret_cast<C4Level*>(c);
    mem::Pool* pool = lvl->pool.get();
    if (!pool) {
        ObjClass* wc = world_class();
        auto* w = ptr<WorldLevel>(wc->vt->slot_48(wc));
        PoolRing* ring = world_pools(w, 4);
        if (ring) {
            pool = ring->next->pool.get();
            lvl->pool = pool;
            auto* o = static_cast<u8*>(mem::pool_alloc(pool));
            c4_obj_init(o, def);
            return reinterpret_cast<ObjHdr*>(o);
        }
        pool = world_pool_create(w, 4, 0x70, 0x20, 0x20, 8);
        lvl->pool = pool;
    }
    auto* o = static_cast<u8*>(mem::pool_alloc(pool));
    c4_obj_init(o, def);
    return reinterpret_cast<ObjHdr*>(o);
}

// @gow1 00383bb8 @gow1 003857e4 @gow2-twin 0041dd94  @gow1 0039e8d0
bool c4_obj_construct(ObjClass* c, ObjHdr* o, const ObjDef*) {
    o->slot = u16(s32(c->_20));
    return true;
}

// @gow1 0015c1cc  +0x34 is a PS3 OPD; native: a function pointer
bool c4_obj_can_activate(ObjClass*, ObjHdr* o) {
    if (void* p = *reinterpret_cast<bep<void>*>(reinterpret_cast<u8*>(o) + 0x34)) {
        reinterpret_cast<void (*)(ObjHdr*)>(p)(o);
    }
    return true;
}

// sort key at object+0x10 (ObjHdr::guard / the definition's joint); a null link reads 0x10
static u32 c4_ring_key(ObjLink* link) {
    auto* p = link ? reinterpret_cast<u8*>(obj_from_active_link(link)) : nullptr;
    return u32(*reinterpret_cast<be<u32>*>(p + 0x10));
}

// @gow1 00383bc8  sorted insert onto the current node's child ring (descending by +0x10)
bool c4_obj_activate(ObjClass* c, ObjHdr* o) {
    auto* l = reinterpret_cast<C4Level*>(c);
    if (u32(l->_70) >= u32(l->max_active)) return false;
    if (!c->vt->can_activate(c, o)) return false;
    l->_70 = u32(l->_70) + 1;

    auto* node = static_cast<C4Node*>(l->nodes[s32(l->node_top)].get());
    auto* ring = node->children.get();
    auto* head = reinterpret_cast<ObjLink*>(ring);
    const u32 key = u32(o->guard);
    ObjLink* link = o ? obj_link(o) : nullptr;
    ObjLink* first = head->next.get();

    if (first != head && c4_ring_key(first) > key) {
        ObjLink* last = head->prev.get();
        if (c4_ring_key(last) > key) {
            ObjLink* old = head->prev.get();
            head->prev = link;
            link->next = head;
            link->prev = old;
            old->next = link;
        } else {
            ObjLink* p = static_cast<ObjLink*>(ring->node.get());
            while (p && c4_ring_key(p) > key) p = p->next.get();
            while (p && c4_ring_key(p) <= key) p = p->prev.get();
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
    *reinterpret_cast<bep<C4Node>*>(reinterpret_cast<u8*>(o) + 0x20) = node;
    return true;
}


// c4_obj_shutdown (0x3850e0) moved to src/engine/engine/level_slots.cpp (GOW2 shares it)
void c4_obj_shutdown(ObjClass* c);

bep<C4Obj>& c4_current();

// @gow1 0015aeb8 @gow1 0015add8  a class 4 object taken down: its release run (as the current one), its +0x5c object
// destroyed by its class, its child ring freed, and it detached
void c4_obj_destruct(C4Obj* o) {
    if (o->release) {
        c4_current() = o;
        o->release(o);
    }
    if (ObjHdr* other = reinterpret_cast<bep<ObjHdr>*>(reinterpret_cast<u8*>(o) + 0x5c)->get()) {
        ObjClass* oc = g_006cffd0[u16(obj_class(other->id))].get();
        oc->vt->destroy(oc, other);
    }
    if (o->children) mem::free_checked(o->children.get());
    obj_detach(o);
}
// @gow1 0015bdcc @gow2-open 00250384  slot 0x54: taken down and given back to its level's pool
void c4_obj_free(ObjClass* c, ObjHdr* o) {
    c4_obj_destruct(static_cast<C4Obj*>(static_cast<Obj*>(o)));
    mem::pool_free(reinterpret_cast<C4Level*>(c)->pool.get(), o);
}

// @gow1 003831d4 @gow2-twin 0041af3c  slot 0x24: freed when the class allows it
void c4_obj_destroy(ObjClass* c, ObjHdr* o) {
    if (c->vt->can_free(c)) c->vt->free(c, o);
}

// @gow1 0015c88c  slot 0x60: an object being destroyed first takes its children down with it (those whose
// class's current bank still has a level at their slot: marked active | destroy and deactivated); its +0x5c
// object is marked (active, plus destroy when this one is destroyed); then its +0x38 callback (an OPD)
bool c4_obj_can_deactivate(ObjClass* c, ObjHdr* o) {
    auto* co = static_cast<C4Obj*>(static_cast<Obj*>(o));
    if ((u16(o->state) & kObjStateDestroy) && co->children) {
        auto* head = reinterpret_cast<ObjLink*>(co->children.get());
        ObjLink* l = head->next.get();
        while (l != head) {
            ObjHdr* k = l ? obj_from_active_link(l) : nullptr;
            l = l->next.get();
            const u8* set = reinterpret_cast<const u8*>(g_006cffd0[u16(obj_class(k->id))].get());
            const u32 bank = *reinterpret_cast<const be<u32>*>(set + 0x44);
            const u32 slots = *ptr<be<u32>>(u32(*reinterpret_cast<const be<u32>*>(set + 0x24)) + bank * 0xc);
            if (u32(*ptr<be<u32>>(slots + u32(u16(k->slot)) * 4)) == 0) continue;
            k->state = u16(u16(k->state) | 3);
            c->vt->deactivate(c, k);
        }
    }
    if (ObjHdr* other = reinterpret_cast<bep<ObjHdr>*>(reinterpret_cast<u8*>(o) + 0x5c)->get())
        other->state = u16(u16(other->state) | ((u16(o->state) & kObjStateDestroy) ? 3 : 1));
    if (void* p = *reinterpret_cast<bep<void>*>(reinterpret_cast<u8*>(o) + 0x38))   // a PS3 OPD; native: a function pointer
        reinterpret_cast<void (*)(ObjHdr*)>(p)(o);
    return true;
}

// @gow1 00383a08 @gow2-twin 0041ba58  (when it may) taken off its node's child ring (the ring's cursor moved off it first: to the
// next one, or back when it was the last), the active count lowered, active and kill cleared, and destroyed
// when it was to be
bool c4_obj_deactivate(ObjClass* c, ObjHdr* o) {
    if (!c->vt->can_deactivate(c, o)) return false;
    auto* l = reinterpret_cast<C4Level*>(c);
    auto* node = reinterpret_cast<bep<C4Node>*>(reinterpret_cast<u8*>(o) + 0x20);
    auto* ring = node->get()->children.get();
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


bep<C4Obj>& c4_current() { return reinterpret_cast<bep<C4Obj>&>(g_00698640); }   // 0x698640 (s74: was g_0069843c + 0x204, past that stub's 0x204 bytes; grow_timer / medusa_gaze read g_00698640)

// @gow1 0015d57c  the instance becomes the top of its level's node stack
void instance_node_push(ObjClass* instances, Instance* in) {
    auto* lvl = static_cast<NodeLevel*>(instances->vt->slot_50(instances, in));
    const s32 top = s32(lvl->node_top) + 1;
    lvl->node_top = top;
    lvl->nodes[top] = in;
}
// @gow1 0015d5e8
void instance_node_pop(ObjClass* instances, Instance* in) {
    auto* lvl = static_cast<NodeLevel*>(instances->vt->slot_50(instances, in));
    lvl->node_top = s32(lvl->node_top) - 1;
}

// @gow1 0015ca28  class 4's update_all: the objects in tree order (depth first from the root node's
// children, an explicit stack of {ring head, position}); each not paused and enabled runs once its delay
// is over, with its instance on top of the instance's node stack while it runs
void c4_update_all(ObjClass* c) {
    struct Frame {
        bep<C4NodeRing> head, pos;
    };
    Frame stack[16];
    s32 top = -1;
    const bool skip_children = false;   // (a local the PS3 code clears and never sets)
    C4NodeRing* root = static_cast<C4Node*>(reinterpret_cast<NodeLevel*>(c)->root.get())->children.get();
    if (root && root->next.get() != root) {
        top = 0;
        stack[0].head = root;
        stack[0].pos = root->next.get();
    }
    while (top >= 0) {
        C4NodeRing* pos = stack[top].pos.get();
        auto* o = static_cast<C4Obj*>(pos ? static_cast<Obj*>(obj_from_active_link(reinterpret_cast<ObjLink*>(pos))) : nullptr);
        C4NodeRing* kids = o->children.get();
        if (!skip_children && kids && kids->next.get() != kids) {
            ++top;
            stack[top].head = kids;
            stack[top].pos = kids->next.get();
        } else {
            stack[top].pos = stack[top].pos->next.get();
            while (stack[top].pos.get() == stack[top].head.get()) {
                if (--top < 0) break;
                stack[top].pos = stack[top].pos->next.get();
            }
        }
        const u16 st = o->state;
        if (st & kObjStatePaused) continue;
        if (st & (kObjStateKill | kObjStateDestroy)) {
            c->vt->deactivate(c, o);
            continue;
        }
        const s16 d = o->delay;
        if (d != 0) {
            if (d > 0) o->delay = s16(d - 1);
            continue;
        }
        if (!u32(o->enabled)) continue;
        c4_current() = o;
        Instance* in = static_cast<Instance*>(o->owner.get());
        const bool pushed = in && *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(in) + 0xb4) != 0u;
        if (pushed) instance_node_push(g_006cffd0[1].get(), in);
        if (u16(o->flags) & 1)
            script_eval(static_cast<be<u32>*>(o->script.get()), 0, kScriptNone);
        else if (o->run)
            o->run(o);
        if (u16(o->delay_reset)) o->delay = s16(u16(o->delay_reset));
        if (pushed) instance_node_pop(g_006cffd0[1].get(), static_cast<Instance*>(o->owner.get()));
        c4_current() = nullptr;
    }
}

const ObjClassVt g_c4_obj_vt = {   // @gow1 004d4ab8 @gow2-twin 005157e8
    node_level_dtor, node_level_destroy_self, c4_level_register, c4_update_all, c4_obj_shutdown, obj_class_create, c4_obj_activate, obj_class_update,
    c4_obj_deactivate, c4_obj_destroy, reinterpret_cast<decltype(ObjClassVt::slot_28)>(c4_level_record_load), c4_level_record_done, reinterpret_cast<void (*)(gowc::engine::ObjClass*)>(gowc::engine::c4_obj_pause_all), reinterpret_cast<void (*)(gowc::engine::ObjClass*)>(gowc::engine::c4_obj_resume_all), c4_level_root_def, obj_class_slot_3c,
    obj_class_slot_40, obj_class_slot_44, obj_class_slot_48, c4_obj_alloc, obj_class_alloc_none, c4_obj_free, c4_obj_construct,
    obj_class_can_free, c4_obj_can_deactivate, c4_obj_can_activate, obj_class_find_existing,
};

// @gow1 00383734  slot 0x4c: a class 4 level
ObjHdr* c4_level_alloc(ObjClass*, const ObjDef* def) {
    auto* l = static_cast<C4Level*>(mem::alloc(sizeof(C4Level)));
    node_level_init(l, def, &g_c4_obj_vt);
    l->pool = nullptr;
    return &l->hdr;
}

// pre-order walk of the class-4 tree, each node's handler at `at` (a PS3 OPD) called
static void c4_level_walk(C4Level* l, u32 at) {
    auto* root = static_cast<C4Node*>(l->root.get());
    if (!root) return;
    C4NodeRing* ring = root->children.get();
    if (!ring || ring->next.get() == ring) return;
    struct Frame {
        C4NodeRing* head;
        C4NodeRing* cursor;
    };
    Frame stack[32];
    s32 top = 0;
    stack[0] = {ring, ring->next.get()};
    while (top >= 0) {
        ObjHdr* o = obj_from_active_link(reinterpret_cast<ObjLink*>(stack[top].cursor));
        if (void* p = *reinterpret_cast<bep<void>*>(reinterpret_cast<u8*>(o) + at)) {
            reinterpret_cast<void (*)(ObjHdr*)>(p)(o);
        }
        C4NodeRing* kids = *reinterpret_cast<bep<C4NodeRing>*>(reinterpret_cast<u8*>(o) + 0x24);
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

// @gow1 0015c360  the walk calling each node's enter handler (+0x34)
void c4_level_enter(C4Level* l) { c4_level_walk(l, 0x34); }

// @gow1 0015cd38  the same walk calling each node's leave handler (+0x38)
void c4_level_leave(C4Level* l) { c4_level_walk(l, 0x38); }

// @gow1 0015c760 @gow2-open 00251fa8
bool c4_level_can_activate(ObjClass*, ObjHdr* o) {
    auto* l = o ? reinterpret_cast<C4Level*>(sub_of_hdr(o)) : nullptr;
    l->_78 = u32(l->_78) + 1;
    if (u16(o->state) & kObjStateActive) return false;
    auto* head = reinterpret_cast<LevelLinkRing*>(&l->ring_next);
    for (LevelLinkRing* n = head->next; n != head; n = n->next) {
        if (ObjClass* child = n->object.get()) {
            ObjHdr* h = &child->hdr;
            ObjClass* m = obj_class_of(h);
            m->vt->activate(m, h);
        }
    }
    static const bool evlog = std::getenv("GOWC_EVLOG") != nullptr;   // port debug aid
    if (evlog) std::fprintf(stderr, "c4enter level %08x users %u\n", addr_of(l), u32(l->_78));
    c4_level_enter(l);
    return true;
}

// c4_level_can_free (0x38465c) moved to src/engine/engine/level_slots.cpp (GOW2 shares it)
bool c4_level_can_free(ObjClass* c, ObjHdr* o);

// @gow1 0015cf10 @gow2-open 00251c08  slot 0x60: let go only by its last user (_78): its active objects deactivated and the
// tree's leave handlers run; while others use it: false (a level marked for destruction: _74 one less)
bool c4_level_can_deactivate(ObjClass*, ObjHdr* o) {
    auto* l = o ? reinterpret_cast<C4Level*>(sub_of_hdr(o)) : nullptr;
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
    c4_level_leave(l);
    return true;
}

// @gow1 003834d8 @gow2-twin 0041b240
void slot_003834d8(ObjClass*) {}
// c4_levels_update_all (0x15d0bc) moved to src/engine/engine/levels_update.cpp

const ObjClassVt g_c4_level_vt = {   // @gow1 004d4a40 @gow2-twin 00515770
    level_base_dtor, level_base_destroy_self, slot_003834d8, c4_levels_update_all, obj_class_shutdown, obj_class_create, obj_class_activate, obj_class_update, obj_class_deactivate, obj_class_destroy, reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(level_base_make_def), obj_class_slot_2c, obj_class_pause_all, obj_class_resume_all, level_base_slot_38, obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44, obj_class_slot_48, c4_level_alloc, obj_class_slot_50, level_server_free, node_level_construct_obj, reinterpret_cast<bool (*)(ObjClass*)>(c4_level_can_free), c4_level_can_deactivate, c4_level_can_activate, instance_level_find_existing,
};
// @gow1 00384a58 @gow2-twin 0041cca0  @gow1 0038490c @gow2-twin 0041cffc  @gow1 00391748 @gow2-twin 0024fdb4 (the destructors are the level base's)
ObjClass* c4_make_default(ObjClass* c) {
    return make_default_level(c, 0x40040004, &g_c4_level_vt);
}
// @gow1 00392f14 @gow2-twin 0041da18  @gow1 003931b8 @gow2-twin 0041cbe0 (the class set's)
void c4_set_destroy_self(ObjClass* c) {
    set_dtor(c);
    mem::free_checked(c);
}
const ObjClassVt g_c4_set_vt = GOWC_LEVEL_SET_VT(set_dtor, c4_set_destroy_self, world_update_all, c4_make_default);   // @gow1 004d63d8 @gow2-twin 00515708
// (class 4, inlined in 0x1bbf84)
ObjHdr* c4_set_alloc(const ObjDef* def) {
    auto* w = static_cast<LevelSet*>(mem::alloc(sizeof(LevelSet)));
    level_set_construct(w, def, &g_c4_set_vt);
    child_slot_assign(4);
    return &w->hdr;
}
}  // namespace gowc::engine

// ==== class 7, c7 (0x4d6510 over 0x4d17c8)
extern "C" {
}
namespace gowc::engine {
const ObjClassVt g_c7_level_vt = {   // @gow1 004d7ab8 @gow2-twin 005180c0
    level_base_dtor, level_base_destroy_self, level_base_register, obj_class_deactivate_pending, obj_class_shutdown, obj_class_create, obj_class_activate, obj_class_update, obj_class_deactivate, obj_class_destroy, reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(level_base_make_def), obj_class_slot_2c, obj_class_pause_all, obj_class_resume_all, level_base_slot_38, obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44, obj_class_slot_48, c4_server_make, obj_class_slot_50, level_server_free, level_base_construct_obj, reinterpret_cast<bool (*)(ObjClass*)>(level_base_can_free), level_base_can_deactivate, level_base_can_activate, level_base_find_existing,
};
// @gow1 003a6e60 @gow2-twin 004360a4  @gow1 003a6e18 @gow2-twin 004360c4  @gow1 003912d4 @gow2-twin 00428e98 (the destructors are the level base's)
ObjClass* c7_make_default(ObjClass* c) {
    const u32 type = obj_type(c->hdr.id);
    return make_default_level(c, (type << 16) | type | 0x40000000, &g_c7_level_vt);
}
// @gow1 00392da4 @gow2-twin 0042a7e8  @gow1 00393338 @gow2-twin 0042ab88 (the class set's)
void c7_set_destroy_self(ObjClass* c) {
    set_dtor(c);
    mem::free_checked(c);
}
const ObjClassVt g_c7_set_vt = GOWC_LEVEL_SET_VT(set_dtor, c7_set_destroy_self, world_update_all, c7_make_default);   // @gow1 004d6510 @gow2-twin 00517058
// (class 7, inlined in 0x1bbf84)
ObjHdr* c7_set_alloc(const ObjDef* def) {
    auto* w = static_cast<LevelSet*>(mem::alloc(sizeof(LevelSet)));
    level_set_construct(w, def, &g_c7_set_vt);
    return &w->hdr;
}
}  // namespace gowc::engine

// ==== class 9, c9 (0x4d15a0 over 0x4d17c8)
extern "C" {
}
namespace gowc::engine {
const ObjClassVt g_c9_level_vt = {   // @gow1 004d1608 @gow2-twin 005114c8
    level_base_dtor, level_base_destroy_self, level_base_register, obj_class_deactivate_pending, obj_class_shutdown, obj_class_create, obj_class_activate, obj_class_update, obj_class_deactivate, obj_class_destroy, reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(level_base_make_def), obj_class_slot_2c, obj_class_pause_all, obj_class_resume_all, level_base_slot_38, obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44, obj_class_slot_48, camera_server_make, obj_class_slot_50, level_server_free, level_base_construct_obj, reinterpret_cast<bool (*)(ObjClass*)>(level_base_can_free), level_base_can_deactivate, level_base_can_activate, level_base_find_existing,
};
// @gow1 00352268 @gow2-twin 0039f2e4  @gow1 0035195c @gow2-twin 0039f464  @gow1 003505ac @gow2-twin 0039d6b0 (the destructors are the level base's)
ObjClass* c9_make_default(ObjClass* c) {
    const u32 type = obj_type(c->hdr.id);
    return make_default_level(c, (type << 16) | type | 0x40000000, &g_c9_level_vt);
}
// @gow1 003523d0 @gow2-twin 0039f5a4  @gow1 003519a4 @gow2-twin 0039f304 (the class set's)
void c9_set_destroy_self(ObjClass* c) {
    set_dtor(c);
    mem::free_checked(c);
}
const ObjClassVt g_c9_set_vt = GOWC_LEVEL_SET_VT(set_dtor, c9_set_destroy_self, world_update_all, c9_make_default);   // @gow1 004d15a0 @gow2-twin 00511460
// (class 9, inlined in 0x1bbf84)
ObjHdr* c9_set_alloc(const ObjDef* def) {
    auto* w = static_cast<LevelSet*>(mem::alloc(sizeof(LevelSet)));
    level_set_construct(w, def, &g_c9_set_vt);
    child_slot_assign(9);
    return &w->hdr;
}
}  // namespace gowc::engine


// ==== class 20, c20 (0x4d7020 over 0x4d17c8)
namespace gowc::engine {
// @gow1 001d0f40  a waypoint (class 20 object) by its name: "CLI_WYP_<name>" in the current frame
void* waypoint_find(const char* name) {
    char full[40];
    std::snprintf(full, sizeof full, "CLI_WYP_%s", name);
    return find_named(full);
}


// waypoint_point 0x1d14e4 (@gow2 0x2bd934): moved to src/engine/engine/waypoint_point.cpp
}  // namespace gowc::engine

namespace gowc::engine {
// class 20's server (C20Def, C20Obj, c20_server_load .. c20_server_free, g_c20_server_vt, c20_server_make):
// src/engine/engine/c20_server.cpp
ObjHdr* c20_server_make(ObjClass*, const ObjDef* def);
const ObjClassVt g_c20_level_vt = {   // @gow1 004d7088
    level_base_dtor, level_base_destroy_self, level_base_register, obj_class_deactivate_pending, obj_class_shutdown, obj_class_create, obj_class_activate, obj_class_update, obj_class_deactivate, obj_class_destroy, reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(level_base_make_def), obj_class_slot_2c, obj_class_pause_all, obj_class_resume_all, level_base_slot_38, obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44, obj_class_slot_48, c20_server_make, obj_class_slot_50, level_server_free, level_base_construct_obj, reinterpret_cast<bool (*)(ObjClass*)>(level_base_can_free), level_base_can_deactivate, level_base_can_activate, level_base_find_existing,
};
// @gow1 00397ecc  @gow1 00397f8c  @gow1 001d1ba0 @gow2-twin 002be01c (the destructors are the level base's)
ObjClass* c20_make_default(ObjClass* c) {
    const u32 type = obj_type(c->hdr.id);
    return make_default_level(c, (type << 16) | type | 0x40000000, &g_c20_level_vt);
}
// @gow1 001d2124 @gow2-twin 002be5b4 @gow2-twin 002be62c @gow1 001d219c  @gow1 001d2214 @gow2-twin 002be6a4 (the class set's)
void c20_set_destroy_self(ObjClass* c) {
    set_dtor(c);
    mem::free_checked(c);
}
const ObjClassVt g_c20_set_vt = GOWC_LEVEL_SET_VT(set_dtor, c20_set_destroy_self, world_update_all, c20_make_default);   // @gow1 004d7020 @gow2-twin 00517628
// @gow1 001d1ebc @gow1 001d179c  (class 20 in 0x1bbf84)
void c20_set_construct(void* obj, const ObjDef* def) {
    auto* w = static_cast<LevelSet*>(obj);
    level_set_construct(w, def, &g_c20_set_vt);
    child_slot_assign(0x14);
}
}  // namespace gowc::engine

// ==== class 30, c30 (0x4d71b8 over 0x4d17c8)
extern "C" {
extern gowc::be<gowc::u32> g_006a2508;   // the class being updated
}
namespace gowc::engine {
// @gow1 0039e31c
void slot_0039e31c(ObjClass*) {}
// moved to src/engine/engine/levels_update.cpp: c30_level_update_all (0x39f9a8)
const ObjClassVt g_c30_level_vt = {   // @gow1 004d7220 @gow2-twin 00517930
    level_base_dtor, level_base_destroy_self, slot_0039e31c, c30_level_update_all, obj_class_shutdown, obj_class_create, obj_class_activate, obj_class_update, obj_class_deactivate, obj_class_destroy, reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(level_base_make_def), obj_class_slot_2c, obj_class_pause_all, obj_class_resume_all, level_base_slot_38, obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44, obj_class_slot_48, c30_level_alloc, obj_class_slot_50, level_server_free, c30_level_construct_obj, reinterpret_cast<bool (*)(ObjClass*)>(c30_level_can_free), c30_level_can_deactivate, c30_level_can_activate, c30_level_find_existing,
};
// @gow1 003a0808 @gow2-twin 0043004c  @gow1 003a07c0 @gow2-twin 0042fff0  @gow1 001d70e0 @gow2-twin 002d029c (the destructors are the level base's)
ObjClass* c30_make_default(ObjClass* c) {
    const u32 type = obj_type(c->hdr.id);
    return make_default_level(c, (type << 16) | type | 0x40000000, &g_c30_level_vt);
}
// @gow1 001d7b74 @gow2-twin 002d0da0 @gow1 001d7e20 @gow2-twin 002d104c  @gow1 001d7e98 @gow2-twin 002d10c4 (the class set's)
void c30_set_destroy_self(ObjClass* c) {
    set_dtor(c);
    mem::free_checked(c);
}
ObjClass* base_level(ObjClass* c);   // world_class.cpp
// c30_set_update_all (0x1d7adc) moved to src/engine/engine/class_updates.cpp (GOW2 shares it)
void c30_set_update_all(ObjClass* c);
const ObjClassVt g_c30_set_vt = GOWC_LEVEL_SET_VT(set_dtor, c30_set_destroy_self, c30_set_update_all, c30_make_default);   // @gow1 004d71b8 @gow2-twin 005178c8
// @gow1 001d7630 @gow1 001d6e78  (class 30 in 0x1bbf84)
void c30_set_construct(void* obj, const ObjDef* def) {
    auto* w = static_cast<LevelSet*>(obj);
    level_set_construct(w, def, &g_c30_set_vt);
    child_slot_assign(0x1e);
}
}  // namespace gowc::engine

// ==== class 6, the lights (0x4d64a8 over 0x4d17c8); the default level holds the "Lights" table (0x4d5740)
extern "C" {
extern gowc::bep<gowc::engine::ObjClass> g_006a0fc8;   // the lights' default level
}
namespace gowc::engine {


// lights_can_activate: src/engine/engine/lights_level.cpp

// lights_level_can_activate: src/engine/engine/lights_level.cpp

// lights_level_destroy_self: src/engine/engine/lights_level.cpp

const ObjClassVt g_lights_level_vt = {   // @gow1 004d5740 @gow2-twin 005164b8
    lights_level_dtor, lights_level_destroy_self, level_base_register, obj_class_deactivate_pending, obj_class_shutdown,
    obj_class_create, obj_class_activate, obj_class_update, obj_class_deactivate, obj_class_destroy,
    reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(level_base_make_def), obj_class_slot_2c, obj_class_pause_all, obj_class_resume_all, level_base_slot_38,
    obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44, obj_class_slot_48, lights_server_make,
    obj_class_slot_50, level_server_free, level_base_construct_obj, reinterpret_cast<bool (*)(ObjClass*)>(level_base_can_free), lights_level_can_deactivate, lights_level_can_activate,
    level_base_find_existing,
};

// @gow1 00188cd4 @gow1 001889e4
void lights_level_construct(LightsLevel* l, const LevelDef* d) {
    level_base_construct(l, d);
    l->vt = &g_lights_level_vt;
    auto* t = static_cast<SphereTable*>(mem::alloc(sizeof(SphereTable)));
    sphere_table_init(t, "Lights", 200);
    l->_3c = addr_of(t);
    l->dirty = 1;
}

// @gow1 003908b0 @gow2-open 00428dac
ObjClass* lights_make_default(ObjClass* c) {
    const LevelDef d = default_level_def(c);
    auto* l = static_cast<LightsLevel*>(mem::alloc(sizeof(LightsLevel)));
    lights_level_construct(l, &d);
    g_006a0fc8 = l;
    return l;
}
// lights_set_destroy_self: src/engine/engine/lights_level.cpp
const ObjClassVt g_lights_set_vt = GOWC_LEVEL_SET_VT(set_dtor, lights_set_destroy_self, world_update_all,
                                                     lights_make_default);   // @gow1 004d64a8 @gow2-twin 00516ff0
// (class 6, inlined in 0x1bbf84)
ObjHdr* lights_set_alloc(const ObjDef* def) {
    auto* w = static_cast<LevelSet*>(mem::alloc(sizeof(LevelSet)));
    level_set_construct(w, def, &g_lights_set_vt);
    return &w->hdr;
}

}  // namespace gowc::engine

namespace gowc::engine {

// a packet built once and copied where it is needed: 16-byte rows of data at +0x18
struct PacketTemplate {
    be<u32> _00;
    be<u32> rows;        // 0x04
    be<u32> gif_loops;   // 0x08
    be<u32> off_0c;      // 0x0c a patched word, from the data's start
    be<u32> off_10;      // 0x10 the VIF STCYCL code
    be<u32> off_14;      // 0x14 the end of the GIF data
};

// builds a packet in a 4 KB scratch arena (on the PS3 stack) and copies it out
template <class Build>
PacketTemplate* build_template(Build build) {
    alignas(16) static u8 scratch[0x1000];
    auto* a = static_cast<mem::Arena*>(mem::alloc(sizeof(mem::Arena)));
    a->vt = &mem::g_arena_vt;
    a->flags = 0;
    for (auto& m : a->marks) m = -1;
    a->_648 = 0;
    a->_650 = 0;
    a->hi = scratch + sizeof(scratch);
    a->base = scratch;
    a->lo_start = scratch;
    a->lo = scratch;
    render::vif::push_arena(a);
    render::vif::align16();
    auto* start = reinterpret_cast<u8*>(g_0069e1d0.get());
    *g_0069e1d0.get() = 0u;
    u32 off_0c = 0, off_10 = 0, off_14 = 0, loops = 0;
    build(start, off_0c, off_10, off_14, loops);
    render::vif::align16();
    const u32 n = addr_of(g_0069e1d0.get()) - addr_of(g_0069e1d8.get());
    auto* t = static_cast<PacketTemplate*>(mem::alloc(n + 0x1c));
    std::memcpy(reinterpret_cast<u8*>(t) + 0x18, g_0069e1d8.get(), (n >> 4) << 4);
    t->off_0c = off_0c;
    t->rows = n >> 4;
    t->gif_loops = loops;
    t->off_10 = off_10;
    t->off_14 = off_14;
    render::vif::pop_arena();
    return t;
}

// a DMA tag and VIF codes, then UNPACK V4-32 of a GIF tag with A+D register writes
void gs_setup_head(u8* start, u32& off_10) {
    using render::vif::put32;
    put32(0x30000000);
    for (int i = 0; i < 4; ++i) put32(0);
    put32(0x01000101);   // STCYCL 1,1
    off_10 = addr_of(g_0069e1d0.get()) - addr_of(start);
    g_0069e1d0 = g_0069e1d0.get() + 1;
    render::vif::begin_unpack(0, 0x6c000000, 0);
    auto* tag = g_0069e1d0.get();
    g_0069e1e4 = 0x10;
    g_0069e1e0 = tag;
    tag[3] = 0u;
    tag[1] = 0x10000000u;   // NREG 1
    tag[2] = 0xeu;          // A+D
    tag[0] = 0x8000u;       // EOP
}

// @gow1 0018beac  the GS state packet: the A+D pairs below
u32 gs_state_template() {
    return addr_of(build_template([](u8* start, u32& off_0c, u32& off_10, u32& off_14, u32& loops) {
        gs_setup_head(start, off_10);
        auto* p = reinterpret_cast<be<u64>*>(g_0069e1d0.get()) + 1;   // after the tag's 16 bytes
        static const u64 k_pairs[] = {0x1234, 0x18, 0x4567, 0x40, 0x3f80000080808080ull, 1, 0x8000008080ull,
                                      0x3b, 0x5360b, 0x47, 0, 0x42, 0, 0x4e};
        for (u64 v : k_pairs) *++p = v;
        ++p;
        off_0c = addr_of(p) - addr_of(start);
        *p = 0;
        static const u64 k_rest[] = {6, 0, 8, 0, 0x14, 0, 0x34, 0, 0x36};
        for (u64 v : k_rest) *++p = v;
        off_14 = addr_of(p + 1) - addr_of(start);
        g_0069e1d0 = reinterpret_cast<be<u32>*>(p + 1);
        loops = render::vif::end_gif();
        render::vif::end_unpack();
    }));
}

// @gow1 0018ca24  the same state without the DMA tag, and with 0x50000 for register 0x3b
u32 gs_state_template_bare() {
    return addr_of(build_template([](u8* start, u32& off_0c, u32&, u32& off_14, u32& loops) {
        *g_0069e1d0.get() = 0x01000101u;   // STCYCL 1,1
        g_0069e1d0 = g_0069e1d0.get() + 1;
        render::vif::begin_unpack(0, 0x6c000000, 0);
        auto* tag = g_0069e1d0.get();
        g_0069e1e4 = 0x10;
        g_0069e1e0 = tag;
        tag[3] = 0u;
        tag[2] = 0xeu;
        tag[1] = 0x10000000u;
        tag[0] = 0x8000u;
        auto* p = reinterpret_cast<be<u64>*>(g_0069e1d0.get()) + 1;
        static const u64 k_pairs[] = {0x1234, 0x18, 0x4567, 0x40, 0x3f80000080808080ull, 1, 0x8000008080ull,
                                      0x3b, 0x50000, 0x47, 0, 0x42, 0, 0x4e};
        for (u64 v : k_pairs) *++p = v;
        auto* end = reinterpret_cast<u8*>(p + 1);
        off_0c = addr_of(end) - addr_of(g_0069e1d8.get());
        off_14 = addr_of(end) - addr_of(start);
        g_0069e1d0 = reinterpret_cast<be<u32>*>(end);
        loops = render::vif::end_gif();
        render::vif::end_unpack();
    }));
}
}  // namespace gowc::engine

// ==== class 8, c8 (0x4d5a80 over 0x4d17c8)
extern "C" {
extern gowc::be<gowc::u32> g_006a20c8, g_006a20cc, g_006a20d0, g_006a20d4, g_006a20d8, g_006a20dc, g_006a20e0, g_006a20e4;
}
namespace gowc::engine {
const ObjClassVt g_c8_level_vt = {   // @gow1 004d5990 @gow2-twin 00516698
    level_base_dtor, level_base_destroy_self, level_base_register, c8_level_update_all, obj_class_shutdown, obj_class_create, obj_class_activate, obj_class_update, obj_class_deactivate, obj_class_destroy, reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(level_base_make_def), obj_class_slot_2c, obj_class_pause_all, obj_class_resume_all, level_base_slot_38, obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44, obj_class_slot_48, c8_server_make, obj_class_slot_50, level_server_free, level_base_construct_obj, reinterpret_cast<bool (*)(ObjClass*)>(level_base_can_free), level_base_can_deactivate, level_base_can_activate, level_base_find_existing,
};
// @gow1 0038c48c @gow2-twin 004248a0  @gow1 0038c524 @gow2-twin 004247e0  @gow1 0038bef8 @gow2-twin 00423da0 (the destructors are the level base's)
ObjClass* c8_make_default(ObjClass* c) {
    const u32 type = obj_type(c->hdr.id);
    return make_default_level(c, (type << 16) | type | 0x40000000, &g_c8_level_vt);
}
// @gow1 0038c4ac @gow2-twin 00424828  @gow1 0038c048 @gow2-twin 0042439c (the class set's)
void c8_set_destroy_self(ObjClass* c) {
    set_dtor(c);
    mem::free_checked(c);
}
const ObjClassVt g_c8_set_vt = GOWC_LEVEL_SET_VT(set_dtor, c8_set_destroy_self, c8_set_update_all, c8_make_default);   // @gow1 004d5a80 @gow2-twin 00516788
// @gow1 0018d4fc @gow1 0018d088  (class 8 in 0x1bbf84)
void c8_set_construct(void* obj, const ObjDef* def) {
    auto* w = static_cast<LevelSet*>(obj);
    level_set_construct(w, def, &g_c8_set_vt);
    gs_state_template();
    g_006a20c8 = gs_state_template();
    g_006a20cc = gs_state_template_bare();
    // 128 copies of each template's data, one after another
    struct Copies { be<u32>& src; be<u32>& stride; be<u32>& buf; };
    for (Copies c : {Copies{g_006a20c8, g_006a20d0, g_006a20d4}, Copies{g_006a20cc, g_006a20d8, g_006a20dc}}) {
        const u32 n = *ptr<be<u32>>(u32(c.src) + 4);
        c.stride = n << 4;
        c.buf = addr_of(mem::heap_alloc(mem::heap_current(), (n & 0x1fffff) << 11, 0x40));
        for (u32 i = 0; i < 0x80; ++i)
            std::memcpy(ptr<u8>(u32(c.stride) * i + u32(c.buf)), ptr<u8>(u32(c.src) + 0x18), u32(c.stride));
    }
    g_006a20e4 = 0;
    g_006a20e0 = 0;
}
}  // namespace gowc::engine

// ==== class 12, c12 (0x4d55e0 over 0x4d17c8)
namespace gowc::render { void c12_set_textures_relayout(gowc::engine::ObjClass* c); }   // 0x389c78 render_misc_b.cpp
extern "C" {
}
namespace gowc::engine {
// @gow1 0018462c  (GOW2 0x279dcc: src/gow2/render/texture_vram2.cpp)  each active texture of the texture server gives up its VRAM slot
void texture_server_release_all(ObjClass* srv, s32 force, s32 all) {
    for (ObjLink* n = srv->active.get(); n;) {
        render::gs_texture_release(reinterpret_cast<render::GsTexture*>(obj_from_active_link(n)), force, all);
        n = n->next.get();
    }
}

// @gow1 001846a4  (GOW2 0x279e44: texture_vram2.cpp)  slot 0x60: the level's textures leave VRAM (all of them, forced)
bool texture_level_can_deactivate(ObjClass*, ObjHdr* o) {
    texture_server_release_all(o ? sub_of_hdr(o) : nullptr, 1, 1);
    return true;
}

const ObjClassVt g_c12_level_vt = {   // @gow1 004d5568 @gow2-twin 005162e0
    level_base_dtor, level_base_destroy_self, level_base_register, obj_class_deactivate_pending, obj_class_shutdown, obj_class_create, obj_class_activate, obj_class_update, obj_class_deactivate, obj_class_destroy, reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(level_base_make_def), obj_class_slot_2c, obj_class_pause_all, obj_class_resume_all, level_base_slot_38, obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44, obj_class_slot_48, render::texture_server_make, obj_class_slot_50, level_server_free, level_base_construct_obj, reinterpret_cast<bool (*)(ObjClass*)>(level_base_can_free), texture_level_can_deactivate, level_base_can_activate, level_base_find_existing,
};
// @gow1 0038a180 @gow2-twin 00422878  @gow1 0038a0c0 @gow2-twin 00422910  @gow1 00389ad0 @gow2-twin 004224a0 (the destructors are the level base's)
ObjClass* c12_make_default(ObjClass* c) {
    const u32 type = obj_type(c->hdr.id);
    return make_default_level(c, (type << 16) | type | 0x40000000, &g_c12_level_vt);
}
// @gow1 0038a108 @gow2-twin 00422898  @gow1 00389e38 @gow2-twin 004225f0 (the class set's)
void c12_set_destroy_self(ObjClass* c) {
    set_dtor(c);
    mem::free_checked(c);
}
// slot 0x3c is class 12's own (0x389c78, render_misc_b.cpp): after a level's records, the textures are laid
// out in VRAM again
static ObjClassVt c12_set_vt_make() {
    ObjClassVt v = GOWC_LEVEL_SET_VT(set_dtor, c12_set_destroy_self, world_update_all, c12_make_default);
    v.slot_3c = render::c12_set_textures_relayout;
    return v;
}
const ObjClassVt g_c12_set_vt = c12_set_vt_make();   // @gow1 004d55e0 @gow2-twin 00516358
// @gow1 00186888 @gow1 00186bb0  (class 12 in 0x1bbf84)
void c12_set_construct(void* obj, const ObjDef* def) {
    auto* w = static_cast<LevelSet*>(obj);
    level_set_construct(w, def, &g_c12_set_vt);
    render::g_gs_vram.kind_of_bpp[4] = 0;
    render::g_gs_vram.kind_of_bpp[8] = 1;
    render::g_gs_vram.kind_of_bpp[16] = 2;
    render::g_gs_vram.kind_of_bpp[32] = 3;
    render::g_gs_vram.kind_of_bpp[24] = 3;
    render::gs_layout_init();
    render::g_gs_vram.slot_pool = addr_of(mem::pool_create(mem::heap_current(), 0xc, 100, 0x14, 8));
    render::g_gs_vram.pool_pool = addr_of(mem::pool_create(mem::heap_current(), 0x94, 0x28, 10, 8));
    for (int i = 0; i < 0x40; ++i) {
        render::g_gs_vram.table_pools[i] = 0u;
        render::g_gs_vram.table_users[i] = 0u;
    }
    render::g_gs_vram.heap = addr_of(mem::heap_current());
    render::gs_block_tables_init();
    render::g_gs_vram.ring_start = 0;
    render::g_gs_vram.ring_oldest = 0;
    render::g_gs_vram.ring_newest = 0;
}
}  // namespace gowc::engine
// ==== class 35, c35 (0x4d5920 over 0x4d17c8)
extern "C" {
}
namespace gowc::engine {
const ObjClassVt g_render_level_vt = {   // @gow1 004d5648 @gow2-twin 005163c0
    level_base_dtor, level_base_destroy_self, level_base_register, render_level_update_all, obj_class_shutdown, obj_class_create, obj_class_activate, obj_class_update, obj_class_deactivate, obj_class_destroy, reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(level_base_make_def), obj_class_slot_2c, obj_class_pause_all, obj_class_resume_all, level_base_slot_38, obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44, obj_class_slot_48, obj_class_alloc, obj_class_slot_50, obj_class_free, level_base_construct_obj, reinterpret_cast<bool (*)(ObjClass*)>(level_base_can_free), level_base_can_deactivate, level_base_can_activate, level_base_find_existing,
};
// class 35's default level ends up a line level (0x4d79c0 over 0x4d5648): its objects are line servers
const ObjClassVt g_line_level_vt = {   // @gow1 004d79c0
    level_base_dtor, level_base_destroy_self, level_base_register, render_level_update_all, obj_class_shutdown, obj_class_create,
    obj_class_activate, obj_class_update, obj_class_deactivate, obj_class_destroy,
    reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(level_base_make_def), obj_class_slot_2c, obj_class_pause_all,
    obj_class_resume_all, level_base_slot_38, obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44,
    obj_class_slot_48, line_server_make, obj_class_slot_50, level_server_free, level_base_construct_obj,
    reinterpret_cast<bool (*)(ObjClass*)>(level_base_can_free), level_base_can_deactivate, level_base_can_activate,
    level_base_find_existing,
};
// @gow1 0038a4f0 @gow2-twin 00422af8  @gow1 0038a510 @gow2-twin 00422ab0  @gow1 0038b29c  @gow1 003a6cf8  @gow1 003a6d18 (the destructors are the level base's)
ObjClass* c35_make_default(ObjClass* c) {
    const u32 type = obj_type(c->hdr.id);
    return make_default_level(c, (type << 16) | type | 0x40000000, &g_line_level_vt);
}
// @gow1 0038b934  @gow1 0038b8b0 (the class set's)
void c35_set_destroy_self(ObjClass* c) {
    set_dtor(c);
    mem::free_checked(c);
}
const ObjClassVt g_c35_set_vt = GOWC_RENDER_SET_VT(set_dtor, c35_set_destroy_self, world_update_all, c35_make_default);   // @gow1 004d5920
// (class 0x23, inlined in 0x189ff8, the render server's alloc)
ObjHdr* c35_set_alloc(const ObjDef* def) {
    auto* w = static_cast<LevelSet*>(mem::alloc(sizeof(LevelSet)));
    level_set_construct(w, def, &g_c35_set_vt);
    return &w->hdr;
}
}  // namespace gowc::engine

// ==== class 24, sound (0x4d6208 over 0x4d17c8)
extern "C" {
extern gowc::u8 g_006cfe0c[0x194];
extern gowc::u8 g_0052b5c0[0x64];        // the sound mode: +0 force volumes, +4 / +8 the playback mode, +0x28 group categories
extern gowc::u8 g_006d0754[0xac];        // the pad: +0xa4 buttons down, +0xa8 held before
}
namespace gowc::engine {
// the sound settings at 0x6cfe0c (the parts class 24's constructor sets)
struct SoundSettings {
    u8 _00[8];
    be<u32> tick_result;      // 0x08 SMPD 0x1a's answer at the frame's start (0 again at its end)
    be<u32> tick_result_end;  // 0x0c ... at its end
    be<u32> category_volume[3];   // 0x10 0x400 each (0 music, 1 sound effects)
    u8 _1c[0x14];
    be<u32> faded_out;        // 0x30 the groups whose fade-in finished (SMPD 0x10); keeps the reverb
    be<u32> manager;          // 0x34 the class 24 manager
    be<s32> reverb_target;    // 0x38 8000 (class 26's listeners set it each frame)
    be<s32> reverb_current;   // 0x3c
    be<f32> group_volume[15]; // 0x40 the SCREAM groups' volumes (at start: SCREAM's own)
    be<f32> reverb_base;      // 0x7c 8000.0
    be<f32> group_applied[16];   // 0x80 the volume last handed to SCREAM
    struct { be<u32> state; be<f32> t, duration; } fades[15];   // 0xc0 state 1 fading in, 2 done, 3 out
    u8 _174[0x14];
    be<u32> tick_done;        // 0x188 the tick of the last finished frame
    be<u32> _18c;             // 0x18c
    be<u32> tick;             // 0x190 1..255
};
GOWC_SIZE(SoundSettings, 0x194);
inline SoundSettings* sound_settings() { return reinterpret_cast<SoundSettings*>(g_006cfe0c); }
// @gow1 001b28d0  each active sound object let go through the level's own slot 0x60
void sound_level_release_active(ObjClass* l) {
    for (ObjLink* n = l->active.get(); n;) {
        l->vt->can_deactivate(l, obj_from_active_link(n));
        n = n->next.get();
    }
}

// @gow1 001b5534  slot 0x60: the level's objects let go, then the base's deactivate (inlined)
bool sound_level_can_deactivate(ObjClass* c, ObjHdr* o) {
    sound_level_release_active(o ? sub_of_hdr(o) : nullptr);
    return level_base_can_deactivate(c, o);
}
const ObjClassVt g_sound_level_vt = {   // @gow1 004d6270
    level_base_dtor, level_base_destroy_self, level_base_register, level_base_update_all, obj_class_shutdown, obj_class_create, obj_class_activate, obj_class_update, obj_class_deactivate, obj_class_destroy, reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(level_base_make_def), obj_class_slot_2c, obj_class_pause_all, obj_class_resume_all, level_base_slot_38, obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44, obj_class_slot_48, sound_server_make, obj_class_slot_50, level_server_free, level_base_construct_obj, reinterpret_cast<bool (*)(ObjClass*)>(level_base_can_free), sound_level_can_deactivate, level_base_can_activate, level_base_find_existing,
};
// @gow1 0039061c @gow2-twin 0042c8f0 @gow2-twin 00428cd0  @gow1 0039063c @gow2-twin 0042c910 @gow2-twin 00428c88  @gow1 001b3830 @gow2-twin 002a78a0 (the destructors are the level base's)
ObjClass* sound_make_default(ObjClass* c) {
    const u32 type = obj_type(c->hdr.id);
    return make_default_level(c, (type << 16) | type | 0x40000000, &g_sound_level_vt);
}
// @gow1 001b27b4
void sound_tick_begin(u32 r, u32) { sound_settings()->tick_result = r; }
// @gow1 001b27c0
void sound_tick_end(u32 r, u32) {
    SoundSettings* g = sound_settings();
    g->tick_result = 0;
    g->tick_result_end = r;
}

// each sound group's fade time (seconds; 0x4781b0)
constexpr f32 kGroupFadeTime[15] = {0.5f, 0.5f, 0.03f, 0.5f, 0.5f, 0.5f, 0.5f, 0.03f,
                                    0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f};

// @gow1 001b40fc  the groups of `mask` fade in (in != 0), or every other group fades out (in == 0); groups
// whose fade-in had finished start over at once (SMPD 0x10 told, their "faded" bits cleared)
void sound_groups_fade(s32 in, u32 mask) {
    if (in == 0) mask = ~mask;
    SoundSettings* g = sound_settings();
    u32 restarted = 0;
    for (u32 i = 0; i < 15; ++i) {
        const u32 bit = 1u << i;
        const f32 t = kGroupFadeTime[i];
        auto& f = g->fades[i];
        if (mask & bit) {
            if (u32(f.state) - 1 > 1) {   // not fading in or done
                f.duration = t;
                f.state = 1;
            }
        } else if (u32(f.state) == 1) {
            f.state = 3;
        } else if (u32(f.state) == 2) {
            restarted |= bit;
            f.t = t;
            f.state = 3;
            f.duration = t;
        }
    }
    if (restarted == 0) return;
    snd::plugin_call5(0x534d5044, 0x10, 0, restarted, 0, 0, 0);
    g->faded_out = u32(g->faded_out) & ~restarted;
}

// @gow1 001b3054  SCREAM's playback mode, when it changes
void sound_set_playback_mode(s32 mode) {
    if (s32(*reinterpret_cast<be<s32>*>(g_0052b5c0 + 4)) == mode) return;
    snd::set_playback_mode(mode);
    *reinterpret_cast<be<u16>*>(g_0052b5c0 + 8) = u16(mode);
    *reinterpret_cast<be<s32>*>(g_0052b5c0 + 4) = mode;
}

// @gow1 001b5124  class 24's update_all: the banks, SMPD's frame, the groups' fades and volumes, the reverb,
// the default level, the playback mode
void sound_set_update_all(ObjClass* c) {
    SoundSettings* g = sound_settings();
    constexpr u32 kSmpd = 0x534d5044;   // 'SMPD'
    g->_18c = 0;
    sound_banks_service();
    u32 tick = u32(g->tick) + 1;
    g->tick = tick;
    if (tick > 0xff) {
        tick = 1;
        g->tick = 1;
    }
    sound_tick_begin(u32(snd::plugin_call5(kSmpd, 0x1a, tick, 0, 0, 0, 0)), 0);
    snd::plugin_call5(kSmpd, 2, u32(render::g_video.frame), 0, 0, 0, 0);
    auto& force = *reinterpret_cast<be<u32>*>(g_0052b5c0);
    const auto* category = reinterpret_cast<const be<u32>*>(g_0052b5c0 + 0x28);
    const f32 step = 1.0f / 60.0f;   // (0x3c888889)
    u32 done = 0;
    for (s32 i = 0; i < 15; ++i) {
        auto& f = g->fades[i];
        bool changed = false;
        const u32 st = f.state;
        if (st == 1) {
            const f32 t = f32(f.t) + step;
            f.t = t;
            changed = true;
            if (!(f32(f.duration) >= t)) {
                done |= st << i;
                f.state = 2;
            }
        } else if (st == 3) {
            const f32 t = f32(f.t) - step;
            f.t = t;
            changed = true;
            if (t <= 0.0f) f.state = 0;
        }
        const f32 want = g->group_volume[i];
        if (f32(g->group_applied[i]) == want && u32(force) == 0 && !changed) continue;
        g->group_applied[i] = want;
        const s32 v = s32(want);
        const f32 k = 1.0f - f32(f.t) / f32(f.duration);
        const s32 scaled = (v * s32(u32(g->category_volume[u32(category[i])]))) >> 10;
        snd::set_group_volume(i, s32(f32(scaled) * k));
    }
    if (done != 0) {
        snd::plugin_call5(kSmpd, 0x10, 1, done, 0, 0, 0);
        g->faded_out = u32(g->faded_out) | done;
    }
    force = 0;
    if (u32(g->faded_out) == 0 && s32(g->reverb_current) != s32(g->reverb_target))
        sound::set_reverb_level(s32(g->reverb_target));
    ObjClass* base = base_level(c);
    base->vt->update_all(base);
    const s16 mode = s16(u16(*reinterpret_cast<be<u16>*>(g_0052b5c0 + 8)));
    if (s32(mode) != s32(*reinterpret_cast<be<s32>*>(g_0052b5c0 + 4))) sound_set_playback_mode(mode);
    const u32 t = g->tick;
    g->tick_done = t;
    sound_tick_end(u32(snd::plugin_call5(kSmpd, 0x1a, t, 0, 0, 0, 0)), 0);
    const u32 pressed = u32(*reinterpret_cast<be<u32>*>(g_006d0754 + 0xa4)) & ~u32(*reinterpret_cast<be<u32>*>(g_006d0754 + 0xa8));
    if ((pressed & 0x100) || (pressed & 0x800)) snd::plugin_call5(kSmpd, 0x12, 0, 0, 0, 0, 0);
}

// @gow1 001b56d0 @gow1 001b5e08 @gow2-twin 002a9a44 @gow2-twin 002aa0b0  the sound set's destructor: its own table
// stored, the SCREAM system stopped, then the class set's (the 0x34 / 0x28 frees and the base table)
void sound_set_dtor(ObjClass* c) {
    snd::stop_sound_system();
    set_dtor(c);
}
// @gow1 001b634c @gow2-twin 002a9f60  the same, then freed
void sound_set_destroy_self(ObjClass* c) {
    sound_set_dtor(c);
    mem::free_checked(c);
}
// The two sound sets (this one and class 26's below) do not pause with the world: their pause_all / resume_all
// slots are empty functions on the PS3 (0x1b2a18 / 0x1b2a1c; class 26: 0x1aef48 / 0x1aef4c), not the other
// sets' world_pause_all. With those, class 26's servers (still "new") were paused with the game, no emitter was
// updated while a menu was up, and the sounds the menus ask for on the game's own emitter (Power Up cursor and
// power-up sounds, the pop-ups) never got a volume and never started (issue #15)
const ObjClassVt g_sound_set_vt = [] {   // @gow1 004d6208 @gow2-twin 00516d78
    ObjClassVt vt = GOWC_LEVEL_SET_VT(sound_set_dtor, sound_set_destroy_self, sound_set_update_all, sound_make_default);
    vt.pause_all = obj_class_slot_2c;    // 0x30 0x1b2a18 (empty)
    vt.resume_all = obj_class_slot_2c;   // 0x34 0x1b2a1c (empty)
    return vt;
}();
// @gow1 001b2cc0 @gow1 001b3d68  (class 24 in 0x1bbf84)
void sound_set_construct(void* obj, const ObjDef* def) {
    auto* w = static_cast<LevelSet*>(obj);
    level_set_construct(w, def, &g_sound_set_vt);
    auto* g = reinterpret_cast<SoundSettings*>(g_006cfe0c);
    g->manager = addr_of(w);
    for (s32 range : {1, 2, 3, 7, 8, 0xe}) snd::set_voice_range(range, 0x18, 0x2f);
    g->reverb_current = 0;
    g->reverb_target = 8000;
    g->category_volume[2] = 0x400;
    g->category_volume[0] = 0x400;
    g->category_volume[1] = 0x400;
    for (s32 i = 0; i < 15; ++i) {
        g->group_volume[i] = f32(snd::get_group_volume(i));
        g->fades[i].duration = 0.0f;
        g->fades[i].state = 0u;
        g->fades[i].t = 0.0f;
    }
    g->reverb_base = 8000.0f;
    for (auto& f : g->group_applied) f = 0.0f;
}
}  // namespace gowc::engine

// ==== class 26, c26 (0x4d60b0 over 0x4d17c8)
namespace gowc::engine { void c26_levels_follow(void* level, void* node); }  // engine/c26_follow_b.cpp
extern "C" {
extern gowc::u8 g_006cfd4c[0xc0];
// class 26's level objects (vtable 0x4d6190, over the pooled manager 0x4d4380)
extern gowc::be<gowc::u32> g_006d03ec;              // sound changes held (nonzero)
extern gowc::be<gowc::f32> g_0052b750;              // the frame's scaled step
extern gowc::u8 g_0052b59c[0xc8];                   // the sound tuning values (reverb presets)
extern gowc::be<gowc::f32> g_0052b74c;   // the frame time (seconds)
extern gowc::be<gowc::f32> g_0052b754;   // a second time scale (1)
extern gowc::be<gowc::f32> g_0052b758;   // the game's time scale
}
namespace gowc::engine {
// the class 26 state at 0x6cfd4c
struct C26State {
    struct { be<u32> a, b; } pairs[16];   // 0x00
    be<f32> reverb_sum;                   // 0x80 the reverb zones' weighted levels this frame
    be<f32> reverb_weight;                // 0x84 ... and their weights
    ObjLink nodes;                        // 0x88 a ring of C26Node
    be<u32> override_reverb;              // 0x90 /System/Sound: keep the base reverb
    be<f32> doppler;                      // 0x94
    be<f32> directionality;               // 0x98
    be<f32> slowmo_scale;                 // 0x9c pitch units per octave of time scale (1)
    be<f32> slowmo_max_slew;              // 0xa0 pitch change per second at most
    be<s32> slowmo_pitch;                 // 0xa4 the current pitch offset (truncated)
    be<u32> node_count;                   // 0xa8
    be<f32> slowmo_pitch_f;               // 0xac
    be<u32> default_node;                 // 0xb0
};
struct C26Node {
    ObjLink link;      // 0x00
    be<u32> _08;       // 0x08 0x400
    be<u32> owner;     // 0x0c
    Mat4 m[3];         // 0x10 identity
};
GOWC_SIZE(C26Node, 0xd0);

// c26_node_construct (0x1b1e50) moved to src/engine/engine/c26_node.cpp (GOW2's game_init makes its root node)
void c26_node_construct(C26Node* n, u32 owner);

// @gow1 001b1f64  a node in the ring; with an owner, also handed to the owner's current level (0x1aedc4)
C26Node* c26_node_make(LevelSet* set, u32 owner) {
    auto* n = static_cast<C26Node*>(mem::heap_alloc(mem::heap_current(), 0xd0, 0x10));
    c26_node_construct(n, owner);
    auto* g = reinterpret_cast<C26State*>(g_006cfd4c);
    ObjLink* last = g->nodes.prev.get();
    n->link.next = &g->nodes;
    g->nodes.prev = &n->link;
    n->link.prev = last;
    last->next = &n->link;
    if (owner) {   // the set's current level in its current bank
        const u8* s = reinterpret_cast<const u8*>(set);
        const u32 bank = *reinterpret_cast<const be<u32>*>(s + 0x44);
        const u32 slots = *ptr<be<u32>>(u32(*reinterpret_cast<const be<u32>*>(s + 0x24)) + bank * 0xc);
        const u32 l = *ptr<be<u32>>(slots + u32(*reinterpret_cast<const be<u32>*>(s + 0xd4)) * 4);
        engine::c26_levels_follow(l ? ptr<u8>(l - 4) : nullptr, n);
    }
    g->node_count = u32(g->node_count) + 1;
    return n;
}
void c26_obj_wake_ring(ObjHdr* o);

// ---- class 26's objects (0xd8 bytes, from the server's pool): a Node with a ring of attached objects
struct C26Obj : Node {
    bep<ObjClass> server;   // 0x70
    ObjLink ring;           // 0x74 attached objects (their link at +0x10)
    bep<void> node;         // 0x7c the C26Node it follows (null: none)
    be<u32> _80;            // 0x80
    be<u32> _84;            // 0x84
    be<u32> _88;            // 0x88
    be<u32> d_10[4];        // 0x8c def +0x10..+0x1c
    be<u32> d_20[8];        // 0x9c def +0x20..+0x3c
    be<u32> d_40;           // 0xbc
    u8 all_nodes;           // 0xc0 def +0x44: follow every node of the ring (else none)
    u8 d_45;                // 0xc1
    be<u16> flags;          // 0xc2 def +0x46; bit 1: register the name in the current frame
    be<u32> d_48;           // 0xc4
    be<u32> d_4c;           // 0xc8
    be<u16> _cc;            // 0xcc
    u8 _ce, _cf;            // 0xce
    be<u32> name_hash;      // 0xd0 the frame registration (0: none)
    u8 _d4[4];
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(C26Obj, ring, 0x74);
GOWC_OFFSET(C26Obj, d_10, 0x8c);
GOWC_OFFSET(C26Obj, all_nodes, 0xc0);
GOWC_OFFSET(C26Obj, name_hash, 0xd0);
#pragma clang diagnostic pop
GOWC_SIZE(C26Obj, 0xd8);

namespace {
ObjHdr* hdr_of_ring_link(ObjLink* l) { return reinterpret_cast<ObjHdr*>(reinterpret_cast<u8*>(l) - 0x10); }
}

// @gow1 001af580 @gow1 001afbbc  (the definition's name at +0x50)
void c26_obj_construct(C26Obj* o, const ObjDef* def, ObjClass* server) {
    node_init(o, def);
    o->server = server;
    o->ring.prev = &o->ring;
    o->ring.next = &o->ring;
    const auto* d = reinterpret_cast<const u8*>(def);
    const auto* w = reinterpret_cast<const be<u32>*>(d);
    for (int i = 0; i < 8; ++i) o->d_20[i] = u32(w[8 + i]);
    o->d_40 = u32(w[0x10]);
    o->all_nodes = d[0x44];
    o->d_45 = d[0x45];
    o->flags = u16(*reinterpret_cast<const be<u16>*>(d + 0x46));
    o->d_48 = u32(w[0x12]);
    o->d_4c = u32(w[0x13]);
    o->_cc = 0;
    o->_ce = 0;
    o->_cf = 0;
    for (int i = 0; i < 4; ++i) o->d_10[i] = u32(w[4 + i]);
    o->name_hash = 0;
    const char* name = reinterpret_cast<const char*>(d + 0x50);
    if (name[0] && (u16(o->flags) & 2) && !find_named(name))
        o->name_hash = frame_register(current_frame(), name, addr_of(o));
}

// @gow1 001af700  slot 0x4c
ObjHdr* c26_obj_alloc(ObjClass* c, const ObjDef* def) {
    auto* o = static_cast<C26Obj*>(mem::pool_alloc(static_cast<PooledServer*>(c)->pool.get()));
    c26_obj_construct(o, def, c);
    return o;
}

// @gow1 001aebb0
void c26_obj_follow(C26Obj* o, void* node) {
    o->node = node;
    o->_88 = 0x400;
    o->_84 = 0;
}

// @gow1 001aeeb0  no node, or (all_nodes) each node of the ring in turn: the last one stays
void c26_obj_bind(C26Obj* o) {
    if (!o->all_nodes) {
        c26_obj_follow(o, nullptr);
        return;
    }
    ObjLink* head = &reinterpret_cast<C26State*>(g_006cfd4c)->nodes;
    for (ObjLink* n = head->next.get(); n != head; n = n->next.get()) c26_obj_follow(o, n);
}

// @gow1 001b07ec  slot 0x58
bool c26_obj_construct_slot(ObjClass* c, ObjHdr* o, const ObjDef*) {
    c26_obj_bind(static_cast<C26Obj*>(o));
    o->slot = u16(u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(c) + 0x20)));
    return true;
}

// @gow1 001ae8d4  deactivates each active object of the ring
void c26_obj_sleep_ring(C26Obj* o) {
    ObjLink* head = &o->ring;
    for (ObjLink* n = head->next.get(); n != head; n = n->next.get()) {
        ObjHdr* h = hdr_of_ring_link(n);
        if (u16(h->state) & kObjStateActive) {
            ObjClass* m = obj_class_of(h);
            m->vt->deactivate(m, h);
        }
    }
}

// @gow1 001aecd0  slot 0x60
bool c26_obj_can_deactivate(ObjClass*, ObjHdr* o) {
    c26_obj_sleep_ring(static_cast<C26Obj*>(o));
    return true;
}

// @gow1 001aeca8  slot 0x64
bool c26_obj_can_activate(ObjClass*, ObjHdr* o) {
    c26_obj_wake_ring(o);
    return true;
}

// @gow1 001b0bb4  unlinks every attached object and marks it for destruction (an inactive one is destroyed now)
void c26_obj_drop_ring(C26Obj* o) {
    ObjLink* head = &o->ring;
    while (head->next.get() != head) {
        ObjLink* n = head->next.get();
        n->prev->next = n->next;
        n->next->prev = n->prev;
        n->next = nullptr;
        n->prev = nullptr;
        ObjHdr* h = hdr_of_ring_link(n);
        const u16 state = h->state;
        h->state = u16(state | kObjStateKill | kObjStateDestroy);
        if ((state & kObjStateActive) == 0) {
            ObjClass* m = obj_class_of(h);
            m->vt->destroy(m, h);
        }
    }
}

// Sets the follow mode (+0xc0, the actors use 3). Going from or to 0 drops the ring and rebinds;
// one nonzero value to another only stores it.
// @gow1 001b0c94
void c26_obj_set_follow(Obj* obj, u32 mode) {
    auto* o = static_cast<C26Obj*>(obj);
    const u32 cur = o->all_nodes;
    if (cur == mode) return;
    if (cur != 0 && mode != 0) {
        o->all_nodes = u8(mode);
        return;
    }
    c26_obj_drop_ring(o);
    o->all_nodes = u8(mode);
    c26_obj_bind(o);
}

// @gow1 001b0f00  an instance going back to the cache: its attached objects dropped, +0xcc..+0xcf cleared
void c26_obj_release(Obj* obj) {
    auto* o = static_cast<C26Obj*>(obj);
    c26_obj_drop_ring(o);
    o->_cf = 0;
    o->_cc = 0;
}

// @gow1 001b0f38 @gow2-open 002a3c9c @gow1 001b101c @gow2-open 002a4dc8
void c26_obj_destruct(C26Obj* o) {
    if (u32(o->name_hash)) frame_remove_hash(current_frame(), o->name_hash);
    c26_obj_drop_ring(o);
    obj_detach(o);
}

// @gow1 001af4f0  instance_reset: the first time, the animation channel of the object's node gets its
// values (+0x9c, type 9)
void c26_obj_bind_channel(Obj* obj) {
    auto* o = static_cast<C26Obj*>(obj);
    if (u16(o->flags) & 0x800) return;
    u8* ch = node_find_channel(o);
    if (!ch) return;
    o->flags = u16(u16(o->flags) | 0x800);
    **reinterpret_cast<bep<bep<be<u32>>>*>(ch + 0x60) = o->d_20;
    **reinterpret_cast<bep<be<u32>>*>(ch + 0x64) = 9;
}

// @gow1 001b0fd0  slot 0x54
void c26_obj_free(ObjClass* c, ObjHdr* o) {
    c26_obj_destruct(static_cast<C26Obj*>(o));
    mem::pool_free(static_cast<PooledServer*>(c)->pool.get(), o);
}

ObjHdr* c26_record_load(ObjClass*, void* rec, void* payload);   // 0x1af908 c26_record.cpp

void c26_server_update_all(ObjClass* c);   // 0x1b0af4 (below)
// c26_server_dtor (0x1b1b68) moved to src/engine/engine/level_slots.cpp (GOW2 shares it)
void c26_server_dtor(ObjClass* c);
// c26_server_destroy_self (0x1b1d20) moved to src/engine/engine/level_slots.cpp (GOW2 shares it)
void c26_server_destroy_self(ObjClass* c);
const ObjClassVt g_c26_server_vt = {   // @gow1 004d6190 @gow2-twin 00516ed0
    c26_server_dtor, c26_server_destroy_self, pooled_register, c26_server_update_all, obj_class_shutdown, obj_class_create, obj_class_activate,
    obj_class_update, obj_class_deactivate, obj_class_destroy,
    reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(c26_record_load), obj_class_slot_2c, obj_class_pause_all,
    obj_class_resume_all, obj_class_slot_38, obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44, obj_class_slot_48,
    c26_obj_alloc, obj_class_slot_50, c26_obj_free, c26_obj_construct_slot, obj_class_can_free,
    c26_obj_can_deactivate, c26_obj_can_activate,
    obj_class_find_existing,
};

// class 26's level object (0x50 bytes): its 0xd8-byte objects from the world's shared class 26 pool
struct C26Server : PooledServer {
    bep<ObjClass> level;   // 0x4c class 24's current level when it was made
};
GOWC_SIZE(C26Server, 0x50);

LevelLinkRing* c26_servers(ObjClass* l) { return reinterpret_cast<LevelLinkRing*>(reinterpret_cast<u8*>(l) + 0x3c); }

// @gow1 001b1284  slot 0x4c: added at the end of the default level's ring of its servers
// (@gow1 001b10b4 @gow1 001b0924 the constructor)
ObjHdr* c26_server_make(ObjClass* c, const ObjDef* def) {
    auto* s = static_cast<C26Server*>(mem::alloc(sizeof(C26Server)));
    pooled_server_init(s, def, &g_c26_server_vt, 0);
    s->pool = world_shared_pool(26, 0xd8, 0, 0x10, 0x10);
    LevelSet* c24 = lset(g_006cffd0[24]);
    s->level = c24->levels[s32(c24->top)];
    LevelLinkRing* head = c26_servers(c);
    auto* n = static_cast<LevelLinkRing*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
    n->prev = nullptr;
    n->object = s;
    LevelLinkRing* last = head->prev;
    n->next = head;
    head->prev = n;
    n->prev = last;
    last->next = n;
    return &s->hdr;
}

// @gow1 001ae804  each object on a class-26 object's ring at +0x74 (link at +0x10 of the child)
void c26_obj_wake_ring(ObjHdr* o) {
    auto* head = reinterpret_cast<ObjLink*>(reinterpret_cast<u8*>(o) + 0x74);
    for (ObjLink* n = head->next.get(); n && n != head; n = n->next.get()) {
        ObjHdr* h = reinterpret_cast<ObjHdr*>(reinterpret_cast<u8*>(n) - 0x10);
        if ((u16(h->state) & kObjStateActive) == 0) {
            ObjClass* m = obj_class_of(h);
            m->vt->activate(m, h);
        }
    }
}

// a sound on a class 26 object's ring (its ObjHdr; 0x18 the play state, 0x1a flags, 0x20 SCREAM's handle)
namespace {
u8* ring_sound(ObjLink* n) { return n ? reinterpret_cast<u8*>(n) - 0x10 : nullptr; }
be<u16>& ring_sound_flags(u8* h) { return *reinterpret_cast<be<u16>*>(h + 0x1a); }
}

// @gow1 001b2b60  SMPD 0x18 (handle, 1): the sound paused (flag 0x1000 on)
void c26_sound_pause(u8* h) {
    ring_sound_flags(h) = u16(u16(ring_sound_flags(h)) | 0x1000);
    snd::plugin_call5(0x534d5044, 0x18, u32(s32(*reinterpret_cast<be<s32>*>(h + 0x20))), 1, 0, 0, 0);
}

// @gow1 001b2b00  SMPD 0x18 (handle, 0): the sound goes on (flag 0x1000 off)
void c26_sound_resume(u8* h) {
    ring_sound_flags(h) = u16(u16(ring_sound_flags(h)) & 0xefffu);
    snd::plugin_call5(0x534d5044, 0x18, u32(s32(*reinterpret_cast<be<s32>*>(h + 0x20))), 0, 0, 0, 0);
}

// @gow1 001aeaec @gow2-twin 002a3648  1: the object's sounds are paused (its pause count +0xcf above 0)
u8 c26_obj_paused(C26Obj* o) { return s8(o->_cf) > 0 ? 1 : 0; }

// @gow1 001aebf8  send 0 / 1's volume (0..0x400) in the halves of +0xa0
void c26_obj_set_send(C26Obj* o, s32 volume, u32 send) {
    const u32 shift = send << 4;
    o->d_20[1] = (u32(o->d_20[1]) & (0xffff0000u >> shift)) | (u32(volume) << shift);
}

// @gow1 001b063c  one more pause: the first pauses every sound of the ring
void c26_obj_pause(C26Obj* o) {
    o->_cf = u8(o->_cf + 1);
    if (s8(o->_cf) != 1) return;
    ObjLink* head = &o->ring;
    for (ObjLink* n = head->next.get(); n != head; n = n->next.get()) c26_sound_pause(ring_sound(n));
}

// @gow1 001b05b4  one pause fewer: the last lets every sound of the ring go on
void c26_obj_resume(C26Obj* o) {
    o->_cf = u8(o->_cf - 1);
    if (s8(o->_cf) != 0) return;
    ObjLink* head = &o->ring;
    for (ObjLink* n = head->next.get(); n != head; n = n->next.get()) c26_sound_resume(ring_sound(n));
}

// @gow1 001b04a0  every sound of the ring told to stop (play state 3 unless idle 0 / 4), flag 0x2000 off
void c26_obj_stop(C26Obj* o) {
    ObjLink* head = &o->ring;
    for (ObjLink* n = head->next.get(); n != head; n = n->next.get()) {
        u8* h = ring_sound(n);
        const s8 st = s8(h[0x18]);
        if (st != 4 && st != 0) h[0x18] = 3;
        ring_sound_flags(h) = u16(u16(ring_sound_flags(h)) & ~0x2000u);
    }
}

// @gow1 001aed78
void c26_level_wake_active(ObjClass* l) {
    for (ObjLink* n = l->active.get(); n; n = n->next.get()) c26_obj_wake_ring(obj_from_active_link(n));
}

// @gow1 001aee28
bool c26_level_can_activate(ObjClass*, ObjHdr* o) {
    c26_level_wake_active(sub_of_hdr(o));
    return true;
}

void c26_obj_kill_all(C26Obj* o);   // 0x1af178 (below)

// @gow1 001af258  each active object's voices killed and its ring deactivated
void c26_level_sleep_active(ObjClass* l) {
    for (ObjLink* n = l->active.get(); n;) {
        auto* o = static_cast<C26Obj*>(obj_from_active_link(n));
        c26_obj_kill_all(o);
        c26_obj_sleep_ring(o);
        n = n->next.get();
    }
}

// @gow1 001af2b8 @gow2-open 002a6f00 @gow2-open 002a6fb4  slot 0x60
bool c26_level_can_deactivate(ObjClass*, ObjHdr* o) {
    c26_level_sleep_active(o ? sub_of_hdr(o) : nullptr);
    return true;
}

// @gow1 001b0834  slot 0x54: the object's node taken off the class's ring (+0x3c) and given back to
// pool_12, then the object destroys itself
void c26_level_free(ObjClass* c, ObjHdr* o) {
    ObjClass* obj = o ? sub_of_hdr(o) : nullptr;
    auto* head = reinterpret_cast<LevelLinkRing*>(reinterpret_cast<u8*>(c) + 0x3c);
    LevelLinkRing* n = head->next;
    while (n != head && n->object.get() != obj) n = n->next;
    if (n != head) {   // (the PS3 unlinks a null node when it is not there)
        LevelLinkRing* prev = n->prev;
        prev->next = n->next;
        n->next->prev = prev;
        n->next = nullptr;
        n->prev = nullptr;
        mem::pool_free(mem::g_heaps.pool_12.get(), n);
    }
    if (obj) obj->vt->destroy_self(obj);
}

const ObjClassVt g_c26_level_vt = {   // @gow1 004d6118
    level_base_dtor, level_base_destroy_self, level_base_register, level_base_update_all, obj_class_shutdown, obj_class_create, obj_class_activate, obj_class_update, obj_class_deactivate, obj_class_destroy, reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(level_base_make_def), obj_class_slot_2c, obj_class_pause_all, obj_class_resume_all, level_base_slot_38, obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44, obj_class_slot_48, c26_server_make, obj_class_slot_50, c26_level_free, level_base_construct_obj, reinterpret_cast<bool (*)(ObjClass*)>(level_base_can_free), c26_level_can_deactivate, c26_level_can_activate, level_base_find_existing,
};
// @gow1 003904d8  @gow1 00390574  @gow1 001aff98 (the destructors are the level base's)
ObjClass* c26_make_default(ObjClass* c) {
    const u32 type = obj_type(c->hdr.id);
    // (0x44 bytes: +0x3c the ring of its servers)
    ObjClass* l = make_default_level(c, (type << 16) | type | 0x40000000, &g_c26_level_vt, 0x44);
    LevelLinkRing* head = c26_servers(l);
    head->prev = head;
    head->next = head;
    return l;
}
// ---- class 26's emitters' frame: the sound to play, its volume / pan by the listener node, and the
// voices (class 24's 0x38-byte objects on the emitter's ring) brought up to date


namespace {
SoundVoice* voice_of(ObjLink* l) {
    return l ? reinterpret_cast<SoundVoice*>(reinterpret_cast<u8*>(l) - 0x10) : nullptr;
}
// the emitter's sound defs: 1-based, over d_10 / d_20 (+0x88 + 4 i)
u32 c26_sound(C26Obj* o, s32 i) { return *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(o) + 0x88 + i * 4); }
be<f32>& c26_weight(C26Obj* o) { return *reinterpret_cast<be<f32>*>(&o->_80); }
void set_field(be<s16>& f, s32 v, be<u32>& dirty, u32 bit) {
    if (s32(s16(f)) == v) return;
    f = s16(v);
    dirty = u32(dirty) | bit;
}
}  // namespace

// @gow1 001aee60  a reverb zone's level (relative to the base) into the frame's weighted sum
void c26_reverb_add(s32 level, f32 weight) {
    auto* g = reinterpret_cast<C26State*>(g_006cfd4c);
    const s32 base = s32(f32(sound_settings()->reverb_base));
    g->reverb_weight = weight + f32(g->reverb_weight);
    g->reverb_sum = std::fmaf(f32(level - base), weight, f32(g->reverb_sum));
}

// sound_handle_alive (0x1b2754), SoundRef, sound_is_ref (0x1b2804) and sound_ref_resolve
// (0x1b328c) moved to src/engine/engine/sound_ref.h/.cpp

// @gow1 001b3424  a voice takes its sound's handle (a reference resolved first; none found: left alone)
void sound_voice_start(SoundVoice* v, const ObjDef* sound) {
    auto* s = const_cast<SoundRef*>(reinterpret_cast<const SoundRef*>(sound));
    if (sound_is_ref(s) && !sound_ref_resolve(s)) return;
    sound_voice_set_handle(v, u32(s->handle));
}

// @gow1 001b2c08  the voice's SMPD voice stopped at once (SMPD 0xc) and forgotten
void sound_voice_kill(SoundVoice* v) {
    if (u32(v->voice) == 0) return;
    snd::plugin_call5(0x534d5044, 0xc, u32(v->voice), 1, 0, 0, 0);
    v->play_state = 0;
    v->voice = 0;
}

// @gow1 001af178  every voice of the ring killed; a busy one, or one whose voice is -1, first asks SMPD for
// its tick (0x1a, 0x22b), and one still at -1 after that is left
void c26_obj_kill_all(C26Obj* o) {
    for (ObjLink* l = o->ring.next.get(); l != &o->ring; l = l->next.get()) {
        SoundVoice* v = voice_of(l);
        if (v->busy != 0 || u32(v->voice) == 0xffffffffu) {
            snd::plugin_call5(0x534d5044, 0x1a, 0x22b, 0, 0, 0, 0);
            if (u32(v->voice) == 0xffffffffu) continue;
        }
        sound_voice_kill(v);
    }
}

// @gow1 001ae9a4  every voice of the ring stops looping (one with handle bit 4 also goes to state 3)
void c26_obj_stop_all(C26Obj* o) {
    for (ObjLink* l = o->ring.next.get(); l != &o->ring; l = l->next.get()) {
        SoundVoice* v = voice_of(l);
        if (u32(v->handle) & 0x10) {
            const s8 st = s8(v->play_state);
            if (st != 4 && st != 0) v->play_state = 3;
            v->vflags = u16(v->vflags) & ~0x2000;
        }
        v->vflags = u16(v->vflags) & ~0x2000;
    }
}

// @gow1 001aeac0  the emitter's mode (+0x9c); setting the same nonzero mode again also clears +0xcc
void c26_obj_set_mode(C26Obj* o, s32 mode) {
    if (s32(u32(o->d_20[0])) == mode && mode != 0) {
        o->d_20[0] = u32(mode);
        o->_cc = 0;
        return;
    }
    o->d_20[0] = u32(mode);
}

// @gow1 001aea30  every voice of the ring playing `sound` (by its handle) stops looping (and goes to state 3
// unless done)
void c26_obj_stop_sound(C26Obj* o, const ObjDef* sound) {
    const u32 h = reinterpret_cast<const SoundRef*>(sound)->handle;
    for (ObjLink* l = o->ring.next.get(); l != &o->ring; l = l->next.get()) {
        SoundVoice* v = voice_of(l);
        if (u32(v->handle) != h) continue;
        const s8 st = s8(v->play_state);
        if (st != 4 && st != 0) v->play_state = 3;
        v->vflags = u16(v->vflags) & ~0x2000;
    }
}

// @gow1 001aef8c  the same, by the sound's name
void c26_obj_stop_named(C26Obj* o, const char* name) {
    if (auto* s = static_cast<const ObjDef*>(find_named(name))) c26_obj_stop_sound(o, s);
}

// 0x1b34fc sound_loops moved to src/engine/engine/sound_ref.cpp (GOW2 calls it)

// @gow1 001af2f0  a voice of `sound` from class 24's level, on the ring and started (0: stop them all)
void c26_obj_play(C26Obj* o, u32 sound) {
    if (sound == 0) {
        c26_obj_stop_all(o);
        return;
    }
    ObjClass* level = static_cast<C26Server*>(o->server.get())->level.get();
    ObjHdr* h = level->vt->create(level, ptr<ObjDef>(sound));
    if (!h) return;
    level->vt->activate(level, h);
    auto* v = reinterpret_cast<SoundVoice*>(h);
    ObjLink* last = o->ring.prev.get();
    o->ring.prev = &v->link;
    v->link.next = &o->ring;
    v->link.prev = last;
    last->next = &v->link;
    sound_voice_start(v, ptr<ObjDef>(sound));
    const u16 f = o->flags;
    if (f & 4) v->vflags = u16(v->vflags) | 0x4000;
    if (f & 0x20) v->vflags = u16(v->vflags) | 0x2000;
    if (f & 0x40) v->vflags = u16(v->vflags) | 0x800;
    o->_ce = u8(o->_ce + 1);
}

// @gow1 001af494 @gow2-open 002a3bb0  the sound found by name (if any) played (c26_obj_play)
void c26_obj_play_named(C26Obj* o, const char* name) {
    if (void* s = find_named(name)) c26_obj_play(o, addr_of(s));
}

// @gow1 0011f738 @gow2-twin 00210758  a channel's rate: its first busy entry's (+0x10), else 1
f32 anim_channel_rate(u8* channel) {
    if (u8* e = anim_first_busy(channel)) return f32(*reinterpret_cast<be<f32>*>(e + 0x10));
    return 1.0f;
}

// @gow1 00116e14  (the animation's current track: 0x11f738)
f32 anim_track_rate(u8* anim) {
    const u32 t = *reinterpret_cast<be<u32>*>(anim + 0x20);
    return anim_channel_rate(t ? ptr<u8>(t - 4) : nullptr);
}

// anim_first_busy (@gow1 0011f638, GOW2 0x210658, same code) moved to src/engine/engine/object.cpp

// @gow1 001aefe8  the owner's animation decides: flag 0x10 plays while it runs (fx = its rate), 0x4000 stops
// it when going backwards, 0x8000 plays it only while going forwards
bool c26_obj_anim_says_stop(C26Obj* o) {
    Instance* owner = o->owner.get();
    if (!owner) return false;
    void* l = owner->children[child_slot(3)].get();
    if (!l) return false;
    auto* anim = reinterpret_cast<u8*>(obj_from_link(l));
    if (!anim) return false;
    u16 f = o->flags;
    f32 dt = f32(*reinterpret_cast<be<f32>*>(anim + 0x3c)) * f32(g_0052b750);
    if (f & 0x10) {
        if (dt == 0.0f) return true;
        const f32 r = std::fabs(anim_track_rate(anim) / 10.0f);
        s32 fx = 0x7fff;
        if (!(r < 1.0f)) fx = s32(r * 32767.0f);
        f = o->flags;
        o->d_20[3] = u32(fx);
    } else {
        const u32 t = *reinterpret_cast<be<u32>*>(anim + 0x20);
        if (t && t - 4) {
            if (u8* e = anim_first_busy(ptr<u8>(t - 4))) {
                dt = class3_eval_dt(e);
                f = o->flags;
            } else {
                f = o->flags;
            }
        }
    }
    if ((f & 0x4000) && dt < 0.0f) return true;
    if (s16(f) < 0) return dt > 0.0f;
    return false;
}

// @gow1 0038fbd0  an emitter's frame (class 26's update_all for each live object)
void c26_obj_update(C26Obj* o) {
    if (!node_joint_visible(o)) return;
    u16 flags = o->flags;
    u32 want = o->d_20[0];
    if (flags & 0xc010) {
        if (c26_obj_anim_says_stop(o)) want = 0;
        flags = o->flags;
    }
    const s16 cc = s16(u16(o->_cc));
    const u32 playing = cc ? c26_sound(o, cc) : 0;
    const u32 next = want ? c26_sound(o, s32(want)) : 0;
    if (flags & 0x800) o->d_20[0] = *reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(o->def.get()) + 0x20);
    if (u32(g_006d03ec) == 0 && playing != next) {
        o->_cc = u16(want);
        c26_obj_play(o, next);
    }
    const s32 old_level = s32(u32(o->_84));
    const f32 old_weight = c26_weight(o);
    o->_ce = 0;
    const s32 old_scale = s32(u32(o->_88));
    o->_84 = 0;
    o->_80 = 0;
    o->_88 = 0x400;
    if (o->ring.next.get() == &o->ring) return;
    const u8 mode = o->all_nodes;
    const u32 a0 = o->d_20[1], a1 = o->d_20[2];
    s32 vol_a = s32(a0 & 0xffff), vol_b = s32(a0 >> 16);
    s32 pan_a = s32(a1 & 0xffff), pan_b = s32(a1 >> 16);
    if (u32(mode - 1) <= 2) {
        Mat4 w;
        node_get_world(o, &w);
        auto* n = static_cast<C26Node*>(o->node.get());
        const f32 x = w.m[12], y = w.m[13], z = w.m[14], ww = w.m[15];
        const Mat4& at = n->m[1];
        const f32 inner = f32(*reinterpret_cast<be<f32>*>(&o->d_48)) * 16.0f;
        const f32 dy = y - f32(at.m[13]);
        const f32 dx = x - f32(at.m[12]);
        const f32 dz = z - f32(at.m[14]);
        const f32 extra = *reinterpret_cast<be<f32>*>(&o->d_4c);
        const f32 dist = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
        f32 fade = 1.0f;
        if (dist >= inner) {
            const f32 outer = std::fmaf(extra, 16.0f, inner);
            fade = 0.0f;
            if (!(dist >= outer)) fade = (outer - dist) / (outer - inner);
        }
        s32 level = s32(fade * f32(vol_a) * f32(s32(n->_08))) >> 10;
        if (!(flags & 8)) {
            if (!(fade > old_weight)) fade = old_weight;
        } else if (old_weight <= 0.0f) {
            fade = 0.0f;
            level = 0;
        }
        level += old_level;
        if (level > 0x3ff) level = 0x400;
        pan_b = 0;
        vol_a = (level * old_scale) >> 10;
        if (vol_a > 0) {
            if (mode != 1) pan_b = pan_a;
            if (mode == 1 || mode == 3) {
                const Mat4& inv = n->m[2];
                const f32 lz = std::fmaf(ww, f32(inv.m[14]), std::fmaf(z, f32(inv.m[10]),
                                         std::fmaf(x, f32(inv.m[2]), y * f32(inv.m[6]))));
                const f32 lx = std::fmaf(ww, f32(inv.m[12]), std::fmaf(z, f32(inv.m[8]),
                                         std::fmaf(x, f32(inv.m[0]), y * f32(inv.m[4]))));
                const f32 a = math::atan2_xy(lx, -lz) / 0x1.921fbp+1f * 180.0f;   // (0x40490fd8)
                if (mode == 3) {
                    pan_b = s32(a * (1.0f - fade));
                    pan_a = pan_b;
                } else {
                    const f32 ly = std::fmaf(f32(inv.m[13]), ww, std::fmaf(z, f32(inv.m[9]),
                                             std::fmaf(x, f32(inv.m[1]), y * f32(inv.m[5]))));
                    pan_a = s32(a);
                    const f32 dir = reinterpret_cast<C26State*>(g_006cfd4c)->directionality;
                    const f32 len = std::sqrt(std::fmaf(lz, lz, std::fmaf(lx, lx, ly * ly)));
                    f32 front = (len == 0.0f) ? lz : lz * (1.0f / len);
                    front = 1.0f - front;
                    pan_b = pan_a;
                    vol_a = s32(std::fmaf(dir * front, 0.5f, 1.0f - dir) * f32(vol_a));
                }
            }
        }
        vol_b = 0;
        if (fade > 0.0f && (flags & 1)) {
            const s32 lvl = o->d_45 ? s32(*reinterpret_cast<const be<s32>*>(g_0052b59c + (o->d_45 * 4 & 0x3fc)))
                                    : s32(u32(o->d_40));
            c26_reverb_add(lvl, fade);
        }
    }
    auto* g = reinterpret_cast<C26State*>(g_006cfd4c);
    const s32 pa = pan_a % 360, pb = pan_b % 360;
    for (ObjLink* l = o->ring.next.get(); l != &o->ring;) {
        SoundVoice* v = voice_of(l);
        ObjLink* nx = l->next.get();
        const bool kept = (u32(v->voice) != 0 || v->play_state == 1 || (u16(v->vflags) & 0x2000)) &&
                          sound_handle_alive(&v->handle);
        if (!kept) {
            ObjLink* prev = v->link.prev.get();
            ObjLink* after = v->link.next.get();
            prev->next = after;
            v->link.next = nullptr;
            after->prev = prev;
            v->link.prev = nullptr;
            auto* h = reinterpret_cast<ObjHdr*>(v);
            if (u16(h->state) & kObjStateActive) {
                ObjClass* m = obj_class_of(h);
                m->vt->deactivate(m, h);
            }
            ObjClass* m = obj_class_of(h);
            m->vt->destroy(m, h);
            l = nx;
            continue;
        }
        const u32 group = u32(v->handle) & 0xf;
        const u32 gv = g->pairs[group].a;
        s32 pitch = s32(u32(g->pairs[group].b));
        s32 vl = s32((gv * u32(vol_a)) >> 10);
        s32 vr = s32((gv * u32(vol_b)) >> 10);
        if (group != 1 && group != 0xb) pitch += s32(g->slowmo_pitch);
        s32 fx = s32(u32(o->d_20[3]));
        vl = vl <= 0 ? 0 : (vl > 0x3ff ? 0x400 : vl);
        set_field(v->vol_l, vl, v->dirty, 0x808);
        set_field(v->pan_l, (pa != 0 && pan_a <= 0) ? pa + 360 : pa, v->dirty, 0x820);
        vr = vr <= 0 ? 0 : (vr > 0x3ff ? 0x400 : vr);
        set_field(v->vol_r, vr, v->dirty, 0x408);
        set_field(v->pan_r, (pb != 0 && pan_b <= 0) ? pb + 360 : pb, v->dirty, 0x420);
        set_field(v->pitch, pitch, v->dirty, 2);
        if (!(fx > -0x8000)) fx = -0x8000;
        else if (fx > 0x7ffe) fx = 0x7fff;
        set_field(v->fx, fx, v->dirty, 4);
        for (u32 i = 0; i < 4; ++i) {
            const u32 word = o->d_20[4 + i];
            if (s8(v->send[i]) != s8(u8(word))) {
                v->send[i] = u8(word);
                v->dirty = u32(v->dirty) | (1u << (15 - i));
            }
        }
        o->_ce = u8(o->_ce + 1);
        l = nx;
    }
}

// @gow1 001b0af4  class 26's server update_all: each live emitter's frame
void c26_server_update_all(ObjClass* c) {
    for (ObjLink* l = c->active.get(); l;) {
        ObjHdr* h = obj_from_active_link(l);
        l = l->next.get();
        const u16 st = h->state;
        if (st & kObjStatePaused) continue;
        if (st & (kObjStateKill | kObjStateDestroy)) {
            c->vt->deactivate(c, h);
            continue;
        }
        c26_obj_update(reinterpret_cast<C26Obj*>(h));
    }
}

// ---- the listeners' frame: each node's world matrix, the reverb zones around it, the slow-motion pitch

// @gow1 001aeb04  a zone this node is in: its weight and level kept at their largest
void c26_zone_note(C26Obj* z, C26Node* n, f32 weight, s32 level) {
    if (z->node.get() != n) return;
    auto& w = *reinterpret_cast<be<f32>*>(&z->_80);
    if (!(f32(w) >= weight)) w = weight;
    if (s32(u32(z->_84)) < level) z->_84 = u32(level);
}

// @gow1 001aeb5c  a directional zone: full weight; mode 1 keeps the largest level, mode 2 scales _88 (/1024)
void c26_zone_set(C26Obj* z, C26Node* n, s32 v, s32 mode) {
    if (z->node.get() != n) return;
    *reinterpret_cast<be<f32>*>(&z->_80) = 1.0f;
    if (mode == 1) {
        const s32 cur = s32(u32(z->_84));
        z->_84 = u32(v < cur ? cur : v);
    } else if (mode == 2) {
        z->_88 = u32((s32(u32(z->_88)) * v) >> 10);
    }
}

// @gow1 001aec48  a to b (bytes, x 4.0157 = 1024 / 255) at t
s32 c26_lerp_level(f32 t, s32 a, s32 b) {
    if (a == b) return a;
    const f32 k = 4.01568604f;   // (0x40808081 at 0x500530)
    const f32 fa = f32(a) * k;
    const f32 d = std::fmaf(f32(b), k, -fa);
    return s32(std::fmaf(d, t, fa));
}

// @gow1 001b132c  the point query's report for a listener node (g_coll_query._10[4]): a reverb material's
// zone (named by the material, inside the hit object's level) by the depth, or a directional material's
// two zones; always goes on
s32 c26_node_report() {
    CollHit& h = g_coll_hit;
    const u32 lvl = h.group;
    if (lvl == 0) return kCollContinue;
    const u8* mat = ptr<u8>(u32(h.material));
    auto* node = ptr<C26Node>(u32(g_coll_query._10[4]));
    ObjHdr* lh = &ptr<ObjClass>(lvl)->hdr;
    ObjClass* lm = obj_class_of(lh);
    if (mat[0x20] == 0) {
        lm->vt->slot_40(lm, lh);
        auto* zone = static_cast<C26Obj*>(find_named(reinterpret_cast<const char*>(mat)));
        ObjClass* w = world_class();
        w->vt->slot_44(w);
        if (!zone) return kCollContinue;
        const f32 limit = f32(*reinterpret_cast<const be<f32>*>(mat + 0x18)) * 16.0f;
        const f32 t = h.t;
        const s32 level = *reinterpret_cast<const be<s32>*>(mat + 0x1c);
        const f32 ratio = (t >= limit) ? 1.0f : t / limit;
        c26_zone_note(zone, node, ratio, s32(ratio * f32(level)));
        return kCollContinue;
    }
    lm->vt->slot_40(lm, lh);
    auto* a = static_cast<C26Obj*>(find_named(reinterpret_cast<const char*>(mat)));
    auto* b = static_cast<C26Obj*>(find_named(reinterpret_cast<const char*>(mat + 0x24)));
    ObjClass* w = world_class();
    w->vt->slot_44(w);
    const f32 t = h.t;
    const s32 mode = s8(mat[0x20]);
    if (a) c26_zone_set(a, node, c26_lerp_level(t, mat[0x3c], mat[0x3e]), mode);
    if (b) c26_zone_set(b, node, c26_lerp_level(t, mat[0x3d], mat[0x3f]), mode);
    return kCollContinue;
}

// @gow1 001b163c  a node's world matrix (its local one in its owner's) and inverse, then the level's
// collision at the node's local position (m[0]'s translation, as the PS3 passes it) with c26_node_report
void c26_node_update(C26Node* n) {
    if (u32 owner = n->owner) {
        auto* o = ptr<WorldNode>(owner);
        const Mat4* src = &o->local;
        if (s16(o->joint) != kJointNone) {
            if (u64(o->stamp) != u64(g_xform_stamp)) node_update_world(o, g_xform_stamp);
            src = &o->world;
        }
        Mat4 t;
        render::mat4_mul(&t, &n->m[0], src);
        n->m[1] = t;
    } else {
        n->m[1] = n->m[0];
    }
    Mat4 inv;
    render::mat4_inverse_rigid(&inv, &n->m[1]);
    n->m[2] = inv;
    auto* level = static_cast<Level*>(g_00563984.get());
    level->table = level->tables[3].get();
    CollQuery& q = g_coll_query;
    q.flags = 8;
    q._10[4] = addr_of(n);
    q._10[5] = 0;
    q.report = c26_node_report;
    q._00 = 0;
    q.mask = 0;
    for (u32 i = 0; i < 4; ++i) q._10[i] = 0;
    Vec4 p;
    p.x = f32(n->m[0].m[12]);
    p.y = f32(n->m[0].m[13]);
    p.z = f32(n->m[0].m[14]);
    p.w = f32(n->m[0].m[15]);
    level_hit_point(level, p);
    level->table = level->tables[0].get();
}

// @gow1 001b1938  class 26's update_all: the slow-motion pitch slews toward log2(time scale) octaves, the
// nodes are updated, then the default level; the reverb level is the base one plus the zones' average
void c26_set_update_all(ObjClass* c) {
    auto* g = reinterpret_cast<C26State*>(g_006cfd4c);
    f32 target = libm::log_base(f32(g_0052b758) * f32(g_0052b754), 0);
    target = target / libm::log_base(2.0f, 0);
    target = target * 1524.0f;
    const f32 slew = f32(g_0052b74c) * f32(g->slowmo_max_slew);
    f32 d = std::fmaf(target, f32(g->slowmo_scale), -f32(s32(g->slowmo_pitch)));
    if (!(d > -slew)) d = -slew;
    if (!(d < slew)) d = slew;
    const f32 pitch = d + f32(g->slowmo_pitch_f);
    g->reverb_weight = 0.0f;
    g->reverb_sum = 0.0f;
    g->slowmo_pitch_f = pitch;
    g->slowmo_pitch = s32(pitch);
    for (ObjLink* l = g->nodes.next.get(); l != &g->nodes;) {
        ObjLink* cur = l;
        c26_node_update(reinterpret_cast<C26Node*>(cur));
        l = cur->next.get();
    }
    ObjClass* base = base_level(c);
    base->vt->update_all(base);
    const f32 weight = g->reverb_weight;
    const s32 base_reverb = s32(f32(sound_settings()->reverb_base));
    s32 reverb = base_reverb;
    if (weight != 0.0f) reverb = base_reverb + s32(f32(g->reverb_sum) / weight);
    sound_settings()->reverb_target = u32(g->override_reverb) != 0 ? base_reverb : reverb;
}

// @gow1 001b1ca8 @gow1 001b1dd8  @gow1 001b15b8 (the class set's)
void c26_set_destroy_self(ObjClass* c) {
    set_dtor(c);
    mem::free_checked(c);
}
const ObjClassVt g_c26_set_vt = [] {   // @gow1 004d60b0
    ObjClassVt vt = GOWC_LEVEL_SET_VT(set_dtor, c26_set_destroy_self, c26_set_update_all, c26_make_default);
    vt.pause_all = obj_class_slot_2c;    // 0x30 0x1aef48 (empty: see g_sound_set_vt)
    vt.resume_all = obj_class_slot_2c;   // 0x34 0x1aef4c (empty)
    return vt;
}();
// @gow1 001b2068 @gow1 001b22f0  (class 26 in 0x1bbf84)
void c26_set_construct(void* obj, const ObjDef* def) {
    auto* w = static_cast<LevelSet*>(obj);
    level_set_construct(w, def, &g_c26_set_vt);
    child_slot_assign(0x1a);
    auto* g = reinterpret_cast<C26State*>(g_006cfd4c);
    g->default_node = addr_of(c26_node_make(w, 0));
    sound_pairs_set(u32(-1), 0x400, 0);
}

// @gow1 001ae7c0  the pairs whose bits are set in mask (bit i: pair i) set to (a, b)
void sound_pairs_set(u32 mask, u32 a, u32 b) {
    if (!mask) return;
    auto* g = reinterpret_cast<C26State*>(g_006cfd4c);
    s32 m = s32(mask);
    for (int i = 0; i < 16; ++i) {
        const bool bit = m & 1;
        m >>= 1;
        if (bit) {
            g->pairs[i].b = b;
            g->pairs[i].a = a;
        }
        if (!m) return;
    }
}
}  // namespace gowc::engine

// ==== the render sets' frame begin/end (the render server's frame, render_frame.cpp)
namespace gowc::engine {
// moved to src/engine/engine/class_updates.cpp: render_level_frame_begin (0x18780c), render_level_frame_end (0x1878f4)
// moved to src/engine/engine/class_updates.cpp: render_level_update_all (0x187aa0, GOW2 0x27cda0)
// moved to src/engine/engine/class_updates.cpp: render_set_frame_begin (0x38946c), render_set_frame_end (0x38955c)
}  // namespace gowc::engine

// ==== class 15, c0f (0x4d5b20 over 0x4d17c8)
extern "C" {
}
namespace gowc::engine {
// moved to src/engine/engine/class_updates.cpp: g_model_pass (0x6a20e8), c0f_set_update_all (0x191a2c)

// class 15's default level: the render level with its own objects (@gow1 0038d18c @gow2-twin 00425558  @gow1 0038d230 @gow2-twin 004255fc: identical to the level base's destructors;
// the free is level_server_free)
const ObjClassVt g_c0f_level_vt = {   // @gow1 004d5c48 @gow2-twin 00516950
    level_base_dtor, level_base_destroy_self, level_base_register, render_level_update_all, obj_class_shutdown, obj_class_create,
    obj_class_activate, obj_class_update, obj_class_deactivate, obj_class_destroy,
    reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(level_base_make_def), obj_class_slot_2c, obj_class_pause_all,
    obj_class_resume_all, level_base_slot_38, obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44,
    obj_class_slot_48, c0f_server_make, obj_class_slot_50, level_server_free, level_base_construct_obj,
    reinterpret_cast<bool (*)(ObjClass*)>(level_base_can_free), level_base_can_deactivate, level_base_can_activate,
    level_base_find_existing,
};
// @gow1 0038a4f0  @gow1 0038a510  @gow1 0038ca7c @gow2-twin 00425164 (the destructors are the level base's)
ObjClass* c0f_make_default(ObjClass* c) {
    const u32 type = obj_type(c->hdr.id);
    return make_default_level(c, (type << 16) | type | 0x40000000, &g_c0f_level_vt);
}
// @gow1 0038d278 @gow2-twin 004252f8  @gow1 0038d1ac @gow2-twin 00425578 (the class set's)
void c0f_set_destroy_self(ObjClass* c) {
    set_dtor(c);
    mem::free_checked(c);
}
const ObjClassVt g_c0f_set_vt = GOWC_RENDER_SET_VT(set_dtor, c0f_set_destroy_self, c0f_set_update_all, c0f_make_default);   // @gow1 004d5b20 @gow2-twin 00516860
// @gow1 00190fe8 @gow1 00191350  (class 0xf, made by the render server)
void c0f_set_construct(void* obj, const ObjDef* def) {
    auto* w = static_cast<LevelSet*>(obj);
    level_set_construct(w, def, &g_c0f_set_vt);
    child_slot_assign(0xf);
}
}  // namespace gowc::engine

// ==== class 28, c1c (0x4d7858 over 0x4d17c8)
extern "C" {
}
namespace gowc::engine {
// class 28's default level: the render level with its own objects (@gow1 003a68f8 @gow2-twin 00435e24  @gow1 003a68b0 @gow2-twin 00435d1c: identical to the level base's destructors;
// the free is level_server_free)
const ObjClassVt g_c1c_level_vt = {   // @gow1 004d78c8 @gow2-twin 00517fc8
    level_base_dtor, level_base_destroy_self, level_base_register, render_level_update_all, obj_class_shutdown, obj_class_create,
    obj_class_activate, obj_class_update, obj_class_deactivate, obj_class_destroy,
    reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(level_base_make_def), obj_class_slot_2c, obj_class_pause_all,
    obj_class_resume_all, level_base_slot_38, obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44,
    obj_class_slot_48, c1c_server_make, obj_class_slot_50, level_server_free, level_base_construct_obj,
    reinterpret_cast<bool (*)(ObjClass*)>(level_base_can_free), level_base_can_deactivate, level_base_can_activate,
    level_base_find_existing,
};
// @gow1 0038a4f0  @gow1 0038a510  @gow1 001de4a4 @gow2-twin 002d74a8 (the destructors are the level base's)
ObjClass* c1c_make_default(ObjClass* c) {
    const u32 type = obj_type(c->hdr.id);
    return make_default_level(c, (type << 16) | type | 0x40000000, &g_c1c_level_vt);
}
// @gow1 003a6b08 @gow2-twin 00435f74  @gow1 003a69c4 @gow2-twin 00435e44 (the class set's)
void c1c_set_destroy_self(ObjClass* c) {
    set_dtor(c);
    mem::free_checked(c);
}
const ObjClassVt g_c1c_set_vt = GOWC_RENDER_SET_VT(set_dtor, c1c_set_destroy_self, world_update_all, c1c_make_default);   // @gow1 004d7858 @gow2-twin 00517f58
// @gow1 001de6a8 @gow1 001de928  (class 0x1c, made by the render server)
void c1c_set_construct(void* obj, const ObjDef* def) {
    auto* w = static_cast<LevelSet*>(obj);
    level_set_construct(w, def, &g_c1c_set_vt);
    child_slot_assign(0x1c);
}
}  // namespace gowc::engine

// ==== class 39, c27 (0x4d5ea0 over 0x4d17c8)
extern "C" {
extern gowc::be<gowc::f32> g_006a24d4[3];
}
namespace gowc::engine {
// class 39's default level: the render level with its own objects (@gow1 0038d650 @gow2-twin 00426664  @gow1 0038d608 @gow2-twin 00426730: identical to the level base's destructors;
// the free is level_server_free)
const ObjClassVt g_c27_level_vt = {   // @gow1 004d5f90 @gow2-twin 00516c98
    level_base_dtor, level_base_destroy_self, level_base_register, render_level_update_all, obj_class_shutdown, obj_class_create,
    obj_class_activate, obj_class_update, obj_class_deactivate, obj_class_destroy,
    reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(level_base_make_def), obj_class_slot_2c, obj_class_pause_all,
    obj_class_resume_all, level_base_slot_38, obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44,
    obj_class_slot_48, c27_server_make, obj_class_slot_50, level_server_free, level_base_construct_obj,
    reinterpret_cast<bool (*)(ObjClass*)>(level_base_can_free), level_base_can_deactivate, level_base_can_activate,
    level_base_find_existing,
};
// @gow1 0038a4f0  @gow1 0038a510  @gow1 0019d92c @gow2-twin 00295068 (the destructors are the level base's)
ObjClass* c27_make_default(ObjClass* c) {
    const u32 type = obj_type(c->hdr.id);
    return make_default_level(c, (type << 16) | type | 0x40000000, &g_c27_level_vt);
}
// @gow1 0019eea0 @gow2-twin 002965f0 @gow1 0019f58c @gow2-twin 00296e28  @gow1 0019ef18 @gow2-twin 00296ea0 (the class set's)
void c27_set_destroy_self(ObjClass* c) {
    set_dtor(c);
    mem::free_checked(c);
}
const ObjClassVt g_c27_set_vt = GOWC_RENDER_SET_VT(set_dtor, c27_set_destroy_self, world_update_all, c27_make_default);   // @gow1 004d5ea0 @gow2-twin 00516ba8
// @gow1 0019de34 @gow1 0019e0cc  (class 0x27, made by the render server)
void c27_set_construct(void* obj, const ObjDef* def) {
    auto* w = static_cast<LevelSet*>(obj);
    level_set_construct(w, def, &g_c27_set_vt);
    child_slot_assign(0x27);
    g_006a24d4[0] = 0.0f;
    g_006a24d4[1] = 16.0f;
    g_006a24d4[2] = 30.0f;
}
}  // namespace gowc::engine

// ==== class 19, c13 (0x4d5cc0 over 0x4d17c8)
extern "C" {
extern gowc::be<gowc::u32> g_0052b564, g_006d0a24;
}
namespace gowc::engine {
// c13_level_release_active (0x197540) and c13_level_can_deactivate (0x199684) moved to
// src/engine/engine/level_release.cpp
void c13_level_release_active(ObjClass* l);
bool c13_level_can_deactivate(ObjClass* c, ObjHdr* o);

extern const ObjClassVt g_c13_level_vt;   // (external for level_ctors_b.cpp)
const ObjClassVt g_c13_level_vt = {   // @gow1 004d5d30 @gow2-twin 00516a38
    level_base_dtor, level_base_destroy_self, level_base_register, render_level_update_all, obj_class_shutdown, obj_class_create, obj_class_activate, obj_class_update, obj_class_deactivate, obj_class_destroy, reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(level_base_make_def), obj_class_slot_2c, obj_class_pause_all, obj_class_resume_all, level_base_slot_38, obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44, obj_class_slot_48, c13_server_make, obj_class_slot_50, level_server_free, level_base_construct_obj, reinterpret_cast<bool (*)(ObjClass*)>(level_base_can_free), c13_level_can_deactivate, level_base_can_activate, level_base_find_existing,
};
// @gow1 0038d434 @gow2-twin 00425788  @gow1 0038d368 @gow2-twin 004256bc  @gow1 00197f44 @gow2-twin 0028ec04 (the destructors are the level base's)
ObjClass* c13_make_default(ObjClass* c) {
    const u32 type = obj_type(c->hdr.id);
    return make_default_level(c, (type << 16) | type | 0x40000000, &g_c13_level_vt);
}
// @gow1 0038d2f0 @gow2-twin 00425644  @gow1 0038d3b0 @gow2-twin 00425704 (the class set's)
void c13_set_destroy_self(ObjClass* c) {
    set_dtor(c);
    mem::free_checked(c);
}
// @gow1 00199448  the render frame's begin, then 0x52b564 takes 0x6d0a24
void c13_set_frame_begin(ObjClass* c) {
    render_level_frame_begin(sub_at(set(c), lset(c)->base_slot));
    g_0052b564 = u32(g_006d0a24);
}
void c13_set_pause_all(ObjClass* c);    // engine_slots_b.cpp
void c13_set_resume_all(ObjClass* c);
const ObjClassVt g_c13_set_vt = [] {   // @gow1 004d5cc0 @gow2-twin 005169c8
    ObjClassVt vt = GOWC_RENDER_SET_VT(set_dtor, c13_set_destroy_self, world_update_all, c13_make_default);
    vt.can_free = reinterpret_cast<bool (*)(ObjClass*)>(c13_set_frame_begin);
    vt.pause_all = c13_set_pause_all;     // 0x30 0x199554 engine_slots_b.cpp
    vt.resume_all = c13_set_resume_all;   // 0x34 0x1995ec
    return vt;
}();
// @gow1 00197fd0 @gow1 00198250  (class 0x13, made by the render server)
void c13_set_construct(void* obj, const ObjDef* def) {
    auto* w = static_cast<LevelSet*>(obj);
    level_set_construct(w, def, &g_c13_set_vt);
    child_slot_assign(0x13);
}
}  // namespace gowc::engine

// ==== class 33, c21 (0x4d5318 over 0x4d17c8)
extern "C" {
extern gowc::u8 g_0069e7e8[];
}
namespace gowc::engine {
extern const ObjClassVt g_c21_level_vt;   // (external for level_ctors_b.cpp)
const ObjClassVt g_c21_level_vt = {   // @gow1 004d5388 @gow2-twin 00516100
    level_base_dtor, level_base_destroy_self, level_base_register, render_level_update_all, obj_class_shutdown, obj_class_create, obj_class_activate, obj_class_update, obj_class_deactivate, obj_class_destroy, reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(level_base_make_def), obj_class_slot_2c, obj_class_pause_all, obj_class_resume_all, level_base_slot_38, obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44, obj_class_slot_48, c21_server_make, obj_class_slot_50, level_server_free, level_base_construct_obj, reinterpret_cast<bool (*)(ObjClass*)>(level_base_can_free), level_base_can_deactivate, level_base_can_activate, level_base_find_existing,
};
// @gow1 001830e0 @gow1 00182168 @gow2-twin 002781cc @gow2-twin 00277684  @gow1 00182d68 @gow2-twin 00278184  @gow1 00181bfc @gow2-twin 00276f08 (the destructors are the level base's)
ObjClass* c21_make_default(ObjClass* c) {
    const u32 type = obj_type(c->hdr.id);
    return make_default_level(c, (type << 16) | type | 0x40000000, &g_c21_level_vt);
}
// @gow1 00389658 @gow2-twin 00421df8  @gow1 00389790 @gow2-twin 00421f1c (the class set's)
void c21_set_destroy_self(ObjClass* c) {
    set_dtor(c);
    mem::free_checked(c);
}
const ObjClassVt g_c21_set_vt = GOWC_RENDER_SET_VT(set_dtor, c21_set_destroy_self, world_update_all, c21_make_default);   // @gow1 004d5318 @gow2-twin 00516090
// @gow1 00181620 @gow1 0018189c  (class 0x21, made by the render server; also class 33 in 0x1bbf84)
void c21_set_construct(void* obj, const ObjDef* def) {
    auto* w = static_cast<LevelSet*>(obj);
    level_set_construct(w, def, &g_c21_set_vt);
    *reinterpret_cast<be<u32>*>(g_0069e7e8 + 0x14) = 0u;
}
}  // namespace gowc::engine

namespace gowc::engine {

// small_arena_end: src/engine/engine/small_arena.cpp

}  // namespace gowc::engine
