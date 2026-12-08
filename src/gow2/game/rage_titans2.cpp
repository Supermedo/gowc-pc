// SuperMedo God of War Collection PC - decompiled GOW2: the rage meter a frame (player_frame2's step 0x8bcdc; GOW1
// player_rage 0x77f08 has the same idea with other fields): L3 + R3 (one of them new) turns the rage ("lightning
// state", hero_stats2.cpp lightning_state_set2) on once the meter (hero state +0x68) is full; while on it drains by
// the rage row's rate and turns off when empty.
#include <climits>

#include "gow1/engine/name_hash.h"
#include "gow1/engine/object.h"

extern "C" {
extern gowc::u8 g_005775b8[0x3b4];          // the hero state: +0x68 the rage meter, +0x8a the rage kind, +0xa0 bits
extern gowc::be<gowc::u32> g_005761f4;      // the game object (game_init.cpp)
extern gowc::be<gowc::u32> g_00576790;      // the "GBL_Global" block (+0xbc the rage rows, 0x50 each)
extern gowc::be<gowc::u32> g_00576758;      // set: no control turn on a camera change (follow_cam2.cpp)
extern gowc::be<gowc::u32> g_00576774;      // set: the rage may not run (the cheat / script lock)
extern gowc::be<gowc::u16> g_005434a0;      // the difficulty (an index into its rows)
extern gowc::be<gowc::f32> g_0056baf0;      // the frame step (60ths)
extern gowc::be<gowc::f32> g_0056bafc[];    // the time-scale groups' rates
extern gowc::u8 g_0058d778[0x54];           // the lightning (rage) state (hero_stats2.cpp): +8 its first instance
                                            // (set: made), +0x50 the wait before it may start again (seconds)
extern gowc::u8 g_0058b934[];               // the statistics (words; chest2.cpp)
}
namespace gowc::engine {
void c26_obj_play2(void* emitter, u32 sound);   // 0x2a3f68 (c26_server2.cpp)
void c26_obj_stop_sound2(void* emitter, u32 sound);   // 0x2a35b0 (c26_server2.cpp)
}

namespace gowc::game {
void lightning_state_set2(u32 on);                                               // 0x10ebc4 (hero_stats2.cpp)
void script_event_post2(u32 event, u32 arg, u32 a, u32 b, u32 instance);         // 0x1fc8c (script_frame2.cpp)
void game_play_sound2(void* gv, s32 slot, const char* sound);                    // 0x320c4 (game_object2.cpp)

namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
be<f32>& f(void* base, u32 off) { return at<be<f32>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }
u8* H() { return g_005775b8; }
u8* gbl() { return p8(u32(g_00576790)); }
be<f32>& rage_wait() { return f(g_0058d778, 0x50); }   // (0x58d7c8)
u32 rage_made() { return w(g_0058d778, 8); }           // (0x58d780)
u32 rel12(u32 a) {
    const u32 off = *ptr<be<u32>>(a);
    return off ? u32(s32(off) >> 12) + a : 0u;
}
s32 trunc_s32(f32 v) {
    if (v != v) return INT32_MIN;
    if (v >= 2147483648.0f) return INT32_MAX;
    if (v < -2147483648.0f) return INT32_MIN;
    return s32(v);
}
}  // namespace

// @gow2 000ce150  statistic `which` (0x58b934, words) raised by n
void stat_add2(u32 which, s32 n) {
    auto& s = *reinterpret_cast<be<u32>*>(g_0058b934 + 4 * which);
    s = u32(s) + u32(n);
}

// @gow2 000624c0  (GOW1 creature_play_hashed) the creature's sound for `hash` (slot 37) played on its emitter (+0x1a0)
void creature_play_hashed2(u8* c, u32 hash) {
    if (hash == 0) return;
    const u32 s = engine::vcall<u32>(c, 37, hash);
    if (s == 0) return;
    engine::c26_obj_play2(p8(u32(w(c, 0x1a0))), s);
}

