// SuperMedo God of War Collection PC - decompiled GOW1: the pad rumble player (see rumble.h).
#include "gow1/engine/rumble.h"

#include <cmath>

#include "gow1/core/trig.h"

extern "C" gowc::be<gowc::f32> g_0052b74c;   // the frame time (seconds)

namespace gowc::engine {

const RumbleEffect g_rumble_none = {   // @gow1 0052b6b0
    0.0f, 1.0f, 0.0f, 0.0f, kWaveOne,
    1.0f, 127.0f, 0.0f, 127.0f, kWaveSquare,
    1.0f, 1.0f, 0.5f, 1.0f,
    {{0x32, 0, 0.0f, 1.0f, 1}, {0, -1, 0.0f, 0.0f, 0}, {0, -1, 0.0f, 0.0f, 0}, {0, -1, 0.0f, 0.0f, 0}},
};

// @gow1 001c0058 @gow1 001c002c
void rumble_player_construct(RumblePlayer* p, void* pad) {
    p->params[3] = 0.0f;
    p->pad = static_cast<u8*>(pad);
    p->effect = &g_rumble_none;
    p->state = kRumbleOff;
    p->params[0] = 0.0f;
    p->params[1] = 0.0f;
    p->params[2] = 0.0f;
}

// @gow1 001c0084
void rumble_player_start(RumblePlayer* p, const RumbleEffect* e) {
    p->effect = e;
    p->time = 0.0f;
    p->phase1 = f32(e->phase1);
    p->phase2 = f32(e->phase2);
    p->held = 1;
    p->state = kRumbleAttack;
}

// @gow1 001c00b0
void rumble_player_set_param(RumblePlayer* p, f32 value, s32 index) { p->params[index] = value; }

// @gow1 001c00c8  the sustain ends (release follows)
void rumble_player_release(RumblePlayer* p) { p->held = 0; }

// @gow1 001c00d4
f32 rumble_wave(u32 shape, f32 phase) {
    switch (shape) {
    case kWaveOne:
        return 1.0f;
    case kWaveSine: {
        const f32 a = phase * 3.14159f;
        return math::sin_cos(a + a, 0);
    }
    case kWaveSquare:
        return phase < 0.5f ? 1.0f : 0.0f;
    case kWaveTriangle:
        return phase < 0.5f ? phase : 1.0f - phase;
    case kWaveRamp:
        return phase;
    case kWaveRampDown:
        return 1.0f - phase;
    default:
        return 0.0f;
    }
}

namespace {
// the phase moves on by rate * dt and wraps into [0, 1)
f32 advance_phase(be<f32>& phase, f32 rate) {
    f32 v = std::fmaf(rate, f32(g_0052b74c), f32(phase));
    phase = v;
    if (v >= 1.0f) {
        do v -= 1.0f;
        while (v >= 1.0f);
        phase = v;
    }
    if (v < 0.0f) {
        do v += 1.0f;
        while (v < 0.0f);
        phase = v;
    }
    return v;
}
}  // namespace

// @gow1 001c01a8  the envelope moves on; both motors get this frame's request
void rumble_player_update(RumblePlayer* p) {
    if (s32(p->state) == kRumbleOff) return;
    const RumbleEffect* e = p->effect.get();
    const f32 t = f32(p->time) + f32(g_0052b74c);
    f32 rate1 = e->rate1, amp1 = e->amplitude1, off1 = e->offset1;
    f32 rate2 = e->rate2, off2 = e->offset2;
    const u32 wave1 = e->wave1, wave2 = e->wave2;
    const f32 attack = e->attack, decay = e->decay, sustain = e->sustain, release = e->release;
    p->time = t;

    f32 env = 0.0f;
    switch (s32(p->state)) {
    case kRumbleAttack:
        if (t < attack) {
            env = t / attack;
            break;
        }
        p->state = kRumbleDecay;
        [[fallthrough]];
    case kRumbleDecay:
        if (decay + attack > t) {
            env = std::fmaf(sustain - 1.0f, (t - attack) / decay, 1.0f);
        } else {
            p->state = kRumbleSustain;
            env = 0.0f;
        }
        break;
    case kRumbleSustain:
        if (p->held) {
            p->time = decay + attack;
            env = sustain;
            break;
        }
        p->state = kRumbleRelease;
        [[fallthrough]];
    case kRumbleRelease: {
        const f32 end_decay = decay + attack;
        if (end_decay + release > t) {
            env = std::fmaf(0.0f - sustain, (t - end_decay) / release, sustain);
        } else {
            p->state = kRumbleOff;
            env = 0.0f;
        }
        break;
    }
    default:
        env = 0.0f;
        break;
    }

    f32 level2 = env * f32(e->level2);
    for (const RumbleModifier& m : e->mods) {
        if (s32(m.param) < 0) continue;
        f32 mul = 0.0f, add = 0.0f;
        if (s32(p->state) != kRumbleOff) {
            const f32 v = (f32(p->params[s32(m.param)]) + f32(m.add)) * f32(m.mul);
            mul = 1.0f;
            add = v;
            if (u32(m.replace) != 0) {
                mul = v;
                add = 0.0f;
            }
        }
        const u32 bits = m.targets;
        if (bits & 0x01) rate1 = std::fmaf(mul, rate1, add);
        if (bits & 0x02) amp1 = std::fmaf(mul, amp1, add);
        if (bits & 0x04) off1 = std::fmaf(off1, mul, add);
        if (bits & 0x08) rate2 = std::fmaf(mul, rate2, add);
        if (bits & 0x10) level2 = std::fmaf(mul, level2, add);
        if (bits & 0x20) off2 = std::fmaf(mul, off2, add);
    }

    const f32 ph1 = advance_phase(p->phase1, rate1);
    const f32 small = std::fmaf(amp1, rumble_wave(wave1, ph1), off1);
    pad_set_actuator(p->pad.get(), 0x14, u32(u64(s64(small)) & 0xff));   // (fctidz: 64-bit truncation)
    const f32 ph2 = advance_phase(p->phase2, rate2);
    u8* pad = p->pad.get();
    const f32 large = std::fmaf(rumble_wave(wave2, ph2), level2, off2);
    pad_set_actuator(pad, 0x15, u32(s32(large)) & 0xff);
}

// pad_set_actuator 0x1c05c8 (GOW2 0x2b503c) moved to src/engine/engine/pad_actuator.cpp

}  // namespace gowc::engine
