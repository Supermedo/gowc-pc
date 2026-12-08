// SuperMedo God of War Collection PC - decompiled GOW1: SCR_SubTrack (0xe8960-0xe9d9c; the flash
// and the frame hook after it, 0xe9dbc / 0xeac38, are A's game/sub_track.cpp). A creature burrowed under the
// ground follows its target (the instance of the handle at its control's +0x80): each frame it moves
// "Speed" towards it along the floor, its heading turning by "Turn Factor", its "IconGOName" effect (the
// mound) riding along; a line straight down finds the floor, a line along the move checks nothing is in the
// way. Under the target ("Under Radius") it waits "Pre Rise Time", then rises: the creature gets its
// transform back and is let go (0x5f990). It rises too after "Track Time" or when a line test fails.
// The command's words: +0x60 the creature's handle, +0x68 the SubTrack template reference, +0x4c the state.
#include <cmath>
#include "gow1/foe/actor_util.h"
#include "gow1/foe/foe.h"
#include "gow1/foe/combat_ctl.h"
#include "gow1/engine/c4_object.h"
#include "gow1/engine/collision.h"
#include "gow1/engine/instance.h"
#include "gow1/engine/model_obj.h"
#include "gow1/engine/object.h"
#include "gow1/game/actor.h"
#include "gow1/mem/heap.h"
#include "gow1/orb/effect_handle.h"
#include "gow1/vfs/tweak_template.h"
#include "gow1/engine/coll_query.h"

extern "C" {
// not decompiled yet
extern gowc::bep<gowc::vfs::TweakTemplate> g_00561f24;   // the SubTrack template (script_commands.cpp)
extern gowc::bep<void> g_0053a6b4;                       // the object handle table
extern gowc::bep<gowc::engine::ObjClass> g_00563984;     // the collision world
extern gowc::be<gowc::f32> g_0052b750;                   // the frame time
}

namespace gowc::game {
extern mem::Pool* g_timed_press_pool;   // 0x561f20 behaviours.cpp: really the SubTrack template's pool
}

