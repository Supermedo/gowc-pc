// SuperMedo God of War Collection PC - decompiled GOW1: SCR_cloth (see cloth.h), 0x1191b0-0x11f5a0. The code GOW2
// shares moved to src/engine/game/cloth.cpp: cloth_rest_lengths 0x1191b0, cloth_place 0x11ce28,
// cloth_chain_build 0x1195c0, cloth_subdivide_columns 0x11a14c, cloth_link 0x37cf28, cloth_spheres_update 0x11c0a4,
// cloth_constrain 0x11d95c, cloth_collide_spheres 0x1194c4, cloth_triangle_push 0x11aa08, cloth_cell_push 0x11aff0,
// cloth_collide_chains 0x11e4dc, cloth_write_joints 0x11c68c.
#include "gow1/game/cloth.h"

#include <bit>
#include <cmath>
#include <cstring>

#include "gow1/engine/c4_object.h"
#include "gow1/engine/model_obj.h"
#include "gow1/mem/heap.h"
#include "gow1/render/view.h"
#include "gow1/vfs/tweak_template.h"

extern "C" {
extern gowc::be<gowc::u32> g_00563760;                      // set when a Cloth instance is made
extern gowc::bep<gowc::vfs::TweakTemplate> g_00563764;      // the Cloth template
extern gowc::be<gowc::u32> g_006a2508;                      // the scratch area's user
extern gowc::be<gowc::u32> g_006d03ec;                      // set: the cloths do not run
}

namespace gowc::game {
void cloth_template_init();   // game_templates.cpp 0x11a490
}

namespace gowc::game {

using engine::Mat4;
using engine::Model;
using engine::Vec4;

namespace {

// |(dx, dy, dz)| the way the PS3 code sums: dy*dy first, then dx, then dz
f32 len3(f32 dx, f32 dy, f32 dz) { return std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy))); }

be<f32>* pts(Cloth* c) { return reinterpret_cast<be<f32>*>(c->points.get()); }

Mat4 joint_world(Model* m, s32 joint) { return cloth_joint_world(m, joint); }

}  // namespace

// (0x1191b0 cloth_rest_lengths, 0x11ce28 cloth_place, 0x1195c0 cloth_chain_build: src/engine/game/cloth.cpp)

// @gow1 0011b5b8  the spheres from the level data (placed by their joints' world matrices), then their
// chains: per run of spheres on one joint a bounding chain; runs of more than three split into chains of two
void cloth_spheres_build(Cloth* c) {
    const ClothData* d = c->data.get();
    Model* model = c->model.get();
    const s32 n = d->sphere_count;
    s32 chains = 0;
    c->sphere_count = n;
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
                m = joint_world(model, joint);
                joint = s32(link[4]);
            }
            s.local.w = 1.0f;
            s.local.x = lx;
            s.local.y = ly;
            s.local.z = lz;
            s.joint = joint;
            const u32 radius = link[3];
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
            s.radius = std::bit_cast<f32>(radius);
            s.grow = 1.0f;
            s.extra = u32(link[5]);
            last_joint = joint;
        }
        s32 i = 0;
        do {
            ClothSphere* s = &c->spheres[i];
            const Mat4 jm = joint_world(model, s->joint);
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
                i += count;
            } else {
                i += count;
            }
            ++chains;
        } while (i < n);
    }
    c->chain_count = chains;
}

// @gow1 0011bb34  the tweaks copied in (the strand motions per row); a changed sphere radius is written back
// into the level data and the spheres rebuilt
void cloth_tweaks_changed(Cloth* c, vfs::TemplateInstance* inst) {
    auto* t = reinterpret_cast<const be<u32>*>(inst);
    auto* w = reinterpret_cast<be<u32>*>(c);
    w[0x68 / 4] = u32(t[0x14 / 4]);
    w[0x6c / 4] = u32(t[0x18 / 4]);
    w[0x58 / 4] = u32(t[0x1c / 4]);
    w[0x5c / 4] = u32(t[0x20 / 4]);
    w[0x60 / 4] = u32(t[0x28 / 4]);
    w[0x64 / 4] = u32(t[0x2c / 4]);
    w[0xe24 / 4] = u32(t[0x24 / 4]);
    c->render_grid = u32(t[0x154 / 4]);
    c->render_spheres = u32(t[0x158 / 4]);
    c->reset = u32(t[0x150 / 4]);
    c->show_collisions = u32(t[0x15c / 4]);
    for (s32 i = 0; i < s32(c->rows); ++i) w[0xe30 / 4 + i] = u32(t[0x30 / 4 + i]);
    if (s32(c->sphere_count) < 1) return;
    bool changed = false;
    const auto* radii = reinterpret_cast<const be<f32>*>(reinterpret_cast<const u8*>(inst) + 0xf0);
    for (s32 i = 0; i < s32(c->sphere_count); ++i) {
        const f32 r = radii[i];
        auto* d = const_cast<u8*>(reinterpret_cast<const u8*>(c->data.get()));
        auto* link = reinterpret_cast<be<f32>*>(d + 0x20 + s32(c->data->pin_count) * 4 + i * 0x18);
        if (f32(link[3]) != r) {
            changed = true;
            link[3] = r;
        }
    }
    if (changed) cloth_spheres_build(c);
}

