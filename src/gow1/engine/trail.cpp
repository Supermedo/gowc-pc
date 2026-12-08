// SuperMedo God of War Collection PC - decompiled GOW1: class 30's trail object (see trail.h): construction,
// reset, activation and destruction.
#include <cmath>
#include <cstring>

#include "gow1/engine/trail.h"
#include "gow1/engine/c13_part.h"
#include "gow1/engine/c30_factory.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/mem/heap.h"
#include "gow1/render/material.h"
#include "gow1/render/vu_batch.h"

extern "C" {
// the motion configuration every trail shares (zero weights in the image)
extern gowc::particle::MotionConfig g_00563a6c;
extern gowc::be<gowc::f32> g_0052b750;   // the frame's scaled step
}

namespace gowc::engine {

extern const C30ObjVt g_trail_vt;

namespace {

// an empty vertex: zero position, the w word holding the bit pattern 0x8000 (a tiny denormal: "unused")
void clear_qwords(be<u32>* q, s32 n) {
    for (s32 i = 0; i < n; ++i, q += 4) {
        q[3] = 0x8000u;
        q[0] = 0u;
        q[1] = 0u;
        q[2] = 0u;
    }
}

ObjClass* batch_class(render::VuBatch* b) {
    return obj_class_of(reinterpret_cast<ObjHdr*>(b));
}

bool batch_active(render::VuBatch* b) {
    return (u16(reinterpret_cast<ObjHdr*>(b)->state) & kObjStateActive) != 0;
}

// the chain the next commit measures: 1 when the batch keeps one chain per slot
s32 batch_current_slot(render::VuBatch* b) { return b->single == 0 ? 1 : 0; }

// fctiwz: truncation toward zero, saturating (NaN gives the most negative value)
s32 to_int(f32 v) {
    if (!(v == v)) return s32(0x80000000u);
    if (v >= 2147483648.0f) return 0x7fffffff;
    if (v <= -2147483648.0f) return s32(0x80000000u);
    return s32(v);
}

u32 bits(s32 v) { return u32(v); }

// a row's qwords in one block kind of one batch slot
be<u32>* row_data(Trail* t, s32 kind, s32 row, s32 slot) {
    const s32 per = t->per_record;
    return render::vu_batch_data(t->batch.get(), kind, (row % per) * s32(t->row_qwords), row / per, slot);
}

s32 next_row(const Trail* t, s32 row) { return (row + 1) % s32(t->rows); }

}  // namespace

// moved to src/engine/engine/trail_ring.cpp (shared with GOW2): trail_ring_clear 0x14ba44,
// trail_ring_free 0x14bab0, trail_ring_init 0x14bbe8, trail_ring_latest 0x14bd40, trail_ring_push 0x14bd98,
// trail_ring_eval 0x14be8c, trail_ring_fit 0x14cd38

// @gow1 00149768  the ribbon's colour: its batch's node colour (+0xb0)
void trail_set_color(Trail* t, f32 r, f32 g, f32 b, f32 a) {
    auto* c = reinterpret_cast<be<f32>*>(reinterpret_cast<u8*>(t->batch.get()) + 0xb0);
    c[0] = r;
    c[3] = f32(c[3]);
    c[1] = g;
    c[2] = b;
    reinterpret_cast<be<f32>*>(reinterpret_cast<u8*>(t->batch.get()) + 0xb0)[3] = a;
}

// @gow1 00149808  points, motion and every vertex record emptied: with the batch active only the slot the
// next commit builds (and that slot remembered), otherwise both slots
void trail_reset(Trail* t) {
    t->joined = 0;
    const s32 qwords = s32(t->per_record) * s32(t->row_qwords);
    particle::motion_reset(&t->motion);
    trail_ring_clear(&t->ring);
    render::VuBatch* b = t->batch.get();
    if (batch_active(b)) {
        for (s32 r = 0; r < s32(t->records); ++r) {
            b = t->batch.get();
            clear_qwords(render::vu_batch_data(b, 0, 0, r, batch_current_slot(b)), qwords);
        }
        t->slot = s32(s8(t->batch->single));
        return;
    }
    for (s32 r = 0; r < s32(t->records); ++r) {
        for (s32 slot = 0; slot < 2; ++slot)
            clear_qwords(render::vu_batch_data(t->batch.get(), 0, 0, r, slot), qwords);
    }
}

// moved to src/engine/engine/trail_slots.cpp (shared with GOW2): trail_on_activate 0x149d44,
// trail_on_deactivate 0x14a0e8, trail_dtor 0x14af78 / 0x14a700, trail_destroy 0x14a860

const C30ObjVt g_trail_vt = {   // @gow1 004d49e0 @gow2-twin 005156d8
    trail_dtor, trail_destroy, trail_on_activate, trail_on_deactivate, c30_obj_nop,
};

// @gow1 0014a160 @gow1 0014a9d8  (identical copies)
// The node, the motion, the point ring, then the class-28 batch: one material (MAT_swordtrail when the level
// has it, else MAT_trail1; a textured layer sets flag 2), two vertices a point, as many point rows a record as
// fit the VU buffer (0xf5 qwords less one per block), and records for life * 60 frames * 10 rows.
void trail_construct(Trail* t, const TrailDef* def) {
    node_init(&t->node, &def->def);
    t->list = 0;
    t->vt = &g_c30_obj_base_vt;
    t->src_04 = u32(def->src_04);
    t->vt = &g_trail_vt;
    particle::motion_init(&t->motion, &g_00563a6c);
    trail_ring_init(&t->ring, s32(def->points));
    t->slot = -1;
    t->clock = 0.0f;
    t->joined = 0;
    t->flags = u32(def->flags);
    t->emitting = 1;
    for (auto& c : t->color) c = 1.0f;

    void* mat = find_named("MAT_trail1");
    if (void* sword = find_named("MAT_swordtrail")) mat = sword;
    const auto* m = static_cast<const render::Material*>(mat);
    for (s32 i = 0; i < s32(s16(m->layer_count)); ++i) {
        if (u32(m->layers[i]->texture) != 0) {
            t->flags = u32(t->flags) | 2;
            break;
        }
    }

    // the batch's blocks: kind 0 (positions), kind 1 with flag 1 (a second colour), kind 3 with flag 2 (uvs)
    u32 info_flags = 3, head_code2 = 0x51, head_field = 0x4c;
    s32 blocks = 2;
    if (!(u32(t->flags) & 1)) {
        info_flags = 1;
        head_code2 = 5;
        blocks = 1;
        head_field = 4;
    }
    if (u32(t->flags) & 2) {
        info_flags |= 8;
        head_code2 = (head_code2 << 4) | 2;
        blocks += 1;
        head_field |= 0x50;
    }
    const s32 rows = s32(def->points) * 2;
    t->row_qwords = rows;
    const s32 per = (0xf5 - blocks) / (blocks * rows);
    t->per_record = per;
    const s32 block_qwords = per * rows;
    const s32 frames = s32(f32(def->life) * 60.0f);
    const s32 records = (frames * 10 + per - 1) / per;
    t->records = records;
    t->rows = records * per;
    t->ages = static_cast<be<f32>*>(mem::alloc(u32(s32(t->rows)) << 2));
    std::memset(t->ages.get(), 0, u32(s32(t->rows)) << 2);

    auto* d = static_cast<TrailBatchDef*>(mem::alloc(sizeof(TrailBatchDef)));
    d->def.id = 0x1c;
    d->def._04 = 0;
    heap_array_init(&d->class8, &g_class8_array_vt, 1);
    d->records = t->records;
    *reinterpret_cast<be<u32>*>(&d->def.joint) = info_flags;
    d->def.xform = head_code2;
    d->head_field = head_field;
    d->_2c = u32(blocks) << 4;
    d->block_qwords = block_qwords;
    heap_array_push(&d->class8, addr_of(mat));
    ObjClass* c = g_006cffd0[u16(u32(d->def.id) & 0xffff)].get();
    auto* b = reinterpret_cast<render::VuBatch*>(c->vt->create(c, &d->def));
    t->batch = b;

    // drawn in the blended pass: bits 0x804 of both masks cleared, 0x20000 and 0x1000 moved to the first
    auto* bits = reinterpret_cast<be<u64>*>(reinterpret_cast<u8*>(b) + 0xc0);
    bits[0] = u64(bits[0]) & ~0x804ull;
    bits[1] = u64(bits[1]) & ~0x804ull;
    bits[0] = (u64(bits[0]) | 0x20000ull) & ~4ull;
    bits[1] = u64(bits[1]) & ~0x20004ull;
    bits[0] = u64(bits[0]) | 0x1000ull;
    bits[1] = u64(bits[1]) & ~0x1000ull;
    *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(b) + 0xd4) = 3;
    c13_part_set_layer_mode(reinterpret_cast<C13Part*>(b), 2);

