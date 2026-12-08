// SuperMedo God of War Collection PC - decompiled GOW2: the Pegasus flight's small helpers and scripts: the screen object's speed curves, the gate test, the turbulence shake, the rider release, and the scripts
// SCR_PegasusFlight / SCR_PegasusLockOn / SCR_MountPegasus (registered in tmove2.cpp). Each checked against the asm.
//
// The screen object (g_0058dc34, camera_object2.cpp's screen_obj2): +8 a word taken from the player, +0x468 / +0x478
// two directions and +0x488 a point (the gate's plane test below), +0x4e0 the gate's half width, +0x4e8 x +0x698 its
// speed, +0x68c bit 0x800 turbulence on, +0x6a0 the shake's rate, +0x6a4 a word, +0x6cc the magic level it keeps.
// The GBL block's +0x1d0 holds the speed curve: +0x5c / +0x64 / +0x68 (faster), +0x6c / +0x70 (slower), +0x60 the
// cruise speed, +0x148 / +0x14c scales.
#include "gow1/engine/c4_object.h"
#include "gow1/engine/object.h"
#include "gow1/engine/model.h"
#include "gow1/core/trig.h"
#include "gow1/engine/util_rng.h"
#include <cmath>

extern "C" {
extern gowc::be<gowc::u32> g_00577518;    // the object handle table
extern gowc::be<gowc::u32> g_00577968;    // the player (+4 the hero)
extern gowc::be<gowc::u32> g_00576790;    // the "GBL_Global" block
extern gowc::u8 g_005775b8[0x3b4];        // the hero state (+0x87 the magic level)
extern gowc::be<gowc::u32> g_0057795c;    // the followed entity (script_frame2.cpp)
}
namespace gowc::game { void hold_record_set_b177(gowc::u8* o, gowc::u32 rec); }   // 0x8886c (screen_hold_b177.cpp)

namespace gowc::engine {
void anim_player_update2(Obj* anim);                                   // 0x20e67c (class3_track2.cpp)
void message_post2(ObjClass* sys, void* instance, const void* msg);   // 0x2347b4 (post_office.cpp)
void mat_from_angles(f32 x, f32 y, f32 z, Mat4* out);                 // 0x2b8f94 (object.cpp)
f32 obj_time_rate2(ObjHdr* o, s32 group);                             // 0x24be88 (class3_track2.cpp)
}  // namespace gowc::engine

namespace gowc::game {
void ai_parts_release2(u8* o);   // 0x81e4c (vslots_b173.cpp)
s32 target_in_screen_reach2(u8* t);   // 0x816f8 (vslots_b173.cpp)
u8* screen_obj2();                                   // 0x11f528 (camera_object2.cpp)
void screen_turbulence_toggle2(u8* s);               // 0x11fa40 (pegasus_force2.cpp)
void hero_magic_level_set2(u8* player, u32 level);   // 0x89b34 (hero_stats2.cpp)
void record_24_set2(u8* o, u32 p);                   // 0x888fc (vslots_b173.cpp)
void cam_shake_add2(const engine::Mat4* m);          // 0x58c60 (follow_cam2.cpp)
void follow_entry_position2(engine::Vec4* out, u8* e);   // 0x61444 (follow_list2.cpp)
u32 held_target2();                                  // 0x11f430 (camera_object2.cpp)
f32 stance_frame2(u8* s, f32 seek, f32 b, f32 c, f32 d, f32 e, f32 ff, f32 g, f32 h, s32 on);   // 0xcedd0 (stance2.cpp)
void hit_volumes_reset2(u8* hv);                     // 0xe5704 (creature2.cpp)
void anim_ctl_reset2(u8* ac);                        // 0xcf5a4 (creature2.cpp)
void hit_volumes_frame2(u8* hv);                     // 0xef69c (hit_volume2.cpp)

namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
be<f32>& f(void* base, u32 off) { return at<be<f32>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }
u8* curve() { return p8(u32(g_00576790)) + 0x1d0; }

// the object of a handle, less 0x38 (0: a stale or flagged handle, or none)
u8* handle_obj38(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
    if (u32(w(e, 0)) != h) return nullptr;
    const u32 o = w(e, 8);
    return o ? p8(o - 0x38) : nullptr;
}
// the self-relative record at p (0: none)
u32 self_rel(u8* p) {
    const u32 v = w(p, 0);
    return v ? v + addr_of(p) : 0u;
}
// the screen object's speed over the cruise speed (+0x60): above it (*up) its share of the way to +0x68, else of
// the way to +0x70
f32 speed_share(bool* up) {
    u8* c = curve();
    u8* s = screen_obj2();
    const f32 v = f32(f(s, 0x4e8)) * f32(f(s, 0x698));
    const f32 d = std::fmaf(v, 0.0625f, -f32(f(c, 0x60)));
    *up = d > 0.0f;
    return d / (f32(f(c, *up ? 0x68 : 0x70)) - f32(f(c, 0x60)));
}
// a message (type, a) for an instance, through the post office (class 19)
void post(u8* in, u16 type, u32 a) {
    engine::InstanceEvent ev{};
    ev.type = type;
    ev.a = a;
    ev.b = 0u;
    ev.c = 0u;
    ev.d = 0u;
    engine::message_post2(engine::obj_class_by_index(19), in, &ev);
}
// the stance state the screen's rider wants: 2 when a held target is within reach (0x816f8), else 1
u16 rider_want() {
    const u32 t = held_target2();
    return (t && target_in_screen_reach2(p8(t))) ? 2 : 1;
}

}  // namespace

