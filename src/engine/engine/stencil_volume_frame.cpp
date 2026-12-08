// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: a stencil volume's (class 39; GOW2
// class 0x27's) frame, the start of the class's render frame and their helpers (moved from
// src/gow1/engine/stencil_volume.cpp). GOW2's part and model object layouts differ (GOWC_PICK).
#include "gow1/engine/stencil_volume.h"

#include <cmath>

#include "gow1/engine/instance.h"
#include "gow1/engine/model.h"
#include "gow1/engine/model_obj.h"
#include "gowc/game.h"

extern gowc::be<gowc::f32> g_006a24d4[3];   // the level sets' three distances (level_sets.cpp: 0, 16, 30)
extern "C" {
extern gowc::u8 g_006a0fe4[];               // the viewport list head {next, prev}
}

namespace gowc::engine {

namespace {

be<u32>& word(void* p, u32 off) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(p) + off); }

// a link of the viewport list (0x6a0fe4)
struct ViewLink {
    bep<ViewLink> next;   // 0x00
    bep<ViewLink> prev;   // 0x04
    bep<u8> view;         // 0x08
};

// @gow1 0019e364 @gow2 00295ab4  the circle where the cone of rays from `eye` grazing the sphere `ball` (.w its radius) meets
// the plane `plane` (.xyz its normal, .w its offset): out = its centre and radius. Both of the cone's edges
// in the plane through the eye-to-ball line and the plane normal must cross the plane in front of the eye
// (else, or with the eye inside the ball, out stays 0). (The volume argument is not used.)
void cone_plane_circle(be<f32>* out, const void*, Vec4 eye, Vec4 ball, Vec4 plane) {
    f32 dx = ball.x - eye.x, dy = ball.y - eye.y, dz = ball.z - eye.z;
    const f32 r2 = ball.w * ball.w;
    const f32 d2 = std::fma(dz, dz, std::fma(dx, dx, dy * dy));
    out[0] = 0.0f;
    out[1] = 0.0f;
    out[2] = 0.0f;
    out[3] = 0.0f;
    const f32 out2 = d2 - r2;
    if (out2 < 0.001f) return;
    const f32 dist = std::sqrt(d2);
    const f32 t = std::sqrt(d2 * r2 / out2);   // the edge's offset from the line, at the ball's distance
    // n: the line's direction
    f32 nx = dx, ny = dy, nz = dz;
    if (dist != 0.0f) {
        const f32 inv = 1.0f / dist;
        nz = dz * inv;
        nx = dx * inv;
        ny = dy * inv;
    }
    // u = n x plane normal (n x X, then n x Z, when they are parallel)
    f32 ux = std::fma(plane.z, ny, -(plane.y * nz));
    f32 uy = std::fma(plane.x, nz, -(plane.z * nx));
    f32 uz = std::fma(plane.y, nx, -(plane.x * ny));
    f32 len = std::sqrt(std::fma(uz, uz, std::fma(ux, ux, uy * uy)));
    if (!(len >= 0.001f)) {
        const f32 x0 = nx * 0.0f, y0 = ny * 0.0f, z0 = nz * 0.0f;
        uy = nz - x0;
        uz = x0 - ny;
        ux = y0 - z0;
        len = std::sqrt(std::fma(uz, uz, std::fma(ux, ux, uy * uy)));
        if (len < 0.001f) {
            uy = z0 - nx;
            ux = ny - z0;
            uz = x0 - y0;
            len = std::sqrt(std::fma(uz, uz, std::fma(ux, ux, uy * uy)));
        }
    }
    const f32 inv = 1.0f / len;
    const f32 sx = inv * ux, sy = inv * uy, sz = inv * uz;
    // v = n x u: across the line, in the plane through it and the normal
    const f32 vx = std::fma(sz, ny, -(sy * nz));
    const f32 vy = std::fma(sx, nz, -(sz * nx));
    const f32 vz = std::fma(sy, nx, -(sx * ny));
    const f32 ox = t * vx, oy = t * vy, oz = t * vz;
    // the two edges: d + t v and d - t v; each must point against the plane
    const f32 p1x = dx + ox, p1y = dy + oy, p1z = dz + oz;
    const f32 dot1 = std::fma(p1z, plane.z, std::fma(p1x, plane.x, p1y * plane.y));
    if (dot1 > -0.001f) return;
    const f32 p2y = dy - oy, p2x = dx - ox, p2z = dz - oz;
    const f32 dot2 = std::fma(p2z, plane.z, std::fma(p2x, plane.x, p2y * plane.y));
    if (dot2 > -0.001f) return;
    const f32 num = -plane.w - std::fma(plane.z, eye.z, std::fma(plane.x, eye.x, plane.y * eye.y));
    const f32 s1 = num / dot1;
    const f32 h1x = std::fma(p1x, s1, eye.x), h1y = std::fma(p1y, s1, eye.y), h1z = std::fma(p1z, s1, eye.z);
    const f32 s2 = num / dot2;
    const f32 h2y = std::fma(p2y, s2, eye.y), h2x = std::fma(p2x, s2, eye.x), h2z = std::fma(p2z, s2, eye.z);
    const f32 ey = h2y - h1y, ex = h2x - h1x, ez = h2z - h1z;
    out[0] = (h1x + h2x) * 0.5f;
    out[1] = (h1y + h2y) * 0.5f;
    out[2] = (h1z + h2z) * 0.5f;
    // (the PS3 first stores a w from the radius minus eye.w here; the edge length replaces it)
    out[3] = std::sqrt(std::fma(ez, ez, std::fma(ex, ex, ey * ey))) * 0.5f;
}

}  // namespace

