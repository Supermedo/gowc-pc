// SuperMedo God of War Collection PC - decompiled GOW2: the trail definition (class 25 in GOW2, the hero's sword
// trail "MAT_swordtrail" made by player_bind2). GOW1's is class 30's payload kind 0x64 (src/gow1/engine/c30_factory.cpp
// trail_def_build 0x1499f8, 0x64 bytes); GOW2's is 0x8c bytes: the life is the source's own (no default), the flags
// come from the caller, and two colours / scales follow the identity matrix. Its trail object (0x180 bytes, trail.h's
// GOW2 layout): construct, reset and the alloc are GOW2's own; the object slots are shared (src/engine/engine/trail_slots.cpp).
//   +0x10 source +4   +0x14 life (source +0x6c)   +0x18 points   +0x1c flags   +0x20 points * vec4 (x16)
//   +0x24 identity matrix   +0x64 source +0x74..+0x80   +0x74 source +0x84..+0x90   +0x84 source +0x94   +0x88 +0x98
#include <cmath>

#include "gow1/engine/object.h"
#include "gow1/engine/camera.h"
#include "engine/engine/c30_objects.h"
#include "gow1/engine/c30_factory.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/heap_array.h"
#include "gow1/engine/material_pages.h"
#include "gow1/engine/trail.h"
#include "gow1/mem/heap.h"
#include "gow1/render/view.h"
#include "gow1/render/vu_batch.h"

extern "C" {
extern gowc::particle::MotionConfig g_006ba090;   // the motion configuration every trail shares (GOW1 0x563a6c)
extern gowc::be<gowc::f32> g_0056baf0;      // the frame step (60ths)
extern gowc::be<gowc::f32> g_0056bafc[];    // the time-scale groups' rates
}

namespace gowc::particle {
void motion_fit2(const EmitterMotion* m);   // 0x23f188 (src/gow2/particle/emitter_list2.cpp)
}

namespace gowc::engine {

f32 obj_time_rate2(ObjHdr* o, s32 group);   // 0x24be88 (class3_track2.cpp)

extern const C30ObjVt g_trail_vt;   // below (GOW2 0x5156d8)

namespace {
template <class T> T& at(void* p, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(p) + off); }
template <class T> const T& at(const void* p, u32 off) { return *reinterpret_cast<const T*>(static_cast<const u8*>(p) + off); }
}  // namespace

// @gow2 0023c238  (GOW1 trail_def_build 0x1499f8 with GOW2's longer definition) the trail definition's body from its
// source: the life, n points sampled evenly from the curve named at the source's +0x54 (each segment's rational
// cubic, divided by w, x16; none without a curve), an identity matrix, the flags and the source's colours
void trail_def_build2(u8* o, const u8* src, s32 n, u32 flags) {
    at<be<f32>>(o, 0x14) = f32(at<be<f32>>(src, 0x6c));
    const auto* name = reinterpret_cast<const char*>(src + 0x54);
    CameraCurve* curve = name[0] ? camera_curve_find(name) : nullptr;
    at<be<s32>>(o, 0x18) = n;
    void* pts = mem::alloc(u32(n) << 4);
    at<be<u32>>(o, 0x20) = addr_of(pts);
    auto* m = reinterpret_cast<be<f32>*>(o + 0x24);
    for (int k = 0; k < 16; ++k) m[k] = (k % 5 == 0) ? 1.0f : 0.0f;
    for (u32 k = 0; k < 4; ++k) at<be<f32>>(o, 0x64 + 4 * k) = f32(at<be<f32>>(src, 0x74 + 4 * k));
    at<be<u32>>(o, 0x1c) = flags;
    for (u32 k = 0; k < 4; ++k) at<be<u32>>(o, 0x74 + 4 * k) = u32(at<be<u32>>(src, 0x84 + 4 * k));
    at<be<u32>>(o, 0x88) = u32(at<be<u32>>(src, 0x98));
    at<be<u32>>(o, 0x84) = u32(at<be<u32>>(src, 0x94));
    if (!curve) return;
    for (s32 i = 0; i < s32(at<be<s32>>(o, 0x18)); ++i) {
        const u32 count = curve->count;
        const be<f32>* knots = curve->knots.get();
        const f32 t = (f32(i) * f32(knots[count - 1])) / f32(s32(at<be<s32>>(o, 0x18)) - 1);
        const f32 t2 = t * t, t3 = t * t2;
        u32 seg = 0;
        if (s32(count) > 1) {
            seg = count - 1;
            for (u32 j = 0; j + 1 < count; ++j) {
                if (f32(knots[j]) >= t) {
                    seg = j;
                    break;
                }
            }
        }
        const be<f32>* a = curve->segments.get()[seg].m;
        f32 v[4];
        for (int c = 0; c < 4; ++c)
            v[c] = std::fmaf(t, f32(a[8 + c]), std::fmaf(t3, f32(a[c]), t2 * f32(a[4 + c]))) + f32(a[12 + c]);
        const f32 inv = 1.0f / v[3];
        auto* out = reinterpret_cast<be<f32>*>(static_cast<u8*>(pts) + u32(i) * 16);
        out[3] = (v[3] * inv) * 16.0f;
        out[1] = (v[1] * inv) * 16.0f;
        out[2] = (v[2] * inv) * 16.0f;
        out[0] = (v[0] * inv) * 16.0f;
    }
}

