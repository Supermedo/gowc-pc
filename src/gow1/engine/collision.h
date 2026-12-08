// SuperMedo God of War Collection PC - decompiled GOW1: collision shapes.
//
// A collision object (CollisionObj, an Obj of its own class) owns one shape. The shape class used by the
// level data (CollisionMesh, vtable 0x4d5100) is a set of spheres ("vertices", each following a joint of
// the owner's skeleton) and convex hulls given by planes, grouped per joint. Every query goes through two
// globals: the caller fills g_coll_query (filter mask, flags and a report callback) and each contact is
// written to g_coll_hit before the callback runs. The callback returns kCollContinue to look for more
// contacts, kCollStop to stop; anything else counts the contact.
#pragma once
#include "gowc/types.h"
#include "gow1/engine/object.h"

namespace gowc::engine {

// what a report callback returns
constexpr s32 kCollContinue = 11;   // ignore this contact, keep looking
constexpr s32 kCollStop = 12;       // stop the query

// query flags (CollQuery::flags)
enum : u32 {
    kCollQueryDepth = 0x8,       // compute penetration depth of point tests
    kCollQuerySkipMesh = 0x4,    // sphere queries ignore meshes
};

// 0x563988: the query being run (game code fills it before calling a shape)
struct CollQuery {
    be<u32> _00;
    be<u32> mask;              // 0x04 materials whose flags (at g_coll_material_flags) share a bit are ignored
    bfn<s32()> report;         // 0x08 s32 report(void), reads g_coll_hit
    be<u32> flags;             // 0x0c kCollQuery*
    be<u32> _10[6];            // 0x10
};
GOWC_SIZE(CollQuery, 0x28);

// 0x5639b0: the contact being reported
struct CollHit {
    Vec4 point;                // 0x00
    Vec4 normal;               // 0x10
    be<f32> t;                 // 0x20 distance / depth along the query
    bep<void> instance;        // 0x24 owner of the shape that was hit
    be<u32> group;             // 0x28 CollisionObj::group of that shape
    be<u32> material;          // 0x2c material record (0: none)
    be<u32> _30;               // 0x30
    be<u16> joint;             // 0x34
    be<u16> joint2;            // 0x36
    be<u32> part;              // 0x38
};
GOWC_SIZE(CollHit, 0x3c);

struct CollMaterial {
    u8 _unk_00[0x20];
    u8 directional;            // 0x20 the hull is entered along one direction only
    s8 dir[3];                 // 0x21 that direction (x, y, z)
};

// A copy of a collision resource (type 0x11) made by the level loader.
struct CollResource {
    be<u32> type;              // 0x00 0x11
    be<u32> _04;
    be<u32> _08;
    bep<u8> data;              // 0x0c
    bep<u8> data2;             // 0x10
};
GOWC_SIZE(CollResource, 0x14);

struct CollShape;

// PS3 vtable layout of the shape base class (0x4d51a8; 23 slots)
struct CollShapeVt {
    void (*dtor)(CollShape* self);                                          // 0x00
    void (*destroy)(CollShape* self);                                       // 0x04 dtor + free
    u32 (*type)(CollShape* self);                                           // 0x08
    bool (*bounds)(CollShape* self, Vec4* sphere);                          // 0x0c world bounding sphere
    u32 (*joint)(CollShape* self);                                          // 0x10
    s32 (*hit_segment)(CollShape* self, Vec4 from, Vec4 to);                // 0x14
    s32 (*hit_sphere)(CollShape* self, Vec4 center, f32 radius);            // 0x18
    s32 (*hit_sphere2)(CollShape* self, Vec4 center, Vec4 extra);           // 0x1c
    s32 (*hit_point)(CollShape* self, Vec4 point);                          // 0x20
    s32 (*collide)(CollShape* self, CollShape* other, CollQuery* qa, CollQuery* qb);   // 0x24
    s32 (*touch_spheres)(CollShape* self, Vec4 center, f32 radius);         // 0x28
    // a batch of tests around a sphere starts / ends (the sheet shape finds the first node of its tree there
    // and resets it after; no-ops in the other classes)
    void (*query_begin)(CollShape* self, Vec4 at, f32 radius);              // 0x2c
    void (*query_end)(CollShape* self);                                     // 0x30
    void (*_slots_34[6])(CollShape* self);                                  // 0x34 no-ops in every class
    // the render frame's visibility passes over the default level's always-listed shapes (no-ops but in the
    // sheet shape 0x4d6048): a new frame, one view's pass (its +0x3b0 bits), a view without a camera, a
    // view's camera position
    void (*view_begin)(CollShape* self);                                    // 0x4c
    void (*view_pass)(CollShape* self, u32 view_bits);                      // 0x50
    void (*view_no_camera)(CollShape* self, u32 view_bits);                 // 0x54
    void (*view_at)(CollShape* self, Vec4 eye, u32 view_bits);              // 0x58
};

struct CollisionObj;

struct CollShape {
    bep<const CollShapeVt> vt;     // 0x00
    bep<CollisionObj> owner;       // 0x04
};

// The level-data shape (0x90 bytes). Its arrays point into the shape resource.
struct CollisionMesh : CollShape {
    Vec4 local_sphere;             // 0x08 bounding sphere around the joint
    Vec4 sphere;                   // 0x18 world bounding sphere (bounds())
    be<u32> joint_index;           // 0x28
    be<u32> _2c;                   // 0x2c from the definition (+0x10)
    be<u32> kind;                  // 0x30 type(); 4 = sphere set
    be<u32> num_spheres;           // 0x34
    be<u32> num_groups;            // 0x38 hulls
    be<u32> num_materials;         // 0x3c
    be<u32> material_stride;       // 0x40
    bep<u8> materials;             // 0x44
    bep<u8> sphere_joint;          // 0x48 per sphere
    bep<u8> sphere_part;           // 0x4c
    bep<u8> sphere_material;       // 0x50
    bep<Vec4> spheres;             // 0x54 local (w = radius)
    bep<u8> group_count;           // 0x58 planes per hull
    bep<u8> group_joint;           // 0x5c
    bep<u8> group_part;            // 0x60
    bep<u8> _64;
    bep<u8> group_material;        // 0x68
    bep<Vec4> planes;              // 0x6c local
    be<u32> has;                   // 0x70 1: spheres, 2: hulls
    u8 _pad74[4];
    be<u64> stamp;                 // 0x78 g_xform_stamp of the world arrays
    bep<Vec4> world_spheres;       // 0x80
    bep<Vec4> world_planes;        // 0x84
    be<s32> frame;                 // 0x88 g_frame of the last refresh
    u8 _pad8c[4];
};
GOWC_SIZE(CollisionMesh, 0x90);

// The collision object (0x50 bytes) that hangs under an Instance.
struct CollisionObj : Obj {
    be<u32> _20[3];                // 0x20
    be<u32> _2c;                   // 0x2c 2
    be<u32> _30[5];                // 0x30
    be<u32> _44;                   // 0x44
    bep<CollShape> shape;          // 0x48
    be<u32> group;                 // 0x4c from class 27's manager (slot 0x48)
    // 0x20..0x48 is the object's CollQuery (category in _00, the report callback in _08) as the pair
    // collision passes it to CollShapeVt::collide
    CollQuery* query() { return reinterpret_cast<CollQuery*>(_20); }
};
GOWC_SIZE(CollisionObj, 0x50);

// collision scratch state (0x699544)
struct CollHeapEntry {             // contacts sorted by distance (collide_sphere_set)
    be<f32> key;
    Vec4 point;
    Vec4 normal;
    be<u32> material;
    be<u16> a, b;
};
GOWC_SIZE(CollHeapEntry, 0x2c);
struct CollHeapEntry2 {            // spheres sorted by distance (collision_mesh_hit_sphere)
    be<f32> key;
    be<u16> index;                 // loop index
    be<u16> sphere;
    be<u16> _08;
    u8 _pad[2];
};
GOWC_SIZE(CollHeapEntry2, 0xc);
struct CollSpherePair {           // two touching spheres (collide_spheres_spheres)
    be<f32> key;
    be<u16> joint_a;               // index into a's sphere_joint / sphere_part
    be<u16> joint_b;
    be<u16> sphere_a;              // index into a's world spheres / sphere_material
    be<u16> sphere_b;
};
GOWC_SIZE(CollSpherePair, 0xc);
struct CollHullContact {          // a sphere of a against a face of a hull of b (collide_meshes)
    be<f32> key;                   // depth
    be<u16> joint_a;               // index into a's sphere_joint / sphere_part
    be<u16> hull;                  // b's hull (group_count / group_joint / group_part)
    be<u16> sphere_a;              // a's world sphere / sphere_material
    be<u16> plane;                 // b's face (world plane / group_material)
    be<u16> _0c;
    be<u16> first_plane;           // the hull's first plane
};
GOWC_SIZE(CollHullContact, 0x10);
struct CollScratch {
    be<s32> count;                 // 0x0000 next free entry (entry 0 is unused)
    CollHeapEntry e[256];          // 0x0004
    bep<u8> buffer;                // 0x2c04 0x4000-byte work buffer, allocated on first use
    be<s32> count2;                // 0x2c08
    CollHeapEntry2 e2[256];        // 0x2c0c
    be<s32> count3;                // 0x380c
    CollHullContact e3[256];       // 0x3810 contacts sorted by depth (collide_meshes)
};
GOWC_SIZE(CollScratch, 0x4810);
GOWC_OFFSET(CollScratch, buffer, 0x2c04);
GOWC_OFFSET(CollScratch, e2, 0x2c0c);

extern CollQuery g_coll_query;     // 0x563988
extern CollHit g_coll_hit;         // 0x5639b0
extern be<u32> g_coll_material_flags;   // 0x5639f0 offset of the flag word in a material record
extern CollScratch g_coll_scratch; // 0x699544

extern const CollShapeVt g_coll_shape_vt;   // 0x4d51a8 (base, functions at 0x388e9c)
extern const CollShapeVt g_coll_mesh_vt;    // 0x4d5100

// the base class's own slots (collision.cpp)
void shape_destruct(CollShape* s);              // 0x388f30
void shape_destroy(CollShape* s);               // 0x388f00
bool shape_no_bounds(CollShape* s, Vec4* sphere);   // 0x388e9c
u32 shape_no_joint(CollShape* s);               // 0x388ea4
u32 collision_mesh_kind(CollShape* s);          // 0x388ef0
u32 collision_mesh_joint(CollShape* s);         // 0x388ef8
void shape_nop(CollShape* s);                   // 0x388eac..0x388ed4

// shape vs shape, by CollisionMesh::has of both (0x4d5160)
using CollPairFn = s32 (*)(CollisionMesh* a, CollisionMesh* b, CollQuery* qa, CollQuery* qb);
extern const CollPairFn g_coll_pair[4][4];

CollisionObj* collision_obj_create(const ObjDef* def);                                 // 0x168a64
// a collision handler (0x28 bytes): copied into an object's listener by coll_handler_set
struct CollHandler {
    be<u32> flags;              // 0x00
    be<u32> _04;
    be<u32> callback;           // 0x08 a function descriptor (bfn)
    be<u32> _0c, _10;
    bep<u8> object;             // 0x14 the instance whose listener gets it
    be<u32> _18, _1c, _20, _24;
};
static_assert(sizeof(CollHandler) == 0x28);
s32 coll_handler_set(void* level, const CollHandler* h);   // 0x13d360 0: set, 1: the object has no listener

void collision_mesh_construct(CollisionMesh* m, const ObjDef* def, CollisionObj* owner);   // 0x16840c / 0x16880c
void collision_mesh_destruct(CollisionMesh* m);                                        // 0x166e60 / 0x166f48
void collision_mesh_destroy(CollisionMesh* m);                                         // 0x166ec8
bool collision_mesh_bounds(CollisionMesh* m, Vec4* sphere);                            // 0x1676d4
void collision_mesh_refresh(CollisionMesh* m);                                         // 0x168088
void collision_mesh_transform(CollisionMesh* m);                                       // 0x1678d8
s32 collision_mesh_collide(CollisionMesh* m, CollShape* other, CollQuery* qa, CollQuery* qb);   // 0x16814c
s32 collision_mesh_hit_sphere(CollisionMesh* m, Vec4 c, f32 r);                        // 0x16af80
s32 collision_mesh_hit_point(CollisionMesh* m, Vec4 p);                                // 0x16ab10
s32 collision_mesh_touch_spheres(CollisionMesh* m, Vec4 c, f32 r);                     // 0x16a6b4
s32 collision_mesh_hit_segment(CollisionMesh* m, Vec4 from, Vec4 to);                  // 0x168bb8
s32 collision_mesh_hit_sphere2(CollShape* s, Vec4 c, Vec4 extra);                      // 0x166798 (never hits)
f32 coll_hull_depth(Vec4 p, const CollMaterial* mat, const Vec4* planes, u32 n);       // 0x16a924

// shape pairs (entries of g_coll_pair)
s32 collide_bounds_vs_sphere_set(CollisionMesh* m, CollShape* other, CollQuery* qa, CollQuery* qb);   // 0x1667b0
s32 collide_sphere_set(CollisionMesh* m, CollShape* other, CollQuery* qa, CollQuery* qb);             // 0x166fb0
s32 collide_bounds_bounds(CollisionMesh* a, CollisionMesh* b, CollQuery* qa, CollQuery* qb);          // 0x1669c8
s32 collide_spheres_spheres(CollisionMesh* a, CollisionMesh* b, CollQuery* qa, CollQuery* qb);        // 0x16a4b8
s32 collide_meshes(CollisionMesh* a, CollisionMesh* b, CollQuery* qa, CollQuery* qb);                 // 0x16c02c
s32 collide_meshes_swapped(CollisionMesh* a, CollisionMesh* b, CollQuery* qa, CollQuery* qb);         // 0x16c868
s32 collide_meshes_ordered(CollisionMesh* a, CollisionMesh* b, CollQuery* qa, CollQuery* qb);         // 0x16c824

// geometry helpers and contact reports
void collision_shape_skin_owner(CollShape* s);                                         // 0x1686d8 (unused)
s32 coll_segment_sphere(Vec4 p, Vec4 d, Vec4 c, f32 r, s32 fill_hit);                  // 0x169768
s32 coll_plane_plane(Vec4 a, Vec4 b, Vec4* point, Vec4* dir);                          // 0x1698e4
s32 coll_three_planes(Vec4 a, Vec4 b, Vec4 c, Vec4* out);                              // 0x169af4
s32 coll_segment_cylinder(Vec4 p, Vec4 d, Vec4 c, Vec4 axis, f32 r, s32 fill_hit);     // 0x16b5c4
s32 coll_report_sphere_pair(CollisionMesh* a, CollisionMesh* b, CollQuery* qa, CollQuery* qb, const CollSpherePair* e);   // 0x16a11c
s32 coll_report_sphere_hull(CollisionMesh* a, CollisionMesh* b, CollQuery* qa, CollQuery* qb, const CollSpherePair* e);   // 0x169c54
s32 coll_report_sphere_face(CollisionMesh* a, CollisionMesh* b, CollQuery* qa, CollQuery* qb, const CollHullContact* e);  // 0x16b848

void coll_resource_copy(CollResource* r, const u8* data);                              // 0x1682ac / 0x16835c
void coll_resource_copy2(CollResource* r, const u8* data);                             // 0x168664
void coll_resource_free(CollResource* r);                                              // 0x166930 / 0x16697c

void level_push_entered(void* level, u32 value);                                       // 0x13d1a4
void level_pop_entered(void* level, u32 value);                                        // 0x13d1d4
void level_entered_notify(void* level, void* of);                                      // 0x13d544
void level_note_resource(void* level, u32 tag);                                        // 0x13d2b0
u32 level_bitfield_offset(void* level, const char* name);                              // 0x13d9d0
void level_bind_coll_fields();                                                         // 0x13e948
ObjHdr* collision_record_load(ObjClass* c, void* record, void* payload);               // 0x140624

}  // namespace gowc::engine
