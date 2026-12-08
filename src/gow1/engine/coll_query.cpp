// SuperMedo God of War Collection PC - decompiled GOW1: the level's collision queries (see coll_query.h).
// The Level type and level_candidates are in level_sets.cpp.
#include <cmath>

#include "gow1/engine/coll_query.h"
#include "gow1/engine/sphere_table.h"

namespace gowc::engine {

// level_sets.cpp
struct Level;
void level_rebuild_pairs(Level* l);                                                     // 0x13de94
bep<CollisionObj>* level_candidates(Level* l, Vec4 sphere, const be<u32>* mask);        // 0x13df5c

namespace {

// The parts of the default level (Level, level_sets.cpp) these queries touch: its collision object
// array at 0x3c holds, from entry 0x200 on (+0x83c), first the `listed` shapes every query sees, then
// the candidates of the last search, null-terminated.
struct LevelQueryState {          // at Level+0x1050
    be<s32> listed;               // 0x1050 shapes always listed (the sheets)
    bep<SphereTable> table;       // 0x1054 the table searched
    be<u32> pairs_dirty;          // 0x1058 the tables are rebuilt before the next search
    be<u32> cached;               // 0x105c 1 between level_query_begin and level_query_end
};
GOWC_SIZE(LevelQueryState, 0x10);

LevelQueryState* state(ObjClass* level) {
    return reinterpret_cast<LevelQueryState*>(reinterpret_cast<u8*>(level) + 0x1050);
}
bep<CollisionObj>* query_list(ObjClass* level) {
    return reinterpret_cast<bep<CollisionObj>*>(reinterpret_cast<u8*>(level) + 0x83c);
}

// CollShapeVt query_begin / query_end: the start of a batch of tests around a sphere (the sheet shape
// 0x1a9908 finds the first node of its tree there) and its end (the sheet's 0x1a71b0 resets it)
void shape_query_begin(CollShape* s, Vec4 at, f32 r) { s->vt->query_begin(s, at, r); }
void shape_query_end(CollShape* s) { s->vt->query_end(s); }

// the contact fields every query clears before it starts (CollHit::part is left as it is)
void clear_hit(CollHit& h) {
    h.t = 3.40282347e38f;   // (the float at 0x52bbe8)
    h.group = 0;
    h.instance = nullptr;
    h.joint = 0;
    h.material = 0;
    h._30 = 0;
    h.joint2 = 0;
}

}  // namespace

// @gow1 0013e1d0
void level_query_begin(ObjClass* level, Vec4 at, f32 r) {
    LevelQueryState* st = state(level);
    if (u32(st->pairs_dirty) != 0) level_rebuild_pairs(reinterpret_cast<Level*>(level));
    bep<CollisionObj>* list = query_list(level);
    for (s32 i = 0; i < s32(st->listed); ++i) {
        CollShape* sh = list[i]->shape.get();
        shape_query_begin(sh, Vec4{at.x, at.y, at.z, at.w}, r);
    }
    const s32 listed = s32(st->listed);
    const Vec4 sphere{at.x, at.y, at.z, r};
    st->cached = 1;
    const s32 n = sphere_table_query_masked(st->table.get(), sphere, reinterpret_cast<be<u32>*>(list + listed),
                                            0x200 - listed, &g_coll_query._00);
    list[n + s32(st->listed)] = nullptr;
}

// @gow1 0013d2cc
void level_query_end(ObjClass* level) {
    LevelQueryState* st = state(level);
    bep<CollisionObj>* list = query_list(level);
    for (s32 i = 0; i < s32(st->listed); ++i) {
        CollShape* sh = list[i]->shape.get();
        shape_query_end(sh);
    }
    st->cached = 0;
}

namespace {

// The loop the segment and sphere tests share: every candidate in `sphere` (but the skipped instance)
// tested by `test(shape)`; the results or'ed, stopping at kCollStop. With query flag 2 the nearest contact
// (by CollHit::t) is kept and left in g_coll_hit. On the PS3 the kept contact lives in registers that are
// not set before the first nearer contact; the part word's register held the flag value (2) until then. A
// shape that reports a contact with t >= FLT_MAX would restore those; the copy of the cleared contact
// stands in for them.
template <class Test>
s32 nearest_hits(ObjClass* level, Vec4 sphere, Test test) {
    CollHit& h = g_coll_hit;
    CollQuery& q = g_coll_query;
    f32 best = 3.40282347e38f;
    clear_hit(h);
    const u32 nearest = u32(q.flags) & 2;
    bep<CollisionObj>* list = level_candidates(reinterpret_cast<Level*>(level), sphere, &q._00);
    const u32 skip = q._10[1];
    CollHit kept = h;
    kept.part = nearest;
    s32 r = 0;
    for (; CollisionObj* o = list->get(); ++list) {
        const u32 inst = addr_of(o->owner.get());
        if (skip != 0 && skip == inst) continue;
        h.instance = o->owner.get();
        h.group = u32(o->group);
        const s32 hit = test(o->shape.get());
        r |= hit;
        if (hit == 0) continue;
        if (nearest != 0 && !(f32(h.t) >= best)) {
            best = h.t;
            kept = h;
        }
        if (hit == kCollStop) {
            r = kCollStop;
            break;
        }
    }
    if (nearest != 0 && r != 0) {
        h = kept;
        h.t = best;
    }
    return r;
}

}  // namespace

// @gow1 0013f5f4
s32 level_hit_segment(ObjClass* level, Vec4 from, Vec4 to) {
    const f32 fx = from.x, fy = from.y, fz = from.z;
    const f32 tx = to.x, ty = to.y, tz = to.z;
    const f32 dy = fy - ty;
    const f32 dx = fx - tx;
    const f32 dz = fz - tz;
    const f32 len2 = std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy));
    if (!(len2 >= 0.0001f)) return 0;   // (also for NaN)
    const Vec4 sphere{(fx + tx) * 0.5f, (fy + ty) * 0.5f, (fz + tz) * 0.5f, std::sqrt(len2) * 0.5f};
    return nearest_hits(level, sphere, [&](CollShape* sh) {
        return sh->vt->hit_segment(sh, Vec4{fx, fy, fz, 1.0f}, Vec4{tx, ty, tz, 1.0f});
    });
}

