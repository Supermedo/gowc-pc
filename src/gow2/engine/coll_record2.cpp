// SuperMedo God of War Collection PC - decompiled GOW2: collision records from a level file (class 16's level
// objects, slot 0x28; GOW1: src/gow1/engine/coll_record.cpp collision_record_load 0x140624). GOW2 picks the
// payload by its kind (low 12 bits of the first u16) instead of GOW1's "BallHull" / "mCDbgHdr" / "SheetHdr" tags:
//   0  a sheet (the level's triangle / quad mesh): a collision object (0x4c bytes) owning a sheet shape (0x3c)
//   1  a ball hull: a CollResource (type 0x10) remembered as the last hull
//   else  nothing
// The field table (GOW1's 40 named bitfields) has 49 entries (0x4bd228). Its offsets are noted on the default
// collision level as in GOW1 (+0x106c count, +0x1070 the fields) with four well-known bitfield offsets.
#include <cstdio>
#include <cmath>
#include <cstring>
#include <initializer_list>
#include <utility>

#include "engine/engine/coll_fields.h"
#include "gowc/arena.h"
#include "gow1/engine/collision.h"
#include "gow1/engine/coll_sheet.h"
#include "gow2/engine/coll_shape2.h"
#include "gow2/engine/coll2.h"
#include "engine/engine/sheet_cache.h"
#include "gow1/engine/level_file.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/object.h"
#include "gow1/engine/model.h"
#include "gow1/render/view.h"
#include "gow1/render/video.h"
#include "gow1/mem/heap.h"
#include "sdk/cxxrt.h"
#include "sdk/libc.h"

extern "C" {
extern const gowc::u8 g_004bd228[];   // the field sources (49 of 0x68 bytes: "bitfield0", ...)
extern char g_008228c8[];             // the name of the level being loaded
extern gowc::u8 g_0056bc90[0x30];     // a constants block (+0x28 the far distance)
extern gowc::u8 g_007efbbc[0xbd4];    // the collision scratch: +0x408 the segment heap's count, +0x40c its
                                      // 0xc-byte entries (GOW1 g_coll_scratch count2 / e2)
}

extern int g_ptdbg2;   // (n1 test aid, coll_level.cpp)
namespace gowc::engine {

void* default_collision_level();   // src/engine/engine/gow2_bridge.cpp (GOW2 0x6b9ce8)

bep<FieldTable> g_coll_fields2;        // @gow2 006b9d54
bep<CollResource> g_last_ball_hull2;   // @gow2 006b9d58
be<u32> g_coll_bitfield1_2;            // @gow2 006b9d48
be<u32> g_coll_bitfield2_2;            // @gow2 006b9d4c
be<u32> g_coll_bitfield3_2;            // @gow2 006b9d50
// (bitfield0's offset, GOW2 0x6b9d44, is GOW1's g_coll_material_flags; collision.cpp is not built for gow2)

namespace {

void swap16(u8* p) { std::swap(p[0], p[1]); }
void swap32(u8* p) {
    std::swap(p[0], p[3]);
    std::swap(p[1], p[2]);
}
void swap32s(u8* p, u32 n) {
    for (u32 i = 0; i < n; ++i) swap32(p + i * 4);
}
void swap_vec4s(u8* p, u32 n) {
    for (u32 i = 0; i < n; ++i) swap32s(p + i * 16, 4);
}
u16 load16(const u8* p) { return *reinterpret_cast<const be<u16>*>(p); }
void store16(u8* p, u16 v) { *reinterpret_cast<be<u16>*>(p) = v; }
u32 word(const u8* p, u32 off) { return *reinterpret_cast<const be<u32>*>(p + off); }
u16 half(const u8* p, u32 off) { return load16(p + off); }


}  // namespace

// ---- the field table's offsets on the default collision level

// @gow2 00230a8c  GOW1 level_bind_coll_fields 0x13e948 (its second half): the fields noted, the four offsets
void level_coll_fields_set2(u8* first, u32 n) {
    auto* level = static_cast<u8*>(default_collision_level());
    *reinterpret_cast<be<u32>*>(level + 0x106c) = n;
    *reinterpret_cast<be<u32>*>(level + 0x1070) = addr_of(first);
    g_coll_material_flags = level_bitfield_offset(level, "bitfield0");
    g_coll_bitfield1_2 = level_bitfield_offset(level, "bitfield1");
    g_coll_bitfield2_2 = level_bitfield_offset(level, "bitfield2");
    g_coll_bitfield3_2 = level_bitfield_offset(level, "bitfield3");
}

// @gow2 00230b00  GOW1 level_bind_coll_fields 0x13e948 (its first half; GOW2 does not check the table is there)
void level_bind_coll_fields2() {
    FieldTable* t = g_coll_fields2.get();
    u8* first = reinterpret_cast<u8*>(t->fields.first.get());
    u32 n = 0;
    if (first) n = t->fields.size();
    level_coll_fields_set2(first, n);
}

// ---- byte order

// @gow2 002c1b90  GOW1 sheet_hdr_swap 0x1d4924: a sheet payload's header
void sheet_hdr_swap2(u8* p) {
    for (u32 off = 0x04; off <= 0x2c; off += 4) swap32(p + off);
    for (u32 off = 0x30; off <= 0x36; off += 2) swap16(p + off);
    swap32(p + 0x38);
    for (u32 off = 0x3c; off <= 0x4e; off += 2) swap16(p + off);
    for (u32 off = 0x50; off <= 0x6c; off += 4) swap32(p + off);
}

namespace {
// the first halfword of a packed face: swapped, then rotated right four
void packed_head_swap(u8* p) {
    u16 v = load16(p);
    v = static_cast<u16>(v >> 8 | v << 8);
    store16(p, static_cast<u16>(v << 12 | v >> 4));
}
}  // namespace

// @gow2 002c25c4  a triangle (8 bytes: a packed halfword, three corners)
void packed_tri_swap2(u8* p) {
    packed_head_swap(p);
    swap16(p + 2);
    swap16(p + 4);
    swap16(p + 6);
}

// @gow2 002c253c  a quad (10 bytes: a packed halfword, four corners)
void packed_quad_swap2(u8* p) {
    packed_head_swap(p);
    swap16(p + 2);
    swap16(p + 4);
    swap16(p + 6);
    swap16(p + 8);
}

// @gow2 002c18fc  eight words at +0x0c..+0x28 byte-swapped (no caller in the PS3 build)
void words_0c_swap2(u8* p) { swap32s(p + 0x0c, 8); }

// @gow2 002c2040  GOW1 ball_hull_swap 0x1d4edc: a ball hull payload's header
void ball_hull_swap2(u8* p) {
    for (u32 off = 0x0c; off <= 0x58; off += 4) swap32(p + off);
}

// @gow2 002c2380  a ball hull entry whose fields are not described by the table: a word, the halfword at +6, eight
// words from +8
void ball_hull_entry_swap2(u8* e) {
    swap32(e);
    swap16(e + 6);
    swap32s(e + 8, 8);
}

// @gow2 0025dae4 @gow2 0025d9c0  GOW1 coll_resource_copy 0x1682ac: a resource of type 0x10 holding a copy of the payload
void ball_hull_copy2(CollResource* r, const u8* data) {
    r->type = 0x10;
    r->_04 = 0;
    r->_08 = 0;
    level_note_resource(default_collision_level(), word(data, 0x30));
    const u32 size = word(data, 0x0c);
    u8* copy = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), size, 0x10));
    r->data = copy;
    std::memcpy(copy, data, word(data, 0x0c));
    r->data2 = nullptr;
}

// @gow2 0025da70  (GOW1 coll_resource_copy2 0x168664) the second payload (its size at +0xc) copied to +0x10
void coll_resource_copy2_2(CollResource* r, const u8* data) {
    const u32 size = word(data, 0x0c);
    u8* copy = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), size, 0x10));
    r->data2 = copy;
    std::memcpy(copy, data, word(data, 0x0c));
}

// @gow2 0025c63c @gow2 0025c688  (GOW1 coll_resource_free) both payloads freed (the second only when there is one)
void coll_resource_free2(CollResource* r) {
    mem::free(r->data.get());
    if (r->data2) mem::free(r->data2.get());
}

// ---- the sheet shape

// CollisionObj2 and CollShapeVt2: src/gow2/engine/coll_shape2.h