// @gow2 0023c97c @gow2 0023c64c  (GOW1 trail_def_init 0x149f74) a trail definition from its source with n points and the flags
void trail_def_init2(u8* o, const u8* src, s32 n, u32 flags) {
    objdef_init_from(reinterpret_cast<ObjDef*>(o), reinterpret_cast<const ObjDefSrc*>(src), 0);
    at<be<u32>>(o, 0x10) = u32(at<be<u32>>(src, 4));
    trail_def_build2(o, src, n, flags);
}

// ---- the trail object

namespace {
// an empty vertex: zero position, the w word holding the bit pattern 0x8000 (a tiny denormal: "unused")
void clear_qwords2(be<u32>* q, s32 n) {
    for (s32 i = 0; i < n; ++i, q += 4) {
        q[3] = 0x8000u;
        q[0] = 0u;
        q[1] = 0u;
        q[2] = 0u;
    }
}
bool batch_active2(render::VuBatch* b) { return (u16(reinterpret_cast<ObjHdr*>(b)->state) & kObjStateActive) != 0; }
s32 batch_current_slot2(render::VuBatch* b) { return b->single == 0 ? 1 : 0; }
// fctiwz: truncation toward zero, saturating (NaN gives the most negative value)
s32 to_int2(f32 v) {
    if (!(v == v)) return s32(0x80000000u);
    if (v >= 2147483648.0f) return 0x7fffffff;
    if (v <= -2147483648.0f) return s32(0x80000000u);
    return s32(v);
}
}  // namespace

// @gow2 0027c3e4  (GOW1 c13_part_set_layer_mode 0x186fb0 over GOW2's materials: byte layer counts, layers from +0x54)
// every layer of every class 8 object of the part gets a draw mode in its two state words: 0, 1, 2, 4 put 1, 2, 8 or
// 0x10 into bits 32..36 of the first word (both words' bits 32..36 cleared first); 3 sets bit 40 of the first and
// clears it in the second; others leave them. Only changed layers are written; any change marks the pages dirty.
void c13_part_set_layer_mode2(u8* o, s32 mode) {
    auto* arr = ptr<HeapArray>(u32(at<be<u32>>(o, 0xd0)));
    if (u32(arr->count) == 0) return;
    bool changed = false;
    for (u32 i = 0; u32(arr->count) > i; ++i) {
        u8* e = ptr<u8>(u32(reinterpret_cast<be<u32>*>(arr->data.get())[i]));
        const s32 n = s8(e[0x40]);
        if (n != 0) {
            auto* layers = reinterpret_cast<be<u32>*>(e + 0x54);
            for (s32 j = n; j != 0; --j, ++layers) {
                auto* w = ptr<be<u64>>(u32(*layers));
                const u64 a0 = w[0], b0 = w[1];
                u64 a = a0, b = b0;
                constexpr u64 kField = 0x1f00000000ull;
                switch (u32(mode)) {
                case 0: a = (a0 & ~kField) | 0x100000000ull; b = b0 & ~kField; break;
                case 1: a = (a0 & ~kField) | 0x200000000ull; b = b0 & ~kField; break;
                case 2: a = (a0 & ~kField) | 0x800000000ull; b = b0 & ~kField; break;
                case 3: a = a0 | 0x10000000000ull; b = b0 & ~0x10000000000ull; break;
                case 4: a = (a0 & ~kField) | 0x1000000000ull; b = b0 & ~kField; break;
                default: break;
                }
                if (a != a0 || b != b0) {
                    changed = true;
                    w[0] = a;
                    w[1] = b;
                }
            }
            arr = ptr<HeapArray>(u32(at<be<u32>>(o, 0xd0)));
        }
    }
    if (changed) g_material_pages.dirty = 1u;
}

