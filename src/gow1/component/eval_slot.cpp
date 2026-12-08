// SuperMedo God of War Collection PC - decompiled GOW1: EvalInputSlot clear/serialize/construct
// and the cubic segment helpers used by FX spline evaluators.
#include "gow1/component/knot_sort.h"
#include "gow1/fx/eval.h"

#include <cmath>
#include <cstring>

#include "gow1/mem/heap.h"

namespace gowc::component {

using fx::EvalInputSlot;

using fx::EvalBinWriter;   // gow1/fx/eval.h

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
    be<u32> mode_pre;    // +0x00
    be<u32> mode_post;   // +0x04
    u8 flag;             // +0x08
    u8 live;             // +0x09
    u8 _0a[2];
    u8 _0c[8];
    bep<EvalKnot> begin; // +0x14
    bep<EvalKnot> end;   // +0x18
    bep<EvalKnot> cap;   // +0x1c
};
GOWC_SIZE(EvalSlotVec, 0x20);
static_assert(sizeof(EvalSlotVec) == sizeof(EvalInputSlot), "slot layout");

static EvalSlotVec* as_slot(EvalInputSlot* s) { return reinterpret_cast<EvalSlotVec*>(s); }

static s32 knot_count(EvalKnot* begin, EvalKnot* end) {
    if (!begin) return 0;
    return (s32(reinterpret_cast<u8*>(end) - reinterpret_cast<u8*>(begin)) >> 3) * -0x55555555;
}

static u32 bytes_for_knots(s32 n) {
    return u32(n & 0x7ffffff) * 0x20u + u32(n & 0x1fffffff) * u32(-8);
}

static void pad_cd(EvalBinWriter* w) {
    u32 cur = u32(w->cursor);
    while ((cur & 3) != 0) {
        w->buf.get()[cur] = 0xcd;
        cur = u32(w->cursor) + 1;
        w->cursor = cur;
    }
}

static void store_be_u32(u8* dst, u32 v) {
    dst[0] = u8(v >> 24);
    dst[1] = u8(v >> 16);
    dst[2] = u8(v >> 8);
    dst[3] = u8(v);
}

extern "C" {
}
s32 poly_roots_interval(f32* coeffs, s32 deg, f32 lo, s32 include_lo, f32 hi, s32 include_hi,
                        f32* roots);   // poly_roots.cpp

// @gow1 002eb064 @gow2 001fea84 @gow1 002eb5ec @gow2 001ff00c
void eval_input_slot_clear(EvalInputSlot* slot) {
    auto* s = as_slot(slot);
    if (s->begin.get()) mem::free_checked(s->begin.get());
    s->cap = nullptr;
    s->begin = nullptr;
    s->end = nullptr;
}

// @gow1 002eb0b4 @gow2 001fead4
void eval_input_slot_serialize(EvalInputSlot* slot, EvalBinWriter* w) {
    pad_cd(w);
    u32 at = u32(w->cursor);
    std::memcpy(w->buf.get() + at, slot, 0x20);
    u32 arr = at + 0x20;
    w->cursor = arr;

    auto* s = as_slot(slot);
    EvalKnot* begin = s->begin.get();
    if (!begin) {
        store_be_u32(w->buf.get() + at + 0x14, 0);
        store_be_u32(w->buf.get() + at + 0x18, 0);
        store_be_u32(w->buf.get() + at + 0x1c, 0);
        return;
    }

    EvalKnot* end = s->end.get();
    EvalKnot* cap = s->cap.get();
    s32 live = knot_count(begin, end);
    u32 cur = arr;

    if (live == 0) {
        u32 span = u32(reinterpret_cast<u8*>(cap) - reinterpret_cast<u8*>(begin));
        if ((span + 0x17u) < 0x2fu) {
            store_be_u32(w->buf.get() + at + 0x14, 0);
            store_be_u32(w->buf.get() + at + 0x18, 0);
            store_be_u32(w->buf.get() + at + 0x1c, 0);
            return;
        }
        pad_cd(w);
        cur = u32(w->cursor);
        for (u32 n = span & ~7u; n != 0; --n) {
            w->buf.get()[u32(w->cursor)] = 0xcd;
            cur = u32(w->cursor) + 1;
            w->cursor = cur;
        }
    } else {
        pad_cd(w);
        cur = u32(w->cursor);
        u32 nbytes = u32(reinterpret_cast<u8*>(end) - reinterpret_cast<u8*>(begin)) & ~7u;
        // Keep `cur` as the array start for relocs (memcpy advances cursor only).
        std::memcpy(w->buf.get() + cur, begin, nbytes);
        w->cursor = cur + nbytes;
        s32 spare = knot_count(begin, cap) - live;
        u32 pad = bytes_for_knots(spare) & ~7u;
        u32 c2 = u32(w->cursor);
        for (; pad != 0; --pad) {
            w->buf.get()[c2] = 0xcd;
            c2 = u32(w->cursor) + 1;
            w->cursor = c2;
        }
        // `cur` remains array start (ghidra uVar11).
    }

    u32 reloc = u32(w->base);
    store_be_u32(w->buf.get() + at + 0x14, cur + reloc);
    u32 live_bytes =
        begin ? (u32(reinterpret_cast<u8*>(end) - reinterpret_cast<u8*>(begin)) & ~7u) : 0u;
    store_be_u32(w->buf.get() + at + 0x18, live_bytes + reloc + cur);
    u32 cap_bytes =
        begin ? (u32(reinterpret_cast<u8*>(cap) - reinterpret_cast<u8*>(begin)) & ~7u) : 0u;
    store_be_u32(w->buf.get() + at + 0x1c, cap_bytes + reloc + cur);
}

