// SuperMedo God of War Collection PC - decompiled GOW2: SCR_RepeatPress (registered by scripts_register_11ccc4 in
// tmove2.cpp). GOW2 rewrote it (GOW1 timed_press.cpp): the button mash now drives two stances, the player's and
// the creature tied to the script creature's move (its handle at +0x64), from a shared state block g_0058dbb8:
//   +0x20 the template (the script's +0x74): +0 the time limit, +4 the press timeout, +8 the full-gain interval,
//         +0xc the gain per press, +0x10 the decay per second, +0x14 an animation played at the start and the release,
//         +0x18 the button kind (player_smash2), +0x19 bit 0 only fail at an empty bar once pressed
//   +0x24 the time since the last press, +0x28 the time running, +0x2c the bar, +0x30 the bar smoothed,
//   +0x34 bit 0 pressed at least once, +0x38 / +0x3c the two stances' clips, +0x40 the tied creature's handle.
// The ballista on the Colossus route (goballistapult01) uses it.
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "gow2/engine/pc_frames2.h"   // PC: per-frame shares at an unlocked frame rate
#include "gow1/engine/c4_object.h"
#include "gow1/engine/name_hash.h"
#include "gow1/engine/object.h"
#include "gow1/engine/util_rng.h"
#include "gow1/render/video.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577518;   // the object handle table (12-byte entries from +8: handle, instance, object)
extern gowc::be<gowc::u32> g_00577968;   // the player
extern gowc::be<gowc::f32> g_0056baec;   // the frame's step in seconds
extern unsigned char g_0058dbb8[0x50];   // the RepeatPress state (above; SCR_TimedPress uses it too, below)
extern gowc::be<gowc::u32> g_005761f4;   // the game object
}

namespace gowc::game {
u8* hit_volumes_tied2(u8* hv);              // 0xe4f54 (move_events2.cpp)
void player_lift_begin2(u8* p);             // 0x8cbc0 (creature_grab2.cpp)
s32 player_smash2(u8* p, s32 kind);         // 0x8cf8c (creature_grab2.cpp)
void stance_rate2(u8* s, f32 rate);         // 0xce364 (stance2.cpp)
void stance_seek2(u8* s, f32 frac);         // 0xcea68 (stance2.cpp)
void anim_ctl_play_now2(u8* ctl, u32 hash); // 0xce45c (hit_volume2.cpp)
void actor_hit_volume_mark2(u8* a);         // 0x636bc (creature2.cpp)
void hud_slot_set2(u32 slot, s32 v);        // 0xb3e38 (player_hud2.cpp)
void game_play_sound2(void* gv, s32 slot, const char* sound);   // 0x320c4 (game_object2.cpp)
s32 stick_direction2(f32 thr, u8* player, s32 stick, u8* pad);  // 0x8a31c (hit_volume2.cpp)
void move_events2(u8* m);                   // 0xea0ec (move_events2.cpp)

namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
be<f32>& f(void* base, u32 off) { return at<be<f32>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }
u8* handle_obj(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
    return u32(w(e, 0)) == h ? p8(w(e, 8)) : nullptr;
}
u8* ctl_of(u8* c) { return engine::vcall<u8*>(c, 13); }   // the creature's animation controller
u8* st() { return g_0058dbb8; }
f32 g_press_hold2 = 0.0f;   // PC: what is left of the 1/60 s of the last press (repeat_press_tick2)
}  // namespace

// @gow2 0011ce08  SCR_RepeatPress's release: with the script creature (+0x64) still there and the template's end
// animation (+0x14) set, the creature's controller plays it again; then the tied creature (state +0x40), if its stance is
// still on the saved clip (+0x3c), runs at rate 1 again. Checked against the asm.
void repeat_press_release2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    u8* s = st();
    if (u8* c = handle_obj(w(o, 0x64))) {
        if (const u32 hash = w(p8(w(s, 0x20)), 0x14)) anim_ctl_play_now2(ctl_of(c), hash);
    }
    if (u8* t = handle_obj(w(s, 0x40))) {
        u8* ctl = ctl_of(t);
        if (u32(w(ctl, 0xa0)) == u32(w(s, 0x3c))) stance_rate2(ctl, 1.0f);
    }
}

