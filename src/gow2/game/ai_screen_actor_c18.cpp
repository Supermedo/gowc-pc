// SuperMedo God of War Collection PC - decompiled GOW2: the frame step of the AI actor that flies
// with the screen object (camera_object2.cpp's screen_obj2; the Pegasus flights' foes, table 0x511bf8 slot 0x85b04,
// +0x38 thunk 0x3a2030) and its movement modes (+0x5ee): 1 a flight path (0x8567c), 2 held at the screen
// object's hold point (0x853d4), 4 circling the screen object (0x84194 / 0x83cac), others chasing it along the site's
// path (0x843b8). The actor `a`: +0x38 its actor part (+0x3c its instance), +0x568 its turn block (// ai_actor_slots_b180.cpp), +0x5e0 its record, +0x5e4 its mode flags, +0x5e8 a countdown. Checked against the asm.
#include <bit>
#include <cmath>

#include "gowc/types.h"
#include "gow1/core/trig.h"
#include "gow1/engine/model.h"
#include "gow1/engine/object.h"
#include "gow1/engine/util_rng.h"
#include "gow1/render/video.h"
#include "gow2/engine/coll2.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577518;   // the object handle table
extern gowc::be<gowc::u32> g_00577968;   // the player
extern gowc::be<gowc::u32> g_00576790;   // the "GBL_Global" block (+0x1d0 the screen ranges, +0xc4 the difficulty rows)
extern gowc::be<gowc::u32> g_00576758;   // set: no control turn on a camera change (follow_cam2.cpp)
extern gowc::be<gowc::u16> g_005434a0;   // the difficulty
extern gowc::be<gowc::u32> g_006b9ce8;   // the default collision level
extern gowc::u8 g_00821fc8[0x414];       // the engine's class table (+0x4c the post office)
}

namespace gowc::foe {
struct PatrolSite;
u16 enemy_path_next(f32 width, PatrolSite* s, u16 from, u16 to);   // 0x5386c (src/engine/foe/enemy_path.cpp)
}
namespace gowc::engine {
struct Actor;
f32 obj_time_rate2(ObjHdr* o, s32 group);                       // 0x24be88 (class3_track2.cpp)
u32 site_nearest2(u8* s, Vec4 p, f32 width, const Mat4* m);     // 0x52c4c (enemy1_2.cpp)
Vec4* waypoint_point(Vec4* out, const u8* wp, u16 i);           // 0x2bd934 (src/engine/engine/waypoint_point.cpp)
void actor_set_xform(Actor* a, const Mat4* m);                  // 0x65558 (actor_fields.cpp)
void message_post2(ObjClass* sys, void* instance, const void* msg);   // 0x2347b4 (post_office.cpp)
s32 group_link_proof2(u8* l);                                   // 0xe1834 (enemy1_2.cpp)
}
namespace gowc::render {
void mat4_mul(engine::Mat4* out, const engine::Mat4* a, const engine::Mat4* b);   // 0x2b7cc0
void mat4_inverse_affine(engine::Mat4* out, const engine::Mat4* in);              // 0x2b8294
}
namespace gowc::math {
void mat3_to_quat(be<f32>* out, const be<f32>* rows);                            // 0x2b7470
void quat_slerp(f32 t, f32 spins, be<f32>* out, const be<f32>* a, const be<f32>* b);   // 0x2b77e0
}

