// SuperMedo God of War Collection PC - decompiled GOW1: names of the sound-effect parameters, as hashes.
//
// The effect code looks parameters up by the bitwise NOT of the CRC-32 of their name; the static
// initializer of this file computes them once.
#include "gow1/sound/param_names.h"

#include "gow1/core/crc32.h"

namespace gowc::sound {

u32 g_hash_reverb_all;          // @gow1 00924bdc @gow2 0094e15c
u32 g_hash_reverb_preset_id;    // @gow1 00924be0 @gow2 0094e160
u32 g_hash_rvb_mode;            // @gow1 00924be4 @gow2 0094e164
u32 g_hash_rvb_wet_level;       // @gow1 00924be8 @gow2 0094e168
u32 g_hash_rvb_pdl_time;        // @gow1 00924bec @gow2 0094e16c
u32 g_hash_rvb_drf_time;        // @gow1 00924bf0 @gow2 0094e170
u32 g_hash_rvb_drf_level;       // @gow1 00924bf4 @gow2 0094e174
u32 g_hash_rvb_drf_slapback;    // @gow1 00924bf8 @gow2 0094e178
u32 g_hash_rvb_drf_abs;         // @gow1 00924bfc @gow2 0094e17c
u32 g_hash_rvb_fbk_time60;      // @gow1 00924c00 @gow2 0094e180
u32 g_hash_rvb_fbk_level;       // @gow1 00924c04 @gow2 0094e184
u32 g_hash_rvb_fbk_abs;         // @gow1 00924c08 @gow2 0094e188
u32 g_hash_rvb_fbk_diff;        // @gow1 00924c0c @gow2 0094e18c
u32 g_hash_rvb_lp_cutoff;       // @gow1 00924c10 @gow2 0094e190
u32 g_hash_rvb_hp_cutoff;       // @gow1 00924c14 @gow2 0094e194
u32 g_hash_transform_all;       // @gow1 00924c18 @gow2 0094e198
u32 g_hash_flt_direct_all;      // @gow1 00924c1c @gow2 0094e19c

// @gow1-inline 004455ec @gow2-inline 0048a96c
// @gow1 004457c4 @gow2 0048ab44
void param_names_static_init() {
    auto h = [](const char* name) { return ~crc::crc32_string(name); };
    g_hash_transform_all = h("TransformAll");
    g_hash_flt_direct_all = h("fltDirectAll");
    g_hash_reverb_all = h("reverbAll");
    g_hash_reverb_preset_id = h("reverbPresetID");
    g_hash_rvb_mode = h("rvbProps.mode");
    g_hash_rvb_wet_level = h("rvbProps.wetLevel");
    g_hash_rvb_pdl_time = h("rvbProps.pdlTime");
    g_hash_rvb_drf_time = h("rvbProps.drfTime");
    g_hash_rvb_drf_level = h("rvbProps.drfLevel");
    g_hash_rvb_drf_slapback = h("rvbProps.drfSlapback");
    g_hash_rvb_drf_abs = h("rvbProps.drfAbs");
    g_hash_rvb_fbk_time60 = h("rvbProps.fbkTime60");
    g_hash_rvb_fbk_level = h("rvbProps.fbkLevel");
    g_hash_rvb_fbk_abs = h("rvbProps.fbkAbs");
    g_hash_rvb_fbk_diff = h("rvbProps.fbkDiff");
    g_hash_rvb_lp_cutoff = h("rvbProps.lpCutoff");
    g_hash_rvb_hp_cutoff = h("rvbProps.hpCutoff");
}

}  // namespace gowc::sound
