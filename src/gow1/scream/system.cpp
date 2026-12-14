// SuperMedo God of War Collection PC - decompiled GOW1: SCREAM core, starting and stopping the sound system,
// the auto-pan effect, user data words and the time scale (see system.h).
#include "gow1/scream/system.h"
#include "gow1/scream/handler.h"
#include "gow1/scream/sound_api.h"
#include "gow1/scream/synth.h"
#include "gow1/scream/tick.h"
#include "gow1/scream/voice.h"
#include "gow1/scream/volume.h"

#include <cmath>

#include "gow1/scream/bank.h"

namespace gowc::snd {

// other parts of the SCREAM core (relinked by the coordinator)

constexpr u32 kEffectAutoPan = 4;   // Effect::flags kind bit of the auto-pan effect
constexpr s32 kKeepVolume = 0x7fffffff;

// @gow1 003d5430 @gow2 0043f700
void print_banner() {
    static const char kLine[] = "==========================================================\n";
    print("\n");
    print(kLine);
    print(" SCREAM PS3    (c)2005 Sony Computer Entertainment America\n");
    print(" (%s)\n", synth_name());
    print(" v%d.%d.%d", 5, 5, 2);
    print(", built %s at %s\n", "Jun 24 2008", "22:23:38");
    print(kLine);
    print("    Sound Tick Thread Priority: %d\n", s32(g_tick_thread_priority));
    print(kLine);
    print("\n");
}

// One step of an auto-pan: moves the pan by _18 (degrees, or 1/32 degree when |_18| > 1), wrapping a.359, and stops at the target _20. In slow mode (_08 == 1) the next step is _1c ticks away.
// @gow1 003d5508 @gow2 0043f7d8
s32 auto_pan_effect(Effect* e, Handler* h) {
    s32 cur = get_sound_pan(h->handle);
    s32 step = e->_18;
    u32 raw;
    if (std::abs(step) > 1) {
        raw = u32(step + (cur << 5)) >> 5;
    } else {
        raw = u32(step + cur);
    }
    s16 pan = s16(raw);
    // the target as seen from the side the step wrapped to
    s32 target = e->_20;
    if (pan > 359) {
        if (cur > target) target += 360;
    } else if (pan < 0) {
        if (cur < target) target -= 360;
    }
    bool passed = false;
    if (step > 0) {
        passed = pan > s16(target) && s16(target) > cur;
    } else if (step < 0) {
        passed = pan < s16(target) && s16(target) < cur;
    }
    if (passed) {
        pan = s16(e->_20);
    } else if (pan < 0) {
        pan = s16(raw + 360);
    } else if (pan > 359) {
        pan = s16(raw - 360);
    }
    set_sound_vol_pan(h->handle, kKeepVolume, pan);
    if (e->_20 == pan) {
        remove_effect(h, e);
        return 0;
    }
    if (e->_08 == 1) {
        e->_04 = e->_1c;
    }
    return 0;
}

// Pans sound `handle` to `pan` (degrees). dir: 0 = the shorter way, > 0 = increasing, < 0 = decreasing.
// time: ticks for the move (mode 4: ticks per 180 degrees; mode 3: the time a running auto-pan had for its
// whole move, scaled to what is left).
// @gow1 003d5730 @gow2 0043fa00
void auto_pan(u32 handle, s32 pan, s32 dir, s32 time, s32 mode) {
    tick_lock();
    Handler* h = get_handler(handle);
    if (h == nullptr) {
        tick_unlock();
        return;
    }
    s32 delta = pan - get_sound_pan(handle);
    if (dir == 0) {
        if (delta < 0) delta += 360;
        dir = 1;
        if (std::abs(delta) > 180) {
            delta -= 360;
            dir = -dir;
        }
    } else if (dir > 0) {
        if (delta < 0) delta += 360;
    } else {
        if (delta > 0) delta -= 360;
    }
    if (mode == 4) {
        time = time * std::abs(delta) / 180;
    }
    if (time == 0) {
        remove_effect_by_mask(h, kEffectAutoPan);
        if (delta != 0) {
            set_sound_vol_pan(handle, kKeepVolume, pan);
        }
        tick_unlock();
        return;
    }
    if (delta == 0) {
        remove_effect_by_mask(h, kEffectAutoPan);
        tick_unlock();
        return;
    }
    bool is_new = false;
    u32 flags;
    Effect* e = find_effect(h, kEffectAutoPan);
    if (e == nullptr) {
        e = alloc_effect();
        if (e == nullptr) {
            set_sound_vol_pan(handle, kKeepVolume, pan);
            tick_unlock();
            return;
        }
        is_new = true;
        flags = e->flags | kEffectAutoPan;
        e->callback = auto_pan_effect;
        e->flags = flags;
    } else {
        flags = e->flags | 0x80000000u;   // being changed
        e->flags = flags;
        if (mode == 3) {
            s32 left = pan - e->_20;
            if (dir > 0) {
                if (left < 0) left += 360;
            } else if (dir < 0) {
                if (left > 0) left -= 360;
            }
            if (left == 0) {
                remove_effect_by_mask(h, kEffectAutoPan);
                set_sound_vol_pan(handle, kKeepVolume, pan);
                tick_unlock();
                return;
            }
            time = std::abs(delta * time / left);
            if (time <= 0) time = 1;
        }
    }
    if (std::abs(delta) < time) {
        // slower than a degree per tick: one degree every _1c ticks
        s32 ticks = std::abs(time / delta);
        e->_04 = ticks;
        e->_08 = 1;
        e->_1c = ticks;
        e->_18 = delta < 0 ? -1 : 1;
    } else {
        e->_04 = 0;
        e->_18 = (delta << 5) / time;
        e->_08 = 0;
    }
    e->_20 = pan;
    if (is_new) {
        add_effect(h, e);
    } else {
        e->flags = flags & 0x7fffffffu;
    }
    tick_unlock();
}

// @gow1 003d5ac0 @gow2 0043fd90
s32 set_user_data(u32 index, u32 value) {
    if (index > 15) return -1;
    g_user_data[index] = value;
    return 1;
}

// @gow1 003d5ae8 @gow2 0043fdb8
u32 get_user_data(u32 index) {
    if (index > 15) return 0;
    return g_user_data[index];
}

// @gow1 003d5b10 @gow2 0043fde0
f32 get_time_scale() {
    return g_531a20;
}

// @gow1 003d5b20 @gow2 0043fdf0
u32 get_time_scale_flags() {
    return g_531a24;
}

// @gow1 003d5b30 @gow2 0043fe00
s32 is_sound_system_started() {
    return g_system_state != -1 ? 1 : 0;
}

// @gow1 003d5b50 @gow2 0043fe20
u32 get_core_version() {
    return 0x102;
}

// @gow1 003d5b58 @gow2 0043fe28
s32 stop_sound_system() {
    if (g_system_state == -1) return -2;
    print("SCREAM: Stopping sound system...\n");
    unload_all_banks();
    unload_all_midi();
    synth_remove_callbacks();
    sound_tick_shutdown();
    kill_all_voices();
    set_group_volume(0x20, 0);
    bank_shutdown();
    g_system_state = -1;
    synth_shutdown();
    print("SCREAM: Sound system stopped.\n");
    return 0;
}

// flags: bit 0 = g_531a1c off, bit 1 = quiet (no banner, print() silent), bit 5 = g_812398 off; the rest go
// to the synthesizer.
// @gow1 003d5c00 @gow2 0043fed0
s32 start_sound_system(u32 flags, s32 tick_priority, s32 synth_arg, s32 lfo_interval) {
    if (g_system_state != -1) return -1;
    g_8126a4 = 0;
    g_8126a8 = 0;
    set_tick(0);
    g_tick_thread_priority = tick_priority;
    g_531a1c = (flags & 1) ? 0 : 1;
    g_812398 = (flags & 0x20) ? 0 : 1;
    g_531e44 = lfo_interval;
    synth_start(flags, synth_arg, tick_priority);
    init_banks();
    init_voices();
    init_handler_system();
    reset_group_duckers();
    init_audio_output();
    g_system_state = 1;
    g_version = get_core_version();
    synth_install_callbacks();
    set_playback_mode(0x8002);
    for (s32 group = 0; group < 31; ++group) {   // group 31 is left as it was
        set_group_volume(group, 0x400);
    }
    set_group_volume(0x20, 0x400);
    if (flags & 2) {
        g_quiet = 1;
    } else {
        print_banner();
        g_quiet = 0;
    }
    return 0;
}

// @gow1 003d5e00 @gow2 004400d0
void retune_voices() {
    tick_lock();
    for (Handler* h = g_active_head; h != nullptr; h = h->next_active) {
        u32 kind = handle_kind(h->handle);
        if (kind == kHandlerVagStream) {
            for (s32 v = next_voice(h, 0); v != -1; v = next_voice(h, v + 1)) {
                if (h->flags & 2) continue;
                f32 scale = powf(2.0f, f32(s16(h->pitch_mod)) / 1536.0f);
                Voice* voice = &g_voices[v];
                scale = scale * voice->base_pitch();
                voice->_48 = 0;
                synth_set_voice_pitch(u32(v), s32(scale * 4096.0f));
            }
        } else if (kind == kHandlerBlock) {
            auto* sh = static_cast<SoundHandler*>(h);
            for (s32 v = next_voice(h, 0); v != -1; v = next_voice(h, v + 1)) {
                Voice* voice = &g_voices[v];
                if (voice->state != kVoicePlaying) continue;
                if (voice->owner->flags & 2) continue;
                if (voice->flags & 8) continue;
                s32 note;
                s32 fine;
                tone_pitch(voice->tone, s16(sh->pitch_bend), s16(h->pitch_mod), s8(sh->note), s8(sh->fine), &note,
                            &fine);
                const Tone* t = voice->tone;
                u16 pitch = tone_note_to_pitch(t->center_note, t->center_fine, u16(note), s16(fine));
                synth_set_voice_pitch(u32(v), pitch);
            }
        }
    }
    tick_unlock();
}

// @gow1 003d6048 @gow2 00440318
s32 set_time_scale_flags(u32 flags) {
    if (g_531a24 != flags) {
        g_531a24 = flags;
        if (g_531a20 != 1.0f) {
            retune_voices();
        }
    }
    return 0;
}

// @gow1 003d60a8 @gow2 00440378
s32 set_time_scale(f32 scale) {
    if (!(scale > 0.0f)) return -1;
    if ((g_531a24 & 2) == 0 || scale == g_531a20) {
        g_531a20 = scale;
        return 0;
    }
    g_531a20 = scale;
    retune_voices();
    return 0;
}

}  // namespace gowc::snd
