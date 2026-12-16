// SuperMedo God of War Collection PC - decompiled GOW2: the creature's wall tests (GOW1 src/gow1/rope/creature_walltest.cpp):
// the two-segment probe 0x6b404 (GOW1 wall_ray_pair), the side test 0x6f708 (GOW1 creature_side_test) and the cling test 0x6d688 (GOW1 creature_cling_test). GOW2 fields:
// +0x258 the wall's material, +0x264 its group, +0x240 its normal (GOW1 +0x224 / +0x230 / +0x20c), +0x26c / +0x270 the
// ride (instance / joint, GOW1 +0x238 / +0x23c), +0x254 / +0x260 / +0x230 the ground's material / group / normal, +0x140
// the height (GOW1 +0x138), +0x128 the body depth (GOW1 size.z), +0x134 the point height (GOW1 point.y); the transform
// is at +0x50. A hit's group is its collision object's +0x48 and its ride instance the object's +0x18.
#include <cmath>
#include <cstdio>   // (PC test aid GOWC_CLINGLOG)
#include <cstdlib>

#include "gow1/engine/object.h"
#include "gow2/engine/coll2.h"

extern "C" {
extern gowc::be<gowc::u32> g_006b9ce8;   // the default level (GOW1 0x563984)
extern gowc::be<gowc::u32> g_00576838;   // the surface flag table's offset (a contact's material)
extern gowc::be<gowc::u32> g_0057683c;   // the second flag word's offset (a contact's material)
extern gowc::be<gowc::u32> g_00577968;   // the player (PC test aid GOWC_CLINGLOG)
}

namespace gowc::game {

namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
be<f32>& f(void* base, u32 off) { return at<be<f32>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }

struct V4 {
    f32 x, y, z, w;
};
V4 ld(const engine::Vec4& v) { return V4{v.x, v.y, v.z, v.w}; }
V4 ld_at(u8* p) { return V4{f(p, 0), f(p, 4), f(p, 8), f(p, 0xc)}; }
engine::Vec4 vec(const V4& v) { return engine::Vec4{v.x, v.y, v.z, v.w}; }
void st_at(u8* p, const V4& v) {
    f(p, 0) = v.x;
    f(p, 4) = v.y;
    f(p, 8) = v.z;
    f(p, 0xc) = v.w;
}
V4 neg(const V4& a) { return V4{-a.x, -a.y, -a.z, -a.w}; }
V4 mul(const V4& a, f32 k) { return V4{a.x * k, a.y * k, a.z * k, a.w * k}; }
V4 add(const V4& a, const V4& b) { return V4{a.x + b.x, a.y + b.y, a.z + b.z, a.w + b.w}; }
V4 sub(const V4& a, const V4& b) { return V4{a.x - b.x, a.y - b.y, a.z - b.z, a.w - b.w}; }
V4 madd(const V4& a, f32 k, const V4& b) {
    return V4{std::fmaf(a.x, k, b.x), std::fmaf(a.y, k, b.y), std::fmaf(a.z, k, b.z), std::fmaf(a.w, k, b.w)};
}
f32 dot3(const V4& a, const V4& b) { return std::fmaf(a.z, b.z, std::fmaf(a.x, b.x, a.y * b.y)); }
V4 mid(const V4& a, const V4& b) {
    return V4{std::fmaf(b.x - a.x, 0.5f, a.x), std::fmaf(b.y - a.y, 0.5f, a.y), std::fmaf(b.z - a.z, 0.5f, a.z),
              std::fmaf(b.w - a.w, 0.5f, a.w)};
}

// a material's surface flags (the PS3 reads 0 + the offset for a hit without one; taken as no flags here)
u32 surface_flags2(u32 mat) { return mat != 0 ? u32(w(p8(mat + u32(g_00576838)), 0)) : 0u; }
u32 hit_group(const CollHit2& h) { return u32(h.shape) != 0 ? u32(w(p8(h.shape), 0x48)) : 0u; }
void ride_from(u8* c, const CollHit2& h) {
    w(c, 0x26c) = u32(h.shape) != 0 ? u32(w(p8(h.shape), 0x18)) : 0u;
    w(c, 0x270) = u32(u16(h._30));
}
}  // namespace

// @gow2 0006b404  (GOW1 wall_ray_pair 0x4ad0c) two segments from pts[2], to pts[0] and to pts[1] (the caller set up the
// query): each hit is copied to hits[i] and its material to mats[i]. Result: 1 / 2 the first hit without / with a
// material matching `flags`; 4 / 8 the same for the second.
u32 wall_ray_pair2(const engine::Vec4* pts, CollHit2* hits, u32* mats, u32 flags) {
    u32 r = 0;
    if (level_hit_segment2(u32(g_006b9ce8), pts[2], pts[0]) != 0) {
        hits[0] = coll_hit2();
        const u32 mat = hits[0].material;
        mats[0] = mat;
        r = (flags & surface_flags2(mat)) != 0 ? 2 : 1;
    }
    if (level_hit_segment2(u32(g_006b9ce8), pts[2], pts[1]) != 0) {
        hits[1] = coll_hit2();
        const u32 mat = hits[1].material;
        mats[1] = mat;
        r |= (flags & surface_flags2(mat)) != 0 ? 8 : 4;
    }
    return r;
}