// @gow2 0023bff0  (GOW1 trail_reset 0x149808) points, motion, clock, rows and ages (-1) emptied, and every vertex
// record: with the batch active only the slot the next commit builds (and that slot remembered), otherwise both slots
void trail_reset(Trail* t) {
    const s32 qwords = s32(t->per_record) * s32(t->row_qwords);
    t->joined = 0u;
    particle::motion_reset(&t->motion);
    trail_ring_clear(&t->ring);
    t->clock = 0.0f;
    t->tail[0] = 0;
    t->_170 = -1;
    t->head[1] = 0;
    t->head[0] = 0;
    t->tail[1] = 0;
    for (s32 i = 0; i < s32(t->rows); ++i) t->ages.get()[i] = -1.0f;
    render::VuBatch* b = t->batch.get();
    if (batch_active2(b)) {
        for (s32 r = 0; r < s32(t->records); ++r) {
            b = t->batch.get();
            clear_qwords2(render::vu_batch_data(b, 0, 0, r, batch_current_slot2(b)), qwords);
        }
        t->slot = s32(s8(t->batch->single));
        return;
    }
    for (s32 r = 0; r < s32(t->records); ++r) {
        for (s32 slot = 0; slot < 2; ++slot)
            clear_qwords2(render::vu_batch_data(t->batch.get(), 0, 0, r, slot), qwords);
    }
}