namespace gowc::game {
using engine::Mat4;
using engine::Vec4;

u8* screen_obj2();                                              // 0x11f528 (camera_object2.cpp)
u32 held_target2();                                             // 0x11f430 (camera_object2.cpp)
s32 screen_gate_near_c9(Vec4 p);                                // 0x1209c8 (pegasus_c9.cpp)
Vec4* screen_hold_point_b177(Vec4* out, u8* o);                 // 0x84be0 (screen_hold_b177.cpp)
u32 held_target_in_reach_b177(u32 o);                           // 0x85308
u8* owner_plane_flipped2(u8* out, const u8* o);                 // 0x8859c (vslots_b173.cpp)
u8* owner_vec_b8_2(u8* out, const u8* o);                       // 0x8874c
f32 float_50_b173(const u8* p);                                 // 0x88538
f32 float_48_b173(const u8* p);                                 // 0x88554
f32 record_14_scaled2(const u8* o);                             // 0x815a0
void held_flag_update2(u8* o);                                  // 0x81828
void held_target_drop_if2(u32 o);                               // 0x818ac
s32 is_held_in_mode2_b173(const u8* o);                         // 0x817c4
s32 target_in_screen_reach2(u8* t);                             // 0x816f8
void ai_charge_return2(u8* o);                                  // 0x81bd4
void post_msg_411_b173(const u8* o);                            // 0x81904 (twins_b173.cpp)
Vec4* ai_stop_speed_b180(Vec4* out, u8* a, Vec4 to, Vec4 v);    // 0x82208 (ai_actor_slots_b180.cpp)
Vec4* ai_step_blocked_b180(Vec4* out, u8* a);                   // 0x823d8
Vec4* ai_push_apart_b180(Vec4* out, u8* o);                     // 0x837b8
void ai_owner_place_set_b180(u8* tb, const Vec4* v);            // 0x88a88
void ai_owner_orient_b180(u8* tb, const Vec4* v);               // 0x88d24
void ai_turn_step_b180(u8* tb, f32 dt, Vec4 acc, Vec4 off);     // 0x88dc8
Vec4* site_point_ahead_c15(Vec4* out, u8* site, f32 ahead);     // 0x1254ac (site_path_c15.cpp)
s32 peg_flight_path_step_c12(f32 scale, u8* r, u8* arg);        // 0x1296b4 (peg_flight_c12.cpp)
void actor_minigame_tick2(u8* a);                               // 0x66e34 (creature_update2.cpp)
u32 body_push2(u8* c, Vec4* p);                                 // 0x67870 (creature_step2.cpp)
f32 creature_anim_speed2(u8* c);                                // 0x6301c (creature_move2.cpp)
u8* actor_effects_start2(f32 a, f32 b, f32 c, u8* actor, s32 which);           // 0x62ae8 (creature2.cpp)
void actor_effects_stop2(f32 a, f32 b, f32 c, u8* actor, s32 which, u8 flag);  // 0x62934
u32 hit_volumes_has_tag2(u8* hv, const char* name);             // 0xe44dc
void hit_volumes_frame2(u8* hv);                                // 0xef69c (hit_volume2.cpp)
void hit_volumes_set2(f32 t, void* hv, u8* set, u32 now);       // 0xec2e0 (reactive2.cpp)
void move_events2(u8* m);                                       // 0xea0ec (move_events2.cpp)
f32 stance_frame2(u8* s, f32 seek, f32 b, f32 c, f32 d, f32 e, f32 ff, f32 g, f32 h, s32 on);   // 0xcedd0
u8* ai_pick2(u8* blk, u8* c, u8* obj);                          // 0x12bb4 (ai_decide2.cpp)
u8* ai_choose2(f32 dist, u8* blk, u8* leaf, u8* c, u8* obj, u32, u16 room_a, u16 room_b);   // 0x13af4
s32 sphere_in_view2(Vec4 s);                                    // 0x8a670 (follow_cam2.cpp)

namespace {
be<u32>& w(u8* b, u32 off) { return *reinterpret_cast<be<u32>*>(b + off); }
be<f32>& f(u8* b, u32 off) { return *reinterpret_cast<be<f32>*>(b + off); }
be<u16>& h(u8* b, u32 off) { return *reinterpret_cast<be<u16>*>(b + off); }
u8* p8(u32 a) { return ptr<u8>(a); }

// a self-relative word: the word at p added to p (0 when the word is 0)
u32 rel(u8* p) {
    const u32 v = w(p, 0);
    return v ? v + addr_of(p) : 0u;
}
// a handle (none with its top 3 bits set) looked up in the handle table: its object, null when gone
u8* handle_obj(u32 hd) {
    if (hd & 0xe0000000u) return nullptr;
    u8* e = p8(u32(g_00577518) + 8 + (hd & 0x1ff) * 12);
    return u32(w(e, 0)) == hd ? p8(w(e, 8)) : nullptr;
}
// a node's matrix: its world one (brought up to date) when it follows a joint, else its local one
be<f32>* node_matrix(u8* n) {
    auto* wn = reinterpret_cast<engine::WorldNode*>(n);
    if (s16(wn->joint) == engine::kJointNone) return wn->local.m;
    if (u64(wn->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(wn, engine::g_xform_stamp);
    return wn->world.m;
}
// the screen object's node (its +4's +4)
u8* screen_node() { return p8(w(p8(w(screen_obj2(), 4)), 4)); }
engine::ObjHdr* hdr(u32 a) { return ptr<engine::ObjHdr>(a); }
void identity(Mat4& m) {
    for (u32 i = 0; i < 16; ++i) m.m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
}

// the hit volume set's moves (+0xa8 ring, nodes {next, prev, move}) stamped with this frame, their events run (not
// while the set's creature, +0x30, is dying: +0x168 0x2000)
void moves_stamp(u8* T) {
    u8* head = T + 0xa8;
    if (u32(w(p8(w(T, 0x30)), 0x168)) & 0x2000) return;
    for (u8* n = p8(w(head, 0)); n != head; n = p8(w(n, 0))) {
        u8* m = p8(w(n, 8));
        const u32 now = u32(render::g_video.frame);   // (0x822664)
        if (u32(w(m, 0x50)) != now) {
            w(m, 0x50) = now;
            move_events2(m);
        }
    }
}
// the set's volume data flags (+0x44 +0x5c) and every move's (+0x2b0) under `mask`
u32 moves_flags(u8* T, u32 mask) {
    u8* head = T + 0xa8;
    u32 fl = u32(w(p8(w(T, 0x44)), 0x5c)) & mask;
    for (u8* n = p8(w(head, 0)); n != head; n = p8(w(n, 0))) fl |= u32(w(p8(w(n, 8)), 0x2b0)) & mask;
    return fl;
}
bool moves_empty(u8* T) { return u32(w(T, 0xa8)) == addr_of(T) + 0xa8; }
// bit 8 of every move's data (+0x6c, byte +4); 8 with no moves
u8 moves_flag8(u8* T) {
    u8* head = T + 0xa8;
    u8 b = 8;
    for (u8* n = p8(w(head, 0)); n != head; n = p8(w(n, 0))) b &= p8(w(p8(w(n, 8)), 0x6c))[4];
    return b;
}

// a unit quaternion's rotation into rows 0..2 (w 0) of m
void quat_rows(be<f32>* m, f32 x, f32 y, f32 z, f32 qw) {
    const f32 z2 = z + z, y2 = y + y, x2 = x + x;
    const f32 zz = z * z2, yy = y * y2, xx = x * x2, wz = qw * z2, wy = qw * y2, xy = x * y2, xz = x * z2,
              wx = qw * x2, yz = y * z2;
    m[3] = 0.0f;
    m[1] = wz + xy;
    m[2] = xz - wy;
    m[0] = 1.0f - (zz + yy);
    m[4] = xy - wz;
    m[5] = 1.0f - (zz + xx);
    m[6] = yz + wx;
    m[7] = 0.0f;
    m[11] = 0.0f;
    m[8] = xz + wy;
    m[9] = yz - wx;
    m[10] = 1.0f - (yy + xx);
}
// q slerped from the instance's own turn toward `target` (rows) by the creature's animation speed x 0.95, made unit
void turn_toward(u8* a, const be<f32>* target, f32& x, f32& y, f32& z, f32& qw) {
    alignas(16) be<f32> qt[4], qn[4], out[4];
    math::mat3_to_quat(qt, target);
    be<f32>* W = node_matrix(p8(w(a, 0x3c)));
    be<f32> rows[12];
    for (u32 i = 0; i < 12; ++i) rows[i] = f32(W[i]);
    math::mat3_to_quat(qn, rows);
    const f32 t = creature_anim_speed2(a + 0x38) * 0.95f;
    math::quat_slerp(t, 0.0f, out, qn, qt);
    x = out[0]; y = out[1]; z = out[2]; qw = out[3];
    const f32 len = std::sqrt(std::fmaf(qw, qw, std::fmaf(z, z, std::fmaf(x, x, y * y))));
    if (len != 0.0f) {
        y = y / len;
        z = z / len;
        qw = qw / len;
        x = x / len;
    }
}
}  // namespace

// @gow2 00085144  1 while the actor is near both of its hold places: the screen creature's (+4) point less the turn
// block's plane (0x8859c) times its speed (+0x38) within the record's (+0x5e0 +0x10) +0x2c x 16, and its own point
// within +0x30 x 16 of the hold point (0x84be0)
s32 ai_hold_near_c18(u8* a) {
    const f32 az = f(a, 0xc0), ay = f(a, 0xbc), ax = f(a, 0xb8);
    Vec4 hp;
    screen_hold_point_b177(&hp, a);
    u8* s = p8(w(screen_obj2(), 4));
    const f32 sx = f(s, 0xe0), sz = f(s, 0xe8), sy = f(s, 0xe4);
    u8* tb = a + 0x568;
    alignas(16) u8 pl[16];
    owner_plane_flipped2(pl, tb);
    const f32 k = f(tb, 0x38);
    u8* rec = p8(rel(p8(u32(w(a, 0x5e0)) + 0x10)));
    // (PS3: no record reads its reaches near address 0; the port says "not near")
    if (!rec) return 0;
    const f32 dy = sy - k * f32(f(pl, 4)), dx = sx - k * f32(f(pl, 0)), dz = sz - k * f32(f(pl, 8));
    const f32 r1 = f(rec, 0x2c);
    if (!(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)) < r1 * r1 * 256.0f)) return 0;
    const f32 ey = ay - f32(hp.y), ex = ax - f32(hp.x), ez = az - f32(hp.z);
    const f32 r2 = f(rec, 0x30);
    return std::fmaf(ez, ez, std::fmaf(ex, ex, ey * ey)) < r2 * r2 * 256.0f ? 1 : 0;
}

// @gow2 000852c0  whether the actor may pick its next action: its countdown (+0x5e8) run out and, held (mode 2), near
// its hold places (0x85144)
s32 ai_may_choose_c18(u8* a) {
    if (!(f32(f(a, 0x5e8)) <= 0.0f)) return 0;
    if (u16(h(a, 0x5ee)) != 2) return 1;
    return ai_hold_near_c18(a);
}

// @gow2 000853d4  mode 2's push: the stop speed (0x82208) toward the hold point (0x84be0) for the screen creature's
// velocity (+0xe0), plus the screen node's -z row (less the turn block's plane, made unit) times the block's +0x4c
Vec4* ai_hold_push_c18(Vec4* out, u8* a) {
    const be<f32>* m = node_matrix(screen_node());
    const f32 nz = -f32(m[10]), ny = -f32(m[9]), mw = m[11];
    const f32 nx = -f32(m[8]);
    u8* s = p8(w(screen_obj2(), 4));
    const Vec4 v{f32(f(s, 0xe0)), f32(f(s, 0xe4)), f32(f(s, 0xe8)), f32(f(s, 0xec))};
    Vec4 hp;
    screen_hold_point_b177(&hp, a);
    Vec4 st;
    ai_stop_speed_b180(&st, a, hp, v);
    *out = st;
    u8* tb = a + 0x568;
    alignas(16) u8 pl[16];
    owner_plane_flipped2(pl, tb);
    f32 dy = ny - f32(f(pl, 4)), dx = nx - f32(f(pl, 0)), dz = nz - f32(f(pl, 8));
    const f32 pw = f(pl, 0xc);
    const f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
    if (len != 0.0f) {
        const f32 k = 1.0f / len;
        dz = dz * k;
        dx = dx * k;
        dy = dy * k;
    }
    const f32 kk = f(tb, 0x4c);   // (0x8854c)
    out->x = std::fmaf(kk, dx, f32(out->x));
    out->y = std::fmaf(kk, dy, f32(out->y));
    out->z = std::fmaf(kk, dz, f32(out->z));
    out->w = std::fmaf(-mw - pw, kk, f32(out->w));
    return out;
}

// @gow2 0008567c  mode 1: the flight record (+0x30c) stepped along its path (0x1296b4; at its end message 0x411); the
// body (+4) gets the record's velocity (+0x16c x the speed +0x5a0) and, unless +0x5e4 flag 8, the frame: up +0x15c,
// facing -+0x478 (the record's direction), the place +0x17c. With +0x5e4 flag 2 the frame banks instead: upright,
// facing away from the screen object's heading, turned about z by the record's (+0x5e0) +0x1c degrees times how
// much the velocity crosses it (-1..1 over +0x18 x 16), at the screen object's speed (+0x4e8)
void ai_flight_frame_c18(u8* a) {
    u8* q = a + 0x30c;
    u8* b = p8(w(a, 4));
    const f32 rate = engine::obj_time_rate2(hdr(w(b, 4)), 0);
    if (!peg_flight_path_step_c12(rate, q, b)) post_msg_411_b173(a);
    Mat4 M;
    const f32 bz = f(q, 0x164), by = f(q, 0x160), bx = f(q, 0x15c), bw = f(q, 0x168);
    const f32 nx = -f32(f(a, 0x478)), ny = -f32(f(a, 0x47c)), nz = -f32(f(a, 0x480)), nw = -f32(f(a, 0x484));
    M.m[4] = bx; M.m[5] = by; M.m[6] = bz; M.m[7] = bw;
    M.m[8] = nx; M.m[9] = ny; M.m[10] = nz; M.m[11] = nw;
    M.m[3] = 0.0f;
    M.m[12] = f(q, 0x17c); M.m[13] = f(q, 0x180); M.m[14] = f(q, 0x184); M.m[15] = f(q, 0x188);
    M.m[2] = std::fmaf(ny, bx, -(nx * by));
    M.m[0] = std::fmaf(nz, by, -(ny * bz));
    M.m[1] = std::fmaf(nx, bz, -(nz * bx));
    if (!(u32(w(a, 0x5e4)) & 2)) {
        f(a, 0x5a0) = f32(f(q, 0x1dc));
    } else {
        u8* s = screen_obj2();
        const f32 hz = -f32(f(s, 0x480)), hx = -f32(f(s, 0x478)), hy = -f32(f(s, 0x47c)), hw = -f32(f(s, 0x484));
        M.m[4] = 0.0f; M.m[5] = 1.0f; M.m[6] = 0.0f; M.m[7] = 0.0f;
        M.m[10] = hz; M.m[8] = hx; M.m[9] = hy; M.m[11] = hw;
        f32 cy = std::fmaf(hx, 0.0f, -(hz * 0.0f));
        f32 cx = hz - hy * 0.0f;
        f32 cz = hy * 0.0f - hx;
        const f32 len = std::sqrt(std::fmaf(cz, cz, std::fmaf(cx, cx, cy * cy)));
        if (len != 0.0f) {
            const f32 k = 1.0f / len;
            cz = cz * k;
            cx = cx * k;
            cy = cy * k;
        }
        M.m[0] = cx; M.m[1] = cy; M.m[2] = cz;
        w(reinterpret_cast<u8*>(M.m), 0xc) = 0u;
        const f32 sv = f(q, 0x1dc);
        const f32 vx = sv * f32(f(q, 0x16c)), vy = sv * f32(f(q, 0x170)), vz = sv * f32(f(q, 0x174));
        u8* rec = p8(w(a, 0x5e0));
        const f32 r18 = f(rec, 0x18);
        const f32 lim = r18 * 16.0f;
        const f32 d = std::fmaf(vz, -cz, std::fmaf(vy, -cy, -(cx * vx)));
        f32 side = 1.0f;
        if (!(d > lim)) side = (r18 * -16.0f > d) ? -1.0f : d / lim;
        Mat4 R;
        identity(R);
        engine::mat_rotate_z(&R, side * (f32(f(rec, 0x1c)) / 360.0f * 6.28318548f));
        Mat4 P;
        render::mat4_mul(&P, &R, &M);
        const f32 r12 = M.m[12], r13 = M.m[13], r14 = M.m[14], r15 = M.m[15];
        M = P;
        M.m[12] = r12; M.m[13] = r13; M.m[14] = r14; M.m[15] = r15;
        f(a, 0x5a0) = f32(f(screen_obj2(), 0x4e8));
    }
    const f32 sp = f(a, 0x5a0);
    for (u32 i = 0; i < 4; ++i) f(b, 0xe0 + i * 4) = sp * f32(f(q, 0x16c + i * 4));
    if (!(u32(w(a, 0x5e4)) & 8))
        for (u32 i = 0; i < 16; ++i) f(b, 0x50 + i * 4) = f32(M.m[i]);
}

// @gow2 00083cac  mode 4's heading around the screen object s from the actor's point p (rate the time step, k the
// circle radius, record_14_scaled2): its way past the screen (+0x2e8 the screen's last point) against its own
// velocity (+0x118; slower than 0.001: its -z row) judged by how far it is from the circle (|d / k - 1|). Going
// well enough (at least 1) the heading is the side vector (dz, 0, -dx) turned by +-90 degrees less the rate's turn
// (the side by the velocity's cross; +0x5e4 flag 0x10 remembers it); otherwise its last heading (+0x2f8) turned by
// the rate's turn that way. y is the sine of a phase (+0x308) that runs at the rate's turn, the result made unit
// (w as it is)
Vec4* ai_circle_dir_c18(Vec4* out, u8* a, f32 rate, f32 k, Vec4 p, Vec4 s) {
    const f32 dx = f32(s.x) - f32(p.x);
    const f32 turn = (240.0f / k) * rate;
    const f32 vy = f(a, 0x11c), vx = f(a, 0x118), vz = f(a, 0x120);
    const f32 dz = f32(s.z) - f32(p.z);
    f32 hx = vx, hz = vz;
    if (!(std::fmaf(vz, vz, std::fmaf(vx, vx, vy * vy)) >= 0.001f)) {
        hx = f(a, 0xa8);
        hz = f(a, 0xb0);
    }
    const f32 dx2 = dx * dx, dz2 = dz * dz;
    const f32 dist = std::sqrt((dx2 + 0.0f) + dz2);
    const f32 qd = dist / k;
    f32 t;
    if (qd > 0.0f) t = qd >= 2.0f ? 1.0f : qd - 1.0f;
    else t = 0.0f - 1.0f;
    const f32 sdy = f32(s.y) - f32(f(a, 0x2ec)), sdx = f32(s.x) - f32(f(a, 0x2e8)), sdz = f32(s.z) - f32(f(a, 0x2f0));
    const f32 base = (f32(f(a, 0x5a0)) + 240.0f) * 0.05f;
    const f32 u = 1.0f - std::fabs(t);
    const f32 ey = 0.0f - sdy / rate, ez = hz - sdz / rate, ex = hx - sdx / rate;
    const f32 g = (dist / std::fmaf(std::sqrt(std::fmaf(ez, ez, std::fmaf(ex, ex, ey * ey))), 0.9f, base)) * (1.0f - u);
    f32 X, Z, W;
    if (!(g < 1.0f)) {
        const f32 cy = std::fmaf(dx, hz, -(dz * hx));
        const f32 c1 = dz * 0.0f - hz * 0.0f;
        const f32 c2 = std::fmaf(hx, 0.0f, -(dx * 0.0f));
        const f32 len = std::sqrt(std::fmaf(c2, c2, std::fmaf(c1, c1, cy * cy)));
        bool neg;
        if (len != 0.0f) neg = !(cy * (1.0f / len) >= 0.0f);
        else neg = cy < 0.0f;
        f32 A, B, C, A2, C2, ang;
        if (!neg) {
            ang = turn - 1.57079637f;
            w(a, 0x5e4) = u32(w(a, 0x5e4)) & ~0x10u;
            A = 0.0f - dz; B = dz * 0.0f - dx * 0.0f; C = dx;
            A2 = A * A; C2 = dx2;
        } else {
            ang = 1.57079637f - turn;
            w(a, 0x5e4) = u32(w(a, 0x5e4)) | 0x10u;
            C = 0.0f - dx; B = dx * 0.0f - dz * 0.0f; A = dz;
            C2 = C * C; A2 = dz2;
        }
        Mat4 m;
        engine::mat_from_angles(0.0f, u * ang, 0.0f, &m);
        const f32 l2 = std::sqrt(C2 + std::fmaf(B, B, A2));
        if (l2 != 0.0f) {
            const f32 kk = 1.0f / l2;
            C = C * kk;
            A = A * kk;
            B = B * kk;
        }
        X = std::fmaf(m.m[12], 0.0f, std::fmaf(C, m.m[8], std::fmaf(A, m.m[0], B * m.m[4])));
        W = std::fmaf(m.m[15], 0.0f, std::fmaf(C, m.m[11], std::fmaf(A, m.m[3], B * m.m[7])));
        Z = std::fmaf(m.m[14], 0.0f, std::fmaf(C, m.m[10], std::fmaf(A, m.m[2], B * m.m[6])));
    } else {
        const f32 ang = (u32(w(a, 0x5e4)) & 0x10) ? -turn : turn;
        Mat4 m;
        engine::mat_from_angles(0.0f, ang, 0.0f, &m);
        f32 y = f(a, 0x2fc), x = f(a, 0x2f8), z = f(a, 0x300);
        const f32 hw = f(a, 0x304);
        const f32 len = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y)));
        if (len != 0.0f) {
            const f32 kk = 1.0f / len;
            z = kk * z;
            x = x * kk;
            y = y * kk;
        }
        X = std::fmaf(hw, m.m[12], std::fmaf(z, m.m[8], std::fmaf(x, m.m[0], y * m.m[4])));
        W = std::fmaf(hw, m.m[15], std::fmaf(z, m.m[11], std::fmaf(x, m.m[3], y * m.m[7])));
        Z = std::fmaf(hw, m.m[14], std::fmaf(z, m.m[10], std::fmaf(x, m.m[2], y * m.m[6])));
    }
    f32 ph = turn + f32(f(a, 0x308));
    if (ph > 6.28318548f) ph = ph - 6.28318548f;
    else if (!(ph >= 0.0f)) ph = ph + 6.28318548f;
    f(a, 0x308) = ph;
    const f32 y = math::sin_cos(ph, 0);
    const f32 len = std::sqrt(std::fmaf(Z, Z, std::fmaf(X, X, y * y)));
    out->w = W;
    if (len == 0.0f) {
        out->z = Z;
        out->y = y;
        out->x = X;
    } else {
        const f32 kk = 1.0f / len;
        out->z = kk * Z;
        out->x = kk * X;
        out->y = y * kk;
    }
    return out;
}

