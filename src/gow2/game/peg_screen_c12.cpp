// SuperMedo God of War Collection PC - decompiled GOW2: the Pegasus screen object's frame step.
#include <cmath>
#include <cstring>

#include "gowc/types.h"
#include "gow1/engine/object.h"
#include "gow1/engine/instance.h"
#include "gow1/engine/light.h"
#include "gow1/game/actor.h"
#include "gow1/render/view.h"
#include "gow1/render/video.h"

extern "C" {
extern gowc::be<gowc::s32> g_00577de8;      // the game flow's state (11: playing)
extern gowc::be<gowc::u32> g_00577968;      // the player
extern gowc::be<gowc::u32> g_00576790;      // the "GBL_Global" block (+0x1ec the climb scale, +0x320 the space scale)
extern gowc::u8 g_00822544[];               // (no size: at 0x82253c + 8, not 16-byte aligned) the two pads
extern gowc::u8 g_0058b9e4[0x40];           // the chain's start matrix (blades2.cpp)
extern gowc::u8 g_0058ba24[0x40];           // the chain's second matrix
}

namespace gowc::engine {
f32 obj_time_rate2(ObjHdr* o, s32 group);   // 0x24be88 (class3_track2.cpp)
void c13_space_set2(const Mat4* m);         // 0x28bec4 (c13_frame2.cpp)
}

namespace gowc::game {
void move_events2(u8* m);                                                                  // 0xea0ec (move_events2.cpp)
f32 stance_frame2(u8* s, f32 seek, f32 b, f32 c, f32 d, f32 e, f32 ff, f32 g, f32 h, s32 on);   // 0xcedd0
void hit_volumes_frame2(u8* hv);                                                           // 0xef69c (hit_volume2.cpp)
void hv_move_event2(u8* hv, s32 kind, u32 tgt, s32 tmove, s32 tcls, s32 thp, u32 want);     // 0xec504
void lock_on_clear2(u8* s, f32 v);                                                         // 0x11fc64 (camera_object2.cpp)
void instance_wake_parts2(engine::Instance* in, u32 all);                                  // 0x626c4 (creature2.cpp)
void actor_place_smooth2(f32 rate, u8* c, engine::Vec4 from, engine::Vec4 p, const engine::Mat4* X);   // 0x64b94
void wind_source_set2(s32 id, engine::Vec4 at, engine::Vec4 force);                        // 0x233cfc (wind2.cpp)
void screen_timer_step_c9(u8* o);         // 0x121250 (pegasus_c9.cpp)
f32 screen_speed_scale_c9();              // 0x11f5c4 (pegasus_c9.cpp)
void screen_follow_aim_c9(u8* o);         // 0x121088 (pegasus_c9.cpp)
void peg_boost_frame_c12(u8* so);                                                   // 0x121698 (peg_flight_c12.cpp)
void peg_flight_keep_off_c12(engine::Mat4* out, u8* flyer, const engine::Mat4* a, const engine::Mat4* b,
                             const engine::Mat4* c);                                // 0x123410
void peg_flight_steer_c12(engine::Mat4* out, u8* so, u8* ctl, engine::Vec4 v);      // 0x128204
void peg_flight_frame_c12(engine::Mat4* out, u8* so, u8* ctl);                      // 0x128b58
s32 peg_flight_path_step_c12(f32 scale, u8* r, u8* arg);                            // 0x1296b4
void peg_aim_step_c12(u8* so, u8* ctl);                                             // 0x127e98 (peg_lock_c12.cpp)

namespace {
be<u32>& w(void* base, u32 off) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(base) + off); }
be<f32>& f(void* base, u32 off) { return *reinterpret_cast<be<f32>*>(static_cast<u8*>(base) + off); }
u8* p8(u32 a) { return ptr<u8>(a); }
engine::Vec4 v4(u8* at) { return engine::Vec4{f(at, 0), f(at, 4), f(at, 8), f(at, 0xc)}; }
f32 rate_of(u32 hdr) { return engine::obj_time_rate2(reinterpret_cast<engine::ObjHdr*>(p8(hdr)), 0); }

