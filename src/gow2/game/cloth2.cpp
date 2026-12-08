// SuperMedo God of War Collection PC - decompiled GOW2: SCR_cloth's GOW2-only code, 0x2e23cc-0x2e7888.
// GOW2 takes the cloth's parameters from a named block of the level (ClothParams, gow1/game/cloth.h) instead of
// GOW1's "Cloth" tweak instance, grows the collision spheres by the block's per-sphere values, reads the strand
// motion per point of the data's grid, and blows the free points with the wind (src/gow2/engine/wind2.cpp),
// limited per axis. The code both games share is in src/engine/game/cloth.cpp.
#include <bit>
#include <cmath>
#include <cstring>
#include <initializer_list>

#include "gow1/game/cloth.h"
#include "gow1/engine/c4_object.h"
#include "gow1/engine/model_obj.h"
#include "gow1/mem/heap.h"
#include "gow1/render/view.h"
#include "gow2/engine/wind2.h"

extern "C" {
extern gowc::be<gowc::u32> g_008223e4;   // set: the cloths do not run (GOW1 g_006d03ec)
}

namespace gowc::engine {
void* find_named_hash2(u32 hash, u8* level);   // 0x232f44 (src/gow2/engine/named_find.cpp)
}

namespace gowc::game {

using engine::Mat4;
using engine::Model;
using engine::Vec4;

namespace {

template <class T> T& fld(u8* p, u32 off) { return *reinterpret_cast<T*>(p + off); }

f32 len3(f32 dx, f32 dy, f32 dz) { return std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy))); }
be<f32>* pts(Cloth* c) { return reinterpret_cast<be<f32>*>(c->points.get()); }
f32 F(const be<f32>& v) { return v; }

// a self-relative word of the parameter block: (word >> 12) bytes from the word (0: none, address 0)
u32 rel(const be<s32>& w) {
    const s32 v = w;
    return v != 0 ? addr_of(&w) + u32(v >> 12) : 0u;
}

// v * m as a row vector, summed the way the PS3 code does: y first, then x, z and w
void xform_yxzw(f32 out[4], const Mat4& m, f32 x, f32 y, f32 z, f32 w) {
    for (s32 j = 0; j < 4; ++j)
        out[j] = std::fmaf(w, F(m.m[12 + j]), std::fmaf(z, F(m.m[8 + j]), std::fmaf(x, F(m.m[j]), y * F(m.m[4 + j]))));
}

const f32 kHalfGravity = -78.4f;                         // 0xc29ccccd (GOW1: -156.8 * 0.5)
const f32 kDt2 = std::bit_cast<f32>(0x3991a2b5u);       // 1 / 3600

}  // namespace

