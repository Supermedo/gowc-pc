// SuperMedo God of War Collection PC - decompiled GOW1 / GOW2: the SCR_cloth code both games share (moved from
// src/gow1/game/cloth.cpp). The Cloth layout is per game (gow1/game/cloth.h); GOW2's copies
// differ from GOW1's only in the field displacements (checked with tools/gow2_diff.py). GOW1-only code stays in
// src/gow1/game/cloth.cpp, GOW2-only code is in src/gow2/game/cloth2.cpp.
#include "gow1/game/cloth.h"

#include <bit>
#include <cmath>
#include <cstring>

#include "gow1/engine/model_obj.h"
#include "gow1/mem/heap.h"
#include "gow1/render/view.h"

extern "C" {
extern gowc::be<gowc::u32> g_006a2508;                      // the scratch area's user
}

namespace gowc::game {

using engine::Mat4;
using engine::Model;
using engine::Vec4;
namespace {

// |(dx, dy, dz)| the way the PS3 code sums: dy*dy first, then dx, then dz
f32 len3(f32 dx, f32 dy, f32 dz) { return std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy))); }

be<f32>* pts(Cloth* c) { return reinterpret_cast<be<f32>*>(c->points.get()); }
be<f32>* rest(Cloth* c) { return reinterpret_cast<be<f32>*>(c->rest.get()); }

}  // namespace

// a joint's world matrix: the model's cached one when current (inlined in every caller)
Mat4 cloth_joint_world(Model* m, s32 joint) {
    Mat4 out;
    if (u64(m->stamp) == u64(engine::g_xform_stamp)) out = m->world_joints.get()[joint];
    else engine::model_joint_world(&out, m, joint);
    return out;
}

namespace {
Mat4 joint_world(Model* m, s32 joint) { return cloth_joint_world(m, joint); }

// the down and diagonal rest lengths of every row against the next one (the last row against the memory
// after the grid, as on the PS3); the longest down length found is kept in `longest`
void rest_lengths_down(Cloth* c, f32& longest) {
    const s32 rows = c->rows, cols = c->cols;
    be<f32>* p = pts(c);
    be<f32>* r = rest(c);
    for (s32 row = 0; row < rows; ++row) {
        be<f32>* a = p + row * cols * 8;          // this row
        be<f32>* d = a + cols * 8;                // the next
        be<f32>* rr = r + row * cols * 4;
        f32 ay = a[1], ax = a[0], az = a[2];
        f32 dy = d[1], dx = d[0], dz = d[2];
        rr[0] = len3(ax - dx, ay - dy, az - dz);
        for (s32 i = 1; i < cols; ++i) {
            const f32 cy = a[i * 8 + 1], cz = a[i * 8 + 2], cx = a[i * 8];
            const f32 ey = d[i * 8 + 1], ez = d[i * 8 + 2], ex = d[i * 8];
            const f32 down = len3(cx - ex, cy - ey, cz - ez);
            const f32 to_next = len3(ax - ex, ay - ey, az - ez);   // (row, i - 1) -> (row + 1, i)
            const f32 to_prev = len3(cx - dx, cy - dy, cz - dz);   // (row, i) -> (row + 1, i - 1)
            rr[i * 4] = down;
            rr[i * 4 + 2] = to_prev;
            if (down > longest) longest = down;
            rr[(i - 1) * 4 + 3] = to_next;
            ax = cx;
            ay = cy;
            az = cz;
            dx = ex;
            dy = ey;
            dz = ez;
        }
    }
}

}  // namespace

// @gow1 001191b0 @gow2 002e17e4  the rest lengths from the points as they are: right (the longest after the first column
// kept), then down and both diagonals; returns the longest
f32 cloth_rest_lengths(Cloth* c) {
    f32 longest = 0.0f;
    const s32 rows = c->rows, cols = c->cols;
    if (rows <= 0) return longest;
    be<f32>* p = pts(c);
    be<f32>* r = rest(c);
    for (s32 row = 0; row < rows; ++row) {
        be<f32>* a = p + row * cols * 8;
        be<f32>* rr = r + row * cols * 4;
        f32 px = a[8], py = a[9], pz = a[10];
        rr[1] = len3(px - f32(a[0]), py - f32(a[1]), pz - f32(a[2]));
        for (s32 i = 2; i < cols; ++i) {
            const f32 x = a[i * 8], y = a[i * 8 + 1], z = a[i * 8 + 2];
            const f32 l = len3(px - x, py - y, pz - z);
            rr[(i - 1) * 4 + 1] = l;
            if (l > longest) longest = l;
            px = x;
            py = y;
            pz = z;
        }
    }
    rest_lengths_down(c, longest);
    return longest;
}