// @gow2 00084194  mode 4's push: the heading (0x83cac) kept at +0x2f8 and the screen object's point at +0x2e8; the
// screen object's +0x6c0 counts a pass within 1.1 radii; the stop speed (0x82208) toward the screen object's point
// plus the heading times the radius, for the screen object's velocity (+0x118)
Vec4* ai_circle_push_c18(Vec4* out, u8* a) {
    u8* sc = screen_obj2();
    const f32 sx = f(sc, 0xb8), pz = f(a, 0xc0), py = f(a, 0xbc), px = f(a, 0xb8), pw = f(a, 0xc4);
    const f32 sz = f(sc, 0xc0), sy = f(sc, 0xbc), sw = f(sc, 0xc4);
    const f32 rate = engine::obj_time_rate2(hdr(w(a, 0x3c)), 0);
    const f32 k = record_14_scaled2(a);
    const f32 dy = sy - py, dx = sx - px, dz = sz - pz;
    Vec4 d;
    ai_circle_dir_c18(&d, a, rate, k, Vec4{px, py, pz, pw}, Vec4{sx, sy, sz, sw});
    const f32 r = record_14_scaled2(a);
    f(a, 0x2f8) = f32(d.x); f(a, 0x304) = f32(d.w); f(a, 0x2fc) = f32(d.y); f(a, 0x300) = f32(d.z);
    f(a, 0x2e8) = sx; f(a, 0x2f4) = sw; f(a, 0x2ec) = sy; f(a, 0x2f0) = sz;
    const f32 lim = record_14_scaled2(a) * 1.1f;
    const f32 dist = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
    if (lim > dist) screen_obj2()[0x6c0] = u8(screen_obj2()[0x6c0] + 1);
    const Vec4 to{std::fmaf(r, f32(d.x), sx), std::fmaf(r, f32(d.y), sy), std::fmaf(r, f32(d.z), sz),
                  std::fmaf(r, f32(d.w), sw)};
    u8* s2 = screen_obj2();
    const Vec4 v{f32(f(s2, 0x118)), f32(f(s2, 0x11c)), f32(f(s2, 0x120)), f32(f(s2, 0x124))};
    return ai_stop_speed_b180(out, a, to, v);
}

