// SuperMedo God of War Collection PC - decompiled GOW2: the force-feedback manager (0x5786c4) and the class-4
// handle that runs it every frame (spawned by 0xc9ec8). Four channels follow the requests in the game's state block
// (SMPD's mirrored state, 0x7eefc0 -> +0x514 + i*0x20: {id, name +4, .., strength +0x1c}); a request names an effect that is either a
// sound-driven one (kind 0, a slot at +0x124) or a rumble player (kind 1, 0x34 bytes at +0x20). The five players'
// motor levels (the largest of each) go to the pad.
#include <bit>
#include <cmath>
#include "gow1/core/trig.h"
#include "gow1/engine/object.h"
#include "gow1/engine/rumble.h"
#include "gow1/mem/heap.h"
#include "gow1/scream/plugin.h"
#include "gow1/sound/sound_init.h"

extern "C" {
extern gowc::u8 g_005786c4[0x140];        // the manager

extern gowc::be<gowc::u32> g_0054ecf8[3]; // +0 rumble on, +4 the sound strength scale, +8 the rumble one (f32)
extern gowc::u8 g_00822544[];   // (no size: at 0x82253c + 8, not 16-byte aligned) the two pads (src/gow2/boot/data_static_init.cpp)
extern gowc::be<gowc::f32> g_0056baec;    // the frame's step in seconds
}

namespace gowc::engine {
void* find_named2(const char* name, u8* level);    // 0x23301c (named_find.cpp)
}

namespace gowc::render {
u32 effect_find2(const char* name, engine::ObjClass* level);   // 0x278508 (src/gow2/render/effects.cpp)
}