// @gow1 0011ce28 @gow2 002e2ac4  the points placed at their joints' bind translations (bind: the base joint's local matrix,
// the joints of a row consecutive) through the parent's world matrix, both copies; then the rest lengths
// as cloth_rest_lengths measures them. Returns the longest. GOW2 also keeps rows * cols in `placed`.
f32 cloth_place(Cloth* c, const Mat4* bind) {
    const s32 rows = c->rows, cols = c->cols;
    c->bind_cols = cols;
    f32 longest = 0.0f;
    const Mat4& m = c->frame;
    const f32 m0 = m.m[0], m1 = m.m[1], m2 = m.m[2], m3 = m.m[3], m4 = m.m[4], m5 = m.m[5], m6 = m.m[6],
              m7 = m.m[7], m8 = m.m[8], m9 = m.m[9], m10 = m.m[10], m11 = m.m[11], m12 = m.m[12],
              m13 = m.m[13], m14 = m.m[14], m15 = m.m[15];
    if (rows <= 0) {
#if GOWC_GAME == 2
        c->placed = 0;
#endif
        return longest;
    }
    be<f32>* p = pts(c);
    be<f32>* r = rest(c);
    const auto* b = reinterpret_cast<const be<f32>*>(bind);
    for (s32 row = 0; row < rows; ++row) {
        be<f32>* a = p + row * cols * 8;
        be<f32>* rr = r + row * cols * 4;
        const be<f32>* j = b + row * cols * 16;
        auto place = [&](s32 i, f32& ox, f32& oy, f32& oz) {
            const f32 x = j[i * 16 + 12], y = j[i * 16 + 13], z = j[i * 16 + 14], w = j[i * 16 + 15];
            ox = std::fmaf(m12, w, std::fmaf(m8, z, std::fmaf(m0, x, m4 * y)));
            oy = std::fmaf(m13, w, std::fmaf(m9, z, std::fmaf(m1, x, m5 * y)));
            oz = std::fmaf(m14, w, std::fmaf(m10, z, std::fmaf(m2, x, m6 * y)));
            const f32 ow = std::fmaf(m15, w, std::fmaf(m11, z, std::fmaf(m3, x, m7 * y)));
            be<f32>* q = a + i * 8;
            q[0] = ox;
            q[1] = oy;
            q[2] = oz;
            q[3] = ow;
            q[4] = ox;
            q[5] = oy;
            q[6] = oz;
            q[7] = ow;
        };
        f32 x0, y0, z0, px, py, pz;
        place(0, x0, y0, z0);
        place(1, px, py, pz);
        rr[1] = len3(px - x0, py - y0, pz - z0);
        for (s32 i = 2; i < cols; ++i) {
            f32 x, y, z;
            place(i, x, y, z);
            const f32 l = len3(px - x, py - y, pz - z);
            rr[(i - 1) * 4 + 1] = l;
            if (l > longest) longest = l;
            px = x;
            py = y;
            pz = z;
        }
    }
#if GOWC_GAME == 2
    c->placed = rows * cols;   // GOW2 only: the count of the parameters' strand motions read
#endif
    rest_lengths_down(c, longest);
    return longest;
}

// @gow1 001195c0 @gow2 002e1bf4  chain `ch` from sphere s (number first) on: the spheres up to `end` on the same joint
// merged into one bounding sphere (in the joint's space scaled by `scale`; stored unscaled)
void cloth_chain_build(f32 scale, ClothChain* ch, ClothSphere* s, s32 first, s32 end) {
    ch->first = first;
    const s32 joint = s->joint;
    ch->joint = joint;
    f32 sx = f32(s->local.x) * scale, sy = scale * f32(s->local.y), sz = scale * f32(s->local.z);
    f32 r = s->radius;
    s32 n = 1;
    if (first + 1 < end && s32(s[1].joint) == joint) {
        u32 left = u32(end - first - 1);
        if (first + 2 > end) left = 1;
        ClothSphere* cur = s + 1;
        for (;;) {
            const f32 r0 = r;
            const f32 cx = f32(cur->local.x) * scale, cy = scale * f32(cur->local.y), cz = scale * f32(cur->local.z);
            const f32 cr = cur->radius;
            const f32 dy = cy - sy, dx = cx - sx, dz = cz - sz;
            const f32 dr = cr - r0;
            const f32 d2 = std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy));
            if (dr * dr >= d2) {
                // one holds the other: the bigger one is kept
                if (dr >= 0.0f) {
                    sx = cx;
                    sy = cy;
                    sz = cz;
                    r = cr;
                }
                ++n;
            } else {
                const f32 d = std::sqrt(d2);
                if (d > 1e-6f) {
                    const f32 t = (dr + d) * 0.5f / d;
                    sx = std::fmaf(dx, t, sx);
                    sy = std::fmaf(dy, t, sy);
                    sz = std::fmaf(dz, t, sz);
                    r = std::fmaf(t, 0.0f, r);
                }
                ++n;
                r = (cr + (r0 + d)) * 0.5f;
            }
            if (--left == 0) break;
            ClothSphere* next = cur + 1;
            if (s32(next->joint) != joint) break;
            cur = next;
        }
    }
    ch->radius = r;
    ch->center.x = sx / scale;
    ch->center.w = 1.0f;
    ch->center.y = sy / scale;
    ch->center.z = sz / scale;
    ch->count = n;
}

