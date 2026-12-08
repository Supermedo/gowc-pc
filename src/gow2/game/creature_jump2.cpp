// SuperMedo God of War Collection PC - decompiled GOW2: the creature's jump moves and its ground step in the air
// (0xb139c-0xb1ef8; GOW1 src/gow1/rope/creature_wall.cpp / creature_grab.cpp 0x97a78-0x98674). GOW2 fields: +0x364 /
// +0x368 / +0x36c the flag words (GOW1 state / flags / flags2; +0x364 0x2000 the plunge, GOW1 flags bit 20), +0x168 the
// motion state (8 plunge / landing, 0x80 touched down, 0x100 rising, 0x200 falling), +0xe0 the velocity, +0x2d0 the move
// vector (GOW1 +0x248), +0x33c the timer, +0x340 the move blend, +0x15c the move speed (GOW1 +0x150), +0x250 the water
// height (GOW1 +0x21c), +0x110 the old point (GOW1 +0x108), +0x3ac the template (GOW1's +0x1d4.. are +0x184..), +0x3b0
// the animation control (+0xd2 the stance asked, +0xd8 its time). GOW2's stances are GOW1's moves + 4.
#include <cmath>

#include "gow1/engine/object.h"

extern "C" {
extern gowc::u8 g_0056bc90[0x30];   // the player vars (+0x28 the default water height)
}

namespace gowc::game {
void creature_moves_none2(u8* c);                                                       // 0xa4a50 (creature_move2.cpp)
void hit_volumes_clear2(u8* hv);                                                        // 0xe56a0 (creature2.cpp)
u32 creature_water_test2(u8* c, engine::Vec4* p, engine::Vec4 from, f32 h, u32 keep);   // 0x6a7d0 (creature_body2.cpp)

namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
be<f32>& f(void* base, u32 off) { return at<be<f32>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }
u8* tmpl(u8* c) { return p8(u32(w(c, 0x3ac))); }
f32 default_water() { return *reinterpret_cast<const be<f32>*>(g_0056bc90 + 0x28); }
f32 len3(u8* v) {
    const f32 x = f(v, 0), y = f(v, 4), z = f(v, 8);
    return std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y)));
}
// the animation is told stance `s` from its start
void set_stance(u8* c, u16 s) {
    u8* anim = p8(u32(w(c, 0x3b0)));
    at<be<u16>>(anim, 0xd2) = s;
    w(anim, 0xd8) = 0;
}
// the common start of the jump moves: +0x364 bits 3..6 and +0x368 bit 3 cleared, the moves stopped, the blend 1
void jump_move_start(u8* c) {
    w(c, 0x364) = u32(w(c, 0x364)) & ~0x78u;
    w(c, 0x368) = u32(w(c, 0x368)) & ~8u;
    creature_moves_none2(c);
    f(c, 0x340) = 1.0f;
}
void motion(u8* c, u32 kind) { w(c, 0x168) = (u32(w(c, 0x168)) & 0xffff0000u) | kind; }
}  // namespace

// @gow2 000b139c  (GOW1 creature_plunge 0x98408) the plunge (stance 0x31, motion 8, +0x364 0x2000, +0x16c bit 0): the
// first frame sets +0x148 / +0x14c to (0.1, 1.11111), +0x16c bit 19 and the timer 0 (GOW2 does not count it on later
// frames; `rate` is not read). The ground is dropped (+0x254 / +0x260 / +0x26c / +0x270 0, +0x230 cleared), the hit
// volumes cleared, +0x320 = the default water height, +0x15c = 1e13 and +0x348 0.
void creature_plunge2(f32 rate, u8* c) {
    (void)rate;
    if (!(u32(w(c, 0x364)) & 0x2000)) {
        f(c, 0x148) = 0.1f;
        f(c, 0x14c) = 1.11111f;
        w(c, 0x16c) = u32(w(c, 0x16c)) | 0x80000u;
        w(c, 0x33c) = 0;
    }
    f(c, 0x230) = 0.0f;
    w(c, 0x254) = 0;
    w(c, 0x260) = 0;
    f(c, 0x23c) = 0.0f;
    f(c, 0x234) = 0.0f;
    f(c, 0x238) = 0.0f;
    w(c, 0x270) = 0;
    w(c, 0x26c) = 0;
    hit_volumes_clear2(p8(u32(w(c, 0x1c0))));
    motion(c, 8);
    w(c, 0x364) = u32(w(c, 0x364)) | 0x2000u;
    w(c, 0x16c) = u32(w(c, 0x16c)) | 1u;
    f(c, 0x320) = default_water();
    u8* anim = p8(u32(w(c, 0x3b0)));
    at<be<u16>>(anim, 0xd2) = 0x31;
    f(anim, 0xd8) = 0.0f;
    w(c, 0x15c) = 0x551184e7u;   // (a float: 1e13)
    f(c, 0x348) = 0.0f;
}

