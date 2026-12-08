// SuperMedo God of War Collection PC - decompiled GOW1: audio-range evaluator helpers
// (0x276728..): spline-slot constructs, registry map create-or-skip, float/blob evaluate slots.
#include "gowc/types.h"
#include "gow1/core/reader.h"
#include "gow1/fx/eval.h"
#include "gow1/fx/fx_vtables.h"
#include "sdk/ps3std/tree.h"

#include <cmath>
#include <cstring>

extern "C" {
extern gowc::u8 g_00810380[];
}

// the component / fx functions used here (no headers in those folders: declared as their files define them)
namespace gowc::fx {
using EvaluatorFn = void();
using EvaluatorMap = ps3std::Map<be<u32>, bfn<EvaluatorFn>>;
void* evaluator_map_create(EvaluatorMap* map, u32 key, void* a, void* b, void* c);   // 0x2bcd30
}  // namespace gowc::fx
namespace gowc::component {
struct EvalCache;
void eval_input_slot_construct(fx::EvalInputSlot* slot, u8 flag, void* a, void* b);           // 0x2ed3fc
be<f32>* vnoise4d(be<f32>* out, const be<f32>* v, f32 w);                                      // 0x2e9620
f32 random_gaussian(be<u32>* seed, f32 mean, f32 stddev);                                      // 0x2ea530
be<f32>* random_sphere_vec(be<f32>* out, be<u32>* seed, f32 radius);                           // 0x2ea680
f32 eval_input_slot_evaluate(f32 x, fx::EvalInputSlot* slot, void* unused, EvalCache* cache);  // 0x2ec60c
f32 catmull_eval(f32 p0, f32 p1, f32 p2, f32 p3, f32 t);                                        // 0x2eee60
}  // namespace gowc::component

namespace gowc::sound {
namespace {
// the shapes the code below calls them with (f1/f2 the gaussian's mean and spread, r3 its seed word)
void slot_construct(void* slot, u8 flag, void* a, void* b) {
    component::eval_input_slot_construct(static_cast<fx::EvalInputSlot*>(slot), flag, a, b);
}
void* map_create(void* map, u32 key, void* a, void* b, void* c) {
    return fx::evaluator_map_create(static_cast<fx::EvaluatorMap*>(map), key, a, b, c);
}
f64 gaussian(f64 mean, f64 spread, u32* seed) {
    return component::random_gaussian(reinterpret_cast<be<u32>*>(seed), f32(mean), f32(spread));
}
f32 slot_evaluate(f32 x, void* slot, void* unused, void* cache) {
    return component::eval_input_slot_evaluate(x, static_cast<fx::EvalInputSlot*>(slot), unused,
                                               static_cast<component::EvalCache*>(cache));
}
}  // namespace
}  // namespace gowc::sound

