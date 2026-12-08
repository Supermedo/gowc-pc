// SuperMedo God of War Collection PC - decompiled GOW2: the creature's move step (0x3a426c, called from
// creature_update2 with the frame's time rate; GOW1 has it inline in rope::creature_update 0x886b4, the part
// after creature_react_to_hit) and its small helpers: the frame finished (0x9d7e0), the hit volumes' flag reads
// (0x3a2334 / 0x3a26a0 / 0x3a25b8), the instance transform set (0x3a2788) and the half-rate bookkeeping
// (0x997e0 / 0x99850 / 0x99978).
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "gow1/engine/object.h"
#include "gow1/render/video.h"
#include "gow1/render/view.h"
#include "gow1/game/actor.h"
#include "gow1/foe/actor_util.h"
#include "gow1/core/quat.h"
#include "gow1/core/trig.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577518;      // the object handle table (12-byte entries: +8 the handle, +0x10 the object)
extern gowc::be<gowc::u16> g_00577ac4[2];   // the half-rate creatures: [0] on the even frames, [1] on the odd ones
extern gowc::u8 g_0058da88[];               // SCR_IcarusWingsVisual's state (+0x4d state, +0x4e held off; the "rumble" names below are wrong: see HANDOFF b161)
extern gowc::be<gowc::u32> g_0057685c;      // a material's effect value's offset
extern gowc::be<gowc::u32> g_00576838;      // the surface flag table's offset (added to +0x254 / +0x258)
extern gowc::be<gowc::u32> g_0057684c;      // a material's wall reach value's offset
extern gowc::u8 g_0056bc90[];               // the player vars (+0x28 the far distance)
extern gowc::be<gowc::f32> g_0056baf0;      // the frame step (60ths)
extern gowc::be<gowc::f32> g_0056bafc[];    // the time-scale groups' rates
extern gowc::be<gowc::u32> g_00576790;      // the "GBL_Global" block (+0x38..+0x48 the hurt anim speeds)
// not decompiled yet (GOW2)
extern gowc::be<gowc::u32> g_00577968;      // the player
}

namespace gowc::game { gowc::engine::Vec4* screen_hold_point_c10(gowc::engine::Vec4* out, gowc::u8* cam, gowc::u8* c); }   // 0x12b6f8 (pegasus_cams_c10.cpp)
namespace gowc::game { void bound_object_stop2(gowc::u8* s); }   // 0x114530 (hero_stats2.cpp)
namespace gowc::game { void bound_object_bring_out2(gowc::u8* s, gowc::u32 follow); }   // 0x11473c (hero_stats2.cpp): the Icarus wings brought out
namespace gowc::game { void creature_land2(gowc::u8* c, gowc::f32 rate, gowc::u32 how); }   // 0x99e68 (creature2.cpp)
namespace gowc::game {
engine::Vec4* creature_move_to2(f32 rate, engine::Vec4* out, u8* c, engine::Vec4 p, s32 snap, s32 set_state,
                                s32 ledge);   // 0xa03dc (creature_step2.cpp)
}
namespace gowc::engine {
struct Instance;
void instance_set_time_group2(Instance* in, s16 group);   // 0x24c484 (instance2.cpp)
void* find_named_hash2(u32 hash, u8* level);               // 0x232f44 (named_find.cpp)
void anim_player_update2(Obj* anim);                       // 0x20e67c (class3_track2.cpp)
}  // namespace gowc::engine

namespace gowc::game {
void hit_volumes_frame2(u8* hv);   // 0xef69c (hit_volume2.cpp)
f32 stance_frame2(u8* s, f32 seek, f32 b, f32 c, f32 d, f32 e, f32 ff, f32 g, f32 h, s32 on);   // 0xcedd0 (stance2.cpp)
void creature_fall_move2(u8* c);   // 0xb1498 (creature_jump2.cpp)
void creature_aim_joint2(u8* c);   // 0x6ce10 (creature_aim2.cpp)
void aura_frame2(u8* a, f32 scale);   // 0xd3224 (creature_aura2.cpp)
void move_events2(u8* m);                                // 0xea0ec (move_events2.cpp)
void creature_drive2(f32 rate, u8* c, engine::Vec4 push, engine::Vec4 ground);   // 0x3a3010 (creature_drive2.cpp)
engine::Vec4* creature_ride2(engine::Vec4* out, u8* c, engine::Vec4 v);           // 0x6eeb0 (creature_drive2.cpp)
void actor_place_smooth2(f32 rate, u8* c, engine::Vec4 from, engine::Vec4 to, const engine::Mat4* X);   // 0x64b94 (creature_drive2.cpp)
void hit_volumes_reset2(u8* hv);                         // 0xe5704 (creature2.cpp)
void anim_ctl_reset2(u8* ac);                            // 0xcf5a4 (creature2.cpp)
void actor_untie2(u8* a);                                // 0x6226c (creature2.cpp)
void creature_stand2(u8* c);                             // 0x9fa78 (creature2.cpp)
void creature_settle2(u8* c);                            // 0x99ac8 (creature2.cpp)
u8* screen_obj2();                                       // 0x11f528 (camera_object2.cpp)
void screen_rider_place_c9();                            // 0x1215ec (pegasus_c9.cpp)
void hero_cam_follow_place2(const engine::Mat4* from, const engine::Mat4* to, const char* volume);   // 0x59b70

namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
be<f32>& f(void* base, u32 off) { return at<be<f32>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }
engine::Mat4* m4(void* p) { return static_cast<engine::Mat4*>(p); }

// the object of a live handle (top 3 bits clear, the table entry still holding it), else null
u8* handle_obj(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    u8* e = p8(u32(g_00577518) + (h & 0x1ff) * 12);
    return u32(w(e, 8)) == h ? p8(u32(w(e, 0x10))) : nullptr;
}

// the hit volumes' current move (+0xb0) flags byte (+0x6c record, byte i)
u8 move_byte(u8* hv, u32 i, u8 none) {
    const u32 m = w(hv, 0xb0);
    return m ? p8(u32(w(p8(m), 0x6c)))[i] : none;
}

// the hit volumes' moves' flag bits in `mask` (the current move +0x44's +0x5c and each listed one's +0x2b0)
u32 hv_flags(u8* hv, u32 mask) {
    u32 fl = u32(w(p8(u32(w(hv, 0x44))), 0x5c)) & mask;
    u8* head = hv + 0xa8;
    for (u8* n = p8(u32(w(head, 0))); n != head; n = p8(u32(w(n, 0)))) fl |= u32(w(p8(u32(w(n, 8))), 0x2b0)) & mask;
    return fl;
}

// the creature's hit volumes (+0x1c0) +0x10 vector set
void hv_vec(u8* c, u32 off, f32 x, f32 y, f32 z, f32 ww) {
    u8* v = p8(u32(w(c, 0x1c0))) + off;
    f(v, 0) = x, f(v, 4) = y, f(v, 8) = z, f(v, 0xc) = ww;
}

engine::Vec4 vec_at(u8* p) { return engine::Vec4{f32(f(p, 0)), f32(f(p, 4)), f32(f(p, 8)), f32(f(p, 0xc))}; }

void place_smooth(f32 rate, u8* c, engine::Vec4 to) {
    const engine::Mat4 xf = *m4(c + 0x50);
    actor_place_smooth2(rate, c, vec_at(c + 0x80), to, &xf);
}
}  // namespace

// a half float (no denormals) as a float
static f32 half_f32(u16 v) {
    const u32 bits = ((u32(v) << 16) & 0x80000000u) | ((u32(v) << 13) & 0x0fffe000u);
    return std::bit_cast<f32>(bits) / std::bit_cast<f32>(0x07800000u);
}