// @gow2 000b1498  (GOW1 creature_fall_move 0x97a78) the fall (motion 0x200): with a move playing (+0x1c0 +0xb0) whose
// record has no flag 8 in byte 5 just +0x15c 0; else by what it fell from: tied (+0x16c bit 2) by a kind (+0x190) with
// bit 3 0x5e, else 0x62 / 0x2a by bit 6; +0x364 0x800 (the crouch) 0x2e (+0x15c 0); 0x1000 (the leap) 0x30 (+0x15c =
// +0x350); otherwise moving (the move vector over 1.6) 0x30 while faster than (the template's +0x184 + 1) * 16, else 0x2a;
// still 0x2b (+0x15c = the template's +0x184 for both).
void creature_fall_move2(u8* c) {
    jump_move_start(c);
    motion(c, 0x200);
    const u32 mv = w(p8(u32(w(c, 0x1c0))), 0xb0);
    if (mv != 0 && !(p8(u32(w(p8(mv), 0x6c)))[5] & 8)) {
        w(c, 0x15c) = 0;
        return;
    }
    u16 s;
    if (u32(w(c, 0x16c)) & 4) {
        const u32 tie = w(c, 0x190);
        s = (tie & 8) ? 0x5e : (tie & 0x40) ? 0x62 : 0x2a;
    } else {
        const u32 fl = w(c, 0x364);
        if (fl & 0x800) {
            w(c, 0x15c) = 0;
            s = 0x2e;
        } else if (fl & 0x1000) {
            f(c, 0x15c) = f32(f(c, 0x350));
            s = 0x30;
        } else {
            if (len3(c + 0x2d0) <= 1.6f) {
                s = 0x2b;
            } else {
                const f32 fast = std::fmaf(f32(f(tmpl(c), 0x184)), 16.0f, 16.0f);
                s = fast < len3(c + 0xe0) ? 0x30 : 0x2a;
            }
            f(c, 0x15c) = f32(f(tmpl(c), 0x184));
        }
    }
    set_stance(c, s);
}

// @gow2 000b1678  (GOW1 creature_land_move 0x97c68) the landing (motion 0x100; +0x364 bits 11 / 12 cleared; the hit
// volumes cleared unless jumping): in the plunge (+0x364 0x2000) 0x2a, or 0x32 while velocity y is below 0; else 0x2c,
// or 0x2a while the move vector's z is over 1.6. +0x15c = the template's +0x184.
void creature_land_move2(u8* c) {
    jump_move_start(c);
    w(c, 0x364) = u32(w(c, 0x364)) & ~0x1800u;
    if (!(u32(w(c, 0x168)) & 0x380)) hit_volumes_clear2(p8(u32(w(c, 0x1c0))));
    motion(c, 0x100);
    u16 s;
    if (u32(w(c, 0x364)) & 0x2000) s = f32(f(c, 0xe4)) >= 0.0f ? 0x2a : 0x32;
    else s = f32(f(c, 0x2d8)) <= 1.6f ? 0x2c : 0x2a;
    set_stance(c, s);
    f(c, 0x15c) = f32(f(tmpl(c), 0x184));
}

// @gow2 000b17b0  (GOW1 creature_touch_down 0x97d4c) back on the ground after a jump (motion 0x80; +0x364 bits 11..13,
// +0x16c bit 0 and +0x368 bit 9 cleared; the hit volumes cleared unless jumping): stance 0x2c, or with the move vector
// longer than 1.6 0x2d (0x30 while faster than (the template's +0x184 + 1) * 16); +0x15c = the template's +0x188.
void creature_touch_down2(u8* c) {
    jump_move_start(c);
    w(c, 0x364) = u32(w(c, 0x364)) & ~0x3800u;
    w(c, 0x16c) = u32(w(c, 0x16c)) & ~1u;
    w(c, 0x368) = u32(w(c, 0x368)) & ~0x200u;
    if (!(u32(w(c, 0x168)) & 0x380)) hit_volumes_clear2(p8(u32(w(c, 0x1c0))));
    motion(c, 0x80);
    u16 s = 0x2c;
    if (!(len3(c + 0x2d0) <= 1.6f)) {
        const f32 fast = std::fmaf(f32(f(tmpl(c), 0x184)), 16.0f, 16.0f);
        s = fast >= len3(c + 0xe0) ? 0x2d : 0x30;
    }
    set_stance(c, s);
    f(c, 0x15c) = f32(f(tmpl(c), 0x188));
}

