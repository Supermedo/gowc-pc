// SuperMedo God of War Collection PC - decompiled GOW1: the fx evaluator class vtables (each defined next
// to its class in src/gow1/fx/), for code that stores one in an object it builds.
#pragma once
#include "gow1/fx/eval.h"

namespace gowc::fx {

extern const EvalVt g_cfe_distance_vt;                       // 0x4d8700
extern const EvalVt g_cfe_timestep_vt;                       // 0x4d8730
extern const EvalVt g_cve_gaussian_random_vt;                // 0x4d8760
extern const EvalVt g_cude_branch2_vt;                       // 0x4d8790
extern const EvalVt g_cude_string_vt;                        // 0x4d87c8
extern const EvalVt g_cude_float_vt;                         // 0x4d8800
extern const EvalVt g_cfe_accumulate_vt;                     // 0x4d8838
extern const EvalVt g_cve_math_operator_vt;                  // 0x4d8868
extern const EvalVt g_cce_interpolate_speed_vt;              // 0x4d8898
extern const EvalVt g_cfe_smooth_step_vt;                    // 0x4d88c8
extern const EvalVt g_cfe_follow_value_vt;                   // 0x4d88f8
extern const EvalVt g_cfe_range_scale_vt;                    // 0x4d8928
extern const EvalVt g_cepve_disc_vt;                         // 0x4d8958
extern const EvalVt g_cepve_simple_vt;                       // 0x4d8988
extern const EvalVt g_cepve_angle_sphere_vt;                 // 0x4d89b8
extern const EvalVt g_cepve_sphere_vt;                       // 0x4d89e8
extern const EvalVt g_cmpve_velocity_damp_vt;                // 0x4d8a18
extern const EvalVt g_cmpve_attractor_vt;                    // 0x4d8a48
extern const EvalVt g_cmpve_turbulence_vt;                   // 0x4d8a78
extern const EvalVt g_cmpve_swirl_vt;                        // 0x4d8aa8
extern const EvalVt g_cmpve_gravity_vt;                      // 0x4d8ad8
extern const EvalVt g_cmpve_wind_vt;                         // 0x4d8b08
extern const EvalVt g_cce_spline_cr4_vt;                     // 0x4d8b38
extern const EvalVt g_cce_spline_cr3_vt;                     // 0x4d8b68
extern const EvalVt g_cce_build_color_hsva_vt;               // 0x4d8b98
extern const EvalVt g_cce_keep_initial_vt;                   // 0x4d8bc8
extern const EvalVt g_cce_spline_color_vt;                   // 0x4d8bf8
extern const EvalVt g_cce_math_operator_vt;                  // 0x4d8c28
extern const EvalVt g_cce_scale_ia_vt;                       // 0x4d8c58
extern const EvalVt g_cce_scale_rgba_vt;                     // 0x4d8c88
extern const EvalVt g_cce_initial_random_hsvs_vt;            // 0x4d8cb8
extern const EvalVt g_cce_build_color_rgba_vt;               // 0x4d8ce8
extern const EvalVt g_cce_const_vt;                          // 0x4d8d18
extern const EvalVt g_cve_build_from_float_vt;               // 0x4d8d48
extern const EvalVt g_cve_sample_and_hold_vt;                // 0x4d8d78
extern const EvalVt g_cve_spline_vector_vt;                  // 0x4d8da8
extern const EvalVt g_cve_circle_tangent_vt;                 // 0x4d8dd8
extern const EvalVt g_cve_circle_vt;                         // 0x4d8e08
extern const EvalVt g_cve_initial_random_vt;                 // 0x4d8e38
extern const EvalVt g_cve_random_vt;                         // 0x4d8e68
extern const EvalVt g_cve_build_vector_vt;                   // 0x4d8e98
extern const EvalVt g_cve_const_vt;                          // 0x4d8ec8
extern const EvalVt g_cbe_convert_float_to_bool_vt;          // 0x4d8ef8
extern const EvalVt g_cfe_clamp_min_max_vt;                  // 0x4d8f28
extern const EvalVt g_cfe_random_binary_vt;                  // 0x4d8f58
extern const EvalVt g_cfe_initial_random_binary_vt;          // 0x4d8f88
extern const EvalVt g_cfe_spline_cr4_vt;                     // 0x4d8fb8
extern const EvalVt g_cfe_spline_cr3_vt;                     // 0x4d8fe8
extern const EvalVt g_cfe_sin_vt;                            // 0x4d9018
extern const EvalVt g_cfe_time_provider_ex_vt;               // 0x4d9048
extern const EvalVt g_cfe_keep_initial_vt;                   // 0x4d9078
extern const EvalVt g_cfe_gaussian_random_vt;                // 0x4d90a8
extern const EvalVt g_cfe_initial_gaussian_random_vt;        // 0x4d90d8
extern const EvalVt g_cfe_gaussian_random_s_vt;              // 0x4d9108
extern const EvalVt g_cfe_initial_gaussian_random_s_vt;      // 0x4d9138
extern const EvalVt g_cfe_random_vs_vt;                      // 0x4d9168
extern const EvalVt g_cfe_initial_random_vs_vt;              // 0x4d9198
extern const EvalVt g_cfe_random_v_vt;                       // 0x4d91c8
extern const EvalVt g_cfe_initial_random_v_vt;               // 0x4d91f8
extern const EvalVt g_cfe_random_s_vt;                       // 0x4d9228
extern const EvalVt g_cfe_initial_random_s_vt;               // 0x4d9258
extern const EvalVt g_cfe_math_operator_vt;                  // 0x4d9288
extern const EvalVt g_cfe_sample_and_hold_vt;                // 0x4d92b8
extern const EvalVt g_cfe_pulse_vt;                          // 0x4d92e8
extern const EvalVt g_cfe_spline_float_vt;                   // 0x4d9318
extern const EvalVt g_cfe_time_provider_vt;                  // 0x4d9348
extern const EvalVt g_cfe_const_vt;                          // 0x4d9378
extern const EvalVt g_cfe_random_vt;                         // 0x4d93a8
extern const EvalVt g_cfe_initial_random_vt;                 // 0x4d93d8

}  // namespace gowc::fx