// @gow2 00067efc  (GOW1 creature_update's ground push) the push of the ground under the creature: standing (+0x168 1
// / 2) on a material (+0x254) whose effect (named by its +0x57685c word) has a push (half floats +0x24 / +0x28):
// x / z * 16 per frame; on a wall (0x30, material +0x258): the effect's +0x24 push along the transform's rows 0 and
// 1 (GOW2 reads +0x24 for both)
engine::Vec4* creature_ground_push2(engine::Vec4* out, u8* c) {
    out->x = 0.0f, out->y = 0.0f, out->z = 0.0f, out->w = 0.0f;
    const u32 st = w(c, 0x168);
    auto effect = [](u32 mat) -> u8* {
        if (!mat) return nullptr;
        return static_cast<u8*>(engine::find_named_hash2(w(p8(mat + u32(g_0057685c)), 0), nullptr));
    };
    if ((st & 1) || (st & 2)) {
        u8* e = effect(w(c, 0x254));
        if (!e) return out;
        const f32 a = half_f32(at<be<u16>>(e, 0x24)), b = half_f32(at<be<u16>>(e, 0x28));
        if (a == 0.0f && b == 0.0f) return out;
        const f32 k = f32(g_0056bafc[0]) * f32(g_0056baf0);
        out->w = 0.0f, out->y = 0.0f;
        out->z = k * (b * 16.0f);
        out->x = k * (a * 16.0f);
    } else if (st & 0x30) {
        u8* e = effect(w(c, 0x258));
        if (!e) return out;
        const f32 a = half_f32(at<be<u16>>(e, 0x24)), b = half_f32(at<be<u16>>(e, 0x24));
        if (a == 0.0f && b == 0.0f) return out;
        const f32 k = f32(g_0056bafc[0]) * f32(g_0056baf0);
        u8* m = c + 0x50;
        f32 r[4];
        for (u32 i = 0; i < 4; ++i)
            r[i] = std::fmaf(k, (a * f32(f(m, i * 4))) * 16.0f, k * ((b * f32(f(m, 0x10 + i * 4))) * 16.0f));
        out->x = r[0], out->y = r[1], out->z = r[2], out->w = r[3];
    }
    return out;
}

// @gow2 003a2084  a 4x4 matrix copied (dst, src)
void mat4_copy2(u8* dst, const u8* src) {
    for (u32 i = 0; i < 0x40; i += 4) w(dst, i) = u32(at<be<u32>>(const_cast<u8*>(src), i));
}

// @gow2 003a2118  (x, y, z) made unit length (unchanged when 0); w kept
engine::Vec4* vec3_normalize2(engine::Vec4* out, engine::Vec4 v) {
    const f32 x = v.x, y = v.y, z = v.z;
    const f32 len = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y)));
    out->w = v.w;
    if (len == 0.0f) {
        out->z = z, out->y = y, out->x = x;
        return out;
    }
    const f32 k = 1.0f / len;
    out->z = k * z, out->x = k * x, out->y = k * y;
    return out;
}

// @gow2 003a2048  a vector divided by s
engine::Vec4* vec4_div2(f32 s, engine::Vec4* out, const engine::Vec4* v) {
    const f32 x = f32(v->x) / s, y = f32(v->y) / s, z = f32(v->z) / s, ww = f32(v->w) / s;
    out->x = x, out->z = z, out->w = ww, out->y = y;
    return out;
}

// @gow2 003a2334  the hit volumes' moves run their events once this frame (unless the owner is dying)
void hv_events2(u8* hv) {
    if (u32(w(p8(u32(w(hv, 0x30))), 0x168)) & 0x2000) return;
    u8* head = hv + 0xa8;
    for (u8* n = p8(u32(w(head, 0))); n != head; n = p8(u32(w(n, 0)))) {
        u8* m = p8(u32(w(n, 8)));
        const u32 frame = u32(render::g_video.frame);   // (0x822664)
        if (u32(w(m, 0x50)) != frame) {
            w(m, 0x50) = frame;
            move_events2(m);
        }
    }
}

// @gow2 003a26a0  after the events: the moves' flags 0x600000 (held)
s32 hv_held2(u8* hv) {
    hv_events2(hv);
    return s32(hv_flags(hv, 0x600000u));
}

// @gow2 003a25b8  after the events: the moves' flag 0x8000000 (keep the velocity)
s32 hv_keep_vel2(u8* hv) {
    hv_events2(hv);
    return s32(hv_flags(hv, 0x8000000u));
}

// @gow2 003a23c4  the quaternion of a matrix's rotation rows
void mat4_quat2(be<f32>* q, const u8* m) { math::mat3_to_quat(q, reinterpret_cast<const be<f32>*>(m)); }

// @gow2 003a2788  the creature's instance (+4) transform set from four rows (row 3's w forced to 1), its stamp
// renewed (the world matrix is due again unless parented)
void creature_inst_set_xform2(u8* c, const f32* rows) {
    u8* in = p8(u32(w(c, 4)));
    for (u32 i = 0; i < 15; ++i) f(in, 0x20 + i * 4) = rows[i];
    f(in, 0x5c) = 1.0f;
    const u64 stamp = u64(engine::g_xform_stamp) + 1;
    engine::g_xform_stamp = stamp;
    at<be<u64>>(in, 0x68) = s16(at<be<u16>>(in, 0x60)) == -1 ? stamp : 0u;
}

// @gow2 000a4a50  the player out of moves: a running rumble (0x58da88 +0x4d, not held +0x4e) stops
void creature_moves_none2(u8* c) {
    if (!(u32(w(c, 0x16c)) & 0x200000)) return;
    if (g_0058da88[0x4e] == 0 && g_0058da88[0x4d] != 0) bound_object_stop2(g_0058da88);
}

// @gow2 00114388  the rumble's level: its +0x18 record's +0x22 half
void rumble_set_level2(u8* r, u32 level) { at<be<u16>>(p8(w(r, 0x18)), 0x22) = u16(level); }

// @gow2 00114428  the rumble's step i (0..5) of the GBL block's +0x324 table (+0x14 + 4 * i), else 1
f32 rumble_step2(u8* /*r*/, s32 i) {
    if (u32(i) > 5) return 1.0f;   // (0x53c4f0)
    return f(p8(u32(g_00576790) + 0x324), 0x14 + u32(i) * 4);
}

// @gow2 00114ec8  the rumble's strength (+8) for x of y: by the table's +0x2c..+0x34 ramp (+0x30 below +0x2c), scaled
// by +0x38 when x is within half of +0x3c / y of a step
void rumble_strength2(u8* r, f32 x, f32 y) {
    u8* b = p8(u32(g_00576790) + 0x324);
    const f32 lo = f(b, 0x2c);
    if (lo <= x) f(r, 8) = ((x - lo) / (1.0f - lo)) * f32(f(b, 0x34));
    else f(r, 8) = f32(f(b, 0x30));
    const f32 half = (f32(f(b, 0x3c)) / y) * 0.5f;   // (0x53c52c)
    for (s32 i = 0; i <= 5; ++i) {
        const f32 v = rumble_step2(r, i);
        if (v - half < x && half + v > x) {
            f(r, 8) = f32(f(r, 8)) * f32(f(b, 0x38));
            return;
        }
    }
}

// @gow2 000a4aa4  the fall's end: +0x3e4 = -1, +0x3e0 = 0, +0x368 bit 3 off and 0x80000 on, +0x364 0x2078 off, the
// move kind 0x1000 (+0x168 low half); the player's (0x577968 +4) rumble 0x58da88 let go (0x11473c); the animation
// controller's +0xd8 = 0 and +0xd2 = 100
void creature_fall_end2(u8* c) {
    f(c, 0x3e4) = -1.0f;   // (0x53ab68)
    w(c, 0x368) = (u32(w(c, 0x368)) & ~8u) | 0x80000u;
    w(c, 0x3e0) = 0u;
    w(c, 0x364) = u32(w(c, 0x364)) & 0xffffdf87u;
    w(c, 0x168) = (u32(w(c, 0x168)) & 0xffff0000u) | 0x1000u;
    const u32 pl = g_00577968;
    if (pl && u32(w(p8(pl), 4)) == addr_of(c)) bound_object_bring_out2(g_0058da88, 0);
    u8* ac = p8(w(c, 0x3b0));
    w(ac, 0xd8) = 0u;
    at<be<u16>>(ac, 0xd2) = u16(100);
}

