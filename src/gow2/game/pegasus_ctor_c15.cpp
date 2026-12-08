// SuperMedo God of War Collection PC - decompiled GOW2: the Pegasus screen object's constructor
// (its destructor is pegasus_screen_dtor_c10, screen_dtor_c10.cpp). Two identical copies in the PS3 code. Checked
// against the asm.
#include "gowc/types.h"
#include "gow1/core/trig.h"
#include "gow1/engine/util_rng.h"
namespace gowc::game { extern void (*const k_peg_screen_vt_c19[])(); extern void (*const k_peg_screen38_vt_c19[])(); }   // 0x512b40 / 0x512ba8 (thunks_c15.cpp)

extern "C" {
extern gowc::be<gowc::u32> g_0054ed2c[2];       // the flight's tilt switches (peg_flight_c12.cpp: 1)
extern gowc::u8 g_0058dc30[0xec];               // the Pegasus table (unit_inits.cpp): +0xc8 the eye, +0xd8 row 1, +0xe8 a tangent
extern gowc::be<gowc::u32> g_00576790;          // the "GBL_Global" block
extern gowc::be<gowc::u32> g_00577968;          // the player
}

namespace gowc::game {
void ai_actor_construct_b180(u8* o, const char* path);   // 0x82c58 = 0x82ad8 the AI actor base with its path name (pegasus_enemy_create_b180.cpp)
s32 wind_source_add2(be<u32>* id);   // 0x233720 (wind2.cpp)
void hero_effect_on2(u8* p);         // 0x8a444 (hero_stats2.cpp)
void hero_effect_off2(u8* p);        // 0x8a48c (hero_stats2.cpp)

namespace {
be<u32>& w(u8* p, u32 off) { return *reinterpret_cast<be<u32>*>(p + off); }
be<f32>& f(u8* p, u32 off) { return *reinterpret_cast<be<f32>*>(p + off); }
void identity_at(u8* m) {
    for (u32 i = 0; i < 16; ++i) f(m, i * 4) = (i % 5 == 0) ? 1.0f : 0.0f;
}
}  // namespace

// @gow2 00129180 @gow2 001293e4 (the same code twice)  the Pegasus screen object: the base ("PegasusPath"), its tables
// (0x512b40, +0x38 0x512ba8), the flight's switches on, the Pegasus table's eye (0, 0, 20), rows (0, 1, 0) / (1, 0, 0)
// and the tangent of pi/8; the chain matrix (+0x600) identity, the two points (+0x640 w 1, +0x650), the global's
// two speeds (+0x214 / +0x218 into +0x66c / +0x670), a random sway time 3..5 (+0x67c), the flags 0x400, a wind source
// (+0x690); then the hero's effect off and on again
void pegasus_screen_construct_c15(u8* o) {
    ai_actor_construct_b180(o, "PegasusPath");
    w(o, 0) = addr_of(k_peg_screen_vt_c19);       // 0x512b40
    w(o, 0x38) = addr_of(k_peg_screen38_vt_c19);  // 0x512ba8
    g_0054ed2c[1] = 1u;
    g_0054ed2c[0] = 1u;
    u8* t = g_0058dc30;
    f(t, 0xd0) = 20.0f;
    w(t, 0) = 0u;
    f(t, 0xc8) = 0.0f;
    f(t, 0xcc) = 0.0f;
    f(t, 0xd4) = 1.0f;
    f(t, 0xd8) = 0.0f;
    f(t, 0xdc) = 1.0f;
    f(t, 0xe0) = 0.0f;
    f(t, 0xe4) = 0.0f;
    const f32 a = 0.39269909262657166f;   // pi / 8
    const f32 c = math::sin_cos(a, 1);
    const f32 s = math::sin_cos(a, 0);
    f(t, 0xe8) = s / c;
    w(o, 0x5f4) = 0u;
    w(o, 0x5f8) = 0u;
    identity_at(o + 0x600);
    f(o, 0x6a0) = 0.0f;
    w(o, 0x5fc) = 0u;
    f(o, 0x64c) = 1.0f;
    f(o, 0x640) = 0.0f;
    f(o, 0x644) = 0.0f;
    f(o, 0x648) = 0.0f;
    for (u32 k = 0x650; k < 0x660; k += 4) f(o, k) = 0.0f;
    f(o, 0x668) = 0.0f;
    f(o, 0x664) = 0.0f;
    f(o, 0x684) = 0.0f;
    f(o, 0x69c) = 0.0f;
    f(o, 0x698) = 0.0f;
    f(o, 0x6a4) = 0.0f;
    f(o, 0x680) = 0.0f;
    w(o, 0x688) = 0u;
    f(o, 0x66c) = *ptr<be<f32>>(u32(g_00576790) + 0x214);
    f(o, 0x670) = *ptr<be<f32>>(u32(g_00576790) + 0x218);
    f(o, 0x678) = 0.0f;
    f(o, 0x674) = 0.0f;
    const f32 r = engine::rng_next(&engine::g_rng);
    w(o, 0x68c) = 0x400u;
    o[0x6cc] = 0xff;
    o[0x6c0] = 0;
    w(o, 0x660) = 0u;
    w(o, 0x6c8) = 0u;
    f(o, 0x67c) = ((r + r) - 1.0f) + 4.0f;
    wind_source_add2(reinterpret_cast<be<u32>*>(o + 0x690));
    w(o, 0x694) = 0u;
    for (u32 k = 0x6a8; k < 0x6c0; k += 4) w(o, k) = 0u;
    w(o, 0x6c4) = 0u;
    w(o, 0x6c8) = 0u;
    hero_effect_off2(ptr<u8>(u32(g_00577968)));
    hero_effect_on2(ptr<u8>(u32(g_00577968)));
}

}  // namespace gowc::game