// @gow2 0006f708  (GOW1 creature_side_test 0x4cd64) the walls in front of the creature: segments from p to both front
// corners (half of row 0 * 16 to each side, 0.75 of the body depth forward; `back`: turned around), against surfaces
// with flags 0x18 (`near`: 0x80218).
// Both corners on one wall (normals within ~26 degrees): its material / group to +0x258 / +0x264; the wall (the two
// normals, or +0x240 on a wall / hanging) upright enough (|row 1 . n| below 0.5) and a segment along its face hitting
// it again with a surface flagged 0x80218 facing within ~32 degrees: the wall's normal from the three hits goes to
// +0x240, p (when it moved) half the body depth out from between the corners; a surface without 0x80200 rides the
// first corner's object: 1. One with it (a ladder-like wall) also drops p onto the ground below (a hit facing up over
// 0.1; the ground's material / group / normal to +0x254 / +0x260 / +0x230, the ride cleared without a group): p.y the
// hit + the point height unless already above (on the ground / a wall always): 1.
// One corner on a wall: 0x18 (the first) / 0x28 (the second) with its material / group / normal.
// `ledge`: the same from p raised by +0x140 - 1 against surface flag 8; one wall there with an upright facing is the
// ledge's face: +0x240 its inward normal, p (when it moved) half the body depth out from it and +0x140 - 1 lower, the
// ride the first corner's: 0x41. The result is masked with 0x79.
u32 creature_side_test2(u8* c, engine::Vec4* p, engine::Vec4 from, s32 ledge, s32 back, s32 near) {
    const V4 f0 = ld(from);
    const V4 r1 = ld_at(c + 0x60);
    V4 r0 = ld_at(c + 0x50), r2 = ld_at(c + 0x70);
    if (back != 0) {
        r0 = neg(r0);
        r2 = neg(r2);
    }
    const V4 fw = neg(r2);
    const V4 s16 = mul(r0, 16.0f);
    const V4 hs = mul(s16, 0.5f);
    const f32 sz = f(c, 0x128);
    engine::Vec4 pts[3];
    pts[2] = *p;
    {
        const V4 a0 = madd(mul(fw, sz), 0.75f, sub(ld(*p), hs));
        pts[0] = vec(a0);
        pts[1] = vec(add(s16, a0));
    }
    CollQuery2& q = coll_query2();
    q._20 = 0;
    q._00 = 0xfe14e008u;
    q.mask = u32(w(c, 0x278)) | 0x49030042u;
    q.flags = 2;
    q._10[1] = u32(w(c, 4));
    q.report = nullptr;
    q._10[0] = 0;
    q._10[2] = 0;
    q.data = 0;
    CollHit2 h[2];
    u32 mats[2];
    u32 r = wall_ray_pair2(pts, h, mats, near != 0 ? 0x80218u : 0x18u);
    u32 ret = r;

    if ((r & 0xa) == 0xa) {
        ret = 0;
        // both corners on one wall
        const V4 n0 = ld(h[0].normal), n1 = ld(h[1].normal);
        if (!(dot3(n1, n0) > 0.9f)) goto tail;
        w(c, 0x258) = u32(h[0].material);
        w(c, 0x264) = hit_group(h[0]);
        V4 n;
        if ((u32(w(c, 0x168)) & 0x30) == 0) {
            const f32 y = n0.y + n1.y, x = n0.x + n1.x, z = n0.z + n1.z, ww = n0.w + n1.w;
            n = V4{x, y, z, ww};
            const f32 len = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y)));
            if (len != 0.0f) {
                const f32 inv = 1.0f / len;
                n.z = z * inv;
                n.x = x * inv;
                n.y = y * inv;
            }
        } else {
            n = ld_at(c + 0x240);
        }
        const f32 dd = dot3(r1, n);
        if (!(dd >= -0.5f) || !(dd < 0.5f)) goto tail;
        CollHit2 fh;
        {
            // a segment into the wall along its face: from p moved +0x140 - 1 down the face ((n x up) x n), 0.75 of
            // the body depth along -n
            const f32 z0 = 0.0f;
            const f32 t0 = n.y * z0, t1 = n.x * z0;
            const f32 tz = n.x - t0;
            const f32 ty = std::fmaf(n.z, z0, -t1);
            const f32 tx = t0 - n.z;
            f32 by = std::fmaf(tx, n.z, -(tz * n.x));
            f32 bx = std::fmaf(tz, n.y, -(ty * n.z));
            f32 bz = std::fmaf(ty, n.x, -(tx * n.y));
            const f32 len = std::sqrt(std::fmaf(bz, bz, std::fmaf(bx, bx, by * by)));
            if (len != z0) {
                const f32 inv = 1.0f / len;
                bz = bz * inv;
                bx = bx * inv;
                by = by * inv;
            }
            const f32 k = f32(f(c, 0x140)) - 1.0f;
            const V4 pp = ld(*p);
            const V4 s = {std::fmaf(-bx, k, pp.x), std::fmaf(-by, k, pp.y), std::fmaf(-bz, k, pp.z),
                          std::fmaf(k, -0.0f, pp.w)};
            const V4 e = madd(mul(neg(n), sz), 0.75f, s);
            if (level_hit_segment2(u32(g_006b9ce8), vec(s), vec(e)) != 0) {
                fh = coll_hit2();
                const bool grips = (surface_flags2(fh.material) & 0x80218u) != 0 && dot3(n, ld(fh.normal)) > 0.85f;
                r |= grips ? 0x20u : 0x10u;
            }
        }
        if (!(r & 0x20)) goto tail;
        {
            // the wall's normal from the corners and the face hit
            const V4 cp = ld(fh.point);
            const V4 h0 = ld(h[0].point), h1 = ld(h[1].point);
            const V4 a = sub(h0, cp), b = sub(h1, cp);
            f32 cy = std::fmaf(a.z, b.x, -(a.x * b.z));
            f32 cx = std::fmaf(a.y, b.z, -(a.z * b.y));
            f32 cz = std::fmaf(a.x, b.y, -(a.y * b.x));
            const f32 len = std::sqrt(std::fmaf(cz, cz, std::fmaf(cx, cx, cy * cy)));
            if (len != 0.0f) {
                const f32 inv = 1.0f / len;
                cz = cz * inv;
                cx = cx * inv;
                cy = cy * inv;
            }
            st_at(c + 0x240, V4{cx, cy, cz, 0.0f});
            const f32 e = 0.001f;
            if (std::fabs(f32(p->x) - f0.x) > e || std::fabs(f32(p->y) - f0.y) > e ||
                std::fabs(f32(p->z) - f0.z) > e) {
                const V4 m = mid(h0, h1);
                p->y = std::fmaf(sz * cy, 0.5f, m.y);
                p->z = std::fmaf(sz * cz, 0.5f, m.z);
                p->w = std::fmaf(sz * 0.0f, 0.5f, m.w);
                p->x = std::fmaf(sz * cx, 0.5f, m.x);
            }
        }
        if (!(surface_flags2(u32(w(c, 0x258))) & 0x80200u)) {
            ride_from(c, h[0]);
            return 1;
        }
        {
            // a ladder-like wall: the ground under p
            const V4 pp = ld(*p);
            const f32 dy = pp.y - f0.y, dx = pp.x - f0.x, dz = pp.z - f0.z;
            f32 d = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
            if (!(d > 3.2f)) d = 3.2f;
            const f32 py0 = f(c, 0x134);
            d = d + py0;
            const V4 e = madd(mul(fw, sz), 0.5f, sub(pp, mul(r1, d)));
            if (level_hit_segment2(u32(g_006b9ce8), *p, vec(e)) == 0) goto tail;
            const CollHit2 g = coll_hit2();
            ride_from(c, h[0]);
            if (u32(g.shape) != 0) {
                const u32 grp = u32(w(p8(g.shape), 0x48));
                w(c, 0x254) = u32(g.material);
                w(c, 0x260) = grp;
                st_at(c + 0x230, ld(g.normal));
                if (grp == 0) {
                    w(c, 0x270) = 0;
                    w(c, 0x26c) = 0;
                }
            } else {
                w(c, 0x260) = 0;
                w(c, 0x254) = u32(g.material);
                st_at(c + 0x230, ld(g.normal));
                w(c, 0x270) = 0;
                w(c, 0x26c) = 0;
            }
            if (!(dot3(r1, ld(g.normal)) > 0.1f)) goto tail;
            const f32 top = py0 + f32(g.point.y);
            const u32 s = w(c, 0x168);
            if ((s & 0x20) || (s & 1) || !(f32(p->y) >= top)) {
                p->y = top;
                return 1;
            }
        }
        goto tail;
    }

    if (r & 2) {
        ret = 0x18;
        w(c, 0x258) = u32(h[0].material);
        w(c, 0x264) = hit_group(h[0]);
        st_at(c + 0x240, ld(h[0].normal));
    } else if (r & 8) {
        ret = 0x28;
        w(c, 0x258) = u32(h[1].material);
        w(c, 0x264) = hit_group(h[1]);
        st_at(c + 0x240, ld(h[1].normal));
    } else {
        ret = 0;
    }

