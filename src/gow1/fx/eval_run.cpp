// SuperMedo God of War Collection PC - decompiled GOW1: the effect evaluators' per-particle functions and the
// out-of-line constructors of the evaluator classes (0x27ef78-0x284618). The class files (fx/c*.cpp)
// hold each class's layout, vtable, loader and serializer; this file holds what runs per particle: the
// evaluate slot (+0x20: a float in f1, or a vector / colour written through an out pointer), the birth stamp
// (+0x1c: initial values written into the particle's state block) and a few small helper slots.
//
// Conventions (shared with sound/param_eval.cpp, whose functions fill the other slots of the same
// vtables): out vectors / colours are native f32[3] / f32[4] buffers; the particle's state block (ctx->base +
// the offset an evaluator reserved when it was made) holds native floats, except the time stamps
// param_eval_stamp copies raw (big-endian) from ctx->time. The context's words are big-endian.
#include <bit>
#include <cmath>
#include <cstring>

#include "gow1/core/trig.h"
#include "gow1/fx/eval.h"
#include "gow1/fx/eval_run.h"
#include "gow1/fx/fx_vtables.h"
#include "gow1/libm/libm.h"
#include "gow1/render/color.h"

namespace gowc::component {
f32* catmull_eval4(f32 t, f32* out, f32* p0, f32* p1, f32* p2, f32* p3);   // 0x2eef84
f32 eval_input_slot_evaluate(f32 x, fx::EvalInputSlot* slot, void* unused, struct EvalCache* cache);   // 0x2ec60c
void eval_input_slot_construct(fx::EvalInputSlot* slot, u8 flag, void* a, void* b);                   // 0x2ed3fc
}