// @gow2 000843b8  the chase push (other modes): the push apart (0x837b8) x the turn block's +0x50 plus the blocked
// step (0x823d8) x +0x48. Far from the screen node (480 or more and behind its heading) the site's path is followed:
// toward the next point (800, unit) on the way from the actor's nearest point to the screen node's; a next point
// equal to its own goes on as near. Near: the screen node's -z row less the turn block's plane (unit) x +0x4c. Then
// the offset kept at the turn block's +0..+0xc eases (0.99) toward the side of the screen line (at most 160 long)
// and the stop speed (0x82208) is added toward the path's point ahead of the screen (0x1254ac) plus that offset
// plus the screen object's spread (+0x640 sideways, +0x644 up; by the distance between GBL_Global +0x1d0's +0x24
// and +0x20, x 16, unless the screen object's +0x68c flag 1), for the screen creature's velocity
Vec4* ai_chase_push_c18(Vec4* out, u8* a) {
    const f32 pw = f(a, 0xc4), pz = f(a, 0xc0), py = f(a, 0xbc), px = f(a, 0xb8);
    const be<f32>* m = node_matrix(screen_node());
    const f32 nx = m[12], ny = m[13], nz = m[14], nw = m[15];
    const f32 m8 = m[8], m9 = m[9], m10 = m[10], m11 = m[11];
    const f32 dy = ny - py, dz = nz - pz, dx = nx - px;
    u8* sc = screen_obj2();
    const f32 hx = f(sc, 0x478), hw = f(sc, 0x484), hy = f(sc, 0x47c), hz = f(sc, 0x480);
    u8* s4 = p8(w(screen_obj2(), 4));
    const Vec4 v{f32(f(s4, 0xe0)), f32(f(s4, 0xe4)), f32(f(s4, 0xe8)), f32(f(s4, 0xec))};
    const f32 dist = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
    bool near = true;
    if (!(dist < 480.0f) && !(std::fmaf(-hz, dz, std::fmaf(-hy, dy, -(hx * dx))) > 0.0f)) near = false;
    u8* tb = a + 0x568;
    Vec4 push;
    ai_push_apart_b180(&push, a);
    const f32 k1 = float_50_b173(tb);
    out->x = k1 * f32(push.x);
    out->y = k1 * f32(push.y);
    out->z = k1 * f32(push.z);
    out->w = k1 * f32(push.w);
    Vec4 blk;
    ai_step_blocked_b180(&blk, a);
    const f32 k2 = float_48_b173(tb);
    out->w = std::fmaf(k2, f32(blk.w), f32(out->w));
    out->x = std::fmaf(k2, f32(blk.x), f32(out->x));
    out->y = std::fmaf(k2, f32(blk.y), f32(out->y));
    out->z = std::fmaf(k2, f32(blk.z), f32(out->z));
    if (!near) {
        Mat4 id;
        identity(id);
        u8* site = p8(w(a, 0x2c));
        const u32 to = engine::site_nearest2(site, Vec4{nx, ny, nz, nw}, 0.0f, &id);
        const u32 from = engine::site_nearest2(p8(w(a, 0x2c)), Vec4{px, py, pz, pw}, 0.0f, &id);
        const u16 next = foe::enemy_path_next(0.0f, ptr<foe::PatrolSite>(w(a, 0x2c)), u16(from), u16(to));
        Vec4 wp;
        engine::waypoint_point(&wp, p8(w(p8(w(a, 0x2c)), 0x10)), next);
        if (s16(u16(from)) != s16(next)) {
            f32 ey = f32(wp.y) - py, ex = f32(wp.x) - px, ez = f32(wp.z) - pz;
            const f32 len = std::sqrt(std::fmaf(ez, ez, std::fmaf(ex, ex, ey * ey)));
            if (len != 0.0f) {
                const f32 k = 1.0f / len;
                ez = ez * k;
                ex = ex * k;
                ey = ey * k;
            }
            const f32 ew = f32(wp.w) - pw;
            out->x = std::fmaf(ex, 800.0f, f32(out->x));
            out->y = std::fmaf(ey, 800.0f, f32(out->y));
            out->z = std::fmaf(ez, 800.0f, f32(out->z));
            out->w = std::fmaf(ew, 800.0f, f32(out->w));
            f(tb, 0xc) = 0.0f;
            f(tb, 0) = 0.0f;
            f(tb, 4) = 0.0f;
            f(tb, 8) = 0.0f;
            return out;
        }
    } else {
        alignas(16) u8 pl[16];
        owner_plane_flipped2(pl, tb);
        f32 ey = -m9 - f32(f(pl, 4)), ex = -m8 - f32(f(pl, 0)), ez = -m10 - f32(f(pl, 8));
        const f32 plw = f(pl, 0xc);
        const f32 len = std::sqrt(std::fmaf(ez, ez, std::fmaf(ex, ex, ey * ey)));
        if (len != 0.0f) {
            const f32 k = 1.0f / len;
            ez = ez * k;
            ex = ex * k;
            ey = ey * k;
        }
        const f32 kk = f(tb, 0x4c);   // (0x8854c)
        out->x = std::fmaf(ex, kk, f32(out->x));
        out->y = std::fmaf(ey, kk, f32(out->y));
        out->z = std::fmaf(kk, ez, f32(out->z));
        out->w = std::fmaf(-m11 - plw, kk, f32(out->w));
    }
    Vec4 wp;
    site_point_ahead_c15(&wp, p8(w(a, 0x2c)), f(tb, 0x2c));
    const f32 dot = std::fmaf(hz, -dz, std::fmaf(hx, -dx, hy * -dy));
    f32 ew = std::fmaf(-hw, dot, -(nw - pw));
    f32 ey = -dy - hy * dot, ex = -dx - hx * dot, ez = -dz - hz * dot;
    const f32 l2 = std::fmaf(ez, ez, std::fmaf(ex, ex, ey * ey));
    if (!(l2 <= 25600.0f)) {
        const f32 k = 160.0f / std::sqrt(l2);
        ew = ew * k;
        ex = ex * k;
        ey = ey * k;
        ez = ez * k;
    }
    const f32 ow = std::fmaf(f32(f(tb, 0xc)), 0.99f, ew * 0.01f);
    const f32 ox = std::fmaf(f32(f(tb, 0)), 0.99f, ex * 0.01f);
    const f32 oy = std::fmaf(f32(f(tb, 4)), 0.99f, ey * 0.01f);
    const f32 oz = std::fmaf(f32(f(tb, 8)), 0.99f, ez * 0.01f);
    f(tb, 0xc) = ow;
    f(tb, 0) = ox;
    f(tb, 4) = oy;
    f(tb, 8) = oz;
    f32 t = 0.0f;
    if (!(u32(w(screen_obj2(), 0x68c)) & 1)) {
        u8* g = p8(u32(g_00576790)) + 0x1d0;
        const f32 lo = f32(f(g, 0x24)) * 16.0f;
        const f32 span = std::fmaf(f32(f(g, 0x20)), 16.0f, -lo);
        t = (dist - lo) / span;
        if (!(t > 0.0f)) t = 0.0f;
        else if (!(t < 1.0f)) t = 1.0f;
    }
    u8* s3 = screen_obj2();
    const f32 s644 = f(s3, 0x644), s640 = f(s3, 0x640);
    u8* s5 = screen_obj2();
    const f32 up = t * s644, side = t * s640;
    const f32 ax = -f32(f(s5, 0x478)), az = -f32(f(s5, 0x480)), ay = -f32(f(s5, 0x47c));
    const f32 by = f(s5, 0x46c), bx = f(s5, 0x468), bz = f(s5, 0x470), bw = f(s5, 0x474);
    const f32 cz = std::fmaf(ay, bx, -(ax * by));
    const f32 cy = std::fmaf(ax, bz, -(az * bx));
    const f32 cx = std::fmaf(az, by, -(ay * bz));
    const Vec4 to{(f32(wp.x) + ox) + std::fmaf(side, cx, up * bx), (f32(wp.y) + oy) + std::fmaf(side, cy, up * by),
                  (f32(wp.z) + oz) + std::fmaf(side, cz, up * bz), (f32(wp.w) + ow) + std::fmaf(side, 0.0f, up * bw)};
    Vec4 st;
    ai_stop_speed_b180(&st, a, to, v);
    out->x = f32(out->x) + f32(st.x);
    out->y = f32(out->y) + f32(st.y);
    out->z = f32(out->z) + f32(st.z);
    out->w = f32(out->w) + f32(st.w);
    return out;
}

