// SuperMedo God of War Collection PC - decompiled GOW1: sound-effect parameter name hashes.
#pragma once
#include "gowc/types.h"

namespace gowc::sound {

// ~crc32(name) of each parameter name, filled by param_names_static_init (0x4457c4)
extern u32 g_hash_reverb_all, g_hash_reverb_preset_id, g_hash_rvb_mode, g_hash_rvb_wet_level, g_hash_rvb_pdl_time,
    g_hash_rvb_drf_time, g_hash_rvb_drf_level, g_hash_rvb_drf_slapback, g_hash_rvb_drf_abs, g_hash_rvb_fbk_time60,
    g_hash_rvb_fbk_level, g_hash_rvb_fbk_abs, g_hash_rvb_fbk_diff, g_hash_rvb_lp_cutoff, g_hash_rvb_hp_cutoff,
    g_hash_transform_all, g_hash_flt_direct_all;

void param_names_static_init();

}  // namespace gowc::sound