// @gow2 000a4b84  the fall's timer (+0x3e0, by the template's +0x94): in the fall move (+0x168 0x1000) the creature
// lands (how 6 with +0x3a8 0x10000 once the timer is over, 2 without it) and the timer runs on, the rumble's level the
// first step (0x114428) the timer crossed (0 at the start) and its strength set; otherwise, not in the 0x8000 move nor
// +0x368 0x100000, in the 4 / 8 moves with every animation part's +0x6c +4 flag 8: falling faster than the template's
// +0xb0 * 16 (+0xb4 with +0x16c 0x1000000) with +0x3a8 0x10000 times the fall (else -10000 / 0), past +0xb8 (+0xbc)
// the fall ends (0xa4aa4) with +0x368 0x100000 (and +0x16c 0x1000000 on the first) and velocity y 0. Otherwise
// the timer is cleared and creature_moves_none2 runs. Checked against the asm.
void creature_fall_timer2(f32 rate, u8* c) {
    const u32 st = w(c, 0x168);
    if (st & 0x1000) {
        const f32 was = f32(f(c, 0x3e0)) / f32(f(p8(w(c, 0x3ac)), 0x94));
        const bool flag = (u32(w(c, 0x3a8)) & 0x10000) != 0;
        if (was >= 1.0f) creature_land2(c, rate, flag ? 6 : 2);
        else if (!flag) creature_land2(c, rate, 2);
        const f32 t = rate + f32(f(c, 0x3e0));
        f(c, 0x3e0) = t;
        const f32 now = t / f32(f(p8(w(c, 0x3ac)), 0x94));
        if (was != 0.0f) {
            for (s32 i = 0; i <= 5; ++i) {
                const f32 v = rumble_step2(g_0058da88, i);
                if (was < v && now >= v) {
                    rumble_set_level2(g_0058da88, u32(i + 1) & 0xffff);
                    break;
                }
            }
        } else {
            rumble_set_level2(g_0058da88, 0);
        }
        rumble_strength2(g_0058da88, now, f(p8(w(c, 0x3ac)), 0x94));
        return;
    }
    auto none = [&] {
        w(c, 0x3e0) = 0u;
        creature_moves_none2(c);
    };
    if ((st & 0x8000) || (u32(w(c, 0x368)) & 0x100000) || (!(st & 4) && !(st & 8))) return none();
    {
        u8* head = p8(w(c, 0x1c0)) + 0xa8;
        u32 all = 8;
        bool any = false;
        for (u8* n = p8(w(head, 0)); n != head; n = p8(w(n, 0))) {
            any = true;
            all &= p8(w(p8(w(n, 8)), 0x6c))[4];
        }
        if (any && !all) return none();
    }
    u8* tpl = p8(w(c, 0x3ac));
    const bool first = !(u32(w(c, 0x16c)) & 0x1000000);
    const f32 lim = f32(f(tpl, first ? 0xb0 : 0xb4)) * 16.0f;   // (0x53ab74)
    if (!(f32(f(c, 0xe4)) < lim)) {
        if (!first) w(c, 0x3e0) = 0u;
        creature_moves_none2(c);
        return;
    }
    if (!(u32(w(c, 0x3a8)) & 0x10000)) {
        f(c, 0x3e0) = first ? -10000.0f : 0.0f;   // (0x53ab78 / 0x53ab7c)
        creature_moves_none2(c);
        return;
    }
    const f32 t = rate + f32(f(c, 0x3e0));
    f(c, 0x3e0) = t;
    if (!(f32(f(tpl, first ? 0xb8 : 0xbc)) < t)) {
        creature_moves_none2(c);
        return;
    }
    creature_fall_end2(c);
    w(c, 0x368) = u32(w(c, 0x368)) | 0x100000u;
    if (first) w(c, 0x16c) = u32(w(c, 0x16c)) | 0x1000000u;
    w(c, 0xe4) = 0u;
}

// @gow2 000997e0  a half-rate creature (template +0xe flag 0x10) takes the emptier of the two frame groups
// (0x577ac4): the even one sets +0x368 0x18000, the odd one clears it; either way +0x364 0x40000
void creature_half_rate_join2(u8* c) {
    if (u16(g_00577ac4[0]) <= u16(g_00577ac4[1])) {
        w(c, 0x368) = u32(w(c, 0x368)) | 0x18000u;
        g_00577ac4[0] = u16(u16(g_00577ac4[0]) + 1);
    } else {
        w(c, 0x368) = u32(w(c, 0x368)) & ~0x18000u;
        g_00577ac4[1] = u16(u16(g_00577ac4[1]) + 1);
    }
    w(c, 0x364) = u32(w(c, 0x364)) | 0x40000u;
}

// @gow2 00099850  a half-rate creature leaves its frame group
void creature_half_rate_leave2(u8* c) {
    if (!(u16(at<be<u16>>(p8(u32(w(c, 0x3ac))), 0xe)) & 0x10)) return;
    if (!(u32(w(c, 0x364)) & 0x40000)) return;
    be<u16>& n = (u32(w(c, 0x368)) & 0x10000) ? g_00577ac4[0] : g_00577ac4[1];
    if (u16(n) != 0) n = u16(u16(n) - 1);
    w(c, 0x364) = u32(w(c, 0x364)) & ~0x40000u;
}

// @gow2 00099978  the pending velocity (+0xf0) taken: whole with +0x16c 0x4000000, else x / z set and y added;
// +0x16c 0x6000000 cleared
void creature_take_velocity2(f32 /*rate*/, u8* c) {
    if (u32(w(c, 0x16c)) & 0x4000000) {
        for (u32 i = 0; i < 0x10; i += 4) f(c, 0xe0 + i) = f32(f(c, 0xf0 + i));
    } else {
        f(c, 0xe0) = f32(f(c, 0xf0));
        f(c, 0xe4) = f32(f(c, 0xe4)) + f32(f(c, 0xf4));
        f(c, 0xe8) = f32(f(c, 0xf8));
    }
    for (u32 i = 0; i < 0x10; i += 4) w(c, 0xf0 + i) = 0u;
    w(c, 0x16c) = u32(w(c, 0x16c)) & ~0x6000000u;
}

// @gow2 0006301c  the creature's animation speed: +0x164, scaled while hurt (health ratio, slot 27, below 1) to
// ratio * (hi - lo) + lo of the GBL block's +0x38 / +0x3c (the player, +0x16c bit 21) or +0x44 / +0x48
f32 creature_anim_speed2(u8* c) {
    if (engine::vcall<f32>(c, 27) == 1.0f) return f(c, 0x164);
    const u8* g = p8(u32(g_00576790));
    const bool player = (u32(w(c, 0x16c)) & 0x200000) != 0;
    const f32 hi = *reinterpret_cast<const be<f32>*>(g + (player ? 0x3c : 0x48));
    const f32 lo = *reinterpret_cast<const be<f32>*>(g + (player ? 0x38 : 0x44));
    const f32 base = f(c, 0x164);
    const f32 r = engine::vcall<f32>(c, 27);
    return base * std::fmaf(r, hi - lo, lo);
}

// @gow2 0009a590  the instance's (+4) animation speed (+0x108) set from creature_anim_speed2
void creature_set_anim_speed2(u8* c) {
    if (u32(w(c, 4)) == 0) return;
    const f32 v = creature_anim_speed2(c);
    f(p8(u32(w(c, 4))), 0x108) = v;
}