tail:
    if (ledge != 0) {
        // the ledge's face, from p raised by +0x140 - 1
        const f32 k = f32(f(c, 0x140)) - 1.0f;
        const V4 pp = ld(*p);
        const V4 lp = {std::fmaf(k, r1.x, pp.x), std::fmaf(k, r1.y, pp.y), std::fmaf(k, r1.z, pp.z),
                       std::fmaf(k, r1.w, pp.w)};
        const V4 a0 = madd(mul(fw, sz), 0.75f, sub(lp, hs));
        pts[2] = vec(lp);
        pts[0] = vec(a0);
        pts[1] = vec(add(s16, a0));
        if ((wall_ray_pair2(pts, h, mats, 8) & 0xa) == 0xa && dot3(ld(h[1].normal), ld(h[0].normal)) > 0.9f) {
            w(c, 0x258) = u32(h[0].material);
            w(c, 0x264) = hit_group(h[0]);
            const f32 dd = dot3(r1, ld_at(c + 0x240));
            if (dd >= -0.5f && dd < 0.5f) {
                const V4 h0 = ld(h[0].point), h1 = ld(h[1].point);
                const V4 m = {std::fmaf(h1.x - h0.x, 0.5f, h0.x), std::fmaf(h1.y - h0.y, 0.5f, h0.y) - 16.0f,
                              std::fmaf(h1.z - h0.z, 0.5f, h0.z), 0.0f};
                const V4 a = sub(h0, m), b = sub(h1, m);
                f32 cy = std::fmaf(a.z, b.x, -(a.x * b.z));
                f32 cx = std::fmaf(a.y, b.z, -(a.z * b.y));
                f32 cz = std::fmaf(a.x, b.y, -(a.y * b.x));
                const f32 len = std::sqrt(std::fmaf(cz, cz, std::fmaf(cx, cx, cy * cy)));
                if (len != 0.0f) {
                    const f32 inv = 1.0f / len;
                    cz = cz * inv;
                    cx = cx * inv;
                    cy = cy * inv;
                }
                const f32 nw = -0.0f;
                st_at(c + 0x240, V4{-cx, -cy, -cz, nw});
                const f32 e = 0.001f;
                if (std::fabs(f32(p->x) - f0.x) > e || std::fabs(f32(p->y) - f0.y) > e ||
                    std::fabs(f32(p->z) - f0.z) > e) {
                    const V4 md = mid(h0, h1);
                    const f32 y = std::fmaf(sz * -cy, 0.5f, md.y);
                    p->y = y;
                    p->z = std::fmaf(sz * -cz, 0.5f, md.z);
                    p->w = std::fmaf(sz * nw, 0.5f, md.w);
                    p->x = std::fmaf(sz * -cx, 0.5f, md.x);
                    p->y = y - (f32(f(c, 0x140)) - 1.0f);
                }
                ride_from(c, h[0]);
                return 0x41;
            }
        }
    }
    return ret & 0x79;
}