// the hit volume set's moves run their events once a frame (not while its creature is dying, +0x168 0x2000)
void moves_events(u8* hv) {
    if (u32(w(p8(u32(w(hv, 0x30))), 0x168)) & 0x2000) return;
    u8* head = hv + 0xa8;
    for (u8* n = p8(u32(w(head, 0))); n != head; n = p8(u32(w(n, 0)))) {
        u8* m = p8(u32(w(n, 8)));
        if (u32(w(m, 0x50)) != u32(::gowc::render::g_video.frame)) {
            w(m, 0x50) = u32(::gowc::render::g_video.frame);
            move_events2(m);
        }
    }
}
// the set's flags (its def +0x44's +0x5c and every move's +0x2b0) within `mask`
u32 moves_flags(u8* hv, u32 mask) {
    u8* head = hv + 0xa8;
    u32 r = u32(w(p8(u32(w(hv, 0x44))), 0x5c)) & mask;
    for (u8* n = p8(u32(w(head, 0))); n != head; n = p8(u32(w(n, 0)))) r |= u32(w(p8(u32(w(n, 8))), 0x2b0)) & mask;
    return r;
}
const engine::Mat4* world_of(u8* in) {
    if (s16(u16(*reinterpret_cast<be<u16>*>(in + 0x60))) == -1) return reinterpret_cast<const engine::Mat4*>(in + 0x20);
    if (u64(*reinterpret_cast<be<u64>*>(in + 0x68)) != u64(engine::g_xform_stamp))
        engine::node_update_world(reinterpret_cast<engine::WorldNode*>(in), engine::g_xform_stamp);
    return reinterpret_cast<const engine::Mat4*>(in + 0x70);
}
void wake(u8* so, u32 in) {
    if (!(u32(w(p8(in), 0xf8)) & 1) && !u32(w(so, 0x6c8)))
        instance_wake_parts2(reinterpret_cast<engine::Instance*>(p8(in)), 1);
}
// the screen's flight frame (row 0 = row 1 x row 2; row 1 +0x468, row 2 +0x478 negated, row 3 +0x488)
void flight_frame(engine::Mat4* m, u8* so) {
    const f32 ax = f(so, 0x468), ay = f(so, 0x46c), az = f(so, 0x470), aw = f(so, 0x474);
    const f32 bx = -f32(f(so, 0x478)), by = -f32(f(so, 0x47c)), bz = -f32(f(so, 0x480)), bw = -f32(f(so, 0x484));
    const f32 v[16] = {std::fmaf(bz, ay, -(by * az)), std::fmaf(bx, az, -(bz * ax)), std::fmaf(by, ax, -(bx * ay)), 0.0f,
                       ax, ay, az, aw, bx, by, bz, bw,
                       f(so, 0x488), f(so, 0x48c), f(so, 0x490), f(so, 0x494)};
    for (u32 i = 0; i < 16; ++i) m->m[i] = v[i];
}
}  // namespace