// @gow2 0023d268 @gow2 0023ca0c  (GOW1 trail_construct 0x14a160) the node, the motion, the point ring, the definition's colour, then
// the class-23 batch: one material (the definition's +0x74 name, else MAT_trail1; a textured layer sets flag 2), two
// vertices a point, as many point rows a record as fit the VU buffer (0xf5 qwords less one per block), and records
// for life * 60 frames * 10 rows; then emptied (trail_reset)
void trail_construct2(Trail* t, const u8* def) {
    node_init(&t->node, reinterpret_cast<const ObjDef*>(def));
    t->vt = &g_c30_obj_base_vt;
    t->vt = &g_trail_vt;
    particle::motion_init(&t->motion, &g_006ba090);
    trail_ring_init(&t->ring, s32(at<be<s32>>(def, 0x18)));
    t->slot = -1;
    t->clock = 0.0f;
    t->flags = u32(at<be<u32>>(def, 0x1c));
    for (u32 i = 0; i < 4; ++i) t->color[i] = f32(at<be<f32>>(def, 0x64 + 4 * i));
    t->joined = 0u;
    t->emitting = 1u;
    void* mat = find_named(reinterpret_cast<const char*>(def + 0x74));
    if (!mat) mat = find_named("MAT_trail1");
    const auto* m = static_cast<const u8*>(mat);
    const s32 nl = s8(m[0x40]);
    for (s32 i = 0; i < nl; ++i) {
        const u8* l = ptr<u8>(u32(at<be<u32>>(m, 0x54 + 4 * u32(i))));
        if (u32(at<be<u32>>(l, 0x44)) != 0) {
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
    const s32 rows = s32(at<be<s32>>(def, 0x18)) * 2;
    t->row_qwords = rows;
    const s32 per = (0xf5 - blocks) / (blocks * rows);
    t->per_record = per;
    const s32 block_qwords = per * rows;
    const s32 frames = to_int2(f32(at<be<f32>>(def, 0x14)) * 60.0f);
    const s32 records = (frames * 10 + per - 1) / per;
    t->records = records;
    t->rows = records * per;
    t->ages = static_cast<be<f32>*>(mem::alloc(u32(s32(t->rows)) << 2));

    auto* d = static_cast<TrailBatchDef*>(mem::alloc(sizeof(TrailBatchDef)));
    d->def.id = 0x17;
    d->def._04 = 0;
    heap_array_init(&d->class8, &g_class8_array_vt, 1);
    d->records = t->records;
    *reinterpret_cast<be<u32>*>(&d->def.joint) = info_flags;
    d->def.xform = head_code2;
    d->head_field = head_field;
    d->_2c = u32(blocks) << 4;
    d->block_qwords = block_qwords;
    heap_array_push(&d->class8, addr_of(mat));
    ObjClass* c = obj_class_by_index(u16(u32(d->def.id) & 0xffff));
    auto* b = reinterpret_cast<render::VuBatch*>(c->vt->create(c, &d->def));
    t->batch = b;

    // drawn in the blended pass: bits 0x804 of both masks cleared, 0x20000 and 0x1000 moved to the first
    auto* bits = reinterpret_cast<be<u64>*>(reinterpret_cast<u8*>(b) + 0xc0);
    bits[0] = u64(bits[0]) & ~0x804ull;
    bits[1] = u64(bits[1]) & ~0x804ull;
    bits = reinterpret_cast<be<u64>*>(reinterpret_cast<u8*>(t->batch.get()) + 0xc0);
    bits[0] = (u64(bits[0]) | 0x20000ull) & ~4ull;
    bits[1] = u64(bits[1]) & ~0x20004ull;
    bits = reinterpret_cast<be<u64>*>(reinterpret_cast<u8*>(t->batch.get()) + 0xc0);
    bits[0] = u64(bits[0]) | 0x1000ull;
    bits[1] = u64(bits[1]) & ~0x1000ull;
    *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(t->batch.get()) + 0xd4) = 3;
    c13_part_set_layer_mode2(reinterpret_cast<u8*>(t->batch.get()), 2);

    for (s32 r = 0; r < s32(t->records); ++r) {
        for (s32 slot = 0; slot < 2; ++slot)
            clear_qwords2(render::vu_batch_data(t->batch.get(), 0, 0, r, slot), block_qwords);
    }
    trail_reset(t);
}

// @gow2 004319f0  (GOW1 trail_alloc 0x3a20f4) the trail factory's (0x517ce0) slot 1: a trail on the current heap
void* trail_alloc2(void*, const ObjDef* def) {
    auto* t = static_cast<Trail*>(mem::heap_alloc(mem::heap_current(), sizeof(Trail), 0x10));
    trail_construct2(t, reinterpret_cast<const u8*>(def));
    return t;
}

const C30ObjVt g_trail_vt = {   // @gow2 005156d8 (GOW1 0x4d49e0)
    trail_dtor, trail_destroy, trail_on_activate, trail_on_deactivate, c30_obj_nop,
};

// @gow2 0023be78  (GOW1 trail_set_color 0x149768, the batch at +0x178) the ribbon's colour: its batch's node colour (+0xb0)
void trail_set_color2(Trail* t, f32 r, f32 g, f32 b, f32 a) {
    auto* c = reinterpret_cast<be<f32>*>(reinterpret_cast<u8*>(t->batch.get()) + 0xb0);
    c[0] = r;
    c[3] = f32(c[3]);
    c[1] = g;
    c[2] = b;
    reinterpret_cast<be<f32>*>(reinterpret_cast<u8*>(t->batch.get()) + 0xb0)[3] = a;
}

// @gow2 0041986c  (GOW1 trail_frame 0x381f5c) a frame of the trail. GOW2's changes:
//   - the step: flag 4 takes the trail's own +0x15c, else the owner's time rate (obj_time_rate2 group 0), with no
//     owner the time-scale group 0 rate x the frame step; flag 4 is cleared at the end;
//   - the other slot's rows are copied over only when the slot used last frame (+0x170) is not this one, and from
//     that slot (trail_sync_slot's GOW2 form); +0x170 then becomes this slot;
//   - the emitting matrix is in the batch's space (the world matrix x the batch node's inverse world matrix);
//   - a row expires at age >= life (GOW1: >), and the colour block's alpha runs from the expiry time with the
//     trail's alpha (colour +0x158) x 128 (GOW1: from the oldest row, x 128);
//   - when both slots are empty the clock goes back to 0.
void trail_frame2(Trail* t) {
    auto* def = reinterpret_cast<const TrailDef*>(t->node.def.get());
    const s32 cur = batch_current_slot2(t->batch.get());
    const s32 last_slot = t->_170;
    const s32 block_qwords = s32(t->per_record) * s32(t->row_qwords);
    if (s32(t->slot) >= 0) {
        for (s32 r = 0; r < s32(t->records); ++r)
            clear_qwords2(render::vu_batch_data(t->batch.get(), 0, 0, r, t->slot), block_qwords);
        t->slot = -1;
    }
    const f32 start = t->clock;
    f32 dt;
    if (u32(t->flags) & 4) {
        dt = at<be<f32>>(t, 0x15c);
    } else if (ObjHdr* owner = reinterpret_cast<ObjHdr*>(t->node.owner.get())) {
        dt = obj_time_rate2(owner, 0);
    } else {
        dt = f32(g_0056bafc[0]) * f32(g_0056baf0);
    }
    t->clock = dt + start;
    if (last_slot != cur) {
        const bool full = trail_sync_slot(t, 0);
        if (u32(t->flags) & 1) trail_sync_slot(t, 1);
        if (u32(t->flags) & 2) trail_sync_slot(t, 3);
        const s32 last = t->tail[last_slot];
        t->tail[cur] = last;
        if (full) {
            t->head[cur] = (last + 1) % s32(t->rows);
            trail_clear_row(t, last);
        }
    }

    Mat4 m;
    if (t->node.owner)
        node_get_world(&t->node, &m);
    else
        m = def->local;
    {   // into the batch node's space
        auto* bn = reinterpret_cast<WorldNode*>(t->batch.get());
        const Mat4* bw = &bn->local;
        if (s16(bn->joint) != kJointNone) {
            if (u64(bn->stamp) != u64(g_xform_stamp)) node_update_world(bn, g_xform_stamp);
            bw = &bn->world;
        }
        Mat4 inv, r;
        render::mat4_inverse_affine(&inv, bw);
        render::mat4_mul(&r, &m, &inv);
        m = r;
    }
    particle::motion_add_time(&t->motion, dt);
    particle::motion_push(&t->motion, &m);
    trail_ring_push(&t->ring, def->shape.get());

    u32 emitting = t->emitting;
    if (emitting) {
        const s32 first = t->tail[cur];
        const s32 steps = particle::motion_steps(&t->motion);
        if (steps > 0) {
            s32 n;
            f32 sdt, du;
            particle::motion_fit2(&t->motion);
            trail_ring_fit(&t->ring);
            if (steps > 9) {
                n = 9;
                sdt = (f32(t->clock) - start) / 10.0f;
                du = 0.1f;
            } else {
                n = steps - 1;
                const f32 fs = f32(steps);
                sdt = (f32(t->clock) - start) / fs;
                du = 1.0f / fs;
            }
            if (n != 0) {
                f32 time = start, u = 0.0f;
                Mat4 step;
                do {
                    u = u + du;
                    time = time + sdt;
                    --n;
                    particle::motion_eval(u, &t->motion, &step);
                    trail_ring_eval(u, &t->ring, def->shape.get());
                    trail_emit(t, &step, time);
                } while (n != 0);
            }
            trail_ring_latest(&t->ring, def->shape.get());
        }
        trail_emit(t, &m, t->clock);
        if (!t->joined) {
            // a new strip: the first row's leading vertices sit on its trailing ones
            be<u32>* d = render::vu_batch_data(t->batch.get(), 0, (first % s32(t->per_record)) * s32(t->row_qwords),
                                               first / s32(t->per_record), cur & 1);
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

    // rows at the end of their life expire
    const f32 oldest = f32(t->clock) - f32(def->life);
    const auto age_of = [t](s32 row) { return f32(t->ages.get()[row]); };
    const auto next = [t](s32 row) { return (row + 1) % s32(t->rows); };
    const auto data = [t, cur](s32 kind, s32 row) {
        const s32 per = t->per_record;
        return render::vu_batch_data(t->batch.get(), kind, (row % per) * s32(t->row_qwords), row / per, cur);
    };
    s32 head = t->head[cur];
    if (age_of(head) - oldest <= 0.0f && s32(t->tail[cur]) != head) {
        do {
            trail_clear_row(t, head);
            head = next(head);
        } while (age_of(head) - oldest <= 0.0f && s32(t->tail[cur]) != head);
    }
    t->head[cur] = head;
    const s32 end = t->tail[cur];
    if (end != head) {
        const s32 pairs = s32(t->row_qwords) / 2;
        const f32 life = def->life;
        // flag 1: the colour block's alpha words by age (the trail's alpha x 128 at a full life)
        if (u32(t->flags) & 1) {
            const f32 scale = f32(t->color[3]) * 128.0f;
            s32 prev = 0;
            for (s32 row = head;;) {
                const s32 a = to_int2(scale * ((age_of(row) - oldest) / life));
                be<u32>* d = data(1, row) + 3;
                for (s32 i = 0; i < pairs; ++i, d += 8) {
                    d[0] = u32(prev);
                    d[4] = u32(a);
                }
                row = next(row);
                if (row == end) break;
                prev = a;
            }
        }
        // flag 2: the uv block's v words: 4096 for a new row down to 0 at the end of its life
        if (u32(t->flags) & 2) {
            s32 row = t->head[cur];
            if (s32(t->tail[cur]) != row) {
                s32 prev = 0;
                for (;;) {
                    const f32 age = (f32(t->clock) - age_of(row)) / life;
                    const s32 v = to_int2((1.0f - age) * 4096.0f);
                    be<u32>* d = data(3, row) + 1;
                    for (s32 i = 0; i < pairs; ++i, d += 8) {
                        d[0] = u32(prev);
                        d[4] = u32(v);
                    }
                    row = next(row);
                    if (s32(t->tail[cur]) == row) break;
                    prev = v;
                }
            }
        }
    }
    if (s32(t->head[0]) == s32(t->tail[0]) && s32(t->head[1]) == s32(t->tail[1])) t->clock = 0.0f;
    t->_170 = cur;
    t->flags = u32(t->flags) & ~4u;
}

// @gow2 0041a1ec  (GOW1 trail_list_update 0x382714, with GOW2's trail_frame2) the trails' list frame: paused ones
// skipped, killed ones deactivated (the class's slot), the others run their frame
static void trail_list_update2(C30TypeList* l, ObjClass* c) {
    for (ObjLink* link = l->head.get(); link;) {
        auto* hdr = reinterpret_cast<ObjHdr*>(reinterpret_cast<u8*>(link) - 8);
        link = link->next.get();
        const u16 state = hdr->state;
        if (state & kObjStatePaused) continue;
        if (state & (kObjStateKill | kObjStateDestroy)) {
            c->vt->deactivate(c, hdr);
            continue;
        }
        trail_frame2(hdr ? reinterpret_cast<Trail*>(reinterpret_cast<u8*>(hdr) - 8) : nullptr);
    }
}
static const C30ListVt g_trail_list_vt2 = {reinterpret_cast<void (*)()>(trail_list_update2)};   // @gow2 005156f8

// @gow2 0023bebc @gow2 0042dfc0  (GOW1 c30_list_alloc_4a00 0x1497ac) the trails' type list (factory 0x517ce0's slot 2;
// 0x42dfc0 is the slot's wrapper)
void* trail_list_alloc2() { return c30_list_alloc(&g_trail_list_vt2); }

}  // namespace gowc::engine
