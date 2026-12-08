// SuperMedo God of War Collection PC - decompiled GOW1: the effect evaluators' per-particle functions
// (fx/eval_run.cpp, 0x27ef78-0x284618) and the context they run with.
#pragma once
#include "gowc/types.h"

namespace gowc::fx {

// the context an evaluator runs with (the particle system's; sound/param_eval.cpp ParamEvalCtx)
struct EvalRunCtx {
    bep<be<u32>> rng;   // 0x00 the random seed
    be<u32> base;       // 0x04 the particle's state block
    u8 _08[0x28];
    be<f32> time;       // 0x30 the particle's time
};

// out-of-line constructors (no callers: the factories inline them)
void cve_gaussian_random_construct(void* self);                       // 0x27ef78
void cve_math_operator_construct(void* self);                         // 0x27efa0
void cve_build_from_float_construct(void* self);                      // 0x27efd0
void cve_spline_vector_construct(void* self);                         // 0x27efe8
void cve_circle_tangent_construct(void* self);                        // 0x27f07c
void cve_circle_construct(void* self);                                // 0x27f0bc
void cve_initial_random_construct(void* self, be<u32>* cursor);       // 0x27f0fc
void cve_random_construct(void* self);                                // 0x27f130
void cve_build_vector_construct(void* self);                          // 0x27f148
void cfe_timestep_construct(void* self, be<u32>* cursor);             // 0x27fa88
void cfe_accumulate_construct(void* self, be<u32>* cursor);           // 0x27fabc
void cfe_follow_value_construct(void* self, be<u32>* cursor);         // 0x27fb1c
void cfe_initial_random_binary_construct(void* self, be<u32>* cursor);   // 0x27fb74
void cfe_keep_initial_construct(void* self, be<u32>* cursor);         // 0x27fbb4
void cfe_initial_gaussian_random_construct(void* self, be<u32>* cursor);   // 0x27fbe8
void cfe_initial_gaussian_random_s_construct(void* self, be<u32>* cursor);   // 0x27fc28
void cfe_initial_random_vs_construct(void* self, be<u32>* cursor);    // 0x27fc5c
void cfe_initial_random_v_construct(void* self, be<u32>* cursor);     // 0x27fc8c
void cfe_initial_random_s_construct(void* self, be<u32>* cursor);     // 0x27fccc
void cfe_sample_and_hold_construct(void* self, be<u32>* cursor);      // 0x27fd00
void cmpve_velocity_damp_construct(void* self);                       // 0x2800f4
void cmpve_attractor_construct(void* self);                           // 0x28013c
void cmpve_turbulence_construct(void* self);                          // 0x280174
void cmpve_swirl_construct(void* self);                               // 0x2801a8
void cmpve_gravity_construct(void* self);                             // 0x2801f8
void cve_const_construct(void* self);                                 // 0x28059c
void cepve_disc_construct(void* self);                                // 0x280c70
void cepve_simple_construct(void* self);                              // 0x280cc8
void cepve_angle_sphere_construct(void* self);                        // 0x280cf0
void cce_interpolate_speed_construct(void* self, be<u32>* cursor);    // 0x281b0c
void cce_keep_initial_construct(void* self, be<u32>* cursor);         // 0x281b70
void cve_sample_and_hold_construct(void* self, be<u32>* cursor);      // 0x281c50

// float evaluators (vt slot +0x20) and birth stamps (+0x1c)
f32 cfe_follow_value_eval(void* self, EvalRunCtx* c);                 // 0x27f17c
f32 cfe_range_scale_eval(void* self, EvalRunCtx* c);                  // 0x27f2d0
f32 cfe_random_eval(void* self, EvalRunCtx* c);                       // 0x2804c0
f32 cfe_random_s_eval(void* self, EvalRunCtx* c);                     // 0x280414
void cfe_initial_random_s_stamp(void* self, EvalRunCtx* c);           // 0x280460
f32 cfe_random_vs_eval(void* self, EvalRunCtx* c);                    // 0x280db0
void cfe_initial_random_vs_stamp(void* self, EvalRunCtx* c);          // 0x280e00
f32 cfe_random_v_eval(void* self, EvalRunCtx* c);                     // 0x280e64
f32 cfe_random_binary_eval(void* self, EvalRunCtx* c);                // 0x281ba4
f32 cfe_sine_eval(void* self, EvalRunCtx* c);                         // 0x2834c0
f32 cfe_math_operator_eval(void* self, EvalRunCtx* c);                // 0x283554

// colour evaluators (write f32[4] through out)
f32* cce_build_color_hsva_eval(f32* out, void* self, EvalRunCtx* c);  // 0x27f71c
f32* cce_scale_rgba_eval(f32* out, void* self, EvalRunCtx* c);        // 0x27f894
f32* cce_build_color_rgba_eval(f32* out, void* self, EvalRunCtx* c);  // 0x27f960
f32* cce_spline_color_eval(f32* out, void* self, EvalRunCtx* c);      // 0x27fe24
void cce_initial_random_hsvs_stamp(void* self, EvalRunCtx* c);        // 0x280210
f32* cce_scale_ia_eval(f32* out, void* self, EvalRunCtx* c);          // 0x2807b8
f32* cce_math_operator_eval(f32* out, void* self, EvalRunCtx* c);     // 0x2805b8
f32* cce_interpolate_speed_eval(f32* out, void* self, EvalRunCtx* c); // 0x2808bc

// vector evaluators (write f32[3] through out)
f32* cve_spline_vector_eval(f32* out, void* self, EvalRunCtx* c);     // 0x27ffac

// particle velocity modifiers (dt in f1, the velocity as the sixth word argument)
s32 cmpve_velocity_damp_apply(f32 dt, void* self, EvalRunCtx* c, void*, void*, void*, f32* vel);   // 0x27f4a8

// user-data evaluators
void cude_branch2_children(void* self, void* unused, be<u32>* out);   // 0x27fd64
void cude_branch2_stamp(void* self, EvalRunCtx* c);                   // 0x27fd80
void cude_branch2_slot0c(void* self);                                 // 0x280be0
const char* cude_branch2_eval(void* self);                            // 0x280d50
void cude_string_value(void* self, void* unused, be<u32>* out);       // 0x280d70
const char* cude_string_eval(void* self);                             // 0x280d90

// colour splines with explicit keys, axis-relative directions (fx/eval_run.cpp, 0x280f40-0x2837fc)
f32* cce_spline_cr4_eval(f32* out, void* self, EvalRunCtx* c);        // 0x280f40
f32* cce_spline_cr3_eval(f32* out, void* self, EvalRunCtx* c);        // 0x2813a0
void cve_spline_vector_range(void* self, void* out);                  // 0x281770 (vt slot +0x18)
void cfe_spline_float_range(void* self, void* out);                   // 0x2819e0 (vt slot +0x18)
void cepve_disc_eval(void* self, EvalRunCtx* c, f32* pos, f32* vel);  // 0x282a8c
f32* cve_circle_tangent_eval(f32* out, void* self, EvalRunCtx* c);    // 0x282fe0
f32* cve_circle_eval(f32* out, void* self, EvalRunCtx* c);            // 0x283250
s32 cmpve_swirl_apply(f32 dt, void* self, EvalRunCtx* c, void*, void*, const f32* pos, f32* vel);   // 0x2837fc

}  // namespace gowc::fx
