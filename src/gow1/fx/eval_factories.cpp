// SuperMedo God of War Collection PC - decompiled GOW1: the effect-evaluator factories (0x281cb4..0x285c84).
// The registry (evaluator_registry.cpp) keeps one factory per evaluator type name; each makes its object
// (mem::alloc, vtable, defaults), then has it read its properties through vt load (slot +0x08) with the
// loader context {reader, factories, flags 0}. `cursor` points at a running byte offset (guest u32) into
// the particle's per-instance state block: evaluators with per-particle state (initial random values,
// accumulators, sample-and-hold) take a word-aligned piece of it and remember its offset.
#include "gow1/fx/eval.h"
#include "gow1/fx/fx_vtables.h"
#include "gow1/fx/fx_factories.h"
#include "gow1/mem/heap.h"

namespace gowc::component {
void eval_input_slot_construct(fx::EvalInputSlot* slot, u8 flag, void* a, void* b);   // 0x2ed3fc
}

namespace gowc::fx {

namespace {
template <class T>
T& fld(u8* base, u32 off) { return *reinterpret_cast<T*>(base + off); }

u8* eval_new(u32 size, const EvalVt& vt) {
    u8* self = static_cast<u8*>(mem::alloc(size));
    reinterpret_cast<EvalBase*>(self)->vt = &vt;
    return self;
}

// the next word-aligned `size` bytes of the per-particle state block; returns their offset
u32 eval_reserve(u32 cursor, u32 size) {
    be<u32>* c = ptr<be<u32>>(cursor);
    const u32 at = (u32(*c) + 3) & ~3u;
    *c = at + size;
    return at;
}

EvalBase* eval_load_new(u8* self, void* reader, u32 cursor, void* factories) {
    auto* e = reinterpret_cast<EvalBase*>(self);
    EvalLoadCtx ctx;
    ctx.reader = reader;
    ctx.factories = factories;
    ctx.flags = 0;
    e->vt->load(e, &ctx, cursor);
    return e;
}
}  // namespace

// @gow1 00281cb4 @gow2 001a2504
EvalBase* cfe_const_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x8, g_cfe_const_vt);
    fld<be<u32>>(self, 0x4) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 00281d5c @gow2 001a25ac
EvalBase* cfe_time_provider_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x8, g_cfe_time_provider_vt);
    fld<be<u32>>(self, 0x4) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 00281e00 @gow2 001a2650
EvalBase* cve_build_from_float_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0xc, g_cve_build_from_float_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 00281eac @gow2 001a26fc
EvalBase* cbe_convert_float_to_bool_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0xc, g_cbe_convert_float_to_bool_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 00281f58 @gow2 001a27a8
EvalBase* cmpve_gravity_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0xc, g_cmpve_gravity_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 00282004 @gow2 001a2854
EvalBase* cfe_random_s_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0xc, g_cfe_random_s_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<f32>>(self, 0x8) = 1.0f;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 002820ac @gow2 001a28fc
EvalBase* cfe_random_vs_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0xc, g_cfe_random_vs_vt);
    fld<be<f32>>(self, 0x4) = 0.5f;
    fld<be<f32>>(self, 0x8) = 0.5f;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 00282158 @gow2 001a29a8
EvalBase* cfe_gaussian_random_s_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0xc, g_cfe_gaussian_random_s_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<f32>>(self, 0x8) = 1.0f;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 00282200 @gow2 001a2a50
EvalBase* cve_random_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0xc, g_cve_random_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 002822ac @gow2 001a2afc
EvalBase* cfe_smooth_step_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x14, g_cfe_smooth_step_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 00282364 @gow2 001a2bb4
EvalBase* cepve_simple_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x14, g_cepve_simple_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 0028241c @gow2 001a2c6c
EvalBase* cce_scale_rgba_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x14, g_cce_scale_rgba_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 002824d4 @gow2 001a2d24
EvalBase* cve_gaussian_random_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x14, g_cve_gaussian_random_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 0028258c @gow2 001a2ddc
EvalBase* cfe_random_v_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x14, g_cfe_random_v_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 00282644 @gow2 001a2e94
EvalBase* cfe_gaussian_random_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x14, g_cfe_gaussian_random_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 002826fc @gow2 001a2f4c
EvalBase* cfe_time_provider_ex_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x14, g_cfe_time_provider_ex_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<f32>>(self, 0x8) = 1.0f;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 002827ac @gow2 001a2ffc
EvalBase* cfe_random_binary_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x14, g_cfe_random_binary_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 00282864 @gow2 001a30b4
EvalBase* cmpve_wind_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x14, g_cmpve_wind_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 0028291c @gow2 001a316c
EvalBase* cfe_random_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x14, g_cfe_random_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 002829d4 @gow2 001a3224
EvalBase* cfe_distance_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x14, g_cfe_distance_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 00282db8 @gow2 001a3608
EvalBase* cce_math_operator_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x18, g_cce_math_operator_vt);
    fld<be<u32>>(self, 0x4) = 2;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    fld<be<u32>>(self, 0x14) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 00282e70 @gow2 001a36c0