// @gow2 0006d688  (GOW1 creature_cling_test 0x4b770) a ledge to cling to: two segments down (2 * the move from `from`,
// at least 3.2, from that plus +0x140 above) at a quarter width left and right of the point 3.2 in front of p, just
// past the body's front. A material with surface flag 0x20 or second flag 0x10 does not count.
// One side only: if p (raised the same way) cannot see the hit point and a segment from p out to that side's lower end
// hits, that hit's flattened normal / material / group go to +0x240 / +0x258 / +0x264: 8 (a wall beside the ledge).
// Both sides, both facing up (normal.y above 0.85), p not already below the edge while dropping (not hanging) and the
// edge's middle M hidden from raised p: the ledge. A ladder-like edge (surface flags 0x10000004; on a wall / hanging
// only with +0x16c bit 27) checks the wall just under M and puts p half the body depth out from it, +0x124 - +0x134
// under M (unless on a wall / hanging). Else two pairs of side-by-side segments into the wall under M (or 2 lower) and
// one along the wall's face find the wall, and p goes half the body depth out from it, onto the plane through M, with
// the velocity into the wall removed (a move under 0.001: the facing, row 2, is the normal). The ledge: +0x230 / +0x254
// / +0x260 the edge, +0x240 / +0x258 / +0x264 / +0x26c / +0x270 the wall: 1. Else 0. (GOW2 differs from GOW1 in the
// query, the hanging checks and the fields; see the note at the lower pair.)
u32 creature_cling_test2(u8* c, engine::Vec4* p, engine::Vec4 from) {
    const V4 f0 = ld(from);
    V4 pp = ld(*p);
    const f32 ddy = pp.y - f0.y, ddx = pp.x - f0.x, ddz = pp.z - f0.z;
    f32 d = std::sqrt(std::fmaf(ddz, ddz, std::fmaf(ddx, ddx, ddy * ddy)));
    if (!(d > 3.2f)) d = 3.2f;
    const V4 r0 = ld_at(c + 0x50), r1 = ld_at(c + 0x60), r2 = ld_at(c + 0x70);
    f32 nx = -r2.x, ny = -r2.y, nz = -r2.z;
    const f32 nl = std::sqrt(std::fmaf(nz, nz, std::fmaf(nx, nx, ny * ny)));
    if (nl != 0.0f) {
        const f32 inv = 1.0f / nl;
        nz *= inv;
        nx *= inv;
        ny *= inv;
    }
    const f32 sx = f(c, 0x120), sz = f(c, 0x128), height = f(c, 0x140);
    const V4 up = mul(r1, d + height);
    const V4 hf = mul(mul(r2, sz), 0.5f);
    const V4 qw = mul(mul(mul(r0, -sx), 0.5f), 0.5f);
    const V4 a = sub(up, hf);
    const V4 b = {std::fmaf(nx * 16.0f, 0.2f, pp.x) + a.x, std::fmaf(ny * 16.0f, 0.2f, pp.y) + a.y,
                  std::fmaf(nz * 16.0f, 0.2f, pp.z) + a.z, std::fmaf(-r2.w * 16.0f, 0.2f, pp.w) + a.w};
    const V4 dn = mul(r1, d);
    const V4 down = add(dn, dn);
    const V4 s[2] = {add(qw, b), sub(b, qw)};
    const V4 e[2] = {sub(s[0], down), sub(s[1], down)};
    CollQuery2& q = coll_query2();
    q._00 = 0xfe14e008u;
    q._20 = 0u;
    q.mask = (u32(w(c, 0x278)) & 0x04300000u) | 0x49030042u;
    q.flags = 2u;
    q._10[1] = w(c, 4);
    q.report = nullptr;
    q._10[0] = 0u;
    q._10[2] = 0u;
    q.data = 0u;
    const u32 level = u32(g_006b9ce8);

    CollHit2 h[2];
    u32 got[2];
    for (int i = 0; i < 2; ++i) {
        got[i] = level_hit_segment2(level, vec(s[i]), vec(e[i]));
        h[i] = coll_hit2();
        const u32 mat = h[i].material;
        // (the PS3 reads the flags of a hit without a material at address 0 + offset)
        if (got[i] != 0 && mat != 0 &&
            ((u32(w(p8(mat + u32(g_00576838)), 0)) & 0x20) || (u32(w(p8(mat + u32(g_0057683c)), 0)) & 0x10)))
            got[i] = 0;
    }

    // (PC test aid GOWC_CLINGLOG: the hero's two ledge segments and what they hit)
    static const bool cl = std::getenv("GOWC_CLINGLOG") != nullptr;
    const bool hero_cl = cl && u32(g_00577968) && addr_of(c) == u32(w(p8(u32(g_00577968)), 4));
    if (hero_cl)
        std::fprintf(stderr, "[cling] p %.1f %.1f %.1f st %x s0 %.1f %.1f %.1f e0y %.1f s1 %.1f %.1f %.1f got %u %u h0 %.1f %.1f %.1f ny %.2f h1 %.1f %.1f %.1f ny %.2f\n",
                     pp.x, pp.y, pp.z, u32(w(c, 0x168)), s[0].x, s[0].y, s[0].z, e[0].y, s[1].x, s[1].y, s[1].z, got[0], got[1],
                     f32(h[0].point.x), f32(h[0].point.y), f32(h[0].point.z), f32(h[0].normal.y), f32(h[1].point.x),
                     f32(h[1].point.y), f32(h[1].point.z), f32(h[1].normal.y));
    if (got[0] == 0 || got[1] == 0) {
        // one side: a wall beside the ledge
        if (got[0] == 0 && got[1] == 0) return 0;
        const int i = got[0] != 0 ? 0 : 1;
        pp = ld(*p);
        const V4 hp = ld(h[i].point);
        if (level_hit_segment2(level, vec(add(up, pp)), engine::Vec4{hp.x + 0.0f, hp.y + 1.0f, hp.z + 0.0f, hp.w + 0.0f}) != 0)
            return 0;
        if (level_hit_segment2(level, vec(pp), engine::Vec4{e[i].x, pp.y, e[i].z, 0.0f}) == 0) return 0;
        const CollHit2& g = coll_hit2();
        const f32 wx = g.normal.x, wz = g.normal.z, ww = g.normal.w;
        const f32 len = std::sqrt(std::fmaf(wz, wz, std::fmaf(wx, wx, 0.0f)));
        w(c, 0x264) = hit_group(g);
        w(c, 0x258) = u32(g.material);
        if (len != 0.0f) {
            const f32 inv = 1.0f / len;
            st_at(c + 0x240, {wx * inv, inv * 0.0f, wz * inv, ww});
        } else {
            st_at(c + 0x240, {wx, 0.0f, wz, ww});
        }
        return 8;
    }

    // both sides: the edge must face up
    if (!(f32(h[0].normal.y) > 0.85f)) return 0;
    if (!(f32(h[1].normal.y) > 0.85f)) return 0;
    const V4 h0 = ld(h[0].point), h1 = ld(h[1].point);
    const f32 my = std::fmaf(h1.y - h0.y, 0.5f, h0.y);
    if (!(u32(w(c, 0x168)) & 0x10) && f0.y > f32(p->y) && !(my - height >= f32(p->y))) return 0;   // dropping, below
    const V4 m = {std::fmaf(h1.x - h0.x, 0.5f, h0.x), my, std::fmaf(h1.z - h0.z, 0.5f, h0.z),
                  std::fmaf(h1.w - h0.w, 0.5f, h0.w)};
    pp = ld(*p);
    if (level_hit_segment2(level, vec(add(up, pp)), engine::Vec4{m.x + 0.0f, m.y + 1.0f, m.z + 0.0f, m.w + 0.0f}) != 0) {
        if (hero_cl) {   // (PC test aid GOWC_CLINGLOG, b194) what hides the edge from the raised body
            const CollHit2& g = coll_hit2();
            const u32 gm = g.material;
            std::fprintf(stderr, "[cling] edge hidden at %.1f %.1f %.1f n %.2f %.2f %.2f sf %08x\n", f32(g.point.x), f32(g.point.y),
                         f32(g.point.z), f32(g.normal.x), f32(g.normal.y), f32(g.normal.z), gm ? u32(w(p8(gm + u32(g_00576838)), 0)) : 0u);
        }
        return 0;
    }
    if (hero_cl) std::fprintf(stderr, "[cling] edge seen m %.1f %.1f %.1f\n", m.x, m.y, m.z);

    // the edge (+0x230 normal / +0x254 material / +0x260 group); without a group the ride is cleared
    auto edge_note = [&] {
        const u32 group = hit_group(h[0]);
        w(c, 0x254) = u32(h[0].material);
        w(c, 0x260) = group;
        st_at(c + 0x230, ld(h[0].normal));
        if (group == 0) {
            w(c, 0x270) = 0;
            w(c, 0x26c) = 0;
        }
    };
    const V4 m2hf = add(neg(hf), neg(hf));
    const u32 mat0 = h[0].material;
    const u32 st0 = w(c, 0x168);
    if ((surface_flags2(mat0) & 0x10000004u) && (!(st0 & 0x30) || (u32(w(c, 0x16c)) & 0x08000000u))) {
        // a ladder-like edge: the wall just under it
        const f32 k = height - 2.0f;
        const V4 ma = sub(m, a);
        const V4 ws = {std::fmaf(k, r1.x, ma.x), std::fmaf(k, r1.y, ma.y), std::fmaf(k, r1.z, ma.z),
                       std::fmaf(k, r1.w, ma.w)};
        if (level_hit_segment2(level, vec(ws), vec(add(ws, m2hf))) == 0) return 0;
        edge_note();
        const CollHit2& g = coll_hit2();
        const f32 wx = g.normal.x, wz = g.normal.z, ww = g.normal.w;
        const f32 len = std::sqrt(std::fmaf(wz, wz, std::fmaf(wx, wx, 0.0f)));
        V4 n = {wx, 0.0f, wz, ww};
        if (len != 0.0f) {
            const f32 inv = 1.0f / len;
            n.z = inv * wz;
            n.x = inv * wx;
            n.y = inv * 0.0f;
        }
        if ((u32(w(c, 0x168)) & 0x30) == 0) {
            const f32 lift = f32(f(c, 0x124)) - f32(f(c, 0x134));
            p->w = 1.0f;
            p->x = std::fmaf(n.x * sz, 0.5f, f32(g.point.x));
            p->z = std::fmaf(n.z * sz, 0.5f, f32(g.point.z));
            p->y = my - lift;
        }
        w(c, 0x264) = hit_group(g);
        w(c, 0x258) = u32(g.material);
        st_at(c + 0x240, n);
        ride_from(c, g);
        return 1;
    }

    // the wall under the edge: side by side segments into it from under M (then from 2 lower)
    const V4 hr = mul(mul(r0, -sx), 0.5f);
    const V4 hr2 = add(hr, hr);
    const V4 q0 = sub(m, a);
    V4 first_p{}, first_n{};
    u32 first_shape = 0, first_mat = 0, first_joint = 0;
    auto keep = [&] {
        const CollHit2& g = coll_hit2();
        first_p = ld(g.point);
        first_n = ld(g.normal);
        first_shape = g.shape;
        first_mat = g.material;
        first_joint = u16(g._30);
    };
    bool both = false;
    const V4 e1 = add(hr, add(q0, m2hf));
    if (level_hit_segment2(level, vec(q0), vec(e1)) != 0) {
        keep();
        both = level_hit_segment2(level, vec(q0), vec(sub(e1, hr2))) != 0;
    }
    if (!both) {
        const f32 k = height - 2.0f;
        const V4 q2 = {std::fmaf(k, r1.x, q0.x), std::fmaf(k, r1.y, q0.y), std::fmaf(k, r1.z, q0.z),
                       std::fmaf(k, r1.w, q0.w)};
        const V4 e2 = add(hr, add(m2hf, q2));
        if (level_hit_segment2(level, vec(q2), vec(e2)) == 0) return 0;
        keep();
        if (level_hit_segment2(level, vec(q2), vec(sub(e2, hr2))) == 0) return 0;
        // (GOW2 0x6e820 joins the upper pair's code at 0x6e2ec, before its fmr f27, f26 at 0x6e2f0, so the first
        // point's x is the hit's own x (f26) here too, as in the upper pair. The port once used the hit's normal z,
        // which put a hanging creature at about half its x when the stick moved it: thrown off the ledge)
    }
    const CollHit2& g2 = coll_hit2();   // the second of the pair
    const V4 sp = ld(g2.point);
    const V4 sn = ld(g2.normal);
    edge_note();

    // along the wall's face: (the wall normal x up) x the normal
    V4 nn;
    if ((u32(w(c, 0x168)) & 0x30) == 0) {
        const f32 x = sn.x + first_n.x, y = sn.y + first_n.y, z = sn.z + first_n.z;
        nn = {x, y, z, 0.0f};
        const f32 len = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y)));
        if (len != 0.0f) {
            const f32 inv = 1.0f / len;
            nn.z = z * inv;
            nn.x = x * inv;
            nn.y = y * inv;
        }
    } else {
        nn = {f(c, 0x240), f(c, 0x244), f(c, 0x248), 0.0f};
    }
    const f32 z0 = 0.0f;
    const f32 t0 = nn.y * z0, t1 = nn.x * z0;
    const f32 tz = nn.x - t0;
    const f32 ty = std::fmaf(nn.z, z0, -t1);
    const f32 tx = t0 - nn.z;
    f32 by = std::fmaf(tx, nn.z, -(tz * nn.x));
    f32 bx = std::fmaf(tz, nn.y, -(ty * nn.z));
    f32 bz = std::fmaf(ty, nn.x, -(tx * nn.y));
    const f32 bl = std::sqrt(std::fmaf(bz, bz, std::fmaf(bx, bx, by * by)));
    if (bl != z0) {
        const f32 inv = 1.0f / bl;
        bz *= inv;
        bx *= inv;
        by *= inv;
    }
    const f32 k1 = height - 1.0f;
    const V4 fs = {std::fmaf(-bx, k1, q0.x), std::fmaf(-by, k1, q0.y), std::fmaf(-bz, k1, q0.z),
                   std::fmaf(k1, -0.0f, q0.w)};
    if (level_hit_segment2(level, vec(fs), vec(add(m2hf, fs))) == 0) return 0;

    pp = ld(*p);
    const f32 vy = pp.y - f0.y, vx = pp.x - f0.x, vz = pp.z - f0.z;
    const f32 moved = std::sqrt(std::fmaf(vz, vz, std::fmaf(vx, vx, vy * vy)));
    const u32 first_group = first_shape != 0 ? u32(w(p8(first_shape), 0x48)) : 0u;
    if (!(moved > 0.001f)) {
        w(c, 0x258) = first_mat;
        w(c, 0x264) = first_group;
        st_at(c + 0x240, r2);
    } else {
        // the wall's normal from the three hit points (flattened), p half the body depth out from it
        const V4 cp = ld(coll_hit2().point);
        const V4 h1p = first_p, h2p = sp;
        const f32 ay = h1p.y - cp.y, cy = h2p.y - cp.y;
        f32 wx = std::fmaf(ay, h2p.z - cp.z, -((h1p.z - cp.z) * cy));
        f32 wz = std::fmaf(h1p.x - cp.x, cy, -(ay * (h2p.x - cp.x)));
        f32 wy = z0;
        const f32 len = std::sqrt(std::fmaf(wz, wz, std::fmaf(wx, wx, z0)));
        if (len != z0) {
            const f32 inv = 1.0f / len;
            wz = wz * inv;
            wx = wx * inv;
            wy = inv * z0;
        }
        w(c, 0x258) = first_mat;
        w(c, 0x264) = first_group;
        st_at(c + 0x240, {wx, wy, wz, 0.0f});
        const V4 md = mid(h1p, h2p);
        p->y = std::fmaf(sz * wy, 0.5f, md.y);
        p->z = std::fmaf(sz * wz, 0.5f, md.z);
        p->x = std::fmaf(sz * wx, 0.5f, md.x);
        p->w = std::fmaf(sz * 0.0f, 0.5f, md.w);
        // onto the plane through M across the wall (the wall's normal x row 0), +0x140 off it
        const V4 n = ld_at(c + 0x240);
        f32 ux = std::fmaf(n.y, r0.z, -(n.z * r0.y));
        f32 uy = std::fmaf(n.z, r0.x, -(n.x * r0.z));
        f32 uz = std::fmaf(n.x, r0.y, -(n.y * r0.x));
        const f32 ul = std::sqrt(std::fmaf(uz, uz, std::fmaf(ux, ux, uy * uy)));
        if (ul != 0.0f) {
            const f32 inv = 1.0f / ul;
            uz = uz * inv;
            ux = ux * inv;
            uy = uy * inv;
        }
        pp = ld(*p);
        f32 t = uy * (my - pp.y);
        t = std::fmaf(ux, m.x - pp.x, t);
        t = std::fmaf(uz, m.z - pp.z, t);
        t = t - height;
        p->w = std::fmaf(t, 0.0f, pp.w);
        p->x = std::fmaf(ux, t, pp.x);
        p->y = std::fmaf(uy, t, pp.y);
        p->z = std::fmaf(uz, t, pp.z);
        // the velocity into the wall is removed
        const V4 v = ld_at(c + 0xe0);
        f32 dt = v.y * n.y;
        dt = std::fmaf(v.x, n.x, dt);
        dt = std::fmaf(v.z, n.z, dt);
        st_at(c + 0xe0, sub(v, mul(n, dt)));
    }
    w(c, 0x270) = first_joint;
    w(c, 0x26c) = first_shape != 0 ? u32(w(p8(first_shape), 0x18)) : 0u;
    return 1;
}