// @gow1 0011a14c @gow2 002e2780  every column doubled: the grid copied to the scratch area, then laid out again with a new
// point between each two of a row (their mean, not pinned); the pins renumbered
void cloth_subdivide_columns(Cloth* c) {
    g_006a2508 = 3;
    u8* tmp = static_cast<u8*>(mem::g_mem.scratch.get());   // 0x69dd64
    be<f32>* old_pts = pts(c);
    u8* old_flags = tmp + s32(c->count) * 0x20;
    std::memcpy(tmp, old_pts, u32(s32(c->count)) * 0x20);
    std::memcpy(old_flags, c->point_flags.get(), u32(s32(c->count)) * 4);
    const s32 old_cols = c->cols, rows = c->rows;
    const s32 cols = old_cols * 2 - 1;
    c->cols = cols;
    c->subdiv = s32(c->subdiv) * 2;
    const s32 count = cols * rows;
    c->count = count;
    u8* base = reinterpret_cast<u8*>(c->points.get());
    c->rest = reinterpret_cast<Vec4*>(base + count * 0x20);
    c->point_flags = reinterpret_cast<be<u32>*>(base + count * 0x20 + count * 0x10);
    be<u32>* flags = c->point_flags.get();
    s32 pins = 0;
    for (s32 row = 0; row < rows; ++row) {
        const auto* src = reinterpret_cast<const be<u32>*>(tmp + row * old_cols * 0x20);
        const auto* src_flags = reinterpret_cast<const be<u32>*>(old_flags + row * old_cols * 4);
        auto* dst = reinterpret_cast<be<u32>*>(base + row * cols * 0x20);
        be<u32>* dst_flags = flags + row * cols;
        for (s32 i = 0; i < old_cols; ++i) {
            for (u32 k = 0; k < 8; ++k) dst[i * 16 + k] = u32(src[i * 8 + k]);
            const u32 f = src_flags[i];
            dst_flags[i * 2] = f;
            if (f & 1) c->pins[pins++] = row * cols + i * 2;
        }
        if (cols - 1 > 1) {
            auto* p = reinterpret_cast<be<f32>*>(dst);
            for (s32 i = 1; i < cols - 1; i += 2) {
                be<f32>* q = p + i * 8;
                const f32 y = (f32(q[-7]) + f32(q[9])) * 0.5f;
                const f32 z = (f32(q[-6]) + f32(q[10])) * 0.5f;
                const f32 w = (f32(q[-5]) + f32(q[11])) * 0.5f;
                const f32 x = (f32(q[-8]) + f32(q[8])) * 0.5f;
                q[1] = y;
                q[2] = z;
                q[3] = w;
                q[0] = x;
                q[7] = w;
                q[4] = x;
                q[5] = y;
                q[6] = z;
                dst_flags[i] = 0;
            }
        }
    }
    c->cell_area = f32(c->cell_area) * 0.5f;
}

// ---- the frame

namespace {

f32 F(const be<f32>& v) { return v; }

// v * m as a row vector, summed the way the PS3 code does: y first, then x, z and w
void xform_yxzw(f32 out[4], const Mat4& m, f32 x, f32 y, f32 z, f32 w) {
    for (s32 j = 0; j < 4; ++j)
        out[j] = std::fmaf(w, F(m.m[12 + j]), std::fmaf(z, F(m.m[8 + j]), std::fmaf(x, F(m.m[j]), y * F(m.m[4 + j]))));
}

}  // namespace

// @gow1 0037cf28 @gow2 0043610c  one length link from a to b (rest length `rest`): a pinned end (flag bit 0) does not move,
// two free ends share the correction; the stretch (length - rest) / length is added to `sum` when positive
void cloth_link(f32 rest, be<f32>* a, be<f32>* b, u32 fa, u32 fb, f32& sum) {
    const f32 ay = a[1], ax = a[0], az = a[2], aw = a[3];
    const f32 by = b[1], bx = b[0], bz = b[2], bw = b[3];
    const f32 dy = by - ay, dx = bx - ax, dz = bz - az, dw = bw - aw;
    const f32 len = len3(dx, dy, dz);
    const f32 k = (len - rest) / len;
    if (fa & 1) {
        if (!(fb & 1)) {
            b[0] = bx - dx * k;
            b[3] = bw - dw * k;
            b[1] = by - dy * k;
            b[2] = bz - dz * k;
        }
    } else if (fb & 1) {
        a[0] = std::fmaf(dx, k, ax);
        a[3] = std::fmaf(dw, k, aw);
        a[1] = std::fmaf(dy, k, ay);
        a[2] = std::fmaf(dz, k, az);
    } else {
        const f32 h = k * 0.5f;
        const f32 hw = dw * h, hx = dx * h, hy = dy * h, hz = dz * h;
        b[3] = bw - hw;
        b[0] = bx - hx;
        b[1] = by - hy;
        b[2] = bz - hz;
        a[2] = hz + f32(a[2]);
        a[0] = hx + f32(a[0]);
        a[1] = hy + f32(a[1]);
        a[3] = hw + f32(a[3]);
    }
    if (k > 0.0f) sum = k + sum;
}