// @gow2 0011f494  the point (x, y; z, w 0) at +0x30 of `out`: the place of the joint (+0xea of what slot 13 of `o`
// gives) among the local joints of o's model (+4's +0xfc, +0x50)
void screen_joint_xy_c9(u8* out, u8* o) {
    u8* model = p8(w(p8(w(o, 4)), 0xfc));
    u8* x = p8(engine::vcall<u32>(o, 13));
    u8* m = p8(u32(w(model, 0x50)) + u32(s32(s16(at<be<s16>>(x, 0xea)))) * 64);
    f(out, 0x30) = f32(f(m, 0x30));
    w(out, 0x3c) = 0u;
    f(out, 0x34) = f32(f(m, 0x34));
    w(out, 0x38) = 0u;
}

// @gow2 0011f534  the curve's value at the screen object's speed: from +0x5c to +0x64 (faster) / +0x6c (slower), the
// end itself past it
f32 screen_speed_curve_c9() {
    u8* c = curve();
    bool up;
    const f32 t = speed_share(&up);
    const f32 end = f(c, up ? 0x64 : 0x6c);
    if (t > 1.0f) return end;
    const f32 a = f(c, 0x5c);
    return std::fmaf(t, end - a, a);
}

// @gow2 0011f5c4  the same from 1 to +0x148 (faster) / +0x14c (slower)
f32 screen_speed_scale_c9() {
    u8* c = curve();
    bool up;
    const f32 t = speed_share(&up);
    const f32 end = f(c, up ? 0x148 : 0x14c);
    if (t > 1.0f) return end;
    return std::fmaf(t, end - 1.0f, 1.0f);
}

// @gow2 0011f650  four values of `src` at the screen object's speed: from +0x10 / +0xc / +0x18 / +0x14 to +0x28 /
// +0x24 / +0x30 / +0x2c (faster) or +0x38 / +0x34 / +0x40 / +0x3c (slower), the ends themselves past them
void screen_speed_values_c9(be<f32>* a, be<f32>* b, be<f32>* c, be<f32>* d, u8* src) {
    bool up;
    const f32 t = speed_share(&up);
    const u32 o = up ? 0x24u : 0x34u;
    const f32 ea = f(src, o + 4), eb = f(src, o), ec = f(src, o + 0xc), ed = f(src, o + 8);
    if (!(t <= 1.0f)) {
        *a = ea;
        *b = eb;
        *c = ec;
        *d = ed;
        return;
    }
    f32 s = f(src, 0x10);
    *a = std::fmaf(t, ea - s, s);
    s = f(src, 0xc);
    *b = std::fmaf(t, eb - s, s);
    s = f(src, 0x18);
    *c = std::fmaf(t, ec - s, s);
    s = f(src, 0x14);
    *d = std::fmaf(t, ed - s, s);
}

