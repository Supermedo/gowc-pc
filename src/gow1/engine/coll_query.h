// SuperMedo God of War Collection PC - decompiled GOW1: the level's collision queries (file in
// engine/). Every wall / ground / line test of the game goes through these: they pick the default level's
// collision objects whose bounding spheres touch the query's area (level_candidates, level_sets.cpp) and ask
// each one's shape. The caller fills g_coll_query (mask, report callback, flags, the instance to skip in
// _10[1]) first; contacts land in g_coll_hit (collision.h).
//
// A batch of tests in one place is bracketed by level_query_begin / level_query_end: begin collects the
// candidates once for a sphere around the place (and tells the level's always-listed shapes, the sheets,
// where to look) and every test until end reuses that list.
#pragma once
#include "gowc/types.h"
#include "gow1/engine/collision.h"

namespace gowc::engine {

struct ObjClass;

// 0x13e1d0  collect the candidates in the sphere (at, r) for the tests that follow
void level_query_begin(ObjClass* level, Vec4 at, f32 r);
// 0x13d2cc  end of the batch: the listed shapes forget the area, the candidates are searched again per test
void level_query_end(ObjClass* level);
// 0x13f5f4  the segment from-to against the candidates' shapes (shape slot 0x14). Returns the or of the
// shapes' results (12 when one stopped the query, 0 when the segment is shorter than 0.01). With query flag
// 2 the nearest contact (by CollHit::t) is left in g_coll_hit.
s32 level_hit_segment(ObjClass* level, Vec4 from, Vec4 to);
// 0x13e5e0  the collision objects whose bounding spheres touch the sphere (center, radius): each one is
// reported (g_coll_hit = the bounds centre, the direction to `center`, t = bounds radius) to the query's
// callback without asking the shape. Returns the number of contacts the callback took.
s32 level_touch_bounds(ObjClass* level, Vec4 center, f32 radius);
// 0x13e35c: every candidate shape around `center` (but the skipped instance) tests its contacts with the
// sphere (CollShapeVt::touch_spheres, reported to the query); the number of shapes tested (up to a stop)
s32 level_touch_spheres(ObjClass* level, Vec4 center, f32 radius);
// 0x13fbfc: a sphere (`from`, radius from.w) swept by `move` against the candidates (CollShapeVt::hit_sphere2);
// 0x13ff28: a sphere against them (hit_sphere; 0 for radius < 1e-10). Both return the shapes' results or'ed
// (kCollStop on a stop) and, with query flag 2, leave the nearest contact in g_coll_hit.
s32 level_hit_swept_sphere(ObjClass* level, Vec4 from, Vec4 move);
s32 level_hit_sphere(ObjClass* level, Vec4 center, f32 radius);
// the always-listed shapes (the sheets): 0x13d404 toggles bit `bit` of Level+0x1060; 0x13d41c / 0x13d4a8 /
// 0x13d610 call their CollShapeVt slots 0x34 / 0x40 (with `arg`) / 0x48 (only those of group `of`, all for
// 0); 0x13e834 sets min/max to +/-FLT_MAX (w 1), lets every listed shape grow them (slot 0x3c) and returns
// the number of listed shapes
void level_toggle_bit(ObjClass* level, u32 bit);
void level_listed_slot34(ObjClass* level);
void level_listed_slot40(ObjClass* level, u32 arg);
void level_listed_slot48(ObjClass* level, u32 of);
s32 level_listed_extent(ObjClass* level, Vec4* min, Vec4* max);

// 0x14ce60  the closest points of the segments a0-a1 and b0-b1: their distance; *s / *t the parameters
// along each segment (0..1) and *on_a / *on_b the points (w interpolated as well)
f32 segment_closest_points(Vec4 a0, Vec4 a1, Vec4 b0, Vec4 b1, f32* s, f32* t, Vec4* on_a, Vec4* on_b);

}  // namespace gowc::engine
