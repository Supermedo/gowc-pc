// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: a creature's foot planted on the ground
// (GOW1 0x12445c, GOW2 0x2160f4) by a two-bone IK (GOW1 0x123d20, GOW2 0x2159c4) and its quaternion helpers (GOW1
// 0x1238bc / 0x123a48 / 0x123b24, GOW2 0x215558 / 0x2156dc / 0x2157b8). Moved here from
// src/gow1/foe/foot_ik.cpp. The leg is joints j (hip), j+1 (knee), j+2 (foot): the hip and knee get rotations that
// bring the foot to the ground point (kept within 0.866 of the leg's length), with the knee bending towards the leg's
// average forward axis; the foot is turned to the ground's normal. All three local matrices are blended in by `w`
// (taken whole from 0.999).
// GOW2's plant_joint is GOW1's instruction for instruction except the Model offsets (per-game Model in model.h). GOW2's
// helpers take the vectors as whole Vec4s in register pairs (the IK's hip / knee outputs on the stack, the rotate's
// result with w = 0) and its IK carries the w differences along, but every w is dropped by the helpers: the same
// products and roundings as GOW1's (checked line by line).
#include <cmath>

#include "engine/game/foot_ik.h"
#include "gow1/core/trig.h"
#include "gow1/engine/model.h"
#include "gow1/render/view.h"