// @gow2 0006a268  (GOW1 creature_feet_test 0x49eb4) the feet of a creature on a wall or ladder: five segments down
// through the sole (the middle, then the front / back quarter corners: +0x128 * 0.5 along row 2, +0x120 * 0.25
// against row 0) from p raised by the move length (at least +0x144) less the point height +0x134, to under it by
// the length plus +0x134. Every hit facing up (cos against row 1 above 0.1) sets its bit (1 << segment); the first
// one is the ground: material / group / normal to +0x254 / +0x260 / +0x230, the ride +0x26c / +0x270 (0 without
// a group), p.y on it, the vertical speed +0xe4 0, *dot its cos. Checked against the asm.
u32 creature_feet_test2(u8* c, engine::Vec4* p, engine::Vec4 from, be<f32>* dot) {
    const V4 p0 = ld(*p);
    const f32 dy = p0.y - f32(from.y);
    const f32 dx = p0.x - f32(from.x);
    const f32 dz = p0.z - f32(from.z);
    const f32 pt = f(c, 0x134);
    u8* m = c + 0x50;
    const V4 up = ld_at(m + 0x10);
    f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
    if (!(len > f32(f(c, 0x144)))) len = f(c, 0x144);
    f32 k = len - pt;
    if (k <= 0.0f) k = 0.0f;
    const V4 g = mul(mul(ld_at(m + 0x20), f32(f(c, 0x128))), 0.5f);
    const V4 e = sub(p0, mul(up, len + pt));
    const V4 qr = mul(mul(mul(ld_at(m), -f32(f(c, 0x120))), 0.5f), 0.5f);
    const V4 qp = add(qr, e), qm = sub(e, qr);
    const V4 ends[5] = {e, add(neg(g), qm), add(g, qm), add(g, qp), add(neg(g), qp)};
    CollQuery2& q = coll_query2();
    q._00 = 0xfe14e008u;
    q._20 = 0;
    q.mask = 0x40030042u;
    q.flags = 2;
    q._10[1] = w(c, 4);
    q.report = nullptr;
    q._10[0] = 0;
    q._10[2] = 0;
    q.data = 0;
    const V4 s = madd(up, k, p0);
    const u32 level = g_006b9ce8;
    level_query_begin2(level, *p, 32.0f);
    u32 bits = 0;
    for (u32 i = 0; i < 5; ++i) {
        if (level_hit_segment2(u32(g_006b9ce8), vec(s), vec(ends[i])) == 0) continue;
        const CollHit2& h = coll_hit2();
        const f32 cs = std::fmaf(f32(h.normal.z), up.z, std::fmaf(f32(h.normal.x), up.x, f32(h.normal.y) * up.y));
        if (cs <= 0.1f) continue;
        if (bits == 0) {
            const u32 group = hit_group(h);
            w(c, 0x254) = u32(h.material);
            w(c, 0x260) = group;
            st_at(c + 0x230, ld(h.normal));
            if (group == 0) {
                w(c, 0x26c) = 0;
                w(c, 0x270) = 0;
            }
            ride_from(c, h);
            p->y = pt + f32(h.point.y);
            w(c, 0xe4) = 0;
            *dot = cs;
        }
        bits |= 1u << i;
    }
    level_query_end2(u32(g_006b9ce8));
    return bits;
}