// (0x11a14c cloth_subdivide_columns: src/engine/game/cloth.cpp)

// @gow1 0011d350  the cloth set up from its data: the grid at the joints' bind pose under the parent
// joint's world matrix, the pins, the spheres, the first row's mean cell area, the columns doubled, the rest
// lengths, and its "Cloth" tweak instance (a new one takes the data's sphere radii)
void cloth_construct(Cloth* c) {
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
    c->frame = joint_world(model, parent);
    for (s32 i = 0; i < 16; ++i) c->motion.m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
    const s32 npins = c->pin_count;
    be<u32>* flags = c->point_flags.get();
    for (s32 i = 0; i < count; ++i) flags[i] = 2;
    cloth_place(c, &model->local_joints.get()[s32(c->base_joint)]);
    cloth_spheres_build(c);
    const s32 cols = c->cols;
    s32 last_col = 0;
    for (s32 i = 0; i < npins; ++i) {
        const s32 p = c->pins[i];
        const s32 col = p - cols * (p / cols);
        if (last_col < col) last_col = col;
        flags[p] = u32(flags[p]) | 1;
    }
    c->pin_cols = npins > 0 ? last_col + 1 : 1;
    c->_e20 = 0.85f;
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
    g_00563760 = 0;
    const u32 name = d->tweaks;
    if (!g_00563764) cloth_template_init();
    vfs::TemplateInstance* inst = vfs::template_instance(g_00563764.get(), u16(name), true);
    c->tweaks = inst;
    *reinterpret_cast<bep<Cloth>*>(reinterpret_cast<u8*>(inst) + 0x160) = c;
    if (u32(g_00563760) && s32(c->sphere_count) > 0) {
        auto* radii = reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(inst) + 0xf0);
        for (s32 i = 0; i < s32(c->sphere_count); ++i) {
            const ClothData* dd = c->data.get();
            radii[i] = u32(reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(dd) + 0x20 +
                                                            s32(dd->pin_count) * 4 + i * 0x18)[3]);
        }
    }
    cloth_tweaks_changed(c, inst);
}

// ---- the frame

namespace {

f32 F(const be<f32>& v) { return v; }

const f32 kGravity = std::bit_cast<f32>(0xc31ccccdu);   // -156.8
const f32 kDt2 = std::bit_cast<f32>(0x3991a2b5u);       // 1 / 3600

// v * m as a row vector, summed the way the PS3 code does: y first, then x, z and w
void xform_yxzw(f32 out[4], const Mat4& m, f32 x, f32 y, f32 z, f32 w) {
    for (s32 j = 0; j < 4; ++j)
        out[j] = std::fmaf(w, F(m.m[12 + j]), std::fmaf(z, F(m.m[8 + j]), std::fmaf(x, F(m.m[j]), y * F(m.m[4 + j]))));
}

}  // namespace

// (0x37cf28 cloth_link: src/engine/game/cloth.cpp)

// @gow1 0011bc44  the points carried along by the parent joint's motion since the last frame: per row by its
// strand motion (x and z; y by the air response), fully when the owner's flag 3 is set or on the first
// frame, all the way when a point would move more than 4; then the pins' targets from the bind pose
void cloth_follow_motion(Cloth* c) {
    Model* model = c->model.get();
    const s32 pins = c->pin_count;
    const u8* skel = model->skel.get();
    const u32 owner_flags = *reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(model->owner.get()) + 0xf0);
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
    const s32 rows = c->rows, cols = c->cols;
    be<f32>* row = pts(c);
    if (rows > 0) {
        const f32 am1 = a - 1.0f;
        for (s32 i = 0; i < rows; ++i, row += cols * 8) {
            const f32 w = std::fmaf(am1, F(c->strand_motion[i]), 1.0f);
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
                    p[2] = std::fmaf(w, dz, z);
                    p[1] = std::fmaf(b, dy, y);
                    p[0] = std::fmaf(w, dx, x);
                    q[1] = std::fmaf(b, dqy, qy);
                    q[0] = std::fmaf(w, dqx, qx);
                    q[2] = std::fmaf(w, dqz, qz);
                }
            }
        }
    }
    const auto* pin_joints = reinterpret_cast<const be<s32>*>(reinterpret_cast<const u8*>(c->data.get()) + 0x20);
    for (s32 k = 0; k < pins; ++k) {
        // the pinned joint's bind pose position (row 3 of the skeleton's bind matrix)
        const auto* v = reinterpret_cast<const be<f32>*>(skel + 0x60 + s32(pin_joints[k]) * 64);
        f32 out[4];
        xform_yxzw(out, frame, v[0], v[1], v[2], v[3]);
        c->pin_pos[k].x = out[0];
        c->pin_pos[k].y = out[1];
        c->pin_pos[k].z = out[2];
        c->pin_pos[k].w = out[3];
    }
}

