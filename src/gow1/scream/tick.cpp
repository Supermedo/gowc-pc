// SuperMedo God of War Collection PC - decompiled GOW1: SCREAM core, the sound tick (see tick.h).
#include "gow1/scream/tick.h"
#include "gow1/scream/handler.h"
#include "gow1/scream/lfo.h"
#include "gow1/scream/synth.h"
#include "gow1/scream/volume.h"

#include "gow1/scream/voice.h"

// other parts of the SCREAM core (relinked by the coordinator)
namespace gowc::snd {
}  // namespace gowc::snd

namespace gowc::snd {

// @gow1 003dd788 @gow2 00447a58
s32 sound_tick() {
    if (g_in_tick != 0) return 0;
    g_in_tick = 1;
    s32 got = tick_trylock();
    if (got == 0) {
        s32 n = s32(u32(g_pending_ticks)) + 1;
        g_pending_ticks = u32(n);
        if (n == (n / 480) * 480) {   // every 2 seconds of ticks
            print("Sound System Tick locked out for 2 seconds.\n");
            print("     Tick Owner list:\n");
        }
        g_in_tick = u32(got);
        return 0;
    }
    g_pending_ticks += 1;
    update_streams();
    Voice* v = g_started_voices;
    VoiceFlags silent;
    synth_get_inactive_voices(&silent);
    for (; v; v = v->next) {
        s32 i = v->index;
        s32 w = i / 32;
        u32 bit = 1u << (i - w * 32);
        if (!(silent.bits[w] & bit)) {
            g_silent_ticks[i] = 4;
            continue;
        }
        if (g_voices_released.bits[w] & bit) {
            voice_ended(i);
        } else if (g_voices_keyed_on.bits[w] & bit) {
            g_silent_ticks[i] = s8(g_silent_ticks[i] - 1);
            s32 i2 = v->index;
            s8 left = g_silent_ticks[i2];
            if (left == 0)
                release_voice(i2);
            else if (left < 0)
                g_silent_ticks[i2] = 4;
        }
    }
    if (s32(u32(g_pending_ticks)) > 0) {
        do {
            g_tick += 1;
            update_handlers();
            if (g_531e44 != 0) lfo_run();
            if ((g_tick & 3) == 0) update_duckers();
            g_pending_ticks = u32(s32(u32(g_pending_ticks)) - 1);
        } while (s32(u32(g_pending_ticks)) > 0);
    }
    g_in_tick = 0;
    g_pending_ticks = 0;
    tick_unlock();
    return 0;
}

// @gow1 003ddac0 @gow2 00447d90
void sound_tick_shutdown() {}

}  // namespace gowc::snd
