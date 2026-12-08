// SuperMedo God of War Collection PC - decompiled GOW2: the Pegasus flight's lock-on. Each
// checked against the asm. The lock-on aims through the screen object's (0x11f528) aim point (+0x66c / +0x670, -1..1
// on the screen): from the rider model's "zeroJoint" a point GBL +0x220 x 16 towards that screen point, and a circle
// around it on the screen GBL +0x21c x 16 wide (world units, along the camera's x axis). Screen distances are in the
// half-screen units of x16 screen points ((s - 32768) / (16 render size / 2)).
#include <bit>
#include <cmath>

#include "gowc/types.h"
#include "gow1/engine/model.h"
#include "gow1/engine/name_hash.h"
#include "gow1/engine/object.h"
#include "gow1/render/video.h"
#include "gow1/render/view.h"
#include "gow2/game/follow_cam2.h"

extern "C" {
extern gowc::be<gowc::u32> g_00576790;   // the "GBL_Global" block
extern gowc::be<gowc::u32> g_00577518;   // the object handle table (12-byte entries: +8 the handle, +0x10 the object)
extern gowc::u8 g_00576ae8[];            // the hero's actor list (ListHead; nodes {next, prev, actor holder})
extern gowc::u8 g_0056bc90[0x30];        // the player vars (+0x28 the far distance)
extern gowc::game::FollowVols2 g_follow_vols2;   // 0x576c6c (+0 the follow camera's state; its +0xc the view)
}

namespace gowc::render {
engine::Vec4* view_screen_point2(f32 depth, engine::Vec4* out, View* v, engine::Vec4 p);   // 0x29a6f8 (view.cpp)
engine::Vec4* view_world_to_screen2(engine::Vec4* out, View* v, engine::Vec4 p);            // 0x29b328 (view.cpp)
engine::Vec4* view_camera_to_world2(engine::Vec4* out, View* v, engine::Vec4 p);            // 0x29a59c (view.cpp)
}  // namespace gowc::render

namespace gowc::engine {
f32 obj_time_rate2(ObjHdr* o, s32 group);   // 0x24be88 (class3_track2.cpp)
}

namespace gowc::game {
u8* screen_obj2();                              // 0x11f528 (camera_object2.cpp)
u32 held_target2();                             // 0x11f430 (camera_object2.cpp)
u8* hv_target2(u8* hv);                         // 0xe35a0 (hit_volume2.cpp)
s32 actor_moves_8000_2(u8* a);                  // 0x62fbc (player_steps2.cpp)
s32 model_find_joint2(engine::Model* m, u32 hash);   // 0x256c6c (creature2.cpp)

namespace {
be<u32>& w(void* base, u32 off) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(base) + off); }
be<f32>& f(void* base, u32 off) { return *reinterpret_cast<be<f32>*>(static_cast<u8*>(base) + off); }
u8* p8(u32 a) { return ptr<u8>(a); }