// @gow2 00068884  (GOW1 creature_ladder_fit 0x49ac4; GOW2's query and actor layout) fits a climber to a ladder:
// from p, two points step out sideways (left and right by row 0 * 2) as long as a segment forward (3/4 of the body
// depth +0x128 along -row 2) still hits a material with surface flag 0x10; p ends between the last left and right
// points that did.
void creature_ladder_fit2(u8* c, engine::Vec4* p) {
    CollQuery2& q = coll_query2();
    q._20 = 0;
    q.mask = 0x40030042u;
    q._00 = 0xfe14e008u;
    q._10[1] = w(c, 4);
    q.flags = 2;
    q.report = nullptr;
    q._10[0] = 0;
    q._10[2] = 0;
    q.data = 0;
    level_query_begin2(u32(g_006b9ce8), *p, 48.0f);
    u8* m = c + 0x50;
    const V4 side = mul(mul(ld_at(m), 16.0f), 0.125f);
    const V4 fwd = mul(mul(neg(ld_at(m + 0x20)), f32(f(c, 0x128))), 0.75f);
    V4 left = ld(*p), right = left;
    bool left_done = false, right_done = false;
    auto on_ladder = [&](const V4& at) {
        if (level_hit_segment2(u32(g_006b9ce8), vec(at), vec(add(fwd, at))) == 0) return false;
        const u32 mat = coll_hit2().material;
        return mat != 0 && (surface_flags2(mat) & 0x10) != 0;
    };
    do {
        if (!left_done) {
            const V4 at = sub(left, side);
            if (on_ladder(at)) left = at;
            else left_done = true;
        }
        if (!right_done) {
            const V4 at = add(side, right);
            if (on_ladder(at)) right = at;
            else right_done = true;
        }
    } while (!left_done || !right_done);
    *p = vec(madd(sub(right, left), 0.5f, left));
    level_query_end2(u32(g_006b9ce8));
}

