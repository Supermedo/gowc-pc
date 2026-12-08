// SuperMedo God of War Collection PC - the sound mixer's SPU program ("next-synth", SPU ELF 0x4ac000, entry
// 0x4080; "@spu nsynth" addresses are its local-store addresses). It runs as WWS jobs: per 256-frame block
// 26 synth batch jobs (up to 8 voices each), the bus effect jobs and one mix job (see scream/nsynth_mixer.cpp).
#pragma once
#include "gowc/types.h"
#include "gow1/scream/next_synth.h"

namespace gowc::spu::nsynth {

constexpr u32 kBlockFrames = 256;   // frames per block (48 kHz)

// what the synth driver (0x8350) gets: the job's parameters (job+0x70: port, arg, count, mode) and its
// buffers (set 1 the port block, set 2 the fx buses, set 3 the voices, set 5 the panner's layout)
struct SynthJob {
    f32* port;              // the block's outputs: 256 floats per channel in the layout, packed by mask bit
    f32* fx;                // the 8 fx buses, 256 floats each
    s32 count;              // voices in the batch (1..8)
    u32 mode;               // bit 0 first batch of the block (clears the outputs), bit 1 the last
    u8* snap[8];            // the block's VoiceState snapshots (0x200)
    u8* spu[8];             // the voices' VoiceSpu blocks (0x300), written back
    u32 mask;               // the speaker layout (panner mask: bit n = speaker n)
    const snd::nsynth::Panner* panner;   // set 5: the job works on its own copy
};
void synth_job(const SynthJob& job);   // @spu nsynth 08350

// the mix job (0x88b8, mode 0xe): the block's planar outputs into the cellAudio block (8 channels
// interleaved, in place), the mix filters, the meters
struct MixJob {
    f32* port;              // the block (8 KB): planar on entry, interleaved on return
    const u8* params;       // MixParams (0x80)
    u8* state;              // MixState (0x700): +0x00 its own address, +0x30.. meters
    u32 mask;
    const snd::nsynth::Panner* panner;   // set 5 (the pre-mix pass divides by its speaker count)
};
void mix_job(const MixJob& job);       // @spu nsynth 088b8

}  // namespace gowc::spu::nsynth