// @gow2 0011d05c  SCR_RepeatPress's tick: the bar (+0x2c) gains the template's +0xc per press (scaled down by how
// soon after the last one it came, below +8), else decays by +0x10 per second. A full bar lets both stances run at
// rate 1 (the mash is won); an empty bar after the timeout (+4 since the last press) or the time limit (+0) marks
// the script creature's hit volume (the mash is lost; with template +0x19 bit 0 only at an empty bar once pressed);
// else both stances are seeked to the smoothed bar (+0x30, 0.1 of the way per frame). Checked against the asm.
// (A stale script creature handle reads +0x1c0 of address 0 on the PS3; that never happens there.)
void repeat_press_tick2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    u8* pl = p8(u32(g_00577968));
    if (!pl) return;
    u8* c = handle_obj(w(o, 0x64));
    if (!c) return;
    u8* tied = hit_volumes_tied2(p8(w(c, 0x1c0)));
    if (!tied) return;
    u8* s = st();
    const f32 dt = g_0056baec;
    f(s, 0x28) = dt + f32(f(s, 0x28));
    u8* tp = p8(w(s, 0x20));
    const f32 bar = f(s, 0x2c);
    f32 nb;
    if (player_smash2(pl, tp[0x18]) != 0) {
        const f32 since = f(s, 0x24), full = f(tp, 8), gain = f(tp, 0xc);
        w(s, 0x24) = 0u;
        w(s, 0x34) = u32(w(s, 0x34)) | 1u;
        if (since < full) {
            const f32 g = gain * (since / full);
            nb = g + bar;
        } else {
            nb = gain + bar;
        }
        // PC: that press frame was 1/60 s without decay or idle time on the PS3. What a shorter frame (unlocked
        // frame rate) leaves of it is taken off the next frames, so the same mash gets as far as at 60 FPS
        // (GOW1 repeat_press_run, issue #2)
        g_press_hold2 = dt < 1.0f / 60.0f ? 1.0f / 60.0f - dt : 0.0f;
    } else {
        f32 d = dt;
        if (g_press_hold2 > 0.0f) {
            const f32 use = g_press_hold2 < d ? g_press_hold2 : d;
            g_press_hold2 -= use;
            d -= use;
        }
        const f32 decay = d * f32(f(tp, 0x10));
        f(s, 0x24) = d + f32(f(s, 0x24));
        nb = bar - decay;
    }
    if (nb < 0.0f) {
        nb = 0.0f;
        f(s, 0x2c) = 0.0f;
    } else {
        f(s, 0x2c) = nb;
        if (!(nb < 1.0f)) {
            if (std::getenv("GOWC_FIRELOG") && !(bar >= 1.0f)) std::fprintf(stderr, "[rpt] full\n");   // (port: test log, n1)
            u8* a = ctl_of(c);
            if (u32(w(a, 0xa0)) == u32(w(s, 0x38))) stance_rate2(a, 1.0f);
            u8* b = ctl_of(tied);
            if (u32(w(b, 0xa0)) == u32(w(s, 0x3c))) stance_rate2(b, 1.0f);
            return;
        }
    }
    u32 lose = 1;
    if (!(f32(f(s, 0x24)) > f32(f(tp, 4)))) lose = f32(f(s, 0x28)) > f32(f(tp, 0)) ? 1 : 0;
    bool check = true;
    if (tp[0x19] & 1) {
        if (nb != 0.0f) check = false;
        else lose &= u32(w(s, 0x34)) & 1;
    }
    if (check && lose) {
        if (std::getenv("GOWC_FIRELOG")) std::fprintf(stderr, "[rpt] lost\n");   // (port: test log, n1)
        actor_hit_volume_mark2(c);
        return;
    }
    const f32 sm = std::fmaf(nb - f32(f(s, 0x30)), engine::pc_ease2(0.1f), f(s, 0x30));
    f(s, 0x30) = sm;
    u8* a = ctl_of(c);
    if (u32(w(a, 0xa0)) == u32(w(s, 0x38))) stance_seek2(a, sm);
    u8* b = ctl_of(tied);
    if (u32(w(b, 0xa0)) == u32(w(s, 0x3c))) stance_seek2(b, sm);
}