// @gow2 002e3048  GOW1 cloth_spheres_build 0x11b5b8: the spheres from the level data (sphere_count of them, set by
// the caller), each radius the data's + the parameter block's grow for it; then the chains as GOW1
void cloth_spheres_build2(Cloth* c, const ClothParams* prm) {
    const ClothData* d = c->data.get();
    Model* model = c->model.get();
    const u32 grow = rel(prm->sphere_grow);
    const s32 n = c->sphere_count;
    s32 chains = 0;
    if (n > 0) {
        const auto* link = reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(d) + 0x20) + s32(d->pin_count);
        s32 last_joint = -1;
        Mat4 m{};
        for (s32 i = 0; i < n; ++i, link += 6) {
            ClothSphere& s = c->spheres[i];
            s32 joint = s32(link[4]);
            const f32 lx = std::bit_cast<f32>(u32(link[0])), ly = std::bit_cast<f32>(u32(link[1])),
                      lz = std::bit_cast<f32>(u32(link[2]));
            if (joint != last_joint) {
                m = cloth_joint_world(model, joint);
                joint = s32(link[4]);
            }
            s.local.w = 1.0f;
            s.local.x = lx;
            s.local.y = ly;
            s.local.z = lz;
            s.joint = joint;
            const f32 w = f32(m.m[15]) + std::fmaf(f32(m.m[11]), lz, std::fmaf(lx, f32(m.m[3]), f32(m.m[7]) * ly));
            const f32 x = f32(m.m[12]) + std::fmaf(f32(m.m[8]), lz, std::fmaf(lx, f32(m.m[0]), f32(m.m[4]) * ly));
            const f32 y = f32(m.m[13]) + std::fmaf(f32(m.m[9]), lz, std::fmaf(lx, f32(m.m[1]), f32(m.m[5]) * ly));
            const f32 z = f32(m.m[14]) + std::fmaf(f32(m.m[10]), lz, std::fmaf(lx, f32(m.m[2]), f32(m.m[6]) * ly));
            s.pos0.w = w;
            s.pos0.x = x;
            s.pos0.y = y;
            s.pos0.z = z;
            s.pos.w = w;
            s.pos.x = x;
            s.pos.y = y;
            s.pos.z = z;
            s.radius = std::bit_cast<f32>(u32(link[3])) + f32(*ptr<be<f32>>(grow + u32(i) * 4));
            s.grow = 1.0f;
            s.extra = u32(link[5]);
            last_joint = joint;
        }
        s32 i = 0;
        do {
            ClothSphere* s = &c->spheres[i];
            const Mat4 jm = cloth_joint_world(model, s->joint);
            const f32 scale = std::sqrt(std::fmaf(f32(jm.m[2]), f32(jm.m[2]),
                                                  std::fmaf(f32(jm.m[0]), f32(jm.m[0]), f32(jm.m[1]) * f32(jm.m[1]))));
            const s32 u = chains;
            cloth_chain_build(scale, &c->chains[u], s, i, n);
            const s32 count = c->chains[u].count;
            if (count > 3) {
                s32 v = u, off = 0, k = 2;
                for (;;) {
                    ++v;
                    const s32 a = i + off;
                    const s32 b = k + a;
                    off += k;
                    cloth_chain_build(scale, &c->chains[v], &c->spheres[a], a, b);
                    if (count <= off) break;
                    k = off + 2 > count ? 1 : 2;
                }
                c->chains[u].first = v + 1;
                c->chains[u].count = -1;
                chains = v;
            }
            i += count;
            ++chains;
        } while (i < n);
    }
    c->chain_count = chains;
}

// @gow2 002e35f4  GOW1 cloth_tweaks_changed 0x11bb34: the parameters copied in, the strand motions (one per placed
// point), the spheres rebuilt, and the wind limits (the block's, * 16)
void cloth_params_apply2(Cloth* c, const ClothParams* p) {
    c->mass_min = f32(p->mass_min);
    c->mass_max = f32(p->mass_max);
    c->damp = f32(p->damp);
    c->bounce = f32(p->bounce);
    c->sphere_scale = f32(p->sphere_scale);
    c->response_ground = f32(p->response_ground);
    c->response_air = f32(p->response_air);
    const u32 strands = rel(p->strand_motion);
    for (s32 i = 0; i < s32(c->placed); ++i) c->strand_motion[i] = f32(*ptr<be<f32>>(strands + u32(i) * 4));
    cloth_spheres_build2(c, p);
    c->wind_low.x = f32(p->wind[1]);
    c->wind_low.y = f32(p->wind[3]);
    c->wind_low.z = f32(p->wind[5]);
    reinterpret_cast<be<u32>&>(c->wind_low.w) = 0u;
    c->wind_high.x = f32(p->wind[0]);
    c->wind_high.y = f32(p->wind[2]);
    c->wind_high.z = f32(p->wind[4]);
    reinterpret_cast<be<u32>&>(c->wind_high.w) = 0u;
    for (Vec4* v : {&c->wind_low, &c->wind_high}) {
        v->x = f32(v->x) * 16.0f;
        v->y = f32(v->y) * 16.0f;
        v->z = f32(v->z) * 16.0f;
        v->w = f32(v->w) * 16.0f;
    }
}

