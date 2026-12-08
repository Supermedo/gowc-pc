// SuperMedo God of War Collection PC - decompiled GOW2: SCR_SubTrack's script object (GOW1
// src/gow1/foe/sub_track.cpp's scr_sub_track / sub_track_init / sub_track_release with GOW2's layout: the command's
// creature is the handle's object itself (+0x64), its hit volumes (+0x1c0) hold the commands, the state is at +0x50
// and the class switched off while tracking is 0x20). The run is sub_track_run_c7 (vslots_c7.cpp), its frame
// 0x107754 (sub_track_frame_c10). Each checked against the asm.
//
// The state (0x20 bytes): +0 the heading, +0x10 the SubTrack record, +0x14 its effect's handle (0: none), +0x18 the
// time tracked, +0x1c the time under the target.
#include "gowc/types.h"
#include <cmath>
#include "gow1/engine/model_obj.h"
#include "gow2/engine/coll2.h"
#include "gow1/engine/c4_object.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"
#include "gow2/game/effect_handle2.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577518;   // the object handle table
extern gowc::be<gowc::u32> g_006b9ce8;   // the default collision level
}

namespace gowc::engine {
void instance_activate_class2(Instance* in, u32 cls);     // 0x24cd00 (instance2.cpp)
void instance_deactivate_class2(Instance* in, u32 cls);   // 0x24cb80 (instance2.cpp)
f32 obj_time_rate2(ObjHdr* o, s32 group);                 // 0x24be88 (class3_track2.cpp)
}  // namespace gowc::engine

namespace gowc::orb {
FxHandle2* fx_handle_alloc2(u8* level);                                              // 0xc683c (effect_handle2.cpp)
void fx_handle_construct_def2(FxHandle2* h, const engine::ObjDef* def, u32 flags);   // 0xc8f04 (effect_handle2.cpp)
}  // namespace gowc::orb

namespace gowc::game {
void move_cmd_remove2(u8* hv, u8* o);                  // 0xe4aa4 (play_fx2.cpp)
u8* move_cmd_find_like2(u8* hv, u8* o, u32 flags);     // 0xe4800 (play_fx2.cpp)
void move_cmd_add2(u8* hv, u8* o);                     // 0xe4bc8 (play_fx2.cpp)
void actor_hit_volume_unmark2(u8* a);                  // 0x63688 (lightning_bolts2.cpp)
void effect_end_c7(u8* s);                             // 0x107018 (vslots_c7.cpp)
void sub_track_run_c7(u8* o);                          // 0x108074 (vslots_c7.cpp)
void sub_track_rise2(u8* s, u8* c);                    // 0x10750c (sub_track2.cpp)

namespace {
be<u32>& w(void* base, u32 off) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(base) + off); }
u8* p8(u32 a) { return ptr<u8>(a); }
be<f32>& f(void* base, u32 off) { return *reinterpret_cast<be<f32>*>(static_cast<u8*>(base) + off); }

// the object of a handle (null: a flagged or stale handle, or none)
u8* handle_obj(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
    return u32(w(e, 0)) == h ? p8(w(e, 8)) : nullptr;
}
// the node's matrix: its local one (+0x20) without a joint (+0x60 -1), else its world one (+0x70), updated first
// when stale
const engine::Mat4* xform_of(u8* in) {
    if (s16(*reinterpret_cast<be<u16>*>(in + 0x60)) == -1) return reinterpret_cast<const engine::Mat4*>(in + 0x20);
    if (u64(*reinterpret_cast<be<u64>*>(in + 0x68)) != u64(engine::g_xform_stamp))
        engine::node_update_world(reinterpret_cast<engine::WorldNode*>(in), engine::g_xform_stamp);
    return reinterpret_cast<const engine::Mat4*>(in + 0x70);
}
void set_row(u8* p, f32 x, f32 y, f32 z, f32 ww) {
    f(p, 0) = x;
    f(p, 4) = y;
    f(p, 8) = z;
    f(p, 0xc) = ww;
}
}  // namespace

