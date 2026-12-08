// SuperMedo God of War Collection PC - the sheet's nearest points on a face, shared by GOW1 and GOW2 (moved from
// src/gow1/engine/coll_record.cpp; GOW2's swept sphere 0x29e56c calls them).
#include <cmath>

#include "gow1/engine/coll_sheet.h"

namespace gowc::engine {

namespace {
P4 sub3(const P4& a, f32 x, f32 y, f32 z) { return {a.x - x, a.y - y, a.z - z, 0.0f}; }

// m . (u x v): each cross term one rounded product subtracted from a fused one, the dot summed y, x, z
f32 sweep_side(const P4& u, const P4& v, f32 mx, f32 my, f32 mz) {
    const f32 cx = std::fmaf(u.y, v.z, -(u.z * v.y));
    const f32 cy = std::fmaf(u.z, v.x, -(u.x * v.z));
    const f32 cz = std::fmaf(u.x, v.y, -(u.y * v.x));
    return std::fmaf(mz, cz, std::fmaf(mx, cx, my * cy));
}

// u . v summed y, x, z (fused)
f32 dot_yxz(f32 ux, f32 uy, f32 uz, f32 vx, f32 vy, f32 vz) { return std::fmaf(uz, vz, std::fmaf(ux, vx, uy * vy)); }
}  // namespace

// @gow1 001a783c @gow2 0029db7c  the point of the triangle a b c nearest p, by regions: corners, edges, inside (w blended the
// same way)
P4 nearest_on_triangle(P4 p, P4 a, P4 b, P4 c) {
    const f32 abx = b.x - a.x, aby = b.y - a.y, abz = b.z - a.z, abw = b.w - a.w;
    const f32 acx = c.x - a.x, acy = c.y - a.y, acz = c.z - a.z, acw = c.w - a.w;
    const f32 apx = p.x - a.x, apy = p.y - a.y, apz = p.z - a.z;
    const f32 d1 = dot_yxz(abx, aby, abz, apx, apy, apz);
    const f32 d2 = dot_yxz(acx, acy, acz, apx, apy, apz);
    if (d1 <= 0.0f && d2 <= 0.0f) return a;
    const f32 bpx = p.x - b.x, bpy = p.y - b.y, bpz = p.z - b.z;
    const f32 d3 = dot_yxz(abx, aby, abz, bpx, bpy, bpz);
    const f32 d4 = dot_yxz(acx, acy, acz, bpx, bpy, bpz);
    if (d3 >= 0.0f && d3 >= d4) return b;
    const f32 vc = std::fmaf(d1, d4, -(d2 * d3));
    if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) {
        const f32 v = d1 / (d1 - d3);
        return {std::fmaf(abx, v, a.x), std::fmaf(aby, v, a.y), std::fmaf(abz, v, a.z), std::fmaf(abw, v, a.w)};
    }
    const f32 cpx = p.x - c.x, cpy = p.y - c.y, cpz = p.z - c.z;
    const f32 d6 = dot_yxz(acx, acy, acz, cpx, cpy, cpz);
    const f32 d5 = dot_yxz(abx, aby, abz, cpx, cpy, cpz);
    if (d6 >= 0.0f && d5 <= d6) return c;
    const f32 vb = std::fmaf(d2, d5, -(d1 * d6));
    if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f) {
        const f32 w = d2 / (d2 - d6);
        return {std::fmaf(acx, w, a.x), std::fmaf(acy, w, a.y), std::fmaf(acz, w, a.z), std::fmaf(acw, w, a.w)};
    }
    const f32 va = std::fmaf(d3, d6, -(d4 * d5));
    if (va <= 0.0f) {
        const f32 e = d4 - d3;
        if (e >= 0.0f) {
            const f32 f = d5 - d6;
            if (f >= 0.0f) {
                const f32 w = e / (e + f);
                return {std::fmaf(w, c.x - b.x, b.x), std::fmaf(w, c.y - b.y, b.y), std::fmaf(w, c.z - b.z, b.z),
                        std::fmaf(w, c.w - b.w, b.w)};
            }
        }
    }
    const f32 denom = 1.0f / (vc + (vb + va));
    const f32 v = vb * denom, w = vc * denom;
    return {std::fmaf(acx, w, std::fmaf(abx, v, a.x)), std::fmaf(acy, w, std::fmaf(aby, v, a.y)),
            std::fmaf(acz, w, std::fmaf(abz, v, a.z)), std::fmaf(acw, w, std::fmaf(abw, v, a.w))};
}