// @gow2 0012a39c  the Pegasus screen object's frame step (once a frame: +0x688 the frame it last ran). Only while
// playing (state 11): the flyer's (+4) moves run their events, and moves flagged 0x600000 let go of the lock-on.
// Flying (no +0x68c 0x200 and the player's creature with +0x168 0x4000): the flyer's +0x1a0 state 0x40, the wave
// phase +0x6a0 and the timers stepped, the boost, the turbulence speeds (0x800: +0x6a8.. +0x10), the flight frame
// kept (+0x600) and the path stepped (0x1296b4; none: done). The flyer's frame is the lock / home frame (0x80,
// 0x128b58) or the steering frame (0x128204) with the drift where the old frame's z axis meets the new frame's
// plane; kept off the level (0x123410, its place to +0x640), the climb scaled by the GBL's +0x1ec and z dropped,
// and taken into the flight frame: the flyer's velocity (+0xe0) from it, the flyer placed (0x64b94), its moves'
// frames, the aim (moves without 0x200: 0x127e98), the light (+0x5f4) at the flyer, a health change passed on to
// the player (and its death event 0xd at 0), the wind source (+0x690) at the flyer blowing along its velocity, and
// the chain matrices and the C13 space following the flight frame. Standing: the path state cleared, the stance
// stepped by the turn speeds, the moves' frames, then with moves flagged 0x600000 the flyer's matrix follows the
// rider's matrix (+0x5d8 +0x48) through its own (+0x88, place eased by +0x198 with the offset +0x1f8 when 0x400000),
// else its +0x1a0 state 1; placed from +0x148. Either way (not on the early frame check) +0x6c0 cleared.
void peg_screen_frame_c12(u8* so) {
    if (u32(w(so, 0x688)) == u32(::gowc::render::g_video.frame)) return;
    w(so, 0x688) = u32(::gowc::render::g_video.frame);
    u8* a = p8(u32(w(so, 4)));
    if (s32(g_00577de8) == 0xb) {
        if (a && u32(w(a, 0x1c0))) {
            u8* hv = p8(u32(w(a, 0x1c0)));
            moves_events(hv);
            if (moves_flags(hv, 0x600000)) lock_on_clear2(so, 0.125f);
        }
        if (!(u32(w(so, 0x68c)) & 0x200) && (u32(w(p8(u32(w(p8(u32(g_00577968)), 4))), 0x168)) & 0x4000)) {
            // flying
            w(so, 0x1a0) = (u32(w(so, 0x1a0)) & 0xffff0000u) | 0x40;
            {
                const f32 v = f32(f(so, 0x6a0)) + rate_of(u32(w(p8(u32(w(so, 4))), 4)));
                f(so, 0x6a0) = v;
                if (!(v <= 1.0f)) f(so, 0x6a0) = v - 1.0f;
            }
            peg_boost_frame_c12(so);
            screen_timer_step_c9(so);
            const f32 k = screen_speed_scale_c9();
            if (u32(w(so, 0x68c)) & 0x800) {
                for (u32 i = 0; i < 6; ++i) {
                    const u32 t = w(so, 0x6a8 + i * 4);
                    if (!t) break;
                    f(p8(t), 0x10) = k;
                }
            }
            {
                const f32 v = f32(f(so, 0x6a4)) - rate_of(u32(w(p8(u32(w(so, 4))), 4)));
                f(so, 0x6a4) = v;
                if (!(v >= 0.0f)) f(so, 0x6a4) = 0.0f;
            }
            u8* pc2 = p8(u32(w(p8(u32(g_00577968)), 4)));
            w(pc2, 0x168) = (u32(w(pc2, 0x168)) & 0xffff0000u) | 0x4000;
            flight_frame(reinterpret_cast<engine::Mat4*>(so + 0x600), so);
            if (!peg_flight_path_step_c12(rate_of(u32(w(a, 4))) * f32(f(so, 0x698)), so + 0x30c, a)) {
                so[0x6c0] = 0;
                return;
            }
            wake(so, w(a, 4));
            engine::Mat4 A, B, M, W;
            std::memcpy(&A, so + 0x600, sizeof A);
            flight_frame(&B, so);
            u8* ctl = g_00822544;
            if (u32(w(so, 0x68c)) & 0x80) {
                peg_flight_frame_c12(&M, so, ctl);
            } else {
                // the drift: where the old frame's z axis (from its place) meets the new frame's xy plane, in the
                // new frame's axes
                const auto F = [](const engine::Mat4& m, u32 i) { return f32(m.m[i]); };
                const f32 dy0 = F(A, 13) - F(B, 13), dx0 = F(A, 12) - F(B, 12), dz0 = F(A, 14) - F(B, 14);
                const f32 dy1 = (F(A, 13) + F(A, 9)) - F(B, 13);
                const f32 dx1 = (F(A, 12) + F(A, 8)) - F(B, 12);
                const f32 dz1 = (F(A, 14) + F(A, 10)) - F(B, 14);
                const f32 e0 = std::fmaf(dz0, F(B, 10), std::fmaf(dx0, F(B, 8), dy0 * F(B, 9)));
                const f32 c0 = std::fmaf(dz0, F(B, 2), std::fmaf(dx0, F(B, 0), dy0 * F(B, 1)));
                const f32 u0 = std::fmaf(dz0, F(B, 6), std::fmaf(dx0, F(B, 4), dy0 * F(B, 5)));
                const f32 e1 = std::fmaf(dz1, F(B, 10), std::fmaf(dx1, F(B, 8), dy1 * F(B, 9))) - e0;
                const f32 u1 = std::fmaf(dz1, F(B, 6), std::fmaf(dx1, F(B, 4), dy1 * F(B, 5))) - u0;
                const f32 c1 = std::fmaf(dz1, F(B, 2), std::fmaf(dx1, F(B, 0), dy1 * F(B, 1))) - c0;
                const f32 t = -e0 / e1;
                const engine::Vec4 v{std::fmaf(t, c1, c0), std::fmaf(t, u1, u0), std::fmaf(e1, t, e0),
                                     std::fmaf(t, 0.0f, 0.0f)};
                peg_flight_steer_c12(&M, so, ctl, v);
            }
            screen_follow_aim_c9(so);
            {
                engine::Mat4 K;
                peg_flight_keep_off_c12(&K, so, reinterpret_cast<const engine::Mat4*>(p8(u32(w(a, 4)) + 0x20)), &M, &B);
                M = K;
            }
            f(so, 0x640) = f32(M.m[12]);
            f(so, 0x644) = f32(M.m[13]);
            f(so, 0x64c) = f32(M.m[15]);
            f(so, 0x648) = f32(M.m[14]);
            M.m[14] = f32(M.m[14]) * 0.0f;
            M.m[13] = (1.0f / f32(f(p8(u32(g_00576790)), 0x1ec))) * f32(M.m[13]);
            render::mat4_mul(&W, &M, &B);
            const f32 wx = W.m[12], wy = W.m[13], wz = W.m[14], ww = W.m[15];
            {
                const f32 r = rate_of(u32(w(a, 4)));
                if (r <= 0.0f) {
                    for (u32 i = 0; i < 4; ++i) f(a, 0xe0 + i * 4) = 0.0f;
                } else {
                    const f32 dx = wx - f32(f(so, 0x148)), dy = wy - f32(f(so, 0x14c));
                    const f32 dz = wz - f32(f(so, 0x150)), dw = ww - f32(f(so, 0x154));
                    const f32 r2 = rate_of(u32(w(a, 4)));
                    f(a, 0xe0) = dx / r2;
                    f(a, 0xe8) = dz / r2;
                    f(a, 0xec) = dw / r2;
                    f(a, 0xe4) = dy / r2;
                }
            }
            {
                const engine::Vec4 from = v4(so + 0xb8);
                const engine::Mat4 X = W;
                actor_place_smooth2(rate_of(u32(w(so, 0x3c))), so + 0x38, from, engine::Vec4{wx, wy, wz, ww}, &X);
            }
            u8* hv = p8(u32(w(a, 0x1c0)));
            if (hv) {
                hit_volumes_frame2(hv);
                hv = p8(u32(w(a, 0x1c0)));
            }
            if (!moves_flags(hv, 0x200)) peg_aim_step_c12(so, ctl);
            if (u32(w(so, 0x5f4))) {
                const engine::Mat4* wm = world_of(p8(u32(w(a, 4))));
                engine::light_set_pos(reinterpret_cast<engine::Light*>(p8(u32(w(so, 0x5f4)))),
                                      engine::Vec4{wm->m[12], wm->m[13], wm->m[14], wm->m[15]});
            }
            {
                const f32 hn = f(a, 0x174), ho = f(a, 0x170);
                if (hn != ho) {
                    u8* pl = p8(u32(w(p8(u32(g_00577968)), 4)));
                    engine::actor_set_164(reinterpret_cast<engine::Actor*>(a), hn);
                    engine::vcall<void>(pl, 10, f32(hn - ho));
                    if (f32(f(pl, 0x170)) <= 0.0f) hv_move_event2(p8(u32(w(so, 0x1f8))), 0xd, 0, -1, -1, 0, 0);
                }
            }
            {
                u8* fl = p8(u32(w(so, 4)));
                f32 vy = f(fl, 0xe4), vx = f(fl, 0xe0), vz = f(fl, 0xe8);
                const f32 vw = f(fl, 0xec);
                const f32 l = std::sqrt(std::fmaf(vz, vz, std::fmaf(vx, vx, vy * vy)));
                if (l != 0.0f) {
                    const f32 k2 = 1.0f / l;
                    vz *= k2;
                    vx *= k2;
                    vy *= k2;
                }
                wind_source_set2(s32(u32(w(so, 0x690))), engine::Vec4{wx, wy, wz, 320.0f},
                                 engine::Vec4{vx * -800.0f, vy * -800.0f, vz * -800.0f, vw * -800.0f});
            }
            {
                // the chain matrices: the second = the flight place's translation times the inverse of the first,
                // the first = that translation; then the C13 space at the place scaled by the GBL's +0x320
                const f32 pw = f(so, 0x494), px = f(so, 0x488), pz = f(so, 0x490), py = f(so, 0x48c);
                engine::Mat4 T, inv, out;
                for (u32 i = 0; i < 16; ++i) T.m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
                T.m[12] = px;
                T.m[13] = py;
                T.m[14] = pz;
                T.m[15] = pw;
                render::mat4_inverse_affine(&inv, reinterpret_cast<const engine::Mat4*>(g_0058b9e4));
                render::mat4_mul(&out, &T, &inv);
                std::memcpy(g_0058ba24, &out, 0x40);
                std::memcpy(g_0058b9e4, &T, 0x40);
                const f32 s = f(p8(u32(g_00576790)), 0x320);
                T.m[15] = 1.0f;
                T.m[14] = s * pz;
                T.m[12] = s * px;
                T.m[13] = s * py;
                engine::c13_space_set2(&T);
            }
        } else {
            // standing
            wake(so, w(so, 0x3c));
            u8* ps = so + 0x30c;
            w(ps, 0x1fc) = 1u;
            w(ps, 0x200) = 0u;
            for (u32 o = 0x1cc; o <= 0x1f0; o += 4) w(ps, o) = 0u;
            for (u32 o = 0x204; o <= 0x238; o += 4) w(ps, o) = 0u;
            u8* hv = p8(u32(w(a, 0x1c0)));
            u8* st = engine::vcall<u8*>(a, 13);
            if (!hv || !st) {
                so[0x6c0] = 0;
                return;
            }
            *reinterpret_cast<be<u16>*>(st + 0xd2) = u16(0);
            w(st, 0xd8) = 0u;
            s32 on = 1;
            if (const u32 cur = w(hv, 0xb0)) on = (p8(u32(w(p8(cur), 0x6c)))[4] >> 3) & 1;
            stance_frame2(st, -1.0f, -f32(f(so, 0x668)), f(so, 0x664), 0.0f, 0.0f, 0.0f,
                          f32(f(so, 0x4e8)) * f32(f(so, 0x698)), f(a, 0x160), on);
            hit_volumes_frame2(hv);
            if (u32(w(so, 0x5f4)))
                engine::light_set_pos(reinterpret_cast<engine::Light*>(p8(u32(w(so, 0x5f4)))), v4(so + 0xb8));
            moves_events(hv);
            if (!moves_flags(hv, 0x600000)) {
                w(so, 0x1a0) = (u32(w(so, 0x1a0)) & 0xffff0000u) | 1;
            } else {
                moves_events(hv);
                f32 ox = 0.0f, ow = 0.0f, oz = 0.0f, oy = 0.0f;
                if (moves_flags(hv, 0x400000)) {
                    u8* off = p8(u32(w(so, 0x1f8)));
                    ox = f(off, 0);
                    ow = f(off, 0xc);
                    oz = f(off, 8);
                    oy = f(off, 4);
                }
                engine::Mat4 R, T;
                std::memcpy(&R, p8(u32(w(so, 0x5d8)) + 0x48), sizeof R);
                render::mat4_mul(&T, &R, reinterpret_cast<const engine::Mat4*>(so + 0x88));
                const f32 k = f(so, 0x198);
                const f32 nx = std::fmaf(f32(T.m[12]) - f32(f(so, 0xb8)), k, ox) + f32(f(so, 0xb8));
                const f32 ny = std::fmaf(f32(T.m[13]) - f32(f(so, 0xbc)), k, oy) + f32(f(so, 0xbc));
                const f32 nz = std::fmaf(f32(T.m[14]) - f32(f(so, 0xc0)), k, oz) + f32(f(so, 0xc0));
                const f32 nw = std::fmaf(f32(T.m[15]) - f32(f(so, 0xc4)), k, ow) + f32(f(so, 0xc4));
                for (u32 i = 0; i < 12; ++i) f(so, 0x88 + i * 4) = f32(T.m[i]);
                f(so, 0xb8) = nx;
                f(so, 0xbc) = ny;
                f(so, 0xc0) = nz;
                f(so, 0xc4) = nw;
            }
            const engine::Mat4 X = *reinterpret_cast<const engine::Mat4*>(so + 0x88);
            const engine::Vec4 from = v4(so + 0x148), p = v4(so + 0xb8);
            actor_place_smooth2(rate_of(u32(w(so, 0x3c))), so + 0x38, from, p, &X);
        }
    }
    so[0x6c0] = 0;
}

}  // namespace gowc::game