EvalBase* cve_math_operator_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x18, g_cve_math_operator_vt);
    fld<be<u32>>(self, 0x4) = 2;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    fld<be<u32>>(self, 0x14) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 00282f28 @gow2 001a3778
EvalBase* cfe_math_operator_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x18, g_cfe_math_operator_vt);
    fld<be<u32>>(self, 0x4) = 2;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    fld<be<u32>>(self, 0x14) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 0028374c @gow2 001a3f9c
EvalBase* cve_const_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x10, g_cve_const_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 00283bb4 @gow2 001a4404
EvalBase* cce_scale_ia_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x1c, g_cce_scale_ia_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    fld<be<u32>>(self, 0x14) = 0;
    fld<be<u32>>(self, 0x18) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 00283c78 @gow2 001a44c8
EvalBase* cepve_sphere_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x1c, g_cepve_sphere_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    fld<be<u32>>(self, 0x14) = 0;
    fld<be<u32>>(self, 0x18) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 00283d3c @gow2 001a458c
EvalBase* cmpve_turbulence_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x1c, g_cmpve_turbulence_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    fld<be<u32>>(self, 0x14) = 0;
    fld<be<u32>>(self, 0x18) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 00283e00 @gow2 001a4650
EvalBase* cfe_clamp_min_max_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x1c, g_cfe_clamp_min_max_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    fld<be<u32>>(self, 0x14) = 0;
    fld<be<u32>>(self, 0x18) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 00283ec4 @gow2 001a4714
EvalBase* cve_build_vector_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x1c, g_cve_build_vector_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    fld<be<u32>>(self, 0x14) = 0;
    fld<be<u32>>(self, 0x18) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 00283f88 @gow2 001a47d8
EvalBase* cmpve_attractor_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x20, g_cmpve_attractor_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    fld<be<u32>>(self, 0x14) = 0;
    fld<be<u32>>(self, 0x18) = 0;
    fld<be<u32>>(self, 0x1c) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 00284048 @gow2 001a4898
EvalBase* cfe_sin_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x20, g_cfe_sin_vt);
    fld<be<f32>>(self, 0x4) = 1.0f;
    fld<be<f32>>(self, 0x8) = 1.0f;
    fld<be<f32>>(self, 0xc) = 1.0f;
    fld<be<u32>>(self, 0x10) = 0;
    fld<be<f32>>(self, 0x14) = 1.0f;
    fld<be<u32>>(self, 0x18) = 0;
    fld<be<u32>>(self, 0x1c) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 00284108 @gow2 001a4958
EvalBase* cve_circle_tangent_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x24, g_cve_circle_tangent_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    fld<be<u32>>(self, 0x14) = 0;
    fld<be<u32>>(self, 0x18) = 0;
    fld<be<u32>>(self, 0x1c) = 0;
    fld<be<u32>>(self, 0x20) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 002841d8 @gow2 001a4a28
EvalBase* cce_build_color_hsva_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x24, g_cce_build_color_hsva_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    fld<be<u32>>(self, 0x14) = 0;
    fld<be<u32>>(self, 0x18) = 0;
    fld<be<u32>>(self, 0x1c) = 0;
    fld<be<u32>>(self, 0x20) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 002842a8 @gow2 001a4af8
EvalBase* cce_build_color_rgba_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x24, g_cce_build_color_rgba_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    fld<be<u32>>(self, 0x14) = 0;
    fld<be<u32>>(self, 0x18) = 0;
    fld<be<u32>>(self, 0x1c) = 0;
    fld<be<u32>>(self, 0x20) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 00284378 @gow2 001a4bc8
