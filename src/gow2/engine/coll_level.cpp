// SuperMedo God of War Collection PC - decompiled GOW2: class 16's default level, the collision level (GOW1
// class 17, src/gow1/engine/level_sets.cpp Level / level_construct / levels_make_default). GOW2's keeps six
// sphere tables (GOW1 four) and has no id mask.
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <cstring>

#include "gow2/engine/level_tables.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/sphere_table.h"
#include "gow1/engine/pooled_server.h"
#include "gow1/mem/heap.h"
#include "gow1/render/video.h"
#include "gow2/engine/coll_shape2.h"
#include "gow2/engine/coll2.h"

extern "C" {
extern gowc::be<gowc::u32> g_006b9ce8;   // the default level (GOW1 0x563984)
using gowc::engine::ObjClass;
using gowc::engine::ObjHdr;
using gowc::engine::ObjDef;
extern const gowc::be<gowc::u32> g_0056b890[6];    // the tables' sizes (0x100 each)
extern const gowc::be<gowc::u32> g_0056c99c[7];    // the shape type names ("None", "Collision", ... "Visibility")
// alloc: coll_level_server_make2 (below)
// the level objects' slots (vtable 0x515490, GOW1 g_level_server_vt 0x4d4788; level_sets.cpp is not built for gow2)
}

int g_ptdbg2 = 0;   // (n1 test aid: level_hit_point2 prints its candidates)
namespace gowc::engine {

CollisionObj2* collision_obj_create2(const ObjDef* def);   // 0x25def0 (coll_record2.cpp)

// @gow2 002301f0  slot 0x54 (GOW1 level_coll_alloc 0x13e190): a collision object, only for a definition without a
// parent joint/sub word (+8)
ObjHdr* level_coll_alloc2(ObjClass*, const ObjDef* def) {
    if (*ptr<be<u32>>(addr_of(def) + 8) != 0) return nullptr;
    return collision_obj_create2(def);
}

// @gow2 00230a74 @gow2 00230a5c  slots 0x60 / 0x64 (GOW1 level_server_mark_dirty 0x13e918): the default level must
// re-sort (its +0x1060; GOW1 +0x1058)
bool level_server_mark_dirty2(ObjClass*, ObjHdr*) {
    *ptr<be<u32>>(u32(g_006b9ce8) + 0x1060) = 1u;
    return true;
}

// @gow2 002315f0  slot 0x64 (GOW1 level_can_activate 0x13f2c8): the base's, then the level must re-sort
bool level_can_activate2(ObjClass* c, ObjHdr* o) {
    if (!level_base_can_activate(c, o)) return false;
    *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(c) + 0x1060) = 1u;
    return true;
}

// @gow2 00231700  slot 0x60 (GOW1 level_can_deactivate 0x13f3d8)
bool level_can_deactivate2(ObjClass* c, ObjHdr* o) {
    if (!level_base_can_deactivate(c, o)) return false;
    *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(c) + 0x1060) = 1u;
    return true;
}


void level_server_dtor(ObjClass* c);   // 0x41268c (src/engine/engine/level_slots.cpp)
void level_server_destroy(ObjClass* c);   // 0x4127a4 (src/engine/engine/level_slots.cpp)
void level_server_slot_1c(ObjClass*, ObjHdr*);   // 0x412604 (src/engine/engine/level_slots.cpp)
void default_collision_level_set(ObjClass* l);   // src/engine/engine/gow2_bridge.cpp
struct RecordHeader;
ObjHdr* collision_record_load2(ObjClass*, RecordHeader* rec, u8* p);   // 0x2325c8 (coll_record2.cpp)

struct SphereTable;

// GOW2's collision level (0x1074 bytes, like GOW1's)
struct CollLevel2 : LevelClass {
    u8 _40[0x103c - 0x40];        // 0x40 (the collision objects, as in GOW1)
    bep<SphereTable> tables[6];   // 0x103c one per shape type
    be<u32> _1054;                // 0x1054
    be<u32> _1058;                // 0x1058
    bep<SphereTable> table;       // 0x105c the first
    be<u32> pairs_dirty;          // 0x1060
    be<u32> _1064, _1068, _106c, _1070;
};
GOWC_SIZE(CollLevel2, 0x1074);
GOWC_OFFSET(CollLevel2, tables, 0x103c);

ObjHdr* level_base_find_existing(ObjClass*, const ObjDef* def);
void pooled_register(ObjClass*);                                 // render/texture_server.cpp
bool pooled_construct(ObjClass* c, ObjHdr* o, const ObjDef*);
bool obj_class_construct(ObjClass*, ObjHdr*, const ObjDef*);     // obj_class.cpp
ObjHdr* obj_class_find_existing(ObjClass*, const ObjDef*);
void obj_class_update_all(ObjClass*);