namespace gowc::sound {
namespace {

const void* const* eval_vt(void* eval) {
    return reinterpret_cast<const void* const*>(reinterpret_cast<bep<const void>*>(eval)->get());
}

f64 call_float1(void* eval) {
    using Fn = f64 (*)(void*);
    return reinterpret_cast<Fn>(const_cast<void*>(eval_vt(eval)[8]))(eval);
}

f64 call_float2(void* eval, void* ctx) {
    using Fn = f64 (*)(void*, void*);
    return reinterpret_cast<Fn>(const_cast<void*>(eval_vt(eval)[8]))(eval, ctx);
}

void call_slot_1c(void* eval, void* arg) {
    if (!eval) return;
    using Fn = void (*)(void*, void*);
    reinterpret_cast<Fn>(const_cast<void*>(eval_vt(eval)[7]))(eval, arg);
}

void call_vector(f32* out, void* eval, void* ctx) {
    using Fn = void (*)(f32*, void*, void*);
    reinterpret_cast<Fn>(const_cast<void*>(eval_vt(eval)[8]))(out, eval, ctx);
}

void call_color(f32* out4, void* eval, void* ctx) {
    using Fn = void (*)(f32*, void*, void*);
    reinterpret_cast<Fn>(const_cast<void*>(eval_vt(eval)[8]))(out4, eval, ctx);
}

void* registry_map(u32 index) { return g_00810380 + 4 + index * 12; }

}  // namespace

// ---- constructs: 3 input slots + SharedPtr (vt 0x4d8da8) --------------------
struct ParamSpline3 {
    bep<const void> vt;
    u8 slots[0x60];   // three EvalInputSlot @ +0x04
    be<u32> extra_px; // +0x64
    be<u32> extra_pn; // +0x68
};

// @gow1 00276728 @gow2 00196f78
void param_spline3_construct(ParamSpline3* o) {
    o->vt = &fx::g_cve_spline_vector_vt;
    u8* slot = reinterpret_cast<u8*>(o) + 4;
    for (int i = 0; i < 3; ++i) slot_construct(slot + u32(i) * 0x20u, 0, nullptr, nullptr);
    o->extra_px = 0;
    o->extra_pn = 0;
}

struct ParamSpline1 {
    bep<const void> vt;
    u8 slot[0x20];    // one EvalInputSlot @ +0x04
    be<u32> extra_px; // +0x24
    be<u32> extra_pn; // +0x28
};

// @gow1 002767bc @gow2 0019700c
void param_spline1_construct(ParamSpline1* o) {
    o->vt = &fx::g_cfe_spline_float_vt;
    slot_construct(reinterpret_cast<u8*>(o) + 4, 0, nullptr, nullptr);
    o->extra_px = 0;
    o->extra_pn = 0;
}

// ---- registry vt slots: create-from-map or skip payload ---------------------
// @gow1 00276818 @gow2 00197068
void* param_registry_create0(void* key_arg, u32 key, u32 size, void* reader, void* factories) {
    if (void* p = map_create(registry_map(0), key, reader, factories, key_arg)) return p;
    core::reader_read(static_cast<core::Reader*>(reader), nullptr, size - 4);
    return nullptr;
}

// @gow1 002768b8 @gow2 00197108
void* param_registry_create1(void* key_arg, u32 key, u32 size, void* reader, void* factories) {
    if (void* p = map_create(registry_map(1), key, reader, factories, key_arg)) return p;
    core::reader_read(static_cast<core::Reader*>(reader), nullptr, size - 4);
    return nullptr;
}

// @gow1 00276958 @gow2 001971a8
void* param_registry_create2(void* key_arg, u32 key, u32 size, void* reader, void* factories) {
    if (void* p = map_create(registry_map(2), key, reader, factories, key_arg)) return p;
    core::reader_read(static_cast<core::Reader*>(reader), nullptr, size - 4);
    return nullptr;
}

// @gow1 002769f8 @gow2 00197248
void* param_registry_create3(void* key_arg, u32 key, u32 size, void* reader, void* factories) {
    if (void* p = map_create(registry_map(3), key, reader, factories, key_arg)) return p;
    core::reader_read(static_cast<core::Reader*>(reader), nullptr, size - 4);
    return nullptr;
}

// @gow1 00276a98 @gow2 001972e8
void* param_registry_create4(void* key_arg, u32 key, u32 size, void* reader, void* factories) {
    if (void* p = map_create(registry_map(4), key, reader, factories, key_arg)) return p;
    core::reader_read(static_cast<core::Reader*>(reader), nullptr, size - 4);
    return nullptr;
}

// @gow1 00276b38 @gow2 00197388
void* param_registry_create5(void* key_arg, u32 key, u32 size, void* reader, void* factories) {
    if (void* p = map_create(registry_map(5), key, reader, factories, key_arg)) return p;
    core::reader_read(static_cast<core::Reader*>(reader), nullptr, size - 4);
    return nullptr;
}

// @gow1 00276bd8 @gow2 00197428
void* param_registry_create6(void* key_arg, u32 key, u32 size, void* reader, void* factories) {
    if (void* p = map_create(registry_map(6), key, reader, factories, key_arg)) return p;
    core::reader_read(static_cast<core::Reader*>(reader), nullptr, size - 4);
    return nullptr;
}

// @gow1 00276c78 @gow2 001974c8
void* param_registry_create7(void* key_arg, u32 key, u32 size, void* reader, void* factories) {
    if (void* p = map_create(registry_map(7), key, reader, factories, key_arg)) return p;
    core::reader_read(static_cast<core::Reader*>(reader), nullptr, size - 4);
    return nullptr;
}

// Ctx words: [0]=seed pointer VA, [1]=blob base VA; +0x30 used by accumulate.
struct ParamEvalCtx {
    be<u32> rng;    // +0x00 seed pointer
    be<u32> base;   // +0x04
    u8 _08[0x28];
    be<f32> at_30;  // +0x30
};

// Rand-range into blob slot at self.cursor (+0xc).
struct ParamRandWrite {
    bep<const void> vt;
    be<f32> lo;       // +0x04
    be<f32> hi;       // +0x08
    be<u32> cursor;   // +0x0c
};

// @gow1 00276d18 @gow2 00197568
void param_rand_write_ctx(const ParamRandWrite* o, ParamEvalCtx* ctx) {
    u32* rng = reinterpret_cast<u32*>(uintptr_t(u32(ctx->rng)));
    const f64 v = gaussian(f64(f32(o->lo)), f64(f32(o->hi)), rng);
    *reinterpret_cast<f32*>(uintptr_t(u32(ctx->base)) + u32(o->cursor)) = f32(v);
}

struct ParamCursorLoad {
    bep<const void> vt;
    be<u32> _04, _08, _0c, _10;
    be<u32> cursor_14;  // +0x14
};

struct ParamCursorLoadShort {
    bep<const void> vt;
    be<u32> _04, _08;
    be<u32> cursor_0c;  // +0x0c
};

// Load float from (ctx.base + cursor). Twins share bodies; dual-tagged where identical.
// @gow1 00276d74 @gow2 001975c4 @gow1 00276da4 @gow2 001975f4 @gow1 00276dec @gow2 0019763c @gow1 00276e1c @gow2 0019766c
f64 param_load_float_14(const ParamCursorLoad* o, const ParamEvalCtx* ctx) {
    return f64(*reinterpret_cast<const f32*>(uintptr_t(u32(ctx->base)) + u32(o->cursor_14)));
}

// @gow1 00276d8c @gow2 001975dc @gow1 00276dbc @gow2 0019760c @gow1 00276dd4 @gow2 00197624 @gow1 00276e04 @gow2 00197654
f64 param_load_float_0c(const ParamCursorLoadShort* o, const ParamEvalCtx* ctx) {
    return f64(*reinterpret_cast<const f32*>(uintptr_t(u32(ctx->base)) + u32(o->cursor_0c)));
}

// @gow1 00276e34 @gow2 00197684
void* param_memcpy12(void* out, const ParamCursorLoadShort* self, const ParamEvalCtx* ctx) {
    const u8* src = reinterpret_cast<const u8*>(uintptr_t(u32(ctx->base)) + u32(self->cursor_0c));
    std::memcpy(out, src, 0xc);
    return out;
}

struct ParamCursorLoad24 {
    bep<const void> vt;
    be<u32> pad[8];
    be<u32> cursor_24;  // +0x24
};

// @gow1 00276e80 @gow2 001976d0
void* param_memcpy16_at24(void* out, const ParamCursorLoad24* self, const ParamEvalCtx* ctx) {
    const u8* src = reinterpret_cast<const u8*>(uintptr_t(u32(ctx->base)) + u32(self->cursor_24));
    std::memcpy(out, src, 0x10);
    return out;
}

struct ParamChildAt20 {
    bep<const void> vt;
    u8 _04[0x1c];
    be<u32> child_px;  // +0x20 SharedPtr.px
};

// @gow1 00276ecc @gow2 0019771c
void param_eval_child_to_float(const ParamChildAt20* o, void* /*unused*/, f32* out) {
    *out = f32(call_float1(reinterpret_cast<void*>(uintptr_t(u32(o->child_px)))));
}

// Accumulate: if ctx.time advanced past last, integrate child float into acc, then scale/fmod/bias.
struct ParamAccumulate {
    bep<const void> vt;
    be<u32> child_px;  // +0x04
    be<u32> _08;
    be<f32> scale;     // +0x0c
    be<f32> mod;       // +0x10
    be<f32> bias;      // +0x14
    be<u32> acc_cur;   // +0x18
    be<u32> time_cur;  // +0x1c
};

// @gow1 00276f20 @gow2 00197770
f64 param_accumulate_evaluate(ParamAccumulate* o, ParamEvalCtx* ctx) {
    f32* last = reinterpret_cast<f32*>(uintptr_t(u32(ctx->base)) + u32(o->time_cur));
    f32* acc = reinterpret_cast<f32*>(uintptr_t(u32(ctx->base)) + u32(o->acc_cur));
    const f32 now = f32(ctx->at_30);
    f64 dt = f64(now - *last);
    if (0.0 < dt) {
        *last = now;
        const f64 rate = call_float1(reinterpret_cast<void*>(uintptr_t(u32(o->child_px))));
        *acc = f32(dt * rate + f64(*acc));
    }
    f64 d = f64(*acc * f32(o->scale));
    const f32 mod = f32(o->mod);
    if (0.0 < f64(mod)) d = f64(std::fmod(f32(d), mod));
    return f64(f32(d + f64(f32(o->bias))));
}

// Turbulence-ish: scale * float0 * vnoise4d(pos * float1, float2) added into out xyz.
struct ParamNoiseAccum {
    bep<const void> vt;
    be<u32> amp_px;    // +0x04
    be<u32> _08;
    be<u32> scale_px;  // +0x0c
    be<u32> _10;
    be<u32> w_px;      // +0x14
};

// @gow1 00277008 @gow2 00197858
s32 param_noise_accum(f32 amp_scale, ParamNoiseAccum* o, void* ctx, const be<f32>* pos, be<f32>* out) {
    const f64 amp = call_float1(reinterpret_cast<void*>(uintptr_t(u32(o->amp_px)))) * f64(amp_scale);
    const f32 s = f32(call_float2(reinterpret_cast<void*>(uintptr_t(u32(o->scale_px))), ctx));
    const f32 w = f32(call_float2(reinterpret_cast<void*>(uintptr_t(u32(o->w_px))), ctx));
    be<f32> scaled[3] = {be<f32>(f32(pos[0]) * s), be<f32>(f32(pos[1]) * s), be<f32>(f32(pos[2]) * s)};
    be<f32> noise[3]{};
    component::vnoise4d(noise, scaled, w);
    out[0] = f32(f64(f32(out[0])) + amp * f64(f32(noise[0])));
    out[1] = f32(f64(f32(out[1])) + amp * f64(f32(noise[1])));
    out[2] = f32(f64(f32(out[2])) + amp * f64(f32(noise[2])));
    return 0;
}

// Random sphere direction: evaluate radius child, write unit-sphere * radius into out.
struct ParamRandSphere {
    bep<const void> vt;
    be<u32> radius_px;  // +0x04
};

// @gow1 00277158 @gow2 001979a8
be<f32>* param_rand_sphere(be<f32>* out, ParamRandSphere* o, ParamEvalCtx* ctx) {
    const f32 radius = f32(call_float2(reinterpret_cast<void*>(uintptr_t(u32(o->radius_px))), ctx));
    // the evaluators' out vectors are native f32[3] (fx/eval_run.cpp); random_sphere_vec makes PS3-order floats
    be<f32> v[3]{};
    component::random_sphere_vec(v, reinterpret_cast<be<u32>*>(uintptr_t(u32(ctx->rng))), radius);
    f32* o3 = reinterpret_cast<f32*>(out);
    for (u32 i = 0; i < 3; ++i) o3[i] = f32(v[i]);
    return out;
}

struct ParamThresh {
    bep<const void> vt;
    be<u32> child_px;  // +0x04
};

// @gow1 002771cc @gow2 00197a1c
bool param_thresh_half(ParamThresh* o) {
    return 0.5 <= call_float1(reinterpret_cast<void*>(uintptr_t(u32(o->child_px))));
}

// Catmull-Rom float spline over four value children + three knot times + driver.
struct ParamCatmull4 {
    bep<const void> vt;
    be<u32> t0_px;   // +0x04
    be<u32> _08;
    be<u32> v0_px;   // +0x0c
    be<u32> _10;
    be<u32> t1_px;   // +0x14
    be<u32> _18;
    be<u32> v1_px;   // +0x1c
    be<u32> _20;
    be<u32> t2_px;   // +0x24
    be<u32> _28;
    be<u32> v2_px;   // +0x2c
    be<u32> _30;
    be<u32> t3_px;   // +0x34
    be<u32> _38;
    be<u32> v3_px;   // +0x3c
    be<u32> _40;
    be<u32> drv_px;  // +0x44
};

static void* px(const be<u32>& p) { return reinterpret_cast<void*>(uintptr_t(u32(p))); }

// @gow1 0027722c @gow2 00197a7c
f64 param_catmull4_evaluate(ParamCatmull4* o, void* ctx) {
    const f64 drv = call_float1(px(o->drv_px));
    const f64 t0 = call_float2(px(o->t0_px), ctx);
    f64 v0 = call_float2(px(o->v0_px), ctx);
    if (t0 > drv) return v0;

    const f64 t1 = call_float2(px(o->t1_px), ctx);
    const f64 v1 = call_float2(px(o->v1_px), ctx);
    const f64 v2 = call_float2(px(o->v2_px), ctx);
    if (drv < t1) {
        return f64(component::catmull_eval(f32(f64(f32(v0 + v0)) - f32(v1)), f32(v0), f32(v1), f32(v2),
                               f32(f32(drv - t0) / f32(t1 - t0))));
    }
    const f64 t2 = call_float2(px(o->t2_px), ctx);
    const f64 v3 = call_float2(px(o->v3_px), ctx);
    if (drv < t2) {
        return f64(component::catmull_eval(f32(v0), f32(v1), f32(v2), f32(v3), f32(f32(drv - t1) / f32(t2 - t1))));
    }
    f64 out = v3;
    const f64 t3 = call_float2(px(o->t3_px), ctx);
    if (drv <= t3) {
        out = f64(component::catmull_eval(f32(v1), f32(v2), f32(v3), f32(f64(f32(v3 + v3)) - f32(v2)),
                              f32(f32(drv - t2) / f32(t3 - t2))));
    }
    return out;
}

// Three-knot Catmull (driver + t0/t1/t2 + v0/v1/v2).
struct ParamCatmull3 {
    bep<const void> vt;
    be<u32> t0_px;   // +0x04
    be<u32> _08;
    be<u32> v0_px;   // +0x0c
    be<u32> _10;
    be<u32> t1_px;   // +0x14
    be<u32> _18;
    be<u32> v1_px;   // +0x1c
    be<u32> _20;
    be<u32> t2_px;   // +0x24
    be<u32> _28;
    be<u32> v2_px;   // +0x2c
    be<u32> _30;
    be<u32> drv_px;  // +0x34
};

// @gow1 0027755c @gow2 00197dac
f64 param_catmull3_evaluate(ParamCatmull3* o, void* ctx) {
    const f64 drv = call_float1(px(o->drv_px));
    const f64 t0 = call_float2(px(o->t0_px), ctx);
    f64 v0 = call_float2(px(o->v0_px), ctx);
    f64 out = v0;
    if (t0 > drv) return out;

    const f64 t1 = call_float2(px(o->t1_px), ctx);
    const f64 v1 = call_float2(px(o->v1_px), ctx);
    const f64 v2 = call_float2(px(o->v2_px), ctx);
    if (drv < t1) {
        return f64(component::catmull_eval(f32(f64(f32(v0 + v0)) - f32(v1)), f32(v0), f32(v1), f32(v2),
                               f32(f32(drv - t0) / f32(t1 - t0))));
    }
    const f64 t2 = call_float2(px(o->t2_px), ctx);
    if (drv <= t2) {
        out = f64(component::catmull_eval(f32(v0), f32(v1), f32(v2), f32(f64(f32(v2 + v2)) - f32(v1)),
                              f32(f32(drv - t1) / f32(t2 - t1))));
    }
    return out;
}

struct ParamRandPair {
    bep<const void> vt;
    be<u32> a_px;  // +0x04
    be<u32> _08;
    be<u32> b_px;  // +0x0c
};

// @gow1 002777ec @gow2 0019803c
void param_rand_pair_apply(ParamRandPair* o, ParamEvalCtx* ctx) {
    const f64 a = call_float1(px(o->a_px));
    const f64 b = call_float2(px(o->b_px), ctx);
    gaussian(a, b, reinterpret_cast<u32*>(uintptr_t(u32(ctx->rng))));
}

// Sample-and-hold: if trigger > held_time + duration, latch value child into blob.
struct ParamSampleHold {
    bep<const void> vt;
    be<u32> value_px;   // +0x04
    be<u32> _08;
    be<u32> dur_px;     // +0x0c
    be<u32> _10;
    be<u32> trig_px;    // +0x14
    be<u32> _18;
    be<u32> held_cur;   // +0x1c
    be<u32> time_cur;   // +0x20
};

// @gow1 00277894 @gow2 001980e4
f64 param_sample_hold_evaluate(ParamSampleHold* o, ParamEvalCtx* ctx) {
    const f64 trig = call_float2(px(o->trig_px), ctx);
    const f64 dur = call_float2(px(o->dur_px), ctx);
    const u32 base = u32(ctx->base);
    f32* held = reinterpret_cast<f32*>(uintptr_t(base) + u32(o->held_cur));
    f32* stamp = reinterpret_cast<f32*>(uintptr_t(base) + u32(o->time_cur));
    if (trig <= f64(f32(dur + f64(*stamp)))) return f64(*held);
    const f64 v = call_float2(px(o->value_px), ctx);
    *held = f32(v);
    *stamp = f32(trig);
    return v;
}

// Select child by comparing driver to threshold (optional fmod of driver).
struct ParamSelect2 {
    bep<const void> vt;
    be<u32> thr_px;    // +0x04
    be<u32> _08;
    be<u32> a_px;      // +0x0c
    be<u32> _10;
    be<u32> b_src_px;  // +0x14  (range/mod partner when flag set)
    be<u32> _18;
    be<u32> b_px;      // +0x1c
    be<u32> _20;
    u8 use_mod;        // +0x24
    u8 pad[3];
    be<u32> drv_px;    // +0x28
};

// @gow1 002779e8 @gow2 00198238
void param_select2_evaluate(ParamSelect2* o, void* ctx) {
    f64 drv = call_float1(px(o->drv_px));
    const f64 thr = call_float2(px(o->thr_px), ctx);
    if (o->use_mod != 0) {
        const f64 span = call_float2(px(o->b_src_px), ctx);
        drv = f64(std::fmod(f32(drv), f32(f64(f32(thr + span)))));
    }
    void* chosen = (drv <= thr) ? px(o->a_px) : px(o->b_px);
    call_float2(chosen, ctx);
}

struct ParamSplineEval {
    bep<const void> vt;
    u8 slot[0x20];     // EvalInputSlot @ +0x04
    be<u32> x_px;      // +0x24
};

// @gow1 00277b18 @gow2 00198368
void param_spline_slot_evaluate(ParamSplineEval* o, void* ctx) {
    u8 cache[72]{};
    const f32 x = f32(call_float1(px(o->x_px)));
    slot_evaluate(x, o->slot, ctx, cache);
}

struct ParamChildAt {
    bep<const void> vt;
    be<u32> child_px;
};

// @gow1 00277b9c @gow2 001983ec
void param_call_child_1c_at20(void* self, void* arg) {
    call_slot_1c(px(*reinterpret_cast<be<u32>*>(static_cast<u8*>(self) + 0x20)), arg);
}

// Notify child +0x04, then zero cursor_a and stamp cursor_b with ctx.at_30.
struct ParamResetStamp {
    bep<const void> vt;
    be<u32> child_px;  // +0x04
    be<u32> _08[3];
    be<u32> cur_a;     // +0x18
    be<u32> cur_b;     // +0x1c
};

// @gow1 00277bf0 @gow2 00198440
void param_reset_stamp(ParamResetStamp* o, ParamEvalCtx* ctx) {
    call_slot_1c(px(o->child_px), ctx);
    const u32 base = u32(ctx->base);
    *reinterpret_cast<be<u32>*>(uintptr_t(base) + u32(o->cur_a)) = 0;
    *reinterpret_cast<be<u32>*>(uintptr_t(base) + u32(o->cur_b)) =
        *reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(ctx) + 0x30);
}