// @gow2 0011d3cc  SCR_RepeatPress's run: with the script creature's move (+0x64, +0x1c0) tied to another creature,
// the state is reset (template = the script's +0x74, the bar and timers 0, the tied creature's handle +0x4c of its
// set), the player starts a lift, both stances are stopped at their start (their clips saved), the tick (+0x3c) and
// release (+0x48) are set, and the template's start animation (+0x14) plays on the script creature. Checked against
// the asm. (A stale handle reads +0x1c0 of address 0 on the PS3; that never happens there.)
void scr_repeat_press2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    u8* c = handle_obj(w(o, 0x64));
    if (std::getenv("GOWC_FIRELOG") && !c) std::fprintf(stderr, "[rpt] run: no script creature\n");   // (port: test log, n1)
    if (!c) return;
    u8* hv = p8(w(c, 0x1c0));
    u8* tied = hit_volumes_tied2(hv);
    if (std::getenv("GOWC_FIRELOG") && !tied) std::fprintf(stderr, "[rpt] run: not tied\n");   // (port: test log, n1)
    if (!tied) return;
    u8* s = st();
    f(s, 0x24) = 0.0f;
    w(s, 0x20) = u32(w(o, 0x74));
    f(s, 0x28) = 0.0f;
    f(s, 0x2c) = 0.0f;
    g_press_hold2 = 0.0f;
    f(s, 0x30) = 0.0f;
    w(s, 0x40) = u32(w(hv, 0x4c));
    w(s, 0x34) = 0u;
    player_lift_begin2(p8(u32(g_00577968)));
    u8* a = ctl_of(c);
    w(s, 0x38) = u32(w(a, 0xa0));
    stance_rate2(a, 0.0f);
    stance_seek2(a, 0.0f);
    u8* b = ctl_of(tied);
    w(s, 0x3c) = u32(w(b, 0xa0));
    stance_rate2(b, 0.0f);
    stance_seek2(b, 0.0f);
    at<bfn<void(engine::C4Obj*)>>(o, 0x48) = repeat_press_release2;
    at<bfn<void(engine::C4Obj*)>>(o, 0x3c) = repeat_press_tick2;
    if (const u32 hash = w(p8(w(s, 0x20)), 0x14)) anim_ctl_play_now2(ctl_of(c), hash);
    if (std::getenv("GOWC_FIRELOG"))   // (port: test log, n1)
        std::fprintf(stderr, "[rpt] start kind %u limit %.2f timeout %.2f gain %.3f decay %.3f\n", u32(p8(w(s, 0x20))[0x18]),
                     f32(f(p8(w(s, 0x20)), 0)), f32(f(p8(w(s, 0x20)), 4)), f32(f(p8(w(s, 0x20)), 0xc)), f32(f(p8(w(s, 0x20)), 0x10)));
}

// ---- SCR_TimedPress: one prompt (HUD slot 3) to answer in time. State (g_0058dbb8):
//   +0..+0x1d the stick prompts' direction lists (5 bytes each from kind 4, 0xff ends one)
//   +0x44 the template (the script's +0x74): +0 play SND_MINIGAME_BUTTON at the start, +4 SND_MINIGAME_HIT at a hit,
//         +8 the prompt (0..3 triangle, circle, X, square; 4..9 the stick turns Up180CW, Up180CCW, Down180CW,
//         Down180CCW, 360CW, 360CCW; 10..14 a random pick: 0..9, 4..9, 4..7, 8..9, 0..3), +9 the stick misses allowed
//   +0x48 the prompt, +0x4a the other buttons (a press of one fails), +0x4c the stick list index, +0x4d the last
//   direction, +0x4e the misses, +0x4f set: failed.