// GOW2's sheet shape (0x3c bytes; GOW1 SheetShape 0x160)
struct SheetShape2 {
    bep<const CollShapeVt2> vt;   // 0x00
    bep<CollisionObj2> owner;     // 0x04
    bep<u8> data;                 // 0x08 the payload (copied unless the record keeps it)
    bep<u8> p50, p54, p58, p5c;   // 0x0c the payload's +0x50.. +0x5c parts
    bep<u8> tris;                 // 0x1c 8-byte triangles (+0x60): packed halfword, three corners
    bep<u8> quads;                // 0x20 10-byte quads (+0x64): packed halfword, four corners
    bep<u8> verts;                // 0x24 12-byte corners (+0x68)
    be<u32> _28;                  // 0x28 a material's size (or the count at +0x44)
    be<u16> _2c;                  // 0x2c
    bep<Vec4> tri_planes;         // 0x30
    bep<Vec4> quad_planes;        // 0x34
    bep<void> world_level;        // 0x38 slot 0x48 of the world
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(SheetShape2, tris, 0x1c);
GOWC_OFFSET(SheetShape2, _28, 0x28);
GOWC_OFFSET(SheetShape2, world_level, 0x38);
#pragma clang diagnostic pop
GOWC_SIZE(SheetShape2, 0x3c);

using VFn2 = void (*)();
// src/engine/engine/coll_shape_slots.cpp
u32 shape_zero(CollShape*);
void shape_view_pass(CollShape*, u32);
void shape_view_at(CollShape*, Vec4, u32);
Mat4* model_joint_world(Mat4* out, Model* m, s32 joint);   // 0x258024 (src/engine/engine/model_pose.cpp)
struct CollisionMesh2;
bool collision_mesh_bounds2(CollisionMesh2* m, Vec4* out);
extern const CollShapeVt2 g_coll_shape_vt2;
u32 c3ch_kind_6(void*);   // 0x428c0c (src/engine/engine/class3_track.cpp)
}  // namespace gowc::engine
namespace gowc::game {
u32 slot_ret0_c6(void*);                  // 0x428c24 (vslots_c6.cpp)
s32 sheet_no_point2(void*, u64, u64);     // 0x29db60 / 0x428c14 (vslots_c6.cpp)
}  // namespace gowc::game
namespace gowc::engine {
void shape_destruct2(CollShape2* s);   // 0x421660 (below)
void shape_destroy2(CollShape2* s);    // 0x421630 (below)
namespace {
// the base table's abstract slots: the PS3 table names __cxa_pure_virtual (0x390828) there
[[noreturn]] void shape_pure2() { sdk::pure_virtual_called(); }
}  // namespace
const CollShapeVt2 g_coll_shape_vt2 = {{   // GOW2 0x515f40 (GOW1 g_coll_shape_vt): the shape base's table, as the
                                           // PS3 table's descriptors give it
    reinterpret_cast<VFn2>(shape_destruct2), reinterpret_cast<VFn2>(shape_destroy2),   // 0x421660, 0x421630
    shape_pure2,                                                                        // 0x08 kind: pure
    reinterpret_cast<VFn2>(shape_zero), reinterpret_cast<VFn2>(shape_nop), reinterpret_cast<VFn2>(shape_zero),   // 0x4215f8,
                                                                                        // 0x421600, 0x421604
    shape_pure2, shape_pure2, shape_pure2, shape_pure2, shape_pure2, shape_pure2,       // 0x18..0x2c: pure
    reinterpret_cast<VFn2>(shape_view_at), reinterpret_cast<VFn2>(shape_view_pass),     // 0x42160c, 0x421618
    reinterpret_cast<VFn2>(shape_view_pass),                                            // 0x42161c
}};

// @gow2 00421660  (GOW1 shape_destruct 0x388f30) the shape base's destructor: back to the base table
void shape_destruct2(CollShape2* s) { s->vt = &g_coll_shape_vt2; }
// @gow2 00421630  (GOW1 shape_destroy 0x388f00) its deleting destructor
void shape_destroy2(CollShape2* s) {
    s->vt = &g_coll_shape_vt2;
    mem::free(s);
}
namespace {
const f32* vert(const SheetShape2* s, u32 i) { return reinterpret_cast<const f32*>(s->verts.get() + i * 12); }
f32 vx(const f32* v, u32 k) { return f32(reinterpret_cast<const be<f32>*>(v)[k]); }
}  // namespace

// ---- the sheet's kd tree and the face cache (segment tests; GOW1 coll_record.cpp, the shared cache in
// src/engine/engine/sheet_cache.h). GOW2's tree is p50 (+0xc) with the same 8-byte nodes; the leaf's face entries
// are in p5c (+0x18): bit 15 quad, the rest the index into tris (8 bytes: packed halfword, three corners) or quads
// (10 bytes: packed halfword, four corners). A face's material: p54 (+0x10) + (packed & 0xfff) * _28. GOW2 has no
// zone faces.

// @gow2 0029cfbc  (GOW1 sheet_face_kind 0x1a64d0) the kind of a face entry: 0 triangle, 1 quad, 2 a quad with
// three corners, 3 no face
u32 sheet_face_kind2(const SheetShape2* s, const be<u16>* entry) {
    const u32 e = *entry;
    const u32 i = e & 0x7fff;
    if (!(e & 0x8000)) return half(s->tris.get() + i * 8, 6) == 0xffff ? 3 : 0;
    const u8* q = s->quads.get() + i * 10;
    if (half(q, 6) == 0xffff) return 3;
    if (half(q, 8) == 0xffff) return 2;
    return 1;
}

namespace {
void corner_set2(Vec4& d, const f32* v) {
    d.x = vx(v, 0);
    d.y = vx(v, 1);
    d.z = vx(v, 2);
    d.w = 1.0f;
}
struct LeafBounds {
    f32 mn[4], mx[4];
    void grow(const Vec4& v) {
        const f32 c[4] = {v.x, v.y, v.z, v.w};
        for (int k = 0; k < 4; ++k) {
            mn[k] = mn[k] < c[k] ? mn[k] : c[k];
            mx[k] = mx[k] > c[k] ? mx[k] : c[k];
        }
    }
};
f32 coll_far2() { return *reinterpret_cast<const be<f32>*>(g_0056bc90 + 0x28); }
}  // namespace

// @gow2 0029d164  (GOW1 sheet_cache_leaf 0x1a6700) a leaf's faces unpacked into its cache blocks (owned by `owner`),
// and its bounds
void sheet_cache_leaf2(SheetShape2* s, void* owner, u8* node) {
    const u32 slot = (addr_of(node) >> 2) & 0x7f;
    const u32 count = half(node, 4);
    const u32 blocks = (count + 0x10) >> 4;
    for (u32 k = 0; k < blocks; ++k) {
        SheetCacheBlock& b = g_sheet_cache[(slot + k) & 0x7f];
        b.owner = owner;
        b.node = addr_of(node);
    }
    const f32 big = coll_far2();
    LeafBounds bb{{big, big, big, big}, {-big, -big, -big, -big}};
    if (count) {
        const u32 first = (word(node, 0) >> 7) & 0xffffff;
        // the PS3 keeps these in registers from face to face (a skipped face keeps the corners of the one before);
        // before the first face they hold the caller's leftovers
        u32 flags = 0;
        u32 ia = 0, ib = 0, ic = 0;
        for (u32 i = 0; i < count; ++i) {
            auto* entry = reinterpret_cast<const be<u16>*>(s->p5c.get() + ((first << 1) + 2 * i));
            const u32 idx = *entry & 0x7fff;
            SheetFace& f = sheet_cached_face(slot, i);
            const u32 kind = sheet_face_kind2(s, entry);
            if (kind == 1) {
                const u8* q = s->quads.get() + idx * 10;
                f.material = addr_of(s->p54.get()) + (u32(half(q, 0)) & 0xfff) * u32(s->_28);
                ia = half(q, 2);
                ib = half(q, 4);
                ic = half(q, 6);
                f.plane = s->quad_planes.get()[idx];
                corner_set2(f.v[3], vert(s, half(q, 8)));
                bb.grow(f.v[3]);
                flags = (flags & 0x1fffffff) | kFaceQuad;
            } else if (kind == 0) {
                const u8* t = s->tris.get() + idx * 8;
                f.material = addr_of(s->p54.get()) + (u32(half(t, 0)) & 0xfff) * u32(s->_28);
                ia = half(t, 2);
                ib = half(t, 4);
                ic = half(t, 6);
                f.plane = s->tri_planes.get()[idx];
                flags &= 0x1fffffff;
            } else if (kind == 2) {
                const u8* q = s->quads.get() + idx * 10;
                f.material = addr_of(s->p54.get()) + (u32(half(q, 0)) & 0xfff) * u32(s->_28);
                ia = half(q, 2);
                ib = half(q, 4);
                ic = half(q, 6);
                f.plane = s->quad_planes.get()[idx];
                flags &= 0x1fffffff;
            } else {
                flags = (flags & 0x1fffffff) | kFaceNone;
            }
            f.flags = flags;
            corner_set2(f.v[0], vert(s, u16(ia)));
            corner_set2(f.v[1], vert(s, u16(ib)));
            corner_set2(f.v[2], vert(s, u16(ic)));
            bb.grow(f.v[0]);
            bb.grow(f.v[1]);
            bb.grow(f.v[2]);
        }
    }
    SheetCacheBlock& b = g_sheet_cache[slot];
    b.min.x = bb.mn[0];
    b.min.y = bb.mn[1];
    b.min.z = bb.mn[2];
    b.min.w = bb.mn[3];
    b.max.x = bb.mx[0];
    b.max.y = bb.mx[1];
    b.max.z = bb.mx[2];
    b.max.w = bb.mx[3];
}

// @gow2 0029ee84  slot 0x18 (GOW1 sheet_hit_segment 0x1a8fec without the zone faces): the segment from -> to through
// the kd tree, front to back from the node query_begin found; the solid faces are reported, and with query flag 2
// (nearest) the search stops after the first leaf holding a hit, keeping the nearest one inside that leaf's span
s32 sheet_hit_segment2(SheetShape2* s, Vec4 from, Vec4 to) {
    CollQuery2& q = coll_query2();
    CollHit2& hit = coll_hit2();
    const f32 fx = from.x, fy = from.y, fz = from.z;
    const f32 inv_y = 1.0f / (f32(to.y) - fy);
    const f32 inv_x = 1.0f / (f32(to.x) - fx);
    const f32 inv_z = 1.0f / (f32(to.z) - fz);
    const bool nearest = (u32(q.flags) & 2) != 0;
    const bool has_report = q.report.get() != nullptr;
    f32 best = coll_far2();
    hit.t = best;

    struct Pending {
        f32 t_min, t_max;
        u16 node;
    };
    Pending stack[50];   // the PS3's 0x260-byte stack buffer, unchecked
    s32 depth = 0;
    f32 t_min = 0.0f, t_max = 1.0f;
    u32 node = u16(s->_2c);
    s32 result = 0;
    // the nearest hit so far (the PS3 leaves all but the material uninitialized until one is kept)
    Vec4 best_point{}, best_normal{};
    u32 best_material = 0;

    for (;;) {
        u8* n = s->p50.get() + u16(node) * 8;
        while (s32(word(n, 0)) >= 0) {
            const u32 axis = (word(n, 0) >> 29) & 3;
            const f32 split = *reinterpret_cast<const be<f32>*>(n + 4);
            f32 a, t;
            if (axis == 0) {
                a = fx;
                t = inv_x * (split - fx);
            } else if (axis == 1) {
                a = fy;
                t = inv_y * (split - fy);
            } else {
                a = fz;
                t = inv_z * (split - fz);
            }
            u32 near_child, far_child;
            if (a <= split) {
                near_child = node + 1;
                far_child = half(n, 2);
            } else {
                near_child = half(n, 2);
                far_child = node + 1;
            }
            if (t_max < t || t < 0.0f) {
                node = near_child;
            } else if (t_min > t) {
                node = far_child;
            } else {
                stack[depth++] = {t, t_max, u16(far_child)};
                node = near_child;
                t_max = t;
            }
            n = s->p50.get() + u16(node) * 8;
        }

        // a leaf: its faces cached unless all its blocks still hold them
        const u32 slot = (addr_of(n) >> 2) & 0x7f;
        const u32 count = half(n, 4);
        const u32 blocks = (count + 0x10) >> 4;
        for (u32 k = 0; k < blocks; ++k) {
            const SheetCacheBlock& b = g_sheet_cache[(slot + k) & 0x7f];
            if (b.owner.get() != s || u32(b.node) != addr_of(n)) {
                sheet_cache_leaf2(s, s, n);
                break;
            }
        }
        for (u32 i = 0; i < count; ++i) {
            SheetFace& f = sheet_cached_face(slot, i);
            if (!sheet_face_hit(s, from, to, &f, &hit.t, &hit.normal, &hit.point)) continue;
            const u32 mat = f.material;
            if (mat && (u32(*ptr<be<u32>>(mat + u32(g_coll_material_flags))) & u32(q.mask))) continue;
            hit.material = mat;
            if (has_report) {
                const s32 r = q.report();
                if (r == kCollContinue) continue;
                if (r == kCollStop) return kCollStop;
            }
            const f32 t = hit.t;
            if (nearest && t < best && t_min * 0.999f <= t && t_max * 1.001f >= t) {
                best = t;
                best_point = hit.point;
                best_normal = hit.normal;
                best_material = hit.material;
            }
            result = 1;
        }

        if (nearest && coll_far2() > best) {
            // the nearest hit kept is the one reported
            hit.point = best_point;
            hit.normal = best_normal;
            hit.t = best;
            hit.material = best_material;
            return result;
        }
        if (depth == 0) return result;
        --depth;
        node = stack[depth].node;
        t_min = stack[depth].t_min;
        t_max = stack[depth].t_max;
    }
}

// @gow2 0029f468  slot 0x30 (GOW1 sheet_query_begin 0x1a9908): the deepest node of the split tree (+0xc, 8-byte nodes:
// a word whose top bit ends the tree and bits 29..30 pick the axis, the split at +4, the far child at +2) whose cell
// holds the whole sphere; the tests start there (+0x2c)
void sheet_query_begin2(SheetShape2* s, Vec4 at, f32 radius) {
    const f32 c4[4] = {at.x, at.y, at.z, at.w};
    u32 node = 0;
    for (;;) {
        const u8* n = s->p50.get() + u16(node) * 8;
        const u32 w = word(n, 0);
        if (s32(w) < 0) break;
        const f32 c = c4[(w >> 29) & 3];
        const f32 split = *reinterpret_cast<const be<f32>*>(n + 4);
        if (split >= c) {
            if (c + radius >= split) break;
            node = node + 1;
        } else {
            if (c - radius <= split) break;
            node = half(n, 2);
        }
    }
    s->_2c = u16(node);
}

// @gow2 0029db70  slot 0x34 (GOW1 sheet_query_end 0x1a71b0)
void sheet_query_end2(SheetShape2* s) { s->_2c = 0; }
// @gow2 0029d054  slot 0x38 (the same)
void sheet_query_reset2(SheetShape2* s) { s->_2c = 0; }

// ---- the sheet's swept sphere (slot 0x20; GOW1 coll_record.cpp sheet_hit_swept_sphere 0x1a99a4 / sheet_face_sweep
// 0x1a822c on GOW2's records, no zone faces, no face cache, the search from the root)

P4 nearest_on_triangle(P4 p, P4 a, P4 b, P4 c);                 // 0x29db7c (src/engine/engine/sheet_nearest.cpp)
P4 nearest_on_quad(P4 p, P4 v0, P4 v1, P4 v2, P4 v3);           // 0x29def4

namespace {
P4 corner4_2(const SheetShape2* s, u32 i) {
    const f32* v = vert(s, i);
    return {vx(v, 0), vx(v, 1), vx(v, 2), 1.0f};
}
P4 sub3_2(const P4& a, f32 x, f32 y, f32 z) { return {a.x - x, a.y - y, a.z - z, 0.0f}; }
// m . (u x v): each cross term one rounded product subtracted from a fused one, the dot summed y, x, z
f32 sweep_side2(const P4& u, const P4& v, f32 mx, f32 my, f32 mz) {
    const f32 cx = std::fmaf(u.y, v.z, -(u.z * v.y));
    const f32 cy = std::fmaf(u.z, v.x, -(u.x * v.z));
    const f32 cz = std::fmaf(u.x, v.y, -(u.y * v.x));
    return std::fmaf(mz, cz, std::fmaf(mx, cx, my * cy));
}
}  // namespace

// the shared tail of both sphere face tests (GOW1 coll_sheet_b.cpp's, inlined in both): no contact when the face's
// nearest point lies more than r from the centre (rr = r * r); else the plane of the corners a b e (unit unless its
// length is zero) and the centre's distance above it
namespace {
bool sphere_face_contact2(P4 c, f32 rr, P4 nearest, P4 a, P4 b, P4 e, Vec4* normal, f32* dist) {
    const f32 dy = c.y - nearest.y, dx = c.x - nearest.x, dz = c.z - nearest.z;
    if (std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)) > rr) return false;
    const f32 e1x = b.x - a.x, e1y = b.y - a.y, e1z = b.z - a.z;
    const f32 e2x = e.x - a.x, e2y = e.y - a.y, e2z = e.z - a.z;
    f32 ny = std::fmaf(e1z, e2x, -(e1x * e2z));
    f32 nx = std::fmaf(e1y, e2z, -(e1z * e2y));
    f32 nz = std::fmaf(e1x, e2y, -(e1y * e2x));
    const f32 len = std::sqrt(std::fmaf(nz, nz, std::fmaf(nx, nx, ny * ny)));
    if (len != 0.0f) {
        const f32 inv = 1.0f / len;
        nz = nz * inv;
        nx = nx * inv;
        ny = ny * inv;
    }
    normal->w = 0.0f;
    normal->x = nx;
    normal->y = ny;
    normal->z = nz;
    *dist = std::fmaf(c.z - a.z, nz, std::fmaf(c.x - a.x, nx, (c.y - a.y) * ny));
    return true;
}
}  // namespace

// @gow2 002a0a54  (GOW1 sheet_sphere_triangle 0x1ab178; GOW2: the record's corners at +2 / +4 / +6, the corners at
// the sheet's +0x24; checked against the asm, only those offsets, TOC slots and branch targets differ) the sphere c
// (radius r) against a triangle record: touching when the triangle's nearest point lies within r; then its normal
// and the centre's distance above its plane
bool sheet_sphere_triangle2(SheetShape2* s, Vec4 c, f32 r, const u8* rec, Vec4* normal, f32* dist) {
    const f32 rr = r * r;
    const P4 a = corner4_2(s, half(rec, 2));
    const P4 b = corner4_2(s, half(rec, 4));
    const P4 e = corner4_2(s, half(rec, 6));
    const P4 p{c.x, c.y, c.z, c.w};
    return sphere_face_contact2(p, rr, nearest_on_triangle(p, a, b, e), a, b, e, normal, dist);
}

// @gow2 002a0798  (GOW1 sheet_sphere_quad 0x1aaebc, the same offsets) the same against a quad record (corners at +2
// .. +8); the normal from its first three
bool sheet_sphere_quad2(SheetShape2* s, Vec4 c, f32 r, const u8* rec, Vec4* normal, f32* dist) {
    const f32 rr = r * r;
    const P4 a = corner4_2(s, half(rec, 2));
    const P4 b = corner4_2(s, half(rec, 4));
    const P4 e = corner4_2(s, half(rec, 6));
    const P4 d = corner4_2(s, half(rec, 8));
    const P4 p{c.x, c.y, c.z, c.w};
    return sphere_face_contact2(p, rr, nearest_on_quad(p, a, b, e, d), a, b, e, normal, dist);
}

// @gow2 002a0ccc  slot 0x1c (GOW1 sheet_hit_sphere 0x1ab3f0 without the zone faces): the sphere c (radius r) against
// the sheet's faces, through the kd tree (+0xc) from the node query_begin found (+0x2c). A node sends the search to
// the child holding the centre and keeps the other one for later when the sphere reaches across the split; the whole
// tree is searched. Face kinds (sheet_face_kind2): 0 a triangle record (+0x1c), 1 a quad (+0x20), 2 a quad record's
// first three corners, 3 none. A face whose material the query does not mask and that the sphere touches is
// reported (the point is the centre moved down the face normal onto its plane, t that distance over r); with query
// flag 2 the nearest one (smallest t) is what the hit holds at the end. Checked against the asm.
s32 sheet_hit_sphere2(SheetShape2* s, Vec4 c, f32 r) {
    CollQuery2& q = coll_query2();
    CollHit2& hit = coll_hit2();
    const f32 c4[4] = {c.x, c.y, c.z, c.w};
    const bool nearest = (u32(q.flags) & 2) != 0;
    const bool has_report = q.report.get() != nullptr;   // read once at the start, as the PS3 does
    f32 best = coll_far2();
    hit.t = best;

    u16 stack[58];   // the PS3's stack buffer (sp+0xa4 up to its saved registers), unchecked
    s32 depth = 0;
    u32 node = u16(s->_2c);
    s32 result = 0;
    // the nearest hit so far (the PS3 leaves all but the material uninitialized until one is kept)
    Vec4 best_point{}, best_normal{};
    u32 best_material = 0;

    for (;;) {
        u8* n = s->p50.get() + (node & 0xffff) * 8;
        while (s32(word(n, 0)) >= 0) {
            const u32 axis = (word(n, 0) >> 29) & 3;
            const f32 split = *reinterpret_cast<const be<f32>*>(n + 4);
            u32 next;
            if (axis == 3)
                next = 0xffffffffu;   // not in the data: node 0xffff
            else
                next = split >= c4[axis] ? node + 1 : half(n, 2);
            u32 other;
            if ((node & 0xffff) + 1 == (next & 0xffff))
                other = c4[axis] + r <= split ? node + 1 : half(n, 2);
            else
                other = c4[axis] - r <= split ? node + 1 : half(n, 2);
            if ((other & 0xffff) != (next & 0xffff)) stack[depth++] = u16(other);
            node = next;
            n = s->p50.get() + (node & 0xffff) * 8;
        }

        // a leaf: its faces straight from the records (the node re-read after each face, as the PS3 does)
        auto leaf = [&] { return s->p50.get() + (node & 0xffff) * 8; };
        for (u32 i = 0; i < half(leaf(), 4); ++i) {
            const u32 first = (word(leaf(), 0) >> 7) & 0xffffff;
            auto* entry = reinterpret_cast<const be<u16>*>(s->p5c.get() + ((first + i) << 1));
            const u32 kind = sheet_face_kind2(s, entry);
            if (kind >= 3) continue;
            const u32 idx = *entry & 0x7fff;
            const u8* rec = kind == 0 ? s->tris.get() + idx * 8 : s->quads.get() + idx * 10;
            const u32 mat = (u32(half(rec, 0)) & 0xfff) * u32(s->_28) + addr_of(s->p54.get());
            if (mat && (u32(*ptr<be<u32>>(mat + u32(g_coll_material_flags))) & u32(q.mask))) continue;
            f32 dist;
            const bool touch = kind == 1 ? sheet_sphere_quad2(s, c, r, rec, &hit.normal, &dist)
                                         : sheet_sphere_triangle2(s, c, r, rec, &hit.normal, &dist);
            if (!touch) continue;
            hit.t = dist / r;
            hit.point.y = c4[1] - dist * f32(hit.normal.y);
            hit.point.z = c4[2] - dist * f32(hit.normal.z);
            hit.point.w = c4[3] - dist * f32(hit.normal.w);
            hit.point.x = c4[0] - dist * f32(hit.normal.x);
            hit.material = mat;
            if (has_report) {
                const s32 rr = q.report();
                if (rr == kCollContinue) continue;
                if (rr == kCollStop) return kCollStop;
            }
            if (nearest && f32(hit.t) < best) {
                best = hit.t;
                best_material = hit.material;
                best_point = hit.point;
                best_normal = hit.normal;
            }
            result = 1;
        }

        if (depth == 0) {
            if (nearest && coll_far2() > best) {
                hit.t = best;
                hit.material = best_material;
                hit.point = best_point;
                hit.normal = best_normal;
            }
            return result;
        }
        node = stack[--depth];
    }
}