    for (s32 r = 0; r < s32(t->records); ++r) {
        for (s32 slot = 0; slot < 2; ++slot)
            clear_qwords(render::vu_batch_data(t->batch.get(), 0, 0, r, slot), block_qwords);
    }
    t->tail[0] = 0;
    t->head[1] = 0;
    t->head[0] = 0;
    t->tail[1] = 0;
}

// trail_clear_row (0x14b350), trail_sync_slot (0x14b0d8) and trail_emit (0x14b408) moved to
// src/engine/engine/trail_rows.cpp (GOW2 0x23bf18 / 0x23df78 / 0x23d94c are the same code with
// the GOW2 Trail layout, plus GOW2's two changes there)

// @gow1 00381f5c
void trail_frame(Trail* t) {
    auto* def = reinterpret_cast<const TrailDef*>(t->node.def.get());
    const s32 block_qwords = s32(t->per_record) * s32(t->row_qwords);
    if (s32(t->slot) >= 0) {
        for (s32 r = 0; r < s32(t->records); ++r)
            clear_qwords(render::vu_batch_data(t->batch.get(), 0, 0, r, t->slot), block_qwords);
        t->slot = -1;
    }
    const f32 start = t->clock;
    t->clock = start + f32(g_0052b750);
    const s32 cur = batch_current_slot(t->batch.get());
    const s32 other = cur ^ 1;
    const bool full = trail_sync_slot(t, 0);
    if (u32(t->flags) & 1) trail_sync_slot(t, 1);
    if (u32(t->flags) & 2) trail_sync_slot(t, 3);
    const s32 last = t->tail[other];
    t->tail[cur] = last;
    if (full) {
        t->head[cur] = (last + 1) % s32(t->rows);
        trail_clear_row(t, last);
    }

    Mat4 m;
    if (t->node.owner)
        node_get_world(&t->node, &m);
    else
        m = def->local;
    particle::motion_add_time(&t->motion, f32(g_0052b750));
    particle::motion_push(&t->motion, &m);
    trail_ring_push(&t->ring, def->shape.get());

    u8 emitting = t->emitting;
    if (emitting) {
        const s32 first = t->tail[cur];
        const s32 steps = particle::motion_steps(&t->motion);
        if (steps != 0) {
            s32 n;
            f32 dt = 0.0f, du = 0.0f;
            particle::motion_fit(&t->motion);
            trail_ring_fit(&t->ring);
            if (steps > 9) {
                n = 9;
                dt = (f32(t->clock) - start) / 10.0f;
                du = 0.1f;
            } else {
                n = steps - 1;
                if (n != 0) {
                    const f32 fs = f32(steps);
                    dt = (f32(t->clock) - start) / fs;
                    du = 1.0f / fs;
                }
            }
            f32 time = start, u = 0.0f;
            Mat4 step;
            while (n != 0) {
                u = u + du;
                time = time + dt;
                --n;
                particle::motion_eval(u, &t->motion, &step);
                trail_ring_eval(u, &t->ring, def->shape.get());
                trail_emit(t, &step, time);
            }
            trail_ring_latest(&t->ring, def->shape.get());
        }
        trail_emit(t, &m, t->clock);
        if (!t->joined) {
            // a new strip: the first row's leading vertices sit on its trailing ones
            be<u32>* d = row_data(t, 0, first, cur & 1);
            for (s32 i = 0; i < s32(t->row_qwords) / 2; ++i, d += 8) {
                const u32 a = d[7], b = d[6], c = d[5], e = d[4];
                d[3] = a;
                d[0] = e;
                d[1] = c;
                d[2] = b;
            }
        }
        emitting = t->emitting;
    }
    t->joined = emitting;

    // rows older than the life expire
    const f32 oldest = f32(t->clock) - f32(def->life);
    s32 head = t->head[cur];
    if (f32(t->ages.get()[head]) < oldest) {
        while (s32(t->tail[cur]) != head) {
            trail_clear_row(t, head);
            head = next_row(t, head);
            if (!(f32(t->ages.get()[head]) < oldest)) break;
        }
    }
    t->head[cur] = head;

    // flag 1: the colour block's alpha words by age from the oldest row (0..128)
    if (u32(t->flags) & 1) {
        const s32 pairs = s32(t->row_qwords) / 2;
        const s32 end = t->tail[cur];
        if (end != head) {
            const f32 base = f32(t->ages.get()[head]);
            const f32 life = def->life;
            s32 prev = 0;
            for (s32 row = head;;) {
                const s32 a = to_int((f32(t->ages.get()[row]) - base) / life * 128.0f);
                be<u32>* d = row_data(t, 1, row, cur) + 3;
                for (s32 i = 0; i < pairs; ++i, d += 8) {
                    d[0] = bits(prev);
                    d[4] = bits(a);
                }
                row = next_row(t, row);
                if (row == end) break;
                prev = a;
            }
        }
    }
    // flag 2: the uv block's v words: 4096 for a new row down to 0 at the end of its life
    if (u32(t->flags) & 2) {
        const s32 pairs = s32(t->row_qwords) / 2;
        s32 row = t->head[cur];
        if (s32(t->tail[cur]) != row) {
            s32 prev = 0;
            for (;;) {
                const f32 age = (f32(t->clock) - f32(t->ages.get()[row])) / f32(def->life);
                const s32 v = to_int((1.0f - age) * 4096.0f);
                be<u32>* d = row_data(t, 3, row, cur) + 1;
                for (s32 i = 0; i < pairs; ++i, d += 8) {
                    d[0] = bits(prev);
                    d[4] = bits(v);
                }
                row = next_row(t, row);
                if (s32(t->tail[cur]) == row) break;
                prev = v;
            }
        }
    }
}

// @gow1 003a20f4
void* trail_alloc(void*, const ObjDef* def) {
    auto* t = static_cast<Trail*>(mem::heap_alloc(mem::heap_current(), sizeof(Trail), 0x10));
    trail_construct(t, reinterpret_cast<const TrailDef*>(def));
    return t;
}

}  // namespace gowc::engine