// @gow2 00062548  (GOW1 actor_play_sound_named 0x60098, over GOW2's creature_play_hashed2) the creature's sound by name
void creature_play_named2(u8* c, const char* name) { creature_play_hashed2(c, engine::name_hash(name, 0)); }

// @gow2 00062828  (GOW1 actor_stop_sound 0x600d8, over slot 37) the creature's sound for `hash` stopped on its emitter
void creature_stop_hashed2(u8* c, u32 hash) {
    const u32 s = engine::vcall<u32>(c, 37, hash);
    if (s != 0) engine::c26_obj_stop_sound2(p8(u32(w(c, 0x1a0))), s);
}

// @gow2 00062888  (GOW1 actor_stop_sound_named 0x60150) the creature's sound stopped by name
void creature_stop_named2(u8* c, const char* name) { creature_stop_hashed2(c, engine::name_hash(name, 0)); }

// @gow2 0008bcdc  the rage a frame (not with the control turn held or hero state bit 8). A hit volume move whose
// definition has flag 0x20 turns it off. The restart wait (0x58d7c8) runs down. Off (state bit 0x200 clear): bit
// 0x10 is set while item 10 (+0x54 bit 0x200) is not owned; with the meter at least the row's +0x24 (or 0x576774
// set) and the item owned, "SND_MI_RAGEMIME" plays once (bit 0x10) and L3 + R3 start the rage when the hero lives,
// it is allowed and the wait is over (event 0x413 to the scripts); short of that L3 + R3 play "SND_IG_MAGICOUT".
// On: the meter drains by the row's +0x20 times the difficulty row's +0x1c a second (the drop counted in statistic
// 0xd); crossing the row's +0x48 (as a share of the rate) plays its sound +0x44; the row's +0x4c bit 1 or 0x576774
// set mark bit 2; L3 + R3 again or an empty meter end it (the wait from the row's +0x2c)
void rage_frame2(u8* p) {
    if (u32(g_00576758) != 0) return;
    const u32 a0 = w(H(), 0xa0);
    if (a0 & 8) return;
    u8* c = p8(u32(w(p, 4)));
    if (const u32 mv = w(p8(u32(w(c, 0x1c0))), 0xb0); mv && (p8(u32(w(p8(mv), 0x6c)))[4] & 0x20)) {
        lightning_state_set2(0);
        return;
    }
    u8* row = p8(rel12(addr_of(gbl()) + 0xbc) + u32(H()[0x8a]) * 0x50);
    bool combo = false;
    {
        u8* ctl = p8(u32(w(p8(u32(w(p, 8))), 4)));
        const u32 held = w(ctl, 0x28);
        if ((held & 0x400) && (held & 0x200)) {
            const u32 fresh = held & ~u32(w(ctl, 0x2c));
            combo = (fresh & 0x400) || ((fresh >> 9) & 1);
        }
    }
    rage_wait() = f32(rage_wait()) - f32(g_0056bafc[2]) * f32(g_0056baf0);

    if (!(a0 & 0x200)) {
        const bool owned = (u32(w(H(), 0x54)) & 0x200) != 0;
        if (!owned) w(H(), 0xa0) = a0 | 0x10;
        const bool full = f32(f(H(), 0x68)) >= f32(f(row, 0x24)) || u32(g_00576774) != 0;
        if (full && owned) {
            if (u32(w(H(), 0xa0)) & 0x10) {
                game_play_sound2(p8(u32(g_005761f4)), 0, "SND_MI_RAGEMIME");
                w(H(), 0xa0) = u32(w(H(), 0xa0)) & ~0x10u;
            }
            if (!combo || u32(g_00576774) != 0) return;
            if (!(f32(f(c, 0x170)) > 0.0f)) return;
            if (!(f32(rage_wait()) <= 0.0f)) return;
            lightning_state_set2(1);
            script_event_post2(0x413, 0, 0, 0, u32(w(c, 4)));
            return;
        }
        if (!combo) return;
        if (f32(f(c, 0x170)) > 0.0f) game_play_sound2(p8(u32(g_005761f4)), 0, "SND_IG_MAGICOUT");
        return;
    }

    auto mark = [] { w(H(), 0xa0) = u32(w(H(), 0xa0)) | 2u; };
    bool drain = true;
    if (rage_made() == 0) {
        lightning_state_set2(1);
        if (rage_made() == 0) return;
        if (u32(g_00576774) != 0) drain = false;
    }
    if (drain && u32(g_00576774) != 0) {
        mark();
    } else {
        if (drain) {
            const u32 drow = rel12(addr_of(gbl()) + 0xc4) + u32(s32(s16(u16(g_005434a0))) * 0x38);
            const f32 rate = f32(f(row, 0x20)) * f32(*ptr<be<f32>>(drow + 0x1c));
            const f32 old = f(H(), 0x68);
            f32 now = old - rate * (f32(g_0056bafc[0]) * f32(g_0056baf0));
            f(H(), 0x68) = now;
            if (now < 0.0f) {
                now = 0.0f;
                f(H(), 0x68) = 0.0f;
            }
            if (old > now) {
                stat_add2(0xd, trunc_s32((old - now) + 0.5f));   // TOC 0x53a784
                now = f(H(), 0x68);
            }
            const f32 cross = f(row, 0x48);
            if (old / rate > cross && now / rate <= cross) creature_play_hashed2(c, w(row, 0x44));
            if (row[0x4c] & 1) mark();
        }
        if (u32(g_00576774) != 0) mark();
    }
    if (!combo) {
        if (!(f32(f(H(), 0x68)) <= 0.0f)) return;
        if (u32(g_00576774) != 0) return;
    }
    lightning_state_set2(0);
    rage_wait() = f(row, 0x2c);
}

