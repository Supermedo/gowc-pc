// SuperMedo God of War Collection PC - decompiled GOW2: the creature's step on a wall (motion state 0x20), (GOW1 creature_wall_drop_step 0x95980 in src/gow1/rope/creature_climb.cpp, with GOW2's hang under a
// ceiling). Checked against the asm.
#include <cmath>

#include "gow1/engine/object.h"
#include "gow1/render/video.h"
#include "gow2/engine/coll2.h"

extern "C" {
extern gowc::be<gowc::u32> g_00576838;   // the surface flag table's offset (+0x254)
extern gowc::be<gowc::f32> g_005434b0;   // the flattest ground counted as a floor (0.5)
}

namespace gowc::game {
void move_events2(u8* m);                    // 0xea0ec (move_events2.cpp)
void hit_volumes_clear2(u8* hv);             // 0xe56a0 (creature2.cpp)
void creature_stand2(u8* c);                 // 0x9fa78 (creature2.cpp)
void creature_stand_flags_b177(u8* c);       // 0x99a2c (creature_flags_b177.cpp)
u32 creature_hang_probe2(u8* c, engine::Vec4* p, engine::Vec4 from, u32 mask, be<f32>* dot);   // 0x6e94c
u32 creature_land_probe2(u8* c, engine::Vec4* p, engine::Vec4 from, u32 mask, be<f32>* dot);   // 0x7054c

namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
be<f32>& f(void* base, u32 off) { return at<be<f32>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }
engine::Vec4 vec_at(u8* b) { return engine::Vec4{f(b, 0), f(b, 4), f(b, 8), f(b, 0xc)}; }

// the hit volume set's moves (+0xa8 list, each node's +8 the move, its +0x6c record): whether every one has flag 8
// in the record's byte 4 (an empty list: -1)
s32 moves_all_flag8(u8* hv) {
    const u32 head = addr_of(hv + 0xa8);
    u32 n = w(hv, 0xa8);
    if (n == head) return -1;
    u32 k = 8;
    do {
        u8* nd = p8(n);
        u8* m = p8(w(nd, 8));
        n = w(nd, 0);
        k &= p8(w(m, 0x6c))[4];
    } while (n != head);
    return k != 0 ? 1 : 0;
}
}  // namespace

// @gow2 000ae434  the step of a creature on a wall (state 0x20; not on a ledge or the flat wall, +0x16c & 0x300):
// going down (y below the old point +0x110 by more than 0.0001, or about level with +0x2d4 < 0) it tests the move for
// a landing (0x7054c, mask 0x8000000). Ground too steep (the slope at most 0x5434b0) or of surface flag 0x20 / 0x20000
// keeps it on the wall (+0x26c 0, +0x270 -1); else it lands: +0x368 bit 0x10, +0x324 0.25, +0x148 = (0.15, 1.176),
// +0x16c bit 0x80000, vel.y 0, the moves cleared (none, or all with flag 8) and it stands (0x99a2c when +0x364 has
// 0x100, else 0x9fa78). Going up with `climb` set (and +0x2d4 > 0, or a move without flag 8) it tests for a ceiling to
// hang from (0x6e94c): then +0x368 bit 0x10, +0x324 0.25, +0x15c 0, state 0x800 (low half), stance 0x7e, vel.y 0.1,
// +0x2d8 0, +0x364 bit 0x4000, the moves stamped (as creature_stand2) and, unless a body is flagged 0x08000000, the
// moves cleared when there is no current move or the owner still lives. The result is p (as the tests left it).
engine::Vec4* creature_wall_drop_step2(engine::Vec4* out, u8* c, engine::Vec4 p, s32 climb) {
    if (!(u32(w(c, 0x16c)) & 0x300)) {
        const f32 dy = f32(p.y) - f32(f(c, 0x114));
        const bool down = dy < -0.0001f || (!(dy >= 0.0001f) && f32(f(c, 0x2d4)) < 0.0f);
        if (down) {
            be<f32> dot;
            if (creature_land_probe2(c, &p, vec_at(c + 0x110), 0x08000000u, &dot) != 0) {
                if (!(f32(dot) > f32(g_005434b0)) ||
                    (u32(w(p8(u32(w(c, 0x254)) + u32(g_00576838)), 0)) & 0x20020u)) {
                    w(c, 0x26c) = 0u;
                    w(c, 0x270) = 0xffffffffu;
                } else {
                    w(c, 0x368) = u32(w(c, 0x368)) | 0x10;
                    f(c, 0x324) = 0.25f;
                    f(c, 0x148) = 0.15f;
                    f(c, 0x14c) = 1.176f;   // 0x3f96872b
                    w(c, 0x16c) = u32(w(c, 0x16c)) | 0x80000u;
                    w(c, 0xe4) = 0u;
                    u8* hv = p8(w(c, 0x1c0));
                    if (moves_all_flag8(hv) != 0) hit_volumes_clear2(hv);
                    if (u32(w(c, 0x364)) & 0x100) creature_stand_flags_b177(c);
                    else creature_stand2(c);
                }
            }
        } else if (climb != 0 && (f32(f(c, 0x2d4)) > 0.0f || moves_all_flag8(p8(w(c, 0x1c0))) == 0)) {
            be<f32> dot;
            if (creature_hang_probe2(c, &p, vec_at(c + 0x110), 0x08000000u, &dot) != 0) {
                w(c, 0x368) = u32(w(c, 0x368)) | 0x10;
                f(c, 0x324) = 0.25f;
                w(c, 0x15c) = 0u;
                w(c, 0x168) = (u32(w(c, 0x168)) & 0xffff0000u) | 0x800u;
                u8* ac = p8(w(c, 0x3b0));
                w(ac, 0xd8) = 0u;
                at<be<u16>>(ac, 0xd2) = 0x7e;
                u8* hv = p8(w(c, 0x1c0));
                f(c, 0xe4) = 0.1f;
                w(c, 0x2d8) = 0u;
                w(c, 0x364) = u32(w(c, 0x364)) | 0x4000;
                const u32 head = addr_of(hv + 0xa8);
                if (!(u32(w(p8(w(hv, 0x30)), 0x168)) & 0x2000)) {
                    for (u32 n = w(hv, 0xa8); n != head; n = w(p8(n), 0)) {
                        u8* o = p8(w(p8(n), 8));
                        const u32 now = u32(gowc::render::g_video.frame);   // (0x822664)
                        if (u32(w(o, 0x50)) != now) {
                            w(o, 0x50) = now;
                            move_events2(o);
                        }
                    }
                }
                u32 fall = u32(w(p8(w(hv, 0x44)), 0x5c)) & 0x08000000u;
                for (u32 n = w(hv, 0xa8); n != head; n = w(p8(n), 0)) fall |= u32(w(p8(w(p8(n), 8)), 0x2b0)) & 0x08000000u;
                if (!fall) {
                    u8* h2 = p8(w(c, 0x1c0));
                    if (u32(w(h2, 0xb0)) == 0 || !(f32(f(p8(w(h2, 0x30)), 0x170)) <= 0.0f)) hit_volumes_clear2(h2);
                }
            }
        }
    }
    *out = p;
    return out;
}

}  // namespace gowc::game