// @gow2 0029e56c  (GOW1 sheet_face_sweep 0x1a822c) the sphere cv (radius cv.w) moved by mv (length len) against one
// face. Its leading point (the centre less radius times the normal) must cross the plane, starting no more than two
// radii behind it, by at least 1e-5: the crossing's fraction, the plane's normal and the crossing are written. If the
// crossing is not inside the face, the face's point nearest it becomes the contact, and the fraction is where the
// sphere first touches that point along the move (rejected past len or more than two radii back). (Its r8 argument
// is not used.)
bool sheet_face_sweep2(SheetShape2* s, Vec4 cv, Vec4 mv, f32 len, const be<u16>* entry, be<f32>* t_out, Vec4* normal,
                       Vec4* point) {
    const u32 kind = sheet_face_kind2(s, entry);
    if (kind == 3) return false;
    const u32 idx = *entry & 0x7fff;
    const Vec4& pl = (kind == 0 ? s->tri_planes : s->quad_planes).get()[idx];
    const f32 px = pl.x, py = pl.y, pz = pl.z, pw = pl.w;
    const f32 cx = cv.x, cy = cv.y, cz = cv.z, r = cv.w;
    const f32 mx = mv.x, my = mv.y, mz = mv.z, mw = mv.w;
    const f32 lx = cx - r * px, ly = cy - r * py, lz = cz - r * pz;
    const f32 d1 = std::fmaf(lz + mz, pz, std::fmaf(lx + mx, px, (ly + my) * py)) + std::fmaf(mw, pw, pw);
    if (d1 > 0.0f) return false;
    const f32 behind = r * -2.0f;
    const f32 d0 = std::fmaf(lz, pz, std::fmaf(lx, px, ly * py)) + pw;
    if (d0 < behind) return false;
    const f32 depth = d0 - d1;
    if (depth < 1e-5f) return false;
    *t_out = d0 / depth;
    normal->x = px;
    normal->y = py;
    normal->z = pz;
    normal->w = 0.0f;
    const f32 t = *t_out;
    point->w = std::fmaf(t, mw, 1.0f);
    point->x = std::fmaf(t, mx, lx);
    point->y = std::fmaf(t, my, ly);
    point->z = std::fmaf(t, mz, lz);
    const P4 pt{point->x, point->y, point->z, point->w};
    P4 near;
    if (kind == 1) {
        const u8* q = s->quads.get() + idx * 10;
        const P4 v0 = corner4_2(s, half(q, 2)), v1 = corner4_2(s, half(q, 4));
        const P4 v2 = corner4_2(s, half(q, 6)), v3 = corner4_2(s, half(q, 8));
        const P4 a = sub3_2(v0, lx, ly, lz), b = sub3_2(v1, lx, ly, lz);
        const P4 e = sub3_2(v2, lx, ly, lz), d = sub3_2(v3, lx, ly, lz);
        if (sweep_side2(a, d, mx, my, mz) >= 0.0f && sweep_side2(d, e, mx, my, mz) >= 0.0f &&
            sweep_side2(e, b, mx, my, mz) >= 0.0f && sweep_side2(b, a, mx, my, mz) >= 0.0f)
            return true;
        near = nearest_on_quad(pt, v0, v1, v2, v3);
    } else {
        // a triangle, or a quad that is one (its first three corners)
        const u8* rec = kind == 0 ? s->tris.get() + idx * 8 : s->quads.get() + idx * 10;
        const P4 va = corner4_2(s, half(rec, 2)), vb = corner4_2(s, half(rec, 4));
        const P4 vc = corner4_2(s, half(rec, 6));
        const P4 a = sub3_2(va, lx, ly, lz), b = sub3_2(vb, lx, ly, lz), c = sub3_2(vc, lx, ly, lz);
        if (sweep_side2(a, c, mx, my, mz) >= 0.0f && sweep_side2(c, b, mx, my, mz) >= 0.0f &&
            sweep_side2(b, a, mx, my, mz) >= 0.0f)
            return true;
        near = nearest_on_triangle(pt, va, vb, vc);
    }
    point->x = near.x;
    point->y = near.y;
    point->z = near.z;
    point->w = near.w;

    // the sphere's first touch of the contact along the move
    const f32 dx = cx - f32(point->x), dy = cy - f32(point->y), dz = cz - f32(point->z);
    const f32 toward = std::fmaf(dz, -mz, std::fmaf(dy, -my, -(mx * dx)));
    const f32 dist2 = std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy));
    const f32 b = toward / len;
    const f32 disc = std::fmaf(b, b, std::fmaf(r, r, -dist2));
    if (disc < 0.0f) return false;
    const f32 along = b - std::sqrt(disc);
    if (behind > along) return false;
    if (len < along) return false;
    *t_out = along / len;
    return true;
}

// @gow2 0029f504  slot 0x20 (GOW1 sheet_hit_swept_sphere 0x1a99a4 without the zone faces): the sphere c (radius c.w)
// swept by m through the kd tree from its root, over the box it sweeps (entered from its trailing side), front to
// back; solid faces whose material the query does not mask are reported, and with query flag 2 the nearest inside a
// leaf's span is kept and the search stops after that leaf
s32 sheet_hit_swept_sphere2(SheetShape2* s, Vec4 c, Vec4 m) {
    CollQuery2& q = coll_query2();
    CollHit2& hit = coll_hit2();
    const f32 cx = c.x, cy = c.y, cz = c.z, r = c.w;
    const f32 mx = m.x, my = m.y, mz = m.z;
    const bool nearest = (u32(q.flags) & 2) != 0;
    const bool has_report = q.report.get() != nullptr;
    f32 best = coll_far2();
    hit.t = best;
    const f32 len = std::sqrt(std::fmaf(mz, mz, std::fmaf(mx, mx, my * my)));
    auto span_from = [r](f32 a, f32 move, f32& start) {
        f32 end = move + a;
        if (end > a) {
            end = end + r;
            start = a - r;
        } else {
            end = end - r;
            start = a + r;
        }
        return end - start;
    };
    f32 sx, sy, sz;
    const f32 span_x = span_from(cx, mx, sx);
    const f32 span_y = span_from(cy, my, sy);
    const f32 span_z = span_from(cz, mz, sz);
    const f32 inv_y = 1.0f / span_y;
    const f32 inv_x = 1.0f / span_x;
    const f32 inv_z = 1.0f / span_z;

    struct Pending {
        f32 t_min, t_max;
        u16 node;
    };
    Pending stack[50];   // the PS3's stack buffer, unchecked
    s32 depth = 0;
    f32 t_min = 0.0f, t_max = 1.0f;
    u32 node = 0;
    s32 result = 0;
    Vec4 best_point{}, best_normal{};
    u32 best_material = 0;

    for (;;) {
        u8* n = s->p50.get() + u16(node) * 8;
        while (s32(word(n, 0)) >= 0) {
            const u32 axis = (word(n, 0) >> 29) & 3;
            const f32 split = *reinterpret_cast<const be<f32>*>(n + 4);
            f32 a, t;
            if (axis == 0) {
                a = sx;
                t = inv_x * (split - sx);
            } else if (axis == 1) {
                a = sy;
                t = inv_y * (split - sy);
            } else {
                a = sz;
                t = inv_z * (split - sz);
            }
            u32 near_child, far_child;
            if (a <= split) {
                near_child = node + 1;
                far_child = half(n, 2);
            } else {
                near_child = half(n, 2);
                far_child = node + 1;
            }
            if (t_max < t || t < 0.0f) {
                node = near_child;
            } else if (t_min > t) {
                node = far_child;
            } else {
                stack[depth++] = {t, t_max, u16(far_child)};
                node = near_child;
                t_max = t;
            }
            n = s->p50.get() + u16(node) * 8;
        }

        const u32 count = half(n, 4);
        const u32 first = (word(n, 0) >> 7) & 0xffffff;
        for (u32 i = 0; i < count; ++i) {
            auto* entry = reinterpret_cast<const be<u16>*>(s->p5c.get() + ((first + i) << 1));
            const u32 kind = sheet_face_kind2(s, entry);
            if (kind == 3) continue;
            const u32 idx = *entry & 0x7fff;
            const u8* rec = kind == 0 ? s->tris.get() + idx * 8 : s->quads.get() + idx * 10;
            const u32 mat = addr_of(s->p54.get()) + (u32(half(rec, 0)) & 0xfff) * u32(s->_28);
            if (mat && (u32(*ptr<be<u32>>(mat + u32(g_coll_material_flags))) & u32(q.mask))) continue;
            if (!sheet_face_sweep2(s, c, m, len, entry, &hit.t, &hit.normal, &hit.point)) continue;
            hit.material = mat;
            if (has_report) {
                const s32 rr = q.report();
                if (rr == kCollContinue) continue;
                if (rr == kCollStop) return kCollStop;
            }
            const f32 t = hit.t;
            if (nearest && t < best && t_min * 0.999f <= t && t_max * 1.001f >= t) {
                best = t;
                best_point = hit.point;
                best_normal = hit.normal;
                best_material = hit.material;
            }
            result = 1;
        }

        if (nearest && coll_far2() > best) {
            hit.point = best_point;
            hit.normal = best_normal;
            hit.t = best;
            hit.material = best_material;
            return result;
        }
        if (depth == 0) return result;
        --depth;
        node = stack[depth].node;
        t_min = stack[depth].t_min;
        t_max = stack[depth].t_max;
    }
}

extern const CollShapeVt2 g_sheet_shape_vt2;
// @gow2 002a007c @gow2 0029ff54  slot 0x00 (GOW1 sheet_shape_dtor): the world level's face cache owner (+0x1d8) cleared, the shape
// forgotten by the face cache, its payload (+8) and plane blocks (+0x30, +0x34) freed; back to the base table
void sheet_shape_dtor2(SheetShape2* s) {
    s->vt = &g_sheet_shape_vt2;
    *reinterpret_cast<be<u32>*>(static_cast<u8*>(s->world_level.get()) + 0x1d8) = 0u;
    sheet_cache_forget(s, s);
    mem::free(s->data.get());
    if (s->tri_planes) mem::free(s->tri_planes.get());
    if (s->quad_planes) mem::free(s->quad_planes.get());
    s->vt = &g_coll_shape_vt2;
}

// @gow2 0029ffdc  slot 0x04: the destructor, then the shape freed
void sheet_shape_destroy2(SheetShape2* s) {
    sheet_shape_dtor2(s);
    mem::free(s);
}

const CollShapeVt2 g_sheet_shape_vt2 = {{   // GOW2 0x516d30 (GOW1 g_sheet_shape_vt 0x4d6048)
    reinterpret_cast<VFn2>(sheet_shape_dtor2), reinterpret_cast<VFn2>(sheet_shape_destroy2),
    reinterpret_cast<VFn2>(c3ch_kind_6),   // 0x08 kind 6 (0x428c0c, the shared c3ch_kind_6)
    reinterpret_cast<VFn2>(shape_zero), reinterpret_cast<VFn2>(shape_nop), reinterpret_cast<VFn2>(shape_zero),   // 0x0c no bounds, 0x10, 0x14 no joint
                                                                       // (src/engine/engine/coll_shape_slots.cpp)
    reinterpret_cast<VFn2>(sheet_hit_segment2), reinterpret_cast<VFn2>(sheet_hit_sphere2),
    reinterpret_cast<VFn2>(sheet_hit_swept_sphere2),
    reinterpret_cast<VFn2>(game::sheet_no_point2),   // 0x24 no point (0x29db60, GOW1 sheet_no_point: 0)
    reinterpret_cast<VFn2>(game::slot_ret0_c6),      // 0x28 no collide (0x428c24: 0)
    reinterpret_cast<VFn2>(game::sheet_no_point2),   // 0x2c no touch (0x428c14, the same body as 0x29db60: 0)
    reinterpret_cast<VFn2>(sheet_query_begin2), reinterpret_cast<VFn2>(sheet_query_end2),
    reinterpret_cast<VFn2>(sheet_query_reset2),
}};

namespace {

// the plane through corners a, b, c: (b - a) x (c - a), unit length unless it is zero, through a
void face_plane(Vec4* out, const f32* a, const f32* b, const f32* c) {
    const f32 ax = vx(a, 0), ay = vx(a, 1), az = vx(a, 2);
    const f32 nz = (vx(b, 0) - ax) * (vx(c, 1) - ay) - (vx(b, 1) - ay) * (vx(c, 0) - ax);
    f32 nx = (vx(b, 1) - ay) * (vx(c, 2) - az) - (vx(b, 2) - az) * (vx(c, 1) - ay);
    f32 ny = (vx(b, 2) - az) * (vx(c, 0) - ax) - (vx(b, 0) - ax) * (vx(c, 2) - az);
    f32 z = nz;
    f32 len = std::sqrt(z * z + nx * nx + ny * ny);
    if (len != 0.0f) {
        len = 1.0f / len;
        z *= len;
        nx *= len;
        ny *= len;
    }
    out->x = nx;
    out->y = ny;
    out->z = z;
    out->w = -(z * az + nx * ax + ny * ay);
}
}  // namespace

