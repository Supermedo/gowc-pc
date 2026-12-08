// SuperMedo God of War Collection PC - decompiled GOW1: the "LR1" reverb effect, PPU side (see lr1_reverb.h).
#include "gow1/scream/lr1_reverb.h"

#include <cstring>

#include "gow1/core/crc32.h"
#include "gow1/scream/next_synth.h"
#include "gow1/sound/param_names.h"
#include "gowc/game.h"


namespace gowc::snd {

// @gow1 004928b8 @gow2 004d5068  rvb_mode, wet, pdl_time, drf_time, drf_level, drf_slapback, drf_abs, fbk_time60, fbk_level,
// fbk_abs, fbk_diff, lp_cutoff, hp_cutoff
const Lr1Params g_lr1_presets[33] = {
{0, 1.0f, 0.0f, 0.0170000009f, 1.0f, 0.370000005f, 0.419999987f, 0.0f, 0.0f, 0.649999976f, 1.0f, 0.321999997f, 0.0f},
    {0, 1.0f, 0.0f, 0.0209999997f, 1.0f, 0.0f, 1.0f, 0.140000001f, 0.930000007f, 0.972000003f, 1.0f, 0.321999997f, 0.0f},
    {0, 1.0f, 0.0f, 0.0350000001f, 1.0f, 0.0f, 1.0f, 0.280000001f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f},
    {0, 1.0f, 0.0140000004f, 0.0350000001f, 0.426999986f, 0.209999993f, 1.0f, 0.280000001f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f},
    {0, 1.0f, 0.0280000009f, 0.0350000001f, 1.0f, 0.0f, 1.0f, 0.419999987f, 0.104999997f, 0.972000003f, 1.0f, 0.321999997f, 0.0f},
    {0, 1.0f, 0.0f, 0.0489999987f, 1.0f, 0.287f, 0.579999983f, 0.838999987f, 0.48300001f, 1.0f, 1.0f, 0.321999997f, 0.0189999994f},
    {0, 1.0f, 0.0209999997f, 0.0f, 0.782999992f, 0.0f, 1.0f, 0.629000008f, 1.0f, 0.818000019f, 1.0f, 1.0f, 0.0f},
    {0, 1.0f, 0.0209999997f, 0.0f, 0.160999998f, 0.0f, 1.0f, 0.768999994f, 0.671000004f, 0.537999988f, 1.0f, 1.0f, 0.0f},
    {0, 1.0f, 0.0f, 0.0350000001f, 1.0f, 0.0f, 1.0f, 0.419999987f, 1.0f, 0.978999972f, 1.0f, 1.0f, 0.0f},
    {0, 1.0f, 0.0f, 0.0140000004f, 1.0f, 0.0f, 1.0f, 0.280000001f, 1.0f, 0.978999972f, 1.0f, 1.0f, 0.0f},
    {0, 1.0f, 0.0f, 0.0560000017f, 0.0f, 0.0f, 1.0f, 0.559000015f, 0.433999985f, 0.978999972f, 1.0f, 0.216999993f, 0.0f},
    {0, 1.0f, 0.0f, 0.0560000017f, 0.0f, 0.0f, 1.0f, 0.768999994f, 0.433999985f, 0.663999975f, 1.0f, 1.0f, 0.0f},
    {0, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 3.329f, 0.433999985f, 0.734000027f, 1.0f, 0.167999998f, 0.0f},
    {0, 1.0f, 0.0f, 0.0489999987f, 0.0f, 0.0f, 1.0f, 3.60800004f, 0.314999998f, 0.713f, 1.0f, 0.202999994f, 0.0f},
    {0, 1.0f, 0.0f, 0.0560000017f, 0.874000013f, 0.0f, 1.0f, 2.83899999f, 0.349999994f, 0.866999984f, 1.0f, 0.986000001f, 0.0f},
    {0, 1.0f, 0.0f, 0.0979999974f, 0.319999993f, 0.560000002f, 1.0f, 2.83899999f, 0.314999998f, 0.970000029f, 1.0f, 0.986000001f, 0.0f},
    {0, 1.0f, 0.0f, 0.0979999974f, 0.0f, 0.0f, 1.0f, 4.05600023f, 0.314999998f, 0.713f, 1.0f, 0.202999994f, 0.0f},
    {0, 1.0f, 0.0209999997f, 0.0979999974f, 0.0f, 0.0f, 0.266000003f, 5.66400003f, 0.314999998f, 0.944000006f, 1.0f, 1.0f, 0.00300000003f},
    {0, 1.0f, 0.0f, 0.0839999989f, 0.0f, 0.0f, 1.0f, 9.9989996f, 0.209999993f, 0.762000024f, 1.0f, 1.0f, 0.00800000038f},
    {0, 1.0f, 0.0f, 0.224000007f, 0.0f, 0.720000029f, 0.621999979f, 3.56599998f, 0.174999997f, 0.824999988f, 1.0f, 0.421999991f, 0.0f},
    {0, 1.0f, 0.0560000017f, 0.147f, 0.153999999f, 0.0f, 1.0f, 4.47599983f, 0.104999997f, 0.894999981f, 1.0f, 0.147f, 0.0f},
    {0, 1.0f, 0.112000003f, 0.0839999989f, 0.0489999987f, 0.0f, 1.0f, 5.38500023f, 0.0489999987f, 0.880999982f, 1.0f, 0.202999994f, 0.0f},
    {0, 1.0f, 0.0419999994f, 0.0979999974f, 1.0f, 0.0f, 1.0f, 1.60800004f, 0.167999998f, 0.713f, 1.0f, 0.202999994f, 0.0f},
    {0, 1.0f, 0.0f, 0.153999999f, 0.621999979f, 0.0f, 1.0f, 1.60800004f, 0.0700000003f, 0.796999991f, 0.25f, 0.140000001f, 0.0149999997f},
    {0, 1.0f, 0.0f, 0.140000001f, 0.90200001f, 0.0f, 1.0f, 1.60800004f, 0.0700000003f, 0.796999991f, 0.25f, 0.38499999f, 0.0149999997f},
    {0, 1.0f, 0.335999995f, 0.0140000004f, 0.0979999974f, 0.0f, 1.0f, 3.42700005f, 0.0489999987f, 0.796999991f, 1.0f, 0.104999997f, 0.00999999978f},
    {1, 1.0f, 0.0700000003f, 0.331f, 0.573000014f, 0.219999999f, 0.462000012f, 2.52999997f, 0.286000013f, 0.620000005f, 1.0f, 0.160999998f, 0.00999999978f},
    {0, 1.0f, 0.0f, 0.363999993f, 0.426999986f, 0.0f, 1.0f, 3.42700005f, 0.0700000003f, 0.60799998f, 1.0f, 0.063000001f, 0.0149999997f},
    {1, 1.0f, 0.188999996f, 0.231000006f, 0.573000014f, 0.219999999f, 0.462000012f, 2.93700004f, 0.259000003f, 0.720000029f, 1.0f, 0.160999998f, 0.00499999989f},
    {0, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 10.0f, 0.400000006f, 0.899999976f, 1.0f, 1.0f, 0.0f},
    {0, 1.0f, 0.0f, 0.398999989f, 0.503000021f, 0.0f, 0.356999993f, 4.12599993f, 0.200000003f, 0.70599997f, 1.0f, 0.0769999996f, 0.0120000001f},
    {0, 1.0f, 0.0f, 0.398999989f, 0.503000021f, 0.0f, 0.356999993f, 4.12599993f, 0.209999993f, 0.643000007f, 1.0f, 0.0769999996f, 0.0309999995f},
    {0, 1.0f, 0.0140000004f, 0.0350000001f, 0.426999986f, 0.370999992f, 1.0f, 0.559000015f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f},
};

EffectType g_lr1_type;   // @gow1 00924c28 @gow2 0094e1a8

namespace {
u8 g_lr1_type_ready;   // @gow1 00924c20 @gow2 0094e1a0 the static's guard
// the effects DSP's SPU ELF (byte-identical in both games); LR1's code starts 0x80 into it
constexpr u32 kEffectsDspImage = GOWC_PICK(0x4bd580, 0x4ffe80);

// [0, hi] the way the preset functions clamp (two fsels: a NaN becomes hi)
f32 clamp_param(f32 v, f32 hi) {
    if (!(hi - v >= 0.0f)) v = hi;
    return v >= 0.0f ? v : 0.0f;
}

// all 13 parameters from a block (clamped as the presets are), the mode as 0/1
void apply_params(Lr1Reverb* fx, const Lr1Params& p) {
    fx->dirty = 2;
    fx->params.mode = u32(s32(p.mode)) > 0 ? 1 : 0;
    fx->params.wet_level = clamp_param(p.wet_level, 1.0f);
    fx->params.pdl_time = clamp_param(p.pdl_time, 1.0f);
    fx->params.drf_time = clamp_param(p.drf_time, 1.0f);
    fx->params.drf_level = clamp_param(p.drf_level, 1.0f);
    fx->params.drf_slapback = clamp_param(p.drf_slapback, 1.0f);
    fx->params.drf_abs = clamp_param(p.drf_abs, 0.999f);
    fx->params.fbk_time60 = clamp_param(p.fbk_time60, 100.0f);
    fx->params.fbk_level = clamp_param(p.fbk_level, 1.0f);
    fx->params.fbk_abs = clamp_param(p.fbk_abs, 0.999f);
    fx->params.fbk_diff = clamp_param(p.fbk_diff, 1.0f);
    fx->params.lp_cutoff = clamp_param(p.lp_cutoff, 1.0f);
    fx->params.hp_cutoff = clamp_param(p.hp_cutoff, 1.0f);
}

// one parameter (a float at value) clamped to [0, hi]; marks the effect dirty (bit) only when it changed
u8 set_one(Lr1Reverb* fx, be<f32>& field, const void* value, f32 hi, u32 bit) {
    const f32 v = clamp_param(*static_cast<const be<f32>*>(value), hi);
    if (f32(field) == v) return 1;
    field = v;
    fx->dirty = u32(fx->dirty) | bit;
    return 1;
}

// the whole state the "TransformAll" parameter carries: the params block, the 8 levels, the placement and
// the filter, laid out as in the effect from +0x40
struct Lr1Transform {
    Lr1Params params;            // 0x00
    u8 _34[0xc];
    be<f32> levels[8];           // 0x40
    EffectPlacement placement;   // 0x60
    FilterParams filter;         // 0x80
};
static_assert(sizeof(Lr1Transform) == 0x90);

// @gow1 00446178 @gow2 0048b4f8  sets a parameter by its name hash (sound/param_names.h): "TransformAll" (value -> a whole
// Lr1Transform), "reverbAll" (-> Lr1Params), "reverbPresetID" (an s32, clamped to 0..32) or one
// "rvbProps.*" float. 1 when the hash is known (rvbProps.mode is not), else 0.
u8 lr1_param_set(DspEffect* fx_base, u32 param, const void* value) {
    auto* fx = static_cast<Lr1Reverb*>(fx_base);
    using namespace sound;
    if (param == g_hash_transform_all) {
        const Lr1Transform* t = static_cast<const bep<const Lr1Transform>*>(value)->get();
        apply_params(fx, t->params);
        set_placement(&fx->placement, t->placement.level_a, t->placement.level_b, t->placement.angle,
                      t->placement.spread, t->placement.mode, t->placement.extra);
        fx->dirty = 1;
        for (int i = 0; i < 8; ++i) fx->levels[i] = t->levels[i];   // 0x446a64
        fx->dirty = 1;
        set_filter(&fx->filter, t->filter.a, t->filter.b, t->filter.c, t->filter.type);
        fx->dirty = 1;   // the 2 apply_params stored is lost, as on the PS3
        return 1;
    }
    if (param == g_hash_reverb_all) {
        apply_params(fx, *static_cast<const bep<const Lr1Params>*>(value)->get());
        return 1;
    }
    if (param == g_hash_reverb_preset_id) {
        s32 id = *static_cast<const be<s32>*>(value);
        if (id < 0) id = 0;
        else if (id > 0x20) id = 0x20;
        apply_params(fx, g_lr1_presets[id]);
        return 1;
    }
    Lr1Params& p = fx->params;
    if (param == g_hash_rvb_wet_level) return set_one(fx, p.wet_level, value, 1.0f, 1);
    if (param == g_hash_rvb_pdl_time) return set_one(fx, p.pdl_time, value, 1.0f, 1);
    if (param == g_hash_rvb_drf_time) return set_one(fx, p.drf_time, value, 1.0f, 1);
    if (param == g_hash_rvb_drf_level) return set_one(fx, p.drf_level, value, 1.0f, 1);
    if (param == g_hash_rvb_drf_slapback) return set_one(fx, p.drf_slapback, value, 1.0f, 1);
    if (param == g_hash_rvb_drf_abs) return set_one(fx, p.drf_abs, value, 1.0f, 1);   // 1.0 here, 0.999 in blocks
    if (param == g_hash_rvb_fbk_time60) return set_one(fx, p.fbk_time60, value, 100.0f, 1);
    if (param == g_hash_rvb_fbk_level) return set_one(fx, p.fbk_level, value, 1.0f, 1);
    if (param == g_hash_rvb_fbk_abs) return set_one(fx, p.fbk_abs, value, 0.999f, 1);
    if (param == g_hash_rvb_fbk_diff) return set_one(fx, p.fbk_diff, value, 1.0f, 2);
    if (param == g_hash_rvb_lp_cutoff) return set_one(fx, p.lp_cutoff, value, 1.0f, 1);
    if (param == g_hash_rvb_hp_cutoff) return set_one(fx, p.hp_cutoff, value, 1.0f, 1);
    return 0;
}

// @gow1 0044505c @gow2 0048a3dc  reads a parameter by its name hash: "TransformAll" copies the 0x90 bytes from +0x40 into
// the buffer value points at; a "rvbProps.*" float (not the mode) into value. 1 when known, else 0.
u8 lr1_param_get(DspEffect* fx_base, u32 param, void* value) {
    auto* fx = static_cast<Lr1Reverb*>(fx_base);
    using namespace sound;
    if (param == g_hash_transform_all) {
        std::memcpy(static_cast<bep<u8>*>(value)->get(), &fx->params, 0x90);
        return 1;
    }
    const Lr1Params& p = fx->params;
    const be<f32>* src = nullptr;
    if (param == g_hash_rvb_wet_level) src = &p.wet_level;
    else if (param == g_hash_rvb_pdl_time) src = &p.pdl_time;
    else if (param == g_hash_rvb_drf_time) src = &p.drf_time;
    else if (param == g_hash_rvb_drf_level) src = &p.drf_level;
    else if (param == g_hash_rvb_drf_slapback) src = &p.drf_slapback;
    else if (param == g_hash_rvb_drf_abs) src = &p.drf_abs;
    else if (param == g_hash_rvb_fbk_time60) src = &p.fbk_time60;
    else if (param == g_hash_rvb_fbk_level) src = &p.fbk_level;
    else if (param == g_hash_rvb_fbk_abs) src = &p.fbk_abs;
    else if (param == g_hash_rvb_fbk_diff) src = &p.fbk_diff;
    else if (param == g_hash_rvb_lp_cutoff) src = &p.lp_cutoff;
    else if (param == g_hash_rvb_hp_cutoff) src = &p.hp_cutoff;
    if (src == nullptr) return 0;
    *static_cast<be<f32>*>(value) = *src;
    return 1;
}

// @gow1 00446a94 @gow2 0048be14
void set_levels(be<f32>* levels, f32 v) {
    for (int i = 0; i < 8; ++i) levels[i] = v;
}

// @gow1 00446a64 @gow2 0048bde4
void copy_levels(be<f32>* dst, const be<f32>* src) {
    for (int i = 0; i < 8; ++i) dst[i] = src[i];
}

// @gow1 004457d4 @gow2 0048ab54  the eight output levels from `src` (null: all 0), marked dirty (no callers in GOW1)
s32 lr1_set_levels(Lr1Reverb* fx, const be<f32>* src) {
    if (src)
        copy_levels(fx->levels, src);
    else
        set_levels(fx->levels, 0.0f);
    fx->dirty = 1;
    return 0;
}

// @gow1 00445fe0 @gow2 0048b360  all 13 parameters from `p` (clamped), marked dirty (no callers in GOW1)
s32 lr1_set_params(Lr1Reverb* fx, const Lr1Params* p) {
    apply_params(fx, *p);
    return 0;
}

// @gow1 00445018 @gow2 0048a398  the placement's gains from `src` (clamped to 0..1), marked dirty (no callers in GOW1)
s32 lr1_set_placement_gains(Lr1Reverb* fx, const be<f32>* src, u32 count) {
    clamp_gains(reinterpret_cast<be<f32>*>(&fx->placement), src, count);
    fx->dirty = 1;
    return 0;
}

// @gow1 00445474 @gow2 0048a7f4  the output filter, marked dirty (no callers in GOW1)
s32 lr1_set_output_filter(Lr1Reverb* fx, f32 a, f32 b, f32 c, s32 type) {
    set_filter(&fx->filter, a, b, c, type);
    fx->dirty = 1;
    return 0;
}

// @gow1 00446ab8 @gow2 0048be38  the CRC-32 of n bytes (0 for none)
u32 crc32_block(const u8* p, u32 n) {
    if (n == 0) return 0;
    u32 crc = 0xffffffffu;
    for (u32 i = 0; i < n; ++i) crc = (crc >> 8) ^ crc::g_crc32_table[(crc ^ p[i]) & 0xff];
    return ~crc;
}

// ---- the callbacks create installs
// @gow1 00444fd0 @gow2 0048a350
u32 lr1_preset(DspEffect* fx) { return static_cast<Lr1Reverb*>(fx)->preset_id; }
// @gow1 00445010 @gow2 0048a390
s32 lr1_cb_10(DspEffect*) { return 0; }
// @gow1 0044585c @gow2 0048abdc
void lr1_destroy_cb(DspEffect* fx) { lr1_destroy(static_cast<Lr1Reverb*>(fx)); }
// @gow1 00444fd8 @gow2 0048a358
s32 lr1_get_buffers(DspEffect* fx, EffectBuffers* out) {
    auto* r = static_cast<Lr1Reverb*>(fx);
    out->params = reinterpret_cast<u8*>(r->spu.get());
    out->_10 = 0x10000;
    out->params_size = 0x780;
    out->state = r->spu_state;
    out->state_size = 0x1900;
    out->_14 = 0xc;
    return 1;
}
// @gow1 004469e4 @gow2 0048bd64
u8 lr1_set_param(DspEffect* fx, u32 param, const void* value) { return lr1_param_set(fx, param, value); }
// @gow1 00445260 @gow2 0048a5e0
u8 lr1_get_param(DspEffect* fx, u32 param, void* value) { return lr1_param_get(fx, param, value); }

// @gow1 00445284 @gow2 0048a604  pushes changed parameters into the DSP's block (under the voice lock)
void lr1_update(DspEffect* fx) {
    auto* r = static_cast<Lr1Reverb*>(fx);
    if (u32(r->dirty) == 0) return;
    nsynth::voice_lock(-1, 1);
    Lr1SpuParams* spu = r->spu;
    spu->params = r->params;
    std::memcpy(spu->levels, r->levels, sizeof(spu->levels));
    spu->placement = r->placement;
    expand_filter(&r->spu->filter, r->filter.a, r->filter.b, r->filter.c, r->filter.type);
    if (u32(r->dirty) & 1) spu->serial = u32(spu->serial) + 1;
    if (*reinterpret_cast<be<u32>*>(r->spu_state.get() + 8) == 0u) spu->reset_serial = u32(spu->reset_serial) + 1;
    r->dirty = 0;
    nsynth::voice_unlock(-1);
}

// @gow1 00445a64 @gow2 0048ade4  the type's create: a preset (null: the defaults) and the allocator
DspEffect* lr1_create(const void* preset_ptr, FxAllocator* a) {
    const auto* preset = static_cast<const Lr1Preset*>(preset_ptr);
    auto* r = static_cast<Lr1Reverb*>(a->alloc(sizeof(Lr1Reverb), 0x80));
    r->preset_id = preset ? u32(preset->id) : 0u;
    r->dirty = 0;
    r->allocator = a;
    r->spu = nullptr;
    r->spu_state = nullptr;
    r->spu = static_cast<Lr1SpuParams*>(a->alloc(0x780, 0x80));
    if (r->spu != nullptr) {
        r->spu_state = static_cast<u8*>(r->allocator->alloc(0x1900, 0x80));
        if (r->spu_state != nullptr) {
            std::memset(r->spu.get(), 0, 0x780);
            std::memset(r->spu_state.get(), 0, 0x1900);
            r->spu->delay_memory = static_cast<u8*>(r->allocator->alloc(lr1_delay_memory_size(0x100), 0x80));
            if (r->spu->delay_memory != nullptr) {
                if (preset == nullptr) {
                    r->params.wet_level = 1.0f;
                    r->params.pdl_time = 0.021f;
                    r->params.drf_time = 0.0f;
                    r->params.drf_level = 0.783f;
                    r->params.drf_slapback = 0.0f;
                    r->params.drf_abs = 0.999f;
                    r->params.fbk_time60 = 0.629f;
                    r->params.fbk_level = 1.0f;
                    r->params.fbk_abs = 0.818f;
                    r->params.fbk_diff = 1.0f;
                    r->params.lp_cutoff = 1.0f;
                    r->params.hp_cutoff = 0.0f;
                    r->dirty = 2;
                    r->params.mode = 0;
                    set_placement(&r->placement, 1.0f, 1.0f, 0.0f, 6.2831855f, 1, 0x66);
                    r->dirty = 1;
                    set_levels(r->levels, 0.0f);
                    r->dirty = 1;
                    set_filter(&r->filter, 1.0f, 0.0f, 0.0f, 0);
                    r->dirty = 1;
                } else {
                    std::memcpy(&r->params, preset->data, 0x90);
                }
                r->dirty = u32(r->dirty) | 2;
                r->preset = lr1_preset;
                r->cb_10 = lr1_cb_10;
                r->destroy = lr1_destroy_cb;
                r->get_buffers = lr1_get_buffers;
                r->set_param = lr1_set_param;
                r->get_param = lr1_get_param;
                r->update = lr1_update;
                return r;
            }
        }
    }
    // out of memory: free what was made
    if (FxAllocator* al = r->allocator) {
        if (Lr1SpuParams* spu = r->spu) {
            if (spu->delay_memory != nullptr) al->free(spu->delay_memory.get());
            al->free(spu);
        }
        if (r->spu_state != nullptr) r->allocator->free(r->spu_state.get());
    }
    r->allocator->free(r);
    return nullptr;
}
}  // namespace

// @gow1 004454b8 @gow2 0048a838  (the name is "LR1")
EffectType* lr1_type(const char* name) {
    if (!g_lr1_type_ready) {
        g_lr1_type.id = 0;
        g_lr1_type_ready = 1;
    }
    const u32 crc = crc::crc32_string(name);
    g_lr1_type.spu_code_size = 0xbe4c;
    g_lr1_type.id = ~crc;
    g_lr1_type.create = lr1_create;
    g_lr1_type.spu_code = kEffectsDspImage + 0x80;
    return &g_lr1_type;
}

// @gow1 0044553c @gow2 0048a8bc
void lr1_register(FxAllocator* a) {
    EffectRegistry* r = effect_registry();
    register_effect_type(r, lr1_type("LR1"), a);
}

// @gow1 00445594 @gow2 0048a914
Lr1Reverb* lr1_create_default() {
    EffectRegistry* r = effect_registry();
    return static_cast<Lr1Reverb*>(create_effect(r, ~crc::crc32_string("LR1"), 0, nullptr));
}

// @gow1 00445e48 @gow2 0048b1c8
s32 lr1_set_preset(Lr1Reverb* fx, s32 preset) {
    apply_params(fx, g_lr1_presets[preset]);
    return 0;
}

// @gow1 00445430 @gow2 0048a7b0
s32 lr1_set_placement(Lr1Reverb* fx, f32 level_a, f32 level_b, f32 angle, f32 spread, s32 mode, s32 extra) {
    set_placement(&fx->placement, level_a, level_b, angle, spread, mode, extra);
    fx->dirty = 1;
    return 0;
}

// @gow1 00445960 @gow2 0048ace0
void lr1_destroy(Lr1Reverb* fx) {
    if (fx == nullptr) return;
    if (FxAllocator* a = fx->allocator) {
        if (Lr1SpuParams* spu = fx->spu) {
            if (spu->delay_memory != nullptr) {
                a->free(spu->delay_memory.get());
                a = fx->allocator;
                spu = fx->spu;
            }
            a->free(spu);
        }
        if (fx->spu_state != nullptr) fx->allocator->free(fx->spu_state.get());
    }
    fx->allocator->free(fx);
}

// @gow1 00446a08 @gow2 0048bd88  48000 frames rounded to the block, then the 16 delay lines (in frames + 6), each 128-byte
// aligned; in bytes
u32 lr1_delay_memory_size(u32 block_frames) {
    static constexpr f32 kDelayLines[16] = {601, 691, 773, 839, 919, 997, 1061, 1093,   // @gow1 00493108 @gow2 004d58b8
                                            1129, 1151, 1171, 1187, 1237, 1289, 1361, 1447};
    u32 size = ((block_frames + 47999) & (0u - block_frames)) * 4;
    for (f32 frames : kDelayLines) size += (u32(s64(frames + 6.0f)) * 4 + 0x7f) & ~0x7fu;
    return size;
}

}  // namespace gowc::snd