namespace {

// one row's links (to the right and down): the columns before pin_cols through the points' flags, the rest
// as two free ends; the last two columns always through the flags. `count` counts the links as the PS3 does.
void links_row(f32& sum, s32& count, be<f32>* row, be<f32>* next, const be<f32>* rest, const be<u32>* flags,
               const be<u32>* nflags, s32 cols, s32 pin_cols) {
    const s32 n = cols - 2;
    for (s32 col = 0; col < n; ++col) {
        be<f32>* p = row + col * 8;
        const be<f32>* r = rest + col * 4;
        if (col < pin_cols) {
            cloth_link(r[1], p, p + 8, flags[col], flags[col + 1], sum);
            cloth_link(r[0], p, next + col * 8, flags[col], nflags[col], sum);
        } else {
            cloth_link(r[1], p, p + 8, 0, 0, sum);
            cloth_link(r[0], p, next + col * 8, 0, 0, sum);
        }
    }
    const s32 e = n > 0 ? n : 0;
    if (n > 0) count += cols * 2 - 4;
    cloth_link(rest[e * 4 + 1], row + e * 8, row + (e + 1) * 8, flags[e], flags[e + 1], sum);
    cloth_link(rest[e * 4], row + e * 8, next + e * 8, flags[e], nflags[e], sum);
    cloth_link(rest[(e + 1) * 4], row + (e + 1) * 8, next + (e + 1) * 8, flags[e + 1], nflags[e + 1], sum);
    count += 3;
}

}  // namespace

// @gow1 0011c0a4 @gow2 002e41a4  the collision spheres placed by their joints: each grows toward CollisionSphereScale by how
// far it moved (eased by a quarter); their mean motion kept; the chains placed and sized by the largest grow
s32 cloth_spheres_update(Cloth* c) {
    f32 grow_max = 0.0f, sum = 0.0f;
    const s32 n = c->sphere_count;
    Model* model = c->model.get();
    const f32 sm1 = F(c->sphere_scale) - 1.0f;
    Mat4 j{};
    s32 prev = -1;
    for (s32 i = 0; i < n; ++i) {
        ClothSphere& s = c->spheres[i];
        const s32 joint = s.joint;
        if (joint != prev) j = joint_world(model, joint);
        prev = joint;
        const f32 ly = s.local.y, lx = s.local.x, lz = s.local.z, lw = s.local.w;
        f32 np[4];
        xform_yxzw(np, j, lx, ly, lz, lw);
        const f32 x = s.pos.x, y = s.pos.y, z = s.pos.z, w = s.pos.w;
        f32 t = len3(np[0] - x, np[1] - y, np[2] - z) * 0.5f;
        if (t > 1.0f) t = 1.0f;
        const f32 target = std::fmaf(t, sm1, 1.0f);
        s.pos0.w = w;
        s.pos0.x = x;
        s.pos0.y = y;
        s.pos0.z = z;
        const f32 cur = s.grow;
        s.pos.x = np[0];
        s.pos.y = np[1];
        s.pos.z = np[2];
        const f32 g = std::fmaf(target - cur, 0.25f, cur);
        s.grow = g;
        const f32 r = g * F(s.radius);
        s.radius_now = r;
        s.pos.w = np[3];
        s.radius_now_sq = r * r;
        if (!(grow_max >= g)) grow_max = g;
        sum = sum + t;
    }
    c->mean_motion = sum / f32(n);
    const s32 chains = c->chain_count;
    prev = -1;
    for (s32 i = 0; i < chains; ++i) {
        ClothChain& ch = c->chains[i];
        const s32 joint = ch.joint;
        if (joint != prev) j = joint_world(model, joint);
        prev = joint;
        const f32 r = grow_max * F(ch.radius);
        ch.radius_now = r;
        ch.radius_now_sq = r * r;
        f32 wp[4];
        xform_yxzw(wp, j, ch.center.x, ch.center.y, ch.center.z, ch.center.w);
        ch.world.w = wp[3];
        ch.world.x = wp[0];
        ch.world.y = wp[1];
        ch.world.z = wp[2];
    }
    return 0;
}

// @gow1 0011d95c @gow2 002e4f28  one pass of the length links over the grid (each row with the next one, then the last row
// to the right); returns the mean positive stretch
f32 cloth_constrain(Cloth* c) {
    f32 sum = 0.0f;
    s32 count = 0;
    const s32 rows = c->rows, cols = c->cols, pin_cols = c->pin_cols;
    be<f32>* p = pts(c);
    const be<f32>* r = rest(c);
    const be<u32>* fl = c->point_flags.get();
    const s32 last = rows - 2 > 0 ? rows - 2 : 0;
    for (s32 row = 0; row <= last; ++row)
        links_row(sum, count, p + row * cols * 8, p + (row + 1) * cols * 8, r + row * cols * 4, fl + row * cols,
                  fl + (row + 1) * cols, cols, pin_cols);
    be<f32>* lrow = p + (last + 1) * cols * 8;
    const be<f32>* lrest = r + (last + 1) * cols * 4;
    const be<u32>* lfl = fl + (last + 1) * cols;
    const s32 n = cols - 2;
    for (s32 col = 0; col < n; ++col) {
        be<f32>* q = lrow + col * 8;
        if (col < pin_cols) cloth_link(lrest[col * 4 + 1], q, q + 8, lfl[col], lfl[col + 1], sum);
        else cloth_link(lrest[col * 4 + 1], q, q + 8, 0, 0, sum);
    }
    const s32 e = n > 0 ? n : 0;
    if (n > 0) count += cols - 2;
    cloth_link(lrest[e * 4 + 1], lrow + e * 8, lrow + (e + 1) * 8, lfl[e], lfl[e + 1], sum);
    count += 1;
    return sum / f32(u32(count));
}