// @gow2 00107098  (C4Obj release; GOW1 sub_track_release 0xe8dfc) the command taken off the creature's hit volumes;
// with no other like it waiting, its class 0x20 objects come back on; the effect ends and the state is freed
void sub_track_release_c9(u8* o) {
    if (u8* c = handle_obj(w(o, 0x64))) {
        move_cmd_remove2(p8(w(c, 0x1c0)), o);
        if (!move_cmd_find_like2(p8(w(c, 0x1c0)), o, 1))
            engine::instance_activate_class2(ptr<engine::Instance>(u32(w(c, 4))), 0x20);
    }
    if (u8* s = p8(w(o, 0x50))) {
        effect_end_c7(s);
        mem::free_checked(s);
    }
    w(o, 0x50) = 0u;
}

// @gow2 0010718c @gow2 001072b4  (identical; GOW1 sub_track_init 0xe8a68) a state for the SubTrack record `rec`: its
// effect (named by the hash at +0x2c, in class 22's level) made, its handle kept when it took; the rest zero
void sub_track_init_c9(u8* s, u8* rec) {
    w(s, 0x14) = 0u;
    w(s, 0x10) = addr_of(rec);
    if (const u32 hash = w(rec, 0x2c)) {
        const auto* def = static_cast<const engine::ObjDef*>(engine::find_hashed(hash));
        engine::ObjClass* c22 = engine::class_by_type(22);
        orb::FxHandle2* fx = orb::fx_handle_alloc2(p8(c22->vt->slot_48(c22)));
        orb::fx_handle_construct_def2(fx, def, 1);
        u8* fh = reinterpret_cast<u8*>(fx);
        if (s32(u32(w(fh, 4))) >= 0) w(s, 0x14) = u32(w(fh, 8));
    }
    w(s, 0xc) = 0u;
    w(s, 0) = 0u;
    w(s, 4) = 0u;
    w(s, 8) = 0u;
    w(s, 0x1c) = 0u;
    w(s, 0x18) = 0u;
}

// @gow2 001073dc  SCR_SubTrack's run (GOW1 scr_sub_track 0xe8c88): a command like it already waiting (kind 1) hands
// its state over; else the creature's class 0x20 objects go off, its hit volume's mark is cleared and a new state is
// made from the record (+0x6c). Its run and release set, the command added to the creature's hit volumes. NB the
// handle is not checked (the PS3 reads through a null creature).
void scr_sub_track_c9(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    u8* c = handle_obj(w(o, 0x64));
    u8* rec = p8(w(o, 0x6c));
    u8* hv = p8(w(c, 0x1c0));
    if (u8* other = move_cmd_find_like2(hv, o, 1)) {
        w(o, 0x50) = u32(w(other, 0x50));
        w(other, 0x50) = 0u;
    } else {
        engine::instance_deactivate_class2(ptr<engine::Instance>(u32(w(c, 4))), 0x20);
        actor_hit_volume_unmark2(c);
        u8* s = static_cast<u8*>(mem::alloc(0x20));
        sub_track_init_c9(s, rec);
        w(o, 0x50) = addr_of(s);
    }
    *reinterpret_cast<bfn<void(u8*)>*>(o + 0x3c) = sub_track_run_c7;
    *reinterpret_cast<bfn<void(u8*)>*>(o + 0x48) = sub_track_release_c9;
    move_cmd_add2(hv, o);
}


