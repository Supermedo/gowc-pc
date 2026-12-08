// SuperMedo God of War Collection PC - GOW1 SCREAM: volume groups, duckers, playback mode and the
// volume/pan math (0x3d1e40..0x3d4348).
#include "gow1/scream/volume.h"

#include <cmath>
#include <cstring>

#include "gow1/scream/next_synth.h"
#include "gow1/scream/synth.h"

namespace gowc::snd {

namespace {

// 1 << n as the PS3's slw computes it (shift counts 32..63 give 0)
u32 group_bit(s32 n) {
    u32 s = u32(n) & 63;
    return s < 32 ? 1u << s : 0;
}

constexpr float kDegToRad = 0x1.1df458p-6f;     // 0x3c8efa2c, a little under pi/180
constexpr float kPi = 0x1.921fb6p+1f;           // 0x40490fdb
constexpr float kAlmostOne = 0x1.ffffdep-1f;    // 0x3f7fffef
constexpr float kInvSqrt2 = 0x1.69fbe8p-1f;     // 0x3f34fdf4 = 0.707

// The angle (degrees, 0..360) a pan comes out at once the sound's spread is applied: the spread folds the
// pan towards the front/back axis (it is scaled by |cos spread| around 0 or 180), and a spread between 90
// and 270 turns the sound around. Inlined three times in compute_output_gains.
float spread_pan_angle(float pan, float spread) {
    while (spread > 360.0f) spread -= 360.0f;
    while (spread < 0.0f) spread += 360.0f;
    float base = (spread > 90.0f && spread < 270.0f) ? 180.0f : 0.0f;
    float x = spread * kAlmostOne;
    x = x * kPi;
    x = x / 180.0f;
    float c = std::fabs(std::cos(x));
    float a = pan;
    if (a > 270.0f) a = a - 360.0f;
    if (a >= 90.0f) {
        a = std::fmaf(c, a - 180.0f, 180.0f);   // fmadds
    } else {
        a = a * c;
    }
    a = a + base;
    if (a < 0.0f) {
        do {
            a += 360.0f;
        } while (a < 0.0f);
    } else {
        while (a > 360.0f) a -= 360.0f;
    }
    return a;
}

// kModeCurve / STEREOHP: pulls the angle towards the speaker directions 90 * n (a quadratic ease per quadrant).
// Inlined twice in compute_output_gains.
float curve_angle(float a) {
    float t;
    float x;
    if (a < 90.0f) {
        t = (90.0f - a) / 90.0f;
        t = t * t;
        x = 1.0f - t;
        return x * 90.0f;
    }
    if (a < 180.0f) {
        t = (180.0f - a) / 90.0f;
        t = t * t;
        x = 1.0f - t;
        return std::fmaf(x, 90.0f, 90.0f);
    }
    if (a < 270.0f) {
        t = (270.0f - a) / 90.0f;
        t = t * t;
        x = 1.0f - t;
        return std::fmaf(x, 90.0f, 180.0f);
    }
    t = (360.0f - a) / 90.0f;
    t = t * t;
    x = 1.0f - t;
    return std::fmaf(x, 90.0f, 270.0f);
}

}  // namespace

// @gow1 003d1e40 @gow2 0043c110
s32 sound_vol_group(const SFXBlock* block, s16 index) {
    if (block == nullptr) return -1;
    if (block->_14 <= index) return -1;   // a negative index is not caught
    return block->sounds[index].vol_group;
}

// @gow1 003d1e90 @gow2 0043c160
void reset_group_duckers() {
    for (s32 i = 0; i < 32; i++) {
        g_group_duckers[i].source = -1;
    }
    // only groups 0..30 are reset; group 31's attenuation stays as it is
    for (s32 i = 0; i < 31; i++) {
        g_group_atten[i] = 0x10000;
    }
}

// @gow1 003d1ed8 @gow2 0043c1a8
s32 get_group_volume(s32 group) {
    if (group == 32) return g_master_volume;
    return g_group_volume[group];
}

// @gow1 003d1f08 @gow2 0043c1d8
s32 get_playback_mode() {
    return g_playback_mode;
}

// @gow1 003d1f18 @gow2 0043c1e8
s16 get_volume_curve() {
    return g_volume_curve;
}

// @gow1 003d1f28 @gow2 0043c1f8
void compute_volume_pan(s32 vol, s32 pan_a, s32 vol2, s32 pan_b, s32 pan_c, be<s32>* out, u32 flags) {
    // out[0] = volume (0..0x7ffe), out[1] = pan in degrees (or pan_b as it is when <= -20000)
    if (g_812398 != 0) {
        vol = vol * vol / 127;
        vol2 = vol2 * vol2 / 127;
    } else {
        if (flags & 1) vol = vol * vol / 127;
        if (flags & 2) vol2 = vol2 * vol2 / 127;
    }
    out[0] = vol * (vol2 * 258) / 127;
    if (out[0] > 0x7ffe) out[0] = 0x7ffe;
    if (pan_b <= -20000) {
        out[1] = pan_b;
        return;
    }
    out[1] = pan_b + pan_a + pan_c;
    while (out[1] > 359) out[1] = out[1] - 360;
    while (out[1] < 0) out[1] = out[1] + 360;
}

// @gow1 003d20a0 @gow2 0043c370
void pan_to_lr(s32 vol, s32 pan, be<s16>* lr) {
    vol = vol * 258;
    s32 mode = g_playback_mode;
    if (mode & kModeMono) {
        lr[1] = s16(vol);
        lr[0] = s16(vol);
        return;
    }
    while (pan > 359) pan -= 360;
    while (pan < 0) pan += 360;
    s32 idx = (pan > 269) ? pan - 270 : pan + 90;
    s32 left, right;
    if (idx > 179) {
        // behind the listener: the table's two channels swap
        const be<s16>* e = &g_pan_table2[(idx - 180) * 2];
        right = vol * e[0] / 16383;
        left = vol * e[1] / 16383;
        if (mode & 0x8008) {
            // phase-invert one channel; the previous output's signs say which, so it stays continuous
            if (lr[0] < 0) {
                if (lr[1] >= 0 || right <= left) {
                    left = -left;
                } else {
                    right = -right;
                }
            } else if (lr[1] < 0 || right < left) {
                right = -right;
            } else {
                left = -left;
            }
        }
    } else {
        const be<s16>* e = &g_pan_table2[idx * 2];
        left = vol * e[0] / 16383;
        right = vol * e[1] / 16383;
        // in front (whatever the mode): keep the sign the previous output had
        s32 old_l = lr[0];
        s32 old_r = lr[1];
        if ((old_l < 0) != (old_r < 0)) {
            s32 abs_l = old_l < 0 ? -old_l : old_l;
            s32 abs_r = old_r < 0 ? -old_r : old_r;
            s32 sign = (abs_l > abs_r) ? old_l / abs_l : old_r / abs_r;
            right = right * sign;
            left = left * sign;
        } else if (old_l < 0) {
            left = -left;
            right = -right;
        }
    }
    lr[1] = s16(right);
    lr[0] = s16(left);
}

// @gow1 003d2378 @gow2 0043c648
s16 group_scaled_volume(s16 vol, s32 group) {
    if (group > 30) return vol;
    s32 v = (vol == 0x7fff) ? 0x7ffe : vol;
    s32 atten = g_group_atten[group];
    if (g_volume_curve == 2) {
        // linear: v * volume/1024 * atten/65536 in one 32-bit product, which wraps at full volume
        // (0x400 * 0x10000 = 1 << 26) on the PS3 too
        u32 p = u32(atten) * (u32(v) * u32(s32(g_group_volume[group])));
        return s16(p >> 26);
    }
    s32 gv = g_group_volume[group];
    u32 a = u32(atten);
    if (u32(atten - 1) <= 0xfffe) a = (u32(atten) * u32(atten)) >> 16;   // squared below 1.0
    s32 g2 = gv * gv / 1024;
    s32 x = s32((a * u32(g2)) >> 16);
    return s16(v * x / 1024);
}

// @gow1 003d2450 @gow2 0043c720
s16 midi_pan_to_degrees(s32 pan) {
    s16 deg = s16(pan * 90 / 64 + 270);
    if (pan > 63) deg = s16((pan * 90 - 5760) / 63);
    return deg;
}

// @gow1 003d24a0 @gow2 0043c770
void set_group_ducker(u32 group, const GroupDucker* params) {
    if (group > 31) return;
    GroupDucker* d = &g_group_duckers[group];
    if (params == nullptr) {
        d->source = -1;
        return;
    }
    s32 attack_time = params->attack;
    s32 target = params->target;
    *d = *params;
    // times are 16.16 seconds at 30 ticks a second; the steps move 1.0 - target in that many ticks
    s32 ticks = (attack_time * 30) >> 16;
    if (ticks == 0) ticks = 1;
    d->attack = (0x10000 - target) / ticks;
    if (d->attack == 0) d->attack = 1;
    ticks = (d->release * 30) >> 16;
    if (ticks == 0) ticks = 1;
    d->release = (0x10000 - target) / ticks;
    if (d->release == 0) d->release = 1;
    d->current = 0x10000;
}

// @gow1 003d2600 @gow2 0043c8d0
float group_gain(s32 group) {
    float atten, vol;
    if (group == 32) {
        atten = 1.0f;
        vol = float(s32(g_master_volume));
    } else {
        atten = float(s32(g_group_atten[group])) * (1.0f / 65536.0f);
        vol = float(s32(g_group_volume[group]));
    }
    if (g_volume_curve == 2) {
        float g = atten * vol;
        return g * (1.0f / 1024.0f);
    }
    float v2 = vol * vol;
    float a2 = atten * atten;
    v2 = v2 * (1.0f / 1024.0f);
    a2 = a2 * v2;
    return a2 * (1.0f / 1024.0f);
}

// @gow1 003d26c0 @gow2 0043c990
void apply_playback_mode() {
    if ((g_playback_mode & kModeTablePan) || (g_playback_mode & kModeMono)) {
        synth_set_speaker_mode(0);
        return;
    }
    s32 count = nsynth::layout_count();
    if (u32(count - 1) > 15) return;
    bep<nsynth::LayoutNode> outs[16];
    nsynth::get_layouts(outs);
    // the PS3 leaves the name unset when no output mode bit is set (it then matches nothing)
    char name[12] = {};
    s32 mode = g_playback_mode;
    if (mode & kModeStereo) {
        std::strcpy(name, "STEREO");
        synth_set_speaker_mode(0);
    } else if (mode & kModeStereoHP) {
        std::strcpy(name, "STEREOHP");
        synth_set_speaker_mode(0);
    } else if (mode & kModeDpl2) {
        std::strcpy(name, "DPL2");
        synth_set_speaker_mode(0);
    } else if (mode & kMode51) {
        if ((mode & kModeLcr) == 0) {
            std::strcpy(name, "D5.1");
        } else if (mode & 0x800) {
            std::strcpy(name, "D5LCR75");
        } else if (mode & 0x1000) {
            std::strcpy(name, "D5LCR50");
        } else if ((mode & 0x2000) == 0) {
            std::strcpy(name, "D5.1PC");
        } else {
            std::strcpy(name, "D5LCR25");
        }
        synth_set_speaker_mode(1);
    } else if (mode & kMode71) {
        if ((mode & kModeLcr) == 0) {
            std::strcpy(name, "D7.1");
        } else if (mode & 0x800) {
            std::strcpy(name, "D7LCR75");
        } else if (mode & 0x1000) {
            std::strcpy(name, "D7LCR50");
        } else if ((mode & 0x2000) == 0) {
            std::strcpy(name, "D7.1PC");
        } else {
            std::strcpy(name, "D7LCR25");
        }
        synth_set_speaker_mode(2);
    }
    s32 found = 0;   // the last output with that name, else the first
    for (s32 i = 0; i < count; i++) {
        if (std::strcmp(outs[i]->layout->name, name) == 0) found = i;
    }
    nsynth::select_layout(outs[found]);
}

// @gow1 003d2b00 @gow2 0043cdd0
void set_playback_mode(s32 mode) {
    g_playback_mode = mode;
    apply_playback_mode();
}

// @gow1 003d2b10 @gow2 0043cde0
void init_audio_output() {
    if (nsynth::layout_count() == 0) {
        nsynth::init_layouts();
        if (nsynth::layout_count() == 0) {
            report_error(0x8b, 0, 0, 0, 0);
            return;
        }
    }
    apply_playback_mode();
}

// @gow1 003d2b90 @gow2 0043ce60
s32 handle_vol_group(u32 handle) {
    Handler* h = get_handler(handle);
    if (h == nullptr) return -1;
    return h->vol_group;
}

// @gow1 003d2bd0 @gow2 0043cea0
void compute_output_gains(const be<s32>* vol_pan, float vol, float dry, float wet, float pan_offset, float spread,
                          s32 group, s16 flags, be<f32>* gains) {
    // vol_pan: the voice's volume/pan pair (compute_volume_pan); gains: the voice's 8 output gains, whose
    // previous values decide the phase in the DPL2 modes. group is not read.
    (void)group;
    s32 pan = vol_pan[1];
    if (pan > -20000) {
        if (pan_offset > -20000.0f) {
            s32 p = s32(pan_offset + float(pan));
            while (p < 0) p += 360;
            pan = p % 360;
        } else {
            pan = s32(pan_offset);
        }
    }
    s32 mode = g_playback_mode;

    if (mode & kModeTablePan) {
        // plain table panning: left/right only
        if (mode & kModeMono) {
            if (pan == -20005) {
                gains[0] = 0.0f;
                gains[1] = 0.0f;
            } else {
                gains[0] = vol;
                gains[1] = vol;
            }
            return;
        }
        s32 idx;   // pan + 90 (mod 360): 0..179 front, 180..359 behind
        switch (pan) {
        case -20007: idx = 240; break;
        case -20006: idx = 300; break;
        case -20005:
            gains[1] = 0.0f;
            gains[0] = 0.0f;
            return;
        case -20004: idx = 90; break;
        case -20003: idx = 330; break;
        case -20002: idx = 210; break;
        case -20001: idx = 180; break;
        case -20000: idx = 0; break;
        default: {
            float a = spread_pan_angle(float(pan), spread);
            if (mode & kModeCurve) a = curve_angle(a);
            s32 deg = s32(a);
            idx = (deg > 269) ? deg - 270 : deg + 90;
            break;
        }
        }
        const be<s16>* table = g_pan_table;
        float l, r;
        if (idx > 179) {
            // behind: the table's channels swap
            const be<s16>* e = &table[(idx - 180) * 2];
            l = vol * (float(e[1]) / 16383.0f);
            r = (float(e[0]) / 16383.0f) * vol;
            if (mode & kModeDpl2) {
                if (gains[0] >= 0.0f) {
                    if (gains[1] >= 0.0f) {
                        if (r < l) {
                            r = -r;
                        } else {
                            l = -l;
                        }
                    } else {
                        r = -r;
                    }
                } else if (gains[1] >= 0.0f || r <= l) {
                    l = -l;
                } else {
                    r = -r;
                }
            }
        } else {
            const be<s16>* e = &table[idx * 2];
            r = vol * (float(e[1]) / 16383.0f);
            l = vol * (float(e[0]) / 16383.0f);
            if (mode & kModeDpl2) {
                // in front: keep the previous output's sign (the louder channel's when they differ)
                float old_l = gains[0];
                if (old_l < 0.0f) {
                    float old_r = gains[1];
                    if (old_r < 0.0f) {
                        l = -l;
                        r = -r;
                    } else if (old_r >= 0.0f) {
                        float s = (old_r >= -old_l) ? old_r / std::fabs(old_r) : old_l / -old_l;
                        r = r * s;
                        l = l * s;
                    }
                } else if (old_l >= 0.0f) {
                    float old_r = gains[1];
                    if (!(old_r >= 0.0f)) {
                        float s = (-old_r >= old_l) ? old_r / std::fabs(old_r) : old_l / old_l;
                        r = r * s;
                        l = l * s;
                    }
                }
            }
        }
        gains[1] = r;
        gains[0] = l;
        return;
    }

    if (mode & (kMode51 | kMode71)) {
        float v = vol * dry;
        if (v > 0.0f) {
            if (!(flags & 0x400)) {
                // positional
                if (pan > -20000) {
                    nsynth::panner_gains(gains, float(pan) * kDegToRad, spread * kDegToRad, 1.0f);
                } else if (pan >= -20007) {
                    nsynth::panner_gains(gains, float(pan), 1.0f, 1.0f);   // a fixed position, passed as is
                }
                // (other positions keep the previous gains)
                for (s32 i = 0; i < 8; i++) {
                    gains[i] = v * gains[i];
                }
            } else if (mode & kModeCenterLR) {
                float s = std::sqrt(v * 0.5f);
                gains[0] = s;
                gains[1] = s;
            } else {
                gains[4] = v;
            }
        }
        if (flags & 0x200) {
            gains[5] = v;
            return;
        }
        float w = vol * wet;
        if (pan == -20005 && w == 0.0f) {
            gains[5] = v;   // a silent sound with no wet level gets the dry level there
        } else {
            gains[5] = w;
        }
        return;
    }

    if (mode & (kModeStereo | kModeStereoHP)) {
        float a;
        switch (pan) {
        case -20007: a = 150.0f; break;
        case -20006: a = 210.0f; break;
        case -20005:
            gains[1] = 0.0f;
            gains[0] = 0.0f;
            return;
        case -20004: a = 0.0f; break;
        case -20003: a = 255.0f; break;
        case -20002: a = 105.0f; break;
        case -20001: a = 30.0f; break;
        case -20000: a = 330.0f; break;
        default:
            a = spread_pan_angle(float(pan), spread);
            if (mode & (kModeStereoHP | kModeCurve)) a = curve_angle(a);
            break;
        }
        if (pan == -20001 || pan == -20000) {
            nsynth::panner_gains(gains, float(pan), 0.0f, 1.0f);   // these two go to the panner as they are
        } else {
            nsynth::panner_gains(gains, a * kDegToRad, 0.0f, 1.0f);
        }
        float v = vol * dry;
        float l = gains[0];
        float r = gains[1];
        gains[1] = v * r;
        gains[0] = l * v;
        return;
    }

    if (mode & kModeDpl2) {
        float a;
        float rad = 0.0f;
        s32 front = -1;   // the fixed positions know it; -1: from the angle
        switch (pan) {
        case -20007: front = 1; a = 150.0f; rad = 0x1.4f1a58p+1f; break;
        case -20006: front = 0; a = 210.0f; rad = 0x1.d524e0p+1f; break;
        case -20005:
            gains[1] = 0.0f;
            gains[0] = 0.0f;
            return;
        case -20004: a = 0.0f; break;
        case -20003: front = 0; a = 255.0f; rad = 0x1.1cd664p+2f; break;
        case -20002: front = 1; a = 105.0f; rad = 0x1.d524e0p+0f; break;
        case -20001: front = 1; a = 30.0f; rad = 0x1.0c1512p-1f; break;
        case -20000: front = 0; a = 330.0f; rad = 0x1.709cfap+2f; break;
        default:
            a = spread_pan_angle(float(pan), spread);
            rad = a * kDegToRad;
            break;
        }
        float old_l = 0.0f;
        float old_r;
        if (pan == -20004) {
            old_r = gains[1];
            nsynth::panner_gains(gains, 0.0f, 0.0f, 1.0f);
        } else {
            old_l = gains[0];
            old_r = gains[1];
            nsynth::panner_gains(gains, rad, 0.0f, 1.0f);
        }
        float v = vol * dry;
        gains[1] = v * gains[1];
        gains[0] = v * gains[0];
        // phase: one channel of a rear source is inverted, picked from the previous output's signs
        if (pan != -20004) {
            if (front < 0 && a >= 30.0f) front = a < 180.0f;
            if (front > 0) {
                if (old_r < 0.0f) {
                    gains[1] = -gains[1];
                } else {
                    gains[0] = -gains[0];
                }
                return;
            }
            if (!(a >= 330.0f) && a >= 180.0f) {
                if (old_l < 0.0f) {
                    gains[0] = -gains[0];
                } else {
                    gains[1] = -gains[1];
                }
                return;
            }
            if (a >= 330.0f && old_l < 0.0f) {
                gains[0] = -gains[0];
                gains[1] = -gains[1];
                return;
            }
        }
        if (a >= 30.0f) return;
        if (old_r >= 0.0f) return;
        gains[0] = -gains[0];
        gains[1] = -gains[1];
        return;
    }

    // no output mode: centred mono on left and right
    if (pan == -20005) {
        gains[0] = 0.0f;
        gains[1] = 0.0f;
        return;
    }
    float g = vol * kInvSqrt2;
    gains[0] = g;
    gains[1] = g;
}

// @gow1 003d3a30 @gow2 0043dd00
s32 update_voice_volume(s32 voice, s32 reset) {
    be<f32> dry_off[8];
    for (s32 i = 0; i < 8; i++) dry_off[i] = 0.0f;
    be<f32> fx[8];
    for (s32 i = 0; i < 8; i++) fx[i] = 0.0f;
    tick_lock();
    Voice* v = &g_voices[voice];
    if (reset != 0) {
        for (s32 i = 0; i < 8; i++) v->gains[i] = 0.0f;
    }
    Handler* h = v->owner;
    float hvol;
    if (g_volume_curve == 2) {
        hvol = float(s16(h->vol)) * (1.0f / 1024.0f);
    } else {
        s32 hv = h->vol;
        hvol = float(hv * hv / 1024) * (1.0f / 1024.0f);
    }
    float level = float(s32(v->vol)) / 32766.0f;
    level = hvol * level;
    level = level * group_gain(32);
    s32 group = v->vol_group;
    if (group <= 30) level = level * group_gain(group);
    if (level > 0.0f) {
        Handler* o = v->owner;
        compute_output_gains(&v->vol, level * o->vol_scale, float(s16(o->_18)) * (1.0f / 1024.0f),
                             float(s16(o->_1a)) * (1.0f / 1024.0f), float(s16(o->pan)), float(s16(o->_1e)), group,
                             s16(u16(v->flags)), v->gains);
        if (v->flags & 0x10) {
            synth_set_voice_dry_gains(u32(voice), dry_off, 8);
        } else {
            synth_set_voice_dry_gains(u32(voice), v->gains, 8);
        }
        if (v->flags & 1) {
            Handler* o2 = v->owner;
            for (s32 i = 0; i < 8; i++) {
                float send = o2->fx_send;
                send = send * o2->fx_gains[i];
                fx[i] = level * send;
            }
        }
    } else {
        for (s32 i = 0; i < 8; i++) v->gains[i] = 0.0f;
        synth_set_voice_dry_gains(u32(voice), v->gains, 8);
    }
    synth_set_voice_fx_gains(u32(voice), fx, 8);
    tick_unlock();
    return 1;
}

// @gow1 003d3e18 @gow2 0043e0e8
void refresh_group_volumes(u32 mask) {
    tick_lock();
    for (s32 i = 0; i < kNumVoices; i++) {
        Voice* v = &g_voices[i];
        Handler* o = v->owner;
        if (o != nullptr && (o->flags & 2)) continue;
        if (v->state == kVoicePlaying || v->state == kVoiceStream) {
            if (group_bit(v->vol_group) & mask) update_voice_volume(i, 0);
        }
    }
    for (Handler* h = g_active_head; h != nullptr; h = h->next_active) {
        if (group_bit(h->vol_group) & mask) {
            HandlerType* t = g_handler_types[handle_kind(h->handle)];
            if (t != nullptr && t->volume_changed) t->volume_changed(h);
        }
    }
    tick_unlock();
}

// @gow1 003d3f80 @gow2 0043e250
void update_duckers() {
    // which groups are sounding
    u32 active = 0;
    tick_lock();
    for (s32 i = 0; i < kNumVoices; i++) {
        Voice* v = &g_voices[i];
        if (v->state == kVoicePlaying || v->state == kVoiceStream) {
            Handler* o = v->owner;
            if (o != nullptr && !(o->flags & 2)) active |= group_bit(v->vol_group);
        }
    }
    for (Handler* h = g_active_head; h != nullptr; h = h->next_active) {
        active |= group_bit(h->vol_group);
    }
    tick_unlock();

    s32 atten[31];
    for (s32 i = 0; i < 31; i++) atten[i] = 0x10000;
    for (s32 d = 0; d < 32; d++) {
        GroupDucker* k = &g_group_duckers[d];
        if (k->source == -1) continue;
        if (group_bit(k->source) & active) {
            // attack towards the target
            s32 target = k->target;
            if (target != k->current) {
                k->current = k->current - k->attack;
                if (k->current < target) k->current = target;
            }
        } else {
            // release back to 1.0
            s32 cur = k->current;
            if (cur == 0x10000) continue;
            k->current = cur + k->release;
            if (u32(s32(k->current)) > 0x10000u) k->current = 0x10000;
        }
        u32 mask = k->mask;
        if (mask == 0) continue;
        for (s32 g = 0; g < 31; g++) {
            if ((1u << g) & mask) {
                if (atten[g] > k->current) atten[g] = k->current;
            }
        }
    }
    u32 changed = 0;
    for (s32 g = 0; g < 31; g++) {
        if (g_group_atten[g] != atten[g]) {
            changed |= 1u << g;
            g_group_atten[g] = atten[g];
        }
    }
    if (changed != 0) refresh_group_volumes(changed);
}

// @gow1 003d4218 @gow2 0043e4e8
void set_volume_curve(s16 curve) {
    g_volume_curve = curve;
    refresh_group_volumes(0xffffffffu);
}

// @gow1 003d4230 @gow2 0043e500
void set_group_volume(s32 group, s32 vol) {
    if (vol > 0x400) {
        vol = 0x400;
    } else if (vol < 0) {
        vol = 0;
    }
    if (group == 31) {
        report_error(0x53, 0, 0, 0, 0);   // group 31 has no volume
        return;
    }
    if (group == 32) {
        g_master_volume = vol;
        refresh_group_volumes(0xffffffffu);
        return;
    }
    g_group_volume[group] = vol;
    if (g_sound_callbacks && g_sound_callbacks->group_volume) g_sound_callbacks->group_volume(group, vol);
    refresh_group_volumes(group_bit(group));
}

}  // namespace gowc::snd