namespace gowc::fx {

namespace {

template <class T>
T& fld(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }

f32 ff(void* self, u32 off) { return fld<be<f32>>(self, off); }

// the evaluator held by the SharedPtr at self+off
EvalBase* child(void* self, u32 off) { return ptr<EvalBase>(u32(fld<be<u32>>(self, off))); }

// a child's evaluate (slot +0x20) as a float / vector / colour
f32 eval_f(void* self, u32 off, EvalRunCtx* c) {
    using Fn = f32 (*)(EvalBase*, EvalRunCtx*);
    EvalBase* e = child(self, off);
    return reinterpret_cast<Fn>(e->vt->slot_20)(e, c);
}
void eval_v(f32* out, void* self, u32 off, EvalRunCtx* c) {
    using Fn = void (*)(f32*, EvalBase*, EvalRunCtx*);
    EvalBase* e = child(self, off);
    reinterpret_cast<Fn>(e->vt->slot_20)(out, e, c);
}
// a child's birth stamp (slot +0x1c) / its slot +0x0c, when the SharedPtr holds one
void stamp_if(void* self, u32 off, EvalRunCtx* c) {
    using Fn = void (*)(EvalBase*, EvalRunCtx*);
    if (EvalBase* e = child(self, off)) reinterpret_cast<Fn>(e->vt->slot_1c)(e, c);
}
void slot0c_if(void* self, u32 off) {
    using Fn = void (*)(EvalBase*);
    if (EvalBase* e = child(self, off)) reinterpret_cast<Fn>(e->vt->slot_0c)(e);
}

// the particle's state block at the evaluator's offset (+off holds the offset)
f32* state_at(void* self, u32 off, EvalRunCtx* c) {
    return ptr<f32>(u32(c->base) + u32(fld<be<u32>>(self, off)));
}

// the particle random generator: an LCG on the seed ctx->rng points at; 28 random bits
u32 rng_bits(EvalRunCtx* c) {
    be<u32>* seed = c->rng.get();
    const u32 u = u32(*seed) * 0x41c64e6du + 0x3039u;
    *seed = u;
    return u & 0xfffffffu;
}
constexpr f32 kRngScale = std::bit_cast<f32>(0x31800000u);   // 2^-28
constexpr f32 kDegToRad = std::bit_cast<f32>(0x3c8efa35u);   // pi / 180
constexpr f32 kEpsilon = std::bit_cast<f32>(0x34000000u);    // FLT_EPSILON
// lo + (hi - lo) * a random 0..1 (fmuls, then fmadds)
f32 rng_range(EvalRunCtx* c, f32 lo, f32 hi) {
    const f32 r = f32(s32(rng_bits(c))) * kRngScale;
    return std::fmaf(r, hi - lo, lo);
}
// mid + range * a random -1..1 (fmsubs, fadds, fmadds)
f32 rng_spread(EvalRunCtx* c, f32 mid, f32 range) {
    f32 r = std::fmaf(f32(s32(rng_bits(c))), kRngScale, -0.5f);
    r = r + r;
    return std::fmaf(r, range, mid);
}

// the state-block reservation of the constructors (the factories' eval_reserve)
u32 reserve(be<u32>* cursor, u32 size) {
    const u32 at = (u32(*cursor) + 3) & ~3u;
    *cursor = at + size;
    return at;
}

// a spline evaluation's fresh cache (only the words the PS3 code sets)
struct SplineCache {
    be<s32> index, cached_ix;   // 0x00 -1
    u8 linear, time_linear;     // 0x08 0
    u8 _0a[2];
    be<f32> t0, t1;             // 0x0c 0
    u8 _14[0x20];
};
static_assert(sizeof(SplineCache) == 0x34);
f32 spline_at(f32 x, void* slot) {
    SplineCache k;
    k.index = -1;
    k.cached_ix = -1;
    k.linear = 0;
    k.time_linear = 0;
    k.t0 = 0.0f;
    k.t1 = 0.0f;
    return component::eval_input_slot_evaluate(x, static_cast<EvalInputSlot*>(slot), nullptr,
                                               reinterpret_cast<component::EvalCache*>(&k));
}

void set_vt(void* self, const EvalVt& vt) { reinterpret_cast<EvalBase*>(self)->vt = &vt; }
void zero_words(void* self, u32 from, u32 to) {
    for (u32 o = from; o < to; o += 4) fld<be<u32>>(self, o) = 0;
}

}  // namespace

// =========================================================================================================
// out-of-line constructors (the factories inline the same code; these copies have no callers)

// @gow1 0027ef78 @gow2 0019f7c8
void cve_gaussian_random_construct(void* self) { set_vt(self, g_cve_gaussian_random_vt); zero_words(self, 4, 0x14); }

// @gow1 0027efa0 @gow2 0019f7f0
void cve_math_operator_construct(void* self) {
    set_vt(self, g_cve_math_operator_vt);
    fld<be<u32>>(self, 0x08) = 0;
    fld<be<u32>>(self, 0x0c) = 0;
    fld<be<u32>>(self, 0x04) = 2;
    fld<be<u32>>(self, 0x14) = 0;
    fld<be<u32>>(self, 0x10) = 0;
}

// @gow1 0027efd0 @gow2 0019f820
void cve_build_from_float_construct(void* self) { set_vt(self, g_cve_build_from_float_vt); zero_words(self, 4, 0xc); }

// @gow1 0027efe8 @gow2 0019f838
void cve_spline_vector_construct(void* self) {
    set_vt(self, g_cve_spline_vector_vt);
    component::eval_input_slot_construct(&fld<EvalInputSlot>(self, 0x04), 0, nullptr, nullptr);
    component::eval_input_slot_construct(&fld<EvalInputSlot>(self, 0x24), 0, nullptr, nullptr);
    component::eval_input_slot_construct(&fld<EvalInputSlot>(self, 0x44), 0, nullptr, nullptr);
    fld<be<u32>>(self, 0x64) = 0;
    fld<be<u32>>(self, 0x68) = 0;
}

// @gow1 0027f07c @gow2 0019f8cc
void cve_circle_tangent_construct(void* self) { set_vt(self, g_cve_circle_tangent_vt); zero_words(self, 4, 0x24); }

// @gow1 0027f0bc @gow2 0019f90c
void cve_circle_construct(void* self) { set_vt(self, g_cve_circle_vt); zero_words(self, 4, 0x24); }

// @gow1 0027f0fc @gow2 0019f94c  (12 bytes of state: the initial vector)
void cve_initial_random_construct(void* self, be<u32>* cursor) {
    set_vt(self, g_cve_initial_random_vt);
    fld<be<u32>>(self, 0x04) = 0;
    fld<be<u32>>(self, 0x08) = 0;
    fld<be<u32>>(self, 0x0c) = reserve(cursor, 0xc);
}

// @gow1 0027f130 @gow2 0019f980
void cve_random_construct(void* self) { set_vt(self, g_cve_random_vt); zero_words(self, 4, 0xc); }

// @gow1 0027f148 @gow2 0019f998
void cve_build_vector_construct(void* self) { set_vt(self, g_cve_build_vector_vt); zero_words(self, 4, 0x1c); }

// @gow1 0027fa88 @gow2 001a02d8
void cfe_timestep_construct(void* self, be<u32>* cursor) {
    set_vt(self, g_cfe_timestep_vt);
    fld<be<f32>>(self, 0x04) = 1.0f;
    fld<be<u32>>(self, 0x08) = 0;
    fld<be<u32>>(self, 0x0c) = reserve(cursor, 4);
}

// @gow1 0027fabc @gow2 001a030c
void cfe_accumulate_construct(void* self, be<u32>* cursor) {
    set_vt(self, g_cfe_accumulate_vt);
    fld<be<f32>>(self, 0x0c) = 1.0f;
    fld<be<u32>>(self, 0x04) = 0;
    fld<be<u32>>(self, 0x08) = 0;
    fld<be<u32>>(self, 0x14) = 0;
    fld<be<u32>>(self, 0x18) = reserve(cursor, 4);
    fld<be<u32>>(self, 0x10) = 0;
    fld<be<u32>>(self, 0x1c) = reserve(cursor, 4);
}

// @gow1 0027fb1c @gow2 001a036c
void cfe_follow_value_construct(void* self, be<u32>* cursor) {
    set_vt(self, g_cfe_follow_value_vt);
    fld<be<u32>>(self, 0x04) = 0;
    fld<be<u32>>(self, 0x08) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    fld<be<u32>>(self, 0x14) = reserve(cursor, 4);
    fld<be<u32>>(self, 0x0c) = 0;
    fld<be<u32>>(self, 0x18) = reserve(cursor, 4);
}

// @gow1 0027fb74 @gow2 001a03c4
void cfe_initial_random_binary_construct(void* self, be<u32>* cursor) {
    set_vt(self, g_cfe_initial_random_binary_vt);
    zero_words(self, 4, 0x14);
    fld<be<u32>>(self, 0x14) = reserve(cursor, 4);
}

// @gow1 0027fbb4 @gow2 001a0404
void cfe_keep_initial_construct(void* self, be<u32>* cursor) {
    set_vt(self, g_cfe_keep_initial_vt);
    fld<be<u32>>(self, 0x04) = 0;
    fld<be<u32>>(self, 0x08) = 0;
    fld<be<u32>>(self, 0x0c) = reserve(cursor, 4);
}

// @gow1 0027fbe8 @gow2 001a0438
void cfe_initial_gaussian_random_construct(void* self, be<u32>* cursor) {
    set_vt(self, g_cfe_initial_gaussian_random_vt);
    zero_words(self, 4, 0x14);
    fld<be<u32>>(self, 0x14) = reserve(cursor, 4);
}

// @gow1 0027fc28 @gow2 001a0478
void cfe_initial_gaussian_random_s_construct(void* self, be<u32>* cursor) {
    set_vt(self, g_cfe_initial_gaussian_random_s_vt);
    fld<be<f32>>(self, 0x08) = 1.0f;
    fld<be<u32>>(self, 0x04) = 0;
    fld<be<u32>>(self, 0x0c) = reserve(cursor, 4);
}

// @gow1 0027fc5c @gow2 001a04ac
void cfe_initial_random_vs_construct(void* self, be<u32>* cursor) {
    set_vt(self, g_cfe_initial_random_vs_vt);
    fld<be<f32>>(self, 0x08) = 0.5f;
    fld<be<f32>>(self, 0x04) = 0.5f;
    fld<be<u32>>(self, 0x0c) = reserve(cursor, 4);
}

// @gow1 0027fc8c @gow2 001a04dc
void cfe_initial_random_v_construct(void* self, be<u32>* cursor) {
    set_vt(self, g_cfe_initial_random_v_vt);
    zero_words(self, 4, 0x14);
    fld<be<u32>>(self, 0x14) = reserve(cursor, 4);
}

// @gow1 0027fccc @gow2 001a051c
void cfe_initial_random_s_construct(void* self, be<u32>* cursor) {
    set_vt(self, g_cfe_initial_random_s_vt);
    fld<be<f32>>(self, 0x08) = 1.0f;
    fld<be<u32>>(self, 0x04) = 0;
    fld<be<u32>>(self, 0x0c) = reserve(cursor, 4);
}

// @gow1 0027fd00 @gow2 001a0550
void cfe_sample_and_hold_construct(void* self, be<u32>* cursor) {
    set_vt(self, g_cfe_sample_and_hold_vt);
    fld<be<u32>>(self, 0x04) = 0;
    fld<be<u32>>(self, 0x08) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    fld<be<u32>>(self, 0x1c) = reserve(cursor, 4);
    fld<be<u32>>(self, 0x0c) = 0;
    fld<be<u32>>(self, 0x18) = 0;
    fld<be<u32>>(self, 0x14) = 0;
    fld<be<u32>>(self, 0x20) = reserve(cursor, 4);
}

// @gow1 002800f4 @gow2 001a0944
void cmpve_velocity_damp_construct(void* self) {
    set_vt(self, g_cmpve_velocity_damp_vt);
    zero_words(self, 4, 0x14);
    fld<be<u32>>(self, 0x18) = 0;
    fld<be<u32>>(self, 0x1c) = 0;
    fld<u8>(self, 0x15) = 0;
    fld<be<u32>>(self, 0x24) = 0;
    fld<u8>(self, 0x14) = 0;
    fld<be<u32>>(self, 0x20) = 0;
}

// @gow1 0028013c @gow2 001a098c
void cmpve_attractor_construct(void* self) { set_vt(self, g_cmpve_attractor_vt); zero_words(self, 4, 0x20); }

// @gow1 00280174 @gow2 001a09c4
void cmpve_turbulence_construct(void* self) { set_vt(self, g_cmpve_turbulence_vt); zero_words(self, 4, 0x1c); }

// @gow1 002801a8 @gow2 001a09f8
void cmpve_swirl_construct(void* self) {
    set_vt(self, g_cmpve_swirl_vt);
    zero_words(self, 4, 0x1c);
    fld<u8>(self, 0x21) = 0;
    fld<u8>(self, 0x20) = 1;
    fld<be<u32>>(self, 0x28) = 0;
    fld<be<u32>>(self, 0x1c) = 0;
    fld<be<u32>>(self, 0x24) = 0;
}

// @gow1 002801f8 @gow2 001a0a48
void cmpve_gravity_construct(void* self) { set_vt(self, g_cmpve_gravity_vt); zero_words(self, 4, 0xc); }

// @gow1 0028059c @gow2 001a0dec
void cve_const_construct(void* self) {
    fld<be<u32>>(self, 0x04) = 0;
    set_vt(self, g_cve_const_vt);
    fld<be<u32>>(self, 0x0c) = 0;
    fld<be<u32>>(self, 0x08) = 0;
}

// @gow1 00280c70 @gow2 001a14c0
void cepve_disc_construct(void* self) { set_vt(self, g_cepve_disc_vt); zero_words(self, 4, 0x34); }

// @gow1 00280cc8 @gow2 001a1518
void cepve_simple_construct(void* self) { set_vt(self, g_cepve_simple_vt); zero_words(self, 4, 0x14); }

// @gow1 00280cf0 @gow2 001a1540
void cepve_angle_sphere_construct(void* self) {
    set_vt(self, g_cepve_angle_sphere_vt);
    zero_words(self, 4, 0x2c);
    fld<u8>(self, 0x2c) = 1;
    fld<be<u32>>(self, 0x30) = 0;
    fld<be<u32>>(self, 0x34) = 0;
}

// @gow1 00281b0c @gow2 001a235c
void cce_interpolate_speed_construct(void* self, be<u32>* cursor) {
    set_vt(self, g_cce_interpolate_speed_vt);
    fld<be<u32>>(self, 0x04) = 0;
    fld<be<u32>>(self, 0x08) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    fld<be<u32>>(self, 0x1c) = reserve(cursor, 0x10);
    fld<be<u32>>(self, 0x18) = 0;
    fld<be<u32>>(self, 0x0c) = 0;
    fld<be<u32>>(self, 0x14) = 0;
    fld<be<u32>>(self, 0x20) = reserve(cursor, 4);
}

// @gow1 00281b70 @gow2 001a23c0
void cce_keep_initial_construct(void* self, be<u32>* cursor) {
    set_vt(self, g_cce_keep_initial_vt);
    fld<be<u32>>(self, 0x04) = 0;
    fld<be<u32>>(self, 0x08) = 0;
    fld<be<u32>>(self, 0x0c) = reserve(cursor, 0x10);
}

// @gow1 00281c50 @gow2 001a24a0
void cve_sample_and_hold_construct(void* self, be<u32>* cursor) {
    set_vt(self, g_cve_sample_and_hold_vt);
    fld<be<u32>>(self, 0x04) = 0;
    fld<be<u32>>(self, 0x08) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    fld<be<u32>>(self, 0x1c) = reserve(cursor, 0xc);
    fld<be<u32>>(self, 0x0c) = 0;
    fld<be<u32>>(self, 0x18) = 0;
    fld<be<u32>>(self, 0x14) = 0;
    fld<be<u32>>(self, 0x20) = reserve(cursor, 4);
}

// =========================================================================================================
// float evaluators

// @gow1 0027f17c @gow2 0019f9cc  CFEFollowValue: the state value (+0x14) moves toward the target (child +4) by at most
// rate (child +0xc, negatives as 0) per second of particle time since the last step (stamped at +0x18)
f32 cfe_follow_value_eval(void* self, EvalRunCtx* c) {
    const f32 target = eval_f(self, 0x04, c);
    f32 rate = eval_f(self, 0x0c, c);
    if (!(rate > 0.0f)) rate = 0.0f;
    f32* value = state_at(self, 0x14, c);
    auto* last = reinterpret_cast<be<f32>*>(state_at(self, 0x18, c));
    const f32 now = c->time;
    const f32 dt = now - f32(*last);
    if (!(dt <= 0.0f)) {
        *last = now;
        const f32 step = rate * dt;
        const f32 v = *value;
        if (!(target - v <= 0.0f)) {
            const f32 up = step + v;
            *value = target >= up ? up : target;
        } else {
            const f32 down = v - step;
            *value = target > down ? target : down;
        }
    }
    return *value;
}

// @gow1 0027f2d0 @gow2 0019fb20  CFERangeScale: child +4 mapped from [+0xc, +0x14] onto [+0x1c, +0x24]; clamped to 0..1
// first when +0x2c is set
f32 cfe_range_scale_eval(void* self, EvalRunCtx* c) {
    const f32 v = eval_f(self, 0x04, c);
    const f32 lo = eval_f(self, 0x0c, c);
    const f32 num = v - lo;
    const f32 den = eval_f(self, 0x14, c) - lo;
    const f32 out_lo = eval_f(self, 0x1c, c);
    f32 t = num / den;
    const f32 out_hi = eval_f(self, 0x24, c);
    if (fld<u8>(self, 0x2c)) {
        if (!(t > 0.0f))
            t = 0.0f;
        else if (!(t <= 1.0f))
            t = 1.0f;
    }
    return std::fmaf(out_hi - out_lo, t, out_lo);
}

// @gow1 002804c0 @gow2 001a0d10  CFERandom: a random value between child +4 and child +0xc
f32 cfe_random_eval(void* self, EvalRunCtx* c) {
    be<u32>* seed = c->rng.get();
    const f32 lo = eval_f(self, 0x04, c);
    const f32 hi = eval_f(self, 0x0c, c);
    const u32 u = u32(*seed) * 0x41c64e6du + 0x3039u;
    *seed = u;
    return std::fmaf(f32(s32(u & 0xfffffffu)) * kRngScale, hi - lo, lo);
}

// @gow1 00280414 @gow2 001a0c64  CFERandom_s: a random value between +4 and +8
f32 cfe_random_s_eval(void* self, EvalRunCtx* c) { return rng_range(c, ff(self, 4), ff(self, 8)); }

// @gow1 00280460 @gow2 001a0cb0  CFEInitialRandom_s: its birth stamp, the random value into the state (+0xc)
void cfe_initial_random_s_stamp(void* self, EvalRunCtx* c) {
    const f32 lo = ff(self, 4), hi = ff(self, 8);
    f32* dst = state_at(self, 0xc, c);
    *dst = rng_range(c, lo, hi);
}

// @gow1 00280db0 @gow2 001a1600  CFERandom_vs: +4 plus or minus up to +8
f32 cfe_random_vs_eval(void* self, EvalRunCtx* c) { return rng_spread(c, ff(self, 4), ff(self, 8)); }

// @gow1 00280e00 @gow2 001a1650  CFEInitialRandom_vs: its birth stamp (+0xc)
void cfe_initial_random_vs_stamp(void* self, EvalRunCtx* c) {
    const f32 mid = ff(self, 4), range = ff(self, 8);
    f32* dst = state_at(self, 0xc, c);
    *dst = rng_spread(c, mid, range);
}

// @gow1 00281ba4 @gow2 001a23f4  CFERandomBinary: child +4 or child +0xc by a coin flip (the LCG's bit 31)
f32 cfe_random_binary_eval(void* self, EvalRunCtx* c) {
    be<u32>* seed = c->rng.get();
    const u32 u = u32(*seed) * 0x41c64e6du + 0x3039u;
    *seed = u;
    return eval_f(self, (u >> 31) == 0 ? 0x04 : 0x0c, c);
}

// @gow1 00280e64 @gow2 001a16b4  CFERandom_v: child +4 plus or minus up to child +0xc
f32 cfe_random_v_eval(void* self, EvalRunCtx* c) {
    const f32 mid = eval_f(self, 0x04, c);
    const f32 range = eval_f(self, 0x0c, c);
    return rng_spread(c, mid, range);
}

// =========================================================================================================
// colour evaluators

// @gow1 0027f71c @gow2 0019ff6c  CCEBuildColor_hsva: hue child +4 (degrees), saturation +0xc, value +0x14, alpha +0x1c; a grey
// (the hue not evaluated) when the saturation is below FLT_EPSILON
f32* cce_build_color_hsva_eval(f32* out, void* self, EvalRunCtx* c) {
    const f32 s = eval_f(self, 0x0c, c);
    const f32 v = eval_f(self, 0x14, c);
    const f32 a = eval_f(self, 0x1c, c);
    if (!(s >= kEpsilon)) {
        out[2] = v;
        out[0] = v;
        out[1] = v;
        out[3] = a;
        return out;
    }
    const f32 h = eval_f(self, 0x04, c);
    be<f32> rgba[4];
    render::color_from_hsv(rgba, h, s, v, a);
    for (int i = 0; i < 4; ++i) out[i] = rgba[i];
    return out;
}

// @gow1 0027f894 @gow2 001a00e4  CCEScale_rgba: colour child +4 times float child +0xc
f32* cce_scale_rgba_eval(f32* out, void* self, EvalRunCtx* c) {
    f32 col[4];
    eval_v(col, self, 0x04, c);
    const f32 k = eval_f(self, 0x0c, c);
    for (int i = 0; i < 4; ++i) out[i] = k * col[i];
    return out;
}

// @gow1 0027f960 @gow2 001a01b0  CCEBuildColor_rgba: four float children
f32* cce_build_color_rgba_eval(f32* out, void* self, EvalRunCtx* c) {
    const f32 r = eval_f(self, 0x04, c);
    const f32 g = eval_f(self, 0x0c, c);
    const f32 b = eval_f(self, 0x14, c);
    const f32 a = eval_f(self, 0x1c, c);
    out[0] = r;
    out[1] = g;
    out[2] = b;
    out[3] = a;
    return out;
}

// @gow1 0027fe24 @gow2 001a0674  CCESplineColor: four splines (+4, +0x24, +0x44, +0x64) at child +0x84
f32* cce_spline_color_eval(f32* out, void* self, EvalRunCtx* c) {
    const f32 x = eval_f(self, 0x84, c);
    const f32 r = spline_at(x, &fld<u8>(self, 0x04));
    const f32 g = spline_at(x, &fld<u8>(self, 0x24));
    const f32 b = spline_at(x, &fld<u8>(self, 0x44));
    const f32 a = spline_at(x, &fld<u8>(self, 0x64));
    out[0] = r;
    out[1] = g;
    out[2] = b;
    out[3] = a;
    return out;
}

// @gow1 00280210 @gow2 001a0a60  CCEInitialRandomHSVs: its birth stamp: saturation, value and alpha random in their ranges
// (+0xc/+0x10, +0x14/+0x18, +0x1c/+0x20); with a saturation of FLT_EPSILON or more a random hue around +4
// (+-+8 degrees, wrapped into 0..360) and the HSV colour, else a grey; into the state (+0x24, 16 bytes)
void cce_initial_random_hsvs_stamp(void* self, EvalRunCtx* c) {
    const f32 s = rng_range(c, ff(self, 0x0c), ff(self, 0x10));
    const f32 v = rng_range(c, ff(self, 0x14), ff(self, 0x18));
    const f32 a = rng_range(c, ff(self, 0x1c), ff(self, 0x20));
    f32* dst = state_at(self, 0x24, c);
    if (!(s >= kEpsilon)) {
        dst[0] = v;
        dst[3] = a;
        dst[2] = v;
        dst[1] = v;
        return;
    }
    const f32 mid = ff(self, 4), w = ff(self, 8);
    const f32 lo = mid - w;
    const f32 r = f32(s32(rng_bits(c))) * kRngScale;
    f32 h = libm::fmodf(std::fmaf(r, (mid + w) - lo, lo), 360.0f);
    while (h < 0.0f) h = h + 360.0f;
    be<f32> rgba[4];
    render::color_from_hsv(rgba, h, s, v, a);
    dst = state_at(self, 0x24, c);
    for (int i = 0; i < 4; ++i) dst[i] = rgba[i];
}

// @gow1 002807b8 @gow2 001a1008  CCEScale_ia: colour child +4, its rgb times child +0xc and its alpha times child +0x14
f32* cce_scale_ia_eval(f32* out, void* self, EvalRunCtx* c) {
    f32 col[4];
    eval_v(col, self, 0x04, c);
    const f32 k = eval_f(self, 0x0c, c);
    const f32 ka = eval_f(self, 0x14, c);
    out[3] = ka * col[3];
    out[0] = k * col[0];
    out[1] = k * col[1];
    out[2] = k * col[2];
    return out;
}

// @gow1 002805b8 @gow2 001a0e08  CCEMathOperator: colour children +8 and +0x10 combined by the operator +4 (0 add, 1 subtract,
// 2 multiply, else black)
f32* cce_math_operator_eval(f32* out, void* self, EvalRunCtx* c) {
    f32 a[4], b[4];
    eval_v(a, self, 0x08, c);
    eval_v(b, self, 0x10, c);
    switch (s32(fld<be<s32>>(self, 4))) {
    case 1:
        for (int i = 0; i < 4; ++i) out[i] = a[i] - b[i];
        return out;
    case 2:
        for (int i = 0; i < 4; ++i) out[i] = b[i] * a[i];
        return out;
    case 0:
        for (int i = 0; i < 4; ++i) out[i] = b[i] + a[i];
        return out;
    default:
        out[3] = 0.0f;
        out[0] = 0.0f;
        out[1] = 0.0f;
        out[2] = 0.0f;
        return out;
    }
}

// =========================================================================================================
// vector evaluators

// @gow1 0027ffac @gow2 001a07fc  CVESplineVector: three splines (+4, +0x24, +0x44) at child +0x64
f32* cve_spline_vector_eval(f32* out, void* self, EvalRunCtx* c) {
    const f32 x = eval_f(self, 0x64, c);
    const f32 vx = spline_at(x, &fld<u8>(self, 0x04));
    const f32 vy = spline_at(x, &fld<u8>(self, 0x24));
    const f32 vz = spline_at(x, &fld<u8>(self, 0x44));
    out[0] = vx;
    out[1] = vy;
    out[2] = vz;
    return out;
}

// =========================================================================================================
// user-data evaluators (CUDE*)

// @gow1 0027fd64 @gow2 001a05b4  CUDEBranch2 slot +0x28: {2, its two children}
void cude_branch2_children(void* self, void*, be<u32>* out) {
    const u32 a = fld<be<u32>>(self, 0x20);
    out[0] = 2;
    out[1] = a;
    out[2] = u32(fld<be<u32>>(self, 0x28));
}

// @gow1 0027fd80 @gow2 001a05d0  CUDEBranch2 birth stamp: both children's
void cude_branch2_stamp(void* self, EvalRunCtx* c) {
    stamp_if(self, 0x20, c);
    stamp_if(self, 0x28, c);
}

// @gow1 00280be0 @gow2 001a1430  CUDEBranch2 slot +0x0c: both children's
void cude_branch2_slot0c(void* self) {
    slot0c_if(self, 0x20);
    slot0c_if(self, 0x28);
}

// @gow1 00280d50 @gow2 001a15a0  CUDEBranch2 evaluate: its name's characters (the std::string at +4: in place up to 15)
const char* cude_branch2_eval(void* self) {
    u8* p = &fld<u8>(self, 8);
    if (u32(fld<be<u32>>(self, 0x1c)) > 0xf) p = ptr<u8>(u32(fld<be<u32>>(self, 8)));
    return reinterpret_cast<const char*>(p);
}

// @gow1 00280d70 @gow2 001a15c0  CUDEString slot +0x28: its value's characters (the std::string at +0x20) through out
void cude_string_value(void* self, void*, be<u32>* out) {
    u8* p = &fld<u8>(self, 0x24);
    if (u32(fld<be<u32>>(self, 0x38)) > 0xf) p = ptr<u8>(u32(fld<be<u32>>(self, 0x24)));
    *out = addr_of(p);
}

// @gow1 00280d90 @gow2 001a15e0  CUDEString evaluate: its name's characters (the std::string at +4)
const char* cude_string_eval(void* self) {
    u8* p = &fld<u8>(self, 8);
    if (u32(fld<be<u32>>(self, 0x1c)) > 0xf) p = ptr<u8>(u32(fld<be<u32>>(self, 8)));
    return reinterpret_cast<const char*>(p);
}

// @gow1 002808bc @gow2 001a110c  CCEInterpolateSpeed: the state colour (+0x1c, 16 bytes) moves toward colour child +0xc, each
// component by at most rate (child +0x14, negatives as 0) per second of particle time since the last step
// (stamped at +0x20); the state colour is the result
f32* cce_interpolate_speed_eval(f32* out, void* self, EvalRunCtx* c) {
    auto* last = reinterpret_cast<be<f32>*>(state_at(self, 0x20, c));
    f32* cur = state_at(self, 0x1c, c);
    const f32 now = c->time;
    f32 dt = now - f32(*last);
    if (!(dt <= 0.0f)) {
        *last = now;
        f32 rate = eval_f(self, 0x14, c);
        if (!(rate > 0.0f)) rate = 0.0f;
        const f32 m = dt * rate;
        f32 target[4];
        eval_v(target, self, 0x0c, c);
        f32 step[4];
        for (int i = 0; i < 4; ++i) {
            const f32 d = target[i] - cur[i];
            const f32 x = m > d ? d : m;
            step[i] = x > -m ? x : -m;
        }
        for (int i = 0; i < 4; ++i) cur[i] = step[i] + cur[i];
    }
    std::memcpy(out, cur, 0x10);
    return out;
}

// =========================================================================================================
// particle velocity modifiers (vt slot +0x20: dt in f1; the velocity is the sixth word argument)

// @gow1 0027f4a8 @gow2 0019fcf8  CMPVEVelocityDamp: the speed loses speed * child +4 * dt and speed^2 * child +0xc * dt (the
// drag at most 99% of what is left), then is kept at least child +0x18 (flag +0x14) and at most child +0x20
// (flag +0x15); nothing below FLT_EPSILON
s32 cmpve_velocity_damp_apply(f32 dt, void* self, EvalRunCtx* c, void*, void*, void*, f32* vel) {
    const f32 sq = std::fmaf(vel[2], vel[2], std::fmaf(vel[0], vel[0], vel[1] * vel[1]));
    f32 len = std::sqrt(sq);
    if (len != len) len = libm::sqrtf(sq);
    if (!(len >= kEpsilon)) return 0;
    const f32 lin = len * eval_f(self, 0x04, c) * dt;
    const f32 quad = dt * (sq * eval_f(self, 0x0c, c));
    const f32 rest = len - lin;
    const f32 cap = rest * std::bit_cast<f32>(0x3f7d70a4u);   // 0.99
    f32 speed = rest - (quad > cap ? cap : quad);
    if (fld<u8>(self, 0x14)) {
        const f32 lo = eval_f(self, 0x18, c);
        if (lo > speed) speed = lo;
    }
    if (fld<u8>(self, 0x15)) {
        const f32 hi = eval_f(self, 0x20, c);
        if (hi < speed) speed = hi;
    }
    const f32 k = speed / len;
    vel[2] = k * vel[2];
    vel[0] = k * vel[0];
    vel[1] = k * vel[1];
    return 0;
}

// @gow1 002834c0 @gow2 001a3d10  CFESine_float: +4 * (+8 * sin(child +0x18 * +0x14 degrees + +0x10) + +0xc) (amplitude, wave
// height, offset, phase, frequency)
f32 cfe_sine_eval(void* self, EvalRunCtx* c) {
    const f32 t = eval_f(self, 0x18, c);
    const f32 s = math::sin_cos(std::fmaf(t * ff(self, 0x14), kDegToRad, ff(self, 0x10)), 0);
    return ff(self, 0x04) * std::fmaf(ff(self, 0x08), s, ff(self, 0x0c));
}

// @gow1 00283554 @gow2 001a3da4  CFEMathOperator_float: child +8 (a) and child +0x10 (b) combined by the operator at +4:
// 0 a+b, 1 a-b, 2 a*b, 3 a/b, 4 fmodf(a, b), 5 max (NaN: b), 6 min (NaN: a), 7 b*sin(a deg), 8 b*cos(a deg),
// 9 b*|a|, 10 b*ceil(a), 11 b*floor(a), 12 b*round(a) (floor(a + 0.5)); others 0
f32 cfe_math_operator_eval(void* self, EvalRunCtx* c) {
    const f32 a = eval_f(self, 0x08, c);
    const f32 b = eval_f(self, 0x10, c);
    switch (u32(fld<be<u32>>(self, 4))) {
    case 0: return b + a;
    case 1: return a - b;
    case 2: return b * a;
    case 3: return a / b;
    case 4: return libm::fmodf(a, b);
    case 5: return b <= a ? a : b;
    case 6: return b < a ? b : a;
    case 7: return math::sin_cos(a * kDegToRad, 0) * b;
    case 8: return math::sin_cos(a * kDegToRad, 1) * b;
    case 9: return b * std::fabs(a);
    case 10: return b * std::ceil(a);
    case 11: return b * std::floor(a);
    case 12: return b * std::floor(a + 0.5f);
    default: return 0.0f;
    }
}

// =========================================================================================================
// Catmull-Rom colour splines with explicit keys (CCESplineCR3_color / CCESplineCR4_color)

namespace {
// an end point mirrored past its neighbour: 2 * at - beyond
void mirror4(f32* out, const f32* at, const f32* beyond) {
    for (int i = 0; i < 4; ++i) out[i] = (at[i] + at[i]) - beyond[i];
}
void copy4(f32* out, const f32* in) {
    for (int i = 0; i < 4; ++i) out[i] = in[i];
}
}  // namespace

// @gow1 00280f40 @gow2 001a1790  CCESplineCR4_color: four (time, colour) keys (+4/+0xc, +0x14/+0x1c, +0x24/+0x2c,
// +0x34/+0x3c) at the input child +0x44. Before the first key / after the last one: that key's colour;
// between keys a Catmull-Rom segment, the missing outer points mirrored. The children are evaluated lazily,
// in the PS3 order (input, key 0, key 1 + colours 1 and 2, key 2 + colour 3, key 3): it matters for random ones.
f32* cce_spline_cr4_eval(f32* out, void* self, EvalRunCtx* c) {
    const f32 x = eval_f(self, 0x44, c);
    const f32 t0 = eval_f(self, 0x04, c);
    f32 c0[4], c1[4], c2[4], c3[4], m[4], r[4];
    eval_v(c0, self, 0x0c, c);
    if (x < t0) {
        copy4(out, c0);
        return out;
    }
    const f32 t1 = eval_f(self, 0x14, c);
    eval_v(c1, self, 0x1c, c);
    eval_v(c2, self, 0x2c, c);
    if (x < t1) {
        mirror4(m, c0, c1);
        component::catmull_eval4((x - t0) / (t1 - t0), r, m, c0, c1, c2);
        copy4(out, r);
        return out;
    }
    const f32 t2 = eval_f(self, 0x24, c);
    eval_v(c3, self, 0x3c, c);
    if (x < t2) {
        component::catmull_eval4((x - t1) / (t2 - t1), r, c0, c1, c2, c3);
        copy4(out, r);
        return out;
    }
    const f32 t3 = eval_f(self, 0x34, c);
    if (x > t3) {
        copy4(out, c3);
        return out;
    }
    mirror4(m, c3, c2);
    component::catmull_eval4((x - t2) / (t3 - t2), r, c1, c2, c3, m);
    copy4(out, r);
    return out;
}

// @gow1 002813a0 @gow2 001a1bf0  CCESplineCR3_color: the same with three keys (+4/+0xc, +0x14/+0x1c, +0x24/+0x2c) at the
// input child +0x34
f32* cce_spline_cr3_eval(f32* out, void* self, EvalRunCtx* c) {
    const f32 x = eval_f(self, 0x34, c);
    const f32 t0 = eval_f(self, 0x04, c);
    f32 c0[4], c1[4], c2[4], m[4], r[4];
    eval_v(c0, self, 0x0c, c);
    if (x < t0) {
        copy4(out, c0);
        return out;
    }
    const f32 t1 = eval_f(self, 0x14, c);
    eval_v(c1, self, 0x1c, c);
    eval_v(c2, self, 0x2c, c);
    if (x < t1) {
        mirror4(m, c0, c1);
        component::catmull_eval4((x - t0) / (t1 - t0), r, m, c0, c1, c2);
        copy4(out, r);
        return out;
    }
    const f32 t2 = eval_f(self, 0x24, c);
    if (x > t2) {
        copy4(out, c2);
        return out;
    }
    mirror4(m, c2, c1);
    component::catmull_eval4((x - t1) / (t2 - t1), r, c0, c1, c2, m);
    copy4(out, r);
    return out;
}

// =========================================================================================================
// input ranges of the spline evaluators (vt slot +0x18)

namespace {
struct RangeOut {
    be<f32> lo, hi;   // 0x00
    be<u32> kind;     // 0x08
    u8 flag;          // 0x0c
};
constexpr f32 kFltMax = std::bit_cast<f32>(0x7f7fffffu);
constexpr f32 kFltMin = std::bit_cast<f32>(0x00800000u);
constexpr f32 kRangeWiden = std::bit_cast<f32>(0x3f80000au);   // 1.0000012
// a spline input slot's key vector (24-byte keys, the time first): widen [lo, hi] to its first and last key
void range_add_keys(RangeOut* out, const EvalInputSlot& slot) {
    const u32 first = u32(slot._14);
    if (first == 0) return;
    const u32 bytes = u32(slot._18) - first;
    if (!(bytes + 0x17 > 0x2e)) return;   // no key (the PS3's unsigned size test)
    const f32 k0 = *ptr<be<f32>>(first);
    out->lo = f32(out->lo) < k0 ? f32(out->lo) : k0;
    const u32 n = u32(s32(bytes) >> 3) * 0xaaaaaaabu;   // bytes / 24
    const f32 kn = *ptr<be<f32>>(first + (n - 1) * 24);
    out->hi = kn < f32(out->hi) ? f32(out->hi) : kn;
}
}  // namespace

// @gow1 00281770 @gow2 001a1fc0  CVESpline_vector: the vector range, then [lo, hi] over the keys of its three input slots
// (+4, +0x24, +0x44); no keys at all: [0, FLT_EPSILON]; an empty range is widened by one part in 2^20
void cve_spline_vector_range(void* self, void* out_v) {
    auto* out = static_cast<RangeOut*>(out_v);
    eval_range_vector(static_cast<EvalBase*>(self), static_cast<EvalRangeOut*>(out_v));
    out->lo = kFltMax;
    out->hi = kFltMin;
    range_add_keys(out, fld<EvalInputSlot>(self, 0x04));
    range_add_keys(out, fld<EvalInputSlot>(self, 0x24));
    range_add_keys(out, fld<EvalInputSlot>(self, 0x44));
    f32 lo = out->lo;
    if (lo == kFltMax) {
        lo = 0.0f;
        out->lo = 0.0f;
        out->hi = kEpsilon;
    }
    if (f32(out->hi) == lo) out->hi = lo * kRangeWiden;
}

// @gow1 002819e0 @gow2 001a2230  CFESpline_float: the float range, then [first key, last key] of its input slot (+4); no
// keys: [0, FLT_EPSILON]; an empty range is widened by one part in 2^20
void cfe_spline_float_range(void* self, void* out_v) {
    auto* out = static_cast<RangeOut*>(out_v);
    eval_range_float(static_cast<EvalBase*>(self), static_cast<EvalRangeOut*>(out_v));
    out->lo = kFltMax;
    out->hi = kFltMin;
    const EvalInputSlot& slot = fld<EvalInputSlot>(self, 0x04);
    const u32 first = u32(slot._14);
    const u32 n = first ? u32(s32(u32(slot._18) - first) >> 3) * 0xaaaaaaabu : 0;   // keys (24 bytes)
    f32 hi;
    if (n != 0) {
        const f32 k0 = *ptr<be<f32>>(first);
        out->lo = f32(out->lo) < k0 ? f32(out->lo) : k0;
        const f32 kn = *ptr<be<f32>>(first + (n - 1) * 24);
        hi = kn < f32(out->hi) ? f32(out->hi) : kn;
        out->hi = hi;
    } else {
        hi = kEpsilon;
        out->hi = hi;
        out->lo = 0.0f;
    }
    const f32 lo = out->lo;
    if (hi == lo) out->hi = lo * kRangeWiden;
}

// =========================================================================================================
// directions around an axis (CEPVEDisc_emitterPV, CVECircle_vector, CVECircleTangent)

namespace {
constexpr f32 kAxisPickX = std::bit_cast<f32>(0x3f4ccccdu);   // 0.8
// the unit axis of a vector child
void unit_axis(f32* n, void* self, u32 off, EvalRunCtx* c) {
    f32 v[3];
    eval_v(v, self, off, c);
    const f32 inv = 1.0f / std::sqrt(std::fmaf(v[2], v[2], std::fmaf(v[0], v[0], v[1] * v[1])));
    n[0] = v[0] * inv;
    n[1] = v[1] * inv;
    n[2] = v[2] * inv;
}
// a vector at right angles to the unit axis: n x (0,1,0) when n.x > 0.8, else n x (1,0,0) (the PS3's
// multiplications by zero are kept: they matter for infinities and NaNs)
void axis_side(f32* u, const f32* n) {
    if (n[0] > kAxisPickX) {
        const f32 a = n[1] * 0.0f, b = n[0] * 0.0f;
        u[0] = a - n[2];
        u[1] = std::fmaf(n[2], 0.0f, -b);
        u[2] = n[0] - a;
    } else {
        const f32 a = n[0] * 0.0f, b = n[2] * 0.0f;
        u[0] = std::fmaf(n[1], 0.0f, -b);
        u[1] = n[2] - a;
        u[2] = a - n[1];
    }
}
// n x u
void axis_cross(f32* w, const f32* n, const f32* u) {
    w[0] = std::fmaf(u[2], n[1], -(u[1] * n[2]));
    w[1] = std::fmaf(n[2], u[0], -(u[2] * n[0]));
    w[2] = std::fmaf(u[1], n[0], -(n[1] * u[0]));
}
}  // namespace

// @gow1 00282a8c @gow2 001a32dc  CEPVEDisc_emitterPV (args: self, ctx, the position out, the velocity out): a direction on
// the cone around the axis child +0x24 (angle child +0x14 degrees: -cos * side + sin * (axis x side)), tilted
// towards the axis by child +0x1c and renormalised when there is one; position = direction * child +4 (+ the
// offset vector child +0x2c), velocity = direction * child +0xc
void cepve_disc_eval(void* self, EvalRunCtx* c, f32* pos, f32* vel) {
    f32 n[3];
    unit_axis(n, self, 0x24, c);
    const f32 speed_pos = eval_f(self, 0x04, c);
    const f32 speed_vel = eval_f(self, 0x0c, c);
    const f32 ang = eval_f(self, 0x14, c) * kDegToRad;
    f32 u[3], w[3], d[3];
    axis_side(u, n);
    const f32 nc = -math::sin_cos(ang, 1);
    const f32 s = math::sin_cos(ang, 0);
    axis_cross(w, n, u);
    for (int i = 0; i < 3; ++i) d[i] = std::fmaf(u[i], nc, w[i] * s);
    if (child(self, 0x1c)) {
        const f32 tilt = eval_f(self, 0x1c, c);
        const f32 x = std::fmaf(n[0], tilt, d[0]);
        const f32 y = std::fmaf(n[1], tilt, d[1]);
        const f32 z = std::fmaf(n[2], tilt, d[2]);
        const f32 inv = 1.0f / std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y)));
        d[2] = z * inv;
        d[0] = x * inv;
        d[1] = y * inv;
    }
    vel[0] = d[0] * speed_vel;
    pos[0] = d[0] * speed_pos;
    vel[2] = d[2] * speed_vel;
    vel[1] = d[1] * speed_vel;
    pos[2] = d[2] * speed_pos;
    pos[1] = d[1] * speed_pos;
    if (child(self, 0x2c)) {
        f32 o[3];
        eval_v(o, self, 0x2c, c);
        pos[0] = pos[0] + o[0];
        pos[1] = pos[1] + o[1];
        pos[2] = pos[2] + o[2];
    }
}