// @gow2 0008a580  the rage meter (hero state +0x68) moved by `v`, kept in 0..100, when the hero has the rage (+0x54
// 0x200) and (unless `force`) the god blades are off (+0xa0 0x200); reaching 100 from below sets +0xa0 0x10. A loss
// counts in statistic 13 (rounded). (`player` is not used.)
void rage_add2(u8*, f32 v, s32 force) {
    u8* hs = H();
    const u32 fl = at<be<u32>>(hs, 0xa0);
    if ((fl & 0x200) && !force) return;
    if (!(u32(at<be<u32>>(hs, 0x54)) & 0x200)) return;
    const f32 cur = at<be<f32>>(hs, 0x68);
    f32 n = cur + v;
    if (!(n > 0.0f)) n = 0.0f;
    if (!(n < 100.0f)) n = 100.0f;
    at<be<f32>>(hs, 0x68) = n;
    if (cur < 100.0f && (n > 100.0f || n == 100.0f)) at<be<u32>>(hs, 0xa0) = fl | 0x10;
    if (v < 0.0f) stat_add2(0xd, s32(0.5f - v));
}

// @gow2 0008a4d4  the player's hit count (+0x28, at most 999999) raised by n, its timer (+0x30) restarted; n >= 0
// also counts in statistic 9. Not for a victim with instance flag 0x800000.
void player_hits_add2(f32 n, u32 player, u8* victim) {
    if (victim && (u32(at<be<u32>>(victim, 0xec)) & 0x800000)) return;
    if (n >= 0.0f) stat_add2(9, trunc_s32(n));
    u8* pl = ptr<u8>(player);
    f32 v = n + f32(at<be<f32>>(pl, 0x28));
    if (!(v < 999999.0f)) v = 999999.0f;
    at<be<f32>>(pl, 0x30) = 0.0f;
    at<be<f32>>(pl, 0x28) = v;
}

}  // namespace gowc::game