// @gow2 001209c8  1 while p is within the gate's half width (+0x4e0) of the plane through +0x488 spanned by +0x468
// and the negated +0x478
s32 screen_gate_near_c9(engine::Vec4 p) {
    u8* s = screen_obj2();
    const f32 nx = -f32(f(s, 0x478)), nz = -f32(f(s, 0x480)), ny = -f32(f(s, 0x47c));
    const f32 ax = f(s, 0x468), az = f(s, 0x470), ay = f(s, 0x46c);
    const f32 dy = f32(f(s, 0x48c)) - f32(p.y), dx = f32(f(s, 0x488)) - f32(p.x), dz = f32(f(s, 0x490)) - f32(p.z);
    const f32 cz = std::fmaf(ny, ax, -(nx * ay));
    const f32 cy = std::fmaf(nx, az, -(nz * ax));
    const f32 cx = std::fmaf(nz, ay, -(ny * az));
    const f32 v = std::fmaf(cz, dz, std::fmaf(cx, dx, cy * dy));
    return f32(f(s, 0x4e0)) > std::fabs(v) ? 1 : 0;
}

// @gow2 00120c78  the turbulence's shake: the values of `src` at the screen's speed (two rates, two sizes), the
// shake's angles = cos(rate x time x 2 pi) x size (degrees) about x and y, put on the follow camera
void screen_turbulence_shake_c9(u8* src) {
    be<f32> r0, s0, r1, s1;
    screen_speed_values_c9(&r0, &s0, &r1, &s1, src);
    const f32 two_pi = 6.28318548f;
    f32 a = math::sin_cos((f32(f(screen_obj2(), 0x6a0)) * two_pi) * f32(r0), 1);
    const f32 b = math::sin_cos((f32(f(screen_obj2(), 0x6a0)) * two_pi) * f32(r1), 1);
    a = a * f32(s0);
    const f32 c = b * f32(s1);
    engine::Mat4 m;
    engine::mat_from_angles((a / 180.0f) * 3.14159274f, (c / 180.0f) * 3.14159274f, 0.0f, &m);
    m.m[14] = 0.0f;
    m.m[12] = 0.0f;
    m.m[13] = 0.0f;
    m.m[15] = 1.0f;
    cam_shake_add2(&m);
}

// @gow2 00120fbc  the rider's parts let go (0x81e4c), then its kept object (+0x5fc) switched off when active,
// destroyed and forgotten
void rider_release_c9(u8* o) {
    ai_parts_release2(o);
    auto* h = ptr<engine::ObjHdr>(u32(w(o, 0x5fc)));
    if (u16(h->state) & 4) {
        engine::ObjClass* c = engine::obj_class_of(h);
        c->vt->deactivate(c, h);
        h = ptr<engine::ObjHdr>(u32(w(o, 0x5fc)));
    }
    engine::ObjClass* c = engine::obj_class_of(h);
    c->vt->destroy(c, h);
    w(o, 0x5fc) = 0u;
}

// @gow2 001206d4  SCR_PegasusFlight's run: the handle's object (+0x64) takes the record's +0x14 (0x8886c on its
// +0x568) and its instance gets message 0x401 (0); the script ends
void scr_pegasus_flight_c9(engine::C4Obj* co) {
    u8* s = reinterpret_cast<u8*>(co);
    u8* o = handle_obj38(w(s, 0x64));
    u8* rec = p8(w(s, 0x6c));
    // (the PS3 works on address 0x568 / reads 0x3c without an object)
    if (o) {
        hold_record_set_b177(o + 0x568, self_rel(rec + 0x14));
        post(p8(w(o, 0x3c)), 0x401, 0u);
    }
    at<be<s16>>(s, 0x2a) = -1;
}

// @gow2 001207d0  SCR_PegasusLockOn's run: the screen's +0x6a4 cleared, the handle's object takes the record's
// +0x14 (0x888fc on its +0x568) and its instance gets message 0x401 (6); the script ends
void scr_pegasus_lock_on_c9(engine::C4Obj* co) {
    u8* s = reinterpret_cast<u8*>(co);
    u8* o = handle_obj38(w(s, 0x64));
    u8* rec = p8(w(s, 0x6c));
    w(screen_obj2(), 0x6a4) = 0u;
    if (o) {   // (as above)
        record_24_set2(o + 0x568, self_rel(rec + 0x14));
        post(p8(w(o, 0x3c)), 0x401, 6u);
    }
    at<be<s16>>(s, 0x2a) = -1;
}

