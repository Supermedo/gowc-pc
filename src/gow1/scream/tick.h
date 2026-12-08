// SuperMedo God of War Collection PC - decompiled GOW1: SCREAM core, the sound tick (0x3dd788..0x3ddac8).
//
// sound_tick runs on next-synth's tick thread. It first settles the started voices (a released voice that
// fell silent ends; a keyed-on voice that stays silent for 4 checks is released), then runs every tick it
// owes: the handlers' grains, the LFOs and, every 4th tick, the synth's volume updates. If the tick lock is
// busy the tick is only counted and run on the next call.
#pragma once
#include "gow1/scream/scream.h"

namespace gowc::snd {

s32 sound_tick();                          // 0x3dd788 always 0
void sound_tick_shutdown();                // 0x3ddac0 empty

}  // namespace gowc::snd