struct ParamTwoChildren {
    bep<const void> vt;
    be<u32> a_px;  // +0x04
    be<u32> _08;
    be<u32> b_px;  // +0x0c
};

// @gow1 00277c88 @gow2 001984d8 @gow1 002787f4 @gow2 00199044 @gow1 00278ee0 @gow2 00199730 @gow1 002790d8 @gow2 00199928 @gow1 002796d0 @gow2 00199f20
// @gow1 0027c0c4 @gow2 0019c914 @gow1 0027c168 @gow2 0019c9b8 @gow1 0027c434 @gow2 0019cc84 @gow1 0027c97c @gow2 0019d1cc @gow1 0027d99c @gow2 0019e1ec
void param_call_two_1c(ParamTwoChildren* o, void* arg) {
    call_slot_1c(px(o->a_px), arg);
    call_slot_1c(px(o->b_px), arg);
}

struct ParamEvalStamp {
    bep<const void> vt;
    be<u32> a_px;   // +0x04
    be<u32> _08;
    be<u32> b_px;   // +0x0c
    be<u32> _10;
    be<u32> val_cur;  // +0x14
    be<u32> time_cur; // +0x18
};

// @gow1 00277d2c @gow2 0019857c
void param_eval_stamp(ParamEvalStamp* o, ParamEvalCtx* ctx) {
    call_slot_1c(px(o->a_px), ctx);
    call_slot_1c(px(o->b_px), ctx);
    const f64 v = call_float2(px(o->a_px), ctx);
    const u32 base = u32(ctx->base);
    *reinterpret_cast<f32*>(uintptr_t(base) + u32(o->val_cur)) = f32(v);
    *reinterpret_cast<be<u32>*>(uintptr_t(base) + u32(o->time_cur)) =
        *reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(ctx) + 0x30);
}

struct ParamFiveChildren {
    bep<const void> vt;
    be<u32> c0;  // +0x04
    be<u32> _08;
    be<u32> c1;  // +0x0c
    be<u32> _10;
    be<u32> c2;  // +0x14
    be<u32> _18;
    be<u32> c3;  // +0x1c
    be<u32> _20;
    be<u32> c4;  // +0x24
};

// @gow1 00277e48 @gow2 00198698
void param_call_five_1c(ParamFiveChildren* o, void* arg) {
    call_slot_1c(px(o->c0), arg);
    call_slot_1c(px(o->c1), arg);
    call_slot_1c(px(o->c2), arg);
    call_slot_1c(px(o->c3), arg);
    call_slot_1c(px(o->c4), arg);
}

static void call_1c_at(void* self, u32 off, void* arg) {
    call_slot_1c(px(*reinterpret_cast<be<u32>*>(static_cast<u8*>(self) + off)), arg);
}

// Irregular child pack at +4/+0xc/+0x18/+0x20.
// @gow1 00277f94 @gow2 001987e4
void param_call_1c_4_c_18_20(void* self, void* arg) {
    call_1c_at(self, 0x04, arg);
    call_1c_at(self, 0x0c, arg);
    call_1c_at(self, 0x18, arg);
    call_1c_at(self, 0x20, arg);
}

struct ParamThreeChildren {
    bep<const void> vt;
    be<u32> c0;  // +0x04
    be<u32> _08;
    be<u32> c1;  // +0x0c
    be<u32> _10;
    be<u32> c2;  // +0x14
};