// @gow1 001194c4 @gow2 002e1af8  the points pushed out of the collision spheres (at their data radius)
void cloth_collide_spheres(Cloth* c, ClothPoint* points) {
    const s32 n = c->sphere_count;
    const s32 count = c->count;
    auto* pt = reinterpret_cast<be<f32>*>(points);
    for (s32 i = 0; i < n; ++i) {
        const ClothSphere& s = c->spheres[i];
        const f32 rr = s.radius, r2 = rr * rr;
        const f32 cx = s.pos.x, cy = s.pos.y, cz = s.pos.z, cw = s.pos.w;
        for (s32 j = 0; j < count; ++j) {
            be<f32>* q = pt + j * 8;
            const f32 dy = f32(q[1]) - cy, dx = f32(q[0]) - cx, dz = f32(q[2]) - cz;
            const f32 w = q[3];
            const f32 d2 = std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy));
            if (d2 - r2 < 0.0f) {
                const f32 inv = 1.0f / std::sqrt(d2);
                q[3] = std::fmaf(rr, (w - cw) * inv, cw);
                q[0] = std::fmaf(rr, dx * inv, cx);
                q[1] = std::fmaf(rr, dy * inv, cy);
                q[2] = std::fmaf(rr, dz * inv, cz);
            }
        }
    }
}

// ---- the collisions against the sphere chains (data flag 3)

namespace {

f32 dot_yxz(const f32 u[4], f32 x, f32 y, f32 z) { return std::fmaf(u[2], z, std::fmaf(u[0], x, u[1] * y)); }

// the point of triangle (a, b, c) closest to p, by the triangle's regions in the order the PS3 code tests
// them; ab, ac and bc are b - a, c - a and c - b. w is interpolated like x, y and z.
void tri_closest(f32 out[4], const f32 p[3], const f32 a[4], const f32 b[4], const f32 c[4], const f32 ab[4],
                 const f32 ac[4], const f32 bc[4]) {
    auto set = [&](const f32 v[4]) {
        for (s32 j = 0; j < 4; ++j) out[j] = v[j];
    };
    const f32 d1 = dot_yxz(ab, p[0] - a[0], p[1] - a[1], p[2] - a[2]);
    const f32 d2 = dot_yxz(ac, p[0] - a[0], p[1] - a[1], p[2] - a[2]);
    if (d1 <= 0.0f && d2 <= 0.0f) return set(a);
    const f32 bx = p[0] - b[0], by = p[1] - b[1], bz = p[2] - b[2];
    const f32 d3 = dot_yxz(ab, bx, by, bz), d4 = dot_yxz(ac, bx, by, bz);
    if (d3 >= 0.0f && d3 >= d4) return set(b);
    const f32 vc = std::fmaf(d1, d4, -(d2 * d3));
    if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) {
        const f32 v = d1 / (d1 - d3);
        for (s32 j = 0; j < 4; ++j) out[j] = std::fmaf(ab[j], v, a[j]);
        return;
    }
    const f32 cx = p[0] - c[0], cy = p[1] - c[1], cz = p[2] - c[2];
    const f32 d6 = dot_yxz(ac, cx, cy, cz), d5 = dot_yxz(ab, cx, cy, cz);
    if (d6 >= 0.0f && d5 <= d6) return set(c);
    const f32 vb = std::fmaf(d2, d5, -(d1 * d6));
    if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f) {
        const f32 w = d2 / (d2 - d6);
        for (s32 j = 0; j < 4; ++j) out[j] = std::fmaf(ac[j], w, a[j]);
        return;
    }
    const f32 va = std::fmaf(d3, d6, -(d4 * d5));
    if (va <= 0.0f) {
        const f32 e43 = d4 - d3, e56 = d5 - d6;
        if (e43 >= 0.0f && e56 >= 0.0f) {
            const f32 w = e43 / (e43 + e56);
            for (s32 j = 0; j < 4; ++j) out[j] = std::fmaf(bc[j], w, b[j]);
            return;
        }
    }
    const f32 inv = 1.0f / (vc + (vb + va));
    const f32 v = vb * inv, w = vc * inv;
    for (s32 j = 0; j < 4; ++j) out[j] = std::fmaf(ac[j], w, std::fmaf(ab[j], v, a[j]));
}

void load4(f32 v[4], const be<f32>* p) {
    for (s32 j = 0; j < 4; ++j) v[j] = p[j];
}
void sub4(f32 out[4], const f32 a[4], const f32 b[4]) {
    for (s32 j = 0; j < 4; ++j) out[j] = a[j] - b[j];
}

}  // namespace