// @gow2 002e376c  GOW1 cloth_construct 0x11d350: the same set-up with the parameter block (found by the data's
// +0x10 hash) in place of the tweak instance; the rest lengths last
void cloth_construct2(Cloth* c) {
    const ClothData* d = c->data.get();
    Model* model = c->model.get();
    c->flags = u32(d->flags) | 2;
    c->cols = s32(d->cols);
    c->subdiv = 1;
    c->_e10 = 1;
    c->rows = s32(d->rows);
    u8* base = reinterpret_cast<u8*>(c) + sizeof(Cloth);
    c->points = reinterpret_cast<ClothPoint*>(base);
    const s32 count = s32(c->cols) * s32(c->rows);
    c->count = count;
    c->rest = reinterpret_cast<Vec4*>(base + count * 0x20);
    c->point_flags = reinterpret_cast<be<u32>*>(base + count * 0x20 + count * 0x10);
    engine::model_reset_pose(model);
    const s32 pins = d->pin_count;
    c->pin_count = pins;
    c->base_joint = s32(d->base_joint);
    const auto* pin_joints = reinterpret_cast<const be<s32>*>(reinterpret_cast<const u8*>(d) + 0x20);
    for (s32 i = 0; i < pins; ++i) c->pins[i] = s32(pin_joints[i]) - s32(c->base_joint);
    const s32 parent = s16(model->joints.get()[s32(c->base_joint)].parent);
    c->parent_joint = parent;
    c->frame = cloth_joint_world(model, parent);
    for (s32 i = 0; i < 16; ++i) c->motion.m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
    const s32 npins = c->pin_count;
    be<u32>* flags = c->point_flags.get();
    for (s32 i = 0; i < count; ++i) flags[i] = 2;
    cloth_place(c, &model->local_joints.get()[s32(c->base_joint)]);
    c->sphere_count = s32(c->data->sphere_count);
    auto* prm = static_cast<const ClothParams*>(engine::find_named_hash2(u32(c->data->tweaks), nullptr));
    c->params = prm;
    cloth_params_apply2(c, prm);
    const s32 cols = c->cols;
    s32 pin_cols = 1;
    if (npins > 0) {
        s32 last_col = 0;
        for (s32 i = 0; i < npins; ++i) {
            const s32 p = c->pins[i];
            const s32 col = p - cols * (p / cols);
            if (last_col < col) last_col = col;
            flags[p] = u32(flags[p]) | 1;
        }
        pin_cols = last_col + 1;
    }
    c->_e20 = 0.85f;
    c->pin_cols = pin_cols;
    f32 area = 0.0f;
    be<f32>* p = pts(c);
    for (s32 i = 0; i < cols - 1; ++i) {
        const be<f32>* a = p + i * 8;
        const be<f32>* b = a + 8;
        const be<f32>* e = a + cols * 8;
        const f32 ez = f32(e[2]) - f32(a[2]), bx = f32(b[0]) - f32(a[0]), bz = f32(b[2]) - f32(a[2]);
        const f32 ex = f32(e[0]) - f32(a[0]), ey = f32(e[1]) - f32(a[1]), by = f32(b[1]) - f32(a[1]);
        const f32 nx = std::fmaf(bz, ex, -(bx * ez));
        const f32 ny = std::fmaf(by, ez, -(bz * ey));
        const f32 nz = std::fmaf(bx, ey, -(by * ex));
        area = area + std::sqrt(std::fmaf(nz, nz, std::fmaf(ny, ny, nx * nx)));
    }
    c->cell_area = area / f32(s32(cols - 1));
    cloth_subdivide_columns(c);
    cloth_rest_lengths(c);
}

