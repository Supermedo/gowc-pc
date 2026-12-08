// SuperMedo God of War Collection PC - decompiled GOW1: EvalInputSlot stream readers
// (0x2ed454 / 0x2edeac / 0x2ee550). Mirror of the stream writer at 0x2ec31c.
#include "gow1/component/knot_sort.h"
#include "gow1/fx/eval.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::component {

using fx::EvalInputSlot;
using core::Reader;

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


static u32 bytes_for_knots(u32 n) {
    return (n & 0x7ffffffu) * 0x20u + (n & 0x1fffffffu) * u32(-8);
}

static s32 knot_count(EvalKnot* begin, EvalKnot* end) {
    if (!begin) return 0;
    return (s32(reinterpret_cast<u8*>(end) - reinterpret_cast<u8*>(begin)) >> 3) * -0x55555555;
}

static u8 read_u8(Reader* r) {
    if (u32(r->pos) == u32(r->end)) {
        u8 b = 0;
        core::reader_read(r, &b, 1);
        return b;
    }
    r->total = u32(r->total) + 1;
    u8 b = r->buf.get()[u32(r->pos)];
    r->pos = u32(r->pos) + 1;
    return b;
}

static void read_knot(Reader* r, EvalKnot* dst) {
    be<f32> tv[2]{};
    core::reader_read(r, &tv[0], 4);
    core::reader_read(r, &tv[1], 4);
    be<f32> ab[2]{}, cd[2]{};
    core::read_vec2(ab, r);
    core::read_vec2(cd, r);
    dst->t = f32(tv[0]);
    dst->v = f32(tv[1]);
    dst->x2 = f32(ab[0]);
    dst->x3 = f32(ab[1]);
    dst->x4 = f32(cd[0]);
    dst->x5 = f32(cd[1]);
}

static void reserve(EvalSlotVec* s, u32 need) {
    if (need >= 0x0aaaaaab) {
        knot_vec_xlen(reinterpret_cast<u8*>(s) + 0x10);
        return;
    }
    u32 have = 0;
    if (s->begin.get()) have = u32(knot_count(s->begin.get(), s->cap.get()));
    if (have >= need) return;

    auto* neu = static_cast<EvalKnot*>(mem::alloc_aligned(bytes_for_knots(need), 4));
    EvalKnot* begin = s->begin.get();
    EvalKnot* end = s->end.get();
    EvalKnot* dst = neu;
    for (EvalKnot* p = begin; p != end; ++p, ++dst) *dst = *p;
    u32 live_bytes = 0;
    if (begin) {
        mem::free_checked(begin);
        live_bytes = u32(reinterpret_cast<u8*>(end) - reinterpret_cast<u8*>(begin)) & ~7u;
    }
    s->begin = neu;
    s->end = reinterpret_cast<EvalKnot*>(reinterpret_cast<u8*>(neu) + live_bytes);
    s->cap = reinterpret_cast<EvalKnot*>(reinterpret_cast<u8*>(neu) + bytes_for_knots(need));
}

static void push_knot(EvalSlotVec* s, const EvalKnot& k) {
    EvalKnot* begin = s->begin.get();
    EvalKnot* end = s->end.get();
    if (!begin) {
        auto* neu = static_cast<EvalKnot*>(mem::alloc_aligned(0x18, 4));
        *neu = k;
        s->begin = neu;
        s->end = neu + 1;
        s->cap = neu + 1;
        return;
    }
    s32 live = knot_count(begin, end);
    s32 cap = knot_count(begin, s->cap.get());
    if (u32(live) < u32(cap)) {
        *end = k;
        s->end = end + 1;
        return;
    }
    if (live == 0x0aaaaaaa) {
        knot_vec_xlen(reinterpret_cast<u8*>(s) + 0x10);
        return;
    }
    u32 old_cap = u32(cap);
    u32 grow = old_cap >> 1;
    u32 new_cap = 0;
    if (old_cap <= 0x0aaaaaaa - grow) new_cap = grow + old_cap;
    u32 nbytes = bytes_for_knots(new_cap);
    if (new_cap < u32(live + 1)) nbytes = bytes_for_knots(u32(live + 1));

    auto* neu = static_cast<EvalKnot*>(mem::alloc_aligned(nbytes & ~7u, 4));
    EvalKnot* dst = neu;
    for (EvalKnot* p = begin; p != end; ++p, ++dst) *dst = *p;
    *dst = k;
    mem::free_checked(begin);
    s->begin = neu;
    s->end = neu + live + 1;
    s->cap = reinterpret_cast<EvalKnot*>(reinterpret_cast<u8*>(neu) + (nbytes & ~7u));
}

static void read_header_and_knots(EvalSlotVec* s, Reader* r, bool clear_vector) {
    u8 b0 = read_u8(r);
    u8 b1 = read_u8(r);
    u8 b2 = read_u8(r);
    s->mode_pre = b0;
    s->mode_post = b1;
    s->flag = b2 != 0 ? 1 : 0;   // (byte)(-(u64)b2 >> 0x3f)
    s->live = 1;

    if (clear_vector) {
        s->begin = nullptr;
        s->end = nullptr;
        s->cap = nullptr;
    } else if (s->end.get() != s->begin.get()) {
        s->end = s->begin.get();   // reuse capacity, drop live knots
    }

    be<u32> count{};
    core::reader_read(r, &count, 4);
    u32 n = u32(count);
    reserve(s, n);
    for (u32 i = 0; i < n; ++i) {
        EvalKnot k{};
        read_knot(r, &k);
        push_knot(s, k);
    }
}

// @gow1 002ed454 @gow2 00200e74 @gow1 002ee550 @gow2 00201f70
void eval_input_slot_read(EvalInputSlot* slot, Reader* r) {
    read_header_and_knots(reinterpret_cast<EvalSlotVec*>(slot), r, /*clear_vector=*/true);
}

// @gow1 002edeac @gow2 002018cc
void eval_input_slot_read_reuse(EvalInputSlot* slot, Reader* r) {
    read_header_and_knots(reinterpret_cast<EvalSlotVec*>(slot), r, /*clear_vector=*/false);
}

}  // namespace gowc::component