namespace gowc::foe {

using engine::Actor;
using engine::C4Obj;
using engine::Instance;
using engine::Mat4;
using engine::Vec4;
using engine::vcall;

namespace {
template <class T>
T& fld(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }

// the SubTrack template's fields (layout in script_commands.cpp)
struct SubTrack {
    u8 _00[0x14];
    be<f32> track_time;      // 0x14 "Track Time"
    be<f32> pre_rise;        // 0x18 "Pre Rise Time"
    be<f32> speed;           // 0x1c "Speed"
    be<f32> turn;            // 0x20 "Turn Factor"
    be<f32> under_radius;    // 0x24 "Under Radius"
    be<u32> flags;           // 0x28 bit 0: "No Y Move"
    char icon[1];            // 0x2c "IconGOName" (empty: none)
};

// a command's state (0x20 bytes, from the heap)
struct SubTrackRun {
    Vec4 dir;                // 0x00 the heading (y: 0; w: the target's w - the creature's)
    bep<const SubTrack> tmpl;   // 0x10
    be<u32> effect;          // 0x14 the IconGOName effect's handle (0: none)
    be<f32> time;            // 0x18 seconds tracked
    be<f32> rise;            // 0x1c seconds under the target
};
static_assert(sizeof(SubTrackRun) == 0x20);

// a handle's table entry {handle, instance, object} (null: another handle's)
u8* handle_entry(u32 h) {
    const u32 e = addr_of(g_0053a6b4.get()) + 8 + (h & 0x1ff) * 12;
    return u32(*ptr<be<u32>>(e)) == h ? ptr<u8>(e) : nullptr;
}

// an instance's matrix: its world one when it follows a joint (brought up to date), else its local one
const Mat4* xform_of(Instance* in) {
    if (s16(in->joint) == -1) return &in->local;
    if (u64(in->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(in, engine::g_xform_stamp);
    return &in->world;
}

Vec4 v4(f32 x, f32 y, f32 z, f32 w) {
    Vec4 v;
    v.x = x;
    v.y = y;
    v.z = z;
    v.w = w;
    return v;
}

void set_row(Mat4& m, int r, const Vec4& v) {
    m.m[r * 4 + 0] = f32(v.x);
    m.m[r * 4 + 1] = f32(v.y);
    m.m[r * 4 + 2] = f32(v.z);
    m.m[r * 4 + 3] = f32(v.w);
}

Vec4 row(const Mat4& m, int r) { return v4(m.m[r * 4 + 0], m.m[r * 4 + 1], m.m[r * 4 + 2], m.m[r * 4 + 3]); }

// @gow1 000e8960 @gow1 000e89b4  (identical) the effect told to end (its object's +4 |= 1)
void stop_effect(SubTrackRun* s) {
    u8* e = handle_entry(s->effect);
    if (!e) return;
    if (u8* obj = ptr<u8>(u32(fld<be<u32>>(e, 8)))) fld<be<u32>>(obj, 4) = u32(fld<be<u32>>(obj, 4)) | 1;
}

// @gow1 000e8a68 @gow1 000e8f38  (identical) a state for the template reference `ref`: the IconGOName effect
// made (at identity) when named, its handle kept when it took
void sub_track_init(SubTrackRun* s, u32 ref) {
    auto* t = reinterpret_cast<const SubTrack*>(vfs::template_instance(g_00561f24.get(), u16(ref), true));
    s->effect = 0;
    s->tmpl = t;
    if (t->icon[0] != 0) {
        orb::EffectHandle* fx = orb::effect_handle_alloc();
        orb::effect_construct_named_identity(fx, s->tmpl->icon);
        auto* fh = reinterpret_cast<u8*>(fx);
        if (s32(fld<be<u32>>(fh, 4)) >= 0) s->effect = fld<be<u32>>(fh, 8);
    }
    s->dir = v4(0.0f, 0.0f, 0.0f, 0.0f);
    s->rise = 0.0f;
    s->time = 0.0f;
}

// @gow1 000e9298  the rise: the creature's transform is its instance's (orthonormalized), it is let go, its
// +0x13c scale's z / w are 1 (+0x14c 0), state bit 30 set, 0x61be0; the effect ends; +0x240 = 3
void sub_track_rise(SubTrackRun* s, u8* c) {
    auto* a = reinterpret_cast<Actor*>(c);
    Mat4 m;
    engine::mat4_orthonormalize(&m, xform_of(a->instance.get()));
    foe::actor_ctl_set_400(reinterpret_cast<engine::Actor*>(c));
    for (int i = 0; i < 16; ++i) a->xf.m[i] = f32(m.m[i]);
    fld<be<u32>>(c, 0x14c) = 0;
    fld<be<f32>>(c, 0x148) = 1.0f;
    fld<be<f32>>(c, 0x144) = 1.0f;
    a->state = u32(a->state) | 0x40000000;
    engine::actor_wake(reinterpret_cast<engine::PhysActor*>(c));
    stop_effect(s);
    fld<be<u32>>(c, 0x240) = 3;
}

// @gow1 000e94e0  one frame of the tracking (see the top). NB the creature is not checked.
void sub_track_update(SubTrackRun* s, u8* c) {
    auto* a = reinterpret_cast<Actor*>(c);
    u8* ctl = vcall<u8*>(c, 12);
    u8* te = handle_entry(fld<be<u32>>(ctl, 0x80));
    if (!te) return;
    auto* target = ptr<Instance>(u32(fld<be<u32>>(te, 4)));
    if (!target) return;
    Mat4 m;
    engine::mat4_orthonormalize(&m, xform_of(a->instance.get()));
    const Mat4& tm = *xform_of(target);
    const SubTrack* t = s->tmpl.get();
    if (f32(t->track_time) < f32(s->time)) {
        sub_track_rise(s, c);
        s->time = f32(s->time) + f32(g_0052b750);
        return;
    }
    const f32 px = m.m[12], py = m.m[13], pz = m.m[14], pw = m.m[15];
    const f32 dx = f32(tm.m[12]) - px;
    const f32 dz = f32(tm.m[14]) - pz;
    const f32 r = f32(t->under_radius) * 16.0f;
    const f32 d2 = std::fmaf(dz, dz, std::fmaf(dx, dx, 0.0f));
    if (!(r * r <= d2)) {
        // under the target: waiting to rise
        if (f32(t->pre_rise) < f32(s->rise)) sub_track_rise(s, c);
        s->rise = f32(s->rise) + f32(g_0052b750);
        s->time = f32(s->time) + f32(g_0052b750);
        return;
    }
    const f32 dw = f32(tm.m[15]) - pw;
    const f32 dist = std::sqrt(d2);
    const f32 step = f32(g_0052b750) * 16.0f * f32(t->speed);
    f32 mx, my, mz;
    if (dist >= step) {
        // a step along the heading, turned towards the target
        const f32 turn = t->turn;
        const f32 keep = 1.0f - turn;
        f32 nx = std::fmaf(turn, dx / dist, keep * f32(s->dir.x));
        f32 ny = std::fmaf(turn, 0.0f / dist, keep * f32(s->dir.y));
        f32 nz = std::fmaf(turn, dz / dist, keep * f32(s->dir.z));
        const f32 len = std::sqrt(std::fmaf(nz, nz, std::fmaf(nx, nx, ny * ny)));
        if (len != 0.0f) {
            const f32 inv = 1.0f / len;
            nz = nz * inv;
            nx = nx * inv;
            ny = ny * inv;
        }
        const f32 nw = std::fmaf(turn, dw / dist, keep * f32(s->dir.w));
        s->dir = v4(nx, ny, nz, nw);
        mx = step * f32(s->dir.x);
        my = step * f32(s->dir.y);
        mz = step * f32(s->dir.z);
    } else {
        // the rest of the way at once
        f32 ux = dx, uy = 0.0f, uz = dz;
        if (dist != 0.0f) {
            const f32 inv = 1.0f / dist;
            uy = inv * 0.0f;
            uz = dz * inv;
            ux = dx * inv;
        }
        s->dir = v4(ux, uy, uz, dw);
        mx = dx;
        my = 0.0f;
        mz = dz;
    }
    s->rise = 0.0f;
    if (u32(t->flags) & 1) my = 0.0f;
    const f32 w = pw + 0.0f;
    const f32 nx = mx + px;
    const f32 ny = py + my;
    const f32 nz = pz + mz;

    // the floor under the new position (48 up to 48 down)
    engine::CollQuery& q = engine::g_coll_query;
    q._00 = 0x80000000;
    q._10[5] = 0;
    q.mask = 0x4310040;
    q.flags = 2;
    q.report = nullptr;
    for (int i = 0; i < 5; ++i) q._10[i] = 0;
    const u32 level = addr_of(g_00563984.get());
    if (gowc::engine::level_hit_segment(gowc::ptr<gowc::engine::ObjClass>(level), v4(nx + 0.0f, ny + 48.0f, nz + 0.0f, w + 0.0f), v4(nx, ny - 48.0f, nz, w)) == 0) {
        sub_track_rise(s, c);
        s->time = f32(s->time) + f32(g_0052b750);
        return;
    }
    const f32 hx = engine::g_coll_hit.point.x, hy = engine::g_coll_hit.point.y;
    const f32 hz = engine::g_coll_hit.point.z, hw = engine::g_coll_hit.point.w;
    f32 ybase = py;
    const f32 h = vcall<f32>(c, 23) * 8.0f;
    if (!(u32(t->flags) & 1)) ybase = hy;

    // nothing in the way at the creature's height (three steps either side)
    const Vec4 from = v4((px + 0.0f) - mx * 3.0f, (py + h) - my * 3.0f, (pz + 0.0f) - mz * 3.0f, w);
    const Vec4 to = v4(mx * 3.0f + (hx + 0.0f), my * 3.0f + (ybase + h), mz * 3.0f + (hz + 0.0f), (hw + 0.0f) + 0.0f);
    if (gowc::engine::level_hit_segment(gowc::ptr<gowc::engine::ObjClass>(level), from, to) != 0) {
        sub_track_rise(s, c);
        s->time = f32(s->time) + f32(g_0052b750);
        return;
    }

    // facing along the heading (forward = -heading, up = y) unless it is too short: the instance's own
    Vec4 r0 = row(m, 0), r1 = row(m, 1), r2 = row(m, 2);
    const f32 vx = s->dir.x, vy = s->dir.y, vz = s->dir.z;
    const f32 l2 = std::fmaf(vz, vz, std::fmaf(vx, vx, vy * vy));
    if (l2 >= 0.001f) {
        const f32 l = std::sqrt(l2);
        f32 x = vx, y = vy, z = vz;
        if (l != 0.0f) {
            const f32 inv = 1.0f / l;
            z = z * inv;
            x = x * inv;
            y = y * inv;
        }
        const f32 fx = -x, fy = -y, fz = -z, fw = -f32(s->dir.w);
        const f32 ra = fz - fy * 0.0f;
        const f32 rb = std::fmaf(fx, 0.0f, -(fz * 0.0f));
        const f32 rc = fy * 0.0f - fx;
        r0 = v4(ra, rb, rc, 0.0f);
        r1 = v4(std::fmaf(fy, rc, -(fz * rb)), std::fmaf(fz, ra, -(fx * rc)), std::fmaf(fx, rb, -(fy * ra)), 0.0f);
        r2 = v4(fx, fy, fz, fw);
    }
    set_row(a->xf, 0, r0);
    set_row(a->xf, 1, r1);
    set_row(a->xf, 2, r2);
    set_row(a->xf, 3, v4(hx, ybase, hz, hw));
    if (u8* e = handle_entry(s->effect)) {
        if (u8* obj = ptr<u8>(u32(fld<be<u32>>(e, 8)))) {
            auto* in = ptr<Instance>(u32(fld<be<u32>>(obj, 0xc)));
            set_row(in->local, 0, r0);
            set_row(in->local, 1, r1);
            set_row(in->local, 2, r2);
            set_row(in->local, 3, v4(hx, hy, hz, hw));
            engine::node_touch(in);
        }
    }
    s->time = f32(s->time) + f32(g_0052b750);
}

// @gow1 000e8dfc  (C4Obj::release) the command's move ends; with no other move waiting the creature's class
// 0x27 objects come back on; the effect ends and the state is freed
void sub_track_release(C4Obj* o) {
    if (u8* c = cmd_obj(o)) {
        foe::combat_cmd_remove(foe::combat_ctl(vcall<u8*>(c, 12)), o);
        if (foe::combat_cmd_find_like(foe::combat_ctl(vcall<u8*>(c, 12)), o, 1) == 0)
            engine::instance_activate_class(fld<bep<Instance>>(c, 4).get(), 0x27);
    }
    if (auto* s = static_cast<SubTrackRun*>(o->type_state.get())) {
        stop_effect(s);
        mem::free_checked(s);
    }
    o->type_state = nullptr;
}

// @gow1 000e9d24  (C4Obj::run) one frame of the tracking (NB a stale creature handle passes null)
void sub_track_run(C4Obj* o) {
    u8* c = cmd_obj(o);
    if (auto* s = static_cast<SubTrackRun*>(o->type_state.get())) sub_track_update(s, c);
}
}  // namespace

// @gow1 000e8bdc  a SubTrack template instance freed
void sub_track_tmpl_free(void* p) { mem::pool_free(game::g_timed_press_pool, p); }

// @gow1 000e8c88  SCR_SubTrack: a move already waiting on the command (kind 1) hands its state over; else
// the creature's class 0x27 objects go off, it stops and a new state is made. The creature's move then waits
// on the command. NB the handle is not checked.
void scr_sub_track(C4Obj* o) {
    u8* c = cmd_obj(o);
    const u32 ref = fld<be<u32>>(o, 0x68);
    if (auto* other = (foe::combat_cmd_find_like(foe::combat_ctl(vcall<u8*>(c, 12)), o, 1))) {
        o->type_state = other->type_state;
        other->type_state = nullptr;
    } else {
        engine::instance_deactivate_class(fld<bep<Instance>>(c, 4).get(), 0x27);
        foe::actor_ctl_clear_400(reinterpret_cast<engine::Actor*>(c));
        auto* s = static_cast<SubTrackRun*>(mem::alloc(0x20));
        sub_track_init(s, ref);
        o->type_state = s;
    }
    o->release = sub_track_release;
    o->run = sub_track_run;
    foe::combat_cmd_add(foe::combat_ctl(vcall<u8*>(c, 12)), o);
}

}  // namespace gowc::foe