namespace {
s32 to_int(f32 v) {   // fctiwz (the picks stay in range)
    if (!(v == v) || v <= -2147483648.0f) return s32(0x80000000u);
    if (v >= 2147483648.0f) return 0x7fffffff;
    return s32(v);
}
}  // namespace

// @gow2 0011cf6c  SCR_TimedPress's release (not answered: a success clears it first): the script creature (+0x64)
// marks its hit volumes when its move is tied to another (+0xb0), the "PB_CSBtnFail" prompt, the player's +0x14 1.
// Checked against the asm.
void timed_press_release2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    if (u8* c = handle_obj(w(o, 0x64))) {
        if (u8* hv = p8(w(c, 0x1c0))) {
            if (w(hv, 0xb0) && hit_volumes_tied2(hv)) actor_hit_volume_mark2(c);
        }
    }
    hud_slot_set2(3, s32(engine::name_hash("PB_CSBtnFail", 0)));
    if (std::getenv("GOWC_FIRELOG")) std::fprintf(stderr, "[tnf] fail\n");   // (port: test log)
    if (const u32 p = g_00577968) f(p8(p), 0x14) = 1.0f;
}

// @gow2 0011d5f0  SCR_TimedPress's tick (+0x3c): nothing without a player, once failed, or while any of the script
// creature's hit volume objects (or the set's body, +0x44 +0x5c) has 0x400000 (the volumes' events run first, once a
// frame, unless the set's creature has +0x168 bit 0x2000). A button prompt: its button pressed now answers it, another
// listed one (+0x4a) fails. A stick prompt: each new direction (stick_direction2 at 0.6) must be the list's next
// (misses on the first step are allowed up to the template's +9), the list's end answers it. Answered: the hit sound,
// the prompt off, no release, the script done. Checked against the asm.
void timed_press_tick2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    const u32 pl = g_00577968;
    if (!pl) return;
    u8* c = handle_obj(w(o, 0x64));
    u8* s = st();
    u8* pad = p8(w(p8(w(p8(pl), 8)), 4));
    if (s[0x4f]) return;
    if (!c) return;   // (port guard: the PS3 reads address 0x1c0)
    u8* hv = p8(w(c, 0x1c0));
    const u32 head = addr_of(hv + 0xa8);
    if (!(u32(w(p8(w(hv, 0x30)), 0x168)) & 0x2000)) {
        for (u32 n = w(hv, 0xa8); n != head; n = w(p8(n), 0)) {
            u8* v = p8(w(p8(n), 8));
            const u32 now = ::gowc::render::g_video.frame;
            if (u32(w(v, 0x50)) != now) {
                w(v, 0x50) = now;
                move_events2(v);
            }
        }
    }
    u32 flag = u32(w(p8(w(hv, 0x44)), 0x5c)) & 0x400000u;
    for (u32 n = w(hv, 0xa8); n != head; n = w(p8(n), 0)) flag |= u32(w(p8(w(p8(n), 8)), 0x2b0)) & 0x400000u;
    if (flag) return;
    const u32 k = at<be<u16>>(s, 0x48);
    if (k <= 3) {
        const u32 pressed = u32(w(pad, 0x28)) & ~u32(w(pad, 0x2c));
        if (!((1u << (k + 4)) & pressed)) {
            if (u32(at<be<u16>>(s, 0x4a)) & pressed) s[0x4f] = 1;
            return;
        }
    } else {
        const s32 d = stick_direction2(0.6f, p8(pl), 0, pad);
        const u8* seq = s + k * 5 - 0x14;
        u8 idx = s[0x4c];
        bool done = false;
        if (s[0x4d] != u8(d)) {
            if (seq[s32(s8(idx))] == u8(d)) {
                idx = u8(idx + 1);
            } else {
                const u8 miss = u8(s[0x4e] + 1);
                s[0x4e] = miss;
                if (s8(idx) != 0 || s32(s8(miss)) > s32(s8(p8(w(s, 0x44))[9]))) s[0x4f] = 1;
            }
        }
        if (!s[0x4f]) {
            const s32 i = s8(idx);
            if (i > 4 || seq[i] == 0xff) done = true;
        }
        s[0x4c] = idx;
        s[0x4d] = u8(d);
        if (!done) return;
    }
    if (w(p8(w(s, 0x44)), 4)) game_play_sound2(ptr<void>(u32(g_005761f4)), 0, "SND_MINIGAME_HIT");
    hud_slot_set2(3, 0);
    w(o, 0x48) = 0u;
    at<be<u16>>(o, 0x2a) = 0xffffu;
    if (std::getenv("GOWC_FIRELOG")) std::fprintf(stderr, "[tnf] hit\n");   // (port: test log)
}