// @gow2 002e3cf0  GOW1 cloth_follow_motion 0x11bc44: the owner's flag word is a halfword in GOW2, and the strand
// motion is read per point of the data's grid (row * bind_cols + col / 2: the columns were doubled)
void cloth_follow_motion2(Cloth* c) {
    Model* model = c->model.get();
    const s32 pins = c->pin_count;
    const u8* skel = model->skel.get();
    const u16 owner_flags = *reinterpret_cast<const be<u16>*>(reinterpret_cast<const u8*>(model->owner.get()) + 0xf0);
    f32 a = 1.0f, b = 1.0f;
    if ((owner_flags & 8) || (u32(c->flags) & 2)) {
        c->flags = u32(c->flags) & ~3u;
    } else {
        a = 1.0f - F(c->response_ground);
        b = 1.0f - F(c->response_air);
    }
    const Mat4 frame = c->frame;
    f32 m[16];
    for (s32 i = 0; i < 16; ++i) m[i] = c->motion.m[i];
    const s32 rows = c->rows, cols = c->cols, bind_cols = c->bind_cols;
    be<f32>* row = pts(c);
    const f32 am1 = a - 1.0f;
    for (s32 i = 0, strand = 0; i < rows; ++i, row += cols * 8, strand += bind_cols) {
        for (s32 j = 0; j < cols; ++j) {
            be<f32>* p = row + j * 8;
            be<f32>* q = p + 4;
            const f32 y = p[1], x = p[0], z = p[2];
            const f32 qy = q[1], qx = q[0], qz = q[2];
            const f32 ny = m[13] + std::fmaf(m[9], z, std::fmaf(m[1], x, m[5] * y));
            const f32 nx = m[12] + std::fmaf(m[8], z, std::fmaf(m[0], x, m[4] * y));
            const f32 nz = m[14] + std::fmaf(m[10], z, std::fmaf(m[2], x, m[6] * y));
            const f32 qnz = m[14] + std::fmaf(m[10], qz, std::fmaf(m[2], qx, m[6] * qy));
            const f32 qny = m[13] + std::fmaf(m[9], qz, std::fmaf(m[1], qx, m[5] * qy));
            const f32 qnx = m[12] + std::fmaf(m[8], qz, std::fmaf(m[0], qx, m[4] * qy));
            const f32 dy = ny - y, dx = nx - x, dz = nz - z;
            const f32 dqx = qnx - qx, dqy = qny - qy, dqz = qnz - qz;
            p[3] = 1.0f;
            q[3] = 1.0f;
            if (len3(dx, dy, dz) > 4.0f) {
                p[2] = z + dz;
                p[1] = y + dy;
                p[0] = x + dx;
                q[0] = qx + dqx;
                q[1] = qy + dqy;
                q[2] = qz + dqz;
            } else {
                const f32 w = std::fmaf(am1, F(c->strand_motion[strand + (j >> 1)]), 1.0f);
                p[2] = std::fmaf(w, dz, z);
                p[1] = std::fmaf(b, dy, y);
                p[0] = std::fmaf(w, dx, x);
                q[1] = std::fmaf(b, dqy, qy);
                q[0] = std::fmaf(w, dqx, qx);
                q[2] = std::fmaf(w, dqz, qz);
            }
        }
    }
    const auto* pin_joints = reinterpret_cast<const be<s32>*>(reinterpret_cast<const u8*>(c->data.get()) + 0x20);
    for (s32 k = 0; k < pins; ++k) {
        const auto* v = reinterpret_cast<const be<f32>*>(skel + 0x60 + s32(pin_joints[k]) * 64);
        f32 out[4];
        xform_yxzw(out, frame, v[0], v[1], v[2], v[3]);
        c->pin_pos[k].x = out[0];
        c->pin_pos[k].y = out[1];
        c->pin_pos[k].z = out[2];
        c->pin_pos[k].w = out[3];
    }
}

// @gow2 002e710c  GOW1 cloth_step 0x11ef94: the free points also take the wind (its x, z and w over 1 / 3600, its y
// with the gravity), and the mass falls by (mass_max - mass_min) / (cols - 1) per column, summed as it goes
void cloth_step2(Cloth* c, Vec4 wind) {
    const f32 wx = wind.x, wy = wind.y, wz = wind.z, ww = wind.w;
    ClothPoint* points = c->points.get();
    for (u32 k = 0; k != u32(s32(c->pin_count)); ++k) {
        const Vec4 t = c->pin_pos[k];
        ClothPoint& p = points[s32(c->pins[k])];
        p.pos = t;
        p.prev = t;
    }
    const s32 cols = c->cols;
    const be<u32>* flags = c->point_flags.get();
    if (cols != 0) {
        const s32 rows = c->rows;
        const f32 step = 1.0f / (f32(u32(cols)) - 1.0f);
        const f32 mmax = c->mass_max, range = mmax - F(c->mass_min), damp = c->damp;
        be<f32>* row = reinterpret_cast<be<f32>*>(points);
        for (s32 r = 0; r != rows; ++r, row += cols * 8, flags += cols) {
            f32 t = 0.0f;
            for (u32 col = 0;;) {
                if (!(u32(flags[col]) & 1)) {
                    be<f32>* p = row + col * 8;
                    const f32 w = p[3], z = p[2], y = p[1], x = p[0];
                    const f32 old_x = p[0];
                    const f32 vy = damp * (y - f32(p[5])), vz = damp * (z - f32(p[6]));
                    const f32 vw = damp * (w - f32(p[7])), vx = damp * (x - f32(p[4]));
                    const f32 mass = mmax - t * range;
                    const f32 ay = std::fmaf(mass, kHalfGravity, wy);
                    p[2] = std::fmaf(wz, kDt2, vz) + z;
                    p[3] = std::fmaf(ww, kDt2, vw) + w;
                    p[0] = x + std::fmaf(wx, kDt2, vx);
                    p[1] = std::fmaf(ay, kDt2, vy) + y;
                    p[7] = w;
                    p[4] = old_x;
                    p[5] = y;
                    p[6] = z;
                }
                if (++col == u32(cols)) break;
                t = t + step;
            }
        }
    }
    f32 prev = -1.0f;
    for (s32 i = 0;;) {
        const f32 e = cloth_constrain(c);
        const bool last = i == 5;
        ++i;
        if (!(e > 0.1f)) break;
        const f32 d = std::fabs(prev - e);
        prev = e;
        if (!(d > 0.005f)) break;
        if (last) break;
    }
    if (u32(c->flags) & 8) cloth_collide_chains(c, points);
    else cloth_collide_spheres(c, points);
}

