// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: the collision primitives (segment
// against sphere / cylinder, plane intersections). Moved here from
// src/gow1/engine/collision.cpp (GOW2's collide_meshes 0x25f5c4 and its face report 0x25e9d8 call them).
#include <cmath>

#include "gow1/engine/collision.h"

namespace gowc::engine {

namespace {
inline void store(Vec4& d, f32 x, f32 y, f32 z, f32 w) {
    d.x = x;
    d.y = y;
    d.z = z;
    d.w = w;
}
}  // namespace

// First contact of the segment p..p+d with the sphere (c, r), entering from outside: 1 and hit.t
// (plus point and normal when fill_hit) or 0.
// @gow1 00169768 @gow2 0025e4ec
s32 coll_segment_sphere(Vec4 p, Vec4 d, Vec4 c, f32 r, s32 fill_hit) {
    const f32 px = p.x, py = p.y, pz = p.z;
    const f32 dx = d.x, dy = d.y, dz = d.z;
    const f32 cx = c.x, cy = c.y, cz = c.z;
    const f32 r2 = r * r;
    const f32 oy = py - cy;
    const f32 ox = px - cx;
    const f32 oz = pz - cz;
    const f32 k = oz * oz + (ox * ox + oy * oy) - r2;
    if (k < 0.0f) return 0;   // starts inside
    const f32 a = dz * dz + (dx * dx + dy * dy);
    const f32 b = oz * dz + (ox * dx + oy * dy);
    const f32 disc = b * b - k * a;
    if (disc <= 0.0f) return 0;
    const f32 t = (-b - std::sqrt(disc)) / a;
    if (t < 0.0f || !(t <= 1.0f)) return 0;
    if (fill_hit) {
        const f32 hy = t * dy + py;
        const f32 hx = t * dx + px;
        const f32 hz = t * dz + pz;
        store(g_coll_hit.point, hx, hy, hz, 1.0f);
        f32 ny = hy - cy;
        f32 nx = hx - cx;
        f32 nz = hz - cz;
        const f32 len = std::sqrt(nz * nz + (nx * nx + ny * ny));
        if (len != 0.0f) {
            const f32 inv = 1.0f / len;
            nz = nz * inv;
            nx = nx * inv;
            ny = ny * inv;
        }
        store(g_coll_hit.normal, nx, ny, nz, 0.0f);
    }
    g_coll_hit.t = t;
    return 1;
}

// The line where planes a and b meet (planes are n.p = w): a point on it (w = 1) and its unit direction.
// 0 when the planes are parallel.
// @gow1 001698e4 @gow2 0025e668
s32 coll_plane_plane(Vec4 a, Vec4 b, Vec4* point, Vec4* dir) {
    const f32 ax = a.x, ay = a.y, az = a.z, aw = a.w;
    const f32 bx = b.x, by = b.y, bz = b.z, bw = b.w;
    dir->w = 0.0f;
    const f32 cy = bx * az - bz * ax;
    const f32 cz = by * ax - bx * ay;
    const f32 cx = bz * ay - by * az;
    dir->y = cy;
    dir->z = cz;
    dir->x = cx;
    const f32 z2 = cz * cz;
    const f32 y2 = cy * cy;
    const f32 x2 = cx * cx;
    constexpr f32 kEps = 1e-10f;
    // solve in the coordinate plane the line crosses most steeply
    f32 x, y, z, inv;
    if (z2 > y2 && z2 > x2 && z2 > kEps) {
        z = 0.0f;
        y = bx * aw - bw * ax;
        x = bw * ay - by * aw;
        inv = 1.0f / f32(dir->z);
    } else if (y2 > x2 && y2 > kEps) {
        y = 0.0f;
        z = bx * aw - bw * ax;
        x = bw * az - bz * aw;
        inv = 1.0f / f32(dir->y);
    } else if (x2 > kEps) {
        x = 0.0f;
        z = by * aw - bw * ay;
        y = bw * az - bz * aw;
        inv = 1.0f / f32(dir->x);
    } else {
        return 0;
    }
    store(*point, inv * x, inv * y, inv * z, 1.0f);
    f32 ny = dir->y, nx = dir->x, nz = dir->z;
    const f32 len = std::sqrt(nz * nz + (nx * nx + ny * ny));
    if (len != 0.0f) {
        const f32 il = 1.0f / len;
        nz = il * nz;
        nx = il * nx;
        ny = il * ny;
    }
    dir->x = nx;
    dir->y = ny;
    dir->z = nz;
    return 1;
}

// The point where three planes meet (w = 1), or 0.
// @gow1 00169af4 @gow2 0025e878
s32 coll_three_planes(Vec4 a, Vec4 b, Vec4 c, Vec4* out) {
    Vec4 p, d;
    if (!coll_plane_plane(a, b, &p, &d)) return 0;
    const f32 cx = c.x, cy = c.y, cz = c.z, cw = c.w;
    const f32 den = f32(d.z) * cz + (f32(d.x) * cx + f32(d.y) * cy);
    if (std::fabs(den) < 1e-10f) return 0;
    const f32 s = (cw - (cz * f32(p.z) + (cx * f32(p.x) + cy * f32(p.y)))) / den;
    store(*out, f32(p.x) - f32(d.x) * s, f32(p.y) - f32(d.y) * s, f32(p.z) - f32(d.z) * s,
          f32(p.w) - f32(d.w) * s);
    return 1;
}

// First contact of the segment p..p+d with the infinite cylinder of radius r around the line through c
// along the unit axis: 1 and hit.t (plus point and normal when fill_hit), or 0.
// @gow1 0016b5c4 @gow2 0025e268
s32 coll_segment_cylinder(Vec4 p, Vec4 d, Vec4 c, Vec4 axis, f32 r, s32 fill_hit) {
    const f32 px = p.x, py = p.y, pz = p.z;
    const f32 dx = d.x, dy = d.y, dz = d.z;
    const f32 cx = c.x, cy = c.y, cz = c.z;
    const f32 ax = axis.x, ay = axis.y, az = axis.z;
    // n = d x axis
    const f32 ny0 = ax * dz - az * dx;
    const f32 nz0 = ay * dx - ax * dy;
    const f32 nx0 = az * dy - ay * dz;
    const f32 len = std::sqrt(nz0 * nz0 + (nx0 * nx0 + ny0 * ny0));
    if (len < 1e-10f) return 0;   // parallel to the axis
    const f32 oy = py - cy;
    const f32 ox = px - cx;
    const f32 oz = pz - cz;
    const f32 inv = 1.0f / len;
    const f32 ny = ny0 * inv;
    const f32 nz = nz0 * inv;
    const f32 nx = nx0 * inv;
    const f32 dist = std::fabs(oz * nz + (ox * nx + oy * ny));
    if (dist > r) return 0;
    const f32 k0 = oz * ax - ox * az;
    const f32 k1 = oy * az - oz * ay;
    const f32 k2 = ox * ay - oy * ax;
    const f32 m0 = nz * ax - nx * az;
    const f32 m1 = ny * az - nz * ay;
    const f32 m2 = nx * ay - ny * ax;
    const f32 half = std::sqrt(r * r - dist * dist);
    const f32 along = -(nz * k2 + (nx * k1 + ny * k0));
    const f32 den = m2 * dz + (m1 * dx + m0 * dy);
    const f32 t = along / len - std::fabs(half / den);
    if (t < 0.0f || !(t <= 1.0f)) return 0;
    if (fill_hit) {
        const f32 hy = t * dy + py;
        const f32 hx = t * dx + px;
        const f32 hz = t * dz + pz;
        store(g_coll_hit.point, hx, hy, hz, 1.0f);
        const f32 qx = hx - cx, qy = hy - cy, qz = hz - cz;
        const f32 uz = qx * ay - qy * ax;   // u = q x axis
        const f32 uy = qz * ax - qx * az;
        const f32 ux = qy * az - qz * ay;
        f32 y = ux * az - uz * ax;          // normal = axis x u (q without its axial part)
        f32 x = uz * ay - uy * az;
        f32 z = uy * ax - ux * ay;
        const f32 nl = std::sqrt(z * z + (x * x + y * y));
        if (nl != 0.0f) {
            const f32 il = 1.0f / nl;
            z = z * il;
            x = x * il;
            y = y * il;
        }
        store(g_coll_hit.normal, x, y, z, 0.0f);
    }
    g_coll_hit.t = t;
    return 1;
}

}  // namespace gowc::engine