// @gow2 0009d7e0  (GOW1 creature_finish_frame) the frame finished: 0x9a590, the +0x27c joint (0x6ce10), the aura
// scaled (+0x3c4), the hit volumes' frame; the instance's time group 2 for the player or a move flagged 0x1000,
// else 1; +0x364 0x20000 while a move has flag 0x2000 or the template +0xe flag 1
void creature_frame_done2(u8* c) {
    creature_set_anim_speed2(c);
    if (s16(at<be<u16>>(c, 0x27c)) != -1) creature_aim_joint2(c);
    if (const u32 aura = w(c, 0x3c4)) aura_frame2(p8(aura), f(c, 0x160));
    u8* hv = p8(u32(w(c, 0x1c0)));
    hit_volumes_frame2(hv);
    s32 grp = 2;
    if (!(u32(w(c, 0x16c)) & 0x200000)) {
        hv_events2(hv);
        grp = hv_flags(hv, 0x1000u) ? 2 : 1;
    }
    u8* in = p8(u32(w(c, 4)));
    if (s16(at<be<u16>>(in, 0xf2)) != grp) engine::instance_set_time_group2(reinterpret_cast<engine::Instance*>(in), s16(grp));
    hv_events2(hv);
    if (hv_flags(hv, 0x2000u) || (u16(at<be<u16>>(p8(u32(w(c, 0x3ac))), 0xe)) & 1))
        w(c, 0x364) = u32(w(c, 0x364)) | 0x20000u;
    else
        w(c, 0x364) = u32(w(c, 0x364)) & ~0x20000u;
}

// @gow2 0007d168  the goPassive's frame finished (creature_frame_done2 0x9d7e0 without the aura and the player):
// its animation speed (0x6301c) into the instance's +0x108, the +0x27c joint (0x6ce10), the hit volumes' frame and
// their moves' events; the instance's time group 2 while a move has flag 0x1000, else 1
void passive_frame_done2(u8* o) {
    if (u32(w(o, 4)) != 0) {
        const f32 v = creature_anim_speed2(o);
        f(p8(u32(w(o, 4))), 0x108) = v;
    }
    if (s16(at<be<u16>>(o, 0x27c)) != -1) creature_aim_joint2(o);
    u8* hv = p8(u32(w(o, 0x1c0)));
    hit_volumes_frame2(hv);
    hv = p8(u32(w(o, 0x1c0)));
    hv_events2(hv);
    const s32 grp = hv_flags(hv, 0x1000u) ? 2 : 1;
    u8* in = p8(u32(w(o, 4)));
    if (s16(at<be<u16>>(in, 0xf2)) != grp) engine::instance_set_time_group2(reinterpret_cast<engine::Instance*>(in), s16(grp));
}

// @gow2 000addb0  (GOW1 creature_wall_set 0x9543c, with GOW2's fields) the creature put on its wall (+0x168 0x20,
// +0x340 1, +0x368 bit 4 and +0x364 0x2000 cleared): `fresh` (a new cling) clears +0x368 bit 3, +0x16c 0x700 and
// +0x364 0x100 and sets +0x34c to pi/2. The wall's surface flags (+0x258) pick the kind in +0x16c (0x17f0 cleared):
// 0x80000 the flat wall (0x200), 0x200 a ledge (0x100), 0x10 a ladder (0x400), else none. Then the stance and its
// speed (+0x15c): a ledge 0x38 / 0x39 / 0x3a by the sign of +0x2d0 (the template's +0xc4), the flat wall 0x3b /
// 0x3c / 0x3d the same; a ladder 0x4d (+0x364 0x100, speed "never") or 0x47 / 0x48 / 0x49 by +0x2d4 (the
// template's +0xe4); else by +0x364 8 0x1d, 0x10 0x1e, 0x20 0x21, 0x40 0x22, moving 0x1b, still 0x1c (+0xd0)
void creature_wall_set2(u8* c, s32 fresh) {
    if (fresh) {
        w(c, 0x368) = u32(w(c, 0x368)) & ~0x8u;
        w(c, 0x16c) = u32(w(c, 0x16c)) & ~0x700u;
        f(c, 0x34c) = 1.57079637f;   // (0x53acf8)
        w(c, 0x364) = u32(w(c, 0x364)) & ~0x100u;
    }
    w(c, 0x368) = u32(w(c, 0x368)) & ~0x10u;
    w(c, 0x168) = (u32(w(c, 0x168)) & 0xffff0000u) | 0x20u;
    f(c, 0x340) = 1.0f;
    w(c, 0x364) = u32(w(c, 0x364)) & ~0x2000u;
    const u32 mat = w(p8(u32(w(c, 0x258)) + u32(g_00576838)), 0);
    const u32 fl = w(c, 0x16c);
    if (mat & 0x80000) w(c, 0x16c) = (fl & ~0x17f0u) | 0x200u;
    else if (mat & 0x200) w(c, 0x16c) = (fl & ~0x17f0u) | 0x100u;
    else if (mat & 0x10) w(c, 0x16c) = (fl & ~0x17f0u) | 0x400u;
    else w(c, 0x16c) = fl & ~0x700u;
    auto by_sign = [](f32 v, u16 still, u16 pos, u16 neg) -> u16 { return v < 0.0f ? neg : v <= 0.0f ? still : pos; };
    u8* tpl = p8(w(c, 0x3ac));
    const u32 k = w(c, 0x16c);
    u16 st;
    if (k & 0x100) {
        st = by_sign(f(c, 0x2d0), 0x38, 0x39, 0x3a);
        f(c, 0x15c) = f(tpl, 0xc4);
    } else if (k & 0x200) {
        st = by_sign(f(c, 0x2d0), 0x3b, 0x3c, 0x3d);
        f(c, 0x15c) = f(tpl, 0xc4);
    } else if (k & 0x400) {
        if (u32(w(c, 0x364)) & 0x100) {
            st = 0x4d;
            f(c, 0x15c) = 9999999827968.0f;   // (0x53ad04: never)
        } else {
            st = by_sign(f(c, 0x2d4), 0x47, 0x48, 0x49);
            f(c, 0x15c) = f(tpl, 0xe4);
        }
    } else {
        const u32 m = w(c, 0x364);
        if (m & 8) st = 0x1d;
        else if (m & 0x10) st = 0x1e;
        else if (m & 0x20) st = 0x21;
        else if (m & 0x40) st = 0x22;
        else st = (f32(f(c, 0x2d0)) != 0.0f || f32(f(c, 0x2d4)) != 0.0f) ? 0x1b : 0x1c;
        f(c, 0x15c) = f(tpl, 0xd0);
    }
    u8* ac = p8(w(c, 0x3b0));
    at<be<u16>>(ac, 0xd2) = st;
    w(ac, 0xd8) = 0u;
}