// @gow1 0011aa08 @gow2 002e5aa4  triangle (A, B, C) against the spheres first.. of a chain: each sphere it touches (its
// distance + 0.1 inside the grown radius) adds a push of radius - distance to `out` and counts in `n`: along
// the triangle's normal when the triangle is big enough (twice its area / the cell area at least _e20) and
// the sphere is on its back, else away from the sphere's center (sphere data bit 0 always)
void cloth_triangle_push(Cloth* c, const be<f32>* pa, const be<f32>* pb, const be<f32>* pc, s32 first, s32 count,
                         f32 out[4], s32& n) {
    f32 a[4], b[4], cc[4], ab[4], ac[4], bc[4];
    load4(a, pa);
    load4(b, pb);
    load4(cc, pc);
    sub4(ab, b, a);
    sub4(ac, cc, a);
    sub4(bc, cc, b);
    const f32 cell = c->cell_area, big = c->_e20;
    const f32 nx = std::fmaf(ac[1], ab[2], -(ac[2] * ab[1]));
    const f32 ny = std::fmaf(ac[2], ab[0], -(ac[0] * ab[2]));
    const f32 nz = std::fmaf(ac[0], ab[1], -(ac[1] * ab[0]));
    const f32 len = len3(nx, ny, nz);
    const f32 inv = 1.0f / len;
    const f32 ux = nx * inv, uy = ny * inv, uz = nz * inv, uw = inv * 0.0f;
    const f32 d = std::fmaf(a[2], uz, std::fmaf(a[0], ux, a[1] * uy));
    for (s32 k = 0; k < count; ++k) {
        const ClothSphere& s = c->spheres[first + k];
        const f32 p[3] = {s.pos.x, s.pos.y, s.pos.z};
        const f32 r = s.radius_now, r2 = s.radius_now_sq, pw = s.pos.w;
        const u32 extra = s.extra;
        const f32 plane = std::fabs(d - std::fmaf(uz, p[2], std::fmaf(ux, p[0], uy * p[1])));
        if (r <= plane) continue;
        f32 q[4];
        tri_closest(q, p, a, b, cc, ab, ac, bc);
        const f32 dx = p[0] - q[0], dy = p[1] - q[1], dz = p[2] - q[2];
        const f32 dist2 = std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy));
        if (dist2 + 0.1f > r2) continue;
        const f32 dist = std::sqrt(dist2);
        f32 dir[4];
        if (!(extra & 1) && len / cell >= big) {
            const f32 side = std::fmaf(uz, q[2] - p[2], std::fmaf(ux, q[0] - p[0], uy * (q[1] - p[1])));
            if (side < 0.0f) continue;
            dir[0] = ux;
            dir[1] = uy;
            dir[2] = uz;
            dir[3] = uw;
        } else {
            const f32 ey = q[1] - p[1], ex = q[0] - p[0], ez = q[2] - p[2];
            const f32 l = len3(ex, ey, ez);
            dir[0] = ex;
            dir[1] = ey;
            dir[2] = ez;
            if (l != 0.0f) {
                const f32 il = 1.0f / l;
                dir[2] = ez * il;
                dir[0] = ex * il;
                dir[1] = ey * il;
            }
            dir[3] = q[3] - pw;
        }
        const f32 push = r - dist;
        out[3] = std::fmaf(dir[3], push, out[3]);
        out[0] = std::fmaf(dir[0], push, out[0]);
        out[1] = std::fmaf(dir[1], push, out[1]);
        out[2] = std::fmaf(dir[2], push, out[2]);
        ++n;
    }
}

// @gow1 0011aff0 @gow2 002e608c  the grid cells from (row, col), rstep x cstep of them, against the spheres of one chain: per
// cell its two triangles' pushes added to their corners' sums (`acc`, 4 floats per point) and counts (`cnt`)
void cloth_cell_push(Cloth* c, s32 row, s32 col, s32 rstep, s32 cstep, s32 first, s32 count, be<f32>* acc,
                     be<s32>* cnt) {
    const s32 cols = c->cols;
    be<f32>* p = pts(c);
    auto add = [&](s32 i, const f32 v[4], s32 n) {
        for (s32 j = 0; j < 4; ++j) acc[i * 4 + j] = v[j] + f32(acc[i * 4 + j]);
        cnt[i] = s32(cnt[i]) + n;
    };
    for (s32 dr = 0; dr < rstep; ++dr) {
        for (s32 dc = 0; dc < cstep; ++dc) {
            const s32 t = (row + dr) * cols + col + dc, b = t + cols;
            f32 v[4] = {0.0f, 0.0f, 0.0f, 0.0f};
            s32 n = 0;
            cloth_triangle_push(c, p + b * 8, p + t * 8, p + (b + 1) * 8, first, count, v, n);
            if (n != 0) {
                add(t, v, n);
                add(b, v, n);
                add(b + 1, v, n);
                v[0] = v[1] = v[2] = v[3] = 0.0f;
                n = 0;
            }
            cloth_triangle_push(c, p + (t + 1) * 8, p + (b + 1) * 8, p + t * 8, first, count, v, n);
            if (n != 0) {
                add(t, v, n);
                add(b + 1, v, n);
                add(t + 1, v, n);
            }
        }
    }
}