// @gow2 001208e4  SCR_MountPegasus's run: with a screen object, its turbulence on (when off), its +8 from the
// player's; its kept magic level (+0x6cc, 0xff: none) set from the hero's (+0x87) when it has none or the hero has
// none, then the magic level set to the hero's (at least 1); the hero's +0x16c gets 0x10000000. The script ends.
void scr_mount_pegasus_c9(engine::C4Obj* co) {
    u8* s = screen_obj2();
    u8* player = p8(u32(g_00577968));
    if (s) {
        if (!(u32(w(s, 0x68c)) & 0x800)) screen_turbulence_toggle2(s);
        const u8 kept = s[0x6cc];
        w(s, 8) = u32(w(player, 8));
        const u8 lv = g_005775b8[0x87];
        if (kept == 0xff || lv == 0xff) s[0x6cc] = lv;
        const u8 n = g_005775b8[0x87];
        hero_magic_level_set2(player, n > 0 ? u32(n) : 1u);
        u8* hero = p8(w(player, 4));
        w(hero, 0x16c) = u32(w(hero, 0x16c)) | 0x10000000u;
    }
    at<be<s16>>(reinterpret_cast<u8*>(co), 0x2a) = -1;
}

// @gow2 00121088  the followed entity's offset (+8) and reach (+0x28): halfway between the screen's point (+0x488)
// and the place of the rider's joint (+4's slot 13 +0xea, a world joint of its model), less the entity's position;
// the reach is half that offset's length, at least 16
void screen_follow_aim_c9(u8* o) {
    u8* x = p8(w(o, 4));
    u8* e = p8(u32(g_0057795c));
    auto* model = ptr<engine::Model>(u32(w(p8(w(x, 4)), 0xfc)));
    u8* r = p8(engine::vcall<u32>(x, 13));
    const s16 j = s16(at<be<s16>>(r, 0xea));
    w(e, 0x14) = 0u;
    w(e, 8) = 0u;
    w(e, 0xc) = 0u;
    w(e, 0x10) = 0u;
    engine::Vec4 t;
    follow_entry_position2(&t, e);
    if (u64(model->stamp) != u64(engine::g_xform_stamp)) engine::model_update(model, engine::g_xform_stamp);
    u8* m = reinterpret_cast<u8*>(model->world_joints.get()) + u32(s32(j)) * 64;
    const f32 ay = f(o, 0x48c), ax = f(o, 0x488), aw = f(o, 0x494), az = f(o, 0x490);
    f32 y = std::fmaf(f32(f(m, 0x34)) - ay, 0.5f, ay);
    f32 x0 = std::fmaf(f32(f(m, 0x30)) - ax, 0.5f, ax);
    f32 z = std::fmaf(f32(f(m, 0x38)) - az, 0.5f, az);
    f32 ww = std::fmaf(f32(f(m, 0x3c)) - aw, 0.5f, aw);
    y = y - f32(t.y);
    x0 = x0 - f32(t.x);
    z = z - f32(t.z);
    ww = ww - f32(t.w);
    f32 reach = std::sqrt(std::fmaf(z, z, std::fmaf(x0, x0, y * y))) * 0.5f;
    if (reach < 16.0f) reach = 16.0f;
    f(e, 8) = x0;
    f(e, 0x14) = ww;
    f(e, 0xc) = y;
    f(e, 0x10) = z;
    f(e, 0x28) = reach;
}

// @gow2 00121250  the screen object's timer (+0x680) run down by its rider's time step while above 0
void screen_timer_step_c9(u8* o) {
    if (!(f32(f(o, 0x680)) > 0.0f)) return;
    const f32 step = engine::obj_time_rate2(ptr<engine::ObjHdr>(u32(w(p8(w(o, 4)), 4))), 0);
    f(o, 0x680) = f32(f(o, 0x680)) - step;
}

