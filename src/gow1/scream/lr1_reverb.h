// SuperMedo God of War Collection PC - decompiled GOW1: the "LR1" reverb, next-synth's effect type the game
// puts on the master bus (PPU side, 0x444fd0..0x446ab8). The reverb itself runs in the effects DSP
// (spu_004bd580) on the blocks this side fills.
#pragma once
#include "gow1/scream/effects.h"

namespace gowc::snd {

// the reverb's parameters (as in the presets at 0x4928b8, 13 values)
struct Lr1Params {
    be<s32> mode;             // 0x00 rvb_mode (0/1)
    be<f32> wet_level;        // 0x04 [0, 1]
    be<f32> pdl_time;         // 0x08 pre-delay
    be<f32> drf_time;         // 0x0c early reflections
    be<f32> drf_level;        // 0x10
    be<f32> drf_slapback;     // 0x14
    be<f32> drf_abs;          // 0x18 [0, 0.999]
    be<f32> fbk_time60;       // 0x1c [0, 100]
    be<f32> fbk_level;        // 0x20
    be<f32> fbk_abs;          // 0x24 [0, 0.999]
    be<f32> fbk_diff;         // 0x28
    be<f32> lp_cutoff;        // 0x2c
    be<f32> hp_cutoff;        // 0x30
};
static_assert(sizeof(Lr1Params) == 0x34);

// the block the effects DSP reads (0x780 bytes)
struct Lr1SpuParams {
    be<u32> serial;           // 0x00 bumped when parameters changed
    be<u32> reset_serial;     // 0x04 bumped while the DSP has not taken the state yet
    u8 _08[8];
    Lr1Params params;         // 0x10
    bep<u8> delay_memory;     // 0x44
    u8 _48[0x6c0 - 0x48];
    be<f32> levels[8];        // 0x6c0
    EffectPlacement placement;   // 0x6e0
    FilterBlock filter;       // 0x700
    u8 _740[0x40];
};
static_assert(sizeof(Lr1SpuParams) == 0x780);

struct Lr1Reverb : DspEffect {
    bep<Lr1SpuParams> spu;    // 0x2c
    bep<u8> spu_state;        // 0x30 0x1900 bytes (+8: nonzero once the DSP set up)
    be<u32> preset_id;        // 0x34
    u8 _38[8];
    Lr1Params params;         // 0x40
    u8 _74[0xc];
    be<f32> levels[8];        // 0x80
    EffectPlacement placement;   // 0xa0
    FilterParams filter;      // 0xc0
    be<u32> dirty;            // 0xd0 1: parameters, 2: everything
    u8 _d4[0xc];
};
static_assert(sizeof(Lr1Reverb) == 0xe0);

// a preset handed to create: its id, then the 0x90 bytes from params on
struct Lr1Preset {
    be<u32> id;
    u8 _04[0xc];
    u8 data[0x90];
};

extern EffectType g_lr1_type;
extern const Lr1Params g_lr1_presets[33];

EffectType* lr1_type(const char* name);              // 0x4454b8
void lr1_register(FxAllocator* a);                   // 0x44553c
Lr1Reverb* lr1_create_default();                     // 0x445594
s32 lr1_set_preset(Lr1Reverb* fx, s32 preset);       // 0x445e48
s32 lr1_set_placement(Lr1Reverb* fx, f32 level_a, f32 level_b, f32 angle, f32 spread, s32 mode, s32 extra);   // 0x445430
void lr1_destroy(Lr1Reverb* fx);                     // 0x445960 (0x44585c)
u32 lr1_delay_memory_size(u32 block_frames);         // 0x446a08

}  // namespace gowc::snd