// @gow2 000b192c  (GOW1 creature_jump_ground_step 0x98674) the water / ground under a jumping creature, by its motion
// (+0x368 bit 14 cleared first; h = (1 - the template's +0x2c) * +0x124 - +0x134):
// - none of 0x80..0x200 (on the ground): falling or still, the water height back to the default and the water test from
//   +0x110 (no keep); water there lands it (creature_land_move2; velocity y * 0.4, not below -64, +0x324 1, +0x348 and
//   the move vector's y 0, +0x368 bit 4); a water height other than the default then sets +0x368 bit 14.
// - 0x80 / 0x100 (+0x364 bit 13 and +0x16c bit 0 cleared when not falling): the kept test; nothing brings it down
//   (land), water puts it on its feet (touch down); either way with +0x36c bit 4, +0x3a8 bit 6 and the move vector's y
//   <= 0 it falls (on the first not while tied 0x8000, on the second only while the height did not drop).
// - 0x200: nothing: it keeps falling; water while rising slower than the template's +0x184 * 8 touches down (+0x150 /
//   +0x154 = 0.1 / 1, +0x158 0, +0x16c bit 20); faster it plunges, its velocity scaled by the template's +0x78 * 24 /
//   velocity y (at most 2), +0x368 bit 2 set and bit 0 cleared, `p` kept. Then (still 0x200) the leap: +0x364 0x1000
//   counts the timer down by the rate to 0 (then clears it); with +0x3a8 bit 11 and +0x36c bit 5 the crouch (0x800)
//   starts with the timer 0 and counts it up; otherwise a crouch ends and, unless tied (0x8000), leaps once the crouch
//   time is past the template's +0x1a4: k = (timer - +0x1a4) / (+0x1a0 - +0x1a4), at most 1, picks the leap's speed
//   +0x350 (+0x1a8..+0x1ac) and the timer (+0x1b0..+0x1b4, plus 1); 0x1000, the move vector x / w 0, y scaled and
//   z = (the template's +0x184 * 16 - |y|), both by +0x350 / +0x184.
engine::Vec4* creature_jump_ground_step2(f32 rate, engine::Vec4* out, u8* c, engine::Vec4 p) {
    w(c, 0x368) = u32(w(c, 0x368)) & ~0x4000u;
    const f32 h = std::fmaf(1.0f - f32(f(tmpl(c), 0x2c)), f32(f(c, 0x124)), -f32(f(c, 0x134)));
    const engine::Vec4 from{f32(f(c, 0x110)), f32(f(c, 0x114)), f32(f(c, 0x118)), f32(f(c, 0x11c))};
    const u32 st = w(c, 0x168);
    if (!(st & 0x380)) {
        if (f32(f(c, 0xe4)) <= 0.0f) {
            f(c, 0x250) = default_water();
            if (creature_water_test2(c, &p, from, h, 0) != 0) {
                creature_land_move2(c);
                const f32 vy = f32(f(c, 0xe4)) * 0.4f;
                f(c, 0xe4) = vy > -64.0f ? vy : -64.0f;
                f(c, 0x324) = 1.0f;
                f(c, 0x348) = 0.0f;
                f(c, 0x2d4) = 0.0f;
                w(c, 0x368) = u32(w(c, 0x368)) | 0x10u;
            }
            if (f32(f(c, 0x250)) != default_water()) w(c, 0x368) = u32(w(c, 0x368)) | 0x4000u;
        }
    } else if ((st & 0x80) || (st & 0x100)) {
        if (f32(f(c, 0xe4)) >= 0.0f) {
            w(c, 0x364) = u32(w(c, 0x364)) & ~0x2000u;
            w(c, 0x16c) = u32(w(c, 0x16c)) & ~1u;
        }
        const f32 h0 = f(c, 0x250);
        if (creature_water_test2(c, &p, from, h, 1) == 0) {
            creature_land_move2(c);
            if ((u32(w(c, 0x36c)) & 0x10) && (u32(w(c, 0x3a8)) & 0x40) && f32(f(c, 0x2d4)) <= 0.0f &&
                !(u32(w(c, 0x16c)) & 0x8000))
                creature_fall_move2(c);
        } else {
            creature_touch_down2(c);
            if (f32(f(c, 0x250)) >= h0 && (u32(w(c, 0x36c)) & 0x10) && (u32(w(c, 0x3a8)) & 0x40) &&
                f32(f(c, 0x2d4)) <= 0.0f)
                creature_fall_move2(c);
        }
    } else {
        const f32 vx = f(c, 0xe0), vy = f(c, 0xe4), vz = f(c, 0xe8), vw = f(c, 0xec);
        const engine::Vec4 p0 = p;
        if (creature_water_test2(c, &p, from, h, 1) == 0) {
            creature_fall_move2(c);
        } else if (!((f32(f(tmpl(c), 0x184)) * 16.0f) * 0.5f <= vy)) {
            creature_touch_down2(c);
            w(c, 0x158) = 0;
            f(c, 0x150) = 0.1f;
            f(c, 0x154) = 1.0f;
            w(c, 0x16c) = u32(w(c, 0x16c)) | 0x100000u;
        } else {
            creature_plunge2(rate, c);
            f32 k = ((f32(f(tmpl(c), 0x78)) * 16.0f) * 1.5f) / vy;
            if (k > 2.0f) k = 2.0f;
            f(c, 0xe0) = k * vx;
            f(c, 0xec) = k * vw;
            f(c, 0xe4) = k * vy;
            f(c, 0xe8) = k * vz;
            w(c, 0x368) = (u32(w(c, 0x368)) | 4u) & ~1u;
            p = p0;
        }
        if (u32(w(c, 0x168)) & 0x200) {
            const u32 fl = w(c, 0x364);
            if (fl & 0x1000) {
                const f32 left = f32(f(c, 0x33c)) - rate;
                f(c, 0x33c) = left;
                if (left <= 0.0f) w(c, 0x364) = fl & ~0x1000u;
            } else if ((u32(w(c, 0x3a8)) & 0x800) && (u32(w(c, 0x36c)) & 0x20)) {
                if (fl & 0x800) {
                    f(c, 0x33c) = rate + f32(f(c, 0x33c));
                } else {
                    w(c, 0x364) = fl | 0x800u;
                    w(c, 0x33c) = 0;
                }
            } else if (fl & 0x800) {
                const u32 f2 = fl & ~0x800u;
                w(c, 0x364) = f2;
                if (!(u32(w(c, 0x16c)) & 0x8000)) {
                    u8* t = tmpl(c);
                    const f32 lo = f(t, 0x1a4);
                    f32 k = (f32(f(c, 0x33c)) - lo) / (f32(f(t, 0x1a0)) - lo);
                    if (k > 0.0f) {
                        if (!(k < 1.0f)) k = 1.0f;
                        w(c, 0x364) = f2 | 0x1000u;
                        const f32 s0 = f(t, 0x1a8);
                        const f32 spd = std::fmaf(k, f32(f(t, 0x1ac)) - s0, s0);
                        f(c, 0x350) = spd;
                        const f32 t0 = f(t, 0x1b0);
                        f(c, 0x33c) = std::fmaf(k, f32(f(t, 0x1b4)) - t0, t0) + 1.0f;
                        const f32 base = f(t, 0x184);
                        const f32 ly = f(c, 0x2d4);
                        const f32 r = spd / base;
                        f(c, 0x2dc) = 0.0f;
                        f(c, 0x2d0) = 0.0f;
                        const f32 rest = std::fmaf(base, 16.0f, -std::fabs(ly));
                        f(c, 0x2d4) = r * ly;
                        f(c, 0x2d8) = r * rest;
                    }
                }
            }
        }
    }
    *out = p;
    return out;
}