// the follow camera's view (none without a state: a null view, as the PS3 passes)
render::View* main_view() {
    const u32 s = g_follow_vols2.state;
    return ptr<render::View>(s ? u32(w(p8(s), 0xc)) : 0u);
}
// the node's matrix: its local one (+0x20) without a joint (+0x60 -1), else its world one (+0x70), updated first
const engine::Mat4* xform_of(u8* in) {
    if (s16(*reinterpret_cast<be<u16>*>(in + 0x60)) == -1) return reinterpret_cast<const engine::Mat4*>(in + 0x20);
    if (u64(*reinterpret_cast<be<u64>*>(in + 0x68)) != u64(engine::g_xform_stamp))
        engine::node_update_world(reinterpret_cast<engine::WorldNode*>(in), engine::g_xform_stamp);
    return reinterpret_cast<const engine::Mat4*>(in + 0x70);
}
// joint j's world matrix in the model, the model brought up to date first
const engine::Mat4* joint_world(engine::Model* m, s32 j) {
    if (u64(m->stamp) != u64(engine::g_xform_stamp)) engine::model_update(m, engine::g_xform_stamp);
    return &m->world_joints.get()[j];
}
// an actor's aim point (slot 32, a hidden-return call: out, actor, which)
engine::Vec4 aim_point(u8* o, u32 which) {
    engine::Vec4 v;
    void* const* vt = reinterpret_cast<bep<void* const>*>(o)->get();
    reinterpret_cast<void (*)(engine::Vec4*, u8*, u32)>(vt[32])(&v, o, which);
    return v;
}
// the handle table's live object for h (0: stale, flagged or none)
u8* handle_obj(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
    if (u32(w(e, 0)) != h) return nullptr;
    return p8(u32(w(e, 8)));
}
// the first handle (top 3 bits clear) in the actor's instance's (+4) handle list (+0xf4), 0 when there is none
u32 first_handle(u8* actor) {
    u8* head = p8(u32(w(p8(u32(w(actor, 4))), 0xf4)));
    if (!head) return 0;
    for (u8* n = p8(u32(w(head, 0))); n != head; n = p8(u32(w(n, 0))))
        if (!(u32(w(n, 8)) & 0xe0000000u)) return w(n, 8);
    return 0;
}
// the half-screen units of the x16 screen point s
f32 sx(const engine::Vec4& s) {
    return (f32(s.x) - 32768.0f) / (f32(u32(render::g_video.render_w)) * 16.0f * 0.5f);
}
f32 sy(const engine::Vec4& s) {
    return (f32(s.y) - 32768.0f) / (f32(u32(render::g_video.render_h)) * 16.0f * 0.5f);
}

// the lock-on circle: its centre on the screen (cx, cy), its radius, and the aim point in the world (`at`)
struct LockCircle {
    f32 cx, cy, r;
    f32 ax, ay, az, aw;
};
LockCircle lock_circle() {
    u8* so = screen_obj2();
    auto* m = ptr<engine::Model>(u32(w(p8(u32(w(p8(u32(w(so, 4))), 4))), 0xfc)));
    const s32 j = model_find_joint2(m, engine::name_hash("zeroJoint", 0));
    const engine::Mat4* jm = joint_world(m, j);
    const f32 px = jm->m[12], pw = jm->m[15], pz = jm->m[14], py = jm->m[13];
    engine::Vec4 a;
    render::view_screen_point2(12.8f, &a, main_view(), engine::Vec4{f(so, 0x66c), f(so, 0x670), 0.0f, 1.0f});
    const f32 ey = f32(a.y) - py, ex = f32(a.x) - px, ez = f32(a.z) - pz;
    f32 dx = ex, dy = ey, dz = ez;
    const f32 l = std::sqrt(std::fmaf(ez, ez, std::fmaf(ex, ex, ey * ey)));
    if (l != 0.0f) {
        const f32 k = 1.0f / l;
        dz = ez * k;
        dx = ex * k;
        dy = ey * k;
    }
    u8* gbl = p8(u32(g_00576790));
    const f32 k = f32(f(gbl, 0x220)) * 16.0f;
    LockCircle c;
    c.aw = std::fmaf(f32(a.w) - pw, k, pw);
    c.ax = std::fmaf(k, dx, px);
    c.ay = std::fmaf(k, dy, py);
    c.az = std::fmaf(k, dz, pz);
    engine::Vec4 s;
    render::view_world_to_screen2(&s, main_view(), engine::Vec4{c.ax, c.ay, c.az, c.aw});
    c.cx = sx(s);
    c.cy = sy(s);
    engine::Vec4 xa;
    render::view_camera_to_world2(&xa, main_view(), engine::Vec4{1.0f, 0.0f, 0.0f, 0.0f});
    const f32 k2 = f32(f(gbl, 0x21c)) * 16.0f;
    render::view_world_to_screen2(&s, main_view(),
                                  engine::Vec4{std::fmaf(k2, f32(xa.x), c.ax), std::fmaf(k2, f32(xa.y), c.ay),
                                               std::fmaf(k2, f32(xa.z), c.az), std::fmaf(k2, f32(xa.w), c.aw)});
    const f32 ox = sx(s) - c.cx, oy = sy(s) - c.cy;
    c.r = std::sqrt(std::fmaf(ox, ox, oy * oy) + 0.0f);
    return c;
}
// the screen distance of the world point p from the circle's centre
f32 off_centre(const LockCircle& c, const engine::Vec4& p) {
    engine::Vec4 s;
    render::view_world_to_screen2(&s, main_view(), p);
    const f32 ox = sx(s) - c.cx, oy = sy(s) - c.cy;
    return std::sqrt(std::fmaf(ox, ox, oy * oy) + 0.0f);
}
}  // namespace