// @gow2 0011d8f8  SCR_TimedPress's run: the release set, the state cleared, the template (+0x74) kept; the prompt
// picked (+8; 10..14 at random) and shown in HUD slot 3 (a button prompt lists the other three buttons as wrong),
// the start sound, and the tick (+0x3c). Checked against the asm.
void scr_timed_press2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    u8* s = st();
    const u32 t = w(o, 0x74);
    at<bfn<void(engine::C4Obj*)>>(o, 0x48) = timed_press_release2;
    s[0x4f] = 0;
    w(s, 0x44) = t;
    s[0x4c] = 0;
    s[0x4d] = 0;
    s[0x4e] = 0;
    u32 k = p8(t)[8];
    switch (k) {
    case 10: k = u32(to_int(std::fmaf(engine::rng_next(&engine::g_rng), 10.0f, 0.0f))); break;
    case 11: k = u32(to_int(std::fmaf(engine::rng_next(&engine::g_rng), 6.0f, 4.0f))); break;
    case 12: k = u32(to_int(std::fmaf(engine::rng_next(&engine::g_rng), 4.0f, 4.0f))); break;
    case 13: {
        const f32 r = engine::rng_next(&engine::g_rng);
        k = u32(to_int((r + r) + 8.0f));
        break;
    }
    case 14: k = u32(to_int(std::fmaf(engine::rng_next(&engine::g_rng), 4.0f, 0.0f))); break;
    default: break;
    }
    at<be<u16>>(s, 0x48) = u16(k);
    static const char* const kStick[6] = {"PB_Up180CW", "PB_Up180CCW", "PB_Down180CW", "PB_Down180CCW", "PB_360CW",
                                          "PB_360CCW"};
    switch (u16(k)) {
    case 0: hud_slot_set2(3, s32(engine::name_hash("PB_TriangleBtn", 0))); at<be<u16>>(s, 0x4a) = 0xe0; break;
    case 1: hud_slot_set2(3, s32(engine::name_hash("PB_CircleBtn", 0))); at<be<u16>>(s, 0x4a) = 0xd0; break;
    case 2: hud_slot_set2(3, s32(engine::name_hash("PB_XBtn", 0))); at<be<u16>>(s, 0x4a) = 0xb0; break;
    case 3: hud_slot_set2(3, s32(engine::name_hash("PB_SquareBtn", 0))); at<be<u16>>(s, 0x4a) = 0x70; break;
    case 4: case 5: case 6: case 7: case 8: case 9:
        hud_slot_set2(3, s32(engine::name_hash(kStick[u16(k) - 4], 0)));
        at<be<u16>>(s, 0x4a) = 0;
        break;
    default: break;
    }
    if (w(p8(t), 0)) game_play_sound2(ptr<void>(u32(g_005761f4)), 0, "SND_MINIGAME_BUTTON");
    at<bfn<void(engine::C4Obj*)>>(o, 0x3c) = timed_press_tick2;
    if (std::getenv("GOWC_FIRELOG")) std::fprintf(stderr, "[tnf] prompt %u\n", u32(u16(k)));   // (port: test log)
}

}  // namespace gowc::game
