// SuperMedo God of War Collection PC - decompiled GOW1: EvalInputSlot extrapolation (0x2ecc24).
#include "gow1/fx/eval.h"

#include <cmath>

namespace gowc::ps3std {
f64 modf_d(f64 x, f64* iptr);   // sdk/ps3std/math_round.cpp (0x319774)
}

namespace gowc::component {

using fx::EvalInputSlot;

struct EvalKnot {
    be<f32> t;
    be<f32> v;
    be<f32> in_dt;    // 0x08 the pre slope (in_dv / in_dt), used by linear pre-extrapolation
    be<f32> in_dv;    // 0x0c
    be<f32> out_dt;   // 0x10 the post slope (out_dv / out_dt)
    be<f32> out_dv;   // 0x14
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

struct EvalCache;
f32 eval_input_slot_evaluate(f32 x, EvalInputSlot* slot, void* a, EvalCache* cache);

static s32 knot_count(EvalKnot* begin, EvalKnot* end) {
    if (!begin) return 0;
    return (s32(reinterpret_cast<u8*>(end) - reinterpret_cast<u8*>(begin)) >> 3) * -0x55555555;
}

// @gow1 002ecc24 @gow2 00200644  the value of a key list outside its time range: `which` != 0 before the first key (mode
// +0), 0 after the last (mode +4). Modes: 1 linear by the end key's slope, 2 cycle, 3 cycle with offset
// (the end-to-end value change times the cycle count), 4 ping-pong (odd cycles mirrored).
// (PS3 arguments: slot r3, x f1, which r5, cache r6.)
f32 eval_input_slot_extrapolate(EvalInputSlot* slot, f32 x, s32 which, EvalCache* cache) {
    auto* s = reinterpret_cast<EvalSlotVec*>(slot);
    EvalKnot* begin = s->begin.get();
    s32 n = knot_count(begin, s->end.get());
    if (!begin || n == 0) return 0.0f;
    EvalKnot* last = begin + (n - 1);
    const f32 t0 = f32(begin->t);
    const f32 t1 = f32(last->t);
    f32 span = t1 - t0;
    if (std::fabs(0.0f - span) < 1.1920929e-07f) return f32(begin->v);

    f64 cycles;
    f64 frac = x > t1 ? ps3std::modf_d(f32((x - t1) / span), &cycles) : ps3std::modf_d(f32((x - t0) / span), &cycles);
    cycles = std::fabs(cycles) + 1.0;
    f32 d = std::fabs(f32(frac)) * span;   // how far into its cycle x is
    f64 unused;

    if (which != 0) {
        u32 mode = s->mode_pre;
        if (mode == 4) {
            d = f32(ps3std::modf_d(cycles * 0.5, &unused)) == 0.0f ? t1 - d : d + t0;
        } else if (mode - 2 <= 1) {
            d = t1 - d;
        } else if (mode == 1) {
            if (f32(begin->in_dt) == 0.0f) return f32(begin->v);
            return f32(begin->v) - (t0 - x) * f32(begin->in_dv) / f32(begin->in_dt);
        }
        f32 y = eval_input_slot_evaluate(d, slot, nullptr, cache);
        if (u32(s->mode_pre) != 3) return y;
        return y - f32(f64(f32(last->v) - f32(begin->v)) * cycles);
    }
    u32 mode = s->mode_post;
    if (mode == 4) {
        d = f32(ps3std::modf_d(cycles * 0.5, &unused)) == 0.0f ? d + t0 : t1 - d;
    } else if (mode - 2 <= 1) {
        d = d + t0;
    } else if (mode == 1) {
        if (f32(last->out_dt) == 0.0f) return f32(last->v);
        return f32(last->v) + (x - t1) * f32(last->out_dv) / f32(last->out_dt);
    }
    f32 y = eval_input_slot_evaluate(d, slot, nullptr, cache);
    if (u32(s->mode_post) != 3) return y;
    return y + f32(f64(f32(last->v) - f32(begin->v)) * cycles);
}

}  // namespace gowc::component