// @gow1 0011e4dc @gow2 002e6654  the collisions against the sphere chains: per 2 x 2 block of cells (two triangles), each
// chain whose sphere is near a triangle's plane and touches it either pushes the block's cells (a chain of
// spheres) or has its sub-chains tried (a chain of chains; a miss skips past them); then every pushed point
// moves by its mean push, its last position kept behind by CollisionBounce * the mean sphere motion
void cloth_collide_chains(Cloth* c, ClothPoint* points) {
    const s32 cols = c->cols, rows = c->rows, chains = c->chain_count;
    g_006a2508 = 3;
    u8* scratch = static_cast<u8*>(mem::g_mem.scratch.get());
    auto* acc = reinterpret_cast<be<f32>*>(scratch);
    auto* cnt = reinterpret_cast<be<s32>*>(scratch + u32(c->count) * 16);
    std::memset(acc, 0, u32(c->count) * 16);
    std::memset(cnt, 0, u32(c->count) * 4);
    be<f32>* pt = reinterpret_cast<be<f32>*>(points);
    be<f32>* r0 = pt;
    for (s32 row = 0; row < rows - 1; row += 2, r0 += cols * 16) {
        const s32 rs = rows - 2 > row ? 2 : 1;
        be<f32>* r1 = pt + cols * (rs + row) * 8;
        for (s32 col = 0; col < cols - 1; col += 2) {
            const s32 cs = cols - 2 > col ? 2 : 1;
            f32 A[4], B[4], C[4], D[4];
            load4(A, r0 + col * 8);
            load4(D, r1 + (cs + col) * 8);
            load4(C, r1 + col * 8);
            load4(B, r0 + (cs + col) * 8);
            f32 e1[4], e2[4], e3[4];
            sub4(e1, D, A);
            sub4(e2, C, A);
            sub4(e3, B, A);
            f32 n1x = std::fmaf(e1[1], e2[2], -(e1[2] * e2[1]));
            f32 n1y = std::fmaf(e1[2], e2[0], -(e1[0] * e2[2]));
            f32 n1z = std::fmaf(e1[0], e2[1], -(e1[1] * e2[0]));
            f32 l = len3(n1x, n1y, n1z);
            if (l != 0.0f) {
                const f32 il = 1.0f / l;
                n1z = n1z * il;
                n1x = n1x * il;
                n1y = n1y * il;
            }
            f32 n2y = std::fmaf(e1[0], e3[2], -(e1[2] * e3[0]));
            f32 n2x = std::fmaf(e1[2], e3[1], -(e1[1] * e3[2]));
            f32 n2z = std::fmaf(e1[1], e3[0], -(e1[0] * e3[1]));
            const f32 d1 = std::fmaf(A[2], n1z, std::fmaf(A[0], n1x, A[1] * n1y));
            l = len3(n2x, n2y, n2z);
            if (l != 0.0f) {
                const f32 il = 1.0f / l;
                n2z = n2z * il;
                n2x = n2x * il;
                n2y = n2y * il;
            }
            const f32 d2 = std::fmaf(A[2], n2z, std::fmaf(A[0], n2x, A[1] * n2y));
            // triangle 1 (C, A, D) and triangle 2 (B, D, A)
            f32 t1ab[4], t1ac[4], t2ab[4], t2ac[4], t2bc[4];
            sub4(t1ab, A, C);
            sub4(t1ac, D, C);
            sub4(t2ab, D, B);
            sub4(t2ac, A, B);
            sub4(t2bc, A, D);
            for (s32 i = 0; i < chains;) {
                const ClothChain& ch = c->chains[i];
                const f32 p[3] = {ch.world.x, ch.world.y, ch.world.z};
                const f32 r = ch.radius_now, r2 = ch.radius_now_sq;
                const s32 n = ch.count;
                bool hit = false;
                bool skip = false;
                const f32 plane1 = std::fabs(std::fmaf(n1z, p[2], std::fmaf(p[0], n1x, p[1] * n1y)) - d1);
                if (r > plane1) {
                    f32 q[4];
                    tri_closest(q, p, C, A, D, t1ab, t1ac, e1);
                    const f32 dx = p[0] - q[0], dy = p[1] - q[1], dz = p[2] - q[2];
                    hit = !(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)) >= r2);
                } else {
                    const f32 plane2 = std::fabs(std::fmaf(n2z, p[2], std::fmaf(p[0], n2x, p[1] * n2y)) - d2);
                    if (!(r <= plane2)) {
                        f32 q[4];
                        tri_closest(q, p, B, D, A, t2ab, t2ac, t2bc);
                        const f32 dx = p[0] - q[0], dy = p[1] - q[1], dz = p[2] - q[2];
                        hit = std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)) < r2;
                    }
                    skip = !hit && n < 0;
                }
                if (hit && n > 0) cloth_cell_push(c, row, col, rs, cs, ch.first, n, acc, cnt);
                i = skip ? s32(ch.first) + 1 : i + 1;
            }
        }
    }
    const f32 bounce = F(c->bounce) * F(c->mean_motion);
    const u32 count = u32(c->count);
    if (s32(count) <= 0) return;
    for (u32 j = 0; j < count; ++j) {
        const s32 n = cnt[j];
        if (n == 0) continue;
        const f32 inv = 1.0f / f32(s64(n));
        be<f32>* q = pt + j * 8;
        const be<f32>* a = acc + j * 4;
        const f32 aw = inv * F(a[3]), ax = inv * F(a[0]), ay = inv * F(a[1]), az = inv * F(a[2]);
        const f32 nw = aw + f32(q[3]), nx = ax + f32(q[0]), ny = ay + f32(q[1]), nz = az + f32(q[2]);
        q[3] = nw;
        q[0] = nx;
        q[1] = ny;
        q[2] = nz;
        q[4] = nx - bounce * ax;
        q[5] = ny - bounce * ay;
        q[6] = nz - bounce * az;
        q[7] = nw - bounce * aw;
    }
}