// @gow2 000b1ef8  (GOW1 creature_wall_fall_step 0x97e58) the fall off a wall's step (`p` the place moved to): +0x368
// bit 0x4000 cleared, the water height (+0x250) back to the default; the water test (keep 0, as GOW1: the PS3 code
// leaves r7 as the caller had it) from +0x110 to `p` within (1 - the template's +0x2c) * height (+0x124) - +0x134.
// In water it lands (0xb1678; velocity y * 0.4, not below -64; +0x324 1, +0x368 bit 0x10, +0x348 and +0x2d4 0). Then
// a water height other than the default while +0x168 has 0x104c sets +0x368 bit 0x4000
void creature_wall_fall_step2(u8* c, engine::Vec4 p) {
    w(c, 0x368) = u32(w(c, 0x368)) & ~0x4000u;
    f(c, 0x250) = default_water();
    const f32 h = std::fmaf(1.0f - f32(f(tmpl(c), 0x2c)), f(c, 0x124), -f32(f(c, 0x134)));
    const engine::Vec4 from{f(c, 0x110), f(c, 0x114), f(c, 0x118), f(c, 0x11c)};
    if (creature_water_test2(c, &p, from, h, 0) != 0) {
        creature_land_move2(c);
        f32 vy = f32(f(c, 0xe4)) * 0.4f;
        if (!(vy > -64.0f)) vy = -64.0f;
        f(c, 0xe4) = vy;
        f(c, 0x324) = 1.0f;
        w(c, 0x368) = u32(w(c, 0x368)) | 0x10u;
        w(c, 0x348) = 0u;
        w(c, 0x2d4) = 0u;
    }
    if (f32(f(c, 0x250)) != default_water() && (u32(w(c, 0x168)) & 0x104c)) w(c, 0x368) = u32(w(c, 0x368)) | 0x4000u;
}

}  // namespace gowc::game
