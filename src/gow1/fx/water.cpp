// SuperMedo God of War Collection PC - decompiled GOW1: SCR_Water (code unit 0x9aa50..0x9db08 and the
// script type's entry points at 0x359fac / 0x35a1dc / 0x35a238).
//
// The script's words (swapped by game_water_setup 0x359ca4, effects_misc.cpp):
//   +0x00 width, +0x04 depth, +0x08 grid spacing (in 1/16 units), +0x0c 1: a round pool (corners masked),
//   +0x10 the material name ("MAT_<name>"), +0x28 nonzero: the passes count down instead of up,
//   +0x2c / +0x30 the rain drops' x / z offset, +0x34 / +0x38 their x / z range, +0x3c drops per second,
//   +0x40 a drop's strength.
// The surface is a cols x rows height grid (two copies: this step's and the last) simulated with the
// discrete wave equation. Everything near the camera is drawn as class 28 VU batches: kind 0 holds the
// vertex positions (height in word 1, word 3 = 0x8000 hides a vertex), kind 3 the sphere-map coordinates
// of the camera ray reflected in the surface normal. A material with two passes gets a second batch.
#include "gow1/fx/water.h"

#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <limits>

#include "gow1/engine/c13_part.h"
#include "gow1/engine/collision.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/heap_array.h"
#include "gow1/engine/instance.h"
#include "gow1/engine/model.h"
#include "gow1/engine/object.h"
#include "gow1/engine/util_rng.h"
#include "gow1/magic/magic.h"
#include "gow1/mem/heap.h"
#include "gow1/render/vu_batch.h"
#include "gow1/engine/coll_query.h"
#include "gow1/engine/pc_frames.h"

extern "C" {
extern gowc::be<gowc::u32> g_hero_cam;            // the hero camera (hero_camera.cpp): +8 its node
extern gowc::be<gowc::u32> g_006a2508;            // the class being updated
extern gowc::bep<void> g_00563984;                // the collision world
extern gowc::u8 g_0053afa4;                       // nonzero: the vertex pass uses reciprocal square roots
}