void actor_note_hit2(u8* a, CollHit2* hit);   // 0x6766c (creature2.cpp)

// @gow2 0006e94c  (GOW2 only; the wall drop step 0xae434) the head under a ceiling to hang from: three segments from
// p raised along row 1 (+0x60) to just under the body's top, straight up (world y) by the room above (at most the
// height +0x124 less the point height +0x134 and 1) plus the point height and the move from `from` in y, through the
// body's top: the forward row flattened, half the depth (+0x128) forward and the outer corners of the width (+0x120),
// then the middle. Each must hit a surface facing down (cos against row 1 < -0.99, written to *dot); p.y follows each
// hit to the hit less the height plus the point height (none more than 0.1 above the last; the third's may be, it is
// then not taken). The surface's flag word must have 0x100 (hangable): then p is set, the ground's material / group /
// normal (+0x254 / +0x260 / +0x230), the ride (+0x26c the shape's +0x18 or 0, +0x270 the contact's _30) and the hit
// noted: 1. Otherwise 0 (p untouched).
u32 creature_hang_probe2(u8* c, engine::Vec4* p, engine::Vec4 from, u32 mask, be<f32>* dot) {
    const f32 pt = f(c, 0x134);
    const f32 top = f(c, 0x124);
    f32 py = p->y;
    const f32 dy = pt + std::fabs(py - f32(from.y));
    f32 room = (top - pt) - 1.0f;
    if (!(dy > room)) room = dy;
    const f32 h = top - (room + pt);
    const V4 row0 = ld_at(c + 0x50), up = ld_at(c + 0x60), row2 = ld_at(c + 0x70);
    // the forward row flattened (its w kept as it is)
    f32 fx = row2.x, fy = 0.0f, fz = row2.z;
    const f32 flen = std::sqrt(std::fmaf(row2.z, row2.z, std::fmaf(row2.x, row2.x, 0.0f)));
    if (flen != 0.0f) {
        const f32 inv = 1.0f / flen;
        fz = inv * row2.z;
        fx = inv * row2.x;
        fy = inv * 0.0f;
    }
    const V4 s{std::fmaf(h, up.x, f32(p->x)), std::fmaf(h, up.y, py), std::fmaf(h, up.z, f32(p->z)),
               std::fmaf(h, up.w, f32(p->w))};
    const f32 d = room + dy;
    const f32 sx = -f32(f(c, 0x120)), sz = f(c, 0x128);
    const V4 g{(sz * fx) * 0.5f, (sz * fy) * 0.5f, (sz * fz) * 0.5f, (sz * row2.w) * 0.5f};
    V4 q{((sx * row0.x) * 0.5f) * 0.5f, ((sx * row0.y) * 0.5f) * 0.5f, ((sx * row0.z) * 0.5f) * 0.5f,
         ((sx * row0.w) * 0.5f) * 0.5f};
    q = add(q, q);
    const f32 z0 = d * 0.0f;
    const V4 e{s.x + z0, s.y + d, s.z + z0, s.w + z0};
    engine::Vec4 ends[3];
    ends[2] = vec(e);
    ends[1] = vec(add(g, sub(e, q)));
    ends[0] = vec(add(g, add(e, q)));
    const f32 pw = p->w, pz = p->z, px = p->x;
    CollQuery2& qy = coll_query2();
    qy._00 = ~(u32(w(c, 0x274)) | 0x1eb1ff7u);
    qy.mask = mask | ((u32(w(c, 0x278)) & 0x4300000u) | 0x41010042u);
    qy.flags = 2;
    qy._10[1] = u32(w(c, 4));
    qy.report = nullptr;
    qy._10[0] = 0;
    qy._10[2] = 0;
    qy.data = 0;
    qy._20 = 0;
    level_query_begin2(u32(g_006b9ce8), engine::Vec4{px, py, pz, pw}, 40.0f);
    s32 n = 0;
    bool any = false;
    bool ok = false;
    for (;;) {
        if (level_hit_segment2(u32(g_006b9ce8), vec(s), ends[n]) == 0) break;
        const CollHit2& hh = coll_hit2();
        f32 cs = f32(hh.normal.y) * up.y;
        cs = std::fmaf(f32(hh.normal.x), up.x, cs);
        cs = std::fmaf(f32(hh.normal.z), up.z, cs);
        if (!(cs < -0.99f)) break;
        ++n;
        *dot = cs;
        const f32 y = pt + (f32(hh.point.y) - top);
        if (!(y - 0.1f <= py)) break;
        py = y;
        any = true;
        if (n == 3) break;
    }
    level_query_end2(u32(g_006b9ce8));
    ok = any && n == 3;
    if (!ok) return 0;
    CollHit2& hit = coll_hit2();
    if (!(u32(w(p8(u32(hit.material) + u32(g_00576838)), 0)) & 0x100)) return 0;
    p->w = pw;
    p->x = px;
    p->y = py;
    p->z = pz;
    const u32 shape = hit.shape;
    const u32 group = shape ? u32(w(p8(shape), 0x48)) : 0u;
    w(c, 0x254) = u32(hit.material);
    w(c, 0x260) = group;
    for (u32 j = 0; j < 4; j++) f(c, 0x230 + 4 * j) = (&hit.normal.x)[j];
    if (group == 0) {
        w(c, 0x270) = 0u;
        w(c, 0x26c) = 0u;
    }
    const u32 sh = hit.shape;
    w(c, 0x270) = u32(u16(hit._30));
    w(c, 0x26c) = sh ? u32(w(p8(sh), 0x18)) : 0u;
    actor_note_hit2(c, &coll_hit2());
    return 1;
}