// @gow2 000ae054  (GOW1 creature_wall_start 0x95770, with GOW2's fields) the creature set on its wall (+0x168 0x10): +0x340 1, +0x364 bits 0x78 / 0x2000, +0x368 bit 3 and
// +0x16c 0x600 cleared. On a material whose surface flags (+0x258) have no 0x18 but the ground's (+0x254) have
// 0x10000004, while not already hanging (+0x16c 0x08000000) or not on the wall: the hang (stance 0x34, +0x16c
// 0x08000000) with the reach +0x328 from the template's +0x1cc (0: the far distance); otherwise the climb (stance
// 0x13 in a jump state +0x168 0x104c, else 0x15 / 0x12 / 0x14 by the sign of +0x2d0, the hang flag cleared) with
// the reach from the material (0x57684c; 0: the far distance). The reach (+0x368 0x800) is kept once set unless 0.
// Then +0x15c the template's +0xc0 and the motion state 0x10
void creature_wall_start2(u8* c) {
    f(c, 0x340) = 1.0f;
    w(c, 0x364) = u32(w(c, 0x364)) & ~0x78u;
    w(c, 0x368) = u32(w(c, 0x368)) & ~0x8u;
    w(c, 0x16c) = u32(w(c, 0x16c)) & ~0x600u;
    w(c, 0x364) = u32(w(c, 0x364)) & ~0x2000u;
    const f32 far = f(g_0056bc90, 0x28);
    auto reach = [&](f32 v) {   // +0x328 taken (with +0x368 0x800) unless already set to something but 0
        if ((u32(w(c, 0x368)) & 0x800) && f32(f(c, 0x328)) != 0.0f) return;
        w(c, 0x368) = u32(w(c, 0x368)) | 0x800u;
        f(c, 0x328) = v;
    };
    u16 st;
    bool hang = false;
    if ((u32(w(c, 0x16c)) & 0x08000000u) || !(u32(w(c, 0x168)) & 0x10)) {
        const u32 wall = w(p8(u32(w(c, 0x258)) + u32(g_00576838)), 0);
        const u32 ground = w(p8(u32(w(c, 0x254)) + u32(g_00576838)), 0);
        hang = !(wall & 0x18) && (ground & 0x10000004u);
    }
    if (hang) {
        const f32 v = f(p8(w(c, 0x3ac)), 0x1cc);
        if (v == 0.0f) {
            w(c, 0x368) = u32(w(c, 0x368)) | 0x800u;
            f(c, 0x328) = far;
        } else {
            reach(v);
        }
        w(c, 0x16c) = u32(w(c, 0x16c)) | 0x08000000u;
        st = 0x34;
    } else if (u32(w(c, 0x168)) & 0x104c) {
        st = 0x13;
    } else {
        const f32 v = f(p8(u32(w(c, 0x254)) + u32(g_0057684c)), 0);
        if (v == 0.0f) {
            w(c, 0x368) = u32(w(c, 0x368)) | 0x800u;
            f(c, 0x328) = far;
        } else {
            reach(v);
        }
        w(c, 0x16c) = u32(w(c, 0x16c)) & ~0x08000000u;
        const f32 d = f(c, 0x2d0);
        st = d < 0.0f ? 0x15 : d <= 0.0f ? 0x12 : 0x14;
    }
    u8* ac = p8(w(c, 0x3b0));
    at<be<u16>>(ac, 0xd2) = st;
    w(ac, 0xd8) = 0u;
    f(c, 0x15c) = f(p8(w(c, 0x3ac)), 0xc0);
    w(c, 0x168) = (u32(w(c, 0x168)) & 0xffff0000u) | 0x10u;
}

// @gow2 000ae870  the animation blend of a creature on its wall (0x10 / 0x20 motion; the caller's a0..ac, r4 unused):
// on a ledge side (+0x16c 0x300) or hanging (+0x168 0x10) only ac = |slide x (+0x2d0)| / 16. On a ladder (+0x16c 0x400):
// ac = 0 with +0x364 bit 8; else, while the animation's +0x9c record has bit 0, a0 = the fraction of the height
// (+0x84) / 32 (a rung's phase). Otherwise ac = the slide's (+0x2d0, +0x2d4) length / 16, a4 / a8 = the slide over
// the walk speeds (+0x3ac's +0xcc / +0xd0, x16) in -1..1; a moving slide turns the blend angle +0x34c toward its
// direction (rate * 60 * 0.075 of the way, wrapped to -pi..pi); a4 / a8 then come from the angle (a diamond: a4 = 1 at
// 0, -1 at +-pi, a8 = 1 at pi/2, -1 at -pi/2). Checked against the asm.
void creature_wall_anim2(f32 rate, u8* c, f32* a0, f32* a4, f32* a8, f32* ac) {
    const u32 fl = w(c, 0x16c);
    if ((fl & 0x300) || (u32(w(c, 0x168)) & 0x10)) {
        *ac = std::fabs(f32(f(c, 0x2d0))) * 0.0625f;
        return;
    }
    if (fl & 0x400) {
        if (u32(w(c, 0x364)) & 0x100) {
            *ac = 0.0f;
            return;
        }
        u8* rec = p8(u32(w(p8(u32(w(c, 0x3b0))), 0x9c)));
        if (!rec || !(u16(at<be<u16>>(rec, 0)) & 1)) return;
        const f32 t = f32(f(c, 0x84)) * 0.03125f;
        s32 i;   // (fctiwz)
        if (!(t == t) || t <= -2147483648.0f) i = s32(0x80000000u);
        else if (t >= 2147483648.0f) i = 0x7fffffff;
        else i = s32(t);
        f32 fr = t - f32(f64(i));
        if (fr < 0.0f) fr = fr + 1.0f;
        *a0 = fr;
        return;
    }
    const f32 sx = f(c, 0x2d0), sz = f(c, 0x2d4);
    *ac = std::sqrt(std::fmaf(sx, sx, sz * sz) + 0.0f) * 0.0625f;
    u8* sp = p8(u32(w(c, 0x3ac)));
    f32 u = sx / (f32(f(sp, 0xcc)) * 16.0f);
    if (!(u > -1.0f)) u = -1.0f;
    else if (!(u < 1.0f)) u = 1.0f;
    *a4 = u;
    f32 v = sz / (f32(f(sp, 0xd0)) * 16.0f);
    if (!(v > -1.0f)) v = -1.0f;
    else if (!(v < 1.0f)) v = 1.0f;
    *a8 = v;
    constexpr f32 kPi = 3.14159274f, kTwoPi = 6.28318548f, kHalfPi = 1.57079637f;
    f32 ang;
    if (*a4 == 0.0f && v == 0.0f) {
        ang = f(c, 0x34c);
    } else {
        const f32 sum = std::fabs(*a4) + std::fabs(v);
        const f32 nu = *a4 / sum;
        *a4 = nu;
        const f32 nv = *a8 / sum;
        *a8 = nv;
        f32 x = nv, y = *a4;
        const f32 len = std::sqrt(std::fmaf(nv, nv, std::fmaf(y, y, 0.0f)));
        if (len != 0.0f) {
            const f32 inv = 1.0f / len;
            x = nv * inv;
            y = *a4 * inv;
        }
        const f32 to = math::atan2_xy(x, y);
        const f32 prev = f(c, 0x34c);
        f32 d = to - prev;
        if (d > kPi) d = (to - kTwoPi) - prev;
        else if (!(d >= -kPi)) d = (to + kTwoPi) - prev;
        ang = std::fmaf(d, rate * 60.0f * 0.075f, prev);
        if (ang > kPi) ang = ang - kTwoPi;
        else if (!(ang >= -kPi)) ang = ang + kTwoPi;
        f(c, 0x34c) = ang;
    }
    f32 p, q;
    if (ang > kHalfPi) {
        p = (ang - kHalfPi) / -kHalfPi;
        q = 1.0f - std::fabs(p);
    } else if (ang > 0.0f) {
        p = ang / -kHalfPi + 1.0f;
        q = 1.0f - std::fabs(p);
    } else if (ang > -kHalfPi) {
        p = ang / kHalfPi + 1.0f;
        q = std::fabs(p) - 1.0f;
    } else {
        p = (ang + kHalfPi) / kHalfPi;
        q = std::fabs(p) - 1.0f;
    }
    *a4 = p;
    *a8 = q;
}

// (n1 test aid GOWC_NANWATCH: the first checkpoint of the player's move step that holds a value not finite)
static void ms_chk(u8* c, const char* where, f32 a = 0.0f, f32 b = 0.0f, f32 d = 0.0f, f32 e = 0.0f) {
    static const bool on = std::getenv("GOWC_NANWATCH") != nullptr;
    static bool told = false;
    if (!on || told || !(u32(w(c, 0x16c)) & 0x200000)) return;
    const f32 v[10] = {a, b, d, e, f(c, 0x80), f(c, 0x84), f(c, 0x88), f(c, 0xe0), f(c, 0xe4), f(c, 0xe8)};
    for (f32 x : v)
        if (!std::isfinite(x)) {
            told = true;
            std::fprintf(stderr, "nanwatch: move step: first at %s (args %f %f %f %f pos %f %f %f vel %f %f %f st168 %08x)\n",
                         where, v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8], v[9], u32(w(c, 0x168)));
            return;
        }
}

