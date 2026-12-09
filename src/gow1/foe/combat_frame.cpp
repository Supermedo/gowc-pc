// SuperMedo God of War Collection PC - decompiled GOW1: a creature's combat controller, once a frame (// the "CombatFile" unit 0xca234-0xd906c, layout in foe/combat_ctl.h). The frame (0xd3700) runs the playing
// move's events, turns the creature toward its target (0xd3140), lines up a tied pair of creatures by their
// tie joints (0xce89c), switches the creature's weapon trails, and when the playing move gets to the point
// the queued move waits for (or ends) asks for the next move (combat_choose.cpp) and plays it.
#include <cmath>
#include <unordered_map>
#include <cstring>

#include "gow1/engine/pc_frames.h"
#include "gow1/foe/combat_ctl.h"
#include "gow1/core/quat.h"
#include "gow1/core/trig.h"
#include "gow1/engine/model.h"
#include "gow1/engine/model_obj.h"
#include "gow1/game/actor.h"
#include "gow1/game/camera_target.h"
#include "gow1/game/player.h"
#include "gow1/render/video.h"
#include "gow1/render/view.h"
#include "gow1/rope/creature.h"

extern "C" {
extern gowc::bep<void> g_0053a6b4;                 // the object handle table
extern gowc::be<gowc::u32> g_player_obj;           // the player object (player.cpp): +8 its input, +4 the pad
extern gowc::be<gowc::u32> g_hero_cam;             // the hero camera (hero_camera.cpp): +8 its node
extern gowc::be<gowc::f32> g_0052b750;             // the frame's scaled step
extern gowc::be<gowc::f32> g_0050e870;             // how fast a creature turns to its target (0.1)
}

namespace gowc::game {
struct CombatCtl;
void combat_ctl_stop(CombatCtl* c);                // 0xccc44 combat_ctl.cpp
}

