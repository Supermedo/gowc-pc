// SuperMedo God of War Collection PC - decompiled GOW1: EvalInputSlot spline evaluate (0x2ec60c).
#include "gow1/component/knot_sort.h"
#include "gow1/fx/eval.h"

#include <cmath>

namespace gowc::component {

using fx::EvalInputSlot;

struct EvalKnot {
    be<f32> t;   // +0x00
    be<f32> v;   // +0x04
    be<f32> x2;  // +0x08
    be<f32> x3;  // +0x0c
    be<f32> x4;  // +0x10
    be<f32> x5;  // +0x14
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

struct EvalCache {
    be<u32> index;      // +0x00
    be<u32> cached_ix;  // +0x04
    u8 linear;          // +0x08
    u8 time_linear;    // +0x09  (CubicSeg::linear)
    u8 _0a[2];
    be<f32> t0;         // +0x0c
    be<f32> t1;         // +0x10
    be<f32> u0;         // +0x14
    be<f32> u1;         // +0x18
    be<f32> u2;         // +0x1c
    be<f32> u3;         // +0x20
    be<f32> c0;         // +0x24
    be<f32> c1;         // +0x28
    be<f32> c2;         // +0x2c
    be<f32> c3;         // +0x30
};

struct CubicSeg;  // eval_slot.cpp
void cubic_seg_fit(CubicSeg* seg, f32* t, f32* v);
f32 cubic_seg_eval(f32 x, CubicSeg* seg);

f32 eval_input_slot_extrapolate(EvalInputSlot* slot, f32 x, s32 which, EvalCache* cache);   // 0x2ecc24

static s32 knot_count(EvalKnot* begin, EvalKnot* end) {
    if (!begin) return 0;
    return (s32(reinterpret_cast<u8*>(end) - reinterpret_cast<u8*>(begin)) >> 3) * -0x55555555;
}

static EvalKnot* at(EvalKnot* begin, u32 i) { return begin + i; }

// @gow1 002ec60c @gow2 0020002c
f32 eval_input_slot_evaluate(f32 x, EvalInputSlot* slot, void* /*unused*/, EvalCache* cache) {
    auto* s = reinterpret_cast<EvalSlotVec*>(slot);
    if (s->live == 0) {
        s->live = 1;
        knot_sort(s->begin.get(), s->end.get(), knot_count(s->begin.get(), s->end.get()));
    }

    EvalKnot* begin = s->begin.get();
    if (!begin) return 0.0f;
    s32 n = knot_count(begin, s->end.get());
    if (n == 0) return 0.0f;

    if (f64(x) < f64(f32(begin->t))) {
        if (u32(s->mode_pre) == 0) return f32(begin->v);
        return eval_input_slot_extrapolate(slot, x, 1, cache);
    }

    EvalKnot* last = at(begin, u32(n - 1));
    if (f64(f32(last->t)) < f64(x)) {
        if (u32(s->mode_post) == 0) return f32(last->v);
        return eval_input_slot_extrapolate(slot, x, 0, cache);
    }

    u32 ix = u32(cache->index);
    u32 hi = u32(n - 1);

    if (ix == 0xffffffffu) {
        u32 lo = 0;
        u32 r = hi;
        EvalKnot* k = begin;
        while (s32(lo) <= s32(r)) {
            u32 mid = (lo + r) >> 1;
            k = at(begin, mid);
            if (f64(x) < f64(f32(k->t))) {
                r = mid - 1;
            } else if (f64(x) <= f64(f32(k->t))) {
                cache->index = mid;
                return f32(k->v);
            } else {
                lo = mid + 1;
            }
            ix = lo;
        }
        if (ix == 0) {
            cache->index = 0;
            return f32(begin->v);
        }
        if (ix == u32(n)) {
            cache->index = 0;
            return f32(at(begin, u32(n - 1))->v);
        }
    } else {
        if (ix > hi || !(f64(x) > f64(f32(at(begin, ix)->t)))) {
            if (s32(ix) > 0 && f64(x) < f64(f32(at(begin, ix)->t))) {
                EvalKnot* prev = at(begin, ix - 1);
                f64 pt = f64(f32(prev->t));
                if (pt == f64(x)) {
                    cache->index = ix - 2;
                    return f32(prev->v);
                }
                if (pt < f64(x)) goto have_segment;
            }
            cache->index = 0xffffffffu;
            return eval_input_slot_evaluate(x, slot, nullptr, cache);
        }
        ix = ix + 1;
        EvalKnot* k = at(begin, ix);
        if (f64(x) == f64(f32(k->t))) {
            cache->index = ix;
            return f32(k->v);
        }
        if (!(f64(f32(k->t)) > f64(x))) {
            cache->index = 0xffffffffu;
            return eval_input_slot_evaluate(x, slot, nullptr, cache);
        }
    }

have_segment:
    u32 seg = ix - 1;
    if (u32(cache->cached_ix) != seg) {
        constexpr f32 kEps = 1.192093e-07f;
        cache->index = seg;
        cache->cached_ix = seg;
        EvalKnot* a = at(begin, seg);
        EvalKnot* b = at(begin, seg + 1);

        if (std::fabs(f32(a->x4)) < kEps && std::fabs(f32(a->x5)) < kEps) {
            cache->linear = 1;
        } else if (s->flag == 0) {
            // Hermite setup (TOC scales 3.0 / 2.0 approximate the inlined path).
            constexpr f32 k3 = 3.0f;
            constexpr f32 k2 = 2.0f;
            cache->linear = 0;
            f32 t0 = f32(a->t);
            f32 t1 = f32(b->t);
            f32 dt = t1 - t0;
            f32 dv = f32(b->v) - f32(a->v);
            f32 m0 = f32(a->x5) * k3;   // left tangent contribution
            f32 m1;
            f32 left = f32(a->x4) * k3 + t0 - t0;
            if (left == 0.0f)
                m0 = 0.0f;  // TOC “huge” sentinel path collapsed
            else
                m0 = (f32(a->x5) * k3 + f32(a->v) - f32(a->v)) / left;

            f32 right = t1 - (f32(b->x2) * k2 + t1);
            if (right == 0.0f)
                m1 = 0.0f;
            else
                m1 = (f32(b->v) - (f32(b->x3) * k2 + f32(b->v))) / right;

            cache->t0 = t0;
            cache->u1 = m0;  // slope
            cache->c0 = f32(a->v);
            f32 inv = 1.0f / (dt * dt);
            cache->c2 = inv * (((m0 * dt + m1 * dt) - dv) - dv) / dt;
            cache->c1 = inv * (((dv + dv + dv) - m0 * dt) - m0 * dt - m1 * dt);
            (void)dv;
        } else {
            cache->linear = 0;
            f32 ts[4] = {f32(a->t), f32(a->x2), f32(b->x2), f32(b->t)};
            f32 vs[4] = {f32(a->v), f32(a->x3), f32(b->x3), f32(b->v)};
            cubic_seg_fit(reinterpret_cast<CubicSeg*>(cache), ts, vs);
        }
    }

    if (cache->linear) return f32(at(begin, u32(cache->index))->v);

    if (s->flag == 0) {
        f32 dx = x - f32(cache->t0);
        return ((dx * f32(cache->c2) + f32(cache->c1)) * dx + f32(cache->u1)) * dx + f32(cache->c0);
    }
    return cubic_seg_eval(x, reinterpret_cast<CubicSeg*>(cache));
}

}  // namespace gowc::component
