// SuperMedo God of War Collection PC - decompiled GOW1: stream-serialize an EvalInputSlot
// (byte modes + knot payload) into a core writer.
#include "gow1/core/stream.h"
#include "gow1/component/knot_sort.h"
#include "gow1/fx/eval.h"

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

// @gow1 00271fe4 @gow2 00192d90  a pair of floats written (4 bytes each, big-endian)
void stream_write_f32_pair(const be<f32>* pair, core::Stream* w) {
    be<f32> t = f32(pair[0]);
    core::stream_write(w, &t, 4);
    t = f32(pair[1]);
    core::stream_write(w, &t, 4);
}

// stream_put's inlined byte write: flush when full, then store
static void put_byte(core::Stream* w, u8 b) {
    if (u32(w->used) >= u32(w->capacity)) core::stream_flush(w);
    w->total = u32(w->total) + 1;
    w->buffer.get()[u32(w->used)] = b;
    w->used = u32(w->used) + 1;
}

static s32 knot_count(const EvalSlotVec* s) {
    if (!s->begin.get()) return 0;
    return (s32(reinterpret_cast<const u8*>(s->end.get()) - reinterpret_cast<const u8*>(s->begin.get())) >> 3) *
           -0x55555555;
}

// Three header bytes (the low bytes of the two modes, the flag), the knots sorted first if needed, the
// count, then per knot its time and value (4 bytes each) and the two tangent pairs.
// @gow1 002ec31c @gow2 001ffd3c
void eval_input_slot_stream_write(EvalInputSlot* slot, core::Stream* w) {
    auto* s = reinterpret_cast<EvalSlotVec*>(slot);
    put_byte(w, u8(u32(s->mode_pre)));
    put_byte(w, u8(u32(s->mode_post)));
    put_byte(w, s->flag);
    if (s->live == 0) {
        s->live = 1;
        knot_sort(s->begin.get(), s->end.get(), knot_count(s));
    }
    be<s32> count = knot_count(s);
    core::stream_write(w, &count, 4);
    for (EvalKnot* k = s->begin.get(); k != s->end.get(); ++k) {
        be<f32> t = f32(k->t);
        core::stream_write(w, &t, 4);
        t = f32(k->v);
        core::stream_write(w, &t, 4);
        stream_write_f32_pair(reinterpret_cast<const be<f32>*>(&k->x2), w);
        stream_write_f32_pair(reinterpret_cast<const be<f32>*>(&k->x4), w);
    }
}

}  // namespace gowc::component