namespace gowc::foe {

using engine::Actor;
using engine::Mat4;
using engine::vcall;

namespace {

template <class T>
T& fld(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }

s32 frame_now() { return s32(render::g_video.frame); }

// the queue's entries: the link and the move point it waits for
struct QueueEntry {
    bep<const CombatLink> link;
    be<f32> at;
};
QueueEntry* queue_entry(CombatCtl* c, u32 i) { return ptr<QueueEntry>(addr_of(c->queue.get()) + i * 8); }
f32 queue_next_at(CombatCtl* c) { return c->queue_head == 0xff ? 1.0f : f32(queue_entry(c, c->queue_head)->at); }

// the oldest queued link taken off the ring
const CombatLink* queue_pop(CombatCtl* c) {
    const CombatLink* l = queue_entry(c, c->queue_head)->link;
    const u8 next = u8((c->queue_head + 1) & (c->queue_size - 1));
    c->queue_head = next;
    if (next == c->queue_tail) {
        c->queue_head = 0xff;
        c->queue_tail = 0;
    }
    return l;
}

// the move's events, at most once a frame
void events_once(CombatCtl* c) {
    if (s32(c->stamp) != frame_now()) {
        c->stamp = frame_now();
        combat_events_update(c);
    }
}

void stop(CombatCtl* c) { game::combat_ctl_stop(reinterpret_cast<game::CombatCtl*>(c)); }

// the rotation rows of a quaternion (normalized first unless it is 0) into m rows 0..2, w 0
void quat_to_rows(f32 x, f32 y, f32 z, f32 w, be<f32>* m) {
    const f32 len = std::sqrt(std::fmaf(w, w, std::fmaf(z, z, std::fmaf(x, x, y * y))));
    if (len != 0.0f) {
        y = y / len;
        z = z / len;
        w = w / len;
        x = x / len;
    }
    const f32 z2 = z + z, y2 = y + y, x2 = x + x;
    const f32 zz = z * z2, yy = y * y2, xx = x * x2;
    const f32 wz = w * z2, wx = w * x2, xz = x * z2, wy = w * y2, yz = y * z2, xy = x * y2;
    m[0] = 1.0f - (zz + yy);
    m[1] = wz + xy;
    m[2] = xz - wy;
    m[3] = 0.0f;
    m[4] = xy - wz;
    m[5] = 1.0f - (zz + xx);
    m[6] = yz + wx;
    m[7] = 0.0f;
    m[8] = xz + wy;
    m[9] = yz - wx;
    m[10] = 1.0f - (yy + xx);
    m[11] = 0.0f;
}

}  // namespace

// @gow1 00149760  a type 11 object's +0x14c flag (its trail drawn)
void trail_obj_set_on(u8* o, u8 on) { o[0x14c] = on; }

// @gow1 000bdfc8  a weapon trail's list `which` switched on (slot +0x10 + which * 4: a ring of 12-byte nodes,
// +8 the object). List 4 holds faded objects (+0xe0 rises 4 a second to 1, activated first when they are
// off); the others hold objects with their header at +8 (type 11: flagged on, else activated). Nothing when
// the trail is disabled (+0xc bit 0)
void trail_on(u8* trail, s32 which) {
    if (u32(fld<be<u32>>(trail, 0xc)) & 1) return;
    u8* head = fld<bep<u8>>(trail, 0x10 + which * 4).get();
    if (!head) return;
    for (u8* n = fld<bep<u8>>(head, 0).get(); n != head; n = fld<bep<u8>>(n, 0).get()) {
        if (which == 4) {
            auto* o = fld<bep<engine::ObjHdr>>(n, 8).get();
            if (!(u16(o->state) & engine::kObjStateActive)) {
                engine::ObjClass* cls = g_006cffd0[u16(fld<be<u16>>(o, 2))];
                cls->vt->activate(cls, o);
            }
            f32 v = std::fmaf(f32(g_0052b750), 4.0f, f32(fld<be<f32>>(o, 0xe0)));
            if (!(v > 0.0f)) v = 0.0f;
            else if (!(v < 1.0f)) v = 1.0f;
            fld<be<f32>>(o, 0xe0) = v;
        } else {
            u8* o = fld<bep<u8>>(n, 8).get();
            if (engine::obj_type(fld<be<u32>>(o, 8)) == 0xb) {
                trail_obj_set_on(o, 1);
            } else {
                auto* h = reinterpret_cast<engine::ObjHdr*>(o + 8);
                if (!(u16(h->state) & engine::kObjStateActive)) {
                    engine::ObjClass* cls = g_006cffd0[u16(fld<be<u16>>(h, 2))];
                    cls->vt->activate(cls, h);
                }
            }
        }
    }
}

// @gow1 000be19c  ... switched off: list 4 fades 2 a second and is deactivated once at 0; the others are
// flagged off (type 11) or deactivated
void trail_off(u8* trail, s32 which) {
    u8* head = fld<bep<u8>>(trail, 0x10 + which * 4).get();
    if (!head) return;
    for (u8* n = fld<bep<u8>>(head, 0).get(); n != head; n = fld<bep<u8>>(n, 0).get()) {
        engine::ObjHdr* h;
        if (which == 4) {
            h = fld<bep<engine::ObjHdr>>(n, 8).get();
            const f32 v = std::fmaf(f32(g_0052b750), -2.0f, f32(fld<be<f32>>(h, 0xe0)));
            if (v > 0.0f) {
                fld<be<f32>>(h, 0xe0) = v < 1.0f ? v : 1.0f;
                continue;
            }
            fld<be<f32>>(h, 0xe0) = 0.0f;
        } else {
            u8* o = fld<bep<u8>>(n, 8).get();
            if (engine::obj_type(fld<be<u32>>(o, 8)) == 0xb) {
                trail_obj_set_on(o, 0);
                continue;
            }
            h = reinterpret_cast<engine::ObjHdr*>(o + 8);
        }
        if (u16(h->state) & engine::kObjStateActive) {
            engine::ObjClass* cls = g_006cffd0[u16(fld<be<u16>>(h, 2))];
            cls->vt->deactivate(cls, h);
        }
    }
}

// @gow1 000ca53c  the creature's weapon trail `i` (the creature's slot 13: 0x34-byte trails from +4) on or off
void combat_trails(CombatCtl* c, s32 i, u32 on) {
    u8* trails = vcall<u8*>(c->creature.get(), 13);
    if (!trails) return;
    u8* t = trails + 4 + i * 0x34;
    if (!u32(fld<be<u32>>(t, 0))) return;
    if (on) {
        trail_on(t, 0);
        trail_on(t, 3);
        trail_on(t, 4);
    } else {
        trail_off(t, 0);
        trail_off(t, 3);
        trail_off(t, 4);
    }
}

// @gow1 000cf040  the way the creature should face, flat and of length 1 (w kept): to its target's point (an
// object's slot 29, else the instance's matrix), else its slot 10's direction when that is strong (w > 0.8),
// else straight ahead (-row 2)
engine::Vec4* combat_facing(engine::Vec4* out, CombatCtl* c) {
    const u32 h = c->target;
    const be<f32>* m = c->creature->xf.m;
    u8* e = ptr<u8>(addr_of(g_0053a6b4.get()) + 8 + (h & 0x1ff) * 12);
    void* obj = nullptr;
    if (!(h & 0xe0000000) && u32(fld<be<u32>>(e, 0)) == h) obj = fld<bep<void>>(e, 8).get();
    if (obj) {
        engine::Vec4 p;
        reinterpret_cast<void (*)(engine::Vec4*, void*, u32)>(static_cast<bep<void* const>*>(obj)->get()[29])(&p, obj, 0);
        out->x = f32(p.x) - f32(m[12]);
        out->y = f32(p.y) - f32(m[13]);
        out->z = f32(p.z) - f32(m[14]);
        out->w = f32(p.w) - f32(m[15]);
    } else if (u32(fld<be<u32>>(e, 0)) == h && u32(fld<be<u32>>(e, 4))) {
        Mat4 im;
        engine::instance_model_matrix(&im, ptr<engine::Instance>(u32(fld<be<u32>>(e, 4))));
        out->x = f32(im.m[12]) - f32(m[12]);
        out->y = f32(im.m[13]) - f32(m[13]);
        out->z = f32(im.m[14]) - f32(m[14]);
        out->w = f32(im.m[15]) - f32(m[15]);
    } else {
        out->x = -f32(m[8]);
        out->y = -f32(m[9]);
        out->z = -f32(m[10]);
        out->w = -f32(m[11]);
        const be<f32>* d = vcall<be<f32>*>(c->creature.get(), 10);
        if (f32(d[3]) > 0.8f) {
            out->x = d[0];
            out->y = d[1];
            out->z = d[2];
            out->w = d[3];
        }
    }
    f32 x = out->x, z = out->z, y = 0.0f;
    const f32 w = out->w;
    out->y = 0.0f;
    const f32 len = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, 0.0f)));
    if (len != 0.0f) {
        const f32 inv = 1.0f / len;
        z = inv * z;
        x = inv * x;
        y = inv * 0.0f;
    }
    out->x = x;
    out->y = y;
    out->z = z;
    out->w = w;
    return out;
}