// @gow1 002780a8 @gow2 001988f8 @gow1 002785e8 @gow2 00198e38 @gow1 00278718 @gow2 00198f68 @gow1 0027c65c @gow2 0019ceac @gow1 0027d8c0 @gow2 0019e110
void param_call_three_1c(ParamThreeChildren* o, void* arg) {
    call_slot_1c(px(o->c0), arg);
    call_slot_1c(px(o->c1), arg);
    call_slot_1c(px(o->c2), arg);
}

struct ParamFourChildren {
    bep<const void> vt;
    be<u32> c0;  // +0x04
    be<u32> _08;
    be<u32> c1;  // +0x0c
    be<u32> _10;
    be<u32> c2;  // +0x14
    be<u32> _18;
    be<u32> c3;  // +0x1c
};

// @gow1 00278184 @gow2 001989d4 @gow1 002782ec @gow2 00198b3c @gow1 0027cbc4 @gow2 0019d414 @gow1 0027ccd8 @gow2 0019d528
void param_call_four_1c(ParamFourChildren* o, void* arg) {
    call_slot_1c(px(o->c0), arg);
    call_slot_1c(px(o->c1), arg);
    call_slot_1c(px(o->c2), arg);
    call_slot_1c(px(o->c3), arg);
}

// @gow1 00278298 @gow2 00198ae8
void param_call_1c_at84(void* self, void* arg) { call_1c_at(self, 0x84, arg); }

// @gow1 00278400 @gow2 00198c50 @gow1 00278594 @gow2 00198de4 @gow1 002786c4 @gow2 00198f14 @gow1 0027c928 @gow2 0019d178
void param_call_1c_at04(void* self, void* arg) { call_1c_at(self, 0x04, arg); }

// @gow1 00278454 @gow2 00198ca4
void param_call_1c_at64(void* self, void* arg) { call_1c_at(self, 0x64, arg); }

struct ParamRandSphereWrite {
    bep<const void> vt;
    be<u32> radius_px;  // +0x04
    be<u32> _08;
    be<u32> cursor;     // +0x0c
};

// Notify radius child, evaluate radius, write random sphere xyz into blob.
// @gow1 002784a8 @gow2 00198cf8
void param_rand_sphere_write(ParamRandSphereWrite* o, ParamEvalCtx* ctx) {
    void* child = px(o->radius_px);
    if (child) {
        call_slot_1c(child, ctx);
        child = px(o->radius_px);
    }
    const f32 radius = f32(call_float2(child, ctx));
    be<f32> local[3]{};
    component::random_sphere_vec(local, reinterpret_cast<be<u32>*>(uintptr_t(u32(ctx->rng))), radius);
    // the state block holds native floats (param_memcpy12 copies them to the native out vector)
    auto* dst = reinterpret_cast<f32*>(uintptr_t(u32(ctx->base)) + u32(o->cursor));
    dst[0] = f32(local[0]);
    dst[1] = f32(local[1]);
    dst[2] = f32(local[2]);
}

struct ParamCoinFlipWrite {
    bep<const void> vt;
    be<u32> a_px;    // +0x04
    be<u32> _08;
    be<u32> b_px;    // +0x0c
    be<u32> _10;
    be<u32> cursor;  // +0x14
};

// LCG coin-flip between two float children; write into blob.
// @gow1 00278898 @gow2 001990e8
void param_coin_flip_write(ParamCoinFlipWrite* o, ParamEvalCtx* ctx) {
    call_slot_1c(px(o->a_px), ctx);
    call_slot_1c(px(o->b_px), ctx);
    u32* seed = reinterpret_cast<u32*>(uintptr_t(u32(ctx->rng)));
    const u32 u = *seed * 0x41c64e6du + 0x3039u;
    *seed = u;
    void* chosen = ((u >> 31) & 1u) == 0 ? px(o->a_px) : px(o->b_px);
    const f64 v = call_float2(chosen, ctx);
    *reinterpret_cast<f32*>(uintptr_t(u32(ctx->base)) + u32(o->cursor)) = f32(v);
}

// Layout: SharedPtr px at +4+8*i. Helper walks fixed offsets.
// @gow1 002789dc @gow2 0019922c @gow1 0027d34c @gow2 0019db9c
void param_call_nine_1c(void* self, void* arg) {
    static constexpr u32 kOff[] = {0x04, 0x0c, 0x14, 0x1c, 0x24, 0x2c, 0x34, 0x3c, 0x44};
    for (u32 off : kOff) call_1c_at(self, off, arg);
}

// @gow1 00278c08 @gow2 00199458 @gow1 0027d578 @gow2 0019ddc8
void param_call_seven_1c(void* self, void* arg) {
    static constexpr u32 kOff[] = {0x04, 0x0c, 0x14, 0x1c, 0x24, 0x2c, 0x34};
    for (u32 off : kOff) call_1c_at(self, off, arg);
}

// @gow1 00278dc4 @gow2 00199614
void param_call_1c_at18(void* self, void* arg) { call_1c_at(self, 0x18, arg); }

struct ParamEvalWrite {
    bep<const void> vt;
    be<u32> child_px;  // +0x04
    be<u32> _08;
    be<u32> cursor;    // +0x0c
};

// @gow1 00278e18 @gow2 00199668
void param_eval_write(ParamEvalWrite* o, ParamEvalCtx* ctx) {
    void* child = px(o->child_px);
    if (child) {
        call_slot_1c(child, ctx);
        child = px(o->child_px);
    }
    const f64 v = call_float2(child, ctx);
    *reinterpret_cast<f32*>(uintptr_t(u32(ctx->base)) + u32(o->cursor)) = f32(v);
}

struct ParamRandRangeWrite {
    bep<const void> vt;
    be<u32> lo_px;   // +0x04
    be<u32> _08;
    be<u32> hi_px;   // +0x0c
    be<u32> _10;
    be<u32> cursor;  // +0x14
};

// @gow1 00278f84 @gow2 001997d4
void param_rand_range_write(ParamRandRangeWrite* o, ParamEvalCtx* ctx) {
    call_slot_1c(px(o->lo_px), ctx);
    call_slot_1c(px(o->hi_px), ctx);
    const f64 lo = call_float2(px(o->lo_px), ctx);
    const f64 hi = call_float2(px(o->hi_px), ctx);
    const f64 v = gaussian(lo, hi, reinterpret_cast<u32*>(uintptr_t(u32(ctx->rng))));
    *reinterpret_cast<f32*>(uintptr_t(u32(ctx->base)) + u32(o->cursor)) = f32(v);
}

// base + span * (2*u - 1) where u is LCG unit in [0,1).
// @gow1 0027917c @gow2 001999cc
void param_rand_unit_span_write(ParamRandRangeWrite* o, ParamEvalCtx* ctx) {
    call_slot_1c(px(o->lo_px), ctx);
    call_slot_1c(px(o->hi_px), ctx);
    const f64 base = call_float2(px(o->lo_px), ctx);
    const f64 span = call_float2(px(o->hi_px), ctx);
    u32* seed = reinterpret_cast<u32*>(uintptr_t(u32(ctx->rng)));
    const u32 u = *seed * 0x41c64e6du + 0x3039u;
    *seed = u;
    constexpr f32 kScale = 3.725290298461914e-09f;  // 1/2^28
    const f32 t = f32(u & 0xfffffffu) * kScale - 0.5f;
    *reinterpret_cast<f32*>(uintptr_t(u32(ctx->base)) + u32(o->cursor)) =
        f32(span * f64(t + t) + base);
}

struct ParamTwoChildrenAlt {
    bep<const void> vt;
    be<u32> _04;
    be<u32> a_px;  // +0x08
    be<u32> _0c;
    be<u32> b_px;  // +0x10
};

// @gow1 00279300 @gow2 00199b50 @gow1 0027c20c @gow2 0019ca5c @gow1 0027d81c @gow2 0019e06c
void param_call_two_1c_8_10(ParamTwoChildrenAlt* o, void* arg) {
    call_slot_1c(px(o->a_px), arg);
    call_slot_1c(px(o->b_px), arg);
}

struct ParamDualStamp {
    bep<const void> vt;
    be<u32> a_px;     // +0x04
    be<u32> _08;
    be<u32> b_px;     // +0x0c
    be<u32> _10;
    be<u32> trig_px;  // +0x14
    be<u32> _18;
    be<u32> cur_a;    // +0x1c
    be<u32> cur_b;    // +0x20
};

// Notify three children; write eval(a) and eval(trig) into blob cursors.
// @gow1 002793a4 @gow2 00199bf4
void param_dual_stamp_write(ParamDualStamp* o, ParamEvalCtx* ctx) {
    call_slot_1c(px(o->a_px), ctx);
    call_slot_1c(px(o->b_px), ctx);
    void* trig = px(o->trig_px);
    if (trig) {
        call_slot_1c(trig, ctx);
        trig = px(o->trig_px);
    }
    const f64 t = call_float2(trig, ctx);
    const f64 a = call_float2(px(o->a_px), ctx);
    const u32 base = u32(ctx->base);
    *reinterpret_cast<f32*>(uintptr_t(base) + u32(o->cur_a)) = f32(a);
    *reinterpret_cast<f32*>(uintptr_t(base) + u32(o->cur_b)) = f32(t);
}

// @gow1 00279530 @gow2 00199d80
void param_call_1c_4_c_14_1c_28(void* self, void* arg) {
    static constexpr u32 kOff[] = {0x04, 0x0c, 0x14, 0x1c, 0x28};
    for (u32 off : kOff) call_1c_at(self, off, arg);
}