// @gow2 00107754  (GOW1 sub_track_update 0xe94e0, GOW2's own) one frame of the tracking. The target is the instance
// of the handle at the creature's hit volumes +0x48 (its table entry's +4 word); a stale handle or none: the rise at
// once (no time counted). The record (+0x10): +0x14 speed, +0x18 turn factor, +0x1c track time, +0x20 pre-rise time,
// +0x24 under radius, +0x28 flags (1: stay at the creature's height, 2: wait under the target without moving). Past
// the track time it rises. Under the target it waits the pre-rise time (then rises), moving on unless flag 2. The
// step is the speed x 16 x the creature's time step: the rest of the way when that is short, else along the
// heading (+0) turned toward the target. The floor under the new place (48 up to 48 down) must be hit, and a line
// at the creature's height (slot 24 x 8) 3 x (the heading x 20 x 16 x the time step) either side of the move must
// not; either failing: the rise. Then it faces along the heading (when not too short), stands on the floor (flag 1:
// at its own height) and the effect (+0x14) rides along. The time tracked (+0x18) grows by the time step.
// NB the PS3 reads through a null creature (a tagged or stale command handle); the PC returns.
void sub_track_frame_c10(u8* s, u8* c) {
    if (!c) return;
    u8* hv = p8(w(c, 0x1c0));
    const u32 th = w(hv, 0x48);
    u8* te = p8(u32(g_00577518) + 8 + (th & 0x1ff) * 12);
    if (u32(w(te, 0)) != th || !u32(w(te, 4))) {
        sub_track_rise2(s, c);
        return;
    }
    u8* target = p8(w(te, 4));
    auto rate = [&] { return engine::obj_time_rate2(ptr<engine::ObjHdr>(u32(w(c, 4))), 0); };
    auto tick = [&] { f(s, 0x18) = f32(f(s, 0x18)) + rate(); };
    auto rise = [&] {
        sub_track_rise2(s, c);
        tick();
    };
    engine::Mat4 m;
    engine::mat4_orthonormalize(&m, xform_of(p8(w(c, 4))));
    const engine::Mat4& tm = *xform_of(target);
    const f32 px = m.m[12], py = m.m[13], pz = m.m[14], pw = m.m[15];
    const f32 tx = tm.m[12], tz = tm.m[14], tw = tm.m[15];
    u8* t = p8(w(s, 0x10));
    if (f32(f(t, 0x1c)) < f32(f(s, 0x18))) return rise();
    const f32 dx = tx - px;
    const f32 dz = tz - pz;
    const f32 r = f32(f(t, 0x24)) * 16.0f;
    const f32 d2 = std::fmaf(dz, dz, std::fmaf(dx, dx, 0.0f));
    if (r * r > d2) {
        // under the target: waiting to rise
        const f32 waited = f(s, 0x1c);
        if (f32(f(t, 0x20)) < waited) return rise();
        f(s, 0x1c) = waited + rate();
        if (p8(w(s, 0x10))[0x28] & 2) return tick();
        t = p8(w(s, 0x10));
    }
    const f32 dw = tw - pw;
    const f32 dist = std::sqrt(d2);
    const f32 speed = f(t, 0x14);
    const f32 step = speed * (rate() * 16.0f);
    f32 mx, my, mz;
    if (dist >= step) {
        // a step along the heading, turned towards the target
        const f32 turn = f(t, 0x18);
        const f32 keep = 1.0f - turn;
        f32 nx = std::fmaf(turn, dx / dist, keep * f32(f(s, 0)));
        f32 ny = std::fmaf(turn, 0.0f / dist, keep * f32(f(s, 4)));
        f32 nz = std::fmaf(turn, dz / dist, keep * f32(f(s, 8)));
        const f32 len = std::sqrt(std::fmaf(nz, nz, std::fmaf(nx, nx, ny * ny)));
        if (len != 0.0f) {
            const f32 inv = 1.0f / len;
            nz = nz * inv;
            nx = nx * inv;
            ny = ny * inv;
        }
        const f32 nw = std::fmaf(turn, dw / dist, keep * f32(f(s, 0xc)));
        set_row(s, nx, ny, nz, nw);
        mx = step * f32(f(s, 0));
        mz = step * f32(f(s, 8));
        my = step * f32(f(s, 4));
    } else {
        // the rest of the way at once
        f32 ux = dx, uy = 0.0f, uz = dz;
        if (dist != 0.0f) {
            const f32 inv = 1.0f / dist;
            uy = inv * 0.0f;
            uz = dz * inv;
            ux = dx * inv;
        }
        set_row(s, ux, uy, uz, dw);
        mx = dx;
        mz = dz;
        my = 0.0f;
    }
    f(s, 0x1c) = 0.0f;
    if (p8(w(s, 0x10))[0x28] & 1) my = 0.0f;
    const f32 ww = pw + 0.0f;
    const f32 nx = px + mx;
    const f32 nz = pz + mz;
    const f32 ny = py + my;

    // the floor under the new place (48 up to 48 down)
    CollQuery2& q = coll_query2();
    q._00 = 0x80000000u;
    q._20 = 0u;
    q.mask = 0x4310040u;
    q.flags = 2u;
    q.report = nullptr;
    q._10[0] = 0u;
    q._10[1] = 0u;
    q._10[2] = 0u;
    q.data = 0u;
    const engine::Vec4 down_from{nx + 0.0f, ny + 48.0f, nz + 0.0f, ww + 0.0f};
    const engine::Vec4 down_to{nx, ny - 48.0f, nz, ww};
    if (!level_hit_segment2(u32(g_006b9ce8), down_from, down_to)) return rise();
    const CollHit2& hit = coll_hit2();
    const f32 hx = hit.point.x, hy = hit.point.y, hz = hit.point.z, hw = hit.point.w;
    f32 ybase = py;
    const f32 h = engine::vcall<f32>(c, 24) * 8.0f;
    if (!(p8(w(s, 0x10))[0x28] & 1)) ybase = hy;

    // nothing in the way at the creature's height (three steps either side)
    f32 kw = f32(f(s, 0xc)) * 20.0f;
    f32 kx = f32(f(s, 0)) * 20.0f;
    f32 ky = f32(f(s, 4)) * 20.0f;
    f32 kz = f32(f(s, 8)) * 20.0f;
    const f32 k = (rate() * 16.0f) * 3.0f;
    kw = kw * k;
    kx = kx * k;
    ky = ky * k;
    kz = kz * k;
    const engine::Vec4 from{(px + 0.0f) - kx, (py + h) - ky, (pz + 0.0f) - kz, ww - kw};
    const engine::Vec4 to{kx + (hx + 0.0f), ky + (ybase + h), kz + (hz + 0.0f), kw + (hw + 0.0f)};
    if (level_hit_segment2(u32(g_006b9ce8), from, to)) return rise();

    // facing along the heading (forward = -heading, up = y) unless it is too short: the instance's own
    f32 r0x = m.m[0], r0y = m.m[1], r0z = m.m[2], r0w = m.m[3];
    f32 r1x = m.m[4], r1y = m.m[5], r1z = m.m[6], r1w = m.m[7];
    f32 r2x = m.m[8], r2y = m.m[9], r2z = m.m[10], r2w = m.m[11];
    const f32 vy = f(s, 4), vx = f(s, 0), vz = f(s, 8), vw = f(s, 0xc);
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
        const f32 fx = -x, fy = -y, fz = -z, fw = -vw;
        r0x = fz - fy * 0.0f;
        r0y = std::fmaf(fx, 0.0f, -(fz * 0.0f));
        r0z = fy * 0.0f - fx;
        r0w = 0.0f;
        r1x = std::fmaf(fy, r0z, -(fz * r0y));
        r1y = std::fmaf(fz, r0x, -(fx * r0z));
        r1z = std::fmaf(fx, r0y, -(fy * r0x));
        r1w = 0.0f;
        r2x = fx;
        r2y = fy;
        r2z = fz;
        r2w = fw;
    }
    set_row(c + 0x50, r0x, r0y, r0z, r0w);
    set_row(c + 0x60, r1x, r1y, r1z, r1w);
    set_row(c + 0x70, r2x, r2y, r2z, r2w);
    set_row(c + 0x80, hx, ybase, hz, hw);
    const f32 fxy = (p8(w(s, 0x10))[0x28] & 1) ? hy : ybase;   // (the same value either way)
    if (u8* obj = handle_obj(w(s, 0x14))) {
        u8* in = p8(w(obj, 0x10));
        set_row(in + 0x20, r0x, r0y, r0z, r0w);
        set_row(in + 0x30, r1x, r1y, r1z, r1w);
        set_row(in + 0x40, r2x, r2y, r2z, r2w);
        set_row(in + 0x50, hx, fxy, hz, hw);
        // a new stamp; the node keeps it only without a joint (+0x60 -1)
        engine::g_xform_stamp = u64(engine::g_xform_stamp) + 1;
        const bool own = s16(*reinterpret_cast<be<u16>*>(in + 0x60)) == -1;
        *reinterpret_cast<be<u64>*>(in + 0x68) = own ? u64(engine::g_xform_stamp) : u64(0);
    }
    tick();
}

}  // namespace gowc::game