// @gow2 001222f0  the actor's place (its node's +4 matrix row 3) is inside the lock-on circle
bool peg_lock_in_reach_c12(u8* actor) {
    const LockCircle c = lock_circle();
    const engine::Mat4* m = xform_of(p8(u32(w(actor, 4))));
    return c.r > off_centre(c, engine::Vec4{m->m[12], m->m[13], m->m[14], m->m[15]});
}

// @gow2 001227a0  the lock-on's pick (a hidden-return handle): of the hero's listed actors (not the screen object, not
// flagged +0x168 0x2000, not the held target, no 0x8000 move) the one nearest ahead of the rider (along its node's
// row 2 negated, from its place) past GBL +0x220 x 16 and nearer than the player vars' +0x28, inside the lock-on
// circle; its first handle (0 for none)
u32 peg_lock_pick_c12() {
    u8* so = screen_obj2();
    const LockCircle c = lock_circle();
    const engine::Mat4* rm = xform_of(p8(u32(w(p8(u32(w(so, 4))), 4))));
    const f32 fx = -f32(rm->m[8]), fy = -f32(rm->m[9]), fz = -f32(rm->m[10]);
    const engine::Mat4* rp = xform_of(p8(u32(w(p8(u32(w(so, 4))), 4))));
    const f32 rx = rp->m[12], rz = rp->m[14], ry = rp->m[13];
    u8* gbl = p8(u32(g_00576790));
    u8* best = nullptr;
    f32 best_d = f(g_0056bc90, 0x28);
    u8* head = g_00576ae8;
    for (u8* n = p8(u32(w(head, 0))); n != head;) {
        u8* holder = p8(u32(w(n, 8)));
        u8* next = p8(u32(w(n, 0)));
        if (holder != screen_obj2()) {
            u8* a = p8(u32(w(holder, 4)));
            if (!(u32(w(a, 0x168)) & 0x2000) && addr_of(holder) != held_target2() && actor_moves_8000_2(a) == 0) {
                const engine::Vec4 p = aim_point(a, 0);
                const f32 d = std::fmaf(fz, f32(p.z) - rz, std::fmaf(fx, f32(p.x) - rx, fy * (f32(p.y) - ry)));
                if (f32(f(gbl, 0x220)) * 16.0f < d && best_d > d && c.r > off_centre(c, p)) {
                    best_d = d;
                    best = p8(u32(w(holder, 4)));
                }
            }
        }
        n = next;
    }
    return best ? first_handle(best) : 0u;
}