// @gow1 0013fbfc
s32 level_hit_swept_sphere(ObjClass* level, Vec4 from, Vec4 move) {
    const f32 ax = from.x, ay = from.y, az = from.z, ar = from.w;
    const f32 mx = move.x, my = move.y, mz = move.z;
    const f32 len = std::sqrt(std::fmaf(mz, mz, std::fmaf(mx, mx, my * my)));
    const Vec4 sphere{std::fmaf(mx, 0.5f, ax), std::fmaf(my, 0.5f, ay), std::fmaf(mz, 0.5f, az),
                      std::fmaf(len, 0.5f, ar)};
    return nearest_hits(level, sphere, [&](CollShape* sh) {
        return sh->vt->hit_sphere2(sh, Vec4{ax, ay, az, ar}, Vec4{mx, my, mz, 0.0f});
    });
}

// @gow1 0013ff28
s32 level_hit_sphere(ObjClass* level, Vec4 center, f32 radius) {
    if (!(radius >= 1e-10f)) return 0;   // (the float at 0x4ff528; also for NaN)
    const f32 cx = center.x, cy = center.y, cz = center.z;
    return nearest_hits(level, Vec4{cx, cy, cz, radius}, [&](CollShape* sh) {
        return sh->vt->hit_sphere(sh, Vec4{cx, cy, cz, 1.0f}, radius);
    });
}

// @gow1 0013e35c
s32 level_touch_spheres(ObjClass* level, Vec4 center, f32 radius) {
    const f32 cx = center.x, cy = center.y, cz = center.z;
    CollHit& h = g_coll_hit;
    CollQuery& q = g_coll_query;
    clear_hit(h);
    bep<CollisionObj>* list = level_candidates(reinterpret_cast<Level*>(level), Vec4{cx, cy, cz, radius}, &q._00);
    const u32 skip = q._10[1];
    s32 count = 0;
    for (; CollisionObj* o = list->get(); ++list) {
        const u32 inst = addr_of(o->owner.get());
        if (skip != 0 && skip == inst) continue;
        ++count;
        h.instance = o->owner.get();
        h.group = u32(o->group);
        CollShape* sh = o->shape.get();
        if (sh->vt->touch_spheres(sh, Vec4{cx, cy, cz, 1.0f}, radius) == kCollStop) break;
    }
    return count;
}