// @gow1 000d3140  the creature turned toward combat_facing (slerped from its rows by the step, its slot 25's
// speed scale and its +0x158; translation kept). +0x1b8 gets how far it is off (signed by the side). Not
// while the controller is flagged 1 (then +0x1b8 = 0), the creature is down / busy (state 0x30, 0x400), or a
// move flagged 0x20 is tied to its own target
void combat_turn(CombatCtl* c) {
    if (u32(c->flags) & 1) {
        c->_1b8 = 0.0f;
        return;
    }
    Actor* cr = c->creature;
    const u32 st = cr->state;
    if (st & 0x30) return;
    if (st & 0x400) return;
    if ((u16(fld<be<u16>>(c->move.get(), 0xe)) & 0x20) && u32(c->tie) == u32(c->target)) return;
    Mat4 m = cr->xf;
    const f32 m8 = m.m[8], m9 = m.m[9], m10 = m.m[10], m11 = m.m[11];
    const f32 n8 = -m8;
    engine::Vec4 v;
    combat_facing(&v, c);
    const f32 vx = v.x, vy = v.y, vz = v.z, vw = v.w;
    const f32 n10 = -m10, n9 = -m9;
    const f32 a = std::fmaf(vx, n10, -(vz * n8));
    const f32 b = std::fmaf(vz, n9, -(vy * n10));
    const f32 d = std::fmaf(vy, n8, -(vx * n9));
    const f32 off = std::sqrt(std::fmaf(d, d, std::fmaf(b, b, a * a)));
    c->_1b8 = off;
    if (a > 0.0f) c->_1b8 = -off;
    if (vx == n8 && vy == n9 && vz == n10 && -m11 == vw) return;

    // the target rows: right = up x (-v), up, back = -v
    const f32 bz = -vz, bx = -vx, by = -vy;
    const f32 rx0 = std::fmaf(bx, 0.0f, -(bz * 0.0f));
    const f32 ry0 = by * 0.0f;
    const f32 rx = bz - ry0;
    const f32 rz = ry0 - bx;
    f32 r0 = rx, r1 = rx0, r2 = rz;
    const f32 rl = std::sqrt(std::fmaf(rz, rz, std::fmaf(rx, rx, rx0 * rx0)));
    if (rl != 0.0f) {
        const f32 inv = 1.0f / rl;
        r2 = rz * inv;
        r0 = rx * inv;
        r1 = rx0 * inv;
    }
    const f32 rate = g_0050e870;
    const f32 step = g_0052b750;
    f32 k = vcall<f32>(cr, 25);
    k = std::fmaf(k, 0.25f, 0.75f) * f32(cr->_158);
    f32 t = (step * k) / 0x1.111112p-6f;   // 1/60
    if (!(t > 0.0f)) t = 0.0f;
    else if (!(t < 1.0f)) t = 1.0f;

    be<f32> want_rows[12] = {r0, r1, r2, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, bx, by, bz, -vw};
    be<f32> want[4], have[4], q[4];
    math::mat3_to_quat(want, want_rows);
    math::mat3_to_quat(have, m.m);
    math::quat_slerp(engine::pc_share(rate, t), 0.0f, q, have, want);   // (PC: t * rate at 60 FPS)
    be<f32>* xf = cr->xf.m;
    quat_to_rows(q[0], q[1], q[2], q[3], xf);
    xf[12] = m.m[12];
    xf[13] = m.m[13];
    xf[14] = m.m[14];
    xf[15] = m.m[15];
}