// @gow1 0019d0d8 @gow2 00294828  how far off the shadow fades out (flag 2: the level sets' third distance, else 1000)
f32 stencil_volume_far(const StencilVolume* v) {
    if (u32(v->_138) & 2) return g_006a24d4[2];
    return 1000.0f;
}

// @gow1 0019d0fc @gow2 0029484c  the volume's base (+0xdc; mode 2: its w grown by +0x144)
void stencil_volume_base(be<f32>* out, const StencilVolume* v) {
    out[0] = f32(v->base[0]);
    out[1] = f32(v->base[1]);
    out[2] = f32(v->base[2]);
    out[3] = u32(v->mode) == 2 ? f32(v->base[3]) + f32(v->_144) : f32(v->base[3]);
}

// @gow1 0019e660 @gow2 00295db0  a volume's frame: the owner's model object found once (its class 15 object, the n-th by the
// definition's byte) and marked; the first part's sphere in the world (the part's own sphere when it has
// one, else the object's), scaled by the object's world scale; the light direction (the object's, or the
// last lit class 15 object up the owners' chain) pushes it 1000 radii out. Lit, mode 0 / 2 makes the blob
// along the light (mode 2 then the shape test), mode 1 the shape test only; the batch's +0xdc gets the
// result. Then (not mode 1) the shadow fades out past the volume's far distance from every view's camera.
void stencil_volume_frame(StencilVolume* v) {
    ModelObj* o = v->model.get();
    if (!o) {
        const u8* def = reinterpret_cast<const u8*>(v->def.get());
        const u8* rec = def + u32(*reinterpret_cast<const be<u32>*>(def + u32(*reinterpret_cast<const be<u32>*>(def + 0x14))));
        u32 link = word(v->owner.get(), 0xb8 + 4 * u32(g_00698648[15]));
        for (u32 n = rec[0x10]; n; --n) link = word(ptr<u8>(link), 0);
        if (link) o = ptr<ModelObj>(link - 0x14);
        o->bits_c0 = u64(o->bits_c0) | 0x10;
        o->bits_c8 = u64(o->bits_c8) & ~u64(0x10);
        v->model = o;
    }
    // GOW2: the object's sphere at +0x128 (GOW1 +0x124); the part's flags (+0xc), count (+8) and joint (+0x14) are
    // halfwords and its sphere sits 4 bytes after the counted words (GOW1: words at +0x20, +8, +0x34; +0x3c)
    const BoundSphere* sp = reinterpret_cast<const BoundSphere*>(reinterpret_cast<const u8*>(o) + GOWC_PICK(0x124, 0x128));
    u8* part = ptr<u8>(u32(reinterpret_cast<be<u32>*>(o->parts.data.get())[0]));
#if GOWC_GAME == 1
    if (word(part, 0x20) & 0x10) sp = reinterpret_cast<const BoundSphere*>(part + (word(part, 8) + 5) * 4 + 0x3c);
    const u32 joint = word(part, 0x34);
#else
    auto half = [](const u8* b, u32 off) { return u32(u16(*reinterpret_cast<const be<u16>*>(b + off))); };
    if (half(part, 0xc) & 0x10) sp = reinterpret_cast<const BoundSphere*>(part + (half(part, 8) + 5) * 4 + 4);
    const u32 joint = half(part, 0x14);
#endif
    Model* m = reinterpret_cast<Instance*>(v->owner.get())->model.get();
    const f32 lx = sp->x, ly = sp->y, lz = sp->z;
    if (u64(m->stamp) != u64(g_xform_stamp)) model_update(m, g_xform_stamp);
    const be<f32>* j = m->world_joints.get()[joint].m;
    const f32 cz = std::fmaf(lz, j[10], std::fmaf(lx, j[2], ly * f32(j[6]))) + f32(j[14]);
    const f32 cx = std::fmaf(lz, j[8], std::fmaf(lx, j[0], ly * f32(j[4]))) + f32(j[12]);
    const f32 cy = std::fmaf(lz, j[9], std::fmaf(lx, j[1], ly * f32(j[5]))) + f32(j[13]);
    const Mat4* w = &o->local;
    if (s16(o->joint) != kJointNone) {
        if (u64(o->stamp) != u64(g_xform_stamp)) node_update_world(o, g_xform_stamp);
        w = &o->world;
    }
    const f32 w0 = w->m[0], w1 = w->m[1], w2 = w->m[2];
    const f32 r = f32(sp->r) * std::sqrt(std::fmaf(w2, w2, std::fmaf(w0, w0, w1 * w1)));
    f32 near = g_006a24d4[1];
    if (!(near < f32(v->_130))) near = v->_130;
    f32 dx = o->light_dir.x, dw = o->light_dir.w, dz = o->light_dir.z, dy = o->light_dir.y;
    for (u32 in = word(v->owner.get(), 0x18); in; in = word(ptr<u8>(in), 0x18)) {
        const u32 l = word(ptr<u8>(in), 0xb8 + 4 * u32(g_00698648[15]));
        if (!l || l == 0x14) continue;
        auto* p = ptr<ModelObj>(l - 0x14);
        if (!(u64(p->bits_c0) & 0x810)) continue;
        dx = p->light_dir.x;
        dw = p->light_dir.w;
        dz = p->light_dir.z;
        dy = p->light_dir.y;
    }
    const bool lit = dx != 0.0f || dy != 0.0f || dz != 0.0f || dw != 0.0f;
    const f32 k = r * 1000.0f;
    v->sphere[0] = cx;
    v->sphere[1] = cy;
    v->_124 = 0;
    v->sphere[2] = cz;
    v->sphere[3] = 0.0f;
    const f32 fx = std::fmaf(k, dx, cx), fw = std::fmaf(dw, k, r), fy = std::fmaf(dy, k, cy), fz = std::fmaf(dz, k, cz);
    v->far[0] = fx;
    v->far[3] = fw;
    v->far[1] = fy;
    v->far[2] = fz;
    v->lit = lit ? 1u : 0u;
    v->fade = 1.0f;
    auto bset = [&](f32 a, f32 b, f32 c, f32 d) {
        u8* q = reinterpret_cast<u8*>(v->batch.get()) + 0xdc;
        *reinterpret_cast<be<f32>*>(q + 0xc) = d;
        *reinterpret_cast<be<f32>*>(q + 0) = a;
        *reinterpret_cast<be<f32>*>(q + 4) = b;
        *reinterpret_cast<be<f32>*>(q + 8) = c;
    };
    auto shape_test = [&](be<f32>* out) {
        be<f32> base[4];
        stencil_volume_base(base, v);
        const Vec4 a{fx, fy, fz, fw};
        const Vec4 c{cx, cy, cz, r};
        const Vec4 b{base[0], base[1], base[2], base[3]};
        cone_plane_circle(out, v, a, c, b);
    };
    if (lit) {
        const u32 mode = v->mode;
        if (mode == 1) {
            be<f32> out[4];
            shape_test(out);
            if (f32(out[3]) == 0.0f) v->_138 = u32(v->_138) & ~1u;
            for (int i = 0; i < 4; ++i) v->sphere[i] = f32(out[i]);
            bset(out[0], out[1], out[2], out[3]);
        } else if (mode == 2 || mode == 0) {
            const f32 t = near * 16.0f / k;
            const f32 rk = r + k;
            const f32 km = k - r;
            v->fade = t;
            const f32 e = std::fmaf(t, rk, rk);
            const f32 s0 = (e + km) * 0.5f;
            const f32 sz = (e - km) * 0.5f;
            const f32 z = fz - dz * s0;
            const f32 x = fx - dx * s0;
            const f32 y = fy - dy * s0;
            v->sphere[3] = sz;
            v->sphere[2] = z;
            v->sphere[0] = x;
            v->sphere[1] = y;
            bset(x, y, z, sz);
            if (u32(v->mode) == 2) {
                be<f32> out[4];
                shape_test(out);
                if (f32(out[3]) == 0.0f) v->_138 = u32(v->_138) & ~1u;
                else bset(x, y, z, 16000.0f);
            }
        }
    }
    if (u32(v->mode) == 1) return;
    const f32 far = stencil_volume_far(v);
    f32 best = far + far;
    auto* head = reinterpret_cast<ViewLink*>(g_006a0fe4);
    for (ViewLink* l = head->next.get(); l != head; l = l->next.get()) {
        u8* view = l->view.get();
        if (!word(view, 0x3a8)) continue;
        const u32 first = word(view, 0x360);
        if (first == addr_of(view + 0x360)) continue;
        auto* cam = ptr<WorldNode>(word(ptr<u8>(first), 8));
        if (!cam) continue;
        const Mat4* cw = &cam->local;
        if (s16(cam->joint) != kJointNone) {
            if (u64(cam->stamp) != u64(g_xform_stamp)) node_update_world(cam, g_xform_stamp);
            cw = &cam->world;
        }
        const f32 ey = cy - f32(cw->m[13]), ex = cx - f32(cw->m[12]), ez = cz - f32(cw->m[14]);
        const f32 d = std::sqrt(std::fmaf(ez, ez, std::fmaf(ex, ex, ey * ey))) * 0.0625f;
        if (best > d) best = d;
    }
    if (!(far < best)) return;
    const f32 f = std::fmaf(far, 1.1f, -best) / (far * 0.1f);
    if (!(f > 0.0f)) {
        v->sphere[3] = 0.0f;
        return;
    }
    v->fade = f * f32(v->fade);
}

// @gow1 0019ed60 @gow2 002964b0  class 39's render frame start: each active volume not asleep (0x10) has its frame, or, when
// it is being killed (state bits 0-1), is deactivated
void c27_frame_begin(ObjClass* c) {
    for (ObjLink* l = c->active.get(); l;) {
        ObjHdr* h = obj_from_active_link(l);
        l = l->next.get();
        const u16 st = h->state;
        if (st & 0x10) continue;
        if (st & 3) {
            c->vt->deactivate(c, h);
            continue;
        }
        stencil_volume_frame(reinterpret_cast<StencilVolume*>(h));
    }
}

}  // namespace gowc::engine