// @gow1 0013d404
void level_toggle_bit(ObjClass* level, u32 bit) {
    auto& w = *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(level) + 0x1060);
    bit &= 0x3f;   // (slw: shifts of 32..63 give 0)
    w = u32(w) ^ (bit < 32 ? 1u << bit : 0u);
}

namespace {
// CollShapeVt slots 0x34-0x48 (typed as no-arg no-ops in collision.h): the shapes of these classes take
// the arguments below
template <class F>
F listed_slot(CollShape* sh, u32 offset) {
    return reinterpret_cast<F>(reinterpret_cast<void* const*>(sh->vt.get())[offset / 4]);
}
}  // namespace

// @gow1 0013d41c
void level_listed_slot34(ObjClass* level) {
    bep<CollisionObj>* list = query_list(level);
    for (s32 i = 0; i < s32(state(level)->listed); ++i) {
        CollShape* sh = list[i]->shape.get();
        sh->vt->_slots_34[0](sh);
    }
}

// @gow1 0013d4a8
void level_listed_slot40(ObjClass* level, u32 arg) {
    bep<CollisionObj>* list = query_list(level);
    for (s32 i = 0; i < s32(state(level)->listed); ++i) {
        CollShape* sh = list[i]->shape.get();
        listed_slot<void (*)(CollShape*, u32)>(sh, 0x40)(sh, arg);
    }
}

// @gow1 0013d610
void level_listed_slot48(ObjClass* level, u32 of) {
    bep<CollisionObj>* list = query_list(level);
    for (s32 i = 0; i < s32(state(level)->listed); ++i) {
        CollisionObj* o = list[i].get();
        if (of != 0 && u32(o->group) != of) continue;
        CollShape* sh = o->shape.get();
        sh->vt->_slots_34[5](sh);
    }
}

// @gow1 0013e834
s32 level_listed_extent(ObjClass* level, Vec4* min, Vec4* max) {
    const f32 big = 3.40282347e38f;   // (the float at 0x52bbe8)
    *min = Vec4{big, big, big, 1.0f};
    *max = Vec4{-big, -big, -big, 1.0f};
    bep<CollisionObj>* list = query_list(level);
    for (s32 i = 0; i < s32(state(level)->listed); ++i) {
        CollShape* sh = list[i]->shape.get();
        listed_slot<void (*)(CollShape*, Vec4*, Vec4*)>(sh, 0x3c)(sh, min, max);
    }
    return s32(state(level)->listed);
}

// @gow1 0013e5e0
s32 level_touch_bounds(ObjClass* level, Vec4 center, f32 radius) {
    const f32 cx = center.x, cy = center.y, cz = center.z;
    CollHit& h = g_coll_hit;
    CollQuery& q = g_coll_query;
    clear_hit(h);
    bep<CollisionObj>* list = level_candidates(reinterpret_cast<Level*>(level), Vec4{cx, cy, cz, radius}, &q._00);
    const u32 skip = q._10[1];
    s32 count = 0;
    for (; CollisionObj* o = list->get(); ++list) {
        const u32 inst = addr_of(o->owner.get());
        if (skip != 0 && skip == inst) continue;
        CollShape* sh = o->shape.get();
        Vec4 b;
        if (!sh->vt->bounds(sh, &b)) continue;
        const f32 bx = b.x, by = b.y, bz = b.z;
        const f32 ny = cy - by;
        const f32 nx = cx - bx;
        const f32 nz = cz - bz;
        h.point.x = bx;
        h.point.y = by;
        h.point.z = bz;
        h.group = u32(o->group);
        h.instance = o->owner.get();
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
        h.joint = u16(sh->vt->joint(sh));
        const s32 res = q.report();
        if (res == kCollContinue) continue;
        ++count;
        if (res == kCollStop) break;
    }
    return count;
}

// segment_closest_points (0x14ce60, GOW2 0x23f658) moved to src/engine/engine/segment_closest.cpp

}  // namespace gowc::engine

