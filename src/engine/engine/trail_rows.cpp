// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: the trail's row helpers (moved from
// src/gow1/engine/trail.cpp). GOW2's copies are the same code over trail.h's GOW2 layout, with two
// changes: its row clear also sets the row's age to -1, and its slot copy takes the other slot from the trail's
// +0x170 word instead of the current slot's partner.
#include <cmath>

#include "gow1/engine/trail.h"
#include "gow1/render/vu_batch.h"

namespace gowc::engine {

namespace {

// (the same small helpers as trail.cpp's)
// an empty vertex: zero position, the w word holding the bit pattern 0x8000 (a tiny denormal: "unused")
void clear_qwords(be<u32>* q, s32 n) {
    for (s32 i = 0; i < n; ++i, q += 4) {
        q[3] = 0x8000u;
        q[0] = 0u;
        q[1] = 0u;
        q[2] = 0u;
    }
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

// @gow1 0014b350 @gow2 0023bf18  a row's positions emptied in the slot the next commit builds (GOW2: and its age
// set to -1)
void trail_clear_row(Trail* t, s32 row) {
    clear_qwords(row_data(t, 0, row, batch_current_slot(t->batch.get())), s32(t->row_qwords));
#if GOWC_GAME == 2
    t->ages.get()[row] = -1.0f;
#endif
}

// @gow1 0014b0d8 @gow2 0023df78  the rows the other slot got after this slot's tail copied over (one block kind); true when
// the copy ran over this slot's head, or (nothing to copy) when this slot's head is its tail
bool trail_sync_slot(Trail* t, s32 kind) {
    const s32 cur = batch_current_slot(t->batch.get());
#if GOWC_GAME == 2
    const s32 other = t->_170;   // GOW2: the slot kept in the trail (not the current one's partner)
#else
    const s32 other = cur ^ 1;
#endif
    if (s32(t->head[other]) == s32(t->tail[other])) return false;
    const s32 head = t->head[cur];
    s32 row = t->tail[cur];
    bool passed = false;
    if (s32(t->tail[other]) != row) {
        for (;;) {
            const be<u32>* src = row_data(t, kind, row, other);
            be<u32>* dst = row_data(t, kind, row, cur);
            for (s32 i = 0; i < s32(t->row_qwords); ++i) {
                const u32 a = src[i * 4 + 1], b = src[i * 4 + 0], c = src[i * 4 + 3];
                dst[i * 4 + 2] = u32(src[i * 4 + 2]);
                dst[i * 4 + 3] = c;
                dst[i * 4 + 0] = b;
                dst[i * 4 + 1] = a;
            }
            if (head == row) passed = true;
            row = next_row(t, row);
            if (s32(t->tail[other]) == row) break;
        }
        if (passed) return true;
    }
    return head == row;
}

// @gow1 0014b408 @gow2 0023d94c  one row at `time`: the shape's points through matrix m (fixed point; the first point's w is
// 0x8000, the strip break), joined to the previous row; then the colour (flag 1) and the across-uv (flag 2)
void trail_emit(Trail* t, const Mat4* m, f32 time) {
    const auto* def = reinterpret_cast<const TrailDef*>(t->node.def.get());
    const s32 cur = batch_current_slot(t->batch.get());
    const s32 row = t->tail[cur];
    s32 prev = row - 1;
    if (prev < 0) prev = s32(t->rows) - 1;
    const s32 head = t->head[cur];
    t->tail[cur] = next_row(t, row);
    if (head == s32(t->tail[cur])) {
        trail_clear_row(t, head);
        t->head[cur] = next_row(t, s32(t->head[cur]));
    }
    t->ages.get()[row] = time;
    const s32 pairs = s32(t->row_qwords) / 2;
    {
        const be<u32>* from = row_data(t, 0, prev, cur);
        be<u32>* to = row_data(t, 0, row, cur);
        const be<f32>* p = def->shape.get();
        const be<f32>* r0 = m->m + 0 * 4;
        const be<f32>* r1 = m->m + 1 * 4;
        const be<f32>* r2 = m->m + 2 * 4;
        const be<f32>* r3 = m->m + 3 * 4;
        for (s32 i = 0; i < pairs; ++i, p += 4) {
            const be<u32>* f = from + i * 8;
            be<u32>* d = to + i * 8;
            d[0] = u32(f[4]);
            d[1] = u32(f[5]);
            d[2] = u32(f[6]);
            d[3] = u32(f[7]);
            const f32 x = p[0], y = p[1], z = p[2], w = p[3];
            u32 vw = 0x8000u;
            if (i != 0)
                vw = bits(to_int(std::fmaf(w, f32(r3[3]), std::fmaf(z, f32(r2[3]), std::fmaf(x, f32(r0[3]), f32(r1[3]) * y)))));
            const s32 vx = to_int(std::fmaf(w, f32(r3[0]), std::fmaf(z, f32(r2[0]), std::fmaf(x, f32(r0[0]), f32(r1[0]) * y))));
            const s32 vy = to_int(std::fmaf(w, f32(r3[1]), std::fmaf(z, f32(r2[1]), std::fmaf(x, f32(r0[1]), f32(r1[1]) * y))));
            const s32 vz = to_int(std::fmaf(w, f32(r3[2]), std::fmaf(z, f32(r2[2]), std::fmaf(x, f32(r0[2]), f32(r1[2]) * y))));
            d[4] = bits(vx);
            d[5] = bits(vy);
            d[6] = bits(vz);
            d[7] = vw;
        }
    }
    if (u32(t->flags) & 1) {
        const be<u32>* from = row_data(t, 1, prev, cur);
        be<u32>* to = row_data(t, 1, row, cur);
        u32 c[4];
        for (int k = 0; k < 4; ++k) c[k] = bits(to_int(f32(t->color[k]) * 128.0f));
        for (s32 i = 0; i < pairs; ++i) {
            const be<u32>* f = from + i * 8;
            be<u32>* d = to + i * 8;
            d[0] = u32(f[4]);
            d[1] = u32(f[5]);
            d[2] = u32(f[6]);
            d[3] = u32(f[7]);
            d[4] = c[0];
            d[5] = c[1];
            d[6] = c[2];
            d[7] = c[3];
        }
    }
    if (u32(t->flags) & 2) {
        const be<u32>* from = row_data(t, 3, prev, cur);
        be<u32>* to = row_data(t, 3, row, cur);
        if (pairs > 0) {
            const f32 last = f32(pairs - 1);
            for (s32 i = 0; i < pairs; ++i) {
                const be<u32>* f = from + i * 8;
                be<u32>* d = to + i * 8;
                d[0] = u32(f[4]);
                d[1] = u32(f[5]);
                d[2] = u32(f[6]);
                d[3] = u32(f[7]);
                d[4] = bits(to_int(f32(i) / last * 4096.0f));
                d[5] = 0u;
                d[6] = 0u;
                d[7] = 0u;
            }
        }
    }
}

}  // namespace gowc::engine