namespace gowc::fx {

using engine::C4Obj;
using engine::HeapArray;
using engine::Vec4;
using magic::fld;

namespace {

// the definition class 28 makes a batch from (0x38 bytes, as stencil_volume.cpp's)
struct WaterBatchDef {
    engine::ObjDef def;      // 0x00 id 0x1c, +8 0x49 (sub), +0xc 0x52
    be<u32> head_field;      // 0x10 0x54
    HeapArray class8;        // 0x14 one entry: the material
    be<u32> _2c;             // 0x2c 0x20
    be<s32> block_qwords;    // 0x30 cols * 2 * rows_per_record
    be<s32> records;         // 0x34 (rows - 2) / rows_per_record + 1
};
GOWC_SIZE(WaterBatchDef, 0x38);

}  // namespace

// the script type's state (0x3c bytes)
struct Water {
    bep<const u8> def;           // 0x00 the script's words
    bep<engine::Instance> owner; // 0x04 the object's owner
    bep<C4Obj> obj;              // 0x08
    be<f32> spacing;             // 0x0c def +8
    be<s32> cols;                // 0x10 width / spacing + 1
    be<s32> rows;                // 0x14 depth / spacing + 1
    bep<be<f32>> grid;           // 0x18 the heights being built (row 0 of the first copy)
    bep<be<f32>> last;           // 0x1c the previous heights (row 0 of the second copy)
    bep<be<f32>> buf;            // 0x20 both copies, each with a spare row above and below
    be<f32> drops;               // 0x24 rain drops owed (fraction carried to the next frame)
    bep<u8> batch;               // 0x28 the class 28 batch
    bep<WaterBatchDef> batch_def;    // 0x2c
    bep<u8> batch2;              // 0x30 the second pass's batch (null with a one-pass material)
    bep<WaterBatchDef> batch2_def;   // 0x34
    be<s32> rows_per_record;     // 0x38 grid rows (two vertices per column) in one 244-qword record
};
GOWC_SIZE(Water, 0x3c);

namespace {

const be<f32>& def_f(const Water* s, u32 off) { return *reinterpret_cast<const be<f32>*>(s->def.get() + off); }
const be<s32>& def_i(const Water* s, u32 off) { return *reinterpret_cast<const be<s32>*>(s->def.get() + off); }

// fctiwz: truncation, saturating (NaN gives the most negative value)
s32 ftoi(f32 v) {
    if (!(v == v)) return std::numeric_limits<s32>::min();
    if (v >= 2147483647.0f) return std::numeric_limits<s32>::max();
    if (v <= -2147483648.0f) return std::numeric_limits<s32>::min();
    return s32(v);
}

engine::ObjClass* class_of(u8* o) {
    return g_006cffd0[u16(*reinterpret_cast<be<u16>*>(o + 2))].get();
}
bool obj_active(u8* o) { return u16(*reinterpret_cast<be<u16>*>(o + 4)) & 4; }
render::VuBatch* vb(u8* b) { return reinterpret_cast<render::VuBatch*>(b); }

// the world position of a node (its world matrix's row 3 when it follows a joint, else its local one)
const be<f32>* node_position(engine::WorldNode* n) {
    if (s16(n->joint) == engine::kJointNone) return &n->local.m[12];
    if (u64(n->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(n, engine::g_xform_stamp);
    return &n->world.m[12];
}

// the slot vu_batch_data writes for this frame: 1 while the arena still measures chain 1
s32 write_slot(u8* b) { return vb(b)->single == 0 ? 1 : 0; }

}  // namespace

// @gow1 0009aa50  the hero camera's node (null before there is one)
engine::WorldNode* water_camera() {
    const u32 cam = u32(g_hero_cam);
    if (!cam) return nullptr;
    return ptr<engine::WorldNode>(u32(*ptr<be<u32>>(cam + 8)));
}

// @gow1 0009aa74  one step of the wave equation: each inner height from its four neighbours in the last
// step and its own height two steps back (which it replaces), damped by 0.99. The step is twice the frame
// time, at most 1/30 s. (PC: the frame time passed in, water_run's 60 Hz step at an unlocked frame rate)
void water_step(Water* s, f32 dt) {
    f32 t2;
    if (!(dt > 0.0f)) t2 = 0.0f + 0.0f;
    else if (dt >= 0.0166667f) t2 = 0.0333333f;
    else t2 = dt + dt;
    const f32 c = t2 / f32(s->spacing);
    const f32 c2 = c * c;
    const f32 self = std::fma(c2, -4.0f, 2.0f);
    const s32 rows = s->rows, cols = s->cols;
    if (rows <= 2) return;
    for (s32 j = 1; j < rows - 1; ++j) {
        if (cols - 1 <= 1) continue;
        be<f32>* a = s->grid.get() + j * cols;
        const be<f32>* b = s->last.get() + j * cols;
        for (s32 i = 1; i < cols - 1; ++i) {
            f32 sum = f32(b[i - cols]) + f32(b[i + cols]);
            sum = sum + f32(b[i - 1]);
            sum = sum + f32(b[i + 1]);
            f32 v = std::fma(c2, sum, self * f32(b[i]));
            v = v - f32(a[i]);
            a[i] = v * 0.99f;
        }
    }
}

// @gow1 0009abc0  the two height grids swap
void water_swap(Water* s) {
    const u32 g = addr_of(s->grid.get());
    s->grid = s->last.get();
    s->last = ptr<be<f32>>(g);
}

// @gow1 0009ac38  the surface's origin: the owner's joint (the object's +0x46) when it has a model, else
// the owner's position
void water_position(Vec4* out, Water* s) {
    u8* owner = reinterpret_cast<u8*>(s->owner.get());
    const u32 model = u32(fld<be<u32>>(owner, 0xfc));
    if (model) {
        engine::Mat4 m;
        engine::model_joint_world(&m, ptr<engine::Model>(model), u16(s->obj->_46));
        out->x = m.m[12], out->y = m.m[13], out->z = m.m[14], out->w = m.m[15];
        return;
    }
    const auto* p = &fld<be<f32>>(owner, 0x50);
    out->x = p[0], out->y = p[1], out->z = p[2], out->w = p[3];
}

// @gow1 0009ace8  a disturbance of strength `amount` at world point `p`, spread bilinearly over the four
// heights around it (not on the grid's border)
void water_splash(Water* s, f32 amount, Vec4 p) {
    const f32 px = p.x, pz = p.z;
    Vec4 o;
    water_position(&o, s);
    const f32 cell = f32(s->spacing) * 16.0f;
    const s32 cols = s->cols, rows = s->rows;
    const f32 fx = (px - f32(o.x)) / cell;
    const s32 ix = ftoi(fx);
    if (!(ix > 0) || !(cols - 2 > ix)) return;
    const f32 fz = (pz - f32(o.z)) / cell;
    const s32 iz = ftoi(fz);
    if (!(iz > 0) || !(rows - 2 > iz)) return;
    const f32 ax = fx - f32(ix), az = fz - f32(iz);
    be<f32>* g = s->grid.get();
    be<f32>* p0 = g + (cols * iz + ix);
    be<f32>* p1 = g + (cols * (iz + 1) + ix);
    const f32 bz = 1.0f - az, bx = 1.0f - ax;
    p0[0] = std::fma(bx * bz, amount, f32(p0[0]));
    p0[1] = std::fma(amount, ax * bz, f32(p0[1]));
    p1[0] = std::fma(amount, az * bx, f32(p1[0]));
    p1[1] = std::fma(amount, ax * az, f32(p1[1]));
}

// @gow1 0009ae7c  the sphere query's report: an object under the surface (by less than its +0x11c height)
// splashes in proportion to its speed (its own velocity, or the movement of the matrix its slot 11 gives,
// whichever is faster; full strength 0.3 at 96 units a second)
s32 water_report() {
    auto* in = static_cast<u8*>(engine::g_coll_hit.instance.get());
    u32 h = 0;
    if (auto* ring = ptr<engine::DList>(u32(fld<be<u32>>(in, 0xf4)))) {
        for (engine::DList* n = ring->next.get(); n != ring; n = n->next.get()) {
            const u32 v = addr_of(n->value.get());
            if ((v & 0xe0000000) == 0) { h = v; break; }
        }
    }
    auto* obj = static_cast<u8*>(magic::handle_obj(h));
    if (!obj) return 0;
    Water* s = ptr<Water>(u32(engine::g_coll_query._10[4]));
    Vec4 pos;
    water_position(&pos, s);
    const auto* at = &fld<be<f32>>(ptr<u8>(u32(fld<be<u32>>(obj, 4))), 0x50);
    const f32 x = at[0], y = at[1], z = at[2], w = at[3];
    const f32 depth = f32(pos.y) - y;
    if (!(depth > 0.0f)) return 0;
    if (!(f32(fld<be<f32>>(obj, 0x11c)) > depth)) return 0;
    const f32 vy = fld<be<f32>>(obj, 0xdc), vx = fld<be<f32>>(obj, 0xd8), vz = fld<be<f32>>(obj, 0xe0);
    f32 speed = std::sqrt(std::fma(vz, vz, std::fma(vx, vx, vy * vy)));
    u8* r = engine::vcall<u8*>(obj, 11);
    f32 moved = 0.0f;
    if (r) {
        const f32 my = fld<be<f32>>(r, 0x7c), mx = fld<be<f32>>(r, 0x78), mz = fld<be<f32>>(r, 0x80);
        moved = std::sqrt(std::fma(mz, mz, std::fma(mx, mx, my * my))) / f32(g_0052b750);
    }
    if (moved > speed) speed = moved;
    f32 amount = speed / 96.0f;
    if (!(amount > 0.0f)) amount = 0.0f * 0.3f;
    else if (amount < 1.0f) amount = amount * 0.3f;
    else amount = 0.3f;
    water_splash(s, amount, Vec4{x, y, z, w});
    return 0;
}

// @gow1 0009b138  the batches leave the draw (while they are active)
void water_leave(Water* s) {
    u8* b = s->batch.get();
    if (obj_active(b)) {
        engine::ObjClass* c = class_of(b);
        c->vt->deactivate(c, reinterpret_cast<engine::ObjHdr*>(b));
    }
    if (u8* b2 = s->batch2.get()) {
        if (obj_active(b2)) {
            engine::ObjClass* c = class_of(b2);
            c->vt->deactivate(c, reinterpret_cast<engine::ObjHdr*>(b2));
        }
    }
}

// @gow1 0009b21c  the object's leave callback
void water_obj_leave(C4Obj* o) { water_leave(static_cast<Water*>(o->type_state.get())); }

// @gow1 0009b224  a batch's fixed data: every vertex hidden and its texture words cleared, then per grid
// row pair (j-1, j) and column the two vertices' positions (x, 0, z) in 1/16 units and their (u, v) over
// 0..4096; column 0 stays hidden, and in a round pool so do the vertices outside the inscribed circle
void water_batch_init(Water* s, u8* b) {
    const s32 rows = s->rows;
    const s32 row_qwords = s32(s->cols) * 2;
    const render::VuBatchInfo* info = vb(b)->info.get();
    const s32 qwords = info->block_qwords;
    const s32 records = *reinterpret_cast<const be<s32>*>(reinterpret_cast<const u8*>(info) + 0x34);
    for (s32 slot = 0; slot < 2; ++slot) {
        for (s32 rec = 0; rec < records; ++rec) {
            be<u32>* p0 = render::vu_batch_data(vb(b), 0, 0, rec, slot);
            be<u32>* p3 = render::vu_batch_data(vb(b), 3, 0, rec, slot);
            for (s32 q = 0; q < qwords; ++q) {
                p0[q * 4 + 3] = 0x8000;
                p3[q * 4 + 3] = 0;
                p3[q * 4 + 0] = 0;
                p3[q * 4 + 1] = 0;
                p3[q * 4 + 2] = 0;
            }
        }
    }
    const s32 cols = s->cols;
    const f32 cell = f32(s->spacing) * 16.0f;
    if (!(rows - 1 > 0)) return;
    const f32 last_row = f32(rows - 1);
    for (s32 j = 1; j != rows; ++j) {
        const f32 fj = f32(j), fj1 = f32(j - 1);
        const s32 v1 = ftoi(fj * 4096.0f / last_row);
        const s32 z0 = ftoi(cell * fj1 * 16.0f);
        const s32 z1 = ftoi(cell * fj * 16.0f);
        const s32 v0 = ftoi(fj1 * 4096.0f / last_row);
        for (s32 slot = 0; slot != 2; ++slot) {
            const s32 rpr = s->rows_per_record;
            const s32 rec = (j - 1) / rpr;
            const s32 qword = row_qwords * ((j - 1) - rec * rpr);
            be<u32>* p0 = render::vu_batch_data(vb(b), 0, qword, rec, slot);
            be<u32>* p3 = render::vu_batch_data(vb(b), 3, qword, rec, slot);
            if (!(cols > 0)) continue;
            const f32 du = 4096.0f / f32(cols - 1);
            const f32 dx = cell * 16.0f;
            f32 x = 0.0f, u = 0.0f;
            for (s32 i = 0;; ++i) {
                const s32 xi = ftoi(x), ui = ftoi(u);
                p0[1] = 0;
                p0[0] = u32(xi);
                p0[2] = u32(z0);
                p0[3] = 0;
                p0[5] = 0;
                p0[4] = u32(xi);
                p0[6] = u32(z1);
                p0[7] = 0;
                p3[0] = u32(ui);
                p3[1] = u32(v0);
                p3[2] = 0;
                p3[3] = 0;
                p3[7] = 0;
                p3[4] = u32(ui);
                p3[5] = u32(v1);
                p3[6] = 0;
                if (i == 0) {
                    p0[7] = 0x8000;
                    p0[3] = 0x8000;
                } else if (s32(def_i(s, 0xc)) == 1) {
                    const f32 nr = f32(s32(s->rows) - 1), nc = f32(s32(s->cols) - 1);
                    f32 a = std::fma(nr, -0.5f, fj1) + 0.5f;
                    f32 c = std::fma(nc, -0.5f, f32(i)) - 0.5f;
                    a = (a + a) / nr;
                    c = (c + c) / nc;
                    if (std::fma(c, c, a * a) > 1.0f) {
                        p0[7] = 0x8000;
                        p0[3] = 0x8000;
                    }
                }
                if (i == cols - 1) break;
                p3 += 8;
                p0 += 8;
                x = x + dx;
                u = u + du;
            }
        }
    }
}

// @gow1 0009b864  the batches join the draw (while they are inactive)
void water_enter(Water* s) {
    u8* b = s->batch.get();
    if (!obj_active(b)) {
        engine::ObjClass* c = class_of(b);
        c->vt->activate(c, reinterpret_cast<engine::ObjHdr*>(b));
    }
    if (u8* b2 = s->batch2.get()) {
        if (!obj_active(b2)) {
            engine::ObjClass* c = class_of(b2);
            c->vt->activate(c, reinterpret_cast<engine::ObjHdr*>(b2));
        }
    }
}

// @gow1 0009b948  the object's enter callback
void water_obj_enter(C4Obj* o) { water_enter(static_cast<Water*>(o->type_state.get())); }

// @gow1 0009b950  this frame's vertex data: per grid point the camera ray (from the camera to the point)
// reflected in the surface normal (the height differences of the neighbours, 4 cells up), mapped to sphere
// coordinates around 2048, and the height in 1/16 units (as s16 triples in the scratch block); then the
// rows are written into the batches' kind 3 (u, v) and kind 0 (height) words
void water_build(Water* s) {
    engine::WorldNode* cam = water_camera();
    const be<f32>* cp = node_position(cam);
    const f32 cz = cp[2], cy = cp[1], cx = cp[0];
    Vec4 o;
    water_position(&o, s);
    const f32 cell = f32(s->spacing) * 16.0f;
    const s32 cols = s->cols;
    const bool fast = g_0053afa4 != 0;
    const s32 rows = s->rows;
    auto* scratch = static_cast<be<s16>*>(mem::g_mem.scratch.get());   // 0x69dd64
    const f32 ny = cell * 4.0f;
    const s32 rpr = s->rows_per_record;
    g_006a2508 = 0x65;
    const be<f32>* a = s->grid.get();
    be<s16>* out = scratch;
    for (s32 j = 0; j < rows; ++j) {
        if (cols > 0) {
            const f32 ry = f32(o.y) - cy;
            const f32 rz = std::fma(cell, f32(j), f32(o.z)) - cz;
            f32 px = o.x;
            for (s32 i = 0; i < cols; ++i) {
                const f32 rx = px - cx;
                px = px + cell;
                const f32 nx = f32(a[i - 1]) - f32(a[i + 1]);
                const f32 nz = f32(a[i - cols]) - f32(a[i + cols]);
                const f32 dot = std::fma(nz, rz, std::fma(nx, rx, ny * ry));
                const f32 nn = std::fma(nz, nz, std::fma(nx, nx, ny * ny));
                const f32 len2 = std::fma(rz, rz, std::fma(ry, ry, rx * rx));
                f32 len, inv;
                if (!fast) {
                    len = std::sqrt(len2);
                    inv = 1.0f / len;
                } else {
                    inv = 1.0f / std::sqrt(len2);
                    len = 1.0f / inv;
                }
                const f32 qx = rx - ((nx + nx) * dot) / nn;
                const f32 qy = len + (ry - ((ny + ny) * dot) / nn);
                const f32 qz = rz - ((nz + nz) * dot) / nn;
                const f32 qlen = std::sqrt(std::fma(qy, qy, std::fma(qx, qx, qz * qz)));
                const f32 k = fast ? len * 2048.0f * (1.0f / qlen) : (len * 2048.0f) / qlen;
                out[0] = s16(ftoi(inv * qx * k + 2048.0f));
                out[1] = s16(ftoi(inv * qz * k + 2048.0f));
                out[2] = s16(ftoi(f32(a[i]) * 16.0f));
                out += 3;
            }
            a += cols;
        }
    }
    const s32 row_qwords = cols * 2;
    const s32 limit = row_qwords * rpr;
    if (rows - 1 > 0) {
        u8* b = s->batch.get();
        s32 rec = 0, qword = 0;
        const be<s16>* r0 = scratch;
        const be<s16>* r1 = scratch + cols * 3;
        for (s32 j = 1; j != rows; ++j) {
            const s32 q = qword;
            qword += row_qwords;
            be<u32>* p0 = render::vu_batch_data(vb(b), 0, q, rec, write_slot(b));
            be<u32>* p3 = render::vu_batch_data(vb(b), 3, q, rec, write_slot(b));
            if (qword >= limit) {
                ++rec;
                qword = 0;
            }
            if (cols > 0) {
                for (s32 i = 0; i < cols; ++i) {
                    const be<s16>* e0 = r0 + i * 3;
                    const be<s16>* e1 = r1 + i * 3;
                    p3[1] = u32(s32(s16(e0[1])));
                    p3[0] = u32(s32(s16(e0[0])));
                    p3[4] = u32(s32(s16(e1[0])));
                    p3[5] = u32(s32(s16(e1[1])));
                    p0[1] = u32(s32(s16(e0[2])));
                    p0[5] = u32(s32(s16(e1[2])));
                    p3 += 8;
                    p0 += 8;
                }
                r0 += cols * 3;
                r1 += cols * 3;
            }
        }
        if (u8* b2 = s->batch2.get()) {
            rec = 0, qword = 0;
            r0 = scratch;
            r1 = scratch + cols * 3;
            for (s32 j = 1;; ) {
                const s32 q = qword;
                qword += row_qwords;
                be<u32>* p0 = render::vu_batch_data(vb(b2), 0, q, rec, write_slot(b2));
                if (qword >= limit) {
                    ++rec;
                    qword = 0;
                }
                if (cols > 0) {
                    for (s32 i = 0; i < cols; ++i) {
                        p0[1] = u32(s32(s16(r0[i * 3 + 2])));
                        p0[5] = u32(s32(s16(r1[i * 3 + 2])));
                        p0 += 8;
                    }
                    r1 += cols * 3;
                    r0 += cols * 3;
                }
                if (++j == rows) break;
                b2 = s->batch2.get();
            }
        }
    }
}

namespace {

// the batch fade and its two draw bits (+0xc0 set, +0xc8 cleared)
void batch_fade(u8* b, f32 fade) {
    fld<be<f32>>(b, 0xbc) = fade;
    for (u64 bit : {0x1000ull, 0x10000ull}) {
        auto& set = fld<be<u64>>(b, 0xc0);
        auto& clr = fld<be<u64>>(b, 0xc8);
        set = u64(set) | bit;
        clr = u64(clr) & ~bit;
    }
}

}  // namespace

// @gow1 0009c1a8  the frame: the surface fades in within 480 units of the camera (past its own radius)
// over 160 units, else leaves the draw; while drawn, the objects in its sphere splash it, the rain adds
// its drops at one random point, then the wave step, the vertex data and the grid swap
void water_run(Water* s, C4Obj*) {
    engine::WorldNode* cam = water_camera();
    if (!cam) return;
    Vec4 o;
    water_position(&o, s);
    s32 cols = s->cols, rows = s->rows;
    const f32 ox = o.x, oy = o.y, oz = o.z, ow = o.w;
    const f32 my = oy + 0.0f;
    const f32 mx = std::fma((f32(cols) * f32(s->spacing)) * 0.5f, 16.0f, ox);
    const f32 mz = std::fma((f32(s->spacing) * f32(rows)) * 0.5f, 16.0f, oz);
    const be<f32>* cp = node_position(cam);
    cols = s->cols, rows = s->rows;
    const f32 dy = my - f32(cp[1]);
    const f32 dx = mx - f32(cp[0]);
    const f32 dz = mz - f32(cp[2]);
    const f32 radius = (std::sqrt(f32(cols * cols + rows * rows)) * 0.5f) * 16.0f;
    const f32 f = ((radius + 480.0f) - std::sqrt(std::fma(dz, dz, std::fma(dx, dx, dy * dy)))) / 160.0f;
    f32 fade = 0.0f;
    if (0.0f < f) fade = f >= 1.0f ? 1.0f : f;

    u8* b = s->batch.get();
    batch_fade(b, fade);
    auto* n = reinterpret_cast<engine::Node*>(b);
    n->local.m[15] = ow;
    n->local.m[12] = ox;
    n->local.m[13] = oy;
    n->local.m[14] = oz;
    engine::node_touch(n);
    if (u8* b2 = s->batch2.get()) batch_fade(b2, fade);

    if (fade == 0.0f) {
        water_leave(s);
        return;
    }
    water_enter(s);

    engine::CollQuery& q = engine::g_coll_query;
    q._10[5] = 0;
    q._00 = 0x403;
    q.report = water_report;
    q.mask = 0;
    q.flags = 0;
    q._10[0] = 0;
    q._10[1] = 0;
    q._10[2] = 0;
    q._10[3] = 0;
    q._10[4] = addr_of(s);
    // PC (issue #39): the surface steps 60 times a second of game time. The PS3 stepped it once a frame at 60 FPS;
    // at an unlocked frame rate a step a frame let the objects in it splash (a share a frame) four times as often
    // at 240 FPS while each step spread the waves a quarter as far: tall spikes trailing the hero through shallow
    // water. Locked, g_pc_frames is 1: one step a frame with the frame's time, as on the PS3.
    u32 steps = 1;
    f32 dt = g_0052b750;
    if (const f32 n = engine::g_pc_frames; n != 1.0f) {
        static const Water* who[16];
        static f32 owed_steps[16];
        u32 k = 0;
        while (k < 16 && who[k] != s) ++k;
        if (k == 16) {   // a new surface: a free entry (or the oldest), its first step this frame
            static u32 next = 0;
            k = next++ & 15;
            who[k] = s;
            owed_steps[k] = 1.0f - n;
        }
        const f32 due = owed_steps[k] + n;
        steps = due >= 4.0f ? 4u : u32(due);
        owed_steps[k] = due >= 4.0f ? 0.0f : due - f32(steps);
        dt = f32(g_0052b750) / n;
    }
    for (u32 i = 0; i < steps; ++i) {
        if (i) water_swap(s);
        gowc::engine::level_touch_bounds(static_cast<gowc::engine::ObjClass*>(g_00563984.get()), Vec4{mx, my, mz, ow + 0.0f}, radius);

        const f32 rx = std::fma(std::fma(engine::rng_next(&engine::g_rng), f32(def_f(s, 0x34)), f32(def_f(s, 0x2c))),
                                16.0f, ox);
        const f32 rz = std::fma(std::fma(engine::rng_next(&engine::g_rng), f32(def_f(s, 0x38)), f32(def_f(s, 0x30))),
                                16.0f, oz);
        f32 owed = std::fma(f32(s32(def_i(s, 0x3c))), dt, f32(s->drops));
        s->drops = owed;
        if (1.0f <= owed) {
            for (;;) {
                water_splash(s, def_f(s, 0x40), Vec4{rx, oy, rz, ow});
                owed = f32(s->drops) - 1.0f;
                s->drops = owed;
                if (owed < 1.0f) break;
            }
        }
        water_step(s, dt);
    }
    if (steps == 0) water_swap(s);   // (PC: no step this frame: the last step's heights built again)
    water_build(s);
    water_swap(s);
}

// @gow1 0009c6b8  @gow1 0009c81c  the batches (second first) and their definitions go, then the grids
void water_destruct(Water* s) {
    for (int k = 1; k >= 0; --k) {
        u8* b = (k ? s->batch2 : s->batch).get();
        if (b) {
            engine::ObjClass* c = class_of(b);
            c->vt->destroy(c, reinterpret_cast<engine::ObjHdr*>(b));
        }
        if (WaterBatchDef* d = (k ? s->batch2_def : s->batch_def).get()) {
            engine::heap_array_destruct(&d->class8);
            mem::free_checked(d);
        }
    }
    mem::free_checked(s->buf.get());
}

namespace {

// a class 28 batch with the surface's material, drawn in layer `layer` (+0xd4 = `pass`)
u8* water_batch(Water* s, WaterBatchDef** out, void* material, s32 block_qwords, s32 records, u32 pass, s32 layer) {
    auto* d = static_cast<WaterBatchDef*>(mem::alloc(sizeof(WaterBatchDef)));
    d->def.id = 0x1c;
    d->def._04 = 0;
    engine::heap_array_init(&d->class8, &engine::g_class8_array_vt, 1);
    d->def.joint = 0;
    d->def.sub = 0x49;
    d->def.xform = 0x52;
    d->head_field = 0x54;
    d->_2c = 0x20;
    d->block_qwords = block_qwords;
    d->records = records;
    engine::heap_array_push(&d->class8, addr_of(material));
    *out = d;
    engine::ObjClass* c = g_006cffd0[u16(u32(d->def.id) & 0xffff)].get();
    auto* b = reinterpret_cast<u8*>(c->vt->create(c, &d->def));
    (void)s;
    for (u32 off : {0xc0u, 0xc8u}) {
        auto& m = fld<be<u64>>(b, off);
        m = u64(m) & ~0x804ull;
    }
    auto& set = fld<be<u64>>(b, 0xc0);
    set = u64(set) | 0x80000ull;
    auto& clr = fld<be<u64>>(b, 0xc8);
    clr = u64(clr) & ~0x80000ull;
    fld<be<u32>>(b, 0xd4) = pass;
    engine::c13_part_set_layer_mode(reinterpret_cast<engine::C13Part*>(b), layer);
    return b;
}

// the batch placed at the surface's origin (identity matrix) and activated, then its fixed data built
void water_batch_place(Water* s, u8* b, C4Obj* o) {
    (void)o;
    Vec4 p;
    water_position(&p, s);
    auto* n = reinterpret_cast<engine::Node*>(b);
    be<f32>* m = n->local.m;
    for (int k = 0; k < 12; ++k) m[k] = (k % 5 == 0) ? 1.0f : 0.0f;
    m[15] = p.w;
    m[12] = p.x;
    m[13] = p.y;
    m[14] = p.z;
    engine::node_touch(n);
    engine::ObjClass* c = class_of(b);
    c->vt->activate(c, reinterpret_cast<engine::ObjHdr*>(b));
    water_batch_init(s, b);
}

}  // namespace

// @gow1 0009d240  @gow1 0009c980  the grids (all heights 0), the material "MAT_<name>" and a batch per
// material pass (the second only with two passes), the object's enter / leave callbacks
void water_construct(Water* s, C4Obj* o, const u8* def) {
    s->def = def;
    s->obj = o;
    s->owner = o->owner.get();
    s->drops = 0.0f;
    const f32 spacing = *reinterpret_cast<const be<f32>*>(def + 8);
    s->spacing = spacing;
    const s32 cols = ftoi(f32(*reinterpret_cast<const be<f32>*>(def + 0)) / spacing) + 1;
    s->cols = cols;
    const s32 rows_n = ftoi(f32(*reinterpret_cast<const be<f32>*>(def + 4)) / spacing);
    s->rows = rows_n + 1;
    auto* buf = static_cast<be<f32>*>(mem::alloc(u32((rows_n + 3) * (cols * 2)) * 4));
    const s32 rows = s->rows;
    s->buf = buf;
    s->last = buf + (rows + 3) * cols;
    s->grid = buf + cols;
    for (s32 k = 0, n = (rows + 2) * (cols * 2); k < n; ++k) s->buf.get()[k] = 0.0f;

    char name[0x20];
    std::snprintf(name, sizeof name, "MAT_%s", reinterpret_cast<const char*>(def + 0x10));   // @lib gow1 00324880 sprintf
    u8* material = static_cast<u8*>(engine::find_named(name));
    const s32 rpr = 0xf4 / (cols * 4);
    s->rows_per_record = rpr;
    const s32 block_qwords = cols * 2 * rpr;
    const s32 records = (rows - 2) / rpr + 1;
    const bool down = *reinterpret_cast<const be<u32>*>(def + 0x28) != 0u;

    WaterBatchDef* d = nullptr;
    u8* b = water_batch(s, &d, material, block_qwords, records, 2, 3);
    s->batch = b;
    s->batch_def = d;
    fld<u8>(b, 0x141) = down ? u8(u16(fld<be<u16>>(material, 0x40)) - 1) : 0;
    water_batch_place(s, b, o);

    s->batch2_def = nullptr;
    s->batch2 = nullptr;
    if (s16(fld<be<s16>>(material, 0x40)) > 1) {
        WaterBatchDef* d2 = nullptr;
        u8* b2 = water_batch(s, &d2, material, block_qwords, records, 3, 2);
        s->batch2 = b2;
        s->batch2_def = d2;
        fld<u8>(b2, 0x141) = down ? 0 : 1;
        water_batch_place(s, b2, o);
    }
    o->enter = reinterpret_cast<void*>(water_obj_enter);
    o->_38 = bfn<void(C4Obj*)>::to_addr(water_obj_leave);
}

// @gow1 0009db00 @gow2-twin 00141164  @gow1 0009db04 @gow2-twin 00141168  (empty callbacks of the unit)
void water_nop_a() {}
void water_nop_b() {}

namespace {

bool c4_runs(C4Obj* o) {
    if (!(u16(o->state) & 4)) return false;
    engine::Instance* owner = o->owner.get();
    return !owner || !(u16(owner->state) & 1);
}

}  // namespace

// @gow1 0035a1dc
void scr_water_release(C4Obj* o) {
    if (auto* s = static_cast<Water*>(o->type_state.get())) {
        water_destruct(s);
        mem::free_checked(s);
    }
    o->type_state = nullptr;
}

// @gow1 00359fac
void scr_water_run(C4Obj* o) { water_run(static_cast<Water*>(o->type_state.get()), o); }

// @gow1 0035a238  the state made on the first run; the run installed while the object runs (and called
// now unless its delay is negative)
void scr_water_first_run(C4Obj* o) {
    if (!o->type_state) {
        const u8* def = o->data.get() + u32(o->data_offset);
        auto* s = static_cast<Water*>(mem::alloc(sizeof(Water)));
        water_construct(s, o, def);
        o->type_state = s;
    }
    o->release = scr_water_release;
    if (!c4_runs(o)) return;
    o->run = scr_water_run;
    if (s16(o->delay) < 0) return;
    water_run(static_cast<Water*>(o->type_state.get()), o);
}

}  // namespace gowc::fx