// @gow1 0011c68c @gow2 002e478c  the grid written into the model's joints (`out` = the base joint's local matrix, rows of
// bind_cols joints): per point a matrix with row 0 the parent joint's x axis, row 1 the direction from the
// next column, row 2 their cross product and row 3 the point (scaled about the parent's origin by its inverse
// x scale), all taken into the orthonormalized parent joint's space
void cloth_write_joints(Cloth* c, Mat4* out) {
    Model* model = c->model.get();
    const s32 rstep = c->_e10, cstep = c->subdiv, cols = c->cols, rows = c->rows;
    be<f32>* p = pts(c);
    const Mat4 pw = joint_world(model, c->parent_joint);
    const f32 s = 1.0f / len3(F(pw.m[0]), F(pw.m[1]), F(pw.m[2]));
    Mat4 o, inv;
    engine::mat4_orthonormalize(&o, &pw);
    render::mat4_inverse_affine(&inv, &o);
    f32 O[16], I[16];
    for (s32 i = 0; i < 16; ++i) {
        O[i] = o.m[i];
        I[i] = inv.m[i];
    }
    const s32 bind_cols = c->bind_cols;
    f32 X[4];
    for (s32 j = 0; j < 4; ++j)
        X[j] = std::fmaf(O[12 + j], 0.0f, std::fmaf(O[8 + j], 0.0f, std::fmaf(O[4 + j], 0.0f, O[j])));
    f32 R0[4];
    for (s32 j = 0; j < 4; ++j)
        R0[j] = std::fmaf(I[12 + j], X[3], std::fmaf(I[8 + j], X[2], std::fmaf(I[4 + j], X[1], I[j] * X[0])));
    f32 Z[4];
    for (s32 j = 0; j < 4; ++j) Z[j] = I[12 + j] * 0.0f;
    f32 dx = 0.0f, dy = 0.0f, dz = 0.0f, dw = 0.0f;
    f32 bx = 0.0f, by = 0.0f, bz = 0.0f;
    if (rows <= 0) return;
    for (s32 row = 0; row < rows; row += rstep, out += bind_cols) {
        be<f32>* rp = p + row * cols * 8;
        if (cols <= 0) continue;
        f32 ax = std::fmaf(s, f32(rp[0]) - O[12], O[12]);
        f32 ay = std::fmaf(s, f32(rp[1]) - O[13], O[13]);
        f32 az = std::fmaf(s, f32(rp[2]) - O[14], O[14]);
        f32 aw = 1.0f;
        Mat4* m = out;
        s32 col = 0;
        for (;;) {
            if (col < cols - 1) {
                col += cstep;
                const be<f32>* q = rp + col * 8;
                by = std::fmaf(s, f32(q[1]) - O[13], O[13]);
                bx = std::fmaf(s, f32(q[0]) - O[12], O[12]);
                bz = std::fmaf(s, f32(q[2]) - O[14], O[14]);
                const f32 ey = ay - by, ex = ax - bx, ez = az - bz;
                const f32 len = len3(ex, ey, ez);
                dy = ey;
                dx = ex;
                dz = ez;
                if (len != 0.0f) {
                    const f32 il = 1.0f / len;
                    dz = ez * il;
                    dx = ex * il;
                    dy = ey * il;
                }
                dw = aw - 1.0f;
            } else {
                col += cstep;
            }
            const f32 cx = std::fmaf(dz, X[1], -(dy * X[2]));
            const f32 cy = std::fmaf(dx, X[2], -(dz * X[0]));
            const f32 cz = std::fmaf(dy, X[0], -(dx * X[1]));
            for (s32 j = 0; j < 4; ++j) {
                m->m[j] = R0[j];
                m->m[4 + j] = std::fmaf(dw, I[12 + j], std::fmaf(dz, I[8 + j], std::fmaf(dx, I[j], dy * I[4 + j])));
                m->m[8 + j] = std::fmaf(I[8 + j], cz, std::fmaf(I[j], cx, I[4 + j] * cy)) + Z[j];
                m->m[12 + j] = std::fmaf(aw, I[12 + j], std::fmaf(az, I[8 + j], std::fmaf(ax, I[j], ay * I[4 + j])));
            }
            ax = bx;
            ay = by;
            az = bz;
            aw = 1.0f;
            ++m;
            if (cols <= col) break;
        }
    }
}

}  // namespace gowc::game