// @gow2 002a12ec @gow2 002a0104  GOW1 sheet_construct 0x1ac630: the payload kept or copied, its parts found, the planes of its
// triangles and quads made (degenerate faces marked: a corner 0xffff)
void sheet_construct2(SheetShape2* s, u8* src, CollisionObj2* owner, u32 keep) {
    s->vt = &g_coll_shape_vt2;
    s->owner = owner;
    s->vt = &g_sheet_shape_vt2;
    if (!keep) {
        const u32 size = word(src, 4);
        u8* copy = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), size, 8));
        s->data = copy;
        std::memcpy(copy, src, word(src, 4));
    } else {
        s->data = src;
    }
    u8* d = s->data.get();
    s->p50 = d + word(d, 0x50);
    s->p54 = d + word(d, 0x54);
    s->p58 = d + word(d, 0x58);
    s->p5c = d + word(d, 0x5c);
    s->tris = d + word(d, 0x60);
    s->quads = d + word(d, 0x64);
    s->verts = d + word(d, 0x68);
    level_note_resource(default_collision_level(), word(src, 8));
    level_bind_coll_fields2();
    ObjClass* world = world_class();
    auto* level = ptr<u8>(world->vt->slot_48(world));
    s->world_level = level;
    *reinterpret_cast<bep<CollisionObj2>*>(level + 0x1d8) = owner;

    d = s->data.get();
    const u32 stride = half(d, 0x48);
    if (stride == 0) s->_28 = half(d, 0x44);
    else s->_28 = (addr_of(s->p58.get()) - addr_of(s->p54.get())) / stride;
    s->_2c = 0;
    s->tri_planes = nullptr;
    s->quad_planes = nullptr;

    const u32 ntri = half(src, 0x3e);
    if (ntri) {
        auto* planes = static_cast<Vec4*>(mem::heap_alloc(mem::heap_current(), ntri << 4, 0x10));
        s->tri_planes = planes;
        for (s32 i = 0; i < s32(half(src, 0x3e)); ++i) {
            u8* rec = s->tris.get() + i * 8;
            const u16 a = load16(rec + 2), b = load16(rec + 4), c = load16(rec + 6);
            face_plane(&s->tri_planes.get()[i], vert(s, a), vert(s, b), vert(s, c));
            if (a == b || a == c || b == c) store16(rec + 6, 0xffff);
        }
    }

    const u32 nquad = half(src, 0x40);
    if (nquad) {
        auto* planes = static_cast<Vec4*>(mem::heap_alloc(mem::heap_current(), nquad << 4, 0x10));
        s->quad_planes = planes;
        for (s32 i = 0; i < s32(half(src, 0x40)); ++i) {
            u8* rec = s->quads.get() + i * 10;
            const u16 a = load16(rec + 2), b = load16(rec + 4), c = load16(rec + 6), e = load16(rec + 8);
            // the corners as read stay the ones compared (GOW2 does not reload them after a collapse)
            u32 n = 0;
            if (a == b) {
                n = 1;
                store16(rec + 4, c);
                store16(rec + 6, e);
                store16(rec + 8, 0xffff);
            }
            if (a == c || b == c) {
                n += 1;
                store16(rec + 6, load16(rec + 8));
                store16(rec + 8, 0xffff);
            }
            if (a == e || b == e || c == e) {
                n += 1;
                store16(rec + 8, 0xffff);
            }
            if (n > 1) {
                store16(rec + 6, 0xffff);   // nothing left: no plane
                continue;
            }
            Vec4* out = &s->quad_planes.get()[i];
            if (n == 0) {
                // the plane of the diagonals: (C - A) x (E - B), through A
                const f32 *A = vert(s, a), *B = vert(s, b), *C = vert(s, c), *E = vert(s, e);
                const f32 ax = vx(A, 0), ay = vx(A, 1), az = vx(A, 2);
                const f32 cx = vx(C, 0) - ax, cy = vx(C, 1) - ay, cz = vx(C, 2) - az;
                const f32 ex = vx(E, 0) - vx(B, 0), ey = vx(E, 1) - vx(B, 1), ez = vx(E, 2) - vx(B, 2);
                f32 ny = cz * ex - cx * ez;
                f32 nx = cy * ez - cz * ey;
                f32 nz = cx * ey - cy * ex;
                f32 len = std::sqrt(nz * nz + nx * nx + ny * ny);
                if (len != 0.0f) {
                    len = 1.0f / len;
                    nz *= len;
                    nx *= len;
                    ny *= len;
                }
                out->x = nx;
                out->y = ny;
                out->z = nz;
                out->w = -(nz * az + nx * ax + ny * ay);
            } else {   // collapsed to a triangle: its three corners as they now are
                face_plane(out, vert(s, load16(rec + 2)), vert(s, load16(rec + 4)), vert(s, load16(rec + 6)));
            }
        }
    }
}

// ---- the loader

// @gow2 002325c8  slot 0x28 of class 16's level objects (GOW1 collision_record_load 0x140624)
ObjHdr* collision_record_load2(ObjClass*, RecordHeader* rec, u8* p) {
    if (!g_coll_fields2) {
        auto* t = static_cast<FieldTable*>(mem::alloc(sizeof(FieldTable)));
        u8* raw = reinterpret_cast<u8*>(t);
        for (u32 off = 4; off < 0x1c; off += 4) *reinterpret_cast<be<u32>*>(raw + off) = 0u;   // (+0 is left)
        g_coll_fields2 = t;
        field_table_init(t, reinterpret_cast<const FieldSrc*>(g_004bd228), 0x31);
    }
    const u32 kind = (word(p, 0) >> 16) & 0xfff;
    if (kind == 0) {
        sheet_hdr_swap2(p);
        u8* q = p + word(p, 0x50);
        for (u32 i = 0; i < half(p, 0x34); ++i, q += 8) packed8_swap(q);
        {
            const u32 base = word(p, 0x54);
            for (u32 i = 0; i < half(p, 0x48); ++i)
                field_payload_swap(g_coll_fields2.get(), p + half(p, 0x44) * i + base + 0x18);
        }
        q = p + word(p, 0x5c);
        for (u32 i = 0; i < word(p, 0x38); ++i, q += 2) packed_flag_swap(q);
        q = p + word(p, 0x60);
        for (u32 i = 0; i < half(p, 0x3e); ++i, q += 8) packed_tri_swap2(q);
        q = p + word(p, 0x64);
        for (u32 i = 0; i < half(p, 0x40); ++i, q += 10) packed_quad_swap2(q);
        q = p + word(p, 0x68);
        for (u32 i = 0; i < half(p, 0x42); ++i, q += 12) word3_swap(q);

        auto* o = static_cast<CollisionObj2*>(mem::heap_alloc(mem::heap_current(), sizeof(CollisionObj2), 8));
        o->id = (word(p, 0) & 0x0fffffff) | kObjLive;
        o->state = kObjStateNew;
        o->next = nullptr;
        o->prev = nullptr;
        o->def = reinterpret_cast<const ObjDef*>(p);
        o->guard = 0xdeadbeef;
        o->owner = nullptr;
        o->shape = nullptr;
        ObjClass* world = world_class();
        o->group = world->vt->slot_48(world);
        o->_2c = 2;
        o->_40 = 0;
        o->_20[0] = o->_20[1] = o->_20[2] = 0;
        for (auto& w : o->_30) w = 0;
        const u32 keep = u16(rec->flags) & kRecordOwnBuffer;
        auto* shape = static_cast<SheetShape2*>(mem::heap_alloc(mem::heap_current(), sizeof(SheetShape2), 8));
        sheet_construct2(shape, p, o, keep);
        if (keep) rec->flags = u16(u16(rec->flags) | 0x5000);
        o->slot = 0xffff;
        o->shape = reinterpret_cast<CollShape*>(shape);
        return o;
    }
    if (kind != 1) return nullptr;

    ball_hull_swap2(p);
    {
        u8* entries = p + word(p, 0x3c);
        for (u32 i = 0; i < word(p, 0x34); ++i) {
            u8* e = entries + i * word(p, 0x38);
            if (word(p, 0x10)) ball_hull_entry_swap2(e);
            else field_payload_swap(g_coll_fields2.get(), e + 0x18);
        }
    }
    if (word(p, 0x14)) swap_vec4s(p + word(p, 0x48), word(p, 0x14));
    if (const u32 n = word(p, 0x18)) {
        u32 sum = 0;
        for (u32 i = 0; i < n; ++i) sum += p[word(p, 0x4c) + i];
        if (sum) swap_vec4s(p + word(p, 0x58), sum);
    }
    // GOW2's one level fix: zeus10's "CDV_gopassivetarget1" hull three times as large
    if (sdk::stricmp(g_008228c8, "zeus10") == 0 && std::strcmp(rec->name, "CDV_gopassivetarget1") == 0) {
        auto* f = reinterpret_cast<be<f32>*>(p + 0x28);
        *f = f32(*f) * 3.0f;
        if (word(p, 0x14) == 1) {
            auto* r = reinterpret_cast<be<f32>*>(p + word(p, 0x48) + 0xc);
            *r = f32(*r) * 3.0f;
        }
    }
    auto* r = static_cast<CollResource*>(mem::heap_alloc(mem::heap_current(), sizeof(CollResource), 0x10));
    ball_hull_copy2(r, p);
    g_last_ball_hull2 = r;
    return reinterpret_cast<ObjHdr*>(r);
}

// GOW2's collision mesh (0x80 bytes; GOW1 CollisionMesh 0x90 has three more arrays)
struct CollisionMesh2 : CollShape2 {
    be<f32> local_sphere[4];        // 0x08 x y z radius (the definition's data +0x1c)
    be<u32> _18[4];                 // 0x18 the world sphere
    be<u32> joint_index;            // 0x28
    be<u32> _2c;                    // 0x2c from the definition (+0x10)
    be<u32> kind;                   // 0x30 the data's +0x10
    be<u32> num_spheres;            // 0x34
    be<u32> num_groups;             // 0x38 hulls
    be<u32> num_materials;          // 0x3c
    be<u32> material_stride;        // 0x40
    bep<u8> arrays[8];              // 0x44 the data's +0x3c..+0x58 arrays; [4] (+0x54) the hulls' plane counts
    be<u32> has;                    // 0x64 1: spheres, 2: hulls
    be<u64> stamp;                  // 0x68
    bep<Vec4> world_spheres;        // 0x70
    bep<Vec4> world_planes;         // 0x74
    be<s32> frame;                  // 0x78
    u8 _7c[4];
};
GOWC_SIZE(CollisionMesh2, 0x80);

// @gow2 0025ce58  GOW1 collision_mesh_transform 0x1678d8 over GOW2's arrays (+0x48 the spheres' joints, +0x50 the
// spheres, +0x54 the hulls' plane counts, +0x58 the hulls' joints, +0x60 the planes): spheres follow their joint's
// world matrix (radius times its x axis' length), a hull's planes go through the inverse (renormalized; a one-plane
// hull is a sphere). A hidden joint (the model's bits, +0x68) zeroes its entries. The joint and its visibility carry
// over from the spheres to the hulls.
void collision_mesh_transform2(CollisionMesh2* m) {
    u8* in = ptr<u8>(u32(*ptr<be<u32>>(addr_of(m->owner.get()) + 0x18)));
    Model* model = ptr<Model>(u32(*reinterpret_cast<be<u32>*>(in + 0xfc)));
    u32 last = 0xffffffffu;
    f32 scale = 1.0f;
    u32 vis = 1;
    f32 j[16] = {};
    auto zero = [](Vec4& o) {
        o.w = 0.0f;
        o.x = 0.0f;
        o.y = 0.0f;
        o.z = 0.0f;
    };
    auto bit = [&](u32 joint) { return (1u << (joint & 31)) & u32(model->joint_visible[joint >> 5]); };
    auto use_joint = [&](u32 joint) {
        if (u64(model->stamp) != u64(g_xform_stamp)) model_update(model, g_xform_stamp);
        const Mat4& w = model->world_joints.get()[joint];
        for (int i = 0; i < 16; ++i) j[i] = w.m[i];
        scale = std::sqrt(std::fmaf(j[2], j[2], std::fmaf(j[0], j[0], j[1] * j[1])));
    };
    auto put_sphere = [&](Vec4& o, const Vec4& src) {
        const f32 x = src.x, y = src.y, z = src.z;
        f32 r[4];
        for (int c = 0; c < 4; ++c) r[c] = std::fmaf(z, j[8 + c], std::fmaf(x, j[c], y * j[4 + c])) + j[12 + c];
        o.x = r[0];
        o.y = r[1];
        o.z = r[2];
        o.w = r[3];
        o.w = scale * f32(src.w);
    };
    const u8* sphere_joint = m->arrays[1].get();
    const Vec4* spheres = reinterpret_cast<const Vec4*>(m->arrays[3].get());
    for (u32 i = 0; i < u32(m->num_spheres); ++i) {
        const u32 k = u16(i);
        const u32 joint = sphere_joint[k];
        Vec4& o = m->world_spheres.get()[k];
        if (joint != last) {
            last = joint;
            vis = bit(joint);
            if (!vis) {
                zero(o);
                continue;
            }
            use_joint(joint);
        } else if (!vis) {
            zero(o);
            continue;
        }
        put_sphere(o, spheres[k]);
    }
    if (u32(m->num_groups) == 0) return;
    const u8* counts = m->arrays[4].get();
    const u8* group_joint = m->arrays[5].get();
    const Vec4* planes = reinterpret_cast<const Vec4*>(m->arrays[7].get());
    u32 p = 0;
    bool have_inverse = false;
    f32 inv[16] = {};
    for (u32 g = 0; g < u32(m->num_groups); ++g) {
        const u32 gk = u16(g);
        const u32 joint = group_joint[gk];
        if (joint != last) {
            const u32 b = bit(joint);
            vis = 0;
            last = joint;
            if (b) {
                use_joint(joint);
                have_inverse = false;
                vis = b;
            }
        }
        const u32 count = counts[gk];
        if (count == 1) {   // a sphere
            Vec4& o = m->world_planes.get()[u16(p)];
            if (!vis) zero(o);
            else put_sphere(o, planes[u16(p)]);
            ++p;
            continue;
        }
        if (vis && !have_inverse) {
            Mat4 jb, ib;
            for (int i = 0; i < 16; ++i) jb.m[i] = j[i];
            render::mat4_inverse_affine(&ib, &jb);
            for (int i = 0; i < 16; ++i) inv[i] = ib.m[i];
            have_inverse = true;
        }
        for (u32 n = 0; n < count; ++n) {
            const u32 k = u16(p);
            ++p;
            Vec4& o = m->world_planes.get()[k];
            if (!vis) {
                zero(o);
                continue;
            }
            const f32 a = planes[k].x, b = planes[k].y, c = planes[k].z, d = planes[k].w;
            f32 r[4];
            for (int e = 0; e < 4; ++e)
                r[e] = std::fmaf(inv[e * 4 + 3], d, std::fmaf(inv[e * 4 + 2], c, std::fmaf(a, inv[e * 4], inv[e * 4 + 1] * b)));
            const f32 len = std::sqrt(std::fmaf(r[2], r[2], std::fmaf(r[0], r[0], r[1] * r[1])));
            o.y = r[1] / len;
            o.z = r[2] / len;
            o.w = r[3] / len;
            o.x = r[0] / len;
        }
    }
}

// @gow2 0025d7e0  slot 0x10 (GOW2 only; the gather calls it for an owner with flag 0x20): the mesh's world spheres
// (+0x70) brought up to its model's stamp (0x25ce58 when the model moved since), then one sphere around them all into
// `out`: from the first, each further sphere not inside it either replaces it (it holds the current one) or widens it
// to the pair's bounding sphere (radius the mean of the far sides; the centre moved only when they are 0.001 apart)
namespace {
// the mesh's world spheres / planes brought up to its model's stamp (0x25ce58 when the model moved since)
void mesh_update_if_stale2(CollisionMesh2* m) {
    const u64 stamp = g_xform_stamp;
    if (u64(m->stamp) == stamp) return;
    u8* in = ptr<u8>(u32(*ptr<be<u32>>(addr_of(m->owner.get()) + 0x18)));
    auto* model = ptr<Model>(u32(*reinterpret_cast<be<u32>*>(in + 0xfc)));
    u64 ms = *reinterpret_cast<be<u64>*>(reinterpret_cast<u8*>(model) + 0x40);
    if (ms != stamp) {
        model_update(model, stamp);
        ms = *reinterpret_cast<be<u64>*>(reinterpret_cast<u8*>(model) + 0x40);
    }
    if (u64(m->stamp) < ms) {
        m->stamp = ms;
        collision_mesh_transform2(m);
    }
}
}  // namespace