// @gow1 002eb63c @gow2 001ff05c
void cubic_clamp_complement(f32* a, f32* b) {
    constexpr f32 kEps = 1.1920929e-07f;
    constexpr f32 kThresh = 1.3333334f;
    *b = 1.0f - *b;
    if (*a < 0.0f) *a = 0.0f;
    if (*b < 0.0f) *b = 0.0f;
    f32 bb = *b;
    f32 x = *a;
    if ((x > 1.0f || bb > 1.0f) &&
        (x * (x - 2.0f + bb) + bb * (bb - 2.0f) + 1.0f + kEps > 0.0f)) {
        if (x + kEps < kThresh) {
            f32 d2 = x - 2.0f;
            f32 s = f32(std::sqrt(f64(d2 * d2 + (x - 1.0f) * (x - 1.0f) * -4.0f)));
            f32 lo = (s - d2) * 0.5f;
            if (lo < bb + kEps) {
                f32 v = lo - kEps;
                *b = 1.0f - v;
                return;
            }
            f32 hi = (-d2 - s) * 0.5f + kEps;
            if (bb < hi) bb = hi;
        } else {
            *a = 1.333333f;
            bb = 0.333333f;
        }
    }
    *b = 1.0f - bb;
}

struct CubicSeg {
    u8 _00[9];
    u8 linear;   // +0x09
    u8 _0a[2];
    be<f32> t0;  // +0x0c
    be<f32> t1;  // +0x10
    be<f32> u0;  // +0x14
    be<f32> u1;  // +0x18
    be<f32> u2;  // +0x1c
    be<f32> u3;  // +0x20
    be<f32> c0;  // +0x24
    be<f32> c1;  // +0x28
    be<f32> c2;  // +0x2c
    be<f32> c3;  // +0x30
};

static f32 horner3(f32 t, f32 c0, f32 c1, f32 c2, f32 c3) {
    return ((t * c3 + c2) * t + c1) * t + c0;
}

// @gow1 002ebdac @gow2 001ff7cc
f32 cubic_seg_eval(f32 x, CubicSeg* seg) {
    f32 t0 = f32(seg->t0);
    f32 t1 = f32(seg->t1);
    f32 u = 0.0f;
    if (f64(x) != f64(t0)) {
        if (f64(x) == f64(t1))
            u = 1.0f;
        else
            u = (x - t0) / (t1 - t0);
    }
    if (seg->linear == 0) {
        // Solve TIME(u') - u = 0 with TIME coeffs at +0x14..+0x20.
        f32 coeffs[4] = {f32(seg->u0) - u, f32(seg->u1), f32(seg->u2), f32(seg->u3)};
        f32 roots[10];
        u = poly_roots_interval(coeffs, 3, 0.0f, 1, 1.0f, 1, roots) == 1 ? roots[0] : 0.0f;
    }
    return horner3(u, f32(seg->c0), f32(seg->c1), f32(seg->c2), f32(seg->c3));
}