namespace {
// a point on the circle of radius child +0xc around the axis child +0x14 at child +4 degrees:
// -r * side * first + r * (axis x side) * second, (first, second) = (sin, cos) for the tangent and (cos, sin)
// for the point; + the offset vector child +0x1c
f32* circle_eval(f32* out, void* self, EvalRunCtx* c, u32 first_which) {
    f32 n[3];
    unit_axis(n, self, 0x14, c);
    const f32 r = eval_f(self, 0x0c, c);
    const f32 ang = eval_f(self, 0x04, c) * kDegToRad;
    f32 u[3], w[3], p[3];
    axis_side(u, n);
    const f32 nr = -r;
    const f32 a = math::sin_cos(ang, first_which);
    const f32 b = math::sin_cos(ang, first_which ^ 1);
    axis_cross(w, n, u);
    for (int i = 0; i < 3; ++i) p[i] = std::fmaf(nr * u[i], a, (r * w[i]) * b);
    out[2] = p[2];
    out[0] = p[0];
    out[1] = p[1];
    if (child(self, 0x1c)) {
        f32 o[3];
        eval_v(o, self, 0x1c, c);
        out[0] = p[0] + o[0];
        out[1] = p[1] + o[1];
        out[2] = p[2] + o[2];
    }
    return out;
}
}  // namespace

