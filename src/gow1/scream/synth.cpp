// SuperMedo God of War Collection PC - GOW1 SCREAM: glue over next-synth (0x3d4348..0x3d4e50).
#include "gow1/scream/synth.h"
#include <cstdio>
#include <cstdlib>
#include "gow1/scream/next_synth.h"
#include "gow1/scream/plugin.h"
#include "gow1/scream/voice.h"

#include "gow1/scream/volume.h"

namespace gowc::snd {

// other parts of the SCREAM core (relinked by the coordinator)
extern "C" {
}


// @gow1 003d4348 @gow2 0043e618
void synth_set_sample_base(u32 base) {
    g_812380 = base;
}

// @gow1 003d4358 @gow2 00464d90 @gow2 00464d94 @gow2 00464d98 @gow2 00464d9c @gow2 0043e628
void synth_voice_setting_nop(s32 voice, s32 value) {
    // the voice start code calls it with a 0..63 value; the PS3 build has nothing behind it
    (void)voice;
    (void)value;
}

// @gow1 003d4360 @gow2 0043e630
const char* synth_name() {
    return "nextsynth";
}

// @gow1 003d4368 @gow2 0043e638
void synth_wait_idle() {
    while (nsynth::voice_mixer_busy() != 0) {
        // the PS3 code spins 256 nops between the polls
        for (volatile s32 i = 0; i < 0x100; i = i + 1) {
        }
    }
}

// @gow1 003d43b8 @gow2 0043e688
void synth_set_speaker_mode(s32 mode) {
    s32 synth_mode;
    if (mode == 1) {
        synth_mode = 2;
    } else if (mode == 2) {
        synth_mode = 3;
    } else if (mode == 0) {
        synth_mode = 0;
    } else {
        print("Illegal speaker mode\n");
        return;
    }
    nsynth::set_speaker_mode(synth_mode);
}

// @gow1 003d4428 @gow2 0043e6f8
void tick_unlock() {
    nsynth::voice_unlock(0);
}

// @gow1 003d4450 @gow2 0043e720
s32 tick_trylock() {
    return nsynth::voice_lock(0, 0);
}

// @gow1 003d4480 @gow2 0043e750
void tick_lock() {
    nsynth::voice_lock(0, 1);
}

// @gow1 003d44b0 @gow2 0043e780
u32 synth_voice_position(u32 voice) {
    s32 position = 0;   // left 0 when the voice number is out of range / not sounding
    nsynth::voice_position(voice, &position, nullptr);
    return u32(position);
}

// @gow1 003d44e8 @gow2 0043e7b8
void synth_get_inactive_voices(VoiceFlags* out) {
    out->bits[5] = 0;
    out->bits[0] = 0;
    out->bits[1] = 0;
    out->bits[2] = 0;
    out->bits[3] = 0;
    out->bits[4] = 0;
    for (s32 v = 0; v < kNumVoices; v++) {
        if (nsynth::voice_sounding(u32(v)) == 0) {
            out->bits[v / 32] = out->bits[v / 32] | (1u << (v % 32));
        }
    }
}

// @gow1 003d45a0 @gow2 0043e870
s32 synth_voice_active(u32 voice) {
    return nsynth::voice_sounding(voice);
}

// @gow1 003d45d0 @gow2 0043e8a0
void synth_set_voice_pitch(u32 voice, s32 pitch) {
    if (g_531a24 & 2) {
        // time scale on: the pitch follows g_531a20
        nsynth::voice_set_pitch(voice, float(pitch) * g_531a20 * (1.0f / 4096.0f));
    } else {
        nsynth::voice_set_pitch(voice, float(pitch) * (1.0f / 4096.0f));
    }
}

// @gow1 003d4670 @gow2 0043e940
void synth_update_voice_pitch(s32 voice) {
    Voice* v = &g_voices[voice];
    float pitch;
    if (v->tone) {
        s32 note, fine;
        tone_pitch(v->tone, v->_48, v->detune, v->note, v->fine, &note, &fine);
        Tone* tone = v->tone;
        u16 p = tone_note_to_pitch(tone->center_note, tone->center_fine, u16(note), s16(fine));
        pitch = float(p) * (1.0f / 4096.0f);
    } else if (v->state == kVoiceStream) {
        // a stream voice keeps its pitch (no time scale applied here, unlike synth_set_voice_pitch)
        pitch = v->base_pitch();
    } else {
        pitch = 1.0f;
    }
    tick_lock();
    nsynth::voice_set_pitch(u32(voice), pitch);
    update_voice_volume(voice, 0);
    tick_unlock();
}

// @gow1 003d47a8 @gow2 0043ea78
void synth_set_voice_dry_gains(u32 voice, const be<f32>* gains, s32 count) {
    nsynth::voice_set_dry_gains(voice, gains, count);
}

// @gow1 003d47d0 @gow2 0043eaa0
void synth_silence_voice(u32 voice) {
    tick_lock();
    be<f32> zero[8] = {};
    nsynth::voice_set_dry_gains(voice, zero, 8);
    nsynth::voice_set_fx_gains(voice, zero, 8);
    nsynth::voice_set_pitch(voice, 0.0f);
    tick_unlock();
}

// @gow1 003d4860 @gow2 0043eb30
void synth_set_voice_fx_gains(u32 voice, const be<f32>* gains, u32 count) {
    nsynth::voice_set_fx_gains(voice, gains, s32(count));
}

// @gow1 003d4890 @gow2 0043eb60
void synth_voice_stop(u32 voice) {
    tick_lock();
    nsynth::voice_key_off(s32(voice));
    tick_unlock();
}

// @gow1 003d48c8 @gow2 0043eb98
void synth_voice_key_on(u32 voice) {
    tick_lock();
    nsynth::voice_key_on(voice);
    tick_unlock();
}

// @gow1 003d4900 @gow2 0043ebd0
void synth_voice_key_off(u32 voice) {
    tick_lock();
    nsynth::voice_key_off_soft(voice);
    tick_unlock();
}

// @gow1 003d4938 @gow2 0043ec08
void synth_set_voice_adsr(u32 voice, u16 adsr1, u16 adsr2) {
    // adsr1: bit 15 exponential attack, 8..14 attack rate, 4..7 decay rate, 0..3 sustain level;
    // adsr2: 13..15 sustain mode, 6..12 sustain rate, bit 5 exponential release, 0..4 release rate
    u32 flags = (adsr1 >> 15) & 1;
    switch (adsr2 & 0xe000) {
    case 0x8000: flags |= 4; break;
    case 0xc000: flags |= 2; break;
    case 0x0000: flags |= 6; break;
    default: break;   // 0x2000, 0x4000, 0x6000, 0xa000, 0xe000: no sustain bits
    }
    if (adsr2 & 0x20) flags |= 8;
    nsynth::voice_set_adsr(voice, (adsr1 >> 8) & 0x7f, (adsr1 >> 4) & 0xf, adsr1 & 0xf, (adsr2 >> 6) & 0x7f,
                           adsr2 & 0x1f, flags);
}

// @gow1 003d49e0 @gow2 0043ecb0
void synth_set_voice_gain_params(u32 voice, const SynthGainParams* p) {
    nsynth::voice_set_gain(voice, p->gain, 1.0f, p->mode);
}

// @gow1 003d4a18 @gow2 0043ece8
void synth_set_voice_filter_band(u32 voice, s32 band, const SynthFilter* f) {
    nsynth::voice_set_band_filter(voice, band, f->type, f->p0, f->p1, f->p2);
}

// @gow1 003d4a58 @gow2 0043ed28
void synth_set_voice_filter_unused(u32 voice, const SynthFilter* f) {
    nsynth::voice_set_filter_unused(voice, f->type, f->p0, f->p1, f->p2);
}

// @gow1 003d4a98 @gow2 0043ed68
void synth_set_voice_filter(u32 voice, const SynthFilter* f) {
    nsynth::voice_set_master_filter(voice, f->type, f->p0, f->p1, f->p2);
}

// @gow1 003d4ad8 @gow2 0043eda8
void synth_start_voice_sample(u32 voice, u32 start, u32 size, s32 format, u32 loop) {
    u32 kind;
    u32 length;          // in samples
    s32 loop_sample;     // -1 = one-shot
    if (format == kSamplePcm16) {
        length = size >> 1;
        kind = 1;
        loop_sample = -1;
        if (loop != 0) loop_sample = s32(loop - start) / 2;
    } else if (format == kSampleAdpcm) {
        length = (size >> 4) * 28;
        kind = 0;
        loop_sample = -1;
        if (loop != 0) loop_sample = (s32(loop - start) / 16) * 28;
    } else if (format == kSamplePcm32) {
        length = size >> 2;
        loop_sample = s32(loop - start) / 4;
        kind = 2;
        if (loop == 0) loop_sample = -1;
    } else {
        print("SCREAM ERROR: THIS SYSTEM ONLY SUPPORTS ADPCM AND PCM VOICE DATA!\n");
        return;
    }
    nsynth::voice_key_off(s32(voice));
    // reset the voice's filters and gain stage
    for (s32 band = 0; band < 4; band++) {
        nsynth::voice_set_band_filter(voice, band, 0, 0.0f, 1000.0f, 0.0f);
    }
    nsynth::voice_set_master_filter(voice, 0, 0.0f, 1000.0f, 0.0f);
    nsynth::voice_set_filter_unused(voice, 0, 0.0f, 1000.0f, 0.0f);
    nsynth::voice_set_gain(voice, 1.0f, 1.0f, 0);
    nsynth::voice_start_sample(voice, kind, length, loop_sample, length, start, size, loop);
}

// @gow1 003d4ce8 @gow2 0043efb8
void synth_start_voice_sample_looped(u32 voice, u32 start, u32 size, s32 format) {
    synth_start_voice_sample(voice, start, size, format, start);
}

// @gow1 003d4cf0 @gow2 0043efc0
void synth_start_voice_bank_sample(u32 voice, u32 offset, u32 size, s32 format, u32 loop) {
    // only the start is rebased; the caller's loop point is passed as it is
    synth_start_voice_sample(voice, offset + g_812380, size, format, loop);
}

// @gow1 003d4d08 @gow2 0043efd8
void synth_shutdown() {
    nsynth::shutdown();
}

// @gow1 003d4d30 @gow2 0043f000
void synth_remove_callbacks() {
    tick_lock();
    nsynth::set_generate(0, nullptr);
    nsynth::set_post(0, nullptr);
    tick_unlock();
    nsynth::stop();
}

// @gow1 003d4d80 @gow2 0043f050
void synth_install_callbacks() {
    tick_lock();
    nsynth::set_generate(0, synth_tick_callback);
    nsynth::set_post(0, synth_update_callback);
    tick_unlock();
    nsynth::start();
}

// @gow1 003d4dd0 @gow2 0043f0a0
s32 synth_start(u32 flags, s32 a, s32 b) {
    SynthConfig config;
    config._00 = 2;
    config.flags = flags;
    config._08 = b;
    config._0c = 0x4000;
    config._10 = a;
    config._14 = 8;
    if (nsynth::init(reinterpret_cast<nsynth::Config*>(&config)) < 0) return 0;
    nsynth::boot(flags);
    return 1;
}

}  // namespace gowc::snd
