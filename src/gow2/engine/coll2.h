// SuperMedo God of War Collection PC - GOW2's collision query and contact. They are the storage of
// engine::g_coll_query / g_coll_hit (GOW2 0x6b9cec / 0x6b9d10), with GOW2's layouts: the query is 0x24 bytes (one
// word less than GOW1's CollQuery) and the contact has no group word (its material is at +0x28, GOW1 +0x2c).
#pragma once
#include "gow1/engine/collision.h"
#include "gow1/engine/object.h"


namespace gowc {

struct CollQuery2 {
    be<u32> _00;              // 0x00 category
    be<u32> mask;             // 0x04
    bfn<s32()> report;        // 0x08
    be<u32> flags;            // 0x0c
    be<u32> _10[3];           // 0x10
    be<u32> data;             // 0x1c what the report works on
    be<u32> _20;              // 0x20
};
GOWC_SIZE(CollQuery2, 0x24);

struct CollHit2 {
    engine::Vec4 point;       // 0x00
    engine::Vec4 normal;      // 0x10
    be<f32> t;                // 0x20
    be<u32> shape;            // 0x24 the collision object hit (engine::CollisionObj2; GOW1 keeps its owner here)
    be<u32> material;         // 0x28 its material record (+0 id, +5 the hit list's kind)
    be<u32> _2c;              // 0x2c
    be<u16> _30, _32;         // 0x30
};
GOWC_SIZE(CollHit2, 0x34);

// the hit list a point query fills (coll_level_point_query2 with coll_hit_list_report2): one entry per
// (object group, material), at most 64
struct CollHitEntry2 {
    be<u32> group;            // 0x00 the collision object's group (+0x48: the world's level)
    be<u32> owner;            // 0x04 its owner
    be<u32> mat_id;           // 0x08 the material's id (its first word)
    be<f32> depth;            // 0x0c kind 0: the largest t
    be<f32> scale;            // 0x10 kind 1: the product of the t's (starts at 1)
    be<f32> sum;              // 0x14 kind 2: the sum of the t's
};
GOWC_SIZE(CollHitEntry2, 0x18);
struct CollHitList2 {
    be<s32> count;            // 0x00
    CollHitEntry2 e[64];      // 0x04
};

// @gow2 00231b64 (src/gow2/engine/coll_level.cpp): the default level's objects in sphere table `table` at
// point p, listed into `out` (merge: entries of the same group and material share one); returns the count
s32 coll_level_point_query2(s32 table, u32 category, engine::Vec4 p, u32 merge, CollHitList2* out);

inline CollQuery2& coll_query2() { return *reinterpret_cast<CollQuery2*>(&engine::g_coll_query); }
inline CollHit2& coll_hit2() { return *reinterpret_cast<CollHit2*>(&engine::g_coll_hit); }

// (src/gow2/engine/coll_level.cpp, on the default level's address) GOW1 level_hit_segment / level_query_begin /
// level_query_end
u32 level_hit_segment2(u32 level, engine::Vec4 from, engine::Vec4 to);   // 0x2321e4
void level_query_begin2(u32 level, engine::Vec4 at, f32 r);             // 0x230230
u32 level_hit_swept_sphere2(u32 level, engine::Vec4 from, engine::Vec4 move);   // 0x231c34 (GOW1 level_hit_swept_sphere)
void level_query_end2(u32 level);                                       // 0x22f75c
s32 level_touch_spheres2(f32 radius, u32 level, engine::Vec4 center);   // 0x2303bc (GOW1 level_touch_spheres)
s32 level_touch_bounds2(f32 radius, u32 level, engine::Vec4 center);    // 0x230634 (GOW1 level_touch_bounds)

}  // namespace gowc