void collision_mesh_world_bounds2(CollisionMesh2* m, Vec4* out) {
    mesh_update_if_stale2(m);
    const Vec4* s = m->world_spheres.get();
    auto* o = reinterpret_cast<be<f32>*>(out);
    for (u32 c = 0; c < 4; ++c) o[c] = f32((&s[0].x)[c]);
    f32 r = s[0].w;
    for (u32 i = 1; i < u32(m->num_spheres); ++i) {
        const f32 x = o[0], y = o[1], z = o[2], w = o[3];
        const f32 sx = s[i].x, sy = s[i].y, sz = s[i].z, sr = s[i].w;
        const f32 dy = sy - y, dx = sx - x, dz = sz - z;
        const f32 d = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
        if (!(sr + d > r)) continue;   // inside the current one
        if (sr > r + d) {              // holds the current one
            o[0] = sx;
            o[1] = sy;
            o[2] = sz;
            o[3] = sr;
            r = sr;
            continue;
        }
        const f32 nr = (sr + (r + d)) * 0.5f;
        if (d > 0.001f) {
            const f32 t = (nr - r) / d;
            o[3] = std::fmaf(sr - w, t, w);
            o[0] = std::fmaf(dx, t, x);
            o[1] = std::fmaf(dy, t, y);
            o[2] = std::fmaf(dz, t, z);
        }
        r = nr;
    }
    o[3] = r;
}

namespace {
struct SegHeapEntry2 {   // GOW1 CollHeapEntry2
    be<f32> key;
    be<u16> index;       // the hull / sphere number
    be<u16> sphere;      // its sphere, or the hull's face crossed
    be<u16> _08;         // the hull's first plane
    u8 _pad[2];
};
static_assert(sizeof(SegHeapEntry2) == 0xc);
be<s32>& seg_count2() { return *reinterpret_cast<be<s32>*>(g_007efbbc + 0x408); }
SegHeapEntry2* seg_heap2() { return reinterpret_cast<SegHeapEntry2*>(g_007efbbc + 0x40c); }
// a min-heap on the key (entry 0 unused)
void seg_heap_push2(const SegHeapEntry2& e) {
    SegHeapEntry2* h = seg_heap2();
    s32 c = seg_count2();
    h[c] = e;
    for (s32 parent = c >> 1; parent > 0 && !(f32(h[parent].key) <= f32(e.key)); parent >>= 1) {
        h[c] = h[parent];
        h[parent] = e;
        c = parent;
    }
    seg_count2() = s32(seg_count2()) + 1;
}
bool vec_zero2(const Vec4& v) { return f32(v.x) == 0.0f && f32(v.y) == 0.0f && f32(v.z) == 0.0f && f32(v.w) == 0.0f; }
}  // namespace

// @gow2 00261634  slot 0x18 (GOW1 collision_mesh_hit_segment 0x168bb8 over GOW2's mesh; no skip-mesh query flag):
// the segment from -> to against the mesh's spheres or hulls; candidate hits (entering a sphere, or the last hull
// face crossed into) sorted by distance and reported nearest first. 0 no hit, 1, or kCollStop from the report.
// A hit's joint (+0x58 hulls / +0x48 spheres) goes to the hit's +0x30.
s32 collision_mesh_hit_segment2(CollisionMesh2* m, Vec4 from, Vec4 to) {
    CollQuery2& q = coll_query2();
    const f32 x0 = from.x, y0 = from.y, z0 = from.z, w0 = from.w;
    const f32 x1 = to.x, y1 = to.y, z1 = to.z, w1 = to.w;
    const be<f32>* ws = reinterpret_cast<const be<f32>*>(m->_18);
    const f32 dy = y1 - y0, oy = y0 - f32(ws[1]);
    const f32 dx = x1 - x0, ox = x0 - f32(ws[0]);
    const f32 dz = z1 - z0, oz = z0 - f32(ws[2]);
    const f32 dw = w1 - w0;
    // reject by the bounding sphere
    const f32 a = std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy));
    const f32 b = std::fmaf(dz, oz, std::fmaf(dx, ox, dy * oy));
    const f32 a4 = a * -4.0f;
    const f32 b2 = b + b;
    const f32 r = ws[3];
    const f32 disc = std::fmaf(b2, b2, (std::fmaf(oz, oz, std::fmaf(ox, ox, oy * oy)) - r * r) * a4);
    if (disc <= 0.0f) return 0;
    const f32 sq = std::sqrt(disc);
    const f32 a2 = a + a;
    if (-b2 - sq > a2 || b2 > sq) return 0;

    auto* report = q.report.get();
    const bool hulls = u32(m->num_groups) != 0;
    u32 count;
    const Vec4* elems;
    if (hulls) {
        count = m->num_groups;
        elems = m->world_planes.get();
    } else {
        count = u32(m->num_spheres) & 0xff;
        elems = m->world_spheres.get();
    }
    const u8* counts = m->arrays[4].get();
    seg_count2() = 1;
    mesh_update_if_stale2(m);

    SegHeapEntry2 cur{};   // reused: a sphere entry keeps the last hull's first-plane field
    u32 p = 0;
    for (u32 k = 0; k != (count & 0xff); ++k) {
        const Vec4& e = elems[u16(p)];
        if (vec_zero2(e)) {
            p += hulls ? u32(counts[k]) : 1;
            continue;
        }
        if (hulls && counts[k] != 1) {   // a hull: the last face the segment crosses into
            f32 best = -1.0f;
            for (u32 j = 0, left = counts[k]; left != 0; --left, ++j, ++p) {
                const Vec4& pl = elems[u16(p)];
                const f32 d0 = std::fmaf(w0, pl.w, std::fmaf(z0, pl.z, std::fmaf(x0, pl.x, y0 * f32(pl.y))));
                if (d0 < 0.0f) continue;
                const f32 d1 = std::fmaf(w1, pl.w, std::fmaf(z1, pl.z, std::fmaf(x1, pl.x, y1 * f32(pl.y))));
                if (d1 >= 0.0f) continue;
                const f32 t = d0 / (d0 - d1);
                if (best >= t) continue;
                best = t;
                cur.key = t;
                cur.index = u16(k);
                cur.sphere = u16(p);
                cur._08 = u16(p - j);
            }
            if (best >= 0.0f) seg_heap_push2(cur);
            continue;
        }
        // a sphere
        ++p;
        const f32 ey = y0 - f32(e.y), ex = x0 - f32(e.x), ez = z0 - f32(e.z);
        const f32 c = std::fmaf(ez, ez, std::fmaf(ex, ex, ey * ey)) - f32(e.w) * f32(e.w);
        if (c < 0.0f) continue;   // starts inside
        const f32 eb = std::fmaf(dz, ez, std::fmaf(dx, ex, dy * ey));
        const f32 eb2 = eb + eb;
        const f32 ed = std::fmaf(eb2, eb2, a4 * c);
        if (ed <= 0.0f) continue;
        const f32 t = (-eb2 - std::sqrt(ed)) / a2;
        if (!(t >= 0.0f) || !(t <= 1.0f)) continue;
        cur.key = t;
        cur.index = u16(k);
        cur.sphere = u16(p - 1);
        seg_heap_push2(cur);
    }

    SegHeapEntry2* h = seg_heap2();
    for (;;) {
        if (s32(seg_count2()) <= 1) return 0;
        const SegHeapEntry2 top = h[1];
        const s32 n = s32(seg_count2()) - 1;
        seg_count2() = n;
        if (n != 1) {   // the last entry to the root, sifted down
            h[1] = h[n];
            s32 i = 1;
            for (s32 ch = 2; ch != 0 && s32(seg_count2()) > ch; ) {
                if (s32(seg_count2()) > ch + 1 && !(f32(h[ch].key) < f32(h[ch + 1].key))) ++ch;
                if (f32(h[i].key) <= f32(h[ch].key)) break;
                const SegHeapEntry2 t = h[ch];
                h[ch] = h[i];
                h[i] = t;
                i = ch;
                ch *= 2;
            }
        }
        const f32 t = top.key;
        const u32 k = top.index;
        const u32 pi = top.sphere;
        u32 mat = 0;
        if (u32(m->num_materials) != 0) {
            const u8* idx = hulls ? m->arrays[6].get() : m->arrays[2].get();
            mat = addr_of(m->arrays[0].get()) + u32(idx[pi]) * u32(m->material_stride);
            if (mat && (u32(*ptr<be<u32>>(mat + u32(g_coll_material_flags))) & u32(q.mask))) continue;
        }
        const f32 x = std::fmaf(dx, t, x0);
        const f32 y = std::fmaf(dy, t, y0);
        const f32 z = std::fmaf(dz, t, z0);
        const f32 w = std::fmaf(dw, t, w0);
        CollHit2& hit = coll_hit2();
        const Vec4& e = elems[pi];
        f32 nx, ny, nz;
        if (!hulls || counts[k] == 1) {   // a sphere: the normal from its centre
            ny = y - f32(e.y);
            nx = x - f32(e.x);
            nz = z - f32(e.z);
        } else {   // a hull face: the point must not be outside the hull's other faces
            bool outside = false;
            u32 o = top._08;
            for (u32 left = counts[k]; left != 0; --left, ++o) {
                if (u16(o) == pi) continue;
                const Vec4& op = elems[u16(o)];
                if (std::fmaf(w, op.w, std::fmaf(z, op.z, std::fmaf(x, op.x, y * f32(op.y)))) > 0.001f) {
                    outside = true;
                    break;
                }
            }
            if (outside) continue;
            nx = e.x;
            ny = e.y;
            nz = e.z;
        }
        hit.point.x = x;
        hit.point.y = y;
        hit.point.z = z;
        hit.point.w = w;
        const f32 len = std::sqrt(std::fmaf(nz, nz, std::fmaf(nx, nx, ny * ny)));
        if (len != 0.0f) {
            const f32 inv = 1.0f / len;
            nz = nz * inv;
            nx = nx * inv;
            ny = ny * inv;
        }
        hit.normal.x = nx;
        hit.normal.y = ny;
        hit.normal.z = nz;
        hit.normal.w = 0.0f;
        hit.t = t;
        hit.material = mat;
        hit._30 = (hulls ? m->arrays[5].get() : m->arrays[1].get())[k];
        if (!report) return 1;
        const s32 res = q.report();
        if (res == kCollContinue) continue;
        return res == kCollStop ? kCollStop : 1;
    }
}

// @gow2 00261018  slot 0x1c (GOW1 collision_mesh_hit_sphere 0x16af80 over GOW2's mesh; no skip-mesh query flag): the
// mesh's spheres (the low byte of +0x34; zero ones skipped) the sphere (c, r) overlaps, keyed (distance - radius) / r
// and reported nearest first. A material the query's mask (+4) hits is passed over. The contact: the point between
// the centres at r * key / (sphere radius + r * key) (w too), the unit direction from the sphere, t the key, the
// material and the sphere's joint (+0x48) in +0x30. 0 none, 1, or kCollStop from the report.
s32 collision_mesh_sphere_query2(CollisionMesh2* m, Vec4 c, f32 r) {
    CollQuery2& q = coll_query2();
    const f32 cx = c.x, cy = c.y, cz = c.z, cw = c.w;
    seg_count2() = 1;
    const u32 n = u32(m->num_spheres) & 0xff;
    const Vec4* world = m->world_spheres.get();
    auto* report = q.report.get();
    mesh_update_if_stale2(m);
    SegHeapEntry2 cur{};   // reused (its _08 is never set)
    u32 v = 0;
    for (u32 i = 0; i != n; ++i) {
        const Vec4& sp = world[u16(v)];
        ++v;
        if (vec_zero2(sp)) continue;
        const f32 dy = cy - f32(sp.y), dx = cx - f32(sp.x), dz = cz - f32(sp.z);
        const f32 reach = r + f32(sp.w);
        const f32 d2 = std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy));
        if (!(reach * reach > d2)) continue;
        cur.key = (std::sqrt(d2) - f32(sp.w)) / r;
        cur.index = u16(i);
        cur.sphere = u16(v - 1);
        seg_heap_push2(cur);
    }
    SegHeapEntry2* h = seg_heap2();
    for (;;) {
        if (s32(seg_count2()) <= 1) return 0;
        const s32 cnt = s32(seg_count2()) - 1;
        seg_count2() = cnt;
        const SegHeapEntry2 top = h[1];
        if (cnt != 1) {
            h[1] = h[cnt];
            s32 i = 1;
            for (s32 ch = 2; ch < cnt; ch *= 2) {
                if (ch + 1 < cnt && !(f32(h[ch].key) < f32(h[ch + 1].key))) ++ch;
                if (f32(h[i].key) <= f32(h[ch].key)) break;
                const SegHeapEntry2 t = h[ch];
                h[ch] = h[i];
                h[i] = t;
                i = ch;
            }
        }
        const u32 si = u16(top.sphere);
        u32 mat = 0;
        if (u32(m->num_materials) != 0) {
            mat = addr_of(m->arrays[0].get()) + u32(m->arrays[2].get()[si]) * u32(m->material_stride);
            if (mat && (u32(*ptr<be<u32>>(mat + u32(g_coll_material_flags))) & u32(q.mask))) continue;
        }
        const f32 key = top.key;
        const Vec4& sp = world[si];
        const f32 rk = key * r;
        const f32 t = rk / (f32(sp.w) + rk);
        const f32 dy = cy - f32(sp.y), dz = cz - f32(sp.z), dx = cx - f32(sp.x);
        CollHit2& hit = coll_hit2();
        hit.point.x = cx - dx * t;
        hit.point.y = cy - dy * t;
        hit.point.z = cz - dz * t;
        hit.point.w = cw - (cw - f32(sp.w)) * t;
        f32 nx = dx, ny = dy, nz = dz;
        const f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
        if (len != 0.0f) {
            const f32 inv = 1.0f / len;
            nz = dz * inv;
            nx = dx * inv;
            ny = dy * inv;
        }
        hit.normal.x = nx;
        hit.normal.y = ny;
        hit.normal.z = nz;
        hit.normal.w = 0.0f;
        hit.t = key;
        hit.material = mat;
        hit._30 = m->arrays[1].get()[u16(top.index)];
        if (!report) return 1;
        const s32 res = q.report();
        if (res == kCollContinue) continue;
        return res == kCollStop ? kCollStop : 1;
    }
}

