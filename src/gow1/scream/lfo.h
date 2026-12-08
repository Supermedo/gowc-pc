// SuperMedo God of War Collection PC - decompiled GOW1: SCREAM core, LFOs (0x3d6128..0x3d6ac8).
// A SoundHandler has four LFOTrackers (SoundHandler::lfo). A started LFO sits in the running list
// g_lfo_list (at most 10); every g_531e44 ticks lfo_run steps each one and moves the volume, pan,
// pitch bend or pitch modulation of its sound, or the rate/depth of another LFO of the same sound.
#pragma once
#include "gow1/scream/scream.h"

namespace gowc::snd {

s32 lfo_wave_off(LFOTracker* lfo, s32 phase);        // 0x3d6128
s32 lfo_wave_cosine(LFOTracker* lfo, s32 phase);     // 0x3d6130
s32 lfo_wave_square(LFOTracker* lfo, s32 phase);     // 0x3d61d0
s32 lfo_wave_triangle(LFOTracker* lfo, s32 phase);   // 0x3d61f8
s32 lfo_wave_saw(LFOTracker* lfo, s32 phase);        // 0x3d6268
s32 lfo_wave_random(LFOTracker* lfo, s32 phase);     // 0x3d6918
s32 lfo_step(LFOTracker* lfo, s32 ticks);            // 0x3d62c0 advances the phase, returns the wave value
void lfo_remove(LFOTracker* lfo);                    // 0x3d6360 takes it out of the running list
void remove_handler_lfos(Handler* h);                // 0x3d63f8 (h is a SoundHandler)
s32 lfo_add(LFOTracker* lfo);                        // 0x3d6450 1 = running, 0 = list full
void lfo_calc_range(LFOTracker* lfo);                // 0x3d64d8
u32 lfo_update(LFOTracker* lfo);                     // 0x3d65f8 bit 0 = volume/pan changed, bit 1 = pitch changed
void lfo_run();                                      // 0x3d6838 from the tick
void lfo_start(LFOTracker* lfo);                     // 0x3d6a08

}  // namespace gowc::snd