EvalBase* cve_circle_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x24, g_cve_circle_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    fld<be<u32>>(self, 0x14) = 0;
    fld<be<u32>>(self, 0x18) = 0;
    fld<be<u32>>(self, 0x1c) = 0;
    fld<be<u32>>(self, 0x20) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 00284448 @gow2 001a4c98
EvalBase* cce_const_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x14, g_cce_const_vt);
    fld<be<f32>>(self, 0x4) = 0.5f;
    fld<be<f32>>(self, 0x8) = 0.5f;
    fld<be<f32>>(self, 0xc) = 0.5f;
    fld<be<f32>>(self, 0x10) = 1.0f;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 00284510 @gow2 001a4d60
EvalBase* cmpve_velocity_damp_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x28, g_cmpve_velocity_damp_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    fld<u8>(self, 0x14) = 0;
    fld<u8>(self, 0x15) = 0;
    fld<be<u32>>(self, 0x18) = 0;
    fld<be<u32>>(self, 0x1c) = 0;
    fld<be<u32>>(self, 0x20) = 0;
    fld<be<u32>>(self, 0x24) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 0028461c @gow2 001a4e6c
EvalBase* cmpve_swirl_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x2c, g_cmpve_swirl_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    fld<be<u32>>(self, 0x14) = 0;
    fld<be<u32>>(self, 0x18) = 0;
    fld<be<u32>>(self, 0x1c) = 0;
    fld<u8>(self, 0x20) = 1;
    fld<u8>(self, 0x21) = 0;
    fld<be<u32>>(self, 0x24) = 0;
    fld<be<u32>>(self, 0x28) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 002846f4 @gow2 001a4f44
EvalBase* cfe_range_scale_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x30, g_cfe_range_scale_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    fld<be<u32>>(self, 0x14) = 0;
    fld<be<u32>>(self, 0x18) = 0;
    fld<be<u32>>(self, 0x1c) = 0;
    fld<be<u32>>(self, 0x20) = 0;
    fld<be<u32>>(self, 0x24) = 0;
    fld<be<u32>>(self, 0x28) = 0;
    fld<u8>(self, 0x2c) = 1;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 002847d0 @gow2 001a5020
EvalBase* cfe_pulse_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x30, g_cfe_pulse_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    fld<be<u32>>(self, 0x14) = 0;
    fld<be<u32>>(self, 0x18) = 0;
    fld<be<u32>>(self, 0x1c) = 0;
    fld<be<u32>>(self, 0x20) = 0;
    fld<u8>(self, 0x24) = 1;
    fld<be<u32>>(self, 0x28) = 0;
    fld<be<u32>>(self, 0x2c) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 002848ac @gow2 001a50fc
EvalBase* cepve_disc_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x34, g_cepve_disc_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    fld<be<u32>>(self, 0x14) = 0;
    fld<be<u32>>(self, 0x18) = 0;
    fld<be<u32>>(self, 0x1c) = 0;
    fld<be<u32>>(self, 0x20) = 0;
    fld<be<u32>>(self, 0x24) = 0;
    fld<be<u32>>(self, 0x28) = 0;
    fld<be<u32>>(self, 0x2c) = 0;
    fld<be<u32>>(self, 0x30) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 00284994 @gow2 001a51e4
EvalBase* cepve_angle_sphere_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x38, g_cepve_angle_sphere_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    fld<be<u32>>(self, 0x14) = 0;
    fld<be<u32>>(self, 0x18) = 0;
    fld<be<u32>>(self, 0x1c) = 0;
    fld<be<u32>>(self, 0x20) = 0;
    fld<be<u32>>(self, 0x24) = 0;
    fld<be<u32>>(self, 0x28) = 0;
    fld<u8>(self, 0x2c) = 1;
    fld<be<u32>>(self, 0x30) = 0;
    fld<be<u32>>(self, 0x34) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 00284a7c @gow2 001a52cc