// @gow1 0027967c @gow2 00199ecc
void param_call_1c_at24(void* self, void* arg) { call_1c_at(self, 0x24, arg); }

// Lerp: base + u * (hi - lo) with u = LCG unit in [0,1).
// @gow1 00279774 @gow2 00199fc4
void param_rand_lerp_write(ParamRandRangeWrite* o, ParamEvalCtx* ctx) {
    call_slot_1c(px(o->lo_px), ctx);
    call_slot_1c(px(o->hi_px), ctx);
    const f64 lo = call_float2(px(o->lo_px), ctx);
    const f64 hi = call_float2(px(o->hi_px), ctx);
    u32* seed = reinterpret_cast<u32*>(uintptr_t(u32(ctx->rng)));
    const u32 u = *seed * 0x41c64e6du + 0x3039u;
    *seed = u;
    constexpr f32 kScale = 3.725290298461914e-09f;
    *reinterpret_cast<f32*>(uintptr_t(u32(ctx->base)) + u32(o->cursor)) =
        f32(f64(f32(u & 0xfffffffu) * kScale) * (hi - lo) + lo);
}

static void call_slot_0c(void* eval) {
    if (!eval) return;
    using Fn = void (*)(void*);
    reinterpret_cast<Fn>(const_cast<void*>(eval_vt(eval)[3]))(eval);
}

static void call_0c_at(void* self, u32 off) {
    call_slot_0c(px(*reinterpret_cast<be<u32>*>(static_cast<u8*>(self) + off)));
}

// @gow1 00279900 @gow2 0019a150
void param_call_0c_at20(void* self) { call_0c_at(self, 0x20); }

// @gow1 00279950 @gow2 0019a1a0 @gow1 0027a468 @gow2 0019acb8 @gow1 0027a508 @gow2 0019ad58 @gow1 0027a558 @gow2 0019ada8 @gow1 0027a66c @gow2 0019aebc @gow1 0027ac80 @gow2 0019b4d0
// @gow1 0027bd30 @gow2 0019c580 @gow1 0027de94 @gow2 0019e6e4
void param_call_0c_at04(void* self) { call_0c_at(self, 0x04); }

// @gow1 002799a0 @gow2 0019a1f0 @gow1 00279a30 @gow2 0019a280 @gow1 00279ac0 @gow2 0019a310 @gow1 00279e20 @gow2 0019a670 @gow1 00279eb0 @gow2 0019a700
// @gow1 0027a780 @gow2 0019afd0 @gow1 0027a810 @gow2 0019b060 @gow1 0027acd0 @gow2 0019b520 @gow1 0027ad60 @gow2 0019b5b0 @gow1 0027adf0 @gow2 0019b640
// @gow1 0027b2d4 @gow2 0019bb24 @gow1 0027b364 @gow2 0019bbb4 @gow1 0027b5e4 @gow2 0019be34 @gow1 0027bd80 @gow2 0019c5d0 @gow1 0027e038 @gow2 0019e888
void param_call_two_0c(ParamTwoChildren* o) {
    call_slot_0c(px(o->a_px));
    call_slot_0c(px(o->b_px));
}

// @gow1 00279b50 @gow2 0019a3a0 @gow1 0027b3f4 @gow2 0019bc44 @gow1 0027dee4 @gow2 0019e734
void param_call_two_0c_8_10(ParamTwoChildrenAlt* o) {
    call_slot_0c(px(o->a_px));
    call_slot_0c(px(o->b_px));
}

// @gow1 00279be0 @gow2 0019a430 @gow1 0027a164 @gow2 0019a9b4 @gow1 0027a5a8 @gow2 0019adf8 @gow1 0027a6bc @gow2 0019af0c
// @gow1 0027b928 @gow2 0019c178 @gow1 0027be10 @gow2 0019c660 @gow1 0027da40 @gow2 0019e290 @gow1 0027df74 @gow2 0019e7c4
void param_call_three_0c(ParamThreeChildren* o) {
    call_slot_0c(px(o->c0));
    call_slot_0c(px(o->c1));
    call_slot_0c(px(o->c2));
}

// @gow1 00279ca4 @gow2 0019a4f4
void param_call_0c_4_c_14_1c_28(void* self) {
    static constexpr u32 kOff[] = {0x04, 0x0c, 0x14, 0x1c, 0x28};
    for (u32 off : kOff) call_0c_at(self, off);
}

// @gow1 00279dd0 @gow2 0019a620
void param_call_0c_at24(void* self) { call_0c_at(self, 0x24); }

// @gow1 00279f40 @gow2 0019a790
void param_call_five_0c(ParamFiveChildren* o) {
    call_slot_0c(px(o->c0));
    call_slot_0c(px(o->c1));
    call_slot_0c(px(o->c2));
    call_slot_0c(px(o->c3));
    call_slot_0c(px(o->c4));
}

// @gow1 0027a06c @gow2 0019a8bc
void param_call_0c_4_c_18_20(void* self) {
    call_0c_at(self, 0x04);
    call_0c_at(self, 0x0c);
    call_0c_at(self, 0x18);
    call_0c_at(self, 0x20);
}

// @gow1 0027a228 @gow2 0019aa78 @gow1 0027a370 @gow2 0019abc0 @gow1 0027bed4 @gow2 0019c724 @gow1 0027bfcc @gow2 0019c81c
void param_call_four_0c(ParamFourChildren* o) {
    call_slot_0c(px(o->c0));
    call_slot_0c(px(o->c1));
    call_slot_0c(px(o->c2));
    call_slot_0c(px(o->c3));
}

// @gow1 0027a320 @gow2 0019ab70
void param_call_0c_at84(void* self) { call_0c_at(self, 0x84); }

// @gow1 0027a4b8 @gow2 0019ad08
void param_call_0c_at64(void* self) { call_0c_at(self, 0x64); }

// @gow1 0027a8a0 @gow2 0019b0f0 @gow1 0027db04 @gow2 0019e354
void param_call_nine_0c(void* self) {
    static constexpr u32 kOff[] = {0x04, 0x0c, 0x14, 0x1c, 0x24, 0x2c, 0x34, 0x3c, 0x44};
    for (u32 off : kOff) call_0c_at(self, off);
}

// @gow1 0027aa9c @gow2 0019b2ec @gow1 0027dd00 @gow2 0019e550
void param_call_seven_0c(void* self) {
    static constexpr u32 kOff[] = {0x04, 0x0c, 0x14, 0x1c, 0x24, 0x2c, 0x34};
    for (u32 off : kOff) call_0c_at(self, off);
}

// @gow1 0027ac30 @gow2 0019b480
void param_call_0c_at18(void* self) { call_0c_at(self, 0x18); }

struct ParamZero3Eval {
    bep<const void> vt;
    be<u32> a, b;
};

// @gow1 0027ae80 @gow2 0019b6d0
void param_zero3_construct_e(ParamZero3Eval* o) {
    o->vt = &fx::g_cbe_convert_float_to_bool_vt;
    o->a = o->b = 0;
}

struct ParamCursorObjEval {
    bep<const void> vt;
    be<u32> _04, _08, _0c, _10;
    be<u32> cursor;
};

// @gow1 0027ae98 @gow2 0019b6e8
void param_cursor_construct_e(ParamCursorObjEval* o, u32* cursor) {
    o->vt = &fx::g_cfe_initial_random_vt;
    o->_04 = 0;
    const u32 aligned = (*cursor + 3u) & ~3u;
    o->_08 = 0;
    o->_10 = 0;
    *cursor = aligned + 4;
    o->_0c = 0;
    o->cursor = aligned;
}

struct ParamTwoVec {
    bep<const void> vt;
    be<u32> a_px;  // +0x04
    be<u32> _08;
    be<u32> b_px;  // +0x0c
};

// Distance between two vector children.
// @gow1 0027aed8 @gow2 0019b728
f64 param_vec_distance(ParamTwoVec* o, void* ctx) {
    f32 a[3]{}, b[3]{};
    call_vector(a, px(o->a_px), ctx);
    call_vector(b, px(o->b_px), ctx);
    const f32 dx = b[0] - a[0];
    const f32 dy = b[1] - a[1];
    const f32 dz = b[2] - a[2];
    return f64(std::sqrt(dx * dx + dy * dy + dz * dz));
}

struct ParamOneVec {
    bep<const void> vt;
    be<u32> v_px;  // +0x04
};

// out += scale * vector_child (a particle velocity modifier: the velocity is the sixth word argument, r8)
// @gow1 0027afa0 @gow2 0019b7f0
s32 param_vec_scale_add(f32 scale, ParamOneVec* o, void* ctx, void*, void*, void*, f32* out) {
    f32 v[3]{};
    call_vector(v, px(o->v_px), ctx);
    out[0] = std::fma(scale, v[0], out[0]);
    out[1] = std::fma(scale, v[1], out[1]);
    out[2] = std::fma(scale, v[2], out[2]);
    return 0;
}

struct ParamVecLerp {
    bep<const void> vt;
    be<u32> v_px;     // +0x04
    be<u32> _08;
    be<u32> weight_px;  // +0x0c
};

