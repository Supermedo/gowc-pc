// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: a stencil volume's records (class 39;
// GOW2 class 0x27), moved from src/gow1/engine/stencil_volume.cpp. GOW2's ground records
// (0x427ff8), plane (0x426778) and blob (0x427594) records read the same part, volume and model fields (the model's
// per-game offsets come from model.h); checked plane / blob: only those offsets and commuted operands differ.
#include "gow1/engine/stencil_volume.h"

#include <bit>
#include <cmath>

#include "gow1/engine/frame_registry.h"
#include "gow1/engine/instance.h"
#include "gow1/engine/model.h"
#include "gow1/mem/heap.h"
#include "gow1/render/vu_batch.h"

extern "C" {
extern gowc::be<gowc::u32> g_006a2508;   // the class being updated (GOW2 0x7f43f8)
}

namespace gowc::engine {

void stencil_volume_blob_records(StencilVolume* v, s32 part);
void stencil_volume_plane_records(StencilVolume* v, s32 part);
void stencil_volume_ground_records(StencilVolume* v, s32 part);

// ---- a volume's records (0x38d71c / 0x38e538 / 0x38ef9c): each part of the volume's record set is moved by
// its joint into the scratch block, in 1/16 units, and written into the batch's records as qwords

namespace {

// a part of the volume's record set (offsets from the part's start)
struct VolumePart {
    u8 _00[0x11];
    u8 joint;               // 0x11 the owner model's joint that moves it
    be<u16> verts;          // 0x12 vertices (x, y, z, w)
    u8 _14[2];
    be<u16> edges;          // 0x16 edges (a counter each in the scratch block, after the normals)
    u8 _18[4];
    be<u16> faces;          // 0x1c faces (a normal each)
    be<u16> vert_off;       // 0x1e the vertices
    be<u16> normal_off;     // 0x20 the face normals
    be<u16> edge_off;       // 0x22 per edge {u16 v0, u16 v1}
    be<u16> index_off;      // 0x24 the faces' vertex indices (u16)
    be<u16> face_edge_off;  // 0x26 the faces' edges {u16 edge, u16 value}
    be<u16> face_off;       // 0x28 per face {u16 count, u16 first}
};

struct Qword {
    be<f32> x, y, z;
    be<u32> w;              // a flag word in the records (a float in the scratch block)
};
static_assert(sizeof(Qword) == 0x10);

// the scratch block's edge counter: faces turned away from the light that share the edge, and its value
struct EdgeCount {
    be<u16> count;
    be<u16> value;
};

const u8* part_at(const StencilVolume* v, s32 part) {
    const u8* def = reinterpret_cast<const u8*>(v->def.get());
    const u32 table = *reinterpret_cast<const be<u32>*>(def + 0x14);
    return def + u32(*reinterpret_cast<const be<u32>*>(def + table + u32(part) * 4));
}

// the batch slot the volume's records go in (1 when the batch is not single)
u32 batch_slot(const render::VuBatch* b) { return b->single == 0 ? 1u : 0u; }

// the record being built is closed with the qwords it holds and the next one started; the new record's data
Qword* record_next(StencilVolume* v, s32 per_batch, s32 room) {
    render::VuBatch* b = v->batch.get();
    const u32 slot = batch_slot(b);
    b->slot = u8(slot);
    render::VuRecord& rec = b->record.get()[s32(v->rec)];
    rec.start[slot].get()[s32(rec.head_words)] = u32(per_batch - room) | 0x8000u;
    v->rec = s32(v->rec) + 1;
    return reinterpret_cast<Qword*>(render::vu_batch_data(b, 0, 0, s32(v->rec), s32(batch_slot(b))));
}

// the part's vertices and face normals moved by its joint (x, y, z scaled by 16) into the scratch block,
// the edge counters after them cleared; false (nothing done) when the joint is hidden
bool part_transform(StencilVolume* v, const VolumePart* p) {
    Model* m = reinterpret_cast<Instance*>(v->owner.get())->model.get();
    const u32 j = p->joint;
    if (!((1u << (j & 31)) & u32(m->joint_visible[j >> 5]))) return false;
    if (u64(m->stamp) != u64(g_xform_stamp)) model_update(m, g_xform_stamp);
    const be<f32>* mj = m->world_joints.get()[j].m;
    const f32 k = 16.0f;   // 0x500378
    auto* scratch = static_cast<Qword*>(mem::g_mem.scratch.get());
    g_006a2508 = 6;
    const f32 a0 = f32(mj[0]) * k, a1 = f32(mj[1]) * k, a2 = f32(mj[2]) * k, a3 = mj[3];
    const f32 b0 = f32(mj[4]) * k, b1 = f32(mj[5]) * k, b2 = f32(mj[6]) * k, b3 = mj[7];
    const f32 c0 = f32(mj[8]) * k, c1 = f32(mj[9]) * k, c2 = f32(mj[10]) * k, c3 = mj[11];
    const f32 d0 = f32(mj[12]) * k, d1 = f32(mj[13]) * k, d2 = f32(mj[14]) * k, d3 = mj[15];
    const u8* base = reinterpret_cast<const u8*>(p);
    auto move = [&](const be<f32>* in, Qword* out, u32 n) {
        for (u32 i = 0; i < n; ++i, in += 4, ++out) {
            const f32 x = in[0], y = in[1], z = in[2], w = in[3];
            out->w = std::bit_cast<u32>(std::fmaf(d3, w, std::fmaf(c3, z, std::fmaf(a3, x, b3 * y))));
            out->x = std::fmaf(d0, w, std::fmaf(c0, z, std::fmaf(a0, x, b0 * y)));
            out->y = std::fmaf(d1, w, std::fmaf(c1, z, std::fmaf(a1, x, b1 * y)));
            out->z = std::fmaf(d2, w, std::fmaf(c2, z, std::fmaf(a2, x, b2 * y)));
        }
    };
    const u32 nv = p->verts, nf = p->faces;
    move(reinterpret_cast<const be<f32>*>(base + u32(p->vert_off)), scratch, nv);
    move(reinterpret_cast<const be<f32>*>(base + u32(p->normal_off)), scratch + nv, nf);
    auto* counts = reinterpret_cast<EdgeCount*>(scratch + nv + nf);
    for (u32 i = 0; i < u32(p->edges); ++i) counts[i].count = 0;
    return true;
}

}  // namespace

// @gow1 0038e538 @gow2 00427594  mode 0 / 2 (no shape hit): the shadow as an extruded volume. Faces that look at the light
// point (`far` * 16) go out as a near cap (the face) and a far cap (each vertex pushed away from the light by
// `fade`); faces turned away count their edges, and an edge with exactly one such face (the silhouette) goes
// out as a quad joining the two caps. Records are filled up to the batch's qwords per record. (The PS3 also
// computes the pushed w of a few far vertices and stores them before the flag words overwrite them.)
void stencil_volume_blob_records(StencilVolume* v, s32 part) {
    auto* p = reinterpret_cast<const VolumePart*>(part_at(v, part));
    const u8* base = reinterpret_cast<const u8*>(p);
    render::VuBatch* b = v->batch.get();
    const s32 per_batch = v->per_batch;
    auto* data = reinterpret_cast<Qword*>(
        render::vu_batch_data(b, 0, s32(u32(v->rec_qword)), s32(v->rec), s32(batch_slot(b))));
    if (!part_transform(v, p)) return;
    auto* scratch = static_cast<Qword*>(mem::g_mem.scratch.get());
    const u32 nv = p->verts, nf = p->faces;
    const Qword* normals = scratch + nv;
    auto* counts = reinterpret_cast<EdgeCount*>(scratch + nv + nf);
    const auto* face = reinterpret_cast<const be<u16>*>(base + u32(p->face_off));
    const auto* index = reinterpret_cast<const be<u16>*>(base + u32(p->index_off));
    const auto* face_edge = reinterpret_cast<const be<u16>*>(base + u32(p->face_edge_off));
    const auto* edge = reinterpret_cast<const be<u16>*>(base + u32(p->edge_off));
    const f32 fade = v->fade;
    const f32 k = 16.0f;
    const f32 fx = f32(v->far[0]) * k, fy = f32(v->far[1]) * k, fz = f32(v->far[2]) * k;
    s32 room = per_batch - s32(u32(v->rec_qword));
    auto push = [&](f32 a, f32 l) { return std::fmaf(fade, a - l, a); };   // a coordinate pushed off the light
    constexpr u32 kEdge = 0x8000;   // a record qword's flag word

    for (u32 i = 0; i < nf; ++i) {
        const u32 count = face[i * 2], first = face[i * 2 + 1];
        const Qword& n = normals[i];
        const be<u16>* list = index + first;
        const Qword& a = scratch[u32(list[0])];
        const f32 d = std::fmaf(f32(a.z) - fz, f32(n.z),
                                std::fmaf(f32(a.x) - fx, f32(n.x), (f32(a.y) - fy) * f32(n.y)));
        if (d < 0.0f) {
            // turned away from the light: its edges counted (each given the face's value for it)
            const be<u16>* fe = face_edge + first * 2;
            for (u32 e = 0; e < count; ++e) {
                EdgeCount& c = counts[u32(fe[e * 2])];
                c.value = fe[e * 2 + 1];
                c.count = u16(u32(c.count) + 1);
            }
            continue;
        }
        if (s32(count * 2) > room) {
            data = record_next(v, per_batch, room);
            room = per_batch;
        }
        Qword* near = data;
        Qword* far = data + count;
        const Qword& bq = scratch[u32(list[1])];
        const Qword& cq = scratch[u32(list[2])];
        near[0] = {a.x, a.y, a.z, kEdge};
        near[1] = {bq.x, bq.y, bq.z, kEdge};
        near[2] = {cq.x, cq.y, cq.z, 1u};
        far[0] = {push(a.x, fx), push(a.y, fy), push(a.z, fz), kEdge};
        far[1] = {push(bq.x, fx), push(bq.y, fy), push(bq.z, fz), kEdge};
        far[2] = {push(cq.x, fx), push(cq.y, fy), push(cq.z, fz), 1u};
        u32 flip = 0;   // the rest alternate, the far cap's the other way round
        for (u32 q = 3; q < count; ++q) {
            const Qword& s = scratch[u32(list[q])];
            near[q] = {s.x, s.y, s.z, flip};
            flip ^= 1;
            far[q] = {push(s.x, fx), push(s.y, fy), push(s.z, fz), flip};
        }
        data += count * 2;
        room -= s32(count * 2);
    }

    for (u32 e = 0; e < u32(p->edges); ++e) {
        const EdgeCount& c = counts[e];
        if (u32(c.count) != 1) continue;
        if (room <= 3) {
            data = record_next(v, per_batch, room);
            room = per_batch;
        }
        const u32 value = c.value;
        const Qword& e0 = scratch[u32(edge[e * 2])];
        const Qword& e1 = scratch[u32(edge[e * 2 + 1])];
        data[0] = {e0.x, e0.y, e0.z, kEdge};
        data[1] = {e1.x, e1.y, e1.z, kEdge};
        data[2] = {push(e0.x, fx), push(e0.y, fy), push(e0.z, fz), value == 0 ? 1u : 0u};
        data[3] = {push(e1.x, fx), push(e1.y, fy), push(e1.z, fz), value};
        data += 4;
        room -= 4;
    }
    v->rec_qword = u32(per_batch - room);
}

namespace {

// modes 1 and 2 with a shape hit: the volume cut off at the ground plane (stencil_volume_base: .xyz its
// normal, .w its offset). Each vertex is moved along its ray from the light point (`far` * 16) onto the
// plane. Mode 2 (`lifted` false): the near cap is the face itself and the far cap its shadow on the plane.
// Mode 1: the shadow alone, lifted off the plane by _140 along the normal (the near cap) and sunk by
// _140 + _144 from there (the far cap). Faces turned away count their edges and each silhouette edge (one
// such face) joins the caps, like the blob records. The first three vertices of a face take w as 1 in the
// plane test, the rest (and the edges) their own w. (The PS3 also projects the w's and stores them before the
// flag words overwrite them.)
void plane_records(StencilVolume* v, s32 part, bool lifted) {
    auto* p = reinterpret_cast<const VolumePart*>(part_at(v, part));
    const u8* base = reinterpret_cast<const u8*>(p);
    render::VuBatch* b = v->batch.get();
    const s32 per_batch = v->per_batch;
    auto* data = reinterpret_cast<Qword*>(
        render::vu_batch_data(b, 0, s32(u32(v->rec_qword)), s32(v->rec), s32(batch_slot(b))));
    if (!part_transform(v, p)) return;
    auto* scratch = static_cast<Qword*>(mem::g_mem.scratch.get());
    const u32 nv = p->verts, nf = p->faces;
    const Qword* normals = scratch + nv;
    auto* counts = reinterpret_cast<EdgeCount*>(scratch + nv + nf);
    const auto* face = reinterpret_cast<const be<u16>*>(base + u32(p->face_off));
    const auto* index = reinterpret_cast<const be<u16>*>(base + u32(p->index_off));
    const auto* face_edge = reinterpret_cast<const be<u16>*>(base + u32(p->face_edge_off));
    const auto* edge = reinterpret_cast<const be<u16>*>(base + u32(p->edge_off));
    const f32 k = 16.0f;
    const f32 lx = f32(v->far[0]) * k, ly = f32(v->far[1]) * k, lz = f32(v->far[2]) * k;
    be<f32> plane[4];
    stencil_volume_base(plane, v);
    const f32 nx = plane[0], ny = plane[1], nz = plane[2];
    const f32 d = f32(plane[3]) * k;
    f32 s1x = 0.0f, s1y = 0.0f, s1z = 0.0f, s2x = 0.0f, s2y = 0.0f, s2z = 0.0f;
    if (lifted) {
        const f32 lift = v->_140, sink = f32(v->_140) + f32(v->_144);
        s1x = (lift * nx) * k, s1y = (lift * ny) * k, s1z = (lift * nz) * k;   // the near cap's lift
        s2x = (sink * nx) * k, s2y = (sink * ny) * k, s2z = (sink * nz) * k;   // the far cap's drop
    }
    const f32 dot_l = std::fmaf(lz, nz, std::fmaf(lx, nx, ly * ny));
    s32 room = per_batch - s32(u32(v->rec_qword));
    constexpr u32 kEdge = 0x8000;   // a record qword's flag word

    // the vertex's caps: near and far
    auto caps = [&](const Qword& s, f32 t, Qword& near, Qword& far, u32 near_flag, u32 far_flag) {
        const f32 sx = s.x, sy = s.y, sz = s.z;
        const f32 px = sx - (sx - lx) * t, py = sy - (sy - ly) * t, pz = sz - (sz - lz) * t;
        if (lifted) {
            const f32 x = s1x + px, y = s1y + py, z = s1z + pz;
            near = {x, y, z, near_flag};
            far = {x - s2x, y - s2y, z - s2z, far_flag};
        } else {
            near = {sx, sy, sz, near_flag};
            far = {px, py, pz, far_flag};
        }
    };
    auto t_first3 = [&](const Qword& s) {
        const f32 dot = std::fmaf(f32(s.z), nz, std::fmaf(nx, f32(s.x), f32(s.y) * ny));
        return (d + dot) / (dot - dot_l);
    };
    auto t_own_w = [&](const Qword& s) {
        const f32 sx = s.x, sy = s.y, sz = s.z, sw = std::bit_cast<f32>(u32(s.w));
        const f32 num = std::fmaf(d, sw, std::fmaf(nz, sz, std::fmaf(nx, sx, ny * sy)));
        const f32 den = std::fmaf(sz - lz, nz, std::fmaf(nx, sx - lx, ny * (sy - ly)));
        return num / den;
    };

    for (u32 i = 0; i < nf; ++i) {
        const u32 count = face[i * 2], first = face[i * 2 + 1];
        const Qword& n = normals[i];
        const be<u16>* list = index + first;
        const Qword& a = scratch[u32(list[0])];
        const f32 facing = std::fmaf(f32(a.z) - lz, f32(n.z),
                                     std::fmaf(f32(a.x) - lx, f32(n.x), (f32(a.y) - ly) * f32(n.y)));
        if (facing < 0.0f) {
            const be<u16>* fe = face_edge + first * 2;
            for (u32 e = 0; e < count; ++e) {
                EdgeCount& c = counts[u32(fe[e * 2])];
                c.value = fe[e * 2 + 1];
                c.count = u16(u32(c.count) + 1);
            }
            continue;
        }
        if (s32(count * 2) > room) {
            data = record_next(v, per_batch, room);
            room = per_batch;
        }
        Qword* near = data;
        Qword* far = data + count;
        for (u32 q = 0; q < 3; ++q) {
            const Qword& s = scratch[u32(list[q])];
            caps(s, t_first3(s), near[q], far[q], q == 2 ? 1u : kEdge, q == 2 ? 0u : kEdge);
        }
        u32 flip = 0;
        for (u32 q = 3; q < count; ++q) {
            const Qword& s = scratch[u32(list[q])];
            caps(s, t_own_w(s), near[q], far[q], flip, flip ^ 1);
            flip ^= 1;
        }
        data = far + (count > 3 ? count : 3u);   // (a face has at least three vertices)
        room -= s32(count * 2);
    }

    for (u32 e = 0; e < u32(p->edges); ++e) {
        const EdgeCount& c = counts[e];
        if (u32(c.count) != 1) continue;
        if (room <= 3) {
            data = record_next(v, per_batch, room);
            room = per_batch;
        }
        const u32 value = c.value;
        const Qword& e0 = scratch[u32(edge[e * 2])];
        const Qword& e1 = scratch[u32(edge[e * 2 + 1])];
        caps(e0, t_own_w(e0), data[0], data[2], kEdge, value == 0 ? 1u : 0u);
        caps(e1, t_own_w(e1), data[1], data[3], kEdge, value);
        data += 4;
        room -= 4;
    }
    v->rec_qword = u32(per_batch - room);
}

}  // namespace

// @gow1 0038d71c @gow2 00426778  mode 1's records: the shadow on the ground plane, lifted
void stencil_volume_plane_records(StencilVolume* v, s32 part) { plane_records(v, part, true); }

// @gow1 0038ef9c @gow2 00427ff8  mode 2's records when the shape test hit: the volume from the faces down to the plane
void stencil_volume_ground_records(StencilVolume* v, s32 part) { plane_records(v, part, false); }

}  // namespace gowc::engine