EvalBase* cfe_initial_random_s_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x10, g_cfe_initial_random_s_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<f32>>(self, 0x8) = 1.0f;
    fld<be<u32>>(self, 0xc) = eval_reserve(cursor, 4);
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 00284b3c @gow2 001a538c
EvalBase* cve_initial_random_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x10, g_cve_initial_random_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = eval_reserve(cursor, 12);
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 00284c00 @gow2 001a5450
EvalBase* cce_spline_cr3_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x3c, g_cce_spline_cr3_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    fld<be<u32>>(self, 0x14) = 0;
    fld<be<u32>>(self, 0x18) = 0;
    fld<be<u32>>(self, 0x1c) = 0;
    fld<be<u32>>(self, 0x20) = 0;
    fld<be<u32>>(self, 0x24) = 0;
    fld<be<u32>>(self, 0x28) = 0;
    fld<be<u32>>(self, 0x2c) = 0;
    fld<be<u32>>(self, 0x30) = 0;
    fld<be<u32>>(self, 0x34) = 0;
    fld<be<u32>>(self, 0x38) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 00284cf4 @gow2 001a5544
EvalBase* cce_keep_initial_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x10, g_cce_keep_initial_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = eval_reserve(cursor, 16);
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 00284db8 @gow2 001a5608
EvalBase* cfe_timestep_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x10, g_cfe_timestep_vt);
    fld<be<f32>>(self, 0x4) = 1.0f;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = eval_reserve(cursor, 4);
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 00284e78 @gow2 001a56c8
EvalBase* cfe_initial_random_vs_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x10, g_cfe_initial_random_vs_vt);
    fld<be<f32>>(self, 0x4) = 0.5f;
    fld<be<f32>>(self, 0x8) = 0.5f;
    fld<be<u32>>(self, 0xc) = eval_reserve(cursor, 4);
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 00284f3c @gow2 001a578c
EvalBase* cfe_initial_gaussian_random_s_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x10, g_cfe_initial_gaussian_random_s_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<f32>>(self, 0x8) = 1.0f;
    fld<be<u32>>(self, 0xc) = eval_reserve(cursor, 4);
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 00284ffc @gow2 001a584c
EvalBase* cfe_keep_initial_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x10, g_cfe_keep_initial_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = eval_reserve(cursor, 4);
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 002850c0 @gow2 001a5910
EvalBase* cfe_spline_cr3_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x3c, g_cfe_spline_cr3_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    fld<be<u32>>(self, 0x14) = 0;
    fld<be<u32>>(self, 0x18) = 0;
    fld<be<u32>>(self, 0x1c) = 0;
    fld<be<u32>>(self, 0x20) = 0;
    fld<be<u32>>(self, 0x24) = 0;
    fld<be<u32>>(self, 0x28) = 0;
    fld<be<u32>>(self, 0x2c) = 0;
    fld<be<u32>>(self, 0x30) = 0;
    fld<be<u32>>(self, 0x34) = 0;
    fld<be<u32>>(self, 0x38) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 002851b4 @gow2 001a5a04
EvalBase* cfe_initial_random_v_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x18, g_cfe_initial_random_v_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    fld<be<u32>>(self, 0x14) = eval_reserve(cursor, 4);
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 00285284 @gow2 001a5ad4
EvalBase* cfe_initial_gaussian_random_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x18, g_cfe_initial_gaussian_random_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    fld<be<u32>>(self, 0x14) = eval_reserve(cursor, 4);
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 00285354 @gow2 001a5ba4
EvalBase* cfe_initial_random_binary_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x18, g_cfe_initial_random_binary_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    fld<be<u32>>(self, 0x14) = eval_reserve(cursor, 4);
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 00285424 @gow2 001a5c74
EvalBase* cfe_initial_random_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x18, g_cfe_initial_random_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    fld<be<u32>>(self, 0x14) = eval_reserve(cursor, 4);
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 002854f4 @gow2 001a5d44
EvalBase* cfe_spline_cr4_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x4c, g_cfe_spline_cr4_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    fld<be<u32>>(self, 0x14) = 0;
    fld<be<u32>>(self, 0x18) = 0;
    fld<be<u32>>(self, 0x1c) = 0;
    fld<be<u32>>(self, 0x20) = 0;
    fld<be<u32>>(self, 0x24) = 0;
    fld<be<u32>>(self, 0x28) = 0;
    fld<be<u32>>(self, 0x2c) = 0;
    fld<be<u32>>(self, 0x30) = 0;
    fld<be<u32>>(self, 0x34) = 0;
    fld<be<u32>>(self, 0x38) = 0;
    fld<be<u32>>(self, 0x3c) = 0;
    fld<be<u32>>(self, 0x40) = 0;
    fld<be<u32>>(self, 0x44) = 0;
    fld<be<u32>>(self, 0x48) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 0028560c @gow2 001a5e5c
