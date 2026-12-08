// SuperMedo God of War Collection PC - decompiled GOW1: the collision sheet's sphere test (vtable 0x4d6048 slot
// 0x18) with its two face tests, and the sheet's dead box / split helpers. The sheet, its kd tree and the face
// records are described in coll_sheet.h and coll_record.cpp.
#include "gow1/engine/coll_sheet.h"

#include <cmath>

extern "C" {
extern gowc::u8 g_0052bbc0[0x2c];   // +0x28: the float max (far)
}

namespace gowc::engine {

namespace {

u16 half(const u8* p, u32 off) { return *reinterpret_cast<const be<u16>*>(p + off); }
u32 word(const u8* p, u32 off) { return *reinterpret_cast<const be<u32>*>(p + off); }
f32 coll_far() { return *reinterpret_cast<const be<f32>*>(g_0052bbc0 + 0x28); }

P4 corner4(const F3& v) { return {f32(v.x), f32(v.y), f32(v.z), 1.0f}; }

// the shared tail of both face tests: no contact when the face's nearest point lies more than r from the centre
// (rr = r * r); else the plane of the corners a b e (normalized unless its length is zero) and the centre's
// distance above it
bool sphere_face_contact(P4 c, f32 rr, P4 nearest, P4 a, P4 b, P4 e, Vec4* normal, f32* dist) {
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

// @gow1 001ab178  the sphere c (radius r) against a triangle record (or the first three corners of a quad
// record): touching when the triangle's nearest point lies within r. Then the triangle's normal and the
// centre's distance above its plane.
bool sheet_sphere_triangle(SheetShape* s, Vec4 c, f32 r, const u8* rec, Vec4* normal, f32* dist) {
    const f32 rr = r * r;
    const F3* verts = s->verts.get();
    const P4 a = corner4(verts[half(rec, 4)]);
    const P4 b = corner4(verts[half(rec, 6)]);
    const P4 e = corner4(verts[half(rec, 8)]);
    const P4 p{c.x, c.y, c.z, c.w};
    return sphere_face_contact(p, rr, nearest_on_triangle(p, a, b, e), a, b, e, normal, dist);
}

// @gow1 001aaebc  the same against a quad record (four corners); the normal comes from its first three
bool sheet_sphere_quad(SheetShape* s, Vec4 c, f32 r, const u8* rec, Vec4* normal, f32* dist) {
    const f32 rr = r * r;
    const F3* verts = s->verts.get();
    const P4 a = corner4(verts[half(rec, 4)]);
    const P4 b = corner4(verts[half(rec, 6)]);
    const P4 e = corner4(verts[half(rec, 8)]);
    const P4 d = corner4(verts[half(rec, 10)]);
    const P4 p{c.x, c.y, c.z, c.w};
    return sphere_face_contact(p, rr, nearest_on_quad(p, a, b, e, d), a, b, e, normal, dist);
}

// @gow1 001ab3f0  slot 0x18: the sphere c (radius r) against the sheet's faces, through the kd tree from the
// node query_begin found. A node sends the search to the child holding the centre and keeps the other one for
// later when the sphere reaches across the split. Query flag 4: only the zone faces, whose zone lists are
// applied; else the solid faces whose material the query does not mask are reported (the point is the centre
// moved down the face normal onto the face's plane, t that distance over r), and with flag 2 the nearest one
// (smallest t) is what g_coll_hit holds at the end. Unlike the segment tests the whole tree is searched.
s32 sheet_hit_sphere(CollShape* cs, Vec4 c, f32 r) {
    auto* s = static_cast<SheetShape*>(cs);
    const f32 c4[4] = {c.x, c.y, c.z, c.w};
    const u32 qflags = g_coll_query.flags;
    const bool zones = (qflags & kCollQuerySkipMesh) != 0;
    const bool nearest = zones ? false : (qflags & 2) != 0;
    const bool has_report = g_coll_query.report.get() != nullptr;
    f32 best = coll_far();
    g_coll_hit.t = best;

    u16 stack[54];   // the PS3's stack buffer (sp+0xd4 up to its saved registers), unchecked
    s32 depth = 0;
    u32 node = u16(s->_40);
    s32 result = 0;
    // the nearest hit so far (the PS3 leaves all but the material uninitialized until one is kept)
    Vec4 best_point{}, best_normal{};
    u32 best_material = 0;

    // the contact's t and point from the face test's distance (the normal is already in g_coll_hit)
    auto contact = [&](f32 dist) {
        g_coll_hit.t = dist / r;
        g_coll_hit.point.y = c4[1] - dist * f32(g_coll_hit.normal.y);
        g_coll_hit.point.z = c4[2] - dist * f32(g_coll_hit.normal.z);
        g_coll_hit.point.w = c4[3] - dist * f32(g_coll_hit.normal.w);
        g_coll_hit.point.x = c4[0] - dist * f32(g_coll_hit.normal.x);
    };
    auto face_test = [&](u32 kind, const u8* rec, f32* dist) {
        return kind == 1 ? sheet_sphere_quad(s, c, r, rec, &g_coll_hit.normal, dist)
                         : sheet_sphere_triangle(s, c, r, rec, &g_coll_hit.normal, dist);
    };

    for (;;) {
        u8* n = s->p64.get() + (node & 0xffff) * 8;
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
            n = s->p64.get() + (node & 0xffff) * 8;
        }

        // a leaf: its faces straight from the records (the node re-read after each face, as the PS3 does)
        auto leaf = [&] { return s->p64.get() + (node & 0xffff) * 8; };
        for (u32 i = 0; i < half(leaf(), 4); ++i) {
            const u32 first = (word(leaf(), 0) >> 7) & 0xffffff;
            auto* entry = reinterpret_cast<const be<u16>*>(s->p78.get() + ((first + i) << 1));
            const u32 kind = sheet_face_kind(s, entry);
            if (kind == 3) continue;
            const u32 idx = *entry & 0x7fff;
            const u8* rec = kind == 0 ? s->tris.get() + idx * 10 : s->quads.get() + idx * 12;
            const bool zone_face = ((half(rec, 0) >> 13) & 1) != 0;
            f32 dist;
            if (zones) {
                if (!zone_face) continue;
                if (!face_test(kind, rec, &dist)) continue;
                contact(dist);
                const u32 list = u32(half(rec, 2)) >> 4;
                g_coll_hit.material = addr_of(s->p70.get()) + list * u32(s->_3c);
                sheet_zone_apply(s, addr_of(&g_coll_hit), list & 0xfff, g_coll_query._10[0], 0);
                continue;
            }
            if (zone_face) continue;
            const u32 mat = (u32(half(rec, 2)) >> 4) * u32(s->_3c) + addr_of(s->p70.get());
            if (mat && (u32(*ptr<be<u32>>(mat + u32(g_coll_material_flags))) & u32(g_coll_query.mask))) continue;
            if (!face_test(kind, rec, &dist)) continue;
            contact(dist);
            g_coll_hit.material = mat;
            if (has_report) {
                const s32 rr = g_coll_query.report();
                if (rr == kCollContinue) continue;
                if (rr == kCollStop) return kCollStop;
            }
            if (nearest && !(f32(g_coll_hit.t) >= best)) {
                best = g_coll_hit.t;
                best_material = g_coll_hit.material;
                best_point = g_coll_hit.point;
                best_normal = g_coll_hit.normal;
            }
            result = 1;
        }

        if (depth == 0) {
            if (nearest && coll_far() > best) {
                g_coll_hit.t = best;
                g_coll_hit.material = best_material;
                g_coll_hit.point = best_point;
                g_coll_hit.normal = best_normal;
            }
            return result;
        }
        node = stack[--depth];
    }
}

// ---- dead helpers (no callers in GOW1) ----

// @gow1 001a712c @gow2 0029daec  (no callers) where the segment a -> b crosses the split of kd node `node`, as a fraction
void sheet_split_fraction(SheetShape* s, f32 ax, f32 ay, f32 az, f32 bx, f32 by, f32 bz, u32 node, f32* t) {
    const u8* n = s->p64.get() + node * 8;
    const u32 axis = (n[0] >> 5) & 3;
    const f32 split = *reinterpret_cast<const be<f32>*>(n + 4);
    if (axis == 0)
        *t = (split - ax) / (bx - ax);
    else if (axis == 1)
        *t = (split - ay) / (by - ay);
    else
        *t = (split - az) / (bz - az);
}

// @gow1 001a9798 @gow2 0029fb50  (no callers) the point where the segment a -> b meets the split plane of kd node `node`
// (the fraction held to 0..1; NaN gives 1)
void sheet_split_point(SheetShape* s, f32 ax, f32 ay, f32 az, f32 bx, f32 by, f32 bz, u32 node, f32* ox, f32* oy,
                       f32* oz) {
    const u8* n = s->p64.get() + node * 8;
    const u32 axis = (n[0] >> 5) & 3;
    const f32 split = *reinterpret_cast<const be<f32>*>(n + 4);
    auto clamp01 = [](f32 t) {
        if (t <= 0.0f) return 0.0f;
        return t < 1.0f ? t : 1.0f;
    };
    if (axis == 0) {
        *ox = split;
        const f32 t = clamp01((split - ax) / (bx - ax));
        *oy = std::fmaf(t, by - ay, ay);
        *oz = std::fmaf(t, bz - az, az);
    } else if (axis == 1) {
        *oy = split;
        const f32 t = clamp01((split - ay) / (by - ay));
        *ox = std::fmaf(t, bx - ax, ax);
        *oz = std::fmaf(t, bz - az, az);
    } else {
        *oz = split;
        const f32 t = clamp01((split - az) / (bz - az));
        *ox = std::fmaf(t, bx - ax, ax);
        *oy = std::fmaf(t, by - ay, ay);
    }
}

// @gow1 001a665c @gow2 0029d0c0  (no callers but 0x1aa338) any of x, y, z above zero (w not looked at)
bool any_positive_xyz(P4 v) { return v.x > 0.0f || v.y > 0.0f || v.z > 0.0f; }

// @gow1 001a65fc @gow2 0029d060  (no callers but 0x1aa338) the box half extents e projected on the cross axes of the
// segment's absolute half vector h: (e.y h.z + e.z h.y, e.x h.z + e.z h.x, e.x h.y + e.y h.x, 0)
void box_cross_extent(P4* out, P4 e, P4 h) {
    out->w = 0.0f;
    out->z = std::fmaf(h.y, e.x, h.x * e.y);
    out->y = std::fmaf(h.z, e.x, h.x * e.z);
    out->x = std::fmaf(h.z, e.y, h.y * e.z);
}

// @gow1 001aa338 @gow2 0029fcc0  (no callers) whether the segment a b touches the box lo..hi: separating axes, first the box's
// own (w taken along, but only x, y, z decide), then the three crossed with the segment
bool segment_box_overlap(P4 a, P4 b, P4 lo, P4 hi) {
    const f32 hx = (hi.x - lo.x) * 0.5f, hy = (hi.y - lo.y) * 0.5f;
    const f32 hz = (hi.z - lo.z) * 0.5f, hw = (hi.w - lo.w) * 0.5f;
    const f32 sx = (b.x - a.x) * 0.5f, sy = (b.y - a.y) * 0.5f;
    const f32 sz = (b.z - a.z) * 0.5f, sw = (b.w - a.w) * 0.5f;
    const f32 ax = std::fabs(sx), ay = std::fabs(sy), az = std::fabs(sz), aw = std::fabs(sw);
    // the segment's centre less the box's
    const f32 dx = (sx + a.x) - (hx + lo.x);
    const f32 dy = (sy + a.y) - (hy + lo.y);
    const f32 dz = (sz + a.z) - (hz + lo.z);
    const f32 dw = (sw + a.w) - (hw + lo.w);
    const P4 gap{std::fabs(dx) - (hx + ax), std::fabs(dy) - (hy + ay), std::fabs(dz) - (hz + az),
                 std::fabs(dw) - (hw + aw)};
    if (any_positive_xyz(gap)) return false;
    P4 e;
    box_cross_extent(&e, P4{hx, hy, hz, hw}, P4{ax, ay, az, aw});
    const f32 cx = std::fmaf(sz, dy, -(sy * dz));
    const f32 cy = std::fmaf(sx, dz, -(sz * dx));
    const f32 cz = std::fmaf(sy, dx, -(sx * dy));
    const P4 gap2{std::fabs(cx) - e.x, std::fabs(cy) - e.y, std::fabs(cz) - e.z, std::fabs(0.0f) - e.w};
    return !any_positive_xyz(gap2);
}

}  // namespace gowc::engine