namespace {
// mode 2 out of the screen gate: the held set's branch (rec +0x14 / +0x10) by the side of the screen line the actor
// is on (beyond 0.75 x the screen object's slot 17 either way), unless "SCR_BoundBranchOverride", the screen
// object's +0x68c flags 0x40 / 1 / 0x100, a set already on either branch or a current choice (+0x14)
void bound_branch(u8* a, u8* rec, f32 ax, f32 ay, f32 az) {
    u8* sc = screen_obj2();
    u8* T = p8(w(a, 0x1f8));
    const f32 hx = f(sc, 0x478), hz = f(sc, 0x480);
    const f32 qx = f(sc, 0x488), bz = f(sc, 0x470), by = f(sc, 0x46c), bx = f(sc, 0x468);
    const f32 hy = f(sc, 0x47c);
    const f32 qz = f(sc, 0x490), qy = f(sc, 0x48c);
    if (hit_volumes_has_tag2(T, "SCR_BoundBranchOverride")) return;
    if (u32(w(screen_obj2(), 0x68c)) & 0x40) return;
    if (u32(w(screen_obj2(), 0x68c)) & 1) return;
    if (u32(w(screen_obj2(), 0x68c)) & 0x100) return;
    u8* X = p8(w(T, 0xb0));
    if ((X ? u32(w(X, 0x68)) : 0u) == rel(rec + 0x14)) return;
    if ((X ? u32(w(X, 0x68)) : 0u) == rel(rec + 0x10)) return;
    if (u32(w(a, 0x14))) return;
    const f32 nz = -hz, nx = -hx, ny = -hy;
    const f32 dy = ay - qy, dx = ax - qx, dz = az - qz;
    const f32 A = std::fmaf(nx, bz, -(nz * bx));
    const f32 B = std::fmaf(ny, bx, -(nx * by));
    const f32 C = std::fmaf(nz, by, -(ny * bz));
    const f32 side = std::fmaf(B, dz, std::fmaf(C, dx, A * dy));
    if (!(engine::vcall<f32>(screen_obj2(), 17) * 0.75f >= side)) {
        hit_volumes_set2(-1.0f, T, p8(rel(rec + 0x14)), 1);
        return;
    }
    if (engine::vcall<f32>(screen_obj2(), 17) * -0.75f > side) hit_volumes_set2(-1.0f, T, p8(rel(rec + 0x10)), 1);
}

// the actor's frame (+0x88..+0xc4) with its point (row 3) pushed out of other bodies (0x67870)
void body_push(u8* a) {
    Mat4 c;
    for (u32 i = 0; i < 16; ++i) c.m[i] = f32(f(a, 0x88 + i * 4));
    Vec4 p{f32(c.m[12]), f32(c.m[13]), f32(c.m[14]), f32(c.m[15])};
    body_push2(a + 0x38, &p);
    for (u32 i = 0; i < 12; ++i) f(a, 0x88 + i * 4) = f32(c.m[i]);
    f(a, 0xb8) = f32(p.x);
    f(a, 0xbc) = f32(p.y);
    f(a, 0xc0) = f32(p.z);
    f(a, 0xc4) = f32(p.w);
}

struct Msg {
    be<u16> type;
    u8 _pad[2];
    be<u32> a, b, c, d;
};
void post(u8* a, u16 type) {
    Msg m;
    m.d = 0u;
    m.type = type;
    m.a = 0u;
    m.b = 0u;
    m.c = 0u;
    engine::message_post2(ptr<engine::ObjClass>(u32(*reinterpret_cast<be<u32>*>(g_00821fc8 + 0x4c))),
                          p8(w(a, 0x3c)), &m);
}
}  // namespace