// (0x11c0a4 cloth_spheres_update, 0x11d95c cloth_constrain, 0x1194c4 cloth_collide_spheres, 0x11aa08
// cloth_triangle_push, 0x11aff0 cloth_cell_push, 0x11e4dc cloth_collide_chains: src/engine/game/cloth.cpp)

// @gow1 0011ef94  one step: the pins set, the free points moved on by their damped velocity and gravity
// (heavier toward the first column), up to six link passes (until the stretch is small or settles), then the
// collisions (the sphere chains with flag 3, else the spheres)
void cloth_step(Cloth* c) {
    ClothPoint* points = c->points.get();
    for (s32 k = 0; k < s32(c->pin_count); ++k) {
        const Vec4 t = c->pin_pos[k];
        ClothPoint& p = points[s32(c->pins[k])];
        p.pos = t;
        p.prev = t;
    }
    const s32 cols = c->cols, rows = c->rows;
    const f32 damp = c->damp, mmin = c->mass_min, mmax = c->mass_max;
    const f32 cm1 = f32(u32(cols)) - 1.0f;
    const be<u32>* flags = c->point_flags.get();
    be<f32>* row = reinterpret_cast<be<f32>*>(points);
    for (s32 r = 0; r != rows; ++r, row += cols * 8, flags += cols) {
        if (cols == 0) continue;
        for (u32 col = 0; col < u32(cols); ++col) {
            if (u32(flags[col]) & 1) continue;
            be<f32>* p = row + col * 8;
            const f32 y = p[1], py = p[5], z = p[2], w = p[3], x = p[0], pz = p[6], px = p[4], pw = p[7];
            const f32 vy = damp * (y - py);
            const f32 nz = std::fmaf(damp, z - pz, 0.0f) + z;
            const f32 nx = x + std::fmaf(damp, x - px, 0.0f);
            const f32 mass = mmax - (mmax - mmin) * (f32(col) / cm1);
            const f32 nw = std::fmaf(damp, w - pw, 0.0f) + w;
            p[2] = nz;
            p[0] = nx;
            p[3] = nw;
            p[1] = std::fmaf(mass * kGravity * kDt2, 0.5f, vy) + y;
            p[7] = w;
            p[4] = x;
            p[5] = y;
            p[6] = z;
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

// (0x11c68c cloth_write_joints: src/engine/game/cloth.cpp)

// @gow1 0011f2d4  the cloth's frame: the parent joint's motion since the last frame, the points carried
// along, the spheres placed, one step, and the joints written
void cloth_frame(Cloth* c) {
    Model* model = c->model.get();
    const Mat4 w = joint_world(model, c->parent_joint);
    Mat4 inv, motion;
    render::mat4_inverse_affine(&inv, &c->frame);
    render::mat4_mul(&motion, &inv, &w);
    c->motion = motion;
    c->frame = w;
    cloth_follow_motion(c);
    cloth_spheres_update(c);
    cloth_step(c);
    cloth_write_joints(c, &c->model.get()->local_joints.get()[s32(c->base_joint)]);
}

// ---- the class-4 object

namespace {
// @gow1 00119918  the release: the cloth freed
void scr_cloth_release(engine::C4Obj* o) {
    mem::free(o->type_state.get());
    o->type_state = nullptr;
}
// @gow1 0011d884  the reset: set up again
void scr_cloth_reset(engine::C4Obj* o) { cloth_construct(static_cast<Cloth*>(o->type_state.get())); }
// @gow1 0011f588  the run: the cloth's frame (unless the cloths are held)
void scr_cloth_run(engine::C4Obj* o) {
    if (u32(g_006d03ec) != 0) return;
    cloth_frame(static_cast<Cloth*>(o->type_state.get()));
}
}  // namespace

// @gow1 0011d88c  SCR_cloth's first run: the cloth made for twice the data's rows and columns, on the owner's
// model
void scr_cloth_first_run(engine::C4Obj* o) {
    const auto* d = reinterpret_cast<const ClothData*>(o->data.get() + u32(o->data_offset));
    Model* model = *reinterpret_cast<bep<Model>*>(reinterpret_cast<u8*>(o->owner.get()) + 0xfc);
    const s32 rows = d->rows, cols = d->cols;
    auto* c = static_cast<Cloth*>(mem::heap_alloc(mem::heap_current(), u32(cols * 2 * rows * 2 * 0x34 + 0xf04), 0x10));
    c->model = model;
    c->data = d;
    cloth_construct(c);
    o->run = scr_cloth_run;
    o->type_state = c;
    o->reset = scr_cloth_reset;
    o->release = scr_cloth_release;
}

}  // namespace gowc::game