// @gow2 0007054c  (GOW1 creature_land_test 0x4c90c, GOW2's fields) a landing test: three segments from p down to
// the body's front corners and its middle (as deep as the move from `from`, at least 3.2, plus the point height
// +0x134). Each must hit ground facing up along row 1 (+0x60; cos > 0.1, written to *dot); p.y rises to the highest
// hit plus the point height. Then the ground's material / group / normal (+0x254 / +0x260 / +0x230), the ride (+0x26c
// the shape's +0x18 or 0, +0x270 the contact's _30) and the hit is noted: 1. 0: one of them missed (p untouched).
u32 creature_land_probe2(u8* c, engine::Vec4* p, engine::Vec4 from, u32 mask, be<f32>* dot) {
    f32 py = p->y;
    const f32 dy = py - f32(from.y);
    const f32 dx = f32(p->x) - f32(from.x);
    const f32 dz = f32(p->z) - f32(from.z);
    f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
    if (!(len > 3.2f)) len = 3.2f;
    const V4 row0 = ld_at(c + 0x50), up = ld_at(c + 0x60), row2 = ld_at(c + 0x70);
    f32 fx = row2.x, fy = 0.0f, fz = row2.z;
    const f32 flen = std::sqrt(std::fmaf(row2.z, row2.z, std::fmaf(row2.x, row2.x, 0.0f)));
    if (flen != 0.0f) {
        const f32 inv = 1.0f / flen;
        fz = inv * row2.z;
        fx = inv * row2.x;
        fy = inv * 0.0f;
    }
    const f32 pt = f(c, 0x134);
    const f32 depth = len + pt;
    const f32 sx = -f32(f(c, 0x120)), sz = f(c, 0x128);
    const V4 g{(sz * fx) * 0.5f, (sz * fy) * 0.5f, (sz * fz) * 0.5f, (sz * row2.w) * 0.5f};
    V4 q{((sx * row0.x) * 0.5f) * 0.5f, ((sx * row0.y) * 0.5f) * 0.5f, ((sx * row0.z) * 0.5f) * 0.5f,
         ((sx * row0.w) * 0.5f) * 0.5f};
    q = add(q, q);
    const f32 z0 = depth * 0.0f;
    const f32 pw = p->w, pz = p->z, px = p->x;
    const V4 e{px - z0, py - depth, pz - z0, pw - z0};
    engine::Vec4 ends[3];
    ends[2] = vec(e);
    ends[1] = vec(add(g, sub(e, q)));
    ends[0] = vec(add(g, add(e, q)));
    CollQuery2& qy = coll_query2();
    qy._00 = ~(u32(w(c, 0x274)) | 0x1eb1ff7u);
    qy.mask = mask | ((u32(w(c, 0x278)) & 0x4300000u) | 0x41010042u);
    qy.flags = 2;
    qy._10[1] = u32(w(c, 4));
    qy.report = nullptr;
    qy._10[0] = 0;
    qy._10[2] = 0;
    qy.data = 0;
    qy._20 = 0;
    level_query_begin2(u32(g_006b9ce8), engine::Vec4{px, py, pz, pw}, 24.0f);
    u32 ok = 0;
    for (s32 i = 0; i < 3; ++i) {
        if (level_hit_segment2(u32(g_006b9ce8), *p, ends[i]) == 0) goto done;
        {
            const CollHit2& hh = coll_hit2();
            f32 cs = f32(hh.normal.y) * up.y;
            cs = std::fmaf(f32(hh.normal.x), up.x, cs);
            cs = std::fmaf(f32(hh.normal.z), up.z, cs);
            if (!(cs > 0.1f)) goto done;
            const f32 y = pt + f32(hh.point.y);
            *dot = cs;
            if (y >= py) py = y;
        }
    }
    {
        p->w = pw;
        p->x = px;
        p->y = py;
        p->z = pz;
        CollHit2& hit = coll_hit2();
        const u32 shape = hit.shape;
        const u32 group = shape ? u32(w(p8(shape), 0x48)) : 0u;
        w(c, 0x254) = u32(hit.material);
        w(c, 0x260) = group;
        for (u32 j = 0; j < 4; j++) f(c, 0x230 + 4 * j) = (&hit.normal.x)[j];
        if (group == 0) {
            w(c, 0x270) = 0u;
            w(c, 0x26c) = 0u;
        }
        const u32 sh = hit.shape;
        w(c, 0x270) = u32(u16(hit._30));
        w(c, 0x26c) = sh ? u32(w(p8(sh), 0x18)) : 0u;
        actor_note_hit2(c, &coll_hit2());
        ok = 1;
    }
done:
    level_query_end2(u32(g_006b9ce8));
    return ok;
}

}  // namespace gowc::game