namespace {
// GOW2's collision material record (the mesh's +0x44 array, +0x40 bytes apart): GOW1 kept a directional flag at +0x20;
// GOW2 has a depth mode, a chain of materials and a depth band each maps to a value
struct CollMaterial2 {
    be<u32> id;           // 0x00
    s8 depth_mode;        // 0x04 0 nearest face, 1 along `dir` (0..1 of the hull's span), 2 nearest face facing across `dir`
    u8 _05;
    be<s16> next;         // 0x06 the next material in the chain (< 0: none)
    be<f32> dir[3];       // 0x08
    u8 _14[4];
    be<f32> depth_lo;     // 0x18 the depth band
    be<f32> depth_hi;     // 0x1c
    be<f32> value_lo;     // 0x20 what the contact's t becomes at / below depth_lo
    be<f32> value_hi;     // 0x24 at / above depth_hi (linear in between)
};
GOWC_OFFSET(CollMaterial2, depth_lo, 0x18);
GOWC_OFFSET(CollMaterial2, value_hi, 0x24);

// a direction normalized when it has a length (1 / len, then three products)
void dir_unit2(const CollMaterial2* mat, f32& dx, f32& dy, f32& dz) {
    dx = mat->dir[0];
    dy = mat->dir[1];
    dz = mat->dir[2];
    const f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
    if (len != 0.0f) {
        const f32 inv = 1.0f / len;
        dz = dz * inv;
        dx = dx * inv;
        dy = dy * inv;
    }
}
}  // namespace

// @gow2 002607a0  the depth of a point inside a convex hull (GOW1 coll_hull_depth 0x16a924), by the material's mode
// (+4): 0 the distance to the nearest face, 2 the same over the faces not facing along the direction (|n.dir| <= 0.99999),
// both times 1/16; 1: how far along the direction the point went in, 0..1 of the hull's span (the face the direction
// enters most steeply against the one it leaves most steeply; no guard on an open span). Other modes 1e10.
f32 coll_hull_depth2(Vec4 pt, const CollMaterial2* mat, const Vec4* planes, u32 n) {
    const f32 x = pt.x, y = pt.y, z = pt.z, w = pt.w;
    const s32 mode = mat->depth_mode;
    auto face_dist = [&](const Vec4& p) {
        const f32 a = p.x, b = p.y, c = p.z, d = p.w;
        const f32 len = std::sqrt(std::fmaf(c, c, std::fmaf(a, a, b * b)));
        return -(std::fmaf(w, d, std::fmaf(c, z, std::fmaf(a, x, b * y))) / len);
    };
    if (mode == 1) {
        f32 dx, dy, dz;
        dir_unit2(mat, dx, dy, dz);
        f32 enter = 0.0f, leave = 0.0f;           // f1 / f28: the plane's distance along the direction
        f32 enter_dot = 0.0f, leave_dot = 0.0f;   // the most negative / most positive n.dir so far
        for (u32 i = 0; i < n; ++i) {
            const Vec4& p = planes[i];
            const f32 a = p.x, b = p.y, c = p.z, d = p.w;
            const f32 dot = std::fmaf(d, 0.0f, std::fmaf(c, dz, std::fmaf(a, dx, b * dy)));
            const f32 dist = std::fmaf(d, w, std::fmaf(c, z, std::fmaf(a, x, b * y)));
            if (enter_dot > dot) {
                enter_dot = dot;
                enter = dist / dot;
            } else if (!(leave_dot >= dot)) {
                leave_dot = dot;
                leave = dist / dot;
            }
        }
        return enter / (enter - leave);
    }
    if (mode == 2) {
        f32 dx, dy, dz;
        dir_unit2(mat, dx, dy, dz);
        f32 best = 1e10f;
        for (u32 i = 0; i < n; ++i) {
            const Vec4& p = planes[i];
            const f32 a = p.x, b = p.y, c = p.z, d = p.w;
            if (std::fabs(std::fmaf(d, 0.0f, std::fmaf(c, dz, std::fmaf(a, dx, b * dy)))) > 0.99999f) continue;
            const f32 dist = face_dist(p);
            if (!(best < dist)) best = dist;
        }
        return best * 0.0625f;
    }
    if (mode != 0) return 1e10f;
    f32 best = 1e10f;
    for (u32 i = 0; i < n; ++i) {
        const f32 dist = face_dist(planes[i]);
        if (!(best < dist)) best = dist;
    }
    return best * 0.0625f;
}

// @gow2 00260a68  slot 0x24 (GOW1 collision_mesh_hit_point 0x16ab10 over GOW2's mesh): is the point inside one of the
// spheres (or hulls)? A material the query's mask (+4) skips (only for a mesh of kind 0, +0x30) is passed over. Each
// hit is reported with the depth (query flag 8: sphere radius minus distance times 1/16, or the hull depth helper) in
// t; with a depth, the material chain is walked (from the hit material over +6), the contact's t mapped through each
// material's band and the report called once per material; only the last result counts. The depth is not reset
// between hits. 0 no hit, 1, or kCollStop.
s32 collision_mesh_hit_point2(CollisionMesh2* m, Vec4 pt) {
    CollQuery2& q = coll_query2();
    const u32 want_depth = u32(q.flags) & kCollQueryDepth;
    auto* report = q.report.get();
    const bool hulls = u32(m->num_groups) != 0;
    u32 count;
    const Vec4* elems;
    if (hulls) {
        count = m->num_groups;
        elems = m->world_planes.get();
    } else {
        count = reinterpret_cast<const u8*>(&m->num_spheres)[3];   // the low byte of the count
        elems = m->world_spheres.get();
    }
    const f32 x = pt.x, y = pt.y, z = pt.z, w = pt.w;
    mesh_update_if_stale2(m);
    count &= 0xff;
    const u8* counts = m->arrays[4].get();
    auto material_at = [&](u32 index) -> u32 {
        return u32(m->num_materials) != 0 ? addr_of(m->arrays[0].get()) + index * u32(m->material_stride) : 0u;
    };

    f32 depth = 0.0f;
    u32 p = 0;   // the entry (plane / sphere) index
    for (u32 k = 0; k != count; ++k) {
        const u32 first = u16(p);
        const Vec4& e = elems[first];
        if (vec_zero2(e)) {
            p += hulls ? u32(counts[u16(k)]) : 1u;
            continue;
        }
        u32 n = 1;
        u32 mat;
        if (hulls) {
            n = counts[u16(k)];
            mat = material_at(m->arrays[6].get()[first]);
        } else {
            mat = material_at(m->arrays[2].get()[first]);
        }
        if (u32(m->kind) == 0 && u32(q.mask) != 0 && mat != 0 &&
            (u32(q.mask) & u32(*ptr<be<u32>>(mat + u32(g_coll_material_flags)))) != 0) {
            p = first + n;
            continue;
        }
        if (hulls && n != 1) {   // a hull: inside when on the inner side of every plane
            bool outside = false;
            if (g_ptdbg2) {   // (n1 test aid: each plane's side of the point)
                std::fprintf(stderr, "[hull] %u mat %08x %u planes:", k, mat ? u32(*ptr<be<u32>>(mat)) : 0u, n);
                for (u32 i = 0; i < n; ++i) {
                    const Vec4& pl = elems[u16(first + i)];
                    std::fprintf(stderr, " (%.3f %.3f %.3f %.1f: %.1f)", f32(pl.x), f32(pl.y), f32(pl.z), f32(pl.w),
                                 std::fmaf(w, pl.w, std::fmaf(z, pl.z, std::fmaf(x, pl.x, y * f32(pl.y)))));
                }
                std::fprintf(stderr, "\n");
            }
            for (u32 left = n; left != 0; --left) {
                const Vec4& pl = elems[u16(p)];
                ++p;
                if (std::fmaf(w, pl.w, std::fmaf(z, pl.z, std::fmaf(x, pl.x, y * f32(pl.y)))) > 0.0f) {
                    outside = true;
                    break;
                }
            }
            if (outside) {
                p = first + n;
                continue;
            }
            if (want_depth) depth = coll_hull_depth2(pt, ptr<const CollMaterial2>(mat), &elems[first], n);
        } else {   // a sphere
            ++p;
            const f32 r = e.w;
            const f32 dy = y - f32(e.y), dx = x - f32(e.x), dz = z - f32(e.z);
            const f32 d2 = std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy));
            if (!(r * r > d2)) continue;
            if (want_depth) depth = (r - std::sqrt(d2)) * 0.0625f;
        }
        CollHit2& h = coll_hit2();
        h.normal.w = 0.0f;
        h.point.x = x;
        h.point.y = y;
        h.point.z = z;
        h.point.w = w;
        h.normal.x = 0.0f;
        h.normal.y = 0.0f;
        h.normal.z = 0.0f;
        h.t = depth;
        h._30 = (hulls ? m->arrays[5].get() : m->arrays[1].get())[u16(k)];
        h.material = mat;
        if (!report) return 1;
        s32 res;
        if (!want_depth) {
            res = q.report();
        } else {
            for (;;) {
                const auto* cm = ptr<const CollMaterial2>(mat);
                const f32 lo = cm->depth_lo;
                if (depth <= lo) {
                    h.t = f32(cm->value_lo);
                } else {
                    const f32 hi = cm->depth_hi;
                    if (depth >= hi) h.t = f32(cm->value_hi);
                    else h.t = std::fmaf((depth - lo) / (hi - lo), f32(cm->value_hi) - f32(cm->value_lo), cm->value_lo);
                }
                res = q.report();
                const s32 next = s16(cm->next);
                if (next < 0) break;
                mat = material_at(u32(next));
                h.material = mat;
            }
        }
        if (res == kCollContinue) continue;
        return res == kCollStop ? kCollStop : 1;
    }
    return 0;
}

// two touching spheres (GOW1 CollSpherePair; GOW2 fills the key with the far distance, negated)
struct CollSpherePair2 {
    be<f32> key;
    be<u16> joint_a, joint_b;     // indices into the meshes' sphere joints (+0x48, bytes)
    be<u16> sphere_a, sphere_b;   // indices into their world spheres / sphere materials (+0x4c)
};
static_assert(sizeof(CollSpherePair2) == 0xc);

// @gow2 0025fe28  GOW1 coll_report_sphere_pair 0x16a11c over GOW2's mesh, query and hit: the contact of sphere_a
// of a with sphere_b of b told to both sides' reports (the hit's +0x24 is the other collision object itself; the
// joints are bytes; no group or part); how many answered something other than kCollContinue
s32 coll_report_sphere_pair2(CollisionMesh2* a, CollisionMesh2* b, const CollQuery2* qa, const CollQuery2* qb,
                             const CollSpherePair2* e) {
    const Vec4& pa = a->world_spheres.get()[u16(e->sphere_a)];
    const Vec4& pb = b->world_spheres.get()[u16(e->sphere_b)];
    f32 dy = f32(pa.y) - f32(pb.y);
    f32 dx = f32(pa.x) - f32(pb.x);
    f32 dz = f32(pa.z) - f32(pb.z);
    const f32 ra = pa.w;
    const f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
    if (len != 0.0f) {
        const f32 inv = 1.0f / len;
        dz = dz * inv;
        dx = dx * inv;
        dy = dy * inv;
    }
    const u8 joint_a = a->arrays[1].get()[u16(e->joint_a)];
    const u8 joint_b = b->arrays[1].get()[u16(e->joint_b)];
    auto material = [](CollisionMesh2* m, u32 i) -> u32 {
        if (u32(m->num_materials) == 0) return 0u;
        return addr_of(m->arrays[0].get()) + u32(m->arrays[2].get()[i]) * u32(m->material_stride);
    };
    const u32 mat_a = material(a, u16(e->sphere_a));
    const u32 mat_b = material(b, u16(e->sphere_b));
    CollHit2& h = coll_hit2();
    h.point.w = 1.0f;
    h.t = 0.0f;
    h.point.z = f32(pa.z) - dz * ra;
    h.point.x = f32(pa.x) - ra * dx;
    h.point.y = f32(pa.y) - ra * dy;
    s32 ra_res = 0;
    if (qa->report.get()) {
        coll_query2() = *qa;
        h.normal.w = 0.0f;
        h.shape = addr_of(b->owner.get());
        h.normal.x = dx;
        h.normal.y = dy;
        h.normal.z = dz;
        h.material = mat_b;
        h._2c = mat_a;
        h._30 = joint_b;
        h._32 = joint_a;
        ra_res = coll_query2().report() != kCollContinue ? 1 : 0;
    }
    s32 rb_res = 0;
    if (qb->report.get()) {
        coll_query2() = *qb;
        h._32 = joint_b;
        h.normal.x = -dx;
        h.normal.y = -dy;
        h.normal.z = -dz;
        h.normal.w = -0.0f;   // TOC 0x53eff4
        h.shape = addr_of(a->owner.get());
        h.material = mat_a;
        h._2c = mat_b;
        h._30 = joint_a;
        rb_res = coll_query2().report() != kCollContinue ? 1 : 0;
    }
    return ra_res + rb_res;
}

// @gow2 0026016c  GOW1 collide_spheres_spheres 0x16a4b8 over GOW2's mesh: the first overlapping pair of world
// spheres (zero ones skipped) whose reports take it
s32 collide_spheres_spheres2(CollisionMesh2* a, CollisionMesh2* b, CollQuery2* qa, CollQuery2* qb) {
    const u32 na = a->num_spheres;
    const u32 nb = b->num_spheres;
    const Vec4* wa = a->world_spheres.get();
    const Vec4* wb = b->world_spheres.get();
    for (u32 i = 0; i != na; ++i) {
        const Vec4& sa = wa[i];
        if (vec_zero2(sa) || nb == 0) continue;
        const f32 xa = sa.x, ya = sa.y, za = sa.z, ra = sa.w;
        for (u32 j = 0; j != nb; ++j) {
            const Vec4& sb = wb[j];
            if (vec_zero2(sb)) continue;
            const f32 dy = ya - f32(sb.y);
            const f32 dx = xa - f32(sb.x);
            const f32 rr = ra + f32(sb.w);
            const f32 dz = za - f32(sb.z);
            if (!(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)) - rr * rr <= 0.0f)) continue;
            CollSpherePair2 e;
            e.key = -f32(*reinterpret_cast<const be<f32>*>(g_0056bc90 + 0x28));
            e.joint_a = u16(i);
            e.joint_b = u16(j);
            e.sphere_a = u16(i);
            e.sphere_b = u16(j);
            if (coll_report_sphere_pair2(a, b, qa, qb, &e)) return 1;
        }
    }
    return 0;
}

// ---- mesh against mesh (spheres of a against the hulls of b)

// a sphere of a against a hull (or one-plane hull, a sphere) of b (GOW1 CollHullContact; entries of the heap)
struct CollHullContact2 {
    be<f32> key;          // 0x00 the depth (a sphere hull: the segment test's t)
    be<u16> joint_a;      // 0x04 index into a's sphere joints (+0x48)
    be<u16> hull;         // 0x06 b's hull (plane counts +0x54, joints +0x58)
    be<u16> sphere_a;     // 0x08 a's world sphere / sphere material (+0x4c)
    be<u16> plane;        // 0x0a b's face (world planes / group materials +0x5c)
    be<u16> _0c;
    be<u16> first_plane;  // 0x0e the hull's first plane
};
static_assert(sizeof(CollHullContact2) == 0x10);