// @gow1 000d2e2c  while an object is held (+0x40): the creature turned about y by the angle between the
// camera and the camera focus as seen from it (times the focus blend), and the focus instance's animation
// kept at the move's time
void combat_face_focus(CombatCtl* c) {
    Actor* cr = c->creature;
    Mat4 m = cr->xf;
    engine::WorldNode* cam = u32(g_hero_cam) ? ptr<engine::WorldNode>(u32(fld<be<u32>>(ptr<u8>(u32(g_hero_cam)), 8)))
                                             : nullptr;
    const be<f32>* p = cam->local.m;
    if (s16(cam->joint) != -1) {
        if (u64(cam->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(cam, engine::g_xform_stamp);
        p = cam->world.m;
    }
    const f32 ax0 = f32(p[12]) - f32(m.m[12]);
    const f32 az0 = f32(p[14]) - f32(m.m[14]);
    be<f32> fp[4];
    game::cam_focus_campos(fp, &game::g_cam_focus);
    const f32 bx0 = f32(fp[0]) - f32(m.m[12]);
    const f32 bz0 = f32(fp[2]) - f32(m.m[14]);

    f32 ax = ax0, ay = 0.0f, az = az0;
    const f32 al = std::sqrt(std::fmaf(az0, az0, std::fmaf(ax0, ax0, 0.0f)));
    if (al != 0.0f) {
        const f32 inv = 1.0f / al;
        az = az0 * inv;
        ax = ax0 * inv;
        ay = inv * 0.0f;
    }
    f32 bx = bx0, by = 0.0f, bz = bz0;
    const f32 bl = std::sqrt(std::fmaf(bz0, bz0, std::fmaf(bx0, bx0, 0.0f)));
    if (bl != 0.0f) {
        const f32 inv = 1.0f / bl;
        bz = bz0 * inv;
        bx = bx0 * inv;
        by = inv * 0.0f;
    }
    const f32 side = std::fmaf(bx, az, -(bz * ax));
    const f32 sign = side <= 0.0f ? 1.0f : -1.0f;
    const f32 angle = math::acos_poly(std::fmaf(bz, az, std::fmaf(bx, ax, by * ay)));
    engine::mat_rotate_y(&m, (sign * angle) * f32(game::g_cam_focus.blend));
    cr->xf = m;
    if (c->eval && game::g_cam_focus.instance) {
        auto* in = reinterpret_cast<engine::Instance*>(game::g_cam_focus.instance.get());
        if (engine::Model* mdl = in->model.get()) {
            if (engine::Obj* anim = mdl->anim.get()) engine::anim_player_seek(anim, fld<be<f32>>(c->eval.get(), 0xc));
        }
    }
}

// @gow1 000ce89c  a tied pair lined up: the tied creature (0xcaf1c) is put where its tie joint (its stance
// +0xe2, scaled by +0x154 and the stance's +0xe4) meets this creature's, blended by the other controller's
// +0x1bc (which grows 10% a frame up to 1); the rest of the offset goes to that controller's +0x00. Without a
// tied creature the tie handle is cleared
void combat_tie_align(CombatCtl* c) {
    Actor* t = combat_tied_creature(c);
    if (!t) {
        c->tie = 0;
        return;
    }
    CombatCtl* tc = vcall<CombatCtl*>(t, 12);
    if (!u32(fld<be<u32>>(vcall<u8*>(c->creature.get(), 11), 0xc0))) return;
    if (!u32(fld<be<u32>>(vcall<u8*>(t, 11), 0xc0))) return;
    Actor* cr = c->creature;
    engine::Instance* tin = t->instance;
    engine::Instance* cin = cr->instance;
    u8* cs = vcall<u8*>(cr, 11);
    u8* ts = vcall<u8*>(t, 11);

    auto tie_joint = [](engine::Instance* in, u8* stance, Actor* a) {
        Mat4 j = in->model->local_joints.get()[s16(fld<be<s16>>(stance, 0xe2))];
        const f32 k = a->_154;
        const f32 s = fld<be<f32>>(stance, 0xe4);
        const f32 y = k * f32(j.m[13]), x = k * f32(j.m[12]), z = k * f32(j.m[14]);
        j.m[15] = 1.0f;
        j.m[13] = y * s;
        j.m[12] = x * s;
        j.m[14] = z * s;
        return j;
    };
    const Mat4 mine = tie_joint(cin, cs, cr);
    const Mat4 theirs = tie_joint(tin, ts, t);
    const Mat4 cl = cin->local;
    Mat4 inv, rel, cln, want;
    render::mat4_inverse_affine(&inv, &theirs);
    render::mat4_mul(&rel, &inv, &mine);
    engine::mat4_orthonormalize(&cln, &cl);
    render::mat4_mul(&want, &rel, &cln);
    const Mat4 tl = tin->local;
    const f32 blend = tc->_1bc;
    Mat4 tln;
    engine::mat4_orthonormalize(&tln, &tl);
    be<f32> qt[4], qw[4], q[4];
    math::mat3_to_quat(qt, tln.m);
    math::mat3_to_quat(qw, want.m);
    // PC: the blend is a share a frame; at an unlocked frame rate the share for this frame's length
    const f32 share = engine::pc_ease(blend);
    math::quat_slerp(share, 0.0f, q, qt, qw);
    be<f32>* xf = t->xf.m;
    quat_to_rows(q[0], q[1], q[2], q[3], xf);
    xf[12] = tl.m[12];
    xf[13] = tl.m[13];
    xf[14] = tl.m[14];
    xf[15] = tl.m[15];
    tc->_00[3] = share * (f32(want.m[15]) - f32(tl.m[15]));
    tc->_00[1] = share * (f32(want.m[13]) - f32(tl.m[13]));
    tc->_00[2] = share * (f32(want.m[14]) - f32(tl.m[14]));
    tc->_00[0] = share * (f32(want.m[12]) - f32(tl.m[12]));
    f32 next = blend * engine::pc_decay(1.1f);
    if (next > 1.0f) next = 1.0f;
    tc->_1bc = next;
}

// @gow1 000cce44  the tie dropped when the playing move is not a tied one (move +0xe & 0x60): handle and flag
// 0x4000 cleared. A tied move (flags 0x4004) whose partner is no longer playing anything is stopped
void combat_tie_check(CombatCtl* c) {
    if (c->playing && (u16(fld<be<u16>>(c->move.get(), 0xe)) & 0x60)) {
        if (!(u32(c->flags) & 0x4004)) return;
        if (Actor* t = combat_tied_creature(c)) {
            if (vcall<CombatCtl*>(t, 12)->playing) return;
        }
        c->queue_tail = 0;
        c->queue_head = 0xff;
        stop(c);
    }
    c->tie = 0;
    c->flags = u32(c->flags) & ~0x4000u;
}

// @gow1 000ca4a4  a blend asked for by event 14 (+0x28): the stance's animation (+0xa4) blended by +0x20 / +0x24
void combat_apply_blend(CombatCtl* c) {
    if (!u32(c->_28)) return;
    u8* stance = vcall<u8*>(c->creature.get(), 11);
    anim_player_blend(ptr<u8>(u32(fld<be<u32>>(stance, 0xa4))), c->_20, c->_24, 0.0f, c->_20, c->_24, 1.0f, 1.0f, 0x40000);
    c->_28 = 0;
}

namespace {
// PC (issue #6, see combat_seen_point): each controller's forecast point from its last frame, kept with the
// move and evaluator it was made for and the frame it was made in
struct Forecast {
    const CombatCtl* ctl = nullptr;
    u32 move = 0, eval = 0;
    s32 frame = 0;
    f32 point = 0.0f;
};
std::unordered_map<const CombatCtl*, Forecast> g_forecasts;

// the forecast `c` made last frame (none when it was made in another frame), forgotten
Forecast forecast_take(CombatCtl* c) {
    auto it = g_forecasts.find(c);
    if (it == g_forecasts.end()) return Forecast{};
    Forecast f = it->second;
    g_forecasts.erase(it);
    if (f.frame != frame_now() - 1) return Forecast{};
    return f;
}

void forecast_note(CombatCtl* c, f32 point) {
    g_forecasts[c] = Forecast{c, addr_of(c->move.get()), addr_of(c->eval.get()), frame_now(), point};
}
}  // namespace

// @gow1 000d3700  the controller's frame (the creature's finish frame)
void combat_frame(CombatCtl* c) {
    Actor* cr = c->creature;
    u32 pad = 0;
    if (s32(u32(cr->state)) < 0) pad = fld<be<u32>>(ptr<u8>(u32(fld<be<u32>>(ptr<u8>(u32(g_player_obj)), 8))), 4);
    if (c->held_def) {
        combat_face_focus(c);
        cr = c->creature;
    }
    c->_2c = std::fmaf(f32(c->_30) - f32(c->_2c), engine::pc_ease(0.1f), f32(c->_2c));   // (PC: a tenth a 60 Hz frame)
    const f32 t34 = f32(c->_34) - f32(g_0052b750);
    c->_34 = t34;
    if (t34 <= 0.0f) c->_30 = 1.0f;
    u8* o15 = vcall<u8*>(cr, 15);
    if (c->playing) events_once(c);
    if (!(u32(c->flags) & 2) && game::game_var0() == 0 && o15) o15[0x1a] &= 0xfe;
    if (c->playing) {
        events_once(c);
        combat_turn(c);
        auto* cre = reinterpret_cast<rope::Creature*>(c->creature.get());
        if ((u32(fld<be<u32>>(cre->instance.get(), 0xec)) & 0x80000) && (u16(fld<be<u16>>(c->move.get(), 0xe)) & 0x60))
            rope::creature_set_health(cre->health_max, cre);
        if (c->playing) events_once(c);
        if (u32(c->flags) & 0x24) combat_tie_align(c);
    }
    combat_trails(c, 0, (u32(c->flags) >> 3) & 1);
    combat_trails(c, 1, (u32(c->flags) >> 4) & 1);

    // how far the playing move will be after this frame (1 without one)
    f32 point = 1.0f;
    if (c->playing) {
        u8* ev = c->eval;
        const f32 at = fld<be<f32>>(ev, 0xc);
        const f32 dt = engine::class3_eval_dt(ev);
        f32 len = 0.0f;
        if (u8* clip = fld<bep<u8>>(c->eval.get(), 0x3c).get()) len = fld<be<f32>>(clip, 0x1c);
        point = (at + dt) / len;
        if (!(point > 0.0f)) point = 0.0f;
        else if (!(point < 1.0f)) point = 1.0f;
    }

    {   // PC: last frame's forecast, for combat_seen_point (issue #6)
        const Forecast f = forecast_take(c);
        combat_seen_set(f.ctl, f.move, f.eval, f.point);
    }
    if (c->playing) forecast_note(c, point);
    f32 next = queue_next_at(c);
    if (point < next) {
        combat_choose(point, c, pad);
        next = queue_next_at(c);
    }
    bool take = false;
    if (point >= next) {
        if (c->queue_head == 0xff) combat_choose(point, c, pad);
        if (c->playing) {
            if (!(u16(fld<be<u16>>(c->move.get(), 0xe)) & 1) || c->queue_head != 0xff) {
                if (u32(c->flags) & 4) {
                    if (Actor* t = combat_tied_creature(c)) {
                        CombatCtl* tc = vcall<CombatCtl*>(t, 12);
                        tc->flags = u32(tc->flags) & ~0x4000u;
                    }
                }
                if (c->queue_head != 0xff) take = true;
                else stop(c);
            } else {
                goto done;   // a move that must play out, nothing queued
            }
        }
    }
    if (take || (c->queue_head != 0xff && !c->playing)) {
        combat_play_link(c, queue_pop(c));
        if (!c->playing && c->queue_head == 0xff) {
            combat_choose(point, c, pad);
            if (c->queue_head != 0xff) combat_play_link(c, queue_pop(c));
        }
    }
done:
    combat_seen_set(nullptr, 0, 0, 0.0f);
    combat_tie_check(c);
    combat_apply_blend(c);
}

}  // namespace gowc::foe