namespace gowc::game {

bool cam_shake_frame2(u8* slot, engine::Mat4* out, f32 k);   // 0x57f44 (follow_cam2.cpp)
void cam_shake_add2(const engine::Mat4* m);                    // 0x58c60 (follow_cam2.cpp)
void cam_shake_start2(u8* slot, u32 def);                      // 0x56784 (follow_cam2.cpp)

namespace {
u32 w32(u32 a, u32 off) { return *ptr<be<u32>>(a + off); }
void set32(u32 a, u32 off, u32 v) { *ptr<be<u32>>(a + off) = v; }
f32 scale(u32 i) { return std::bit_cast<f32>(u32(g_0054ecf8[i])); }
u32 fn_addr(void (*f)(u8*)) { return static_cast<u32>(reinterpret_cast<uintptr_t>(f)); }

// @gow2 002b4aa0  GOW1 rumble_player_release 0x1c00c8: the sustain ends
void rumble_player_release2(u32 player) { *ptr<u8>(player + 0x20) = 0; }

// the sound side's channel stopped
void stop_sound(u32 ch) { snd::plugin_call5(0x534d5044, 0xc, u32(s32(w32(ch, 0))), 0, 0, 0, 0); }
}  // namespace

// GOW2's rumble player (0x34 bytes; GOW1 RumblePlayer without the pad word): +0 the effect, +4 the time, +8 / +0xc
// the two phases, +0x10 four parameters, +0x20 held, +0x24 the time left (< 0: unlimited), +0x28 / +0x2c the small /
// large motor levels, +0x30 the envelope state (GOW1 kRumble*). The effect is GOW1's RumbleEffect moved by 0xc (+8 its
// duration, rates +0xc / +0x20, wave bytes +0x1c / +0x30, envelope +0x34..+0x40) with its modifiers behind a
// self-relative word at +0x44 (offset << 12 | count; 0xc bytes each: add, mul, targets, replace, param)
namespace {
f32 rf(u32 a, u32 off) { return *ptr<be<f32>>(a + off); }
void set_rf(u32 a, u32 off, f32 v) { *ptr<be<f32>>(a + off) = v; }

// @gow2 002b4aac  (GOW1 rumble_wave 0x1c00d4) the wave `shape` (kWave*) at `phase`
f32 rumble_wave2(u32 shape, f32 phase) {
    switch (shape) {
    case 1: return 1.0f;
    case 2: {
        const f32 a = phase * 3.14159274f;
        return math::sin_cos(a + a, 0);
    }
    case 3: return phase < 0.5f ? 1.0f : 0.0f;
    case 4: return phase < 0.5f ? phase : 1.0f - phase;
    case 5: return phase;
    case 6: return 1.0f - phase;
    default: return 0.0f;
    }
}

// the phase at `off` moved on by rate * dt, wrapped into [0, 1)
f32 advance_phase2(u32 p, u32 off, f32 rate) {
    f32 v = std::fmaf(rate, f32(g_0056baec), rf(p, off));
    set_rf(p, off, v);
    if (v >= 1.0f) {
        do v -= 1.0f;
        while (v >= 1.0f);
        set_rf(p, off, v);
    }
    if (v < 0.0f) {
        do v += 1.0f;
        while (v < 0.0f);
        set_rf(p, off, v);
    }
    return v;
}
}  // namespace

// @gow2 002b4a58  (GOW1 rumble_player_start 0x1c0084) effect `e` started: attack, held, its phases and duration
void rumble_player_start2(u32 p, u32 e) {
    set32(p, 0, e);
    set32(p, 4, 0);
    set_rf(p, 8, rf(e, 0x14));
    set_rf(p, 0xc, rf(e, 0x28));
    *ptr<u8>(p + 0x20) = 1;
    set32(p, 0x30, 1);
    set_rf(p, 0x24, rf(e, 8));
}

// @gow2 002b4a8c  (GOW1 rumble_player_set_param 0x1c00b0)
void rumble_player_set_param2(u32 p, f32 v, u32 index) { set_rf(p, 0x10 + index * 4, v); }

// @gow2 002b4b80 @gow2 002b4ebc (its second part: the envelope states)  (GOW1 rumble_player_update 0x1c01a8) the duration counts down (its end lets go), the envelope
// moves on and the two motor levels are kept in the player (+0x28 / +0x2c) instead of going to the pad
void rumble_player_update2(u32 p) {
    s32 state = s32(w32(p, 0x30));
    if (state == 0) return;
    const f32 dt = f32(g_0056baec);
    if (rf(p, 0x24) >= 0.0f) {
        const f32 left = rf(p, 0x24) - dt;
        set_rf(p, 0x24, left);
        if (left < 0.0f) rumble_player_release2(p);
        state = s32(w32(p, 0x30));
    }
    const f32 t = rf(p, 4) + dt;
    set_rf(p, 4, t);
    const u32 e = w32(p, 0);
    const f32 attack = rf(e, 0x34), decay = rf(e, 0x38), sustain = rf(e, 0x3c), release = rf(e, 0x40);
    f32 env = 0.0f;
    switch (state) {
    case 1:
        if (t < attack) {
            env = t / attack;
            break;
        }
        set32(p, 0x30, 2);
        [[fallthrough]];
    case 2:
        if (attack + decay > t) {
            env = std::fmaf(sustain - 1.0f, (t - attack) / decay, 1.0f);
        } else {
            set32(p, 0x30, 3);
            env = 0.0f;
        }
        break;
    case 3:
        if (*ptr<u8>(p + 0x20)) {
            set_rf(p, 4, attack + decay);
            env = sustain;
            break;
        }
        set32(p, 0x30, 4);
        [[fallthrough]];
    case 4: {
        const f32 end_decay = attack + decay;
        if (end_decay + release > t) {
            env = std::fmaf(0.0f - sustain, (t - end_decay) / release, sustain);
        } else {
            set32(p, 0x30, 0);
            env = 0.0f;
        }
        break;
    }
    default:
        break;
    }
    f32 rate1 = rf(e, 0xc), amp1 = rf(e, 0x10), off1 = rf(e, 0x18);
    f32 rate2 = rf(e, 0x20), level2 = env * rf(e, 0x24), off2 = rf(e, 0x2c);
    const u32 mw = w32(e, 0x44);
    const u32 count = mw & 0xfff;
    const u32 mods = mw ? u32(s32(mw) >> 12) + e + 0x44 : 0u;   // (self-relative, wraps at 32 bits)
    for (u32 i = 0; i < count; ++i) {
        const u32 m = mods + i * 0xc;
        const s32 param = s8(*ptr<u8>(m + 0xa));
        if (param < 0) continue;
        f32 mul = 0.0f, add = 0.0f;
        if (w32(p, 0x30) != 0) {
            const f32 v = (rf(p, 0x10 + u32(param) * 4) + rf(m, 0)) * rf(m, 4);
            mul = 1.0f;
            add = v;
            if (*ptr<u8>(m + 9)) {
                mul = v;
                add = 0.0f;
            }
        }
        const u32 bits = *ptr<u8>(m + 8);
        if (bits & 0x01) rate1 = std::fmaf(mul, rate1, add);
        if (bits & 0x02) amp1 = std::fmaf(mul, amp1, add);
        if (bits & 0x04) off1 = std::fmaf(mul, off1, add);
        if (bits & 0x08) rate2 = std::fmaf(mul, rate2, add);
        if (bits & 0x10) level2 = std::fmaf(mul, level2, add);
        if (bits & 0x20) off2 = std::fmaf(mul, off2, add);
    }
    const f32 ph1 = advance_phase2(p, 8, rate1);
    const f32 small = std::fmaf(rumble_wave2(*ptr<u8>(e + 0x1c), ph1), amp1, off1);
    set32(p, 0x28, u32(u64(s64(small))));   // (fctidz; the low word)
    const f32 ph2 = advance_phase2(p, 0xc, rate2);
    const f32 large = std::fmaf(rumble_wave2(*ptr<u8>(e + 0x30), ph2), level2, off2);
    set32(p, 0x2c, u32(s32(large)) & 0xff);
}

// @gow2 000c9de0  move event 11: the effect `def` played on the manager's fifth player (0x5787b4) at strength 100
void rumble_play_effect2(u8* def) {
    if (!def) return;
    const u32 player = addr_of(g_005786c4) + 0xf0;
    rumble_player_start2(player, addr_of(def));
    rumble_player_set_param2(player, 100.0f, 0);
}

// @gow2 000c9cec @gow2 000c9cc4  the four channels cleared
void rumble_manager_construct2(u8*) {
    const u32 m = addr_of(g_005786c4);
    for (u32 i = 0; i < 4; ++i) {
        set32(m + i * 8, 4, 0);
        set32(m + i * 8, 0, 0);
    }
}

// @gow2 000ca0b4  each channel follows its request (the old effect stopped, the new one found and started), runs,
// and the players' largest motor levels go to the pad
void rumble_manager_frame2(u8*) {
    const u32 m = addr_of(g_005786c4);
    engine::Mat4 out;
    for (u32 i = 0; i < 4; ++i) {
        const u32 ch = m + i * 8;
        const u32 req = addr_of(sound::g_smpd_shared.state_ptr.get()) + 0x514 + i * 0x20;
        const u32 slot = m + 0x124 + i * 8;
        const u32 player = m + 0x20 + i * 0x34;
        if (w32(req, 0) != w32(ch, 0)) {
            if (w32(ch, 0) != 0) {
                const u32 kind = w32(w32(ch, 4), 4);
                if (kind == 0) *ptr<be<u32>>(slot) = 0;   // 0x567b0 (zero_word)
                else if (kind == 1) rumble_player_release2(player);
                set32(ch, 0, 0);
                set32(ch, 4, 0);
            }
            if (w32(req, 0) != 0) {
                const u32 d = render::effect_find2(ptr<const char>(req + 4), nullptr);
                if (!d) continue;
                if (*ptr<be<u16>>(d + 2) == 0) {
                    set32(ch, 4, d);
                    set32(ch, 0, w32(req, 0));
                    const u32 kind = w32(d, 4);
                    if (kind == 0) game::cam_shake_start2(ptr<u8>(slot), d);
                    else if (kind == 1) rumble_player_start2(player, d);
                }
                set32(ch, 0, w32(req, 0));
            }
        }
        if (w32(ch, 0) == 0) continue;
        const u32 kind = w32(w32(ch, 4), 4);
        const f32 strength = f32(f64(w32(req, 0x1c)));
        if (kind == 0) {
            if (game::cam_shake_frame2(ptr<u8>(slot), &out, strength * scale(1))) game::cam_shake_add2(&out);
            else stop_sound(ch);
        } else if (kind == 1) {
            rumble_player_set_param2(player, strength * scale(2), 0);
            if (w32(player, 0x30) == 0) stop_sound(ch);
        }
    }
    u32 small = 0, large = 0;
    for (u32 k = 0; k < 5; ++k) {
        const u32 player = m + 0x20 + k * 0x34;
        if (w32(player, 0x30) == 0) continue;
        rumble_player_update2(player);
        if (u32(g_0054ecf8[0]) == 0) continue;
        if (small < w32(player, 0x28)) small = w32(player, 0x28);
        if (large < w32(player, 0x2c)) large = w32(player, 0x2c);
    }
    engine::pad_set_actuator(g_00822544, 0x14, small & 0xff);
    engine::pad_set_actuator(g_00822544, 0x15, large & 0xff);
}

// @gow2 003a665c @gow2 003b6e58 @gow2 003b6310 @gow2 003b5ee8 @gow2 003b5d44 @gow2 003b50cc @gow2 003b5cfc @gow2 003b5ea0
// the handle's state freed (also SCR_GrapplePoint's and SCR_HermesBeam's release, same code)
void rumble_handle_release2(u8* o) {
    if (const u32 st = w32(addr_of(o), 0x50)) mem::free_checked(ptr<void>(st));
    set32(addr_of(o), 0x50, 0);
}
namespace {

// @gow2 003a66a4
void rumble_handle_run2(u8* o) { rumble_manager_frame2(ptr<u8>(w32(addr_of(o), 0x50))); }
}  // namespace

// @gow2 003a66b0  the handle's first run (GOW1 0x3555cc's shape): a 1-byte state made, the release set, and (when
// the object runs: active and its owner not off) the run set and done now unless delayed
void rumble_handle_first_run2(u8* o) {
    const u32 a = addr_of(o);
    if (!w32(a, 0x50)) {
        auto* st = static_cast<u8*>(mem::alloc(1));
        rumble_manager_construct2(st);
        set32(a, 0x50, addr_of(st));
    }
    set32(a, 0x48, fn_addr(rumble_handle_release2));
    if (!(*ptr<be<u16>>(a + 4) & 4)) return;
    if (const u32 owner = w32(a, 0x18); owner && (*ptr<be<u16>>(owner + 4) & 1)) return;
    set32(a, 0x3c, fn_addr(rumble_handle_run2));
    if (s16(*ptr<be<s16>>(a + 0x2a)) < 0) return;
    rumble_manager_frame2(ptr<u8>(w32(a, 0x50)));
}


namespace {
// @gow2 000c9e3c  the rumble effect named, else "FFB_Default". Checked against the asm.
u8* rumble_effect_find2(const char* name) {
    if (void* e = engine::find_named2(name, nullptr)) return static_cast<u8*>(e);
    return static_cast<u8*>(engine::find_named2("FFB_Default", nullptr));
}
}  // namespace

// @gow2 000c9e9c  the effect named (or the default) played on the manager's fifth player. Checked against the asm.
void rumble_named_play2(const char* name) { rumble_play_effect2(rumble_effect_find2(name)); }

// @gow2 000c9fd4  (GOW1 rumble_one_shot's shape) the fifth player held on the effect named while the manager's +0x120
// is clear (started at 100 and let go at once), updated, and its two motor levels (+0x2b / +0x2f's low bytes) sent
// to the pad; 1 while +0x120 is set. Checked against the asm.
u32 rumble_named_hold2(const char* name) {
    const u32 mgr = addr_of(g_005786c4);
    const u32 player = mgr + 0xf0;
    if (!w32(mgr, 0x120)) {
        u8* e = rumble_effect_find2(name);
        rumble_player_set_param2(player, 100.0f, 0);   // TOC 0x53b248
        rumble_player_start2(player, addr_of(e));
        rumble_player_release2(player);
    }
    rumble_player_update2(player);
    engine::pad_set_actuator(g_00822544, 0x14, *ptr<u8>(mgr + 0x11b));
    engine::pad_set_actuator(g_00822544, 0x15, *ptr<u8>(mgr + 0x11f));
    return w32(mgr, 0x120) != 0 ? 1u : 0u;
}

}  // namespace gowc::game