namespace {
// the collision scratch's hull heap: the count at +4 (0x7efbc0), 16-byte entries from +8 (entry 0 unused)
be<s32>& hull_count2() { return *reinterpret_cast<be<s32>*>(g_007efbbc + 4); }
CollHullContact2* hull_heap2() { return reinterpret_cast<CollHullContact2*>(g_007efbbc + 8); }
// a min-heap on the key
void hull_heap_push2(const CollHullContact2& e) {
    CollHullContact2* h = hull_heap2();
    s32 c = hull_count2();
    h[c] = e;
    for (s32 parent = c >> 1; parent > 0; parent >>= 1) {
        if (f32(h[parent].key) <= f32(e.key)) break;
        h[c] = h[parent];
        h[parent] = e;
        c = parent;
    }
    hull_count2() = s32(hull_count2()) + 1;
}
// a material record of the mesh: index arrays[which][i] into its materials (+0x44, +0x40 apart), 0 when it has none
u32 mesh_material2(const CollisionMesh2* m, u32 which, u32 i) {
    if (u32(m->num_materials) == 0) return 0u;
    return addr_of(m->arrays[0].get()) + u32(m->arrays[which].get()[u16(i)]) * u32(m->material_stride);
}
constexpr u32 kSphereJoints = 1, kSphereMats = 2, kGroupCounts = 4, kGroupJoints = 5, kGroupMats = 6;
}  // namespace

// @gow2 0025f15c  (GOW2 only; GOW1 coll_report_sphere_hull 0x169c54 is its model) sphere sphere_a of a touching
// the one-plane hull (a sphere: world plane e->plane) of b, told to both sides' reports: the contact is on a's
// sphere along the unit direction from b's centre, t the key (0 below 2), the joints and materials bytes of
// GOW2's arrays, +0x24 the other collision object. How many answered something other than kCollContinue.
s32 coll_report_sphere_hull2(CollisionMesh2* a, CollisionMesh2* b, const CollQuery2* qa, const CollQuery2* qb,
                             const CollHullContact2* e) {
    f32 t = e->key;
    if (!(t >= 2.0f)) t = 0.0f;
    const Vec4& pa = a->world_spheres.get()[u16(e->sphere_a)];
    const Vec4& pb = b->world_planes.get()[u16(e->plane)];
    f32 dy = f32(pa.y) - f32(pb.y);
    f32 dx = f32(pa.x) - f32(pb.x);
    f32 dz = f32(pa.z) - f32(pb.z);
    const f32 ra = pa.w;
    const f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
    if (len != 0.0f) {
        const f32 inv = 1.0f / len;
        dz = dz * inv;
        dx = dx * inv;
        dy = dy * inv;
    }
    const f32 hz = f32(pa.z) - dz * ra;
    const f32 hx = f32(pa.x) - ra * dx;
    const f32 hy = f32(pa.y) - dy * ra;
    CollHit2& h = coll_hit2();
    s32 ra_res = 0;
    if (qa->report.get()) {
        coll_query2() = *qa;
        h.point.w = 1.0f;
        h.point.x = hx;
        h.point.y = hy;
        h.point.z = hz;
        h.normal.w = 0.0f;
        h.normal.x = dx;
        h.normal.y = dy;
        h.normal.z = dz;
        h.t = t;
        h.shape = addr_of(b->owner.get());
        h.material = mesh_material2(b, kGroupMats, e->plane);
        h._2c = mesh_material2(a, kSphereMats, e->sphere_a);
        h._30 = b->arrays[kGroupJoints].get()[u16(e->hull)];
        h._32 = a->arrays[kSphereJoints].get()[u16(e->joint_a)];
        ra_res = coll_query2().report() != kCollContinue ? 1 : 0;
    }
    s32 rb_res = 0;
    if (qb->report.get()) {
        coll_query2() = *qb;
        h.point.x = hx;
        h.point.y = hy;
        h.point.z = hz;
        h.point.w = 1.0f;
        h.normal.x = -dx;
        h.normal.y = -dy;
        h.normal.z = -dz;
        h.normal.w = -0.0f;   // TOC 0x53eff4
        h.t = t;
        h.shape = addr_of(a->owner.get());
        h.material = mesh_material2(a, kSphereMats, e->sphere_a);
        h._2c = mesh_material2(b, kGroupMats, e->plane);
        h._30 = a->arrays[kSphereJoints].get()[u16(e->joint_a)];
        h._32 = b->arrays[kGroupJoints].get()[u16(e->hull)];
        rb_res = coll_query2().report() != kCollContinue ? 1 : 0;
    }
    return ra_res + rb_res;
}

// @gow2 0025e9d8  GOW1 coll_report_sphere_face 0x16b848 over GOW2's mesh, query and contact: sphere sphere_a of a
// resting on face e->plane of hull e->hull of b. The hull's other faces must not separate the sphere; when one or
// two of them also cut it, the contact moves to that edge (segment against cylinder) or corner (segment against
// sphere). Both tests get a zero-length segment, so those contacts are always dropped, as in GOW1. Then both sides'
// reports (+0x24 the other collision object, byte joints and materials of GOW2's arrays); how many answered
// something other than kCollContinue.
s32 coll_report_sphere_face2(CollisionMesh2* a, CollisionMesh2* b, const CollQuery2* qa, const CollQuery2* qb,
                             const CollHullContact2* e) {
    const u32 face = u16(e->plane);
    const Vec4* planes = b->world_planes.get();
    const Vec4& s = a->world_spheres.get()[u16(e->sphere_a)];
    const Vec4& fp = planes[face];
    f32 t = e->key;
    const f32 r = s.w;
    f32 sz = s.z, sy = s.y, sx = s.x;
    f32 nz = fp.z, ny = fp.y, nx = fp.x;
    if (!(t >= -2.0f)) t = 0.0f;
    f32 pw = 1.0f, nw = 0.0f;
    const u32 count = b->arrays[kGroupCounts].get()[u16(e->hull)];
    if (count != 0) {
        u32 cut[2] = {};
        s32 ncut = 0;
        u32 k = u16(e->first_plane);
        for (u32 n = count; n != 0; --n, ++k) {
            const u32 kk = u16(k);
            if (kk == face) continue;
            const Vec4& q = planes[kk];
            const f32 d = (std::fmaf(sz, q.z, std::fmaf(sx, q.x, sy * f32(q.y))) + f32(q.w)) - r;
            if (d > 0.0f) return 0;   // outside another face
            const f32 edge = (std::fmaf(nz, q.z, std::fmaf(nx, q.x, ny * f32(q.y))) - 1.0f) * r;
            if (edge >= d || ncut > 1) continue;
            cut[ncut++] = kk;
        }
        if (ncut == 1 || ncut == 2) {
            Vec4 sphere, zero, pt;
            sphere.x = sx;
            sphere.y = sy;
            sphere.z = sz;
            sphere.w = 1.0f;
            zero.x = zero.y = zero.z = zero.w = 0.0f;
            s32 hit;
            if (ncut == 1) {
                Vec4 dir;
                if (!coll_plane_plane(fp, planes[cut[0]], &pt, &dir)) return 0;
                hit = coll_segment_cylinder(sphere, zero, pt, dir, r, 1);
            } else {
                if (!coll_three_planes(fp, planes[cut[0]], planes[cut[1]], &pt)) return 0;
                hit = coll_segment_sphere(sphere, zero, pt, r, 1);
            }
            if (!hit) return 0;
            const CollHit2& h = coll_hit2();
            sx = h.point.x;
            t = h.t;
            nz = h.normal.z;
            ny = h.normal.y;
            nx = h.normal.x;
            nw = h.normal.w;
            pw = h.point.w;
            sz = h.point.z;
            sy = h.point.y;
        }
    }
    const f32 hw = pw - nw * r;
    const f32 hy = sy - ny * r;
    const f32 hz = sz - nz * r;
    const f32 hx = sx - nx * r;
    CollHit2& h = coll_hit2();
    s32 ra_res = 0;
    if (qa->report.get()) {
        coll_query2() = *qa;
        h.point.x = hx;
        h.point.y = hy;
        h.point.z = hz;
        h.point.w = hw;
        h.normal.x = nx;
        h.normal.y = ny;
        h.normal.z = nz;
        h.normal.w = nw;
        h.t = t;
        h.shape = addr_of(b->owner.get());
        h.material = mesh_material2(b, kGroupMats, face);
        h._2c = mesh_material2(a, kSphereMats, e->sphere_a);
        h._30 = b->arrays[kGroupJoints].get()[u16(e->hull)];
        h._32 = a->arrays[kSphereJoints].get()[u16(e->joint_a)];
        ra_res = coll_query2().report() != kCollContinue ? 1 : 0;
    }
    s32 rb_res = 0;
    if (qb->report.get()) {
        coll_query2() = *qb;
        h.point.x = hx;
        h.point.y = hy;
        h.point.z = hz;
        h.point.w = hw;
        h.normal.x = -nx;
        h.normal.y = -ny;
        h.normal.z = -nz;
        h.normal.w = -nw;
        h.t = t;
        h.shape = addr_of(a->owner.get());
        h.material = mesh_material2(a, kSphereMats, e->sphere_a);
        h._2c = mesh_material2(b, kGroupMats, face);
        h._30 = a->arrays[kSphereJoints].get()[u16(e->joint_a)];
        h._32 = b->arrays[kGroupJoints].get()[u16(e->hull)];
        rb_res = coll_query2().report() != kCollContinue ? 1 : 0;
    }
    return ra_res + rb_res;
}

// @gow2 0025f5c4  GOW1 collide_meshes 0x16c02c over GOW2's mesh: every sphere of a against every hull of b. A
// one-plane hull is a sphere (a zero-length segment test, which never hits); a hull is touched when the sphere
// cuts every face, the contact face being the one it is least deep behind (key: minus the far distance), and a
// NaN distance gives a contact keyed by that NaN. Contacts are sorted on the key and offered deepest first to
// 0x25f15c (sphere hulls) / 0x25e9d8 (faces) until one is taken: 1, else 0.
s32 collide_meshes2(CollisionMesh2* a, CollisionMesh2* b, const CollQuery2* qa, const CollQuery2* qb) {
    CollHullContact2 cur{};   // reused between contacts: fields not set for one keep the last values
    hull_count2() = 1;
    const s32 na = s32(u32(a->num_spheres));
    const u8* counts = b->arrays[kGroupCounts].get();
    for (s32 i = 0; i < na; ++i) {
        const Vec4& sp = a->world_spheres.get()[u16(i)];
        const f32 x = sp.x, y = sp.y, z = sp.z, r = sp.w;
        if (x == 0.0f && y == 0.0f && z == 0.0f && r == 0.0f) continue;
        const s32 ng = s32(u32(b->num_groups));
        u32 p = 0;
        for (s32 g = 0; g < ng; ++g) {
            const u32 count = counts[u16(g)];
            if (count == 1) {   // a sphere
                const Vec4& c = b->world_planes.get()[u16(p)];
                ++p;
                if (vec_zero2(c)) continue;
                Vec4 from, zero;
                from.x = x;
                from.y = y;
                from.z = z;
                from.w = r;
                zero.x = zero.y = zero.z = zero.w = 0.0f;
                if (!coll_segment_sphere(from, zero, c, f32(c.w) + r, 0)) continue;
                cur.key = f32(coll_hit2().t);
                cur.hull = u16(g);
                cur.plane = u16(p - 1);
                cur.joint_a = u16(i);
                cur.sphere_a = u16(i);
                hull_heap_push2(cur);
                continue;
            }
            if (count != 0) {
                const f32 far_key = -coll_far2();
                f32 best = far_key;
                f32 nan_best = -1.0f;
                s32 inside = 0;
                u32 k = 0;
                for (u32 n = count; n != 0; --n, ++k, ++p) {
                    const Vec4& pl = b->world_planes.get()[u16(p)];
                    if (vec_zero2(pl)) continue;
                    const f32 d = (f32(pl.w) - r) + std::fmaf(pl.z, z, std::fmaf(pl.x, x, f32(pl.y) * y));
                    if (!(d < 0.0f)) {
                        if (d >= 0.0f) continue;
                        const f32 q = d / (d - d);   // a NaN distance
                        if (q <= nan_best) continue;
                        nan_best = q;
                        cur.key = q;
                    } else {
                        ++inside;
                        if (d <= best) continue;
                        best = d;
                        cur.key = far_key;
                    }
                    cur.plane = u16(p);
                    cur.first_plane = u16(p - k);
                    cur.joint_a = u16(i);
                    cur.sphere_a = u16(i);
                    cur.hull = u16(g);
                }
                if (nan_best >= 0.0f) hull_heap_push2(cur);
                if (s32(u32(counts[u16(g)])) > inside) continue;
            }
            hull_heap_push2(cur);   // every face cut (or a hull without faces)
        }
    }

    CollHullContact2* h = hull_heap2();
    while (s32(hull_count2()) > 1) {
        const s32 n = s32(hull_count2()) - 1;
        cur = h[1];
        hull_count2() = n;
        if (n != 1) {   // the last entry to the root, sifted down
            h[1] = h[n];
            s32 i = 1;
            for (s32 c = 2; c < n;) {
                if (c + 1 < n && !(f32(h[c].key) <= f32(h[c + 1].key))) ++c;
                if (f32(h[i].key) <= f32(h[c].key)) break;
                const CollHullContact2 t = h[c];
                h[c] = h[i];
                h[i] = t;
                i = c;
                c *= 2;
            }
        }
        s32 res;
        if (counts[u16(cur.hull)] == 1) res = coll_report_sphere_hull2(a, b, qa, qb, &cur);
        else res = coll_report_sphere_face2(a, b, qa, qb, &cur);
        if (res) return 1;
    }
    return 0;
}

// @gow2 0025fe0c  GOW1 collide_meshes_swapped 0x16c868
s32 collide_meshes_swapped2(CollisionMesh2* a, CollisionMesh2* b, const CollQuery2* qa, const CollQuery2* qb) {
    return collide_meshes2(b, a, qb, qa);
}

// @gow2 0025fdc8  GOW1 collide_meshes_ordered 0x16c824: the smaller mesh (by world bounding radius, +0x24) first
s32 collide_meshes_ordered2(CollisionMesh2* a, CollisionMesh2* b, const CollQuery2* qa, const CollQuery2* qb) {
    const f32 ra = *reinterpret_cast<const be<f32>*>(&a->_18[3]);
    const f32 rb = *reinterpret_cast<const be<f32>*>(&b->_18[3]);
    if (ra <= rb) return collide_meshes2(a, b, qa, qb);
    return collide_meshes2(b, a, qb, qa);
}

// @gow2 0025c6d4  GOW1 collide_bounds_bounds 0x1669c8 over GOW2's mesh, query and contact: two meshes of hulls
// only. Each tests the other's world sphere (+0x18, w 1) with its slot 0x1c (sphere query) under the other side's
// query without a report; when both touch, each side's report gets the contact with t = (1 - t) * the radius it
// tested, +0x24 the other collision object, +0x2c and +0x32 cleared (qb: the first test's contact). The count of
// reports that did not continue (the raw test results when a side has no report).
s32 collide_bounds_bounds2(CollisionMesh2* a, CollisionMesh2* b, const CollQuery2* qa, const CollQuery2* qb) {
    using HitSphereFn = s32 (*)(CollisionMesh2*, Vec4, f32);
    auto sphere_of = [](const CollisionMesh2* m, f32& r) {
        const auto* w = reinterpret_cast<const be<f32>*>(m->_18);
        r = w[3];
        Vec4 c;
        c.x = f32(w[0]);
        c.y = f32(w[1]);
        c.z = f32(w[2]);
        c.w = 1.0f;
        return c;
    };
    CollQuery2& q = coll_query2();
    CollHit2& h = coll_hit2();
    f32 rb;
    q = *qb;
    q.report = nullptr;
    const Vec4 cb = sphere_of(b, rb);
    s32 r1 = reinterpret_cast<HitSphereFn>(a->vt->slot[7])(a, cb, rb);
    const CollHit2 saved = h;
    if (r1 == 0) return 0;
    f32 ra;
    q = *qa;
    q.report = nullptr;
    const Vec4 ca = sphere_of(a, ra);
    s32 r2 = reinterpret_cast<HitSphereFn>(b->vt->slot[7])(b, ca, ra);
    q.report = qa->report;
    if (r2 == 0) return 0;
    if (qa->report.get()) {
        h.t = (1.0f - f32(h.t)) * ra;
        h.shape = addr_of(b->owner.get());
        h._32 = 0;
        h._2c = 0;
        r1 = qa->report() != kCollContinue ? 1 : 0;
    }
    if (qb->report.get()) {
        q = *qb;
        h = saved;
        h.t = (1.0f - f32(saved.t)) * rb;
        h.shape = addr_of(a->owner.get());
        h._32 = 0;
        h._2c = 0;
        r2 = qb->report() != kCollContinue ? 1 : 0;
    }
    return s32(u32(r1 + r2));
}