// out = lerp(out, vector, scale * weight_float)
// @gow1 0027b038 @gow2 0019b888
s32 param_vec_lerp_add(f32 scale, ParamVecLerp* o, void* ctx, void*, void*, void*, f32* out) {
    f64 w = call_float1(px(o->weight_px)) * f64(scale);
    f32 v[3]{};
    call_vector(v, px(o->v_px), ctx);
    const f32 t = f32(w);
    const f32 u = f32(1.0 - w);
    out[0] = u * out[0] + f32(f64(t) * f64(v[0]));
    out[1] = u * out[1] + f32(f64(t) * f64(v[1]));
    out[2] = u * out[2] + f32(f64(t) * f64(v[2]));
    return 0;
}

struct ParamVecSampleHold {
    bep<const void> vt;
    be<u32> value_px;  // +0x04
    be<u32> _08;
    be<u32> dur_px;    // +0x0c
    be<u32> _10;
    be<u32> trig_px;   // +0x14
    be<u32> _18;
    be<u32> held_cur;  // +0x1c
    be<u32> time_cur;  // +0x20
};

// @gow1 0027b138 @gow2 0019b988
void* param_vec_sample_hold(void* out, ParamVecSampleHold* o, ParamEvalCtx* ctx) {
    const f64 trig = call_float2(px(o->trig_px), ctx);
    const f64 dur = call_float2(px(o->dur_px), ctx);
    const u32 base = u32(ctx->base);
    void* held = reinterpret_cast<void*>(uintptr_t(base) + u32(o->held_cur));
    f32* stamp = reinterpret_cast<f32*>(uintptr_t(base) + u32(o->time_cur));
    if (trig <= f64(f32(dur + f64(*stamp)))) {
        std::memcpy(out, held, 0xc);
        return out;
    }
    f32 v[3]{};
    call_vector(v, px(o->value_px), ctx);
    std::memcpy(held, v, 0xc);
    *stamp = f32(trig);
    std::memcpy(out, v, 0xc);
    return out;
}

// @gow1 0027b484 @gow2 0019bcd4
void param_call_six_0c(void* self) {
    static constexpr u32 kOff[] = {0x04, 0x0c, 0x14, 0x1c, 0x24, 0x2c};
    for (u32 off : kOff) call_0c_at(self, off);
}

// Evaluate two optional vector children into out_a / out_b (zeros if missing).
// @gow1 0027b674 @gow2 0019bec4
void param_eval_two_vecs(ParamTwoVec* o, void* ctx, f32* out_a, f32* out_b) {
    void* a = px(o->a_px);
    void* b = px(o->b_px);
    if (!a) {
        out_a[0] = out_a[1] = out_a[2] = 0;
    } else {
        call_vector(out_a, a, ctx);
        b = px(o->b_px);
    }
    if (b) {
        call_vector(out_b, b, ctx);
    } else {
        out_b[0] = out_b[1] = out_b[2] = 0;
    }
}

// @gow1 0027b7c8 @gow2 0019c018
void param_call_0c_4_c_14_1c_24_30(void* self) {
    static constexpr u32 kOff[] = {0x04, 0x0c, 0x14, 0x1c, 0x24, 0x30};
    for (u32 off : kOff) call_0c_at(self, off);
}

struct ParamRandDirScale {
    bep<const void> vt;
    be<u32> scale_a_px;  // +0x04
    be<u32> _08;
    be<u32> scale_b_px;  // +0x0c
    be<u32> _10;
    be<u32> offset_px;   // +0x14 optional
};

// Random unit sphere → param_3; param_4 = scale_b * dir; param_3 *= scale_a; optional += offset.
// @gow1 0027b9ec @gow2 0019c23c
void param_rand_dir_scales(ParamRandDirScale* o, ParamEvalCtx* ctx, f32* dir_out, f32* scaled_out) {
    be<f32> local[3]{};
    component::random_sphere_vec(local, reinterpret_cast<be<u32>*>(uintptr_t(u32(ctx->rng))), 1.0f);
    dir_out[0] = f32(local[0]);
    dir_out[1] = f32(local[1]);
    dir_out[2] = f32(local[2]);
    const f64 sb = call_float2(px(o->scale_b_px), ctx);
    scaled_out[0] = f32(sb * f64(dir_out[0]));
    scaled_out[1] = f32(sb * f64(dir_out[1]));
    scaled_out[2] = f32(sb * f64(dir_out[2]));
    const f64 sa = call_float2(px(o->scale_a_px), ctx);
    dir_out[0] = f32(sa * f64(dir_out[0]));
    dir_out[1] = f32(sa * f64(dir_out[1]));
    dir_out[2] = f32(sa * f64(dir_out[2]));
    void* off = px(o->offset_px);
    if (off) {
        f32 add[3]{};
        call_vector(add, off, ctx);
        dir_out[0] += add[0];
        dir_out[1] += add[1];
        dir_out[2] += add[2];
    }
}

// @gow1 0027bb74 @gow2 0019c3c4
void param_call_0c_4_c_18(void* self) {
    call_0c_at(self, 0x04);
    call_0c_at(self, 0x0c);
    call_0c_at(self, 0x18);
}

// @gow1 0027bc38 @gow2 0019c488
void param_call_0c_4_c_14_24(void* self) {
    call_0c_at(self, 0x04);
    call_0c_at(self, 0x0c);
    call_0c_at(self, 0x14);
    call_0c_at(self, 0x24);
}

// @gow1 0027c2b0 @gow2 0019cb00
void param_call_six_1c(void* self, void* arg) {
    static constexpr u32 kOff[] = {0x04, 0x0c, 0x14, 0x1c, 0x24, 0x2c};
    for (u32 off : kOff) call_1c_at(self, off, arg);
}

// @gow1 0027c4d8 @gow2 0019cd28
void param_call_1c_4_c_14_1c_24_30(void* self, void* arg) {
    static constexpr u32 kOff[] = {0x04, 0x0c, 0x14, 0x1c, 0x24, 0x30};
    for (u32 off : kOff) call_1c_at(self, off, arg);
}

// @gow1 0027c738 @gow2 0019cf88
void param_call_1c_4_c_18(void* self, void* arg) {
    call_1c_at(self, 0x04, arg);
    call_1c_at(self, 0x0c, arg);
    call_1c_at(self, 0x18, arg);
}

// @gow1 0027c814 @gow2 0019d064
void param_call_1c_4_c_14_24(void* self, void* arg) {
    call_1c_at(self, 0x04, arg);
    call_1c_at(self, 0x0c, arg);
    call_1c_at(self, 0x14, arg);
    call_1c_at(self, 0x24, arg);
}

struct ParamVecStamp {
    bep<const void> vt;
    be<u32> vec_px;   // +0x04
    be<u32> _08;
    be<u32> b_px;     // +0x0c
    be<u32> _10;
    be<u32> trig_px;  // +0x14
    be<u32> _18;
    be<u32> vec_cur;  // +0x1c
    be<u32> time_cur; // +0x20
};

// Notify three; write vector(+4) and float(+14) into blob cursors.
// @gow1 0027ca20 @gow2 0019d270
void param_vec_stamp_write(ParamVecStamp* o, ParamEvalCtx* ctx) {
    call_slot_1c(px(o->vec_px), ctx);
    call_slot_1c(px(o->b_px), ctx);
    void* trig = px(o->trig_px);
    if (trig) {
        call_slot_1c(trig, ctx);
        trig = px(o->trig_px);
    }
    const f64 t = call_float2(trig, ctx);
    f32 v[3]{};
    call_vector(v, px(o->vec_px), ctx);
    const u32 base = u32(ctx->base);
    auto* dst = reinterpret_cast<f32*>(uintptr_t(base) + u32(o->vec_cur));
    dst[0] = v[0];
    dst[1] = v[1];
    dst[2] = v[2];
    *reinterpret_cast<f32*>(uintptr_t(base) + u32(o->time_cur)) = f32(t);
}

// ---- more vt constructs (twins of earlier param_nodes bodies) --------------
struct ParamWordsN {
    bep<const void> vt;
    be<u32> w[18];
};

// @gow1 0027cdec @gow2 0019d63c
void param_random_construct_k(ParamWordsN* o) {
    o->vt = &fx::g_cfe_smooth_step_vt;
    o->w[0] = o->w[1] = o->w[2] = o->w[3] = 0;
}

struct ParamFlagShort3 {
    bep<const void> vt;
    be<u32> z[8];
    be<u32> a, b;
    u8 flag;
    u8 pad[3];
};

// @gow1 0027ce14 @gow2 0019d664
void param_flag_short_construct_b(ParamFlagShort3* o) {
    o->vt = &fx::g_cfe_range_scale_vt;
    for (be<u32>& x : o->z) x = 0;
    o->flag = 1;
    o->b = 0;
    o->a = 0;
}

// @gow1 0027ce68 @gow2 0019d6b8
void param_zero7_construct_f(ParamWordsN* o) {
    o->vt = &fx::g_cfe_clamp_min_max_vt;
    for (int i = 0; i < 6; ++i) o->w[i] = 0;
}

// @gow1 0027ce9c @gow2 0019d6ec
void param_random_construct_l(ParamWordsN* o) {
    o->vt = &fx::g_cfe_random_binary_vt;
    o->w[0] = o->w[1] = o->w[2] = o->w[3] = 0;
}

// @gow1 0027cec4 @gow2 0019d714
void param_zero19_construct_c(ParamWordsN* o) {
    o->vt = &fx::g_cfe_spline_cr4_vt;
    for (int i = 0; i < 18; ++i) o->w[i] = 0;
}