EvalBase* cce_spline_cr4_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x4c, g_cce_spline_cr4_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    fld<be<u32>>(self, 0x14) = 0;
    fld<be<u32>>(self, 0x18) = 0;
    fld<be<u32>>(self, 0x1c) = 0;
    fld<be<u32>>(self, 0x20) = 0;
    fld<be<u32>>(self, 0x24) = 0;
    fld<be<u32>>(self, 0x28) = 0;
    fld<be<u32>>(self, 0x2c) = 0;
    fld<be<u32>>(self, 0x30) = 0;
    fld<be<u32>>(self, 0x34) = 0;
    fld<be<u32>>(self, 0x38) = 0;
    fld<be<u32>>(self, 0x3c) = 0;
    fld<be<u32>>(self, 0x40) = 0;
    fld<be<u32>>(self, 0x44) = 0;
    fld<be<u32>>(self, 0x48) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 00285724 @gow2 001a5f74
EvalBase* cce_initial_random_hsvs_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x28, g_cce_initial_random_hsvs_vt);
    fld<be<f32>>(self, 0x4) = 180.0f;
    fld<be<f32>>(self, 0x8) = 180.0f;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<f32>>(self, 0x10) = 1.0f;
    fld<be<u32>>(self, 0x14) = 0;
    fld<be<f32>>(self, 0x18) = 1.0f;
    fld<be<u32>>(self, 0x1c) = 0;
    fld<be<f32>>(self, 0x20) = 1.0f;
    fld<be<u32>>(self, 0x24) = eval_reserve(cursor, 16);
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 00285800 @gow2 001a6050
EvalBase* cfe_spline_float_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x2c, g_cfe_spline_float_vt);
    component::eval_input_slot_construct(reinterpret_cast<EvalInputSlot*>(self + 4), 0, nullptr, nullptr);
    fld<be<u32>>(self, 0x24) = 0;
    fld<be<u32>>(self, 0x28) = 0;
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 002858cc @gow2 001a611c
EvalBase* cfe_follow_value_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x1c, g_cfe_follow_value_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    fld<be<u32>>(self, 0x14) = eval_reserve(cursor, 4);
    fld<be<u32>>(self, 0x18) = eval_reserve(cursor, 4);
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 002859b4 @gow2 001a6204
EvalBase* cfe_accumulate_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x20, g_cfe_accumulate_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<f32>>(self, 0xc) = 1.0f;
    fld<be<u32>>(self, 0x10) = 0;
    fld<be<u32>>(self, 0x14) = 0;
    fld<be<u32>>(self, 0x18) = eval_reserve(cursor, 4);
    fld<be<u32>>(self, 0x1c) = eval_reserve(cursor, 4);
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 00285a9c @gow2 001a62ec
EvalBase* cce_interpolate_speed_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x24, g_cce_interpolate_speed_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    fld<be<u32>>(self, 0x14) = 0;
    fld<be<u32>>(self, 0x18) = 0;
    fld<be<u32>>(self, 0x1c) = eval_reserve(cursor, 16);
    fld<be<u32>>(self, 0x20) = eval_reserve(cursor, 4);
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 00285b90 @gow2 001a63e0
EvalBase* cfe_sample_and_hold_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x24, g_cfe_sample_and_hold_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    fld<be<u32>>(self, 0x14) = 0;
    fld<be<u32>>(self, 0x18) = 0;
    fld<be<u32>>(self, 0x1c) = eval_reserve(cursor, 4);
    fld<be<u32>>(self, 0x20) = eval_reserve(cursor, 4);
    return eval_load_new(self, reader, cursor, factories);
}

// @gow1 00285c84 @gow2 001a64d4
EvalBase* cve_sample_and_hold_create(void* reader, u32 cursor, void* factories) {
    u8* self = eval_new(0x24, g_cve_sample_and_hold_vt);
    fld<be<u32>>(self, 0x4) = 0;
    fld<be<u32>>(self, 0x8) = 0;
    fld<be<u32>>(self, 0xc) = 0;
    fld<be<u32>>(self, 0x10) = 0;
    fld<be<u32>>(self, 0x14) = 0;
    fld<be<u32>>(self, 0x18) = 0;
    fld<be<u32>>(self, 0x1c) = eval_reserve(cursor, 12);
    fld<be<u32>>(self, 0x20) = eval_reserve(cursor, 4);
    return eval_load_new(self, reader, cursor, factories);
}

}  // namespace gowc::fx
