// SuperMedo God of War Collection PC - decompiled GOW1: the effect-evaluator factories (eval_factories.cpp).
#pragma once
#include "gow1/fx/eval.h"

namespace gowc::fx {

EvalBase* cfe_const_create(void* reader, u32 cursor, void* factories);   // 0x281cb4
EvalBase* cfe_time_provider_create(void* reader, u32 cursor, void* factories);   // 0x281d5c
EvalBase* cve_build_from_float_create(void* reader, u32 cursor, void* factories);   // 0x281e00
EvalBase* cbe_convert_float_to_bool_create(void* reader, u32 cursor, void* factories);   // 0x281eac
EvalBase* cmpve_gravity_create(void* reader, u32 cursor, void* factories);   // 0x281f58
EvalBase* cfe_random_s_create(void* reader, u32 cursor, void* factories);   // 0x282004
EvalBase* cfe_random_vs_create(void* reader, u32 cursor, void* factories);   // 0x2820ac
EvalBase* cfe_gaussian_random_s_create(void* reader, u32 cursor, void* factories);   // 0x282158
EvalBase* cve_random_create(void* reader, u32 cursor, void* factories);   // 0x282200
EvalBase* cfe_smooth_step_create(void* reader, u32 cursor, void* factories);   // 0x2822ac
EvalBase* cepve_simple_create(void* reader, u32 cursor, void* factories);   // 0x282364
EvalBase* cce_scale_rgba_create(void* reader, u32 cursor, void* factories);   // 0x28241c
EvalBase* cve_gaussian_random_create(void* reader, u32 cursor, void* factories);   // 0x2824d4
EvalBase* cfe_random_v_create(void* reader, u32 cursor, void* factories);   // 0x28258c
EvalBase* cfe_gaussian_random_create(void* reader, u32 cursor, void* factories);   // 0x282644
EvalBase* cfe_time_provider_ex_create(void* reader, u32 cursor, void* factories);   // 0x2826fc
EvalBase* cfe_random_binary_create(void* reader, u32 cursor, void* factories);   // 0x2827ac
EvalBase* cmpve_wind_create(void* reader, u32 cursor, void* factories);   // 0x282864
EvalBase* cfe_random_create(void* reader, u32 cursor, void* factories);   // 0x28291c
EvalBase* cfe_distance_create(void* reader, u32 cursor, void* factories);   // 0x2829d4
EvalBase* cce_math_operator_create(void* reader, u32 cursor, void* factories);   // 0x282db8
EvalBase* cve_math_operator_create(void* reader, u32 cursor, void* factories);   // 0x282e70
EvalBase* cfe_math_operator_create(void* reader, u32 cursor, void* factories);   // 0x282f28
EvalBase* cve_const_create(void* reader, u32 cursor, void* factories);   // 0x28374c
EvalBase* cce_scale_ia_create(void* reader, u32 cursor, void* factories);   // 0x283bb4
EvalBase* cepve_sphere_create(void* reader, u32 cursor, void* factories);   // 0x283c78
EvalBase* cmpve_turbulence_create(void* reader, u32 cursor, void* factories);   // 0x283d3c
EvalBase* cfe_clamp_min_max_create(void* reader, u32 cursor, void* factories);   // 0x283e00
EvalBase* cve_build_vector_create(void* reader, u32 cursor, void* factories);   // 0x283ec4
EvalBase* cmpve_attractor_create(void* reader, u32 cursor, void* factories);   // 0x283f88
EvalBase* cfe_sin_create(void* reader, u32 cursor, void* factories);   // 0x284048
EvalBase* cve_circle_tangent_create(void* reader, u32 cursor, void* factories);   // 0x284108
EvalBase* cce_build_color_hsva_create(void* reader, u32 cursor, void* factories);   // 0x2841d8
EvalBase* cce_build_color_rgba_create(void* reader, u32 cursor, void* factories);   // 0x2842a8
EvalBase* cve_circle_create(void* reader, u32 cursor, void* factories);   // 0x284378
EvalBase* cce_const_create(void* reader, u32 cursor, void* factories);   // 0x284448
EvalBase* cmpve_velocity_damp_create(void* reader, u32 cursor, void* factories);   // 0x284510
EvalBase* cmpve_swirl_create(void* reader, u32 cursor, void* factories);   // 0x28461c
EvalBase* cfe_range_scale_create(void* reader, u32 cursor, void* factories);   // 0x2846f4
EvalBase* cfe_pulse_create(void* reader, u32 cursor, void* factories);   // 0x2847d0
EvalBase* cepve_disc_create(void* reader, u32 cursor, void* factories);   // 0x2848ac
EvalBase* cepve_angle_sphere_create(void* reader, u32 cursor, void* factories);   // 0x284994
EvalBase* cfe_initial_random_s_create(void* reader, u32 cursor, void* factories);   // 0x284a7c
EvalBase* cve_initial_random_create(void* reader, u32 cursor, void* factories);   // 0x284b3c
EvalBase* cce_spline_cr3_create(void* reader, u32 cursor, void* factories);   // 0x284c00
EvalBase* cce_keep_initial_create(void* reader, u32 cursor, void* factories);   // 0x284cf4
EvalBase* cfe_timestep_create(void* reader, u32 cursor, void* factories);   // 0x284db8
EvalBase* cfe_initial_random_vs_create(void* reader, u32 cursor, void* factories);   // 0x284e78
EvalBase* cfe_initial_gaussian_random_s_create(void* reader, u32 cursor, void* factories);   // 0x284f3c
EvalBase* cfe_keep_initial_create(void* reader, u32 cursor, void* factories);   // 0x284ffc
EvalBase* cfe_spline_cr3_create(void* reader, u32 cursor, void* factories);   // 0x2850c0
EvalBase* cfe_initial_random_v_create(void* reader, u32 cursor, void* factories);   // 0x2851b4
EvalBase* cfe_initial_gaussian_random_create(void* reader, u32 cursor, void* factories);   // 0x285284
EvalBase* cfe_initial_random_binary_create(void* reader, u32 cursor, void* factories);   // 0x285354
EvalBase* cfe_initial_random_create(void* reader, u32 cursor, void* factories);   // 0x285424
EvalBase* cfe_spline_cr4_create(void* reader, u32 cursor, void* factories);   // 0x2854f4
EvalBase* cce_spline_cr4_create(void* reader, u32 cursor, void* factories);   // 0x28560c
EvalBase* cce_initial_random_hsvs_create(void* reader, u32 cursor, void* factories);   // 0x285724
EvalBase* cfe_spline_float_create(void* reader, u32 cursor, void* factories);   // 0x285800
EvalBase* cfe_follow_value_create(void* reader, u32 cursor, void* factories);   // 0x2858cc
EvalBase* cfe_accumulate_create(void* reader, u32 cursor, void* factories);   // 0x2859b4
EvalBase* cce_interpolate_speed_create(void* reader, u32 cursor, void* factories);   // 0x285a9c
EvalBase* cfe_sample_and_hold_create(void* reader, u32 cursor, void* factories);   // 0x285b90
EvalBase* cve_sample_and_hold_create(void* reader, u32 cursor, void* factories);   // 0x285c84

}  // namespace gowc::fx