// @gow1 002ebedc @gow2 001ff8fc
// (PS3: r3 is an unused object pointer, seg r4, t r5, v r6)
void cubic_seg_fit(CubicSeg* seg, f32* t /*[4]*/, f32* v /*[4]*/) {
    f32 t0 = t[0];
    f32 span = t[3] - t0;
    if (span == 0.0f) return;

    f32 u1 = (t[1] - t0) / span;   // puVar12
    f32 u2 = (t[2] - t0) / span;   // puVar13
    seg->linear = (u1 == 0.33333334f && u2 == 0.6666667f) ? 1 : 0;

    f32 a = (0.0f <= u1) ? u1 : 0.0f;   // puVar9
    f32 c = 1.0f;                        // puVar11
    f32 b = 0.0f;                        // puVar10
    if (u2 <= 1.0f) {
        b = 1.0f - u2;
        c = u2;
    }

    f32 p2, p3, p4;
    if (a <= 1.0f && -1.0f <= c) {
        f32 d = (c - a) - a;
        p2 = a + a + a;
        p3 = (b - (c - a)) - d;
        p4 = d + d + d;
    } else {
        if (a < 0.0f) a = 0.0f;
        if (b >= 0.0f) c = b;

        if (a > 1.0f || c > 1.0f) {
            constexpr f32 kEps = 1.1920929e-07f;
            f32 f6 = a - 2.0f;
            if (f6 + c * a + (c - 2.0f) * c + 1.0f + kEps <= 0.0f) {
                c = 1.0f - c;
                f32 dd = c - a;
                b = 1.0f - c;
                p2 = a + a + a;
                f32 f7 = dd - a;
                p3 = (b - dd) - f7;
                p4 = f7 + f7 + f7;
            } else if (!(a + kEps < 1.3333334f)) {
                p2 = 3.9999998f;
                a = 1.333333f;
                c = 0.6666668f;
                b = 0.33333325f;
                p3 = 2.9999995f;
                p4 = -5.999999f;
            } else {
                f32 s = f32(std::sqrt(f64(f6 * f6 + (a - 1.0f) * (a - 1.0f) * -4.0f)));
                f32 lo = (s - f6) * 0.5f;
                if (lo < c + kEps) {
                    c = 1.0f - (lo - kEps);
                    p2 = a + a + a;
                    f32 dd = c - a;
                    b = 1.0f - c;
                    f32 f7 = dd - a;
                    p3 = (b - dd) - f7;
                    p4 = f7 + f7 + f7;
                } else {
                    f32 hi = (-f6 - s) * 0.5f + kEps;
                    if (c < hi) c = hi;
                    c = 1.0f - c;
                    f32 dd = c - a;
                    b = 1.0f - c;
                    p2 = a + a + a;
                    f32 f7 = dd - a;
                    p3 = (b - dd) - f7;
                    p4 = f7 + f7 + f7;
                }
            }
        } else {
            c = 1.0f - c;
            f32 dd = c - a;
            b = 1.0f - c;
            p2 = a + a + a;
            f32 f7 = dd - a;
            p3 = (b - dd) - f7;
            p4 = f7 + f7 + f7;
        }
    }

    if (u1 != a) {
        t[1] = span * a + t0;
        if (u1 != 0.0f) v[1] = v[0] + ((v[1] - v[0]) * a) / u1;
        t0 = t[0];
    }
    if (u2 != c) {
        t[2] = span * c + t0;
        if (u2 != 1.0f) v[2] = v[3] - ((v[3] - v[2]) * b) / (1.0f - u2);
        t0 = t[0];
    }

    seg->t0 = t0;
    seg->t1 = t[3];
    seg->u3 = p3;
    seg->u2 = p4;
    seg->u1 = p2;
    seg->u0 = 0.0f;

    f32 v2 = v[2];
    f32 d21 = v2 - v[1];
    f32 d10 = v[1] - v[0];
    seg->c0 = v[0];
    seg->c1 = d10 + d10 + d10;
    f32 d = d21 - d10;
    seg->c3 = ((v[3] - v2) - d21) - d;
    seg->c2 = d + d + d;
}

// @gow1 002ec2b8 @gow2 001ffcd8
void eval_input_slot_shrink_to_fit(EvalInputSlot* slot) {
    auto* s = as_slot(slot);
    if (s->live != 0) return;
    s->live = 1;
    knot_sort(s->begin.get(), s->end.get(), knot_count(s->begin.get(), s->end.get()));
}

// @gow1 002ed3fc @gow2 00200e1c @gow1 002ed428 @gow2 00200e48
void eval_input_slot_construct(EvalInputSlot* slot, u8 flag, void* a, void* b) {
    auto* s = as_slot(slot);
    s->mode_pre = u32(reinterpret_cast<uintptr_t>(a));
    s->mode_post = u32(reinterpret_cast<uintptr_t>(b));
    s->cap = nullptr;
    s->flag = flag;
    s->live = 1;
    s->begin = nullptr;
    s->end = nullptr;
}

}  // namespace gowc::component