// @gow2 0023017c  (GOW1 level_coll_free 0x13e11c) slot 0x54: the shape (+0x44, its slot 1), then the object
void level_coll_free2(ObjClass*, ObjHdr* o) {
    if (const u32 sh = *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(o) + 0x44)) vcall<void>(ptr<void>(sh), 1);
    obj_detach(static_cast<Obj*>(o));
    mem::free(o);
}

const ObjClassVt g_level_server_vt2 = {   // GOW2 0x515490 (GOW1 g_level_server_vt 0x4d4788)
    level_server_dtor, level_server_destroy, pooled_register, obj_class_update_all, obj_class_shutdown, obj_class_create,
    obj_class_activate, level_server_slot_1c, obj_class_deactivate, obj_class_destroy, reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(collision_record_load2), obj_class_slot_2c,
    obj_class_pause_all, obj_class_resume_all, obj_class_slot_38, obj_class_slot_3c, obj_class_slot_40,
    obj_class_slot_44, obj_class_slot_48, level_coll_alloc2, reinterpret_cast<void* (*)(ObjClass*, ObjHdr*)>(obj_class_slot_28),
    level_coll_free2, pooled_construct, reinterpret_cast<bool (*)(ObjClass*)>(obj_class_construct), level_server_mark_dirty2, level_server_mark_dirty2,
    obj_class_find_existing,
};

// @gow2 002312a4  slot 0x4c (GOW1 level_server_make 0x13eca0): a level's object, a pooled manager without a
// pool (0x48 bytes)  @gow2 0023119c @gow2 00230e24 (the constructor)
ObjHdr* coll_level_server_make2(ObjClass*, const ObjDef* def) {
    auto* s = static_cast<PooledServer*>(mem::alloc(0x48));   // (PooledServer::pool is not there)
    pooled_server_init(s, def, &g_level_server_vt2, 0);
    return s ? &s->hdr : nullptr;
}

// @gow2 00231304  GOW1 default_level_update_all 0x140338: each sub-level's objects (inside its parent), then the
// re-sort flag set (GOW2's at +0x1060, GOW1 +0x1058)
void coll_level_update_all2(ObjClass* c) {
    levels_update_all(c, 0x2c, 0x44);
    *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(c) + 0x1060) = 1;
}

// @gow2 0022fbd0  the six sphere tables (+0x103c..+0x1050) freed (GOW1 does it inline in level_dtor)
void coll_level_tables_free2(CollLevel2* l) {
    for (int i = 0; i < 6; ++i)
        if (SphereTable* t = l->tables[i].get()) {
            sphere_table_free(t);
            mem::free_checked(t);
        }
}

// @gow2 00232514  (identical code: a second copy of this destructor)
// @gow2 00231888  slot 0 (GOW1 level_dtor 0x1402a4): the tables freed, then back to the root class (the level base's
// vtable 0x511540 is stored on the way and overwritten at once)
void coll_level_dtor2(ObjClass* c) {
    coll_level_tables_free2(reinterpret_cast<CollLevel2*>(c));
    level_base_dtor(c);
}

// @gow2 00232568  slot 1: destructed and freed
void coll_level_destroy_self2(ObjClass* c) {
    coll_level_dtor2(c);
    mem::free_checked(c);
}

const ObjClassVt g_coll_level_vt2 = {   // GOW2 0x515418 (GOW1 g_level_vt 0x4d4710)
    coll_level_dtor2, coll_level_destroy_self2, obj_class_slot_2c, coll_level_update_all2, obj_class_shutdown, obj_class_create,
    obj_class_activate, obj_class_update, obj_class_deactivate, obj_class_destroy, GOWC_LEVEL_MAKE_DEF2, obj_class_slot_2c,
    obj_class_pause_all, obj_class_resume_all, level_base_slot_38, obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44,
    obj_class_slot_48, coll_level_server_make2, reinterpret_cast<void* (*)(ObjClass*, ObjHdr*)>(obj_class_slot_28),
    level_server_free, level_base_construct_obj, reinterpret_cast<bool (*)(ObjClass*)>(level_base_can_free), level_can_deactivate2,
    level_can_activate2, level_base_find_existing,
};

// @gow2 0022fc48  the sphere tables, one per shape type (GOW1 does it inline in level_construct)
void coll_level_tables_init(CollLevel2* l, const be<u32>* sizes, u32 flag) {
    (void)flag;   // (passed in r6 = 1; sphere_table_init takes three arguments, as in GOW1)
    for (int i = 0; i < 6; ++i) {
        auto* t = static_cast<SphereTable*>(mem::alloc(0xc));
        sphere_table_init(t, ptr<const char>(u32(g_0056c99c[i + 1])), u32(s32(u32(sizes[i]))));
        l->tables[i] = t;
    }
    l->table = l->tables[0].get();
    l->pairs_dirty = 1;
}