// @gow2 003a426c  the move step (the second half of GOW1 creature_update). The current move's flags (+0xb0 +0x6c
// byte 5; none: 0x1f) pick the mode. No move with byte-4 flag 8: the rumble stops (0xa4a50). Without flags 0x18
// the move's root matrix (anim +0x48) moves the transform and its step is the push (plus the hit volumes' or the
// rider's offset). Then the ground push (0x67efc); a creature the camera holds (+0x168 0x4000) is placed by it;
// flags 0x1c clear: root motion (clip +0x9c flag 0x10: tie / wall / stand steps first) or the ride + 0xa03dc
// placement; else the brain's driven move (0x3a3010) with the anim inputs from the walk / wall / jump state, and
// half-rate creatures (template +0xe 0x10) blend every other frame. Last the stance frame (0xcedd0) whose result
// goes to +0x330.
void creature_move_step2(f32 rate, u8* c) {
    u8* hv = p8(u32(w(c, 0x1c0)));
    const u8 flags = move_byte(hv, 5, 0x1f);
    f32 a0 = 0.0f, a4 = 0.0f, a8 = 0.0f, ac = 0.0f, b = 0.0f;
    {
        bool any8 = false;
        u8* head = hv + 0xa8;
        for (u8* n = p8(u32(w(head, 0))); n != head; n = p8(u32(w(n, 0))))
            if (p8(u32(w(p8(u32(w(n, 8))), 0x6c)))[4] & 8) any8 = true;
        if (!any8) {
            w(c, 0x330) = 0u;
            creature_moves_none2(c);
        }
    }
    f32 px = 0.0f, py = 0.0f, pz = 0.0f, pw = 0.0f;
    if ((flags & 0x18) == 0) {
        // the move's root matrix moves the transform
        u8* anim = p8(u32(w(c, 0x3b0)));
        engine::Mat4 rm = *m4(anim + 0x48);
        f32 x = 0.0f, y = 0.0f, z = 0.0f, ww = 0.0f;
        bool root = true;
        if (hv_held2(p8(u32(w(c, 0x1c0))))) {
            u8* hv1 = p8(u32(w(c, 0x1c0)));
            u8* rider = handle_obj(w(hv1, 0x4c));
            hv_events2(hv1);
            if (hv_flags(hv1, 0x200000u)) {
                hv_events2(hv1);
                if (!hv_flags(hv1, 0x800u) && rider) {
                    u8* h2 = p8(u32(w(rider, 0x1c0)));
                    x = f(h2, 0x10), ww = f(h2, 0x1c), z = f(h2, 0x18), y = f(h2, 0x14);
                }
            } else {
                x = f(hv1, 0), ww = f(hv1, 0xc), z = f(hv1, 8), y = f(hv1, 4);
                if (rider) {
                    if (u8* h2 = p8(u32(w(rider, 0x1c0)))) {
                        hv_events2(h2);
                        if (hv_flags(h2, 0x200000u)) {
                            px = x, py = y, pz = z, pw = ww;
                            root = false;
                        }
                    }
                }
            }
        }
        if (root) {
            engine::Mat4 t;
            render::mat4_mul(&t, &rm, m4(c + 0x50));
            const f32 s = f(c, 0x160);
            const f32 dx = f32(t.m[12]) - f32(f(c, 0x80)), dy = f32(t.m[13]) - f32(f(c, 0x84));
            const f32 dz = f32(t.m[14]) - f32(f(c, 0x88)), dw = f32(t.m[15]) - f32(f(c, 0x8c));
            t.m[12] = f32(f(c, 0x80)), t.m[13] = f32(f(c, 0x84)), t.m[14] = f32(f(c, 0x88)), t.m[15] = f32(f(c, 0x8c));
            px = std::fmaf(dx, s, x);
            py = std::fmaf(dy, s, y);
            pz = std::fmaf(dz, s, z);
            pw = std::fmaf(dw, s, ww);
            mat4_copy2(c + 0x50, reinterpret_cast<u8*>(&t));
        }
    }

    ms_chk(c, "root", px, py, pz, pw);
    hv = p8(u32(w(c, 0x1c0)));
    for (u32 i = 0; i < 0x20; i += 4) w(hv, i) = 0u;
    engine::Vec4 in;
    creature_ground_push2(&in, c);
    f32 ix = in.x, iy = in.y, iz = in.z, iw = in.w;
    ms_chk(c, "ground push", ix, iy, iz, iw);
    w(c, 0x364) = u32(w(c, 0x364)) & ~0x4000u;

    bool frame_done_here = false;   // the root / ride paths finish the frame themselves (0x3a4c44)
    if ((u32(w(c, 0x168)) & 0x4000) && screen_obj2()) {
        // held by the camera
        u8* anim = p8(u32(w(c, 0x3b0)));
        w(anim, 0xd8) = 0u;
        at<be<u16>>(anim, 0xd2) = 0x6f;
        bool reset = false;
        if (u32(w(c, 0x16c)) & 0x10000000) {
            w(c, 0x16c) = u32(w(c, 0x16c)) & ~0x10000000u;
            hit_volumes_reset2(p8(u32(w(c, 0x1c0))));
            anim_ctl_reset2(p8(u32(w(c, 0x3b0))));
            anim = p8(u32(w(c, 0x3b0)));
            w(anim, 0xd8) = 0u;
            at<be<u16>>(anim, 0xd2) = 0x6f;
            const s32 fl = (move_byte(p8(u32(w(c, 0x1c0))), 4, 8) >> 3) & 1;
            stance_frame2(p8(u32(w(c, 0x3b0))), -1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, f(c, 0x160), fl);
            reset = true;
            hit_volumes_frame2(p8(u32(w(c, 0x1c0))));
            engine::anim_player_update2(ptr<engine::Obj>(u32(w(p8(u32(w(c, 0x3b0))), 0x90))));
            screen_rider_place_c9();
        }
        engine::Vec4 at_cam;
        screen_hold_point_c10(&at_cam, screen_obj2(), c);
        place_smooth(rate, c, at_cam);
        a4 = f(c, 0x354);
        a8 = f(c, 0x358);
        a0 = -1.0f;
        {
            u8* s = screen_obj2();
            for (u32 i = 0; i < 0x10; i += 4) f(c, 0xe0 + i) = f32(f(s, 0x118 + i));
        }
        if (reset) hero_cam_follow_place2(m4(c + 0x50), m4(c + 0x50), "PegCamera01");
        b = 0.0f;
        if (!hv_held2(p8(u32(w(c, 0x1c0)))) && !hv_held2(p8(u32(w(p8(u32(w(screen_obj2(), 4))), 0x1c0))))) {
            // turn the anim controller's joint to face along the camera
            u8* ac2 = engine::vcall<u8*>(c, 13);
            u8* model = p8(u32(w(p8(u32(w(c, 4))), 0xfc)));
            const s32 j = s16(at<be<u16>>(ac2, 0xec));
            engine::Mat4 inv;
            render::mat4_inverse_rigid(&inv, m4(c + 0x50));
            u8* J = p8(u32(w(model, 0x50)) + u32(j) * 0x40);
            u8* s = screen_obj2();
            engine::Vec4 r2;
            vec3_normalize2(&r2, engine::Vec4{-f32(f(s, 0x118)), -f32(f(s, 0x11c)), -f32(f(s, 0x120)), -f32(f(s, 0x124))});
            f(J, 0x28) = f32(r2.z), f(J, 0x2c) = f32(r2.w), f(J, 0x20) = f32(r2.x), f(J, 0x24) = f32(r2.y);
            const f32 ux = f(c, 0x60), uz = f(c, 0x68), uy = f(c, 0x64);
            engine::Vec4 r0;
            vec3_normalize2(&r0, engine::Vec4{std::fmaf(f(J, 0x28), uy, -(f32(f(J, 0x24)) * uz)),
                                              std::fmaf(f(J, 0x20), uz, -(f32(f(J, 0x28)) * ux)),
                                              std::fmaf(f(J, 0x24), ux, -(f32(f(J, 0x20)) * uy)), 0.0f});
            f(J, 8) = f32(r0.z), f(J, 0) = f32(r0.x), f(J, 0xc) = f32(r0.w), f(J, 4) = f32(r0.y);
            const f32 nx = r0.x, ny = r0.y, nz = r0.z;
            engine::Vec4 r1;
            vec3_normalize2(&r1, engine::Vec4{std::fmaf(nz, f(J, 0x24), -(f32(f(J, 0x28)) * ny)),
                                              std::fmaf(f(J, 0x28), nx, -(nz * f32(f(J, 0x20)))),
                                              std::fmaf(f(J, 0x20), ny, -(f32(f(J, 0x24)) * nx)), 0.0f});
            f(J, 0x1c) = f32(r1.w), f(J, 0x10) = f32(r1.x), f(J, 0x14) = f32(r1.y), f(J, 0x18) = f32(r1.z);
            f(J, 0x30) = 0.0f, f(J, 0x34) = 0.0f, f(J, 0x38) = 0.0f, f(J, 0x3c) = 1.0f;
            engine::Mat4 t;
            render::mat4_mul(&t, m4(J), &inv);
            mat4_copy2(J, reinterpret_cast<u8*>(&t));
            f(J, 0x3c) = 1.0f, f(J, 0x30) = 0.0f, f(J, 0x34) = 0.0f, f(J, 0x38) = 0.0f;
        }
    } else if ((flags & 0x1c) == 0) {
        u8* anim = p8(u32(w(c, 0x3b0)));
        u8* clip = p8(u32(w(anim, 0x9c)));
        if (clip && (u16(at<be<u16>>(clip, 0)) & 0x10)) {
            // root motion
            for (u32 i = 0; i < 0x10; i += 4) f(c, 0xe0 + i) = 0.0f;
            if (u32(w(c, 0x16c)) & 4) {
                auto clip_done = [&](u16 id) {
                    u8* a = p8(u32(w(c, 0x3b0)));
                    if (u16(at<be<u16>>(a, 0xd0)) != id) return false;
                    u8* cl = p8(u32(w(a, 0xac)));
                    if (!cl) return false;
                    f32 len = 0.0f;
                    if (const u32 r = w(cl, 0x3c)) len = f(p8(r), 0x14);
                    return f32(f(cl, 0xc)) / len >= 1.0f;
                };
                u32 t = w(c, 0x190);
                if ((t & 4) && clip_done(0x5d)) {
                    actor_untie2(c);
                    creature_stand2(c);
                    t = w(c, 0x190);
                }
                if ((t & 8) && clip_done(0x5e)) {
                    actor_untie2(c);
                    creature_fall_move2(c);
                }
            } else {
                f(c, 0x2d8) = f32(f(c, 0x37c));
                const u32 st = w(c, 0x168);
                if (st & 0x800) {
                    creature_settle2(c);
                } else if (st & 0x20) {
                    creature_wall_set2(c, 0);
                    w(c, 0x16c) = u32(w(c, 0x16c)) & ~0x400u;
                } else if (st & 0x10) {
                    creature_wall_start2(c);
                } else {
                    creature_stand2(c);
                }
            }
            engine::Vec4 ride, p, r;
            creature_ride2(&ride, c, engine::Vec4{0.0f, 0.0f, 0.0f, 0.0f});
            engine::actor_point(&p, reinterpret_cast<engine::Actor*>(c), engine::Vec4{px + ix, iy + py, pz + iz, iw + pw}, rate);
            w(c, 0x26c) = 0u;
            w(c, 0x270) = 0xffffffffu;
            game::creature_move_to2(rate, &r, c, p, (u32(w(c, 0x364)) & 0x20000) ? 0 : 1, 0, 0);
            w(c, 0x330) = 0u;
            place_smooth(rate, c, r);
            w(c, 0x364) = u32(w(c, 0x364)) | 0x4000u;
        } else {
            // the ride and the placement
            const u32 snap_ok = move_byte(hv, 5, 2) & 2;
            if (u32(w(c, 0x16c)) & 4) actor_untie2(c);
            if (!hv_keep_vel2(p8(u32(w(c, 0x1c0))))) {
                for (u32 i = 0; i < 0x10; i += 4) f(c, 0xe0 + i) = 0.0f;
                if (u32(w(c, 0x168)) & 0x380)
                    for (u32 i = 0; i < 0x10; i += 4) f(c, 0x2d0 + i) = 0.0f;
            }
            engine::Vec4 ride, p, r;
            creature_ride2(&ride, c, engine::Vec4{0.0f, 0.0f, 0.0f, 0.0f});
            engine::actor_point(&p, reinterpret_cast<engine::Actor*>(c), engine::Vec4{px + ix, iy + py, pz + iz, iw + pw}, rate);
            w(c, 0x26c) = 0u;
            w(c, 0x270) = 0xffffffffu;
            const s32 snap = snap_ok ? ((u32(w(c, 0x364)) & 0x20000) ? 0 : 1) : 0;
            const u32 st = w(c, 0x168);
            const s32 set = ((st & 0x380) || (st & 0x20)) ? 0 : (((st ^ 0x400) >> 10) & 1);
            ms_chk(c, "ride point", p.x, p.y, p.z, p.w);
            game::creature_move_to2(rate, &r, c, p, snap, set, 1);
            ms_chk(c, "ride move_to", r.x, r.y, r.z, r.w);
            f32 x = r.x, y = r.y, z = r.z, ww = r.w;
            if (u8* rider = handle_obj(w(c, 0x1b8))) {
                if (u8* h2 = p8(u32(w(rider, 0x1c0)))) {
                    ww = ww + f32(f(h2, 0x1c));
                    y = y + f32(f(h2, 0x14));
                    z = z + f32(f(h2, 0x18));
                    x = x + f32(f(h2, 0x10));
                }
            }
            hv_vec(c, 0x10, x - f32(p.x), y - f32(p.y), z - f32(p.z), ww - f32(p.w));
            place_smooth(rate, c, engine::Vec4{x, y, z, ww});
        }
        // 0x3a4c44
        foe::phys_actor_follow_joint(reinterpret_cast<engine::PhysActor*>(c));
        a0 = -1.0f;
        a4 = f(c, 0x354);
        a8 = f(c, 0x358);
        b = 0.0f;
        creature_half_rate_leave2(c);
        ms_chk(c, "ride placed");
        creature_frame_done2(c);
        if (u32(w(c, 0x16c)) & 0x2000000) creature_take_velocity2(rate, c);
        ms_chk(c, "ride frame done");
        frame_done_here = true;
    } else {
        // driven by the brain
        const u32 half = u32(w(c, 0x364)) & 0x40000;
        const u32 halfable = u16(at<be<u16>>(p8(u32(w(c, 0x3ac))), 0xe)) & 0x10;
        f32 rr = rate;
        f32 old_x = 0.0f, old_yzw[3] = {0.0f, 0.0f, 0.0f};
        alignas(16) be<f32> q0[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        bool restored = false;
        if (halfable) {
            if (half && !(u32(w(c, 0x368)) & 0x8000)) {
                // the skipped frame: the saved matrix back
                const f32 s = f(c, 0x160);
                mat4_copy2(c + 0x90, c + 0x290);
                f32 rows[16];
                for (u32 i = 0; i < 12; ++i) rows[i] = s * f32(f(c, 0x90 + i * 4));
                for (u32 i = 12; i < 16; ++i) rows[i] = f(c, 0x90 + i * 4);
                creature_inst_set_xform2(c, rows);
                w(c, 0x368) = u32(w(c, 0x368)) | 0x8000u;
                a0 = f(c, 0x3f0), ac = f(c, 0x3ec), a4 = f(c, 0x3f4), a8 = f(c, 0x3f8);
                restored = true;
            } else {
                if (half) {
                    rr = rr + rr;
                    px = px + px, py = py + py, pz = pz + pz, pw = pw + pw;
                    ix = ix + ix, iy = iy + iy, iz = iz + iz, iw = iw + iw;
                }
                old_x = f(c, 0xc0);
                old_yzw[0] = f(c, 0xc4), old_yzw[1] = f(c, 0xc8), old_yzw[2] = f(c, 0xcc);
                mat4_quat2(q0, c + 0x90);
            }
        }
        if (!restored) {
            ms_chk(c, "before drive", rr);
            creature_drive2(rr, c, engine::Vec4{px, py, pz, pw}, engine::Vec4{ix, iy, iz, iw});
            ms_chk(c, "drive");
            a0 = -1.0f;
            a4 = f(c, 0x348);
            a8 = 0.0f;
            if (f32(f(c, 0x330)) == 0.0f) {
                const u32 st = w(c, 0x168);
                if ((st & 0x20) || (st & 0x10)) {
                    creature_wall_anim2(rr, c, &a0, &a4, &a8, &ac);
                } else if ((u32(w(c, 0x364)) & 1) || (st & 0x40)) {
                    // the velocity in the creature's own frame
                    engine::Mat4 m = *m4(c + 0x50);
                    m.m[12] = 0.0f, m.m[13] = 0.0f, m.m[14] = 0.0f, m.m[15] = 0.0f;
                    const f32 vw = f(c, 0x2ec), vz = f(c, 0x2e8), vy = f(c, 0x2e4), vx = f(c, 0x2e0);
                    engine::Mat4 inv;
                    render::mat4_inverse_affine(&inv, &m);
                    const f32 lx = std::fmaf(vw, inv.m[12], std::fmaf(vz, inv.m[8], std::fmaf(vx, inv.m[0], vy * f32(inv.m[4]))));
                    const f32 lz = std::fmaf(vw, inv.m[14], std::fmaf(vz, inv.m[10], std::fmaf(vx, inv.m[2], vy * f32(inv.m[6]))));
                    ac = std::sqrt(std::fmaf(lz, lz, std::fmaf(lx, lx, 0.0f))) * 0.0625f;
                    f32 t = lx / (ac * 16.0f);
                    if (!(t > -1.0f)) t = -1.0f;
                    else if (!(t < 1.0f)) t = 1.0f;
                    a4 = t;
                    t = lz / (ac * 16.0f);
                    if (!(t > -1.0f)) t = -1.0f;
                    else if (!(t < 1.0f)) t = 1.0f;
                    a8 = t;
                } else if (st & 0x400) {
                    const u32 fl = w(c, 0x16c);
                    if (fl & 0x20) ac = std::fabs(f32(f(c, 0x2d8))) * 0.0625f;
                    else if (!(fl & 0x40)) ac = std::fabs(f32(f(c, 0x2d4))) * 0.0625f;
                    else ac = 0.0f;
                } else {
                    bool held_clip = false;
                    if (u32(w(c, 0x16c)) & 4) {
                        u8* head = p8(u32(w(c, 0x1c0))) + 0xa8;
                        u8 all = 8;
                        bool any = false;
                        for (u8* n = p8(u32(w(head, 0))); n != head; n = p8(u32(w(n, 0)))) {
                            any = true;
                            all &= p8(u32(w(p8(u32(w(n, 8))), 0x6c)))[4];
                        }
                        if (!any || all != 0) {
                            u8* clip = p8(u32(w(p8(u32(w(c, 0x3b0))), 0x9c)));
                            if (clip && (u16(at<be<u16>>(clip, 0)) & 1)) {
                                const f32 v = f(p8(u32(w(c, 0x184))), 0x204);
                                a0 = v < 1.0f ? v : 1.0f;
                                held_clip = true;
                            }
                        }
                    }
                    if (!held_clip) {
                        const f32 vy = f(c, 0x2d4), vx = f(c, 0x2d0), vz = f(c, 0x2d8);
                        ac = std::sqrt(std::fmaf(vz, vz, std::fmaf(vx, vx, vy * vy))) * 0.0625f;
                        const u32 st2 = w(c, 0x168);
                        if (!(st2 & 0x380)) {
                            if (u32(w(c, 0x16c)) & 0x80) {
                                f32 t = a4 + f32(f(c, 0x34c));
                                if (!(t > -1.0f)) t = -1.0f;
                                else if (!(t < 1.0f)) t = 1.0f;
                                a4 = t;
                            } else if (st2 & 0x1000) {
                                f32 t = f32(f(c, 0x34c)) + 0.05f;
                                a8 = f(c, 0x348);
                                if (!(t <= 1.0f)) t = -1.0f;
                                f(c, 0x34c) = t;
                                a4 = t;
                            }
                        }
                    }
                }
            }
            if (halfable) {
                // blend this step with the last one, keep the result for the skipped frame
                mat4_copy2(c + 0x290, c + 0x90);
                const f32 nz = f(c, 0xcc), ny2 = f(c, 0xc8), ny = f(c, 0xc4), nx = f(c, 0xc0);
                alignas(16) be<f32> q1[4];
                mat4_quat2(q1, c + 0x90);
                alignas(16) be<f32> qo[4];
                math::quat_slerp(0.5f, 0.0f, qo, q0, q1);
                f32 x = qo[0], y = qo[1], z = qo[2], ww = qo[3];
                const f32 len = std::sqrt(std::fmaf(ww, ww, std::fmaf(z, z, std::fmaf(x, x, y * y))));
                if (len != 0.0f) {
                    engine::Vec4 n;
                    const engine::Vec4 q{x, y, z, ww};
                    vec4_div2(len, &n, &q);
                    x = n.x, y = n.y, z = n.z, ww = n.w;
                }
                const f32 z2 = z + z, y2 = y + y, x2 = x + x;
                const f32 zz = z * z2, yy = y2 * y, xx = x * x2, xy = x * y2, wz = ww * z2, wx = ww * x2, wy = ww * y2;
                const f32 xz = x * z2, yz = z2 * y;
                u8* r = c + 0x90;
                f(r, 0x00) = 1.0f - (zz + yy), f(r, 0x04) = wz + xy, f(r, 0x08) = xz - wy, w(r, 0x0c) = 0u;
                f(r, 0x10) = xy - wz, f(r, 0x14) = 1.0f - (zz + xx), f(r, 0x18) = yz + wx, w(r, 0x1c) = 0u;
                f(r, 0x20) = xz + wy, f(r, 0x24) = yz - wx, f(r, 0x28) = 1.0f - (yy + xx), w(r, 0x2c) = 0u;
                f(r, 0x30) = (nx + old_x) * 0.5f;
                f(r, 0x34) = (old_yzw[0] + ny) * 0.5f;
                f(r, 0x38) = (old_yzw[1] + ny2) * 0.5f;
                f(r, 0x3c) = (old_yzw[2] + nz) * 0.5f;
                const f32 s = f(c, 0x160);
                f32 rows[16];
                for (u32 i = 0; i < 12; ++i) rows[i] = s * f32(f(r, i * 4));
                for (u32 i = 12; i < 16; ++i) rows[i] = f(r, i * 4);
                creature_inst_set_xform2(c, rows);
                f(c, 0x3f0) = a0, f(c, 0x3ec) = ac, f(c, 0x3f4) = a4, f(c, 0x3f8) = a8;
                if (!half) creature_half_rate_join2(c);
                else w(c, 0x368) = u32(w(c, 0x368)) & ~0x8000u;
            }
        }
        b = f32(f(c, 0x338)) / f32(f(p8(u32(w(c, 0x3ac))), 0x90));
    }

    ms_chk(c, "anim inputs", a0, a4, a8, ac);
    if (!frame_done_here) {
        creature_frame_done2(c);
        ms_chk(c, "frame done");
        if (u32(w(c, 0x16c)) & 0x2000000) creature_take_velocity2(rate, c);
        ms_chk(c, "take velocity");
    }
    const s32 fl = (move_byte(p8(u32(w(c, 0x1c0))), 4, 8) >> 3) & 1;
    const f32 res = stance_frame2(p8(u32(w(c, 0x3b0))), a0, a4, a8, b, 0.0f, 0.0f, ac, f(c, 0x160), fl);
    if (res != 0.0f) f(c, 0x330) = res;
    ms_chk(c, "stance frame", res, b);
}

}  // namespace gowc::game