namespace gowc::foe {

using engine::Mat4;

namespace {

struct V3 {
    f32 x, y, z;
};
struct Quat {
    f32 x, y, z, w;
};

f32 at(const Mat4& m, int i) { return m.m[i]; }

// @gow1 001238bc @gow2 00215558  v rotated by q (q v q*)
V3 quat_rotate(V3 v, Quat q) {
    const f32 tx = std::fmaf(q.w, v.x, q.y * v.z) - q.z * v.y;
    const f32 ty = std::fmaf(q.w, v.y, q.z * v.x) - q.x * v.z;
    const f32 tz = std::fmaf(q.w, v.z, q.x * v.y) - q.y * v.x;
    const f32 tw = std::fmaf(-q.x, v.x, -(q.y * v.y)) - q.z * v.z;
    const f32 nw = -tw;
    V3 r;
    r.z = std::fmaf(ty, q.x, std::fmaf(nw, q.z, tz * q.w) - tx * q.y);
    r.x = std::fmaf(tz, q.y, std::fmaf(nw, q.x, tx * q.w) - ty * q.z);
    r.y = std::fmaf(tx, q.z, std::fmaf(nw, q.y, ty * q.w) - tz * q.x);
    return r;
}

// @gow1 00123a48 @gow2 002156dc  nonzero: a and b point along the same line (|cos| within 1e-5 of 1)
s32 vec_parallel(V3 a, V3 b) {
    f32 ax = a.x, ay = a.y, az = a.z;
    const f32 la = std::sqrt(std::fmaf(a.z, a.z, std::fmaf(a.x, a.x, a.y * a.y)));
    if (la != 0.0f) {
        const f32 inv = 1.0f / la;
        az = a.z * inv;
        ax = a.x * inv;
        ay = a.y * inv;
    }
    f32 bx = b.x, by = b.y, bz = b.z;
    const f32 lb = std::sqrt(std::fmaf(b.z, b.z, std::fmaf(b.x, b.x, b.y * b.y)));
    if (lb != 0.0f) {
        const f32 inv = 1.0f / lb;
        bz = b.z * inv;
        bx = b.x * inv;
        by = b.y * inv;
    }
    const f32 d = std::fmaf(bz, az, std::fmaf(bx, ax, by * ay));
    return std::fabs(std::fabs(d) - 1.0f) <= 1e-5f ? 1 : 0;
}

// @gow1 00123b24 @gow2 002157b8  the rotation taking direction a to direction b (identity when either is null)
Quat quat_between(V3 a, V3 b) {
    const f32 la = std::sqrt(std::fmaf(a.z, a.z, std::fmaf(a.x, a.x, a.y * a.y)));
    const f32 lb = std::sqrt(std::fmaf(b.z, b.z, std::fmaf(b.x, b.x, b.y * b.y)));
    const f32 p = la * lb;
    if (!(std::fabs(p) > 1e-5f)) return {0.0f, 0.0f, 0.0f, 1.0f};
    const f32 c = std::fmaf(b.z, a.z, std::fmaf(b.x, a.x, b.y * a.y)) / p;
    f32 arg = -1.0f;
    if (c > -1.0f) arg = c < 1.0f ? c : 1.0f;
    const f32 ang = math::acos_poly(arg);
    const f32 x = std::fmaf(b.z, a.y, -(b.y * a.z));
    const f32 y = std::fmaf(b.x, a.z, -(b.z * a.x));
    const f32 z = std::fmaf(b.y, a.x, -(b.x * a.y));
    const f32 l2 = c < 0.0f ? std::fmaf(z, z, std::fmaf(x, x, y * y)) : std::fmaf(z, z, std::fmaf(y, y, x * x));
    const f32 l = std::sqrt(l2);
    f32 nx = x, ny = y, nz = z;
    if (l != 0.0f) {
        const f32 inv = 1.0f / l;
        nz = z * inv;
        nx = x * inv;
        ny = y * inv;
    }
    const f32 h = ang * 0.5f;
    Quat q;
    q.w = math::sin_cos(h, 1);
    const f32 s = math::sin_cos(h, 0);
    q.z = s * nz;
    q.x = s * nx;
    q.y = ny * s;
    return q;
}

// @gow1 00123d20 @gow2 002159c4  two-bone IK: hip a, knee b, foot c, target d, pole e (all in the parent's rotation frame).
// *knee bends the knee to the distance the target asks for; *hip turns the bent leg onto the target, then
// about the hip-target line towards the pole
void ik_two_bone(V3 a, V3 b, V3 c, V3 d, V3 e, Quat* hip, Quat* knee) {
    const f32 ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z;
    const f32 vx = c.x - b.x, vy = c.y - b.y, vz = c.z - b.z;
    const f32 tx = d.x - a.x, ty = d.y - a.y, tz = d.z - a.z;
    const f32 lu = std::sqrt(std::fmaf(uz, uz, std::fmaf(ux, ux, uy * uy)));
    const f32 lt = std::sqrt(std::fmaf(tz, tz, std::fmaf(tx, tx, ty * ty)));
    const f32 lv = std::sqrt(std::fmaf(vz, vz, std::fmaf(vx, vx, vy * vy)));
    f32 unx = ux, uny = uy, unz = uz;
    if (lu != 0.0f) {
        const f32 inv = 1.0f / lu;
        unz = uz * inv;
        unx = ux * inv;
        uny = uy * inv;
    }
    f32 vnx = vx, vny = vy, vnz = vz;
    if (lv != 0.0f) {
        const f32 inv = 1.0f / lv;
        vnz = vz * inv;
        vnx = vx * inv;
        vny = vy * inv;
    }
    const f32 cs = std::fmaf(vnz, unz, std::fmaf(vnx, unx, vny * uny));
    f32 bend = 0.0f;
    if (!(cs >= 1.0f)) bend = cs <= -1.0f ? 0x1.921fbp+1f : math::acos_poly(cs);

    // the bend axis
    f32 nx = std::fmaf(uy, vz, -(uz * vy));
    f32 ny = std::fmaf(uz, vx, -(ux * vz));
    f32 nz = std::fmaf(ux, vy, -(uy * vx));
    const f32 nl = std::sqrt(std::fmaf(nz, nz, std::fmaf(nx, nx, ny * ny)));
    if (nl != 0.0f) {
        const f32 inv = 1.0f / nl;
        nz = nz * inv;
        nx = nx * inv;
        ny = ny * inv;
    }
    const f32 t2 = lt * lt;
    f32 k = ((t2 - lu * lu) - lv * lv) / (lv * (lu + lu));
    if (!(k > 1.0f)) {
        if (!(k >= -1.0f)) k = -1.0f;
    } else {
        k = 1.0f;
    }
    const f32 half = (math::acos_poly(k) - bend) * 0.5f;
    const f32 kc = math::sin_cos(half, 1);
    const f32 ks = math::sin_cos(half, 0);
    const Quat qk{ks * nx, ks * ny, ks * nz, kc};

    const V3 v2 = quat_rotate({vx, vy, vz}, qk);
    const V3 t{tx, ty, tz};
    const Quat qr = quat_between({ux + v2.x, uy + v2.y, uz + v2.z}, t);
    V3 u2 = quat_rotate({ux, uy, uz}, qr);
    if (vec_parallel(u2, t)) {
        // straight towards the target: the thigh taken off the hip-foot line instead
        const f32 sx = c.x - a.x, sy = c.y - a.y, sz = c.z - a.z;
        const f32 f = std::fmaf(uz, sz, std::fmaf(ux, sx, uy * sy)) / std::fmaf(sz, sz, std::fmaf(sx, sx, sy * sy));
        u2 = quat_rotate({ux - sx * f, uy - sy * f, uz - sz * f}, qr);
    }
    Quat qp{0.0f, 0.0f, 0.0f, 1.0f};
    if (!vec_parallel(e, t) && t2 != 0.0f) {
        const f32 k1 = std::fmaf(tz, u2.z, std::fmaf(tx, u2.x, ty * u2.y)) / t2;
        const f32 k2 = std::fmaf(tz, e.z, std::fmaf(tx, e.x, ty * e.y)) / t2;
        const V3 pu{u2.x - tx * k1, u2.y - ty * k1, u2.z - tz * k1};
        const V3 pe{e.x - tx * k2, e.y - ty * k2, e.z - tz * k2};
        const f32 lpu = std::sqrt(std::fmaf(pu.z, pu.z, std::fmaf(pu.x, pu.x, pu.y * pu.y)));
        const f32 lpe = std::sqrt(std::fmaf(pe.z, pe.z, std::fmaf(pe.x, pe.x, pe.y * pe.y)));
        const f32 cosang = std::fmaf(pu.z, pe.z, std::fmaf(pu.x, pe.x, pu.y * pe.y)) / (lpu * lpe);
        if (!(std::fabs(cosang + 1.0f) < 1e-5f)) qp = quat_between(pu, pe);
    }
    *knee = qk;
    // hip = qp * qr
    const f32 dot = std::fmaf(qp.z, qr.z, std::fmaf(qp.x, qr.x, qp.y * qr.y));
    hip->x = std::fmaf(qp.w, qr.x, qp.x * qr.w) + std::fmaf(qp.y, qr.z, -(qp.z * qr.y));
    hip->y = std::fmaf(qp.w, qr.y, qp.y * qr.w) + std::fmaf(qp.z, qr.x, -(qp.x * qr.z));
    hip->z = std::fmaf(qp.w, qr.z, qp.z * qr.w) + std::fmaf(qp.x, qr.y, -(qp.y * qr.x));
    hip->w = std::fmaf(qp.w, qr.w, -dot);
}

// a unit quaternion's rotation matrix (row 3 = 0,0,0,1)
void quat_matrix(Mat4* m, Quat q) {
    const f32 x2 = q.x + q.x, y2 = q.y + q.y, z2 = q.z + q.z;
    const f32 xx = q.x * x2, yy = q.y * y2, zz = q.z * z2;
    const f32 wz = z2 * q.w, xz = q.x * z2, xy = q.x * y2, wx = x2 * q.w, yz = q.y * z2, wy = y2 * q.w;
    const f32 r[16] = {1.0f - (zz + yy), wz + xy, xz - wy, 0.0f,
                       xy - wz, 1.0f - (zz + xx), yz + wx, 0.0f,
                       xz + wy, yz - wx, 1.0f - (yy + xx), 0.0f,
                       0.0f, 0.0f, 0.0f, 1.0f};
    for (int i = 0; i < 16; ++i) m->m[i] = r[i];
}

// a row vector's xyz times a matrix
V3 xform(const Mat4& r, f32 x, f32 y, f32 z, f32 w) {
    V3 o;
    o.x = std::fmaf(at(r, 12), w, std::fmaf(at(r, 8), z, std::fmaf(at(r, 0), x, at(r, 4) * y)));
    o.y = std::fmaf(at(r, 13), w, std::fmaf(at(r, 9), z, std::fmaf(at(r, 1), x, at(r, 5) * y)));
    o.z = std::fmaf(at(r, 14), w, std::fmaf(at(r, 10), z, std::fmaf(at(r, 2), x, at(r, 6) * y)));
    return o;
}

// l blended towards a (rows 0..2 of a, translation t) by w
void blend_local(Mat4* l, const Mat4& a, const be<f32>* t, f32 w) {
    if (w >= 0.999f) {
        for (int i = 0; i < 12; ++i) l->m[i] = a.m[i];
        for (int i = 0; i < 4; ++i) l->m[12 + i] = t[i];
        return;
    }
    const f32 k = 1.0f - w;
    for (int i = 0; i < 12; ++i) l->m[i] = std::fmaf(w, f32(a.m[i]), k * f32(l->m[i]));
    for (int i = 0; i < 4; ++i) l->m[12 + i] = std::fmaf(w, f32(t[i]), k * f32(l->m[12 + i]));
}

}  // namespace

// @gow1 0012445c @gow2 002160f4  joint j's leg (j, j+1, j+2) planted at `pos` on ground of normal `normal`, by `w` (0..1)
void plant_joint(f32 w, engine::Model* m, s32 j, engine::Vec4 pos, engine::Vec4 normal) {
    if (w == 0.0f) return;
    const u64 stamp = engine::g_xform_stamp;
    if (u64(m->stamp) != stamp && u64(m->owner->stamp) > u64(m->stamp)) return;
    u8* anim = reinterpret_cast<u8*>(m->anim.get());
    const u32 link = *reinterpret_cast<be<u32>*>(anim + 0x20);
    u8* ch = link ? ptr<u8>(link - 4) : nullptr;
    if (!u32(*reinterpret_cast<be<u32>*>(ch + 0x5c))) return;

    Mat4* W = &m->world_joints.get()[j];
    Mat4* L = &m->local_joints.get()[j];
    const Mat4* B = reinterpret_cast<const Mat4*>(m->skel.get() + 0x30) + j;
    f32 px = pos.x, py = pos.y, pz = pos.z, pw = pos.w;
    const f32 nx = normal.x, ny = normal.y, nz = normal.z, nw = normal.w;

    // the pole: the hip's and knee's forward rows, averaged
    f32 dx = at(W[1], 8) + at(W[0], 8), dy = at(W[1], 9) + at(W[0], 9), dz = at(W[1], 10) + at(W[0], 10);
    const f32 dw = at(W[1], 11) + at(W[0], 11);
    const f32 dl = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
    if (dl != 0.0f) {
        const f32 inv = 1.0f / dl;
        dz = dz * inv;
        dx = dx * inv;
        dy = dy * inv;
    }

    // the ground frame: the normal taken off the foot's side axis (row 1), its side (row 0) and forward (row 2)
    const Mat4& F = W[2];
    const f32 nd = std::fmaf(at(F, 2), nz, std::fmaf(at(F, 0), nx, at(F, 1) * ny));
    const f32 Px = nx - nd * at(F, 0), Py = ny - nd * at(F, 1), Pz = nz - nd * at(F, 2);
    const f32 Pw = nw - nd * at(F, 3);
    f32 ux = Px, uy = Py, uz = Pz;
    if (const f32 l = std::sqrt(std::fmaf(Pz, Pz, std::fmaf(Px, Px, Py * Py))); l != 0.0f) {
        const f32 inv = 1.0f / l;
        uz = Pz * inv;
        ux = Px * inv;
        uy = Py * inv;
    }
    const f32 v0x = uy - uz * 0.0f, v0y = uz * 0.0f - ux, v0z = std::fmaf(ux, 0.0f, -(uy * 0.0f));
    f32 vx = v0x, vy = v0y, vz = v0z;
    if (const f32 l = std::sqrt(std::fmaf(v0z, v0z, std::fmaf(v0x, v0x, v0y * v0y))); l != 0.0f) {
        const f32 inv = 1.0f / l;
        vz = v0z * inv;
        vx = v0x * inv;
        vy = v0y * inv;
    }
    const f32 w0y = std::fmaf(vz, ux, -(vx * uz)), w0z = std::fmaf(vx, uy, -(vy * ux)),
              w0x = std::fmaf(vy, uz, -(vz * uy));
    f32 wx = w0x, wy = w0y, wz = w0z;
    if (const f32 l = std::sqrt(std::fmaf(w0z, w0z, std::fmaf(w0x, w0x, w0y * w0y))); l != 0.0f) {
        const f32 inv = 1.0f / l;
        wz = w0z * inv;
        wx = w0x * inv;
        wy = w0y * inv;
    }
    Mat4 N;
    {
        const f32 r[16] = {vx, vy, vz, 0.0f, ux, uy, uz, Pw, wx, wy, wz, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f};
        for (int i = 0; i < 16; ++i) N.m[i] = r[i];
    }

    // the target kept within reach: past the leg's straight length (or 0.866 of the bones), a tenth of the way
    {
        const f32 h0x = at(W[0], 12), h0y = at(W[0], 13), h0z = at(W[0], 14);
        const f32 d01x = at(W[1], 12) - h0x, d01y = at(W[1], 13) - h0y, d01z = at(W[1], 14) - h0z;
        const f32 d12x = at(W[2], 12) - at(W[1], 12), d12y = at(W[2], 13) - at(W[1], 13),
                  d12z = at(W[2], 14) - at(W[1], 14);
        const f32 d02x = at(W[2], 12) - h0x, d02y = at(W[2], 13) - h0y, d02z = at(W[2], 14) - h0z;
        const f32 dpx = px - h0x, dpy = py - h0y, dpz = pz - h0z;
        const f32 l01 = std::sqrt(std::fmaf(d01z, d01z, std::fmaf(d01x, d01x, d01y * d01y)));
        const f32 l12 = std::sqrt(std::fmaf(d12z, d12z, std::fmaf(d12x, d12x, d12y * d12y)));
        const f32 reach = (l01 + l12) * 0x1.bb645ap-1f;   // 0.866
        const f32 l02 = std::sqrt(std::fmaf(d02z, d02z, std::fmaf(d02x, d02x, d02y * d02y)));
        const f32 lp = std::sqrt(std::fmaf(dpz, dpz, std::fmaf(dpx, dpx, dpy * dpy)));
        f32 r;
        if (l02 > reach) r = l02;
        else if (lp > reach) r = std::fmaf(lp - reach, 0.1f, reach);
        else r = reach;
        if (r < lp) {
            f32 ex = dpx, ey = dpy, ez = dpz;
            if (lp != 0.0f) {
                const f32 inv = 1.0f / lp;
                ez = dpz * inv;
                ex = dpx * inv;
                ey = dpy * inv;
            }
            px = std::fmaf(r, ex, h0x);
            pz = std::fmaf(r, ez, h0z);
            py = std::fmaf(r, ey, h0y);
            pw = std::fmaf(r, pw - at(W[0], 15), at(W[0], 15));
        }
    }

    // the parent's world matrix (the owner's, for a root joint)
    Mat4 PW;
    const s16 parent = m->joints.get()[j].parent;
    if (parent >= 0) {
        PW = m->world_joints.get()[parent];
    } else {
        engine::Instance* o = m->owner.get();
        const Mat4* src = &o->local;
        if (s16(o->joint) != -1) {
            if (u64(o->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(o, engine::g_xform_stamp);
            src = &o->world;
        }
        PW = *src;
    }
    Mat4 M0, M1, M2;
    render::mat4_mul(&M0, &B[0], &PW);
    render::mat4_mul(&M1, &B[1], &M0);
    render::mat4_mul(&M2, &B[2], &M1);
    Mat4 PR = PW;
    PR.m[12] = 0.0f;
    PR.m[13] = 0.0f;
    PR.m[14] = 0.0f;
    PR.m[15] = 1.0f;
    Mat4 Ri;
    render::mat4_inverse_rigid(&Ri, &PR);

    const V3 a = xform(Ri, at(M0, 12), at(M0, 13), at(M0, 14), at(M0, 15));
    const V3 b = xform(Ri, at(M1, 12), at(M1, 13), at(M1, 14), at(M1, 15));
    const V3 c = xform(Ri, at(M2, 12), at(M2, 13), at(M2, 14), at(M2, 15));
    const V3 d = xform(Ri, px, py, pz, pw);
    const V3 e = xform(Ri, dx, dy, dz, dw);
    Quat q0{0.0f, 0.0f, 0.0f, 1.0f}, q1{0.0f, 0.0f, 0.0f, 1.0f};
    ik_two_bone(a, b, c, d, e, &q0, &q1);

    Mat4 Q0, Q1, A0, A1;
    quat_matrix(&Q0, q0);
    quat_matrix(&Q1, q1);
    render::mat4_mul(&A0, &B[0], &Q0);
    render::mat4_mul(&A1, &B[1], &Q1);
    blend_local(&L[0], A0, &B[0].m[12], w);
    blend_local(&L[1], A1, &B[1].m[12], w);

    // the hip and knee world matrices again; the foot turned onto the ground frame under the knee
    Mat4 t0, t1;
    render::mat4_mul(&t0, &L[0], &PW);
    W[0] = t0;
    render::mat4_mul(&t1, &L[1], &W[0]);
    W[1] = t1;
    Mat4 KR = t1;
    KR.m[12] = 0.0f;
    KR.m[13] = 0.0f;
    KR.m[14] = 0.0f;
    KR.m[15] = 1.0f;
    Mat4 KRi;
    render::mat4_inverse_affine(&KRi, &KR);
    Mat4 X, Y;
    render::mat4_mul(&X, &W[2], &N);
    render::mat4_mul(&Y, &X, &KRi);
    blend_local(&L[2], Y, &B[2].m[12], w);
    engine::model_world_joints_from(m, j + 2, -1);
}

}  // namespace gowc::foe