// @gow1 0027cf50 @gow2 0019d7a0
void param_zero15_construct_c(ParamWordsN* o) {
    o->vt = &fx::g_cfe_spline_cr3_vt;
    for (int i = 0; i < 14; ++i) o->w[i] = 0;
}

struct ParamOnes8b {
    bep<const void> vt;
    be<f32> a, b, c;
    be<u32> z0;
    be<f32> d;
    be<u32> z1, z2;
};

// @gow1 0027cfb4 @gow2 0019d804
void param_ones8_construct_b(ParamOnes8b* o) {
    o->vt = &fx::g_cfe_sin_vt;
    o->d = 1.0f;
    o->a = 1.0f;
    o->z1 = o->z2 = o->z0 = 0;
    o->b = o->c = 1.0f;
}

struct ParamOneMidB {
    bep<const void> vt;
    be<u32> z0;
    be<f32> one;
    be<u32> z1, z2;
};

// @gow1 0027cfec @gow2 0019d83c
void param_one_mid_construct_b(ParamOneMidB* o) {
    o->z2 = 0;
    o->vt = &fx::g_cfe_time_provider_ex_vt;
    o->z0 = 0;
    o->one = 1.0f;
    o->z1 = 0;
}

// @gow1 0027d014 @gow2 0019d864
void param_random_construct_m(ParamWordsN* o) {
    o->vt = &fx::g_cfe_gaussian_random_vt;
    o->w[0] = o->w[1] = o->w[2] = o->w[3] = 0;
}

struct ParamFloatPair {
    bep<const void> vt;
    be<u32> z0;
    be<f32> one;
};

// @gow1 0027d03c @gow2 0019d88c
void param_float_one_simple_c(ParamFloatPair* o) {
    o->one = 1.0f;
    o->vt = &fx::g_cfe_gaussian_random_s_vt;
    o->z0 = 0;
}

struct ParamHalfPair {
    bep<const void> vt;
    be<f32> a, b;
};

// @gow1 0027d058 @gow2 0019d8a8
void param_half_pair_construct(ParamHalfPair* o) {
    o->b = 0.5f;
    o->vt = &fx::g_cfe_random_vs_vt;
    o->a = 0.5f;
}

// @gow1 0027d070 @gow2 0019d8c0
void param_random_construct_n(ParamWordsN* o) {
    o->vt = &fx::g_cfe_random_v_vt;
    o->w[0] = o->w[1] = o->w[2] = o->w[3] = 0;
}

// @gow1 0027d098 @gow2 0019d8e8
void param_float_one_simple_d(ParamFloatPair* o) {
    o->one = 1.0f;
    o->vt = &fx::g_cfe_random_s_vt;
    o->z0 = 0;
}

struct ParamMode2b {
    bep<const void> vt;
    be<u32> mode;
    be<u32> a, b, c, d;
};

// @gow1 0027d0b4 @gow2 0019d904
void param_mode2_construct_d(ParamMode2b* o) {
    o->vt = &fx::g_cfe_math_operator_vt;
    o->a = o->b = 0;
    o->mode = 2;
    o->d = o->c = 0;
}

struct ParamFlagMidB {
    bep<const void> vt;
    be<u32> w[8];
    u8 flag;  // +0x24 = param_1+9
    u8 pad[3];
    be<u32> a, b;  // +0x28, +0x2c
};

// @gow1 0027d0e4 @gow2 0019d934
void param_flag_mid_construct_b(ParamFlagMidB* o) {
    o->vt = &fx::g_cfe_pulse_vt;
    for (be<u32>& x : o->w) x = 0;
    o->flag = 1;
    o->b = 0;
    o->a = 0;
}

// @gow1 0027d138 @gow2 0019d988
void param_spline1_construct_b(ParamSpline1* o) {
    o->vt = &fx::g_cfe_spline_float_vt;
    slot_construct(reinterpret_cast<u8*>(o) + 4, 0, nullptr, nullptr);
    o->extra_px = 0;
    o->extra_pn = 0;
}

struct ParamTiny {
    bep<const void> vt;
    be<u32> a;
};

// @gow1 0027d194 @gow2 0019d9e4
void param_time_construct_b(ParamTiny* o) {
    o->a = 0;
    o->vt = &fx::g_cfe_time_provider_vt;
}

// @gow1 0027d1a8 @gow2 0019d9f8
void param_const_construct_b(ParamTiny* o) {
    o->a = 0;
    o->vt = &fx::g_cfe_const_vt;
}

// @gow1 0027d1bc @gow2 0019da0c
void param_random_construct_o(ParamWordsN* o) {
    o->vt = &fx::g_cfe_random_vt;
    o->w[0] = o->w[1] = o->w[2] = o->w[3] = 0;
}

struct ParamColorStamp {
    bep<const void> vt;
    be<u32> color_px;  // +0x04
    be<u32> _08;
    be<u32> b_px;      // +0x0c
    be<u32> _10;
    be<u32> c_px;      // +0x14
    be<u32> _18;
    be<u32> rgba_cur;  // +0x1c
    be<u32> time_cur;  // +0x20
};

// Notify three; write RGBA(+4) and ctx.at_30 into blob.
// @gow1 0027d1e4 @gow2 0019da34
void param_color_stamp_write(ParamColorStamp* o, ParamEvalCtx* ctx) {
    call_slot_1c(px(o->color_px), ctx);
    call_slot_1c(px(o->b_px), ctx);
    call_slot_1c(px(o->c_px), ctx);
    f32 rgba[4]{};
    call_color(rgba, px(o->color_px), ctx);
    const u32 base = u32(ctx->base);
    std::memcpy(reinterpret_cast<void*>(uintptr_t(base) + u32(o->rgba_cur)), rgba, 0x10);
    *reinterpret_cast<be<u32>*>(uintptr_t(base) + u32(o->time_cur)) =
        *reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(ctx) + 0x30);
}

struct ParamColorWrite {
    bep<const void> vt;
    be<u32> color_px;  // +0x04
    be<u32> _08;
    be<u32> cursor;    // +0x0c
};

// @gow1 0027d734 @gow2 0019df84
void param_color_eval_write(ParamColorWrite* o, ParamEvalCtx* ctx) {
    void* child = px(o->color_px);
    if (child) {
        call_slot_1c(child, ctx);
        child = px(o->color_px);
    }
    f32 rgba[4]{};
    call_color(rgba, child, ctx);
    std::memcpy(reinterpret_cast<void*>(uintptr_t(u32(ctx->base)) + u32(o->cursor)), rgba, 0x10);
}

// @gow1 0027e0c8 @gow2 0019e918
void param_random_construct_p(ParamWordsN* o) {
    o->vt = &fx::g_cmpve_wind_vt;
    o->w[0] = o->w[1] = o->w[2] = o->w[3] = 0;
}

// @gow1 0027e0f0 @gow2 0019e940
void param_random_construct_q(ParamWordsN* o) {
    o->vt = &fx::g_cfe_distance_vt;
    o->w[0] = o->w[1] = o->w[2] = o->w[3] = 0;
}

// @gow1 0027e118 @gow2 0019e968
void param_zero7_construct_g(ParamWordsN* o) {
    o->vt = &fx::g_cepve_sphere_vt;
    for (int i = 0; i < 6; ++i) o->w[i] = 0;
}

// Per-component LCG range between two vector children.
// @gow1 0027e14c @gow2 0019e99c
f32* param_vec_rand_range(f32* out, ParamTwoVec* o, ParamEvalCtx* ctx) {
    f32 a[3]{}, b[3]{};
    call_vector(a, px(o->a_px), nullptr);
    call_vector(b, px(o->b_px), ctx);
    u32* seed = reinterpret_cast<u32*>(uintptr_t(u32(ctx->rng)));
    out[0] = f32(gaussian(f64(a[0]), f64(b[0]), seed));
    out[1] = f32(gaussian(f64(a[1]), f64(b[1]), seed));
    out[2] = f32(gaussian(f64(a[2]), f64(b[2]), seed));
    return out;
}

struct ParamVecOp {
    bep<const void> vt;
    be<u32> mode;   // +0x04 0=add 1=sub 2=mul 3=div 4=max 5=min
    be<u32> a_px;   // +0x08
    be<u32> _0c;
    be<u32> b_px;   // +0x10
};

// @gow1 0027e24c @gow2 0019ea9c
f32* param_vec_binop(f32* out, ParamVecOp* o, void* ctx) {
    f32 a[3]{}, b[3]{};
    call_vector(a, px(o->a_px), nullptr);
    call_vector(b, px(o->b_px), ctx);
    const u32 mode = u32(o->mode);
    if (mode > 5u) {
        out[0] = out[1] = out[2] = 0;
        return out;
    }
    switch (mode) {
    case 0:
        out[0] = a[0] + b[0];
        out[1] = a[1] + b[1];
        out[2] = a[2] + b[2];
        break;
    case 1:
        out[0] = a[0] - b[0];
        out[1] = a[1] - b[1];
        out[2] = a[2] - b[2];
        break;
    case 2:
        out[0] = a[0] * b[0];
        out[1] = a[1] * b[1];
        out[2] = a[2] * b[2];
        break;
    case 3:
        out[0] = a[0] / b[0];
        out[1] = a[1] / b[1];
        out[2] = a[2] / b[2];
        break;
    case 4:
        out[0] = a[0] >= b[0] ? a[0] : b[0];
        out[1] = a[1] >= b[1] ? a[1] : b[1];
        out[2] = a[2] >= b[2] ? a[2] : b[2];
        break;
    default:
        out[0] = a[0] >= b[0] ? b[0] : a[0];
        out[1] = a[1] >= b[1] ? b[1] : a[1];
        out[2] = a[2] >= b[2] ? b[2] : a[2];
        break;
    }
    return out;
}