// @gow1 00282fe0 @gow2 001a3830  CVECircleTangent: the circle's direction of travel (scaled by the radius)
f32* cve_circle_tangent_eval(f32* out, void* self, EvalRunCtx* c) { return circle_eval(out, self, c, 0); }

// @gow1 00283250 @gow2 001a3aa0  CVECircle_vector: the point on the circle
f32* cve_circle_eval(f32* out, void* self, EvalRunCtx* c) { return circle_eval(out, self, c, 1); }

// @gow1 002837fc @gow2 001a404c  CMPVESwirl: the velocity moves towards (its part along the axis child +4 + child +0xc *
// axis x (the particle's offset from the axis line through the origin)) at the rate child +0x14 * dt.
// Mode +0x1c 1 / 2 with a radius child +0x24 above 0: a falloff clamp(1 - |pos| / radius, 0, 1) (mode 2
// squared) scales the rate (flag +0x21) and the swirl strength (flag +0x20). The position (fifth word
// argument) and the velocity (sixth) are native floats.
s32 cmpve_swirl_apply(f32 dt, void* self, EvalRunCtx* c, void*, void*, const f32* pos, f32* vel) {
    f32 k = eval_f(self, 0x14, c) * dt;
    f32 a[3];
    eval_v(a, self, 0x04, c);
    f32 strength = eval_f(self, 0x0c, c);
    const u32 mode = fld<be<u32>>(self, 0x1c);
    if ((mode == 1 || mode == 2) && child(self, 0x24)) {
        const f32 dist = std::sqrt(std::fmaf(pos[2], pos[2], std::fmaf(pos[0], pos[0], pos[1] * pos[1])));
        const f32 radius = eval_f(self, 0x24, c);
        if (radius > 0.0f) {
            const f32 lin = 1.0f - dist / radius;
            f32 f = lin < 1.0f ? lin : 1.0f;
            if (!(f > 0.0f)) f = 0.0f;
            if (mode == 2) f = f * f;
            if (fld<u8>(self, 0x21)) k = k * f;
            if (fld<u8>(self, 0x20)) strength = strength * f;
        }
    }
    const f32 keep = 1.0f - k;
    const f32 d0 = 0.0f - pos[0], d1 = 0.0f - pos[1], d2 = 0.0f - pos[2];
    const f32 v0 = vel[0], v1 = vel[1], v2 = vel[2];
    const f32 vd = std::fmaf(a[2], v2, std::fmaf(a[0], v0, a[1] * v1));
    const f32 dd = std::fmaf(d2, a[2], std::fmaf(d0, a[0], d1 * a[1]));
    const f32 r0 = d0 - dd * a[0], r1 = d1 - dd * a[1], r2 = d2 - dd * a[2];
    const f32 x = std::fmaf(r2, a[1], -(r1 * a[2]));
    const f32 y = std::fmaf(r0, a[2], -(r2 * a[0]));
    const f32 z = std::fmaf(r1, a[0], -(r0 * a[1]));
    const f32 tx = k * std::fmaf(strength, x, a[0] * vd);
    const f32 ty = k * std::fmaf(strength, y, a[1] * vd);
    const f32 tz = k * std::fmaf(strength, z, a[2] * vd);
    vel[1] = std::fmaf(v1, keep, ty);
    vel[2] = std::fmaf(v2, keep, tz);
    vel[0] = std::fmaf(v0, keep, tx);
    return 0;
}

}  // namespace gowc::fx