// @gow2 001212a8  the screen rider's stance frame; returns the stance's place (its +0x78 row; zero without a
// stance, the rider's slot 13). While any of the move set's (+0x1c0) queued moves (+0xa8) does not allow it (data +4
// flag 8), or the stance is in state 5: once its clip (+0xac) played past 0.95 of its length (+0x3c +0x14; no clip:
// at once) the rider state (1 / 2, see rider_want) is asked for. Otherwise the screen's timer (+0x67c) runs down by
// the rider's time step: turbulence (+0x68c bit 4) asks for state 4, a timer run out for state 5 (and a new timer of
// 3..5), else the rider state. Then the stance frame: seek -1, the screen's turn (-+0x668, +0x664), the speed
// (+0x4e8 x +0x698), the rider's +0x160, on with the set's current move's data +4 flag 8 (no move: on)
void screen_rider_stance_c9(engine::Vec4* out, u8* o) {
    u8* x = p8(w(o, 4));
    out->w = 0.0f;
    out->x = 0.0f;
    out->y = 0.0f;
    out->z = 0.0f;
    if (!engine::vcall<u32>(x, 13)) return;
    u8* s = p8(engine::vcall<u32>(x, 13));
    u8* head = p8(w(x, 0x1c0)) + 0xa8;
    u32 all = 8;
    for (u8* e = p8(w(head, 0)); e != head; e = p8(w(e, 0))) all &= p8(w(p8(w(e, 8)), 0x6c))[4];
    s32 want = -1;
    if (all == 0 || u16(at<be<u16>>(s, 0xd0)) == 5) {
        bool ended = true;
        if (const u32 ev = w(s, 0xac)) {
            f32 len = 0.0f;
            if (const u32 c = w(p8(ev), 0x3c)) len = f(p8(c), 0x14);
            ended = f32(f(p8(ev), 0xc)) / len > 0.95f;
        }
        if (ended) want = rider_want();
    } else {
        const f32 t = f32(f(o, 0x67c)) - engine::obj_time_rate2(ptr<engine::ObjHdr>(u32(w(x, 4))), 0);
        f(o, 0x67c) = t;
        want = 4;
        if (!(u32(w(o, 0x68c)) & 4)) {
            if (t <= 0.0f) {
                const f32 r = engine::rng_next(&engine::g_rng);
                f(o, 0x67c) = ((r + r) - 1.0f) + 4.0f;
                want = 5;
            } else {
                want = rider_want();
            }
        }
    }
    if (want >= 0) {
        at<be<u16>>(s, 0xd2) = u16(want);
        w(s, 0xd8) = 0u;
    }
    s32 on = 1;
    if (const u32 mv = w(p8(w(x, 0x1c0)), 0xb0)) on = (p8(w(p8(mv), 0x6c))[4] >> 3) & 1;
    const f32 g = f32(f(o, 0x4e8)) * f32(f(o, 0x698));
    stance_frame2(s, -1.0f, -f32(f(o, 0x668)), f(o, 0x664), 0.0f, 0.0f, 0.0f, g, f(x, 0x160), on);
    out->x = f(s, 0x78);
    out->y = f(s, 0x7c);
    out->z = f(s, 0x80);
    out->w = f(s, 0x84);
}

// @gow2 001215ec  the camera's held creature placed (creature_move2.cpp): the screen's move set (+0x1f8) and its
// anim controller (+0x5d8) reset, +0x6c8 cleared, turbulence (+0x68c 0x800) turned off, the rider's stance frame,
// the move set's frame and the controller's player (+0x90) updated
void screen_rider_place_c9() {
    hit_volumes_reset2(p8(w(screen_obj2(), 0x1f8)));
    anim_ctl_reset2(p8(w(screen_obj2(), 0x5d8)));
    u8* s = screen_obj2();
    w(s, 0x6c8) = 0u;
    if (u32(w(s, 0x68c)) & 0x800) {
        w(screen_obj2(), 0x68c) = u32(w(screen_obj2(), 0x68c)) & ~0x800u;
        screen_turbulence_toggle2(screen_obj2());
    }
    engine::Vec4 v;
    screen_rider_stance_c9(&v, screen_obj2());
    hit_volumes_frame2(p8(w(screen_obj2(), 0x1f8)));
    engine::anim_player_update2(ptr<engine::Obj>(u32(w(p8(w(screen_obj2(), 0x5d8)), 0x90))));
}

}  // namespace gowc::game