extern "C" {
extern gowc::u8 g_0058dc30[0xec];   // the Pegasus table (unit_inits.cpp): +4 the screen object
}
namespace gowc::game { void ai_actor_init2(gowc::u8* o, gowc::u8* src, gowc::s32 site, gowc::u32 hash, gowc::u8 tag); }   // 0x82dd8 (ai_actor_init_b179.cpp)

namespace gowc::engine {
void* find_named2(const char* name, u8* level);   // 0x23301c (named_find.cpp)
void* find_named(const char* name);               // 0x2b27b4 (class_loader.cpp)
u32 name_hash(const char* s, u32 seed);           // 0x2aa6b4
}

namespace gowc::game {
void anim_ctl_reset2(u8* ac);                     // 0xcf5a4 (creature2.cpp)
void actor_tree_deactivate_10_2(u8* a);           // 0x66144 (creature2.cpp)
void instance_sleep_parts2(engine::Instance* in); // 0x62588 (creature2.cpp)
void set_1f4_c7(u8* o, u32 v);                    // 0x11f428 (vslots_c7.cpp)
void camera_shake_reset2();                       // 0x28da0c (hero_stats2.cpp)
void screen_turbulence_toggle2(u8* s);            // 0x11fa40 (pegasus_force2.cpp)
u32 body_find_named2(u8* body, u32 hash);         // 0xe3bcc (enemy1_2.cpp)
void hit_volumes_set2(f32 t, void* hv, u8* set, u32 now);   // 0xec2e0 (creature2.cpp)
void hv_take_set2(u8* hv, const u8* set, u32 id);           // 0xec328 (hit_volume2.cpp)

namespace {
void identity_at(u8* m) {
    for (u32 i = 0; i < 16; ++i) f(m, i * 4) = (i % 5 == 0) ? 1.0f : 0.0f;
}
}  // namespace

// @gow2 0012bcd0  the screen object `so` mounted on the Pegasus ("CRT_Pegasus"; 0x82dd8 with `arg`): its instance's
// +0xec bit 0, the turbulence slots +0x6a8.. cleared, its anim control reset, +0x68c 0x800 off; its health top (+0x1ac,
// the larger of the def's first two table values) and its +0x164 value. Mode 1: no rider (+8 0), placed at its
// instance; else the turbulence toggled while off, the player as rider (+8 the player's +8, the creature's +0x168 low
// half 0x4000, its class 0x10 tree off). Then: its parts asleep, the Pegasus table's +4 = so, the light / projection
// camera / target icon (made and activated; shown, bit 0 of +4) found; the turn speeds, timers, place and drift
// reset, the path state cleared (its +0x1f4 = `v`), no lock, the camera shakes, the chain matrices and the flight
// frame identity. With `hash`: the flyer's hit volumes take that named set at once (t -1), else their own entry
// with that id (a set 0x5ff, half 1.0 at +0x12).
void peg_mount_c12(u8* so, u32 arg, s16 mode, s16 v, u32 hash) {
    static const char kName[] = "CRT_Pegasus";
    ai_actor_init2(so, p8(arg), -1, engine::name_hash(kName, 0), 0);
    u8* def = static_cast<u8*>(engine::find_named2(kName, nullptr));
    u8* in = p8(u32(w(so, 0x3c)));
    w(in, 0xec) = u32(w(in, 0xec)) | 1;
    for (u32 i = 0; i < 6; ++i) w(so, 0x6a8 + i * 4) = 0u;
    anim_ctl_reset2(engine::vcall<u8*>(so, 10));
    w(so, 0x68c) = u32(w(so, 0x68c)) & ~0x800u;
    {
        const u32 off = w(def, 8);
        u8* tab = off ? def + 8 + off : nullptr;
        const f32 a = f(tab, 4), b = f(tab, 0);
        f(so, 0x1ac) = (b < a) ? a : b;
        engine::actor_set_164(reinterpret_cast<engine::Actor*>(so + 0x38), f(tab, 0));
    }
    if (mode == 1) {
        w(so, 8) = 0u;
        engine::actor_set_xform(reinterpret_cast<engine::Actor*>(so + 0x38), world_of(p8(u32(w(so, 0x3c)))));
    } else {
        if (!(u32(w(so, 0x68c)) & 0x800)) screen_turbulence_toggle2(so);
        u8* pl = p8(u32(g_00577968));
        w(so, 8) = u32(w(pl, 8));
        u8* pc = p8(u32(w(p8(u32(g_00577968)), 4)));
        w(pc, 0x168) = (u32(w(pc, 0x168)) & 0xffff0000u) | 0x4000;
        actor_tree_deactivate_10_2(p8(u32(w(p8(u32(g_00577968)), 4))));
    }
    instance_sleep_parts2(reinterpret_cast<engine::Instance*>(p8(u32(w(p8(u32(w(so, 4))), 4)))));
    *reinterpret_cast<be<u32>*>(g_0058dc30 + 4) = addr_of(so);
    w(so, 0x5f4) = addr_of(engine::find_named("PegasusLight"));
    w(so, 0x5f8) = addr_of(engine::find_named("RCM_PegProjCam"));
    u8* icon = nullptr;
    if (auto* t = static_cast<engine::ObjHdr*>(engine::find_named("goTargetIcon"))) {
        icon = engine::vcall<u8*>(engine::obj_class_of(t), 5, t);
        auto* ih = reinterpret_cast<engine::ObjHdr*>(icon);
        engine::vcall<void>(engine::obj_class_of(ih), 6, ih);
    }
    w(so, 0x5fc) = addr_of(icon);
    *reinterpret_cast<be<u16>*>(icon + 4) = u16(u16(*reinterpret_cast<be<u16>*>(icon + 4)) | 1);
    f(so, 0x668) = 0.0f;
    f(so, 0x664) = 0.0f;
    f(so, 0x698) = 1.0f;
    f(so, 0x69c) = 0.0f;
    f(so, 0x680) = 0.0f;
    f(so, 0x640) = 0.0f;
    f(so, 0x64c) = 1.0f;
    f(so, 0x644) = 0.0f;
    f(so, 0x648) = 0.0f;
    for (u32 i = 0; i < 4; ++i) f(so, 0x650 + i * 4) = 0.0f;
    u8* ps = so + 0x30c;
    w(ps, 0x1fc) = 1u;
    w(ps, 0x1f0) = 0u;
    for (u32 o = 0x1cc; o <= 0x1ec; o += 4) f(ps, o) = 0.0f;
    for (u32 o = 0x200; o <= 0x238; o += 4) w(ps, o) = 0u;
    set_1f4_c7(ps, u32(s32(v)));
    w(so, 0x694) = 0u;
    camera_shake_reset2();
    identity_at(g_0058ba24);
    identity_at(g_0058b9e4);
    identity_at(so + 0x600);
    if (!hash) return;
    u8* hv = p8(u32(w(so, 0x1f8)));
    if (const u32 set = body_find_named2(hv, hash)) {
        hit_volumes_set2(-1.0f, hv, p8(set), 1);
        return;
    }
    alignas(8) u8 blk[0x28] = {};
    *reinterpret_cast<be<u32>*>(blk + 8) = 0x5ffu;
    *reinterpret_cast<be<u16>*>(blk + 0x12) = u16(0x3c00);
    hv_take_set2(hv, blk, hash);
}

}  // namespace gowc::game