struct ParamOneFloat {
    bep<const void> vt;
    be<u32> f_px;  // +0x04
};

// Broadcast float child to xyz.
// @gow1 0027e530 @gow2 0019ed80
f32* param_float_to_vec(f32* out, ParamOneFloat* o, void* ctx) {
    const f32 v = f32(call_float2(px(o->f_px), ctx));
    out[0] = out[1] = out[2] = v;
    return out;
}

struct ParamThreeFloat {
    bep<const void> vt;
    be<u32> x_px;  // +0x04
    be<u32> _08;
    be<u32> y_px;  // +0x0c
    be<u32> _10;
    be<u32> z_px;  // +0x14
};

// @gow1 0027e594 @gow2 0019ede4
f32* param_build_vec3(f32* out, ParamThreeFloat* o, void* ctx) {
    out[0] = f32(call_float2(px(o->x_px), ctx));
    out[1] = f32(call_float2(px(o->y_px), ctx));
    out[2] = f32(call_float2(px(o->z_px), ctx));
    return out;
}

// @gow1 0027e680 @gow2 0019eed0
void param_zero19_construct_d(ParamWordsN* o) {
    o->vt = &fx::g_cce_spline_cr4_vt;
    for (int i = 0; i < 18; ++i) o->w[i] = 0;
}

// @gow1 0027e70c @gow2 0019ef5c
void param_zero15_construct_d(ParamWordsN* o) {
    o->vt = &fx::g_cce_spline_cr3_vt;
    for (int i = 0; i < 14; ++i) o->w[i] = 0;
}

// @gow1 0027e770 @gow2 0019efc0
void param_zero9_construct_e(ParamWordsN* o) {
    o->vt = &fx::g_cce_build_color_hsva_vt;
    for (int i = 0; i < 8; ++i) o->w[i] = 0;
}

struct ParamSplineColorB {
    bep<const void> vt;
    u8 slots[0x80];
    be<u32> extra_px;
    be<u32> extra_pn;
};

// @gow1 0027e7b0 @gow2 0019f000
void param_spline_color_construct_b(ParamSplineColorB* o) {
    o->vt = &fx::g_cce_spline_color_vt;
    u8* slot = reinterpret_cast<u8*>(o) + 4;
    for (int i = 0; i < 4; ++i) slot_construct(slot + u32(i) * 0x20u, 0, nullptr, nullptr);
    o->extra_px = 0;
    o->extra_pn = 0;
}

// @gow1 0027e860 @gow2 0019f0b0
void param_mode2_construct_e(ParamMode2b* o) {
    o->vt = &fx::g_cce_math_operator_vt;
    o->a = o->b = 0;
    o->mode = 2;
    o->d = o->c = 0;
}

// @gow1 0027e890 @gow2 0019f0e0
void param_zero7_construct_h(ParamWordsN* o) {
    o->vt = &fx::g_cce_scale_ia_vt;
    for (int i = 0; i < 6; ++i) o->w[i] = 0;
}

// @gow1 0027e8c4 @gow2 0019f114
void param_random_construct_r(ParamWordsN* o) {
    o->vt = &fx::g_cce_scale_rgba_vt;
    o->w[0] = o->w[1] = o->w[2] = o->w[3] = 0;
}

struct ParamMix10b {
    bep<const void> vt;
    be<f32> a, b;
    be<u32> z0;
    be<f32> c;
    be<u32> z1;
    be<f32> d, e;
    be<u32> z2;
    be<u32> cursor;
};

// @gow1 0027e8ec @gow2 0019f13c
void param_mix10_construct_b(ParamMix10b* o, u32* cursor) {
    o->vt = &fx::g_cce_initial_random_hsvs_vt;
    o->e = 1.0f;
    o->b = 180.0f;
    const u32 aligned = (*cursor + 3u) & ~3u;
    o->a = 180.0f;
    o->z2 = 0;
    o->c = 1.0f;
    o->z0 = 0;
    *cursor = aligned + 0x10;
    o->z1 = 0;
    o->cursor = aligned;
    o->d = 1.0f;
}

// @gow1 0027e93c @gow2 0019f18c
void param_zero9_construct_f(ParamWordsN* o) {
    o->vt = &fx::g_cce_build_color_rgba_vt;
    for (int i = 0; i < 8; ++i) o->w[i] = 0;
}

struct ParamClamp3 {
    bep<const void> vt;
    be<u32> x_px;   // +0x04
    be<u32> _08;
    be<u32> lo_px;  // +0x0c
    be<u32> _10;
    be<u32> hi_px;  // +0x14
};

// clamp(x, lo, hi) with lo from +0xc (no ctx), x/hi with ctx.
// @gow1 0027e97c @gow2 0019f1cc
f64 param_clamp3_evaluate(ParamClamp3* o, void* ctx) {
    const f32 lo = f32(call_float1(px(o->lo_px)));
    const f32 hi = f32(call_float2(px(o->hi_px), ctx));
    const f32 x = f32(call_float2(px(o->x_px), ctx));
    const f32 mid = x < hi ? x : hi;
    return f64(mid > lo ? mid : lo);
}

struct ParamSmoothstep {
    bep<const void> vt;
    be<u32> t_px;  // +0x04
    be<u32> _08;
    be<u32> v_px;  // +0x0c
};

// @gow1 0027ea8c @gow2 0019f2dc
f64 param_smoothstep_evaluate(ParamSmoothstep* o, void* ctx) {
    f32 t = f32(call_float1(px(o->t_px)));
    if (t > 1.0f) t = 1.0f;
    if (t < 0.0f) t = 0.0f;
    const f32 s = t * t * (t * -2.0f + 3.0f);
    return f64(f32(call_float2(px(o->v_px), ctx)) * s);
}

struct ParamAttractForce {
    bep<const void> vt;
    be<u32> strength_px;  // +0x04
    be<u32> _08;
    be<u32> center_px;    // +0x0c optional vector
    be<u32> _10;
    be<u32> mode;         // +0x14: 1 linear falloff, 2 square falloff, 3 linear rise, 4 square rise
    be<u32> radius_px;    // +0x18
};

// out += scale * (-strength * falloff) * normalize(pos - center)
// @gow1 0027eb7c @gow2 0019f3cc
s32 param_attract_force_add(f32 scale, ParamAttractForce* o, void* ctx, f32* pos, f32* out) {
    f64 x = f64(pos[0]);
    f64 y = f64(pos[1]);
    f64 z = f64(pos[2]);
    if (void* center = px(o->center_px)) {
        f32 c[3]{};
        call_vector(c, center, ctx);
        x = f64(f32(x - f64(c[0])));
        y = f64(f32(y - f64(c[1])));
        z = f64(f32(z - f64(c[2])));
    }
    const f64 dist = f64(std::sqrt(f32(z * z + f64(f32(x * x + f64(f32(y * y)))))));
    if (dist < 1.192092895507813e-07) return 0;

    f64 strength = -call_float2(px(o->strength_px), ctx);
    const u32 mode = u32(o->mode);
    if (mode == 2) {
        void* rad = px(o->radius_px);
        if (rad) {
            const f64 radius = call_float2(rad, ctx);
            if (radius > 0.0) {
                f32 t = 1.0f - f32(dist / radius);
                if (t > 1.0f) t = 1.0f;
                if (t < 0.0f) t = 0.0f;
                strength = f64(f32(strength * f64(t * t)));
            }
        }
    } else if (mode < 3) {
        void* rad = px(o->radius_px);
        if (mode == 1 && rad) {
            const f64 radius = call_float2(rad, ctx);
            if (radius > 0.0) {
                f32 t = 1.0f - f32(dist / radius);
                if (t > 1.0f) t = 1.0f;
                if (t < 0.0f) t = 0.0f;
                strength = f64(f32(strength * f64(t)));
            }
        }
    } else if (mode == 3) {
        void* rad = px(o->radius_px);
        if (rad) {
            const f64 radius = call_float2(rad, ctx);
            if (radius > 0.0) {
                f32 t = f32(dist / radius);
                if (t > 1.0f) t = 1.0f;
                if (t < 0.0f) t = 0.0f;
                strength = f64(f32(strength * f64(t)));
            }
        }
    } else if (mode == 4) {
        void* rad = px(o->radius_px);
        if (rad) {
            const f64 radius = call_float2(rad, ctx);
            if (radius > 0.0) {
                f32 t = f32(dist / radius);
                if (t > 1.0f) t = 1.0f;
                if (t < 0.0f) t = 0.0f;
                strength = f64(f32(strength * f64(t * t)));
            }
        }
    }

    const f64 inv = f64(f32(1.0 / dist));
    out[2] = f32(f64(f32(strength * f64(f32(inv * z)))) * f64(scale) + f64(out[2]));
    out[0] = f32(f64(f32(strength * f64(f32(inv * x)))) * f64(scale) + f64(out[0]));
    out[1] = f32(f64(f32(strength * f64(f32(inv * y)))) * f64(scale) + f64(out[1]));
    return 0;
}

}  // namespace gowc::sound