// @gow2 00230b3c @gow2 00230d00  the collision level's constructor (the level base's part inlined)
void coll_level_construct2(CollLevel2* l, const be<u32>* d) {
    l->hdr.state = kObjStateNew;
    l->hdr.id = (u32(d[0]) & 0x0fffffff) | 0x40000000;
    l->hdr.prev = nullptr;
    l->hdr.next = nullptr;
    l->hdr.guard = 0xdeadbeef;
    l->max_active = u32(d[3]);   // (0x511630, 0x5115b8 between)
    l->_1c = u32(d[2]);
    l->_20 = -1;
    l->active_tail = nullptr;
    l->active = nullptr;
    l->active_count = 0;
    l->hdr.guard = u32(d[4]);   // (0x511540)
    l->_34 = u32(d[6]);
    l->_38 = u32(d[5]);
    l->hdr.state = u16(l->hdr.state) & ~kObjStateNew;
    l->vt = &g_coll_level_vt2;
    coll_level_tables_init(l, g_0056b890, 1);
    l->_106c = 0;
    l->_1054 = 0;
    l->_1058 = 0;
    l->_1064 = 0;
    l->_1068 = 0;
    l->_1070 = 0;
}

// @gow2 00230c60  slot 0x58 of class 16's set: the default level, a collision level kept in 0x6b9ce8
// (GOW1 levels_make_default 0x13eeb8)
ObjClass* levels_make_default2(ObjClass* c) {
    auto* w = reinterpret_cast<LevelSet*>(c);
    const u32 type = obj_type(c->hdr.id);
    const be<u32> d[7] = {(type << 16) | type, 0u, u32(c->_1c), u32(c->max_active), 0u, u32(w->_cc), u32(w->_d0)};
    auto* l = static_cast<CollLevel2*>(mem::alloc(sizeof(CollLevel2)));
    coll_level_construct2(l, d);
    default_collision_level_set(l);   // (0x6b9ce8)
    return l;
}

// ---- the pairs

namespace {
CollShape2* shape_of(CollisionObj2* o) { return reinterpret_cast<CollShape2*>(o->shape.get()); }
template <class F> F* shape_slot(CollShape2* s, u32 off) { return reinterpret_cast<F*>(s->vt->slot[off / 4]); }
}  // namespace

// @gow2 0022fd18  GOW1 level_server_gather 0x13dd14: a level server's collision objects with a bounding sphere into
// the list and into the table of their shape's type (their owner's +0xec mask, 0x80000000 when it is 0, is what
// they look for). GOW2 first lets the shape of an owner with flag 0x20 (its +0xf0 halfword) update (slot 0x10, which makes the sphere again).
void level_server_gather2(ObjClass* server, bep<SphereTable>* tables, bep<CollisionObj2>* objs, be<s32>* count) {
    for (ObjLink* l = server->active.get(); l; l = l->next.get()) {
        auto* o = reinterpret_cast<CollisionObj2*>(obj_from_active_link(l));
        Vec4 sphere;
        if (!shape_slot<bool(CollShape2*, Vec4*)>(shape_of(o), 0x0c)(shape_of(o), &sphere)) continue;
        const u32 type = shape_slot<u32(CollShape2*)>(shape_of(o), 0x08)(shape_of(o));
        objs[s32(*count)] = o;
        *count = s32(*count) + 1;
        const u8* owner = reinterpret_cast<const u8*>(o->owner.get());
        if (u16(*reinterpret_cast<const be<u16>*>(owner + 0xf0)) & 0x20) {
            shape_slot<void(CollShape2*, Vec4*)>(shape_of(o), 0x10)(shape_of(o), &sphere);   // the sphere made again
            owner = reinterpret_cast<const u8*>(o->owner.get());
        }
        u32 wants = *reinterpret_cast<const be<u32>*>(owner + 0xec);
        if (wants == 0) wants = 0x80000000u;
        sphere_table_add(tables[type].get(), sphere, addr_of(o), wants);
    }
}

// @gow2 0022fef4  GOW1 level_rebuild_pairs 0x13de94: the six tables filled again from every server of the level
void level_rebuild_pairs2(CollLevel2* l) {
    l->_1064 = 0;
    l->pairs_dirty = 0;
    for (auto& t : l->tables) sphere_table_clear(t.get());
    l->_1054 = 0;
    auto* objs = reinterpret_cast<bep<CollisionObj2>*>(reinterpret_cast<u8*>(l) + 0x3c);
    for (ObjLink* n = l->active.get(); n; n = n->next.get()) {
        ObjClass* server = addr_of(n) == 8 ? nullptr : reinterpret_cast<ObjClass*>(reinterpret_cast<u8*>(n) - 0xc);
        level_server_gather2(server, l->tables, objs, reinterpret_cast<be<s32>*>(&l->_1054));
    }
}