// @gow2 00127644  the lock-on's frame for the flyer `so` (its +4 actor's hit volumes +0x1c0 keep the target: +0x48
// its handle, +0x20 its aim point, +0x5c -1) with the pad `pad` (+0x18 / +0x1c the stick). Off with `so`'s +0x68c
// bit 1 or 3. The current target is kept while inside the circle (and not flagged +0x16c 0x8000); with the stick
// pushed past 0.8 it moves to the in-circle actor nearest ahead along the stick's screen direction (the camera's x / y
// axes). Without one the pick (0x1227a0) is taken. The screen's cursor node (+0x5fc) is put on the target (its hit
// volume def's (+0x44) joint (+0x14, self-relative name) scaled by +0x20 and moved +0x24 x 16 along its row 1, else
// the target's place) and activated with `so`'s bit 2 when the target is not flagged +0x16c 0x200000; else (and
// without a target) it is deactivated.
void peg_lock_step_c12(u8* so, u8* pad) {
    u8* cursor = nullptr;
    if (u8* s = screen_obj2()) cursor = p8(u32(w(s, 0x5fc)));
    u8* hvs = p8(u32(w(p8(u32(w(so, 4))), 0x1c0)));
    u8* tgt = hv_target2(hvs);
    u32 handle = 0;
    bool none = true;   // the PS3's cr4: no target kept
    bool look = false;  // a target to pick a handle from
    const u32 fl = w(so, 0x68c);
    if (!(fl & 2) && !(fl & 8)) {
        none = tgt == nullptr;
        bool pick = true;
        if (tgt && peg_lock_in_reach_c12(tgt) && !(u32(w(tgt, 0x16c)) & 0x8000)) {
            pick = false;
            const f32 x = f(pad, 0x18), y = f(pad, 0x1c);
            if (!(std::sqrt(std::fmaf(x, x, y * y) + 0.0f) <= 0.8f)) {
                f32 best_d = f(g_0056bc90, 0x28);
                engine::Vec4 ca, cb;
                render::view_camera_to_world2(&ca, main_view(), engine::Vec4{1.0f, 0.0f, 0.0f, 0.0f});
                render::view_camera_to_world2(&cb, main_view(), engine::Vec4{0.0f, 1.0f, 0.0f, 0.0f});
                const f32 dx = std::fmaf(x, f32(ca.x), y * f32(cb.x));
                const f32 dz = std::fmaf(x, f32(ca.z), y * f32(cb.z));
                const f32 dy = std::fmaf(x, f32(ca.y), y * f32(cb.y));
                u8* head = g_00576ae8;
                for (u8* n = p8(u32(w(head, 0))); n != head;) {
                    u8* holder = p8(u32(w(n, 8)));
                    u8* next = p8(u32(w(n, 0)));
                    u8* a = p8(u32(w(holder, 4)));
                    if (holder != screen_obj2() && !(u32(w(a, 0x168)) & 0x2000) && addr_of(holder) != held_target2() &&
                        tgt != a && actor_moves_8000_2(a) == 0 && peg_lock_in_reach_c12(a)) {
                        const engine::Vec4 p = aim_point(a, 0);
                        const engine::Vec4 q = aim_point(tgt, 0);
                        const f32 d = std::fmaf(dz, f32(p.z) - f32(q.z),
                                                std::fmaf(dx, f32(p.x) - f32(q.x), dy * (f32(p.y) - f32(q.y))));
                        if (d > 0.0f && best_d > d) {
                            best_d = d;
                            tgt = p8(u32(w(holder, 4)));
                        }
                    }
                    n = next;
                }
                none = tgt == nullptr;
            }
            look = tgt != nullptr;
        }
        if (pick) {
            const u32 h = peg_lock_pick_c12();
            if (h & 0xe0000000u) {
                tgt = nullptr;
                none = true;
            } else {
                none = true;
                tgt = handle_obj(h);
                look = tgt != nullptr;
                none = tgt == nullptr;
            }
        }
    } else {
        tgt = nullptr;
        none = true;
    }
    if (look) handle = first_handle(tgt);
    w(hvs, 0x48) = handle;
    if (u8* o = handle_obj(handle)) {
        const engine::Vec4 p = aim_point(o, 0);
        f(hvs, 0x20) = f32(p.x);
        f(hvs, 0x24) = f32(p.y);
        f(hvs, 0x28) = f32(p.z);
        f(hvs, 0x2c) = f32(p.w);
        f(hvs, 0x5c) = -1.0f;
    }
    if (!cursor) return;
    auto* hdr = reinterpret_cast<engine::ObjHdr*>(cursor);
    const bool active = (u32(*reinterpret_cast<be<u16>*>(cursor + 4)) & 4) != 0;
    if (none || (u32(w(tgt, 0x16c)) & 0x200000) || !(u32(w(so, 0x68c)) & 4)) {
        if (active) {
            engine::ObjClass* cls = engine::obj_class_of(hdr);
            cls->vt->deactivate(cls, hdr);
        }
        return;
    }
    // the cursor on the target
    const engine::Mat4* nm = xform_of(p8(u32(w(tgt, 4))));
    f32 px = nm->m[12], pz = nm->m[14], py = nm->m[13];
    f32 r[12];   // rows 0..2 (x, y, z, w each)
    if (u8* th = p8(u32(w(tgt, 0x1c0)))) {
        f32 j[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
        u8* def = p8(u32(w(th, 0x44)));
        const u32 rel = w(def, 0x14);
        const u32 name = rel ? rel + addr_of(def + 0x14) : 0u;
        if (name) {
            auto* m = ptr<engine::Model>(u32(w(p8(u32(w(tgt, 4))), 0xfc)));
            const s32 ji = model_find_joint2(m, engine::name_hash(ptr<char>(name), 0));
            if (ji > -1) {
                const engine::Mat4* jm = joint_world(m, ji);
                for (u32 i = 0; i < 16; ++i) j[i] = jm->m[i];
                px = j[12];
                pz = j[14];
                py = j[13];
            }
        }
        def = p8(u32(w(th, 0x44)));
        const f32 off = f32(f(def, 0x24)) * 16.0f, s = f(def, 0x20);
        for (u32 i = 0; i < 3; ++i) {
            for (u32 k = 0; k < 3; ++k) r[i * 4 + k] = j[i * 4 + k] * s;
            r[i * 4 + 3] = j[i * 4 + 3];
        }
        pz = std::fmaf(off, j[6], pz);
        px = std::fmaf(off, j[4], px);
        py = std::fmaf(off, j[5], py);
    } else {
        const f32 id[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
        for (u32 i = 0; i < 12; ++i) r[i] = id[i];
    }
    for (u32 i = 0; i < 12; ++i) f(cursor, 0x20 + i * 4) = r[i];
    f(cursor, 0x50) = px;
    f(cursor, 0x54) = py;
    f(cursor, 0x58) = pz;
    f(cursor, 0x5c) = 1.0f;
    engine::g_xform_stamp = u64(engine::g_xform_stamp) + 1;
    const bool loose = s16(u16(*reinterpret_cast<be<u16>*>(cursor + 0x60))) == -1;
    *reinterpret_cast<be<u64>*>(cursor + 0x68) = loose ? u64(engine::g_xform_stamp) : u64(0);
    if (!active) {
        engine::ObjClass* cls = engine::obj_class_of(hdr);
        cls->vt->activate(cls, hdr);
    }
}

s32 target_in_screen_reach2(u8* t);   // 0x816f8 (vslots_b173.cpp)
u8* move_event_pick2(u8* m, s32 kind, u32 tgt, s32 tmove, s32 tcls, s32 thp, u32 want);   // 0xe6a78 (hit_volume2.cpp)
void move_queue2(f32 t, u8* m, u8* e);                                                    // 0xe3aa8 (hit_volume2.cpp)
void follow_volume_add2(u32 obj, f32 w);                                                  // 0x5665c (follow_cam2.cpp)
}  // namespace gowc::game

namespace gowc::game { gowc::u32 held_target_in_reach_b177(gowc::u32 o); }   // 0x85308 (screen_hold_b177.cpp)
extern "C" {
extern gowc::be<gowc::u32> g_00577968;   // the player
extern gowc::be<gowc::u32> g_005761f4;   // the game object (+0x3b0 the inverted look setting)
}

namespace gowc::game {
namespace {
// a half float as a float: its bits moved into place and scaled by 2^112 (0x07800000 is 2^-112)
f32 half_to_float(u16 h) {
    const u32 bits = ((u32(h) << 16) & 0x80000000u) | ((u32(h) << 13) & 0x0fffe000u);
    return std::bit_cast<f32>(bits) / std::bit_cast<f32>(0x07800000u);
}
}  // namespace

// @gow2 00127e98  the flyer's aim frame (`so` the screen object, `ctl` its pad block: +0x50 / +0x54 the stick, +0x58
// the lock-on's pad). +0x68c bit 3 while the held target is in screen reach (0x816f8); the player's +0x48 set to 1
// while its hit volumes have a target. With bit 5 (a held target that may be thrown, 0x85308): the player's
// event 0x1d (its move +0x2b8 bytes 5 / 6 reset, queued at its half time +0x12 unless flagged +8 0x400), the follow
// volume +0x5f8 added and bit 2 set; else bit 2 cleared. The aim's speed (+0x674 / +0x678: the old times the GBL's
// +0x208, plus the stick times its +0x20c, y inverted with the game object's +0x3b0 off) moves the aim point
// (+0x66c / +0x670, at the actor's time rate), each kept within GBL +0x210 (its speed stopped there); then the
// lock-on (0x127644).
void peg_aim_step_c12(u8* so, u8* ctl) {
    const u32 held = held_target2();
    u8* actor = p8(u32(w(so, 4)));
    if (held && target_in_screen_reach2(p8(held)))
        w(so, 0x68c) = u32(w(so, 0x68c)) | 8u;
    else
        w(so, 0x68c) = u32(w(so, 0x68c)) & ~8u;
    if (hv_target2(p8(u32(w(p8(u32(w(p8(u32(g_00577968)), 4))), 0x1c0)))))
        w(p8(u32(g_00577968)), 0x48) = 1u;
    if (u32(w(so, 0x68c)) & 0x20) {
        const u32 h2 = held_target2();
        if (h2 && held_target_in_reach_b177(h2)) {
            u8* m = p8(u32(w(p8(u32(w(p8(u32(w(p8(u32(g_00577968)), 4))), 0x1c0))), 0xb0)));
            if (u8* e = move_event_pick2(m, 0x1d, 0, -1, -1, -1, 0)) {
                m[0x2b8 + 6] = 0;
                m[0x2b8 + 5] = 0xff;
                const f32 t = (u32(w(e, 8)) & 0x400) ? 0.0f : half_to_float(u16(*reinterpret_cast<be<u16>*>(e + 0x12)));
                move_queue2(t, m, e);
            }
        }
        follow_volume_add2(w(so, 0x5f8), 0.0f);
        w(so, 0x68c) = (u32(w(so, 0x68c)) | 4u) & ~8u;
    } else {
        w(so, 0x68c) = u32(w(so, 0x68c)) & ~4u;
    }
    u8* g = p8(u32(g_00576790) + 0x1d0);
    const f32 vx = std::fmaf(f32(f(so, 0x674)), f32(f(g, 0x38)), f32(f(ctl, 0x50)) * f32(f(g, 0x3c)));
    f(so, 0x674) = vx;
    const f32 sign = u32(w(p8(u32(g_005761f4)), 0x3b0)) ? -1.0f : 1.0f;
    f(so, 0x678) = std::fmaf(f32(f(so, 0x678)), f32(f(g, 0x38)), sign * (f32(f(ctl, 0x54)) * f32(f(g, 0x3c))));
    auto* node = reinterpret_cast<engine::ObjHdr*>(p8(u32(w(actor, 4))));
    f(so, 0x66c) = std::fmaf(vx, engine::obj_time_rate2(node, 0), f32(f(so, 0x66c)));
    const f32 y0 = f(so, 0x670), vy = f(so, 0x678);
    f(so, 0x670) = std::fmaf(vy, engine::obj_time_rate2(node, 0), y0);
    const f32 x = f(so, 0x66c);
    if (-f32(f(g, 0x40)) > x) {
        f(so, 0x674) = 0.0f;
        f(so, 0x66c) = -f32(f(g, 0x40));
    } else if (x > f32(f(g, 0x40))) {
        w(so, 0x674) = 0u;
        f(so, 0x66c) = f(g, 0x40);
    }
    const f32 lim = f(g, 0x40), y = f(so, 0x670);
    if (-lim > y) {
        w(so, 0x678) = 0u;
        f(so, 0x670) = -f32(f(g, 0x40));
    } else if (y > lim) {
        w(so, 0x678) = 0u;
        f(so, 0x670) = f(g, 0x40);
    }
    peg_lock_step_c12(so, ctl + 0x58);
}

}  // namespace gowc::game