// @gow2 002e7450  GOW1 cloth_frame 0x11f2d4: also the wind at the parent joint (sources of type 1), limited per
// axis, for the step
void cloth_frame2(Cloth* c) {
    Model* model = c->model.get();
    const Mat4 w = cloth_joint_world(model, c->parent_joint);
    Mat4 inv, motion;
    render::mat4_inverse_affine(&inv, &c->frame);
    render::mat4_mul(&motion, &inv, &w);
    c->motion = motion;
    c->frame = w;
    Vec4 at;
    at.x = f32(w.m[12]);
    at.y = f32(w.m[13]);
    at.z = f32(w.m[14]);
    at.w = f32(w.m[15]);
    Vec4 wind, limited;
    wind_at2(1, at, &wind);
    wind_limit2(&limited, wind, c->wind_low, c->wind_high);
    wind = limited;
    cloth_follow_motion2(c);
    cloth_spheres_update(c);
    cloth_step2(c, wind);
    cloth_write_joints(c, &c->model.get()->local_joints.get()[s32(c->base_joint)]);
}

// ---- the class-4 object (GOW2's: type state +0x50, run +0x3c, reset +0x40, release +0x48, data +0x54 / +0x5c)

// @gow2 002e23cc @gow2 003b45f8  GOW1 scr_cloth_release 0x119918 (also SCR_CameraSway's release, same code)
void scr_cloth_release2(u8* o) {
    mem::free(ptr<void>(u32(fld<be<u32>>(o, 0x50))));
    fld<be<u32>>(o, 0x50) = 0u;
}
namespace {
// @gow2 002e3c18  GOW1 scr_cloth_reset 0x11d884
void scr_cloth_reset2(u8* o) { cloth_construct2(ptr<Cloth>(u32(fld<be<u32>>(o, 0x50)))); }
// @gow2 002e7870  GOW1 scr_cloth_run 0x11f588
void scr_cloth_run2(u8* o) {
    if (u32(g_008223e4) != 0) return;
    cloth_frame2(ptr<Cloth>(u32(fld<be<u32>>(o, 0x50))));
}
}  // namespace

// @gow2 002e3c20  GOW1 scr_cloth_first_run 0x11d88c (SCR_cloth): the cloth made for twice the data's rows and
// columns (0xf34 + 0x34 bytes per point), on the owner's model
void scr_cloth_first_run2(engine::C4Obj* obj) {
    u8* o = reinterpret_cast<u8*>(obj);
    const u32 data = u32(fld<be<u32>>(o, 0x54)) + u32(fld<be<u32>>(o, 0x5c));
    const auto* d = ptr<const ClothData>(data);
    Model* model = ptr<Model>(u32(*ptr<be<u32>>(u32(fld<be<u32>>(o, 0x18)) + 0xfc)));
    const s32 n = s32(d->rows) * 2 * (s32(d->cols) * 2);
    mem::Heap* heap = mem::heap_current();
    const u32 size = (u32(n) * 0x20 + u32(n) * 0x10 + (u32(n) * 4 + 0xf34)) & ~3u;
    auto* c = static_cast<Cloth*>(mem::heap_alloc(heap, size, 0x10));
    c->model = model;
    c->data = d;
    cloth_construct2(c);
    fld<bfn<void(u8*)>>(o, 0x3c) = scr_cloth_run2;
    fld<be<u32>>(o, 0x50) = addr_of(c);
    fld<bfn<void(u8*)>>(o, 0x40) = scr_cloth_reset2;
    fld<bfn<void(u8*)>>(o, 0x48) = scr_cloth_release2;
}

}  // namespace gowc::game
