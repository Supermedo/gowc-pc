// SuperMedo God of War Collection PC - PC feature (no PS3 counterpart): the port's own short sounds, mixed into the
// sound output after the games' ports (src/sdk/audio.cpp). Only the trophy chime so far (issue #97): the PS3 plays
// its system sound with a trophy's pop-up, which is the console's and not on the disc, so the port has its own, made
// here from two bell-like tones.
#pragma once

namespace gowc::platform::pc_sound {

// (any thread) the trophy chime from its start (settings TrophySound off: nothing)
void trophy_chime();
// (the audio thread) adds what is playing to one block: `frames` stereo frames at 48 kHz, interleaved floats
void mix(float* stereo, unsigned frames);

}  // namespace gowc::platform::pc_sound