// @gow2 00085b04  the actor's frame (the +0x38 thunk 0x3a2030; always 1). Nothing without a screen object; a rider
// handle (+0x1f0) whose mount no longer carries this actor is dropped; while the screen object's +0x3c +0x108 is
// below 0.25 only the hit volume set's frame (0xef69c) runs. A set (or move) with flags 0x600000 attaches the actor
// to its handle's object (+0x4c): the actor's joint (slot 10's +0xec) matched to that object's joint (its slot 13's
// +0xec), the velocity the screen object's heading x -speed, and in mode 2 the hold effects. Otherwise: the
// countdown runs, the mode's push (see the file comment) is worked out, the stance (slot 10) plays and gives a step;
// falling (+0x1a4 0x8000) the actor drops (-800 a second once its set's clip played); else it follows the screen
// object's flight (+0x5e4 flag 4 or no confusion) or turns toward the push (0x88dc8), then is pushed out of bodies.
// Its instance turns toward the frame (held: toward the screen's, its point kept within the screen's +0x1d4 radius).
// Hitting the level on the way (unless 0x1000000 flags or 0x576758) makes it fall (message 0x405). Then: falling
// ends the frame (charge back, set frame); a run-out timer (+0x1a8) posts 0x3f0; with no choice (+0x14) and the
// moves allowing it a new action is picked against the player (0x12bb4 / 0x13af4) with its room costs and timer;
// the actor's head joint looks at the screen creature; the set aims at the screen creature's first handle; out of
// view the countdown restarts at the record's +0x20 + random x +0x24
s32 ai_screen_actor_frame_c18(u8* a) {
    u8* sc = screen_obj2();
    if (!sc) return 1;
    u8* o = a + 0x38;
    held_flag_update2(a);
    actor_minigame_tick2(o);
    if (u8* x = handle_obj(w(a, 0x1f0))) {
        if ((u32(w(x, 0x168)) & 0x2000) && handle_obj(w(x, 0x1b4)) != o) w(a, 0x1f0) = 0u;
    }
    if (!(f32(f(p8(w(sc, 0x3c)), 0x108)) >= 0.25f)) {
        if (u32(w(a, 0x1f8))) hit_volumes_frame2(p8(w(a, 0x1f8)));
        return 1;
    }
    u8* T = p8(w(a, 0x1f8));
    moves_stamp(T);
    if (moves_flags(T, 0x600000)) {
        u8* H = handle_obj(w(p8(w(a, 0x1f8)), 0x4c));
        u8* X = engine::vcall<u8*>(a, 10);
        auto* am = ptr<engine::Model>(w(p8(w(a, 0x3c)), 0xfc));
        const Mat4 mA = am->local_joints.get()[s16(u16(h(X, 0xec)))];
        // (PS3 as well: H is not checked; it is there whenever a set asks for the attach)
        auto* hm = ptr<engine::Model>(w(p8(w(H, 4)), 0xfc));
        u8* Y = engine::vcall<u8*>(H, 13);
        const s16 jy = s16(u16(h(Y, 0xec)));
        if (u64(hm->stamp) != u64(engine::g_xform_stamp)) engine::model_update(hm, engine::g_xform_stamp);
        const Mat4 mB = hm->world_joints.get()[jy];
        Mat4 inv, R;
        render::mat4_inverse_affine(&inv, &mA);
        render::mat4_mul(&R, &inv, &mB);
        auto* in = ptr<engine::Node>(w(a, 0x3c));
        in->local = R;
        engine::node_touch(in);
        for (u32 i = 0; i < 16; ++i) f(a, 0x88 + i * 4) = f32(R.m[i]);
        engine::actor_set_xform(reinterpret_cast<engine::Actor*>(o), &R);
        u8* s2 = screen_obj2();
        const f32 k = -(f32(f(s2, 0x4e8)) * f32(f(s2, 0x698)));
        for (u32 i = 0; i < 4; ++i) f(a, 0x118 + i * 4) = k * -f32(f(sc, 0x478 + i * 4));
        f(a, 0x128) = 0.0f; f(a, 0x134) = 0.0f; f(a, 0x12c) = 0.0f; f(a, 0x130) = 0.0f;
        w(a, 0x1a4) = u32(w(a, 0x1a4)) & ~0x06000000u;
        if (u16(h(a, 0x5ee)) != 2) return 1;
        if (!held_target_in_reach_b177(addr_of(a))) return 1;
        u8* rec = p8(rel(p8(u32(w(a, 0x5e0)) + 0x10)));
        actor_effects_start2(1.0f, 0.0f, 0.0f, o, -1);
        u8* tb = a + 0x568;
        const f32 r = f32(f(rec, 0x1c)) * 16.0f;
        f(tb, 0x44) = r;
        f(tb, 0x40) = r;
        f(tb, 0x3c) = f32(f(rec, 0x20)) * 16.0f;
        return 1;
    }
    const f32 old_w = f(a, 0xc4), old_z = f(a, 0xc0), old_y = f(a, 0xbc), old_x = f(a, 0xb8);
    const f32 t0 = f(a, 0x5e8);
    f(a, 0x5e8) = t0 - engine::obj_time_rate2(hdr(w(a, 0x3c)), 0);
    u32 st = w(a, 0x1a4);
    if (st & 0x02000000) {
        f(a, 0x578) = f32(f(a, 0x128));
        f(a, 0x584) = f32(f(a, 0x134));
        f(a, 0x57c) = f32(f(a, 0x12c));
        f(a, 0x580) = f32(f(a, 0x130));
        f(a, 0x128) = 0.0f; f(a, 0x134) = 0.0f; f(a, 0x12c) = 0.0f; f(a, 0x130) = 0.0f;
        st = u32(w(a, 0x1a4)) & ~0x06000000u;
        w(a, 0x1a4) = st;
    }
    Vec4 P{0.0f, 0.0f, 0.0f, 0.0f};   // the mode's push (mode 1: none; it is not used then)
    if (!(st & 0x8000)) {
        const u16 mode = h(a, 0x5ee);
        if (mode == 1) {
            ai_flight_frame_c18(a);
        } else if (mode == 4) {
            ai_circle_push_c18(&P, a);
        } else if (mode == 2) {
            u8* tb = a + 0x568;
            if (held_target_in_reach_b177(addr_of(a))) {
                u8* rec = p8(rel(p8(u32(w(a, 0x5e0)) + 0x10)));
                actor_effects_start2(1.0f, 0.0f, 0.0f, o, -1);
                const f32 r = f32(f(rec, 0x1c)) * 16.0f;
                f(tb, 0x44) = r;
                f(tb, 0x40) = r;
                f(tb, 0x3c) = f32(f(rec, 0x20)) * 16.0f;
                const f32 qz = f(a, 0xc0), qx = f(a, 0xb8), qw = f(a, 0xc4), qy = f(a, 0xbc);
                screen_obj2();
                if (!screen_gate_near_c9(Vec4{qx, qy, qz, qw})) bound_branch(a, rec, qx, qy, qz);
            } else {
                u8* rec = p8(rel(p8(u32(w(a, 0x5e0)) + 0xc)));
                actor_effects_stop2(1.0f, 1.0f, 0.0f, o, -1, 1);
                // (PS3: no record reads its speeds at address 0; the port leaves the turn block as it is)
                if (rec) {
                    const f32 r = f32(f(rec, 0)) * 16.0f;
                    f(tb, 0x44) = r;
                    f(tb, 0x40) = r;
                    f(tb, 0x3c) = f32(f(rec, 4)) * 16.0f;
                }
            }
            ai_hold_push_c18(&P, a);
        } else {
            ai_chase_push_c18(&P, a);
        }
    }
    // the stance's step in the frame's axes
    f32 Dx = 0.0f, Dy = 0.0f, Dz = 0.0f, Dw = 0.0f;
    if (engine::vcall<u8*>(a, 10)) {
        f32 m[12];
        for (u32 i = 0; i < 12; ++i) m[i] = f(a, 0x88 + i * 4);
        u8* S = engine::vcall<u8*>(a, 10);
        u8* T2 = p8(w(a, 0x1f8));
        if (moves_empty(T2) || moves_flag8(T2)) {
            if (!(u32(w(a, 0x1a4)) & 0x8000)) {
                u16 want = 2;
                if (!target_in_screen_reach2(a)) {
                    want = 1;
                    if (is_held_in_mode2_b173(a)) {
                        const f32 ex = f32(f(sc, 0x488)) - f32(f(a, 0xb8));
                        const f32 ey = f32(f(sc, 0x48c)) - f32(f(a, 0xbc));
                        const f32 ez = f32(f(sc, 0x490)) - f32(f(a, 0xc0));
                        const f32 dot = std::fmaf(-f32(f(sc, 0x480)), ez,
                                                  std::fmaf(-f32(f(sc, 0x47c)), ey, -(f32(f(sc, 0x478)) * ex)));
                        if (dot > 0.0f) want = 3;
                    }
                }
                h(S, 0xd2) = want;
                w(S, 0xd8) = 0u;
                T2 = p8(w(a, 0x1f8));
            }
        }
        u8* X = p8(w(T2, 0xb0));
        const s32 on = X ? s32((p8(w(X, 0x6c))[4] >> 3) & 1) : 1;
        stance_frame2(S, -1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, f(a, 0x198), on);
        const f32 s0 = f(S, 0x78), s1 = f(S, 0x7c), s2 = f(S, 0x80);
        Dx = std::fmaf(s2, m[8], std::fmaf(s0, m[0], s1 * m[4]));
        Dy = std::fmaf(s2, m[9], std::fmaf(s0, m[1], s1 * m[5]));
        Dz = std::fmaf(s2, m[10], std::fmaf(s0, m[2], s1 * m[6]));
        Dw = std::fmaf(s2, m[11], std::fmaf(s0, m[3], s1 * m[7]));
    }
    u8* tb = a + 0x568;
    if (u32(w(a, 0x1a4)) & 0x8000) {
        // falling: the set's clip played (or 0.99 of it) speeds the fall
        f32 c[16];
        for (u32 i = 0; i < 16; ++i) c[i] = f(a, 0x88 + i * 4);
        u8* T3 = p8(w(a, 0x1f8));
        u8* X = p8(w(T3, 0xb0));
        if (X && f32(f(p8(w(T3, 0x30)), 0x170)) <= 0.0f && (p8(w(X, 0x6c))[4] & 1)) {
            u8* xs = p8(w(X, 4));
            f32 len = 0.0f;
            if (u32(w(xs, 0x3c))) len = f(p8(w(xs, 0x3c)), 0x14);
            const f32 q = f32(f(xs, 0xc)) / len;
            if (q > 0.0f && (!(q < 1.0f) || q > 0.99f)) {
                const f32 vw = f(a, 0x124), vz = f(a, 0x120), vy = f(a, 0x11c), vx = f(a, 0x118);
                const f32 r = engine::obj_time_rate2(hdr(w(a, 0x3c)), 0);
                f(a, 0x118) = vx + 0.0f;
                f(a, 0x11c) = std::fmaf(r, -800.0f, vy);
                f(a, 0x124) = vw + 0.0f;
                f(a, 0x120) = vz + 0.0f;
            }
        }
        const f32 vw = f(a, 0x124), vz = f(a, 0x120), vy = f(a, 0x11c), vx = f(a, 0x118);
        const f32 r = engine::obj_time_rate2(hdr(w(a, 0x3c)), 0);
        for (u32 i = 0; i < 12; ++i) f(a, 0x88 + i * 4) = c[i];
        f(a, 0xc4) = std::fmaf(vw, r, Dw + c[15]);
        f(a, 0xb8) = std::fmaf(vx, r, Dx + c[12]);
        f(a, 0xbc) = std::fmaf(vy, r, Dy + c[13]);
        f(a, 0xc0) = std::fmaf(vz, r, Dz + c[14]);
    } else if (u32(w(a, 0x5e4)) & 8) {
        body_push(a);
    } else if (u16(h(a, 0x5ee)) != 1) {
        bool follow = true;
        const u32 g = w(a, 0x5e4);
        if (!((g & 4) && !(u32(w(screen_obj2(), 0x68c)) & 1) && !(u32(w(screen_obj2(), 0x68c)) & 0x40))) {
            if (hit_volumes_has_tag2(p8(w(a, 0x1f8)), "SCR_PegAINoConfuse")) {
                follow = false;
            } else if (u8* s = screen_obj2()) {
                if (f32(f(s, 0x680)) <= 0.0f) follow = false;
                else if (u32(w(s, 0x6c4)) && held_target2() == addr_of(a)) follow = false;
            }
        }
        if (follow) {
            u8* b = sc + 0x30c;
            const f32 sp = f(b, 0x1dc);
            f(a, 0x118) = std::fmaf(sp, f32(f(b, 0x16c)), f32(f(tb, 0x10)));
            f(a, 0x11c) = std::fmaf(sp, f32(f(b, 0x170)), f32(f(tb, 0x14)));
            f(a, 0x120) = std::fmaf(sp, f32(f(b, 0x174)), f32(f(tb, 0x18)));
            f(a, 0x124) = std::fmaf(sp, f32(f(b, 0x178)), f32(f(tb, 0x1c)));
            f(a, 0x578) = 0.0f; f(a, 0x584) = 0.0f; f(a, 0x57c) = 0.0f; f(a, 0x580) = 0.0f;
            alignas(16) u8 pb[16];
            owner_vec_b8_2(pb, tb);
            const f32 qx = Dx + f32(f(pb, 0)), qy = Dy + f32(f(pb, 4)), qz = Dz + f32(f(pb, 8));
            const f32 vz = f(a, 0x120), vy = f(a, 0x11c), vx = f(a, 0x118);
            const f32 r = engine::obj_time_rate2(hdr(w(a, 0x3c)), 0);
            const Vec4 np{std::fmaf(vx, r, qx), std::fmaf(vy, r, qy), std::fmaf(vz, r, qz), 1.0f};
            ai_owner_place_set_b180(tb, &np);
            const Vec4 vv{f32(f(a, 0x118)), f32(f(a, 0x11c)), f32(f(a, 0x120)), f32(f(a, 0x124))};
            engine::obj_time_rate2(hdr(w(a, 0x3c)), 0);
            ai_owner_orient_b180(tb, &vv);
        } else {
            const f32 r = engine::obj_time_rate2(hdr(w(a, 0x3c)), 0);
            ai_turn_step_b180(tb, r, P, Vec4{Dx, Dy, Dz, Dw});
        }
        body_push(a);
    }
    // the instance turns toward the frame
    auto* in = ptr<engine::Node>(w(a, 0x3c));
    if (is_held_in_mode2_b173(a)) {
        const f32 nx = -f32(f(sc, 0x478)), ny = -f32(f(sc, 0x47c)), nz = -f32(f(sc, 0x480)), nw = -f32(f(sc, 0x484));
        const f32 bx = f(sc, 0x468), by = f(sc, 0x46c), bz = f(sc, 0x470), bw = f(sc, 0x474);
        be<f32> rows[12];
        rows[0] = std::fmaf(nz, by, -(ny * bz));
        rows[1] = std::fmaf(nx, bz, -(nz * bx));
        rows[2] = std::fmaf(ny, bx, -(nx * by));
        w(reinterpret_cast<u8*>(rows), 0xc) = 0u;
        rows[4] = bx; rows[5] = by; rows[6] = bz; rows[7] = bw;
        rows[8] = nx; rows[9] = ny; rows[10] = nz; rows[11] = nw;
        f32 x, y, z, qw;
        turn_toward(a, rows, x, y, z, qw);
        u8* b = screen_obj2() + 0x30c;
        f32 px = f(a, 0xb8), py = f(a, 0xbc), pz = f(a, 0xc0);
        const f32 dy = py - f32(f(b, 0x180)), dx = px - f32(f(b, 0x17c)), dz = pz - f32(f(b, 0x184));
        const f32 uy = f(b, 0x170), ux = f(b, 0x16c), uz = f(b, 0x174), rad = f(b, 0x1d4);
        const f32 dot = std::fmaf(dz, uz, std::fmaf(dx, ux, dy * uy));
        const f32 oy = dot * uy, ox = dot * ux, oz = dot * uz;
        f32 ry = dy - oy, rx = dx - ox, rz = dz - oz;
        const f32 len = std::sqrt(std::fmaf(rz, rz, std::fmaf(rx, rx, ry * ry)));
        if (!(rad >= len) && u32(w(a, 0x5f0)) == 0) {
            f32 c[12];
            for (u32 i = 0; i < 12; ++i) c[i] = f(a, 0x88 + i * 4);
            const f32 cx = f(b, 0x17c), cz = f(b, 0x184), cy = f(b, 0x180);
            if (len != 0.0f) {
                const f32 k = 1.0f / len;
                rz = rz * k;
                rx = rx * k;
                ry = ry * k;
            }
            for (u32 i = 0; i < 12; ++i) f(a, 0x88 + i * 4) = c[i];
            f(a, 0xb8) = std::fmaf(rad, rx, ox + cx);
            f(a, 0xbc) = std::fmaf(ry, rad, oy + cy);
            f(a, 0xc0) = std::fmaf(rz, rad, oz + cz);
            f(a, 0xc4) = 1.0f;
            pz = f(a, 0xc0);
            py = f(a, 0xbc);
            px = f(a, 0xb8);
        }
        quat_rows(in->local.m, x, y, z, qw);
        in->local.m[15] = f32(f(a, 0xc4));
        in->local.m[12] = px;
        in->local.m[13] = py;
        in->local.m[14] = pz;
    } else {
        be<f32> rows[12];
        for (u32 i = 0; i < 12; ++i) rows[i] = f32(f(a, 0x88 + i * 4));
        f32 x, y, z, qw;
        turn_toward(a, rows, x, y, z, qw);
        quat_rows(in->local.m, x, y, z, qw);
        in->local.m[15] = f32(f(a, 0xc4));
        in->local.m[12] = f32(f(a, 0xb8));
        in->local.m[13] = f32(f(a, 0xbc));
        in->local.m[14] = f32(f(a, 0xc0));
    }
    engine::node_touch(in);
    // the segment from the old point to the new one
    CollQuery2& q = coll_query2();
    q._00 = 0x80000000u;
    q._20 = 0u;
    q.flags = 2u;
    q.mask = 0x00a10000u;
    q._10[1] = u32(w(a, 0x3c));
    q.report = nullptr;
    q._10[0] = 0u;
    q._10[2] = 0u;
    q.data = 0u;
    T = p8(w(a, 0x1f8));
    moves_stamp(T);
    if (!moves_flags(T, 0x01000000) && u32(g_00576758) == 0 &&
        level_hit_segment2(u32(g_006b9ce8), Vec4{old_x, old_y, old_z, old_w},
                           Vec4{f32(f(a, 0xb8)), f32(f(a, 0xbc)), f32(f(a, 0xc0)), f32(f(a, 0xc4))})) {
        node_matrix(p8(w(a, 0x3c)));
        Msg m;
        m.d = 0u;
        m.type = 0x405;
        m.a = 0u;
        m.b = 0u;
        m.c = 0u;
        held_target_drop_if2(addr_of(a));
        w(a, 0x1a4) = u32(w(a, 0x1a4)) | 0x8000u;
        engine::message_post2(ptr<engine::ObjClass>(u32(*reinterpret_cast<be<u32>*>(g_00821fc8 + 0x4c))),
                              p8(w(a, 0x3c)), &m);
    }
    if (u32(w(a, 0x1a4)) & 0x8000) {
        ai_charge_return2(a);
        held_target_drop_if2(addr_of(a));
        if (u32(w(a, 0x1f8))) hit_volumes_frame2(p8(w(a, 0x1f8)));
        w(a, 0x5e4) = u32(w(a, 0x5e4)) & ~0xcu;
        return 1;
    }
    if (f32(f(a, 0x1a8)) <= 0.0f) {
        ai_charge_return2(a);
        held_target_drop_if2(addr_of(a));
        post(a, 0x3f0);
    } else {
        u32 cur = w(a, 0x14);
        bool check_cur = true;
        if (!cur) {
            u8* T4 = p8(w(a, 0x1f8));
            if (!moves_empty(T4) && moves_flag8(T4) == 0) {
                check_cur = false;
            } else if (ai_may_choose_c18(a) && u32(g_00577968)) {
                check_cur = false;
                u8* blk = a + 0x10;
                u8* leaf = ai_pick2(blk, o, p8(w(p8(u32(g_00577968)), 4)));
                w(a, 0x18) = addr_of(leaf);
                if (leaf) {
                    const be<f32>* A = node_matrix(p8(w(a, 0x3c)));
                    u8* pc = p8(w(p8(u32(g_00577968)), 4));
                    u8* L = p8(w(pc, 0x1c4));
                    const f32 ax = A[12], az = A[14], ay = A[13];
                    const be<f32>* B = node_matrix(p8(w(p8(w(p8(u32(g_00577968)), 4)), 4)));
                    const f32 dy = ay - f32(B[13]), dx = ax - f32(B[12]), dz = az - f32(B[14]);
                    const f32 dist = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
                    u32 ra = 0;
                    if (!(L[0x1a] & 1) && !engine::group_link_proof2(L) && u32(g_00576758) == 0) ra = h(L, 0x16);
                    const u32 have_a = h(L, 0x12);
                    u32 rb = 0;
                    if (!(L[0x1a] & 1) && !engine::group_link_proof2(L) && u32(g_00576758) == 0) rb = h(L, 0x18);
                    u8* ch = ai_choose2(dist, blk, leaf, o, p8(w(p8(u32(g_00577968)), 4)), 0, u16(ra - have_a),
                                        u16(rb - u32(h(L, 0x14))));
                    w(a, 0x14) = addr_of(ch);
                    if (ch) {
                        h(L, 0x12) = u16(u32(h(ch, 0x10)) + u32(h(L, 0x12)));
                        h(L, 0x14) = u16(u32(h(ch, 0x12)) + u32(h(L, 0x14)));
                        const u32 hf = h(ch, 0x14);
                        const f32 v = std::bit_cast<f32>(((hf << 16) & 0x80000000u) | ((hf << 13) & 0x0fffe000u)) /
                                      std::bit_cast<f32>(0x07800000u);   // (a half-float: 2^-112 rebias)
                        u8* gbl = p8(u32(g_00576790)) + 0xc4;
                        const s32 rw = s32(u32(w(gbl, 0)));
                        u8* tab = rw ? gbl + (rw >> 12) : nullptr;
                        // (PS3: a zero table word reads low memory; the table is always there, the port reads 0)
                        const f32 kd = tab ? f32(f(tab + s16(u16(g_005434a0)) * 0x38, 0x30)) : 0.0f;
                        f(a, 0x5e8) = v * kd;
                        if (ch[0] == 0) {
                            if (u8* set = p8(rel(ch + 0x18))) hit_volumes_set2(-1.0f, p8(w(a, 0x1f8)), set, 1);
                        }
                    }
                }
            } else {
                cur = w(a, 0x14);
            }
        }
        if (check_cur && cur && p8(cur)[0] == 0) {
            u8* T5 = p8(w(a, 0x1f8));
            if ((u32(w(p8(w(T5, 0x30)), 0x168)) & 0x2000) || moves_empty(T5) || moves_flag8(T5))
                ai_charge_return2(a);
        }
    }
    // the head joint (slot 10's +0xec) looks at the screen creature's next point
    if (auto* M = ptr<engine::Model>(w(p8(w(a, 0x3c)), 0xfc))) {
        u8* X = engine::vcall<u8*>(a, 10);
        // (PS3: no stance reads its joint at 0xec; the port leaves the joints as they are)
        if (X) {
            const s16 j = s16(u16(h(X, 0xec)));
            const s16 pj = s16(u16(h(p8(w(reinterpret_cast<u8*>(M), 0x5c)) + s32(j) * 16, 8)));
            u8* Pm;
            if (u64(M->stamp) == u64(engine::g_xform_stamp)) {
                Pm = reinterpret_cast<u8*>(M->world_joints.get() + pj);
            } else {
                engine::model_update(M, engine::g_xform_stamp);
                Pm = reinterpret_cast<u8*>(M->world_joints.get() + pj);
                if (u64(M->stamp) != u64(engine::g_xform_stamp)) engine::model_update(M, engine::g_xform_stamp);
            }
            u8* J = reinterpret_cast<u8*>(M->world_joints.get() + j);
            u8* cr = p8(w(sc, 4));
            const be<f32>* W = node_matrix(p8(w(cr, 4)));
            const f32 vz = f(cr, 0xe8), vy = f(cr, 0xe4), vx = f(cr, 0xe0), vw = f(cr, 0xec);
            const f32 wx = W[12], wz = W[14], wy = W[13], ww = W[15];
            const f32 r = engine::obj_time_rate2(hdr(w(cr, 4)), 0);
            f32 dy = std::fmaf(r, vy, wy) - f32(f(J, 0x34));
            f32 dx = std::fmaf(r, vx, wx) - f32(f(J, 0x30));
            f32 dz = std::fmaf(r, vz, wz) - f32(f(J, 0x38));
            const f32 jw = f(J, 0x3c);
            const f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
            if (len != 0.0f) {
                const f32 k = 1.0f / len;
                dz = dz * k;
                dx = dx * k;
                dy = dy * k;
            }
            f(J, 0x20) = dx;
            f(J, 0x24) = dy;
            f(J, 0x28) = dz;
            f(J, 0x2c) = std::fmaf(r, vw, ww) - jw;
            {
                const f32 z2 = f(J, 0x28), p0 = f(Pm, 0x10), y2 = f(J, 0x24), x2 = f(J, 0x20), p2 = f(Pm, 0x18),
                          p1 = f(Pm, 0x14);
                f32 cy = std::fmaf(p2, x2, -(z2 * p0));
                f32 cx = std::fmaf(p1, z2, -(p2 * y2));
                f32 cz = std::fmaf(y2, p0, -(p1 * x2));
                const f32 l = std::sqrt(std::fmaf(cz, cz, std::fmaf(cx, cx, cy * cy)));
                if (l != 0.0f) {
                    const f32 k = 1.0f / l;
                    cz = cz * k;
                    cx = cx * k;
                    cy = cy * k;
                }
                f(J, 8) = cz;
                f(J, 0) = cx;
                f(J, 4) = cy;
                f(J, 0xc) = 0.0f;
            }
            {
                const f32 x2 = f(J, 0x20), r0z = f(J, 8), r0y = f(J, 4), r0x = f(J, 0), z2 = f(J, 0x28),
                          y2 = f(J, 0x24);
                f32 ux = std::fmaf(r0x, z2, -(r0z * x2));
                f32 uy = std::fmaf(r0z, y2, -(r0y * z2));
                f32 uz = std::fmaf(r0y, x2, -(r0x * y2));
                const f32 l = std::sqrt(std::fmaf(uz, uz, std::fmaf(uy, uy, ux * ux)));
                if (l != 0.0f) {
                    const f32 k = 1.0f / l;
                    uz = uz * k;
                    uy = uy * k;
                    ux = ux * k;
                }
                w(J, 0x1c) = 0u;
                f(J, 0x10) = uy;
                f(J, 0x14) = ux;
                f(J, 0x18) = uz;
            }
        }
    }
    // the set aims at the screen creature's first handle
    if (u8* T6 = p8(w(a, 0x1f8))) {
        u32 first = 0;
        if (u8* head = p8(w(p8(w(p8(w(sc, 4)), 4)), 0xf4))) {
            for (u8* n = p8(w(head, 0)); n != head; n = p8(w(n, 0))) {
                if (!(u32(w(n, 8)) & 0xe0000000u)) {
                    first = w(n, 8);
                    break;
                }
            }
        }
        w(T6, 0x48) = first;
        if (u8* t = handle_obj(first)) {
            alignas(16) Vec4 v;
            void* const* vt = reinterpret_cast<bep<void* const>*>(t)->get();
            reinterpret_cast<void (*)(Vec4*, void*, u32)>(vt[32])(&v, t, 0u);   // slot 32: the aim point
            f(T6, 0x2c) = f32(v.w);
            f(T6, 0x20) = f32(v.x);
            f(T6, 0x24) = f32(v.y);
            f(T6, 0x28) = f32(v.z);
            f(T6, 0x5c) = -1.0f;
        }
        hit_volumes_frame2(T6);
    }
    {
        const be<f32>* A = node_matrix(p8(w(a, 0x3c)));
        const f32 x = A[12], z = A[14], y = A[13];
        const f32 r = engine::vcall<f32>(a, 17) * 16.0f;
        if (!sphere_in_view2(Vec4{x, y, z, r})) {
            const f32 base = f(p8(w(a, 0x5e0)), 0x20);
            const f32 rn = engine::rng_next(&engine::g_rng);
            f(a, 0x5e8) = std::fmaf(rn, f32(f(p8(w(a, 0x5e0)), 0x24)), base);
        }
    }
    w(a, 0x5e4) = u32(w(a, 0x5e4)) & ~0xcu;
    return 1;
}

}  // namespace gowc::game