// @gow2 0023053c  GOW1 level_collide_pairs 0x13e4e8: (from the second frame on) the touching pairs of the first table
// collide (GOW2's shape slot 0x28, with both objects' queries at +0x20)
void level_collide_pairs2(ObjClass* level) {
    if (u32(render::g_video.frame) <= 1) return;
    auto* l = reinterpret_cast<CollLevel2*>(level);
    if (u32(l->pairs_dirty) != 0) level_rebuild_pairs2(l);
    be<u32> pairs[0x400];
    const s32 n = sphere_table_find_pairs(l->table.get(), pairs, 0x400);
    for (s32 i = 0; i < n; i += 2) {
        auto* a = ptr<CollisionObj2>(u32(pairs[i]));
        auto* b = ptr<CollisionObj2>(u32(pairs[i + 1]));
        CollShape2* sa = shape_of(a);
        shape_slot<s32(CollShape2*, CollShape2*, void*, void*)>(sa, 0x28)(sa, shape_of(b), a->_20, b->_20);
    }
}

// ---- the point query (GOW1 level_candidates / level_hit_point, src/gow1/engine/level_sets.cpp,
// with GOW2's level layout, collision object and shape slots)

// @gow2 0022ffbc  GOW1 level_candidates 0x13df5c: the collision objects whose spheres touch `sphere` (a
// null-terminated list after the level's first _1058 query slots at +0x83c). The table in use is searched; when it
// is the first one, only for the entries that look for *mask (with no mask the result is written but counts as
// none). GOW2 searches at most 0x1ff - _1058 entries.
bep<CollisionObj2>* level_candidates2(CollLevel2* l, Vec4 sphere, const be<u32>* mask) {
    if (u32(l->pairs_dirty) != 0) level_rebuild_pairs2(l);
    auto* list = reinterpret_cast<bep<CollisionObj2>*>(reinterpret_cast<u8*>(l) + 0x83c);
    const u32 cached = l->_1064;
    if (cached != 0) return list;
    const u32 pre = l->_1058;
    auto* out = reinterpret_cast<be<u32>*>(list + pre);
    SphereTable* t = l->table.get();
    if (l->tables[0].get() != t) {
        const s32 n = sphere_table_query(t, sphere, out, s32(0x1ff - pre));
        list[pre + n] = ptr<CollisionObj2>(cached);
        return list + pre;
    }
    const s32 n = sphere_table_query_masked(t, sphere, out, s32(0x1ff - pre), mask);
    list[pre + n] = ptr<CollisionObj2>(cached);
    return s32(u32(*mask)) > 0 ? list + pre : list;
}