// @gow1 001a7bb4 @gow2 0029def4  the point of the quad v0 v1 v2 v3 nearest p: a corner when p lies behind both its edges' spans;
// else, going round, an edge p is outside of (about the normal (v1 - v0) x (v2 - v0)) whose span holds p (the last
// edge, v3 v0, is taken without that check); else p dropped onto the plane through v0 (p.w kept)
P4 nearest_on_quad(P4 p, P4 v0, P4 v1, P4 v2, P4 v3) {
    const f32 e01x = v1.x - v0.x, e01y = v1.y - v0.y, e01z = v1.z - v0.z;
    const f32 p0x = p.x - v0.x, p0y = p.y - v0.y, p0z = p.z - v0.z;
    const f32 e03x = v3.x - v0.x, e03y = v3.y - v0.y, e03z = v3.z - v0.z;
    const f32 d01 = dot_yxz(e01x, e01y, e01z, p0x, p0y, p0z);
    const f32 d03 = dot_yxz(e03x, e03y, e03z, p0x, p0y, p0z);
    if (d01 <= 0.0f && d03 <= 0.0f) return v0;
    const f32 p1x = p.x - v1.x, p1y = p.y - v1.y, p1z = p.z - v1.z;
    const f32 e12x = v2.x - v1.x, e12y = v2.y - v1.y, e12z = v2.z - v1.z;
    const f32 d10 = dot_yxz(p1x, p1y, p1z, v0.x - v1.x, v0.y - v1.y, v0.z - v1.z);
    const f32 d12 = dot_yxz(p1x, p1y, p1z, e12x, e12y, e12z);
    if (d10 <= 0.0f && d12 <= 0.0f) return v1;
    const f32 p2x = p.x - v2.x, p2y = p.y - v2.y, p2z = p.z - v2.z;
    const f32 e23x = v3.x - v2.x, e23y = v3.y - v2.y, e23z = v3.z - v2.z;
    const f32 d21 = dot_yxz(p2x, p2y, p2z, v1.x - v2.x, v1.y - v2.y, v1.z - v2.z);
    const f32 d23 = dot_yxz(p2x, p2y, p2z, e23x, e23y, e23z);
    if (d21 <= 0.0f && d23 <= 0.0f) return v2;
    const f32 p3x = p.x - v3.x, p3y = p.y - v3.y, p3z = p.z - v3.z;
    const f32 d32 = dot_yxz(p3x, p3y, p3z, v2.x - v3.x, v2.y - v3.y, v2.z - v3.z);
    const f32 d30 = dot_yxz(p3x, p3y, p3z, v0.x - v3.x, v0.y - v3.y, v0.z - v3.z);
    if (d32 <= 0.0f && d30 <= 0.0f) return v3;

    const f32 e02x = v2.x - v0.x, e02y = v2.y - v0.y, e02z = v2.z - v0.z;
    const f32 nx = std::fmaf(e01y, e02z, -(e01z * e02y));
    const f32 ny = std::fmaf(e01z, e02x, -(e01x * e02z));
    const f32 nz = std::fmaf(e01x, e02y, -(e01y * e02x));
    const P4 a = sub3(v0, p.x, p.y, p.z), b = sub3(v1, p.x, p.y, p.z);
    const P4 c = sub3(v2, p.x, p.y, p.z), d = sub3(v3, p.x, p.y, p.z);
    auto lerp = [](const P4& from, f32 ex, f32 ey, f32 ez, f32 ew, f32 t) {
        return P4{std::fmaf(ex, t, from.x), std::fmaf(ey, t, from.y), std::fmaf(ez, t, from.z), std::fmaf(ew, t, from.w)};
    };
    if (sweep_side(a, b, nx, ny, nz) <= 0.0f && d01 >= 0.0f && d10 >= 0.0f)
        return lerp(v0, e01x, e01y, e01z, v1.w - v0.w, d01 / (d01 + d10));
    if (sweep_side(b, c, nx, ny, nz) <= 0.0f && d12 >= 0.0f && d21 >= 0.0f)
        return lerp(v1, e12x, e12y, e12z, v2.w - v1.w, d12 / (d12 + d21));
    if (sweep_side(c, d, nx, ny, nz) <= 0.0f && d23 >= 0.0f && d32 >= 0.0f)
        return lerp(v2, e23x, e23y, e23z, v3.w - v2.w, d23 / (d23 + d32));
    if (sweep_side(d, a, nx, ny, nz) <= 0.0f) return lerp(v0, e03x, e03y, e03z, v3.w - v0.w, d03 / (d03 + d30));
    const f32 t = dot_yxz(p0x, p0y, p0z, nx, ny, nz) / dot_yxz(nx, ny, nz, nx, ny, nz);
    return {p.x - nx * t, p.y - ny * t, p.z - nz * t, p.w - t * 0.0f};
}

}  // namespace gowc::engine
