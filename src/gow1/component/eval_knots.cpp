// SuperMedo God of War Collection PC - decompiled GOW1: EvalInputSlot knot vector push and the
// serialize-relocate helper that patches begin/end/cap into an already-written header.
#include "gow1/component/knot_sort.h"
#include "gow1/fx/eval.h"

#include <cstring>

#include "gow1/mem/heap.h"

namespace gowc::component {

using fx::EvalInputSlot;

struct EvalKnot {
    be<f32> t;
    be<f32> v;
    be<f32> x2;
    be<f32> x3;
    be<f32> x4;
    be<f32> x5;
};
GOWC_SIZE(EvalKnot, 0x18);

struct EvalSlotVec {
    be<u32> mode_pre;
    be<u32> mode_post;
    u8 flag;
    u8 live;
    u8 _0a[2];
    u8 _0c[8];
    bep<EvalKnot> begin;
    bep<EvalKnot> end;
    bep<EvalKnot> cap;
};
GOWC_SIZE(EvalSlotVec, 0x20);

using fx::EvalBinWriter;   // gow1/fx/eval.h

static EvalSlotVec* as_slot(EvalInputSlot* s) { return reinterpret_cast<EvalSlotVec*>(s); }

static s32 knot_count(EvalKnot* begin, EvalKnot* end) {
    if (!begin) return 0;
    return (s32(reinterpret_cast<u8*>(end) - reinterpret_cast<u8*>(begin)) >> 3) * -0x55555555;
}

static u32 bytes_for_knots(u32 n) {
    return (n & 0x7ffffffu) * 0x20u + (n & 0x1fffffffu) * u32(-8);
}

static void store_be_u32(u8* dst, u32 v) {
    dst[0] = u8(v >> 24);
    dst[1] = u8(v >> 16);
    dst[2] = u8(v >> 8);
    dst[3] = u8(v);
}

static void copy_knot(EvalKnot* dst, const f32* src) {
    dst->t = src[0];
    dst->v = src[1];
    dst->x2 = src[2];
    dst->x3 = src[3];
    dst->x4 = src[4];
    dst->x5 = src[5];
}


// @gow1 002edaa8 @gow2 002014c8
void eval_input_slot_push(EvalInputSlot* slot, f32* knot /*[6]*/) {
    auto* s = as_slot(slot);
    EvalKnot* begin = s->begin.get();
    EvalKnot* end = s->end.get();

    if (begin) {
        u32 span = u32(reinterpret_cast<u8*>(end) + 0x17 - reinterpret_cast<u8*>(begin));
        if (span > 0x2e && knot[0] < f32((end - 1)->t)) s->live = 0;
    }

    if (begin) {
        s32 cap_n = knot_count(begin, s->cap.get());
        s32 live_n = knot_count(begin, end);
        if (u32(live_n) < u32(cap_n)) {
            copy_knot(end, knot);
            s->end = end + 1;
            return;
        }
        if (live_n == 0x0aaaaaaa) {
            knot_vec_xlen(reinterpret_cast<u8*>(slot) + 0x10);
            return;
        }
        s32 need = live_n + 1;
        if (u32(need) <= u32(cap_n)) {
            copy_knot(end, knot);
            s->end = end + 1;
            return;
        }
    }

    u32 nbytes;
    s32 live_n = begin ? knot_count(begin, end) : 0;
    if (!begin) {
        nbytes = 0x18;
    } else {
        u32 old_cap = u32(knot_count(begin, s->cap.get()));
        u32 grow = old_cap >> 1;
        u32 new_cap = 0;
        if (old_cap <= 0x0aaaaaaa - grow) new_cap = grow + old_cap;
        nbytes = bytes_for_knots(new_cap);
        if (new_cap < u32(live_n + 1)) nbytes = bytes_for_knots(u32(live_n + 1));
    }

    auto* neu = static_cast<EvalKnot*>(mem::alloc_aligned(nbytes & ~7u, 4));
    EvalKnot* dst = neu;
    for (EvalKnot* p = begin; p != end; ++p, ++dst) *dst = *p;
    copy_knot(dst, knot);

    if (begin) mem::free_checked(begin);
    s32 new_live = live_n + 1;
    s->cap = reinterpret_cast<EvalKnot*>(reinterpret_cast<u8*>(neu) + (nbytes & ~7u));
    s->begin = neu;
    s->end = neu + new_live;
}

// @gow1 002ed028 @gow2 00200a48
// Write the knot array into `w` and patch begin/end/cap at header offset `hdr_off`.
void eval_input_slot_serialize_vec(EvalInputSlot* slot, EvalBinWriter* w, u32 hdr_off) {
    auto* s = as_slot(slot);
    EvalKnot* begin = s->begin.get();
    if (!begin) {
        u8* base = w->buf.get() + hdr_off;
        store_be_u32(base + 0x14, 0);
        store_be_u32(base + 0x18, 0);
        store_be_u32(base + 0x1c, 0);
        return;
    }

    EvalKnot* end = s->end.get();
    EvalKnot* cap = s->cap.get();
    s32 live = knot_count(begin, end);
    u32 cur = u32(w->cursor);

    if (live == 0) {
        u32 span = u32(reinterpret_cast<u8*>(cap) - reinterpret_cast<u8*>(begin));
        if ((span + 0x17u) < 0x2fu) {
            u8* base = w->buf.get() + hdr_off;
            store_be_u32(base + 0x14, 0);
            store_be_u32(base + 0x18, 0);
            store_be_u32(base + 0x1c, 0);
            return;
        }
        while ((cur & 3) != 0) {
            w->buf.get()[cur] = 0xcd;
            cur = u32(w->cursor) + 1;
            w->cursor = cur;
        }
        for (u32 n = span & ~7u; n != 0; --n) {
            w->buf.get()[cur] = 0xcd;
            cur = u32(w->cursor) + 1;
            w->cursor = cur;
        }
    } else {
        while ((cur & 3) != 0) {
            w->buf.get()[cur] = 0xcd;
            cur = u32(w->cursor) + 1;
            w->cursor = cur;
        }
        u32 nbytes = u32(reinterpret_cast<u8*>(end) - reinterpret_cast<u8*>(begin)) & ~7u;
        std::memcpy(w->buf.get() + cur, begin, nbytes);
        w->cursor = cur + nbytes;
        s32 spare = knot_count(begin, cap) - live;
        u32 pad = bytes_for_knots(u32(spare)) & ~7u;
        u32 c2 = u32(w->cursor);
        for (; pad != 0; --pad) {
            w->buf.get()[c2] = 0xcd;
            c2 = u32(w->cursor) + 1;
            w->cursor = c2;
        }
    }

    u32 reloc = u32(w->base);
    u8* hdr = w->buf.get() + hdr_off;
    store_be_u32(hdr + 0x14, cur + reloc);
    u32 live_bytes = u32(reinterpret_cast<u8*>(end) - reinterpret_cast<u8*>(begin)) & ~7u;
    store_be_u32(hdr + 0x18, live_bytes + reloc + cur);
    u32 cap_bytes = u32(reinterpret_cast<u8*>(cap) - reinterpret_cast<u8*>(begin)) & ~7u;
    store_be_u32(hdr + 0x1c, cap_bytes + reloc + cur);
}

}  // namespace gowc::component