// @gow2 002318dc  GOW1 level_hit_point 0x13f940: the level's collision objects at a point (radius 0.5 for the
// candidates): each one's shape point test (slot 0x24), skipping the objects of the query's _10[1] owner. With
// query flag 2 the nearest contact (by t) is left in the contact. Returns the or of the results (12 when one stopped).
s32 level_hit_point2(CollLevel2* level, Vec4 p) {
    CollHit2& h = coll_hit2();
    CollQuery2& q = coll_query2();
    f32 best = 3.40282347e38f;   // (the float at 0x56bcb8)
    h._32 = 0;
    h.t = best;
    const bool nearest = (u32(q.flags) & 2) != 0;
    h.shape = 0;
    h._30 = 0;
    h.material = 0;
    h._2c = 0;
    Vec4 sphere;
    sphere.x = p.x;
    sphere.y = p.y;
    sphere.z = p.z;
    sphere.w = 0.5f;
    bep<CollisionObj2>* list = level_candidates2(level, sphere, &q._00);
    const u32 skip = q._10[1];
    s32 r = 0;
    CollHit2 kept = h;   // (PS3: registers, unset until the first nearer contact)
    for (; CollisionObj2* o = list->get(); ++list) {
        if (skip != 0 && addr_of(o->owner.get()) == skip) continue;
        h.shape = addr_of(o);
        CollShape2* sh = shape_of(o);
        Vec4 pt;
        pt.x = p.x;
        pt.y = p.y;
        pt.z = p.z;
        pt.w = 1.0f;
        const s32 hit = shape_slot<s32(CollShape2*, Vec4)>(sh, 0x24)(sh, pt);
        if (g_ptdbg2) {   // (n1 test aid: each candidate of a point query, its shape's point test and words)
            const u32* w = reinterpret_cast<const u32*>(sh);
            const u32 own = addr_of(o->owner.get());
            const u32 odef = own > 0x10000000u && own < 0x30000000u ? u32(*ptr<be<u32>>(own + 0x1c)) : 0u;
            std::fprintf(stderr, "[ptq] owner %08x [%s] ", own, odef > 0x10000000u && odef < 0x30000000u ? ptr<const char>(odef + 8) : "?");
            std::fprintf(stderr, "obj %08x group %08x shape %08x test %p hit %d mat %08x |", addr_of(o), u32(o->group),
                         addr_of(sh), reinterpret_cast<void*>(sh->vt->slot[0x24 / 4]), hit,
                         hit && u32(h.material) ? u32(*ptr<be<u32>>(u32(h.material))) : 0u);
            for (int i = 1; i < 24; ++i) {
                const u32 v = __builtin_bswap32(w[i]);
                f32 f;
                std::memcpy(&f, &v, 4);
                const u32 top = v >> 24;
                if (top == 0x10 || top == 0x14 || top == 0x16 || top == 0x17 || v == 0) std::fprintf(stderr, " %08x", v);
                else std::fprintf(stderr, " %g", f);
            }
            std::fprintf(stderr, "\n");
        }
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
    if (nearest && r != 0) h = kept;
    return r;
}

// @gow2 00231f34  level_hit_point2 for a sphere: radius below 1e-10 tests nothing (0); the
// candidates of the sphere itself, each one's shape sphere test (slot 0x1c: the centre with w 1, the radius), the
// query's _10[1] owner skipped, flag 2 keeps the nearest contact, 12 stops. Returns the or of the results.
s32 level_hit_sphere_c16(f32 radius, CollLevel2* level, Vec4 c) {
    if (!(radius >= 1e-10f)) return 0;   // (the float at 0x53e808)
    CollHit2& h = coll_hit2();
    CollQuery2& q = coll_query2();
    f32 best = 3.40282347e38f;   // (the float at 0x56bcb8)
    h._32 = 0;
    h.t = best;
    const bool nearest = (u32(q.flags) & 2) != 0;
    h.shape = 0;
    h._30 = 0;
    h.material = 0;
    h._2c = 0;
    bep<CollisionObj2>* list = level_candidates2(level, Vec4{c.x, c.y, c.z, radius}, &q._00);
    const u32 skip = q._10[1];
    s32 r = 0;
    CollHit2 kept = h;   // (PS3: registers, unset until the first nearer contact)
    for (; CollisionObj2* o = list->get(); ++list) {
        if (skip != 0 && skip == addr_of(o->owner.get())) continue;
        h.shape = addr_of(o);
        CollShape2* sh = shape_of(o);
        const s32 hit = shape_slot<s32(CollShape2*, Vec4, f32)>(sh, 0x1c)(sh, Vec4{c.x, c.y, c.z, 1.0f}, radius);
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
    if (nearest && r != 0) h = kept;
    return r;
}

// @gow2 002303bc  GOW1 level_touch_spheres 0x13e35c (src/gow1/engine/coll_query.cpp; GOW2's contact and collision
// object): the contact cleared, then each candidate of the sphere (center, radius) not owned by the query's _10[1]
// owner is noted in the contact (+0x24) and its shape asked (slot 0x2c: radius, the point with w 1); a shape that
// answers 12 stops it. Returns how many were asked.
s32 level_touch_spheres2(f32 radius, CollLevel2* level, Vec4 center) {
    CollHit2& h = coll_hit2();
    CollQuery2& q = coll_query2();
    const f32 cx = center.x, cy = center.y, cz = center.z;
    h.t = 3.40282347e38f;   // (the float at 0x56bcb8)
    h._32 = 0;
    h.shape = 0;
    h._30 = 0;
    h.material = 0;
    h._2c = 0;
    bep<CollisionObj2>* list = level_candidates2(level, Vec4{cx, cy, cz, radius}, &q._00);
    const u32 skip = q._10[1];
    s32 count = 0;
    for (; CollisionObj2* o = list->get(); ++list) {
        if (skip != 0 && skip == addr_of(o->owner.get())) continue;
        h.shape = addr_of(o);
        ++count;
        CollShape2* sh = shape_of(o);
        if (shape_slot<s32(f32, CollShape2*, Vec4)>(sh, 0x2c)(radius, sh, Vec4{cx, cy, cz, 1.0f}) == kCollStop) break;
    }
    return count;
}

// @gow2 00230634  GOW1 level_touch_bounds 0x13e5e0 (src/gow1/engine/coll_query.cpp; GOW2's contact keeps the
// collision object, not its owner): the contact cleared, then each candidate of the sphere (center, radius) not
// owned by the query's _10[1] owner whose shape gives a bounding sphere (slot 0x0c) goes into the contact (point
// = its center, normal = from it to `center`, t = its radius, joint +0x30 from slot 0x14) and the query's report
// is called: 11 skips it, anything else counts, 12 stops. Returns the count.
s32 level_touch_bounds2(f32 radius, CollLevel2* level, Vec4 center) {
    CollHit2& h = coll_hit2();
    CollQuery2& q = coll_query2();
    const f32 cx = center.x, cy = center.y, cz = center.z;
    h.t = 3.40282347e38f;   // (the float at 0x56bcb8)
    h._32 = 0;
    h.shape = 0;
    h._30 = 0;
    h.material = 0;
    h._2c = 0;
    bep<CollisionObj2>* list = level_candidates2(level, Vec4{cx, cy, cz, radius}, &q._00);
    const u32 skip = q._10[1];
    s32 count = 0;
    for (; CollisionObj2* o = list->get(); ++list) {
        if (skip != 0 && skip == addr_of(o->owner.get())) continue;
        CollShape2* sh = shape_of(o);
        Vec4 b;
        if (!shape_slot<s32(CollShape2*, Vec4*)>(sh, 0x0c)(sh, &b)) continue;
        const f32 bx = b.x, by = b.y, bz = b.z;
        const f32 nx = cx - bx, ny = cy - by, nz = cz - bz;
        h.point.x = bx;
        h.point.y = by;
        h.point.z = bz;
        h.shape = addr_of(o);
        h.point.w = 1.0f;
        f32 ux = nx, uy = ny, uz = nz;
        const f32 len = std::sqrt(std::fmaf(nz, nz, std::fmaf(nx, nx, ny * ny)));
        if (len != 0.0f) {
            const f32 inv = 1.0f / len;
            uz = nz * inv;
            ux = nx * inv;
            uy = ny * inv;
        }
        h.normal.x = ux;
        h.normal.y = uy;
        h.normal.z = uz;
        h.t = f32(b.w);
        h.normal.w = 0.0f;
        CollShape2* sj = shape_of(o);
        h._30 = u16(shape_slot<u32(CollShape2*)>(sj, 0x14)(sj));
        const s32 res = q.report();
        if (res == kCollContinue) continue;
        ++count;
        if (res == kCollStop) break;
    }
    return count;
}

// @gow2 00230230  GOW1 level_query_begin 0x13e1d0: the start of a batch of tests around a sphere (at, r): the
// listed shapes told (slot 0x30), then the candidates of the sphere (for the query's category) written after them,
// null-terminated; the list stays cached (+0x1064) until level_query_end2. GOW2 lists at most 0x1ff - listed.
void level_query_begin2(CollLevel2* l, Vec4 at, f32 r) {
    if (u32(l->pairs_dirty) != 0) level_rebuild_pairs2(l);
    auto* list = reinterpret_cast<bep<CollisionObj2>*>(reinterpret_cast<u8*>(l) + 0x83c);
    for (s32 i = 0; i < s32(u32(l->_1058)); ++i) {
        CollShape2* sh = shape_of(list[i].get());
        shape_slot<void(CollShape2*, Vec4, f32)>(sh, 0x30)(sh, Vec4{at.x, at.y, at.z, at.w}, r);
    }
    const s32 listed = s32(u32(l->_1058));
    const Vec4 sphere{at.x, at.y, at.z, r};
    l->_1064 = 1u;
    const s32 n = sphere_table_query_masked(l->table.get(), sphere, reinterpret_cast<be<u32>*>(list + listed),
                                            0x1ff - listed, &coll_query2()._00);
    list[n + s32(u32(l->_1058))] = nullptr;
}

// @gow2 0022f75c  GOW1 level_query_end 0x13d2cc: the listed shapes told the batch is over (slot 0x34), the list
// no longer cached
void level_query_end2(CollLevel2* l) {
    auto* list = reinterpret_cast<bep<CollisionObj2>*>(reinterpret_cast<u8*>(l) + 0x83c);
    for (s32 i = 0; i < s32(u32(l->_1058)); ++i) {
        CollShape2* sh = shape_of(list[i].get());
        shape_slot<void(CollShape2*)>(sh, 0x34)(sh);
    }
    l->_1064 = 0u;
}

// @gow2 002321e4  GOW1 level_hit_segment 0x13f5f4: the level's collision objects along a segment (its middle and
// half length as the candidates' sphere; nothing for a length squared below 0.0001 or from 1e20 on, or NaN): each
// one's shape segment test (slot 0x18), skipping the objects of the query's _10[1] owner. With query flag 2 the
// nearest contact (by t) is left in the contact. Returns the or of the results (12 when one stopped).
s32 level_hit_segment2(CollLevel2* level, Vec4 from, Vec4 to) {
    const f32 fx = from.x, fy = from.y, fz = from.z;
    const f32 tx = to.x, ty = to.y, tz = to.z;
    const f32 dy = fy - ty;
    const f32 dx = fx - tx;
    const f32 dz = fz - tz;
    const f32 len2 = std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy));
    if (!(len2 >= 0.0001f) || !(len2 < 1e20f)) return 0;
    CollHit2& h = coll_hit2();
    CollQuery2& q = coll_query2();
    f32 best = 3.40282347e38f;   // (the float at 0x56bcb8)
    h._32 = 0;
    h.t = best;
    const bool nearest = (u32(q.flags) & 2) != 0;
    h.shape = 0;
    h._30 = 0;
    h.material = 0;
    h._2c = 0;
    const Vec4 sphere{(fx + tx) * 0.5f, (fy + ty) * 0.5f, (fz + tz) * 0.5f, std::sqrt(len2) * 0.5f};
    bep<CollisionObj2>* list = level_candidates2(level, sphere, &q._00);
    const u32 skip = q._10[1];
    s32 r = 0;
    CollHit2 kept = h;   // (PS3: registers, unset until the first nearer contact)
    for (; CollisionObj2* o = list->get(); ++list) {
        if (skip != 0 && addr_of(o->owner.get()) == skip) continue;
        h.shape = addr_of(o);
        CollShape2* sh = shape_of(o);
        const s32 hit = shape_slot<s32(CollShape2*, Vec4, Vec4)>(sh, 0x18)(sh, Vec4{fx, fy, fz, 1.0f},
                                                                            Vec4{tx, ty, tz, 1.0f});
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

// @gow2 00231c34  GOW1 level_hit_swept_sphere 0x13fc6c: a sphere (from, radius from.w) swept along `move`: the
// candidates touching the sphere round the sweep (its middle, half its length plus the radius); each one's shape
// sweep test (slot 0x20), skipping the objects of the query's _10[1] owner. With query flag 2 the nearest contact (by
// t) is left in the contact. Returns the or of the results (12 when one stopped). Unlike the segment, no length check.
s32 level_hit_swept_sphere2(CollLevel2* level, Vec4 from, Vec4 move) {
    const f32 ax = from.x, ay = from.y, az = from.z, ar = from.w;
    const f32 mx = move.x, my = move.y, mz = move.z;
    const f32 len = std::sqrt(std::fmaf(mz, mz, std::fmaf(mx, mx, my * my)));
    CollHit2& h = coll_hit2();
    CollQuery2& q = coll_query2();
    f32 best = 3.40282347e38f;   // (the float at 0x56bcb8)
    h._32 = 0;
    h.t = best;
    h.shape = 0;
    h._30 = 0;
    h.material = 0;
    h._2c = 0;
    const bool nearest = (u32(q.flags) & 2) != 0;
    const Vec4 sphere{std::fmaf(mx, 0.5f, ax), std::fmaf(my, 0.5f, ay), std::fmaf(mz, 0.5f, az),
                      std::fmaf(len, 0.5f, ar)};
    bep<CollisionObj2>* list = level_candidates2(level, sphere, &q._00);
    const u32 skip = q._10[1];
    s32 r = 0;
    CollHit2 kept = h;   // (PS3: registers, unset until the first nearer contact)
    for (; CollisionObj2* o = list->get(); ++list) {
        if (skip != 0 && addr_of(o->owner.get()) == skip) continue;
        h.shape = addr_of(o);
        CollShape2* sh = shape_of(o);
        const s32 hit = shape_slot<s32(CollShape2*, Vec4, Vec4)>(sh, 0x20)(sh, Vec4{ax, ay, az, ar},
                                                                            Vec4{mx, my, mz, 0.0f});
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

// @gow2 0023087c  the point query's report (the descriptor 0x528e58): the contact's (group, material) into the
// query's hit list (merged with an equal entry when the query says so; a new one while there are fewer than 64),
// by the material's kind (+5): 0 keeps the largest t, 1 multiplies by it, 2 adds it. Always goes on.
s32 coll_hit_list_report2() {
    CollQuery2& q = coll_query2();
    CollHit2& h = coll_hit2();
    auto* list = ptr<CollHitList2>(u32(q.data));
    const u8* mat = ptr<u8>(u32(h.material));
    const s32 count = list->count;
    s32 i = count;
    if (u32(q._20) != 0) {
        i = 0;
        if (count > 0) {
            const u32 id = *reinterpret_cast<const be<u32>*>(mat);
            for (; i < count; ++i) {
                const CollHitEntry2& e = list->e[i];
                if (u32(e.mat_id) != id) continue;
                const u32 group = h.shape ? u32(ptr<CollisionObj2>(u32(h.shape))->group) : 0u;
                if (u32(e.group) == group) break;
            }
        }
    }
    CollHitEntry2& e = list->e[i];
    if (i == count) {
        if (i == 0x40) return kCollContinue;
        auto* o = ptr<CollisionObj2>(u32(h.shape));
        e.group = o ? u32(o->group) : 0u;
        e.owner = o ? addr_of(o->owner.get()) : 0u;
        e.sum = 0.0f;
        e.mat_id = u32(*reinterpret_cast<const be<u32>*>(mat));
        e.scale = 1.0f;
        e.depth = 0.0f;
        list->count = s32(list->count) + 1;
    }
    const f32 t = h.t;
    switch (s8(mat[5])) {
        case 1: e.scale = f32(e.scale) * t; break;
        case 2: e.sum = f32(e.sum) + t; break;
        case 0: if (!(f32(e.depth) > t)) e.depth = t; break;
        default: break;
    }
    return kCollContinue;
}

}  // namespace gowc::engine

namespace gowc {

// @gow2 00231b64  the default level's objects in sphere table `table` at p (query category `category`, flags 8,
// the report coll_hit_list_report2 into `out`); the table in use goes back to the first one after
s32 coll_level_point_query2(s32 table, u32 category, engine::Vec4 p, u32 merge, CollHitList2* out) {
    out->count = 0;
    auto* l = ptr<engine::CollLevel2>(u32(g_006b9ce8));
    l->table = l->tables[table].get();
    CollQuery2& q = coll_query2();
    q._00 = category;
    q.report = engine::coll_hit_list_report2;
    q.flags = 8;
    q._10[2] = 0;
    q._20 = merge;
    q.mask = 0;
    q._10[0] = 0;
    q._10[1] = 0;
    q.data = addr_of(out);
    engine::level_hit_point2(ptr<engine::CollLevel2>(u32(g_006b9ce8)), p);
    l = ptr<engine::CollLevel2>(u32(g_006b9ce8));
    l->table = l->tables[0].get();
    return out->count;
}

}  // namespace gowc

namespace gowc {
u32 level_hit_segment2(u32 level, engine::Vec4 from, engine::Vec4 to) {
    return u32(engine::level_hit_segment2(ptr<engine::CollLevel2>(level), from, to));
}
void level_query_begin2(u32 level, engine::Vec4 at, f32 r) {
    engine::level_query_begin2(ptr<engine::CollLevel2>(level), at, r);
}
u32 level_hit_swept_sphere2(u32 level, engine::Vec4 from, engine::Vec4 move) {
    return u32(engine::level_hit_swept_sphere2(ptr<engine::CollLevel2>(level), from, move));
}
void level_query_end2(u32 level) { engine::level_query_end2(ptr<engine::CollLevel2>(level)); }
s32 level_touch_spheres2(f32 radius, u32 level, engine::Vec4 center) {
    return engine::level_touch_spheres2(radius, ptr<engine::CollLevel2>(level), center);
}
s32 level_touch_bounds2(f32 radius, u32 level, engine::Vec4 center) {
    return engine::level_touch_bounds2(radius, ptr<engine::CollLevel2>(level), center);
}
}  // namespace gowc

namespace gowc::engine {
// (PC test aid, b190: the warp-file line "collobjs x z r") every collision object of the default level whose sphere
// reaches within r of (x, z): its shape type and sphere, its owner instance and the owner's definition name
void coll_dump_near2(f32 x, f32 z, f32 r) {
    auto* l = ptr<CollLevel2>(u32(g_006b9ce8));
    if (u32(l->pairs_dirty) != 0) level_rebuild_pairs2(l);
    auto* objs = reinterpret_cast<bep<CollisionObj2>*>(reinterpret_cast<u8*>(l) + 0x3c);
    const s32 n = s32(u32(l->_1054));
    for (s32 i = 0; i < n; ++i) {
        CollisionObj2* o = objs[i].get();
        Vec4 sp{};
        if (!shape_slot<bool(CollShape2*, Vec4*)>(shape_of(o), 0x0c)(shape_of(o), &sp)) continue;
        if (std::hypot(sp.x - x, sp.z - z) > r + sp.w) continue;
        const u32 type = shape_slot<u32(CollShape2*)>(shape_of(o), 0x08)(shape_of(o));
        const u32 own = addr_of(o->owner.get());
        const u32 odef = own ? u32(*ptr<be<u32>>(own + 0x1c)) : 0u;
        std::fprintf(stderr, "collobj %d obj %08x st %04x type %u sphere %.0f %.0f %.0f r %.0f own %08x %s\n", i, addr_of(o),
                     u32(u16(o->state)), type, f32(sp.x), f32(sp.y), f32(sp.z), f32(sp.w), own, odef ? ptr<const char>(odef + 8) : "-");
    }
    std::fprintf(stderr, "collobjs %d in the level\n", n);
    auto* pre = reinterpret_cast<bep<CollisionObj2>*>(reinterpret_cast<u8*>(l) + 0x83c);
    for (s32 i = 0; i < s32(u32(l->_1058)); ++i) {   // the listed (always tested) objects
        CollisionObj2* o = pre[i].get();
        const u32 own = addr_of(o->owner.get());
        const u32 odef = own ? u32(*ptr<be<u32>>(own + 0x1c)) : 0u;
        std::fprintf(stderr, "collpre %d obj %08x st %04x shape %08x own %08x %s\n", i, addr_of(o), u32(u16(o->state)),
                     addr_of(o->shape.get()), own, odef ? ptr<const char>(odef + 8) : "-");
    }
}
}  // namespace gowc::engine