namespace {
// @gow2 0025d600  GOW1 collision_mesh_refresh 0x168088 over GOW2's mesh: once a frame (+0x78) its world spheres and
// planes brought up to its model's stamp
void collision_mesh_refresh2(CollisionMesh2* m) {
    if (s32(m->frame) == s32(render::g_video.frame)) return;
    m->frame = s32(render::g_video.frame);
    mesh_update_if_stale2(m);
}

using CollPairFn2 = s32 (*)(void*, void*, void*, void*);
const CollPairFn2 k_coll_pair2[4][4] = {   // GOW2 0x515ef8 (GOW1 g_coll_pair 0x4d5160)
    {nullptr, nullptr, nullptr, nullptr},
    {nullptr, reinterpret_cast<CollPairFn2>(collide_spheres_spheres2), reinterpret_cast<CollPairFn2>(collide_meshes2),
     reinterpret_cast<CollPairFn2>(collide_meshes2)},
    {nullptr, reinterpret_cast<CollPairFn2>(collide_meshes_swapped2), reinterpret_cast<CollPairFn2>(collide_bounds_bounds2),
     reinterpret_cast<CollPairFn2>(collide_meshes_swapped2)},
    {nullptr, reinterpret_cast<CollPairFn2>(collide_meshes_swapped2), reinterpret_cast<CollPairFn2>(collide_meshes2),
     reinterpret_cast<CollPairFn2>(collide_meshes_ordered2)},
};
}  // namespace

// @gow2 00260368  slot 0x2c (GOW2 only; level_touch_spheres2 asks it): which of the mesh's spheres the sphere
// (pt, radius) touches. A mesh of hulls only (no spheres) is taken as its one world sphere (+0x18), its material
// from the first hull's (+0x5c [0]) and joint +0x28; one of spheres goes over each (+0x70, joints +0x48, materials
// +0x4c). Each touch counts; when the query has a report, the contact gets the sphere's centre (w 1), the unit
// direction from it to pt (raw when pt is at the centre), t the sphere's radius, the material and joint (+0x30),
// and the report is called (a sphere's 12 stops: the count so far). Returns the count.
s32 collision_mesh_touch_sphere2(f32 radius, CollisionMesh2* m, Vec4 pt) {
    CollHit2& h = coll_hit2();
    CollQuery2& q = coll_query2();
    const f32 x = pt.x, y = pt.y, z = pt.z;
    auto material_at = [&](u32 index) -> u32 {
        return u32(m->num_materials) != 0 ? addr_of(m->arrays[0].get()) + index * u32(m->material_stride) : 0u;
    };
    auto contact = [&](f32 cx, f32 cy, f32 cz, f32 r, u32 mat, u32 joint) {
        const f32 dx = x - cx, dy = y - cy, dz = z - cz;
        const f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
        f32 nx = dx, ny = dy, nz = dz;
        if (len != 0.0f) {
            const f32 inv = 1.0f / len;
            nx = dx * inv;
            ny = dy * inv;
            nz = dz * inv;
        }
        h.point = Vec4{cx, cy, cz, 1.0f};
        h.normal.x = nx;
        h.normal.y = ny;
        h.normal.z = nz;
        h.normal.w = 0.0f;
        h.t = r;
        h.material = mat;
        h._30 = u16(joint);
    };
    if (u32(m->num_spheres) == 0) {
        if (u32(m->num_groups) == 0) return 0;
        mesh_update_if_stale2(m);
        const f32 cx = f32(*reinterpret_cast<be<f32>*>(&m->_18[0])), cy = f32(*reinterpret_cast<be<f32>*>(&m->_18[1]));
        const f32 cz = f32(*reinterpret_cast<be<f32>*>(&m->_18[2])), r = f32(*reinterpret_cast<be<f32>*>(&m->_18[3]));
        const u32 mat = material_at(m->arrays[6].get()[0]);
        const f32 dx = x - cx, dy = y - cy, dz = z - cz;
        const f32 reach = radius + r;
        if (!(reach * reach > std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)))) return 0;
        if (auto* report = q.report.get()) {
            contact(cx, cy, cz, r, mat, m->joint_index);
            report();
        }
        return 1;
    }
    mesh_update_if_stale2(m);
    s32 count = 0;
    for (u32 i = 0; i < u32(m->num_spheres); ++i) {
        const u32 k = u16(i);
        const Vec4& s = m->world_spheres.get()[k];
        const u32 joint = m->arrays[1].get()[k];
        const u32 mat = material_at(m->arrays[2].get()[k]);
        const f32 cx = s.x, cy = s.y, cz = s.z, r = s.w;
        const f32 dx = x - cx, dy = y - cy, dz = z - cz;
        const f32 reach = r + radius;
        if (!(reach * reach > std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)))) continue;
        ++count;
        auto* report = q.report.get();
        if (!report) continue;
        contact(cx, cy, cz, r, mat, joint);
        if (report() == kCollStop) return count;
    }
    return count;
}

// @gow2 0025c4e4  (new in GOW2) a mesh against a kind-6 shape: the mesh's world sphere (+0x18, the radius as w) swept
// by nothing through the other's slot 0x20 under query qa; on a hit the contact's point w is 1, its normal w 0, +0x24
// the other's collision object, +0x2c, +0x30 and +0x32 cleared, and qa's report is called (it must be set): 1 unless
// it continued
s32 collision_mesh_collide_k6_2(CollisionMesh2* m, CollShape2* other, const CollQuery2* qa, const CollQuery2*) {
    CollQuery2& q = coll_query2();
    q = *qa;
    const auto* w = reinterpret_cast<const be<f32>*>(m->_18);
    const Vec4 c{f32(w[0]), f32(w[1]), f32(w[2]), f32(w[3])};
    if (reinterpret_cast<s32 (*)(CollShape2*, Vec4, Vec4)>(other->vt->slot[8])(other, c, Vec4{0.0f, 0.0f, 0.0f, 0.0f}) == 0)
        return 0;
    CollHit2& h = coll_hit2();
    h.normal.w = 0.0f;   // (+0x1c, stored as the word 0)
    h.point.w = 1.0f;
    h._2c = 0u;
    h.shape = u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(other) + 4));
    h._32 = 0;
    h._30 = 0;
    return qa->report.get()() != kCollContinue ? 1 : 0;
}

// @gow2 0025d6c4  slot 0x28 (GOW1 collision_mesh_collide 0x16814c over GOW2's mesh): shape against shape. Both are
// refreshed and the pair test is picked by what each one holds (+0x64: 1 spheres, 2 hulls); a kind-6 shape (GOW1:
// kind 4, the game's sphere sets) goes to 0x25c4e4 instead
s32 collision_mesh_collide2(CollisionMesh2* m, CollShape2* other, void* qa, void* qb) {
    collision_mesh_refresh2(m);
    if (reinterpret_cast<u32 (*)(CollShape2*)>(other->vt->slot[2])(other) == 6) return collision_mesh_collide_k6_2(m, other, static_cast<const CollQuery2*>(qa), static_cast<const CollQuery2*>(qb));
    auto* o = static_cast<CollisionMesh2*>(other);
    collision_mesh_refresh2(o);
    const CollPairFn2 fn = (&k_coll_pair2[0][0])[(u32(m->has) << 2) | u32(o->has)];
    return fn(m, o, qa, qb);
}

extern const CollShapeVt2 g_coll_mesh_vt2;
namespace {
// the mesh's two blocks (+0x74, +0x70) freed, back to the shape base's table
void collision_mesh_destruct_body2(u8* m) {
    *reinterpret_cast<bep<const CollShapeVt2>*>(m) = &g_coll_mesh_vt2;
    if (const u32 a = word(m, 0x74)) mem::free(ptr<void>(a));
    if (const u32 b = word(m, 0x70)) mem::free(ptr<void>(b));
    *reinterpret_cast<bep<const CollShapeVt2>*>(m) = &g_coll_shape_vt2;
}
}  // namespace

// @gow2 0025cdf0 @gow2 0025cd08  slot 0 (GOW1 collision_mesh_dtor 0x166e60): the destructor body
void collision_mesh_dtor2(u8* m) { collision_mesh_destruct_body2(m); }

// @gow2 0025cd70  slot 1 (GOW1 0x166ec8): the destructor body, then the mesh freed
void collision_mesh_destroy2(u8* m) {
    collision_mesh_destruct_body2(m);
    mem::free(m);
}

const CollShapeVt2 g_coll_mesh_vt2 = {{   // GOW2 0x515eb8 (GOW1 g_coll_mesh_vt 0x4d5100)
    reinterpret_cast<VFn2>(collision_mesh_dtor2), reinterpret_cast<VFn2>(collision_mesh_destroy2), reinterpret_cast<VFn2>(collision_mesh_kind),
    reinterpret_cast<VFn2>(collision_mesh_bounds2),
    reinterpret_cast<VFn2>(collision_mesh_world_bounds2), reinterpret_cast<VFn2>(collision_mesh_joint), reinterpret_cast<VFn2>(collision_mesh_hit_segment2), reinterpret_cast<VFn2>(collision_mesh_sphere_query2),
    reinterpret_cast<VFn2>(collision_mesh_hit_sphere2), reinterpret_cast<VFn2>(collision_mesh_hit_point2), reinterpret_cast<VFn2>(collision_mesh_collide2), reinterpret_cast<VFn2>(collision_mesh_touch_sphere2),
    reinterpret_cast<VFn2>(shape_view_at), reinterpret_cast<VFn2>(shape_view_pass), reinterpret_cast<VFn2>(shape_view_pass),
}};

// @gow2 0025cb04  slot 0x0c (GOW1 collision_mesh_bounds 0x1676d4 over GOW2's mesh and Model): the local sphere
// through its joint's world matrix (the model's cached one when it is current) into the world sphere (+0x18), the
// radius scaled by row 0's length; the sphere written out: 1
bool collision_mesh_bounds2(CollisionMesh2* m, Vec4* out) {
    Model* model = ptr<Instance>(u32(*ptr<be<u32>>(addr_of(m->owner.get()) + 0x18)))->model.get();
    const u32 joint = reinterpret_cast<u32 (*)(CollisionMesh2*)>(m->vt->slot[5])(m);
    Mat4 jb;
    const Mat4* j = &jb;
    if (u64(model->stamp) == u64(g_xform_stamp)) j = model->world_joints.get() + joint;
    else model_joint_world(&jb, model, s32(joint));
    f32 mm[16];
    for (u32 i = 0; i < 16; i++) mm[i] = j->m[i];
    const f32 x = m->local_sphere[0], y = m->local_sphere[1], z = m->local_sphere[2];
    be<f32>* ws = reinterpret_cast<be<f32>*>(m->_18);
    for (u32 c = 0; c < 4; c++) ws[c] = std::fmaf(z, mm[8 + c], std::fmaf(x, mm[c], y * mm[4 + c])) + mm[12 + c];
    const f32 len = std::sqrt(std::fmaf(mm[2], mm[2], std::fmaf(mm[0], mm[0], mm[1] * mm[1])));
    ws[3] = f32(m->local_sphere[3]) * len;
    out->y = f32(ws[1]);
    out->x = f32(ws[0]);
    out->w = f32(ws[3]);
    out->z = f32(ws[2]);
    return true;
}

// @gow2 0025dcc8 @gow2 0025e040  GOW1 collision_mesh_construct 0x16840c over GOW2's mesh: the definition's shape data read
void collision_mesh_construct2(CollisionMesh2* m, const ObjDef* def, CollisionObj2* owner) {
    m->vt = &g_coll_shape_vt2;
    m->owner = owner;
    m->vt = &g_coll_mesh_vt2;
    const u32 d = *ptr<be<u32>>(addr_of(def) + 0xc);
    auto rd = [d](u32 off) { return u32(*ptr<be<u32>>(d + off)); };
    auto rf = [d](u32 off) { return f32(*ptr<be<f32>>(d + off)); };
    m->local_sphere[0] = rf(0x1c);
    m->local_sphere[3] = rf(0x28);
    m->local_sphere[1] = rf(0x20);
    m->local_sphere[2] = rf(0x24);
    m->joint_index = rd(0x2c);
    m->_2c = u32(*ptr<be<u32>>(addr_of(def) + 0x10));
    m->kind = rd(0x10);
    m->num_spheres = rd(0x14);
    const u32 groups = rd(0x18);
    m->num_groups = groups;
    m->num_materials = rd(0x34);
    m->material_stride = rd(0x38);
    for (u32 i = 0; i < 8; ++i) m->arrays[i] = ptr<u8>(d + rd(0x3c + 4 * i));
    u32 has = 0, num_planes = 0;
    if (groups != 0) {
        const u8* counts = m->arrays[4].get();
        for (u32 i = 0; i < groups; ++i) num_planes += counts[i];
        has = 2;
    }
    const u32 spheres = m->num_spheres;
    m->stamp = 0;
    m->frame = -1;
    m->has = has | (spheres != 0 ? 1u : 0u);
    m->world_spheres = nullptr;
    if (spheres != 0)
        m->world_spheres = static_cast<Vec4*>(mem::heap_alloc(mem::heap_current(), spheres << 4, 0x10));
    m->world_planes = nullptr;
    if (num_planes != 0)
        m->world_planes = static_cast<Vec4*>(mem::heap_alloc(mem::heap_current(), num_planes << 4, 0x10));
}

// @gow2 0025def0  GOW1 collision_obj_create 0x168a64 over GOW2's object (0x4c) and mesh (0x80)
CollisionObj2* collision_obj_create2(const ObjDef* def) {
    auto* o = static_cast<CollisionObj2*>(mem::heap_alloc(mem::heap_current(), sizeof(CollisionObj2), 8));
    o->id = (u32(def->id) & 0x0fffffff) | kObjLive;
    o->state = kObjStateNew;
    o->prev = nullptr;
    o->next = nullptr;
    o->def = def;
    o->owner = nullptr;
    o->guard = 0xdeadbeef;
    o->shape = nullptr;
    ObjClass* world = world_class();
    o->group = world->vt->slot_48(world);
    o->_40 = 0;
    o->_2c = 2;
    o->_20[0] = 0;
    o->_20[1] = 0;
    o->_20[2] = 0;
    for (auto& w : o->_30) w = 0;
    auto* shape = static_cast<CollisionMesh2*>(mem::heap_alloc(mem::heap_current(), sizeof(CollisionMesh2), 0x10));
    collision_mesh_construct2(shape, def, o);
    o->shape = reinterpret_cast<CollShape*>(shape);
    return o;
}

}  // namespace gowc::engine
