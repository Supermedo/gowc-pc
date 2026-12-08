// SuperMedo God of War Collection PC - decompiled GOW2: SCR_WindThrow (the Typhon's Bane bow's shots) and the
// tornadoes / gusts it makes (the other Wind scripts are in wind2.cpp, the bow's state helpers in
// hero_stats2.cpp, the registration in tmove2.cpp). Each checked against the asm.
//
// The bow's state 0x58de30: +4 the tornadoes' class-4 handle (callback wind_tornadoes_frame2), +8 the gusts' handle
// (wind_gusts_frame2), +0x10 six tornadoes (0x84 each), +0x328 six gusts (0x2c each), +0x434 kept (cutscene),
// +0x43c the charge state (g_0058e26c), +0x440 the charge's outcome (g_0058e270), +0x444 the queued shots.
// A tornado: +0x10 its velocity, +0x20 its instance ("goWindTornado" / "goWindTempest"),
//   +0x24 its life, +0x28 its damage, +0x2c its reach, +0x30 its scale (grows by +0x34 a second up to 1), +0x38 its
//   pull to the ground, +0x3c the ground's height, +0x40 / +0x44 the hit's move number and mask, +0x48 a data
//   pointer (the magic row's +0x80 / +0xb0), +0x4c the handle it homes on (cleared at its first touch), +0x50 the
//   homing strength, +0x54 a value, +0x58 / +0x5c the hit list (count, up to 10 instances; frame 0x14608c, c9).
// A gust: +0 its instance ("goWindChargeGust"), +4 the handle it flies at, +8 its velocity, +0x18 its speed, +0x1c
//   its life (the row's +0x2c), +0x20 the time since its last hit / target change (100 at first), +0x24 0, +0x28
//   its index (the first target pick starts past it; frame 0x145520, c9).
#include "gow1/engine/c4_object.h"
#include "gow1/engine/model.h"
#include "gow1/engine/object.h"
#include "gow1/engine/util_rng.h"
#include "gow1/engine/world_level.h"
#include "gow1/core/trig.h"
#include <cmath>
#include "gow2/game/c4_handle2.h"
#include "gow1/engine/c13_part.h"
#include "gow1/engine/model_obj.h"
#include "gow2/engine/coll2.h"
#include "gow1/render/video.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577518;    // the object handle table
extern gowc::be<gowc::u32> g_00577968;    // the player (+4 the hero)
extern gowc::be<gowc::u32> g_00576790;    // the "GBL_Global" block
extern gowc::u8 g_0058de30[0x438];        // the Wind bow's state (above)
extern gowc::be<gowc::u32> g_0058e26c;    // the charge state (+0x43c)
extern gowc::be<gowc::u32> g_0058e270;    // the charge's outcome (+0x440: 1 full)
extern gowc::u8 g_0058e274;               // the queued shots (signed, +0x444)
extern gowc::be<gowc::u32> g_007eec74[];  // the instances' child-list slots by class
extern gowc::be<gowc::f32> g_0056baf0;    // the frame step (60ths)
extern gowc::be<gowc::f32> g_0056bafc[3]; // the time-scale groups' rates
extern gowc::be<gowc::u32> g_00576758;    // nonzero: a cut scene
extern gowc::be<gowc::u32> g_006b9ce8;    // the default level
extern gowc::be<gowc::f32> g_005434b0;    // the flattest ground counted as a floor (0.5)
}
namespace gowc::game { void arrow_event_fire2(gowc::u8* p, gowc::u8* level, gowc::u8* c, gowc::u32 handle); }   // 0xc0148 (arrow_fire_b179.cpp: event 4)

namespace gowc::engine {
Instance* instance_from_name2(const char* name);            // 0x24ee58 (instance2.cpp)
void instance_set_time_group2(Instance* in, s16 group);     // 0x24c484 (instance2.cpp)
void instance_def_release2(Instance* in);                   // 0x24ea98 (instance_put2.cpp)
void message_post2(ObjClass* sys, void* instance, const void* msg);   // 0x2347b4 (post_office.cpp)
}  // namespace gowc::engine

namespace gowc::game {
u8 hero_item_byte2(u32 item);                       // 0x89a50 (hero_stats2.cpp)
engine::WorldLevel* level_wind2();                  // 0x142d70 (hero_stats2.cpp)
void magic_spend2(u8* p, f32 v);                    // 0x8cc6c (hero_stats2.cpp)
s32 wind_weapon_joint2(u8* c, u32 left);            // 0x143088 (wind2.cpp)
bool word20_set_c7(const u8* o);                    // 0x142aa8 (vslots_c7.cpp)
void instance_slot_free_c7(u8* slot);               // 0x142c20 (vslots_c7.cpp)
bool word0_set_c7(const u8* o);                     // 0x142b1c (vslots_c7.cpp)
s32 targets_gather_at2(f32 radius, u8* obj, engine::Vec4 center, u32 cat, u8* owner, u32 spheres);   // 0x8e88c
be<u32>* target_handle2(be<u32>* out, u8* player, s32 i);   // 0x89e14 (lightning_bolts2.cpp)
struct GhostTrail;
void ghost_trail_frame2(GhostTrail* g);             // 0x10dc1c (ghost_trail2.cpp)
void move_events2(u8* m);                           // 0xea0ec (move_events2.cpp)
s32 hv_try_block2(u8* hv, u8* attacker, u32 data, s32 move, u32 mask);   // 0xe34dc (combat_contact2.cpp)
f32 hv_take_hit2(f32 dmg, u8* hv, u32 r4, u32 attacker, s32 move, s32 cls, u32 want, engine::Vec4 push, u32 team,
                 u32 flags);                        // 0xeeeac (combat_contact2.cpp)
void combat_push_apply2(u8* hv, engine::Vec4 line, const be<u16>* push);   // 0xe8b14 (combat_contact2.cpp)
void player_hits_add2(f32 n, u32 player, u8* victim);   // 0x8a4d4 (rage_titans2.cpp)
void creature_play_hashed2(u8* c, u32 hash);        // 0x624c0 (rage_titans2.cpp)
void c13_part_set_alpha2(engine::C13Part* o, f32 alpha);   // 0x27c620 (creature2.cpp)

namespace {
using engine::Mat4;
using engine::Vec4;

template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
be<f32>& f(void* base, u32 off) { return at<be<f32>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }
u8* W() { return g_0058de30; }
u8* tornado_at(u32 i) { return W() + 0x10 + i * 0x84; }
u8* gust_at(u32 i) { return W() + 0x328 + i * 0x2c; }

u8* handle_actor(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
    return u32(w(e, 0)) == h ? p8(w(e, 8)) : nullptr;
}
// a node's matrix: its local one without a joint (+0x60 -1), else its world one, brought up to date
const be<f32>* node_m(u8* n) {
    if (s16(at<be<s16>>(n, 0x60)) == -1) return &f(n, 0x20);
    if (u64(at<be<u64>>(n, 0x68)) != u64(engine::g_xform_stamp))
        engine::node_update_world(reinterpret_cast<engine::WorldNode*>(n), engine::g_xform_stamp);
    return &f(n, 0x70);
}
void set_matrix(u8* in, const Mat4& m) {
    for (u32 k = 0; k < 16; ++k) f(in, 0x20 + k * 4) = f32(m.m[k]);
    engine::g_xform_stamp = u64(engine::g_xform_stamp) + 1;
    at<be<u64>>(in, 0x68) = s16(at<be<s16>>(in, 0x60)) == -1 ? u64(engine::g_xform_stamp) : 0u;
}
engine::ObjClass* class_of(void* o) { return engine::obj_class_of(static_cast<engine::ObjHdr*>(o)); }
// the Wind's level made the current one (class slot 0x40 on its header) / the current level popped (class 22)
void wind_level_push() {
    auto* hdr = reinterpret_cast<engine::ObjHdr*>(reinterpret_cast<u8*>(level_wind2()) + 4);
    engine::ObjClass* c = engine::obj_class_of(hdr);
    c->vt->slot_40(c, hdr);
}
void level_pop() {
    engine::ObjClass* c22 = engine::class_by_type(22);
    c22->vt->slot_44(c22);
}
// the magic row of the Wind (the GBL block's +0x118 while the hero's +0x168 bit 0x4000 is set, else the level's row
// of the +0x114 table, 0xb8 each)
u8* wind_row(u8* hero) {
    u8* g = p8(u32(g_00576790));
    if (u32(w(hero, 0x168)) & 0x4000) return g + 0x118;
    const u32 lv = hero_item_byte2(3);
    u8* t = g + 0x114;
    u8* base = w(t, 0) ? t + (s32(w(t, 0)) >> 12) : nullptr;
    return base + lv * 0xb8;
}
// slot 32 of an object: its aim point (the vector's address goes first)
Vec4 aim_point(u8* o, u32 which) {
    alignas(16) Vec4 v;
    void* const* vt = reinterpret_cast<bep<void* const>*>(o)->get();
    reinterpret_cast<void (*)(Vec4*, void*, u32)>(vt[32])(&v, o, which);
    return v;
}
// each move of a hit volume's list (+0xa8, a ring of links: +0 the next, +8 the move)
template <class F>
void each_move(u8* hv, F fn) {
    u8* head = hv + 0xa8;
    for (u8* n = p8(w(head, 0)); n != head; n = p8(w(n, 0))) fn(p8(w(n, 8)));
}
// a hit volume made ready to be hit: its moves' events brought up to this frame (not while its creature dies,
// +0x168 0x2000); false while its first move (+0x44, +0x5c) or one of its moves (+0x2b0) has 0x1000000, or in a
// cut scene
bool hv_hittable(u8* hv) {
    if (!(u32(w(p8(w(hv, 0x30)), 0x168)) & 0x2000)) {
        each_move(hv, [](u8* m) {
            if (u32(w(m, 0x50)) != u32(::gowc::render::g_video.frame)) {
                w(m, 0x50) = u32(::gowc::render::g_video.frame);
                move_events2(m);
            }
        });
    }
    u32 v = u32(w(p8(w(hv, 0x44)), 0x5c)) & 0x1000000u;
    each_move(hv, [&](u8* m) { v |= u32(w(m, 0x2b0)) & 0x1000000u; });
    return v == 0 && u32(g_00576758) == 0;
}
// the +0x10 flags of a hit volume's first move and all its moves
u32 hv_move_flags(u8* hv) {
    u32 v = w(p8(w(hv, 0x44)), 0x10);
    each_move(hv, [&](u8* m) { v |= u32(w(m, 0x10)); });
    return v;
}
f32 dt_group2() { return f32(g_0056bafc[2]) * f32(g_0056baf0); }
}  // namespace

void wind_tornadoes_release2(u8*);
void wind_gusts_release2(u8*);
void wind_gust_frame2(u8* gs);
void wind_tornado_frame2(u8* t);

// @gow2 00142cc8  a tornado's instance (+0x20) released and forgotten when set
void wind_tornado_free2(u8* t) {
    if (!word20_set_c7(t)) return;
    engine::instance_def_release2(ptr<engine::Instance>(u32(w(t, 0x20))));
    w(t, 0x20) = 0u;
}

// @gow2 00142d10  (the tornadoes' handle release) every tornado freed, the handle forgotten (+4)
void wind_tornadoes_release2(u8*) {
    for (u32 i = 0; i < 6; ++i) wind_tornado_free2(tornado_at(i));
    w(W(), 4) = 0u;
}

// @gow2 00142c68  (the gusts' handle release) every gust's instance freed, the handle forgotten (+8)
void wind_gusts_release2(u8*) {
    for (u32 i = 0; i < 6; ++i) instance_slot_free_c7(gust_at(i));
    w(W(), 8) = 0u;
}

// @gow2 00145fe8  (the gusts' class-4 callback) its release set; while the bow is kept (+0x434) the handle is
// switched off (+4 |= 3); else (first run: +0x2c = 0x4000) each gust's frame
void wind_gusts_frame2(engine::C4Obj* h) {
    u8* o = reinterpret_cast<u8*>(h);
    at<bfn<void(u8*)>>(o, 0x48) = wind_gusts_release2;
    if (w(W(), 0x434)) {
        at<be<u16>>(o, 4) = u16(u16(at<be<u16>>(o, 4)) | 3);
        return;
    }
    if (!(u16(at<be<u16>>(o, 0x2c)) & 0x4000)) at<be<u16>>(o, 0x2c) = 0x4000;
    for (u32 i = 0; i < 6; ++i) wind_gust_frame2(gust_at(i));
}

// @gow2 00146bf8  (the tornadoes' class-4 callback) the same for the tornadoes
void wind_tornadoes_frame2(engine::C4Obj* h) {
    u8* o = reinterpret_cast<u8*>(h);
    at<bfn<void(u8*)>>(o, 0x48) = wind_tornadoes_release2;
    if (w(W(), 0x434)) {
        at<be<u16>>(o, 4) = u16(u16(at<be<u16>>(o, 4)) | 3);
        return;
    }
    if (!(u16(at<be<u16>>(o, 0x2c)) & 0x4000)) at<be<u16>>(o, 0x2c) = 0x4000;
    for (u32 i = 0; i < 6; ++i) wind_tornado_frame2(tornado_at(i));
}

// @gow2 00143738  a tornado (instance `name`, time group 2) made in the Wind's level in the first free slot (none
// free: nothing) at m, its velocity v and values: the tornadoes' handle made first when there is none
void wind_tornado_spawn2(const char* name, Mat4 m, Vec4 v, f32 a, s32 n, u32 hash, f32 b, f32 c, f32 d, f32 e,
                         f32 g, u8* data, u32 owner, f32 k0, f32 k1) {
    wind_level_push();
    if (!w(W(), 4)) {
        engine::ObjHdr* hh = c4_handle_create2(0x1000, reinterpret_cast<void*>(wind_tornadoes_frame2));
        w(W(), 4) = addr_of(hh);
        engine::ObjClass* cl = engine::obj_class_of(hh);
        cl->vt->activate(cl, hh);
    }
    for (u32 i = 0; i < 6; ++i) {
        u8* t = tornado_at(i);
        if (w(t, 0x20)) continue;
        engine::Instance* in = engine::instance_from_name2(name);
        w(t, 0x20) = addr_of(in);
        engine::instance_set_time_group2(in, 2);
        f(t, 0x10) = f32(v.x);
        f(t, 0x14) = f32(v.y);
        f(t, 0x18) = f32(v.z);
        f(t, 0x1c) = f32(v.w);
        f(t, 0x24) = g;
        w(t, 0x48) = addr_of(data);
        f(t, 0x2c) = b;
        f(t, 0x30) = c;
        f(t, 0x34) = d == 0.0f ? 0.0f : (1.0f - c) / d;
        f(t, 0x38) = e;
        f(t, 0x28) = a;
        w(t, 0x40) = u32(n);
        w(t, 0x44) = hash;
        w(t, 0x4c) = owner;
        f(t, 0x50) = k0;
        w(t, 0x58) = 0u;
        f(t, 0x54) = k1;
        f(t, 0x3c) = f32(m.m[13]);
        set_matrix(reinterpret_cast<u8*>(in), m);
        break;
    }
    level_pop();
}

// @gow2 00143bb8  a gust ("goWindChargeGust", time group 2) made in the Wind's level in the first free slot (none
// free: nothing) at m: its ghost trail cleared, its speed a random one of the row's (+0x1c, at least 1 - +0x20 of
// it), its velocity that along -m's third row; put back into the world. The gusts' handle is made first.
void wind_gust_spawn2(Mat4 m, u32 owner) {
    wind_level_push();
    if (!w(W(), 8)) {
        engine::ObjHdr* hh = c4_handle_create2(0x1000, reinterpret_cast<void*>(wind_gusts_frame2));
        w(W(), 8) = addr_of(hh);
        engine::ObjClass* cl = engine::obj_class_of(hh);
        cl->vt->activate(cl, hh);
    }
    u32 i = 0;
    while (i < 6 && w(gust_at(i), 0)) ++i;
    u8* row = wind_row(p8(w(p8(u32(g_00577968)), 4)));
    if (i <= 5) {
        u8* gs = gust_at(i);
        engine::Instance* inst = engine::instance_from_name2("goWindChargeGust");
        u8* in = reinterpret_cast<u8*>(inst);
        w(gs, 0) = addr_of(in);
        engine::instance_set_time_group2(inst, 2);
        if (const u32 ch = w(in, 0xb8 + u32(g_007eec74[4]) * 4)) {
            if (ch != 0x14) w(p8(w(p8(ch - 0x14), 0x50)), 0x20) = 0u;
        }
        w(gs, 4) = owner;
        const f32 sp = f(row, 0x20), base = f(row, 0x1c);
        const f32 r = engine::rng_next(&engine::g_rng);
        const f32 s = std::fmaf(sp * base, r, base * (1.0f - sp));
        f(gs, 0x18) = s;
        f(gs, 0x8) = s * -f32(m.m[8]);
        f(gs, 0xc) = s * -f32(m.m[9]);
        f(gs, 0x10) = s * -f32(m.m[10]);
        f(gs, 0x14) = s * -f32(m.m[11]);
        f(gs, 0x1c) = f32(f(row, 0x2c));
        f(gs, 0x20) = 100.0f;
        w(gs, 0x28) = i;
        w(gs, 0x24) = 0u;
        set_matrix(in, m);
        engine::ObjClass* cl = class_of(in);
        cl->vt->deactivate(cl, reinterpret_cast<engine::ObjHdr*>(in));
        cl = class_of(in);
        cl->vt->activate(cl, reinterpret_cast<engine::ObjHdr*>(in));
    }
    level_pop();
}

// @gow2 00144b40  SCR_WindThrow's run (registered in tmove2.cpp; it always ends at once): the shot of the creature
// of the handle (+0x64) by the bow's state (+0x43c). With command bit 1 (int(+0x10 + 0.5) & 2) only the row's cost
// is paid. State 1: a full charge (+0x440 1) sends the row's +0x10 gusts from the creature's right weapon joint
// (then pays +0x14); a short one with shots queued fires the row's event (+8, or +4 for a hero without bit 0x4000)
// and pays +0 a shot. State 2: the row's +0x48 tornadoes fanned over +0x4c degrees ahead of the creature (then
// +0x50). State 3: a tempest straight ahead (then +0x88). Else nothing is paid.
void scr_wind_throw2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    u8* c = handle_actor(w(o, 0x64));
    u8* rec = p8(w(o, 0x6c));
    u8* player = p8(u32(g_00577968));
    u8* row = wind_row(p8(w(player, 4)));
    const s64 cmd = s64(std::trunc(f32(f(rec, 0x10)) + 0.5f));
    // (the PS3 reads through a missing creature and its hit volume)
    u8* hv = c ? p8(w(c, 0x1c0)) : nullptr;
    const u32 owner = hv ? u32(w(hv, 0x48)) : 0u;
    f32 cost = 0.0f;
    if (cmd & 2) {
        cost = f(row, 0);
    } else if (!c) {
        cost = 0.0f;
    } else {
        const u32 st = g_0058e26c;
        u8* W0 = W();
        auto done = [&](f32 v) {
            g_0058e274 = 0;
            g_0058e26c = 0u;
            cost = v;
        };
        if (st == 2) {
            const s32 n = s8(row[0x48]);
            const f32 spread = f(row, 0x4c);
            for (s32 i = 0; i < s8(row[0x48]); ++i) {
                f32 half = 0.0f;
                if (n > 1) {
                    const f32 deg = std::fmaf(spread, -0.5f, (spread * f32(s64(i))) / f32(s64(n - 1)));
                    half = ((deg / 180.0f) * 3.14159274f) * 0.5f;
                }
                const f32 cs = math::sin_cos(half, 1);
                const f32 sn = math::sin_cos(half, 0);
                const f32 s0 = sn * 0.0f, s2 = sn + sn, z2 = s0 + s0;
                const f32 a24 = s0 * s2, a23 = cs * s2, a29 = s0 * z2, a25 = sn * z2, a27 = cs * z2;
                const f32 a22 = 1.0f - std::fmaf(sn, s2, a29);
                const be<f32>* nm = node_m(p8(w(c, 4)));
                const f32 r68 = f(row, 0x68);
                const f32 Fw = (-f32(nm[11]) * r68) * 16.0f, Fx = (-f32(nm[8]) * r68) * 16.0f;
                const f32 Fy = (-f32(nm[9]) * r68) * 16.0f, Fz = (-f32(nm[10]) * r68) * 16.0f;
                nm = node_m(p8(w(c, 4)));
                Mat4 m;
                for (u32 k = 0; k < 16; ++k) m.m[k] = f32(nm[k]);
                f32 x0 = Fy * 0.0f;
                const f32 b11 = (a25 + a27) * Fy, b10 = (a24 - a27) * Fy, b12 = (1.0f - (a29 + a29)) * Fy;
                x0 = std::fmaf(Fx, 0.0f, x0);
                f32 vz = std::fmaf(a29 - a23, Fx, b11);
                f32 vx = std::fmaf(a22, Fx, b10);
                x0 = std::fmaf(Fz, 0.0f, x0);
                f32 vy = std::fmaf(a27 + a24, Fx, b12);
                vz = std::fmaf(a22, Fz, vz);
                vx = std::fmaf(a29 + a23, Fz, vx);
                const f32 vw = std::fmaf(Fw, Fx, x0);
                vy = std::fmaf(a25 - a27, Fz, vy);
                vz = std::fmaf(Fw, Fx, vz);
                vx = std::fmaf(Fx, Fw, vx);
                vy = std::fmaf(Fx, Fw, vy);
                wind_tornado_spawn2("goWindTornado", m, Vec4{vx, vy, vz, vw}, f(row, 0x64), s8(row[0x78]),
                                    w(row, 0x7c), f(row, 0x58), f(row, 0x5c), f(row, 0x60), f(row, 0x6c),
                                    f(row, 0x54), row + 0x80, owner, f(row, 0x70), f(row, 0x74));
            }
            done(f(row, 0x50));
        } else if (st == 3) {
            const be<f32>* nm = node_m(p8(w(c, 4)));
            Mat4 m;
            for (u32 k = 0; k < 16; ++k) m.m[k] = f32(nm[k]);
            nm = node_m(p8(w(c, 4)));
            const f32 ka = f(row, 0xa0);
            const Vec4 v{(-f32(nm[8]) * ka) * 16.0f, (-f32(nm[9]) * ka) * 16.0f, (-f32(nm[10]) * ka) * 16.0f,
                         (-f32(nm[11]) * ka) * 16.0f};
            wind_tornado_spawn2("goWindTempest", m, v, f(row, 0x9c), s8(row[0xa8]), w(row, 0xac), f(row, 0x90),
                                f(row, 0x94), f(row, 0x98), f(row, 0xa4), f(row, 0x8c), row + 0xb0, 0u, 0.0f, 0.0f);
            done(f(row, 0x88));
        } else if (st == 1) {
            if (g_0058e270 != 0u) {
                if (u32(g_0058e270) == 1) {
                    const s32 j = wind_weapon_joint2(c, 1);
                    for (s32 i = 0; i < s8(row[0x10]); ++i) {
                        const be<f32>* nm = node_m(p8(w(c, 4)));
                        Mat4 m;
                        for (u32 k = 0; k < 16; ++k) m.m[k] = f32(nm[k]);
                        auto* model = ptr<engine::Model>(u32(w(p8(w(c, 4)), 0xfc)));
                        if (u64(model->stamp) != u64(engine::g_xform_stamp))
                            engine::model_update(model, engine::g_xform_stamp);
                        const Mat4& jm = model->world_joints.get()[j];
                        for (u32 k = 12; k < 16; ++k) m.m[k] = f32(jm.m[k]);
                        wind_gust_spawn2(m, owner);
                    }
                    done(f(row, 0x14));
                }
            } else if (s8(g_0058e274) > 0) {
                const u32 off = (u32(w(c, 0x168)) & 0x4000) ? 8u : 4u;
                u8* t = row + off;
                if (w(t, 0)) {
                    u8* p = t + u32(w(t, 0));
                    if (p) arrow_event_fire2(p, reinterpret_cast<u8*>(level_wind2()), c, owner);
                }
                const s8 q = s8(g_0058e274 - 1);
                g_0058e274 = u8(q);
                cost = f(row, 0);
                if (q <= 0) g_0058e26c = 0u;
            }
        }
        (void)W0;
    }
    magic_spend2(player, cost);
    at<be<s16>>(o, 0x2a) = -1;
}

// @gow2 00142ac4  1 while instance `inst` is not in the tornado's hit list (+0x5c, the count at +0x58); 0 once the
// list has more than 9
u32 wind_tornado_not_hit_c9(const u8* t, u32 inst) {
    const s32 n = s32(u32(*reinterpret_cast<const be<u32>*>(t + 0x58)));
    if (n > 9) return 0;
    for (s32 i = 0; i < n; ++i)
        if (u32(*reinterpret_cast<const be<u32>*>(t + 0x5c + u32(i) * 4)) == inst) return 0;
    return 1;
}

// @gow2 00145520  a gust's frame (when it has an instance). Its target (handle +4): while that one lives (+0x170)
// and it was hit over 0.5 s ago (+0x20), a touch (aim point within 32) hits it: the row's damage (+0x24, move
// s8 +0x34, unless it blocks or has a move flag of the row's +0x38 mask), a hit counted for the player, a push along
// the gust's velocity (row +0x3c) and the row's sound (+0x44); then the timer is 0 and the next target is picked.
// A gust without a live target picks one too: the next one (after +0x28 at first) in the player's target list about
// it (radius 50, category 2); a new one restarts the timer at 100. After 0.1 s it homes on its target's aim point
// (its speed x the row's +0x28 x 60 a second); its velocity is held to its speed, it faces along it (up +y) and
// moves 16 x velocity a second; its ghost trail runs; at the end of its life (+0x1c) its instance is freed.
void wind_gust_frame2(u8* gs) {
    if (!word0_set_c7(gs)) return;
    u8* player = p8(u32(g_00577968));
    u8* row = wind_row(p8(w(player, 4)));
    u8* in = p8(w(gs, 0));
    Mat4 m;
    for (u32 k = 0; k < 16; ++k) m.m[k] = f32(f(in, 0x20 + k * 4));
    const f32 px = m.m[12], py = m.m[13], pz = m.m[14], pw = m.m[15];
    u8* tc = nullptr;
    bool search = true;
    if (u8* c = handle_actor(w(gs, 4))) {
        tc = c;
        if (f32(f(c, 0x170)) != 0.0f) {
            search = false;
            if (f32(f(gs, 0x20)) > 0.5f) {
                const Vec4 a = aim_point(c, 1);
                const f32 dx = f32(a.x) - px, dy = f32(a.y) - py, dz = f32(a.z) - pz;
                if (!(std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy))) >= 32.0f)) {
                    if (u8* hv = p8(w(c, 0x1c0))) {
                        if (hv_hittable(hv) &&
                            !hv_try_block2(hv, p8(w(p8(w(player, 4)), 4)), 0, s8(row[0x34]), w(row, 0x38)) &&
                            !(hv_move_flags(hv) & u32(w(row, 0x38)))) {
                            player_hits_add2(1.0f, addr_of(player), p8(w(c, 4)));
                            hv_take_hit2(f(row, 0x24), hv, 0, 0, s8(row[0x34]), -1, 0, Vec4{0.0f, 0.0f, 0.0f, 0.0f},
                                         1, 0);
                            combat_push_apply2(hv, Vec4{f(gs, 8), f(gs, 0xc), f(gs, 0x10), f(gs, 0x14)},
                                               reinterpret_cast<const be<u16>*>(row + 0x3c));
                            creature_play_hashed2(c, w(row, 0x44));
                        }
                    }
                    f(gs, 0x20) = 0.0f;
                    w(gs, 0x24) = 1u;
                    search = true;
                }
            }
            if (!search && w(gs, 0x24)) search = true;
        }
    }
    if (search) {
        w(gs, 0x24) = 0u;   // (the PS3 often stores 1 first)
        if (player) {
            const s32 n = targets_gather_at2(50.0f, player, Vec4{px, py, pz, pw}, 2, nullptr, 0);
            if (n != 0) {
                const u32 owner = w(gs, 4);
                be<u32> h;
                s32 i = 0;
                for (; i < n; ++i) {
                    target_handle2(&h, player, i);
                    if (u32(h) == owner) break;
                }
                const s32 k = s32(u32(w(gs, 0x28)));
                w(gs, 0x28) = 0u;
                const s32 j = (i + (k + 1)) % n;
                target_handle2(&h, player, j);
                if (u32(h) != owner) f(gs, 0x20) = 100.0f;
                target_handle2(&h, player, j);
                w(gs, 4) = u32(h);
                tc = handle_actor(h);
            }
        }
    }
    const f32 dt = dt_group2();
    f(gs, 0x20) = dt + f32(f(gs, 0x20));
    if (f32(f(gs, 0x20)) > 0.1f && tc && f32(f(tc, 0x170)) != 0.0f) {
        const Vec4 a = aim_point(tc, 1);
        f32 dx = f32(a.x) - px, dy = f32(a.y) - py, dz = f32(a.z) - pz;
        const f32 l = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
        if (l != 0.0f) {
            const f32 k = 1.0f / l;
            dz = dz * k;
            dx = dx * k;
            dy = dy * k;
        }
        const f32 dw = f32(a.w) - pw;
        const f32 sp = f(gs, 0x18), r = f(row, 0x28);
        f(gs, 0x10) = std::fmaf(dt, ((sp * dz) * r) * 60.0f, f32(f(gs, 0x10)));
        f(gs, 8) = std::fmaf(dt, ((dx * sp) * r) * 60.0f, f32(f(gs, 8)));
        f(gs, 0xc) = std::fmaf(dt, ((dy * sp) * r) * 60.0f, f32(f(gs, 0xc)));
        f(gs, 0x14) = std::fmaf(dt, ((dw * sp) * r) * 60.0f, f32(f(gs, 0x14)));
    }
    {   // the velocity held to the speed
        const f32 vx = f(gs, 8), vy = f(gs, 0xc), vz = f(gs, 0x10), sp = f(gs, 0x18);
        const f32 l = std::sqrt(std::fmaf(vz, vz, std::fmaf(vx, vx, vy * vy)));
        if (l > sp) {
            f32 nx = vx, ny = vy, nz = vz;
            if (l != 0.0f) {
                const f32 k = 1.0f / l;
                nz = k * vz;
                nx = k * vx;
                ny = k * vy;
            }
            f(gs, 0x14) = sp * f32(f(gs, 0x14));
            f(gs, 8) = sp * nx;
            f(gs, 0xc) = ny * sp;
            f(gs, 0x10) = sp * nz;
        }
    }
    const f32 vx = f(gs, 8), vy = f(gs, 0xc), vz = f(gs, 0x10), vw = f(gs, 0x14);
    const f32 l2 = std::fmaf(vz, vz, std::fmaf(vx, vx, vy * vy));
    if (l2 > 0.01f) {   // facing along the velocity: row 0 = (0, 1, 0) x it, row 1 = it x row 0, row 2 = it
        f32 dx = vx, dy = vy, dz = vz;
        const f32 l = std::sqrt(l2);
        if (l != 0.0f) {
            const f32 k = 1.0f / l;
            dz = k * vz;
            dx = k * vx;
            dy = k * vy;
        }
        f32 rx = dz - dy * 0.0f;
        f32 ry = std::fmaf(dx, 0.0f, -(dz * 0.0f));
        f32 rz = dy * 0.0f - dx;
        const f32 rl = std::sqrt(std::fmaf(rz, rz, std::fmaf(rx, rx, ry * ry)));
        if (rl != 0.0f) {
            const f32 k = 1.0f / rl;
            rz = rz * k;
            rx = rx * k;
            ry = ry * k;
        }
        m.m[0] = rx;
        m.m[1] = ry;
        m.m[2] = rz;
        m.m[3] = 0.0f;
        m.m[4] = std::fmaf(rz, dy, -(dz * ry));
        m.m[5] = std::fmaf(dz, rx, -(rz * dx));
        m.m[6] = std::fmaf(dx, ry, -(dy * rx));
        m.m[7] = 0.0f;
        m.m[8] = dx;
        m.m[9] = dy;
        m.m[10] = dz;
        m.m[11] = vw;
    }
    m.m[12] = std::fmaf(dt, vx * 16.0f, px);
    m.m[13] = std::fmaf(dt, vy * 16.0f, py);
    m.m[14] = std::fmaf(dt, vz * 16.0f, pz);
    m.m[15] = std::fmaf(dt, vw * 16.0f, pw);
    set_matrix(in, m);
    if (const u32 ch = w(in, 0xb8 + u32(g_007eec74[4]) * 4)) {
        if (ch != 0x14) ghost_trail_frame2(ptr<GhostTrail>(u32(w(p8(ch - 0x14), 0x50))));
    }
    const f32 life = f32(f(gs, 0x1c)) - dt;
    f(gs, 0x1c) = life;
    if (life <= 0.0f) instance_slot_free_c7(gs);
}

// @gow2 0014608c  a tornado's frame (when it has an instance): its life (+0x24) runs down and its scale (+0x30)
// grows (+0x34 a second) up to 1. Homing (+0x4c a live handle): its velocity turned into a direction, pulled towards
// that one's aim point (+0x50 x 60 a second, flat). Then it wanders (x / z +-0.2 at random), keeps its speed and
// moves; the ground under it (a segment 32 up / down from its ground height, a floor facing up over 0.5) sets its
// height (+0x3c), and it sinks towards it (+0x38 x 60 a second); its rows are orthonormal times the scale. Every
// instance in the player's target list about it (radius +0x2c x scale, category 0x100002) is touched once: one
// without hit volumes gets message 0x40f (the damage, whole); a creature not hit yet (the list at +0x5c) takes the
// damage (+0x28, move +0x40, unless it blocks or has a move flag of the +0x44 mask) and goes on the list; each touch
// stops the homing. Its model part (class 15) and its emitters (class 25, types 0..10) take the life (0..1) as alpha;
// out of life, once no emitter has live particles, the tornado is freed.
void wind_tornado_frame2(u8* t) {
    if (!word20_set_c7(t)) return;
    const f32 dt = dt_group2();
    f32 s = std::fmaf(dt, f32(f(t, 0x34)), f32(f(t, 0x30)));
    f(t, 0x24) = f32(f(t, 0x24)) - dt;
    if (!(s < 1.0f)) s = 1.0f;
    f(t, 0x30) = s;
    u8* in = p8(w(t, 0x20));
    Mat4 a;
    for (u32 k = 0; k < 16; ++k) a.m[k] = f32(f(in, 0x20 + k * 4));
    {
        Mat4 b;
        engine::mat4_orthonormalize(&b, &a);
        a = b;
    }
    const f32 px = a.m[12], py = a.m[13], pz = a.m[14], pw = a.m[15];
    const f32 v0 = f(t, 0x10), v1 = f(t, 0x14), v2 = f(t, 0x18);
    const f32 speed = std::sqrt(std::fmaf(v2, v2, std::fmaf(v0, v0, v1 * v1)));
    if (w(t, 0x4c)) {
        if (u8* o = handle_actor(w(t, 0x4c))) {
            const Vec4 p = aim_point(o, 0);
            const f32 dy = f32(p.y) - py;
            f32 dx = f32(p.x) - px, dz = f32(p.z) - pz;
            const f32 l = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
            if (l != 0.0f) {
                const f32 k = 1.0f / l;
                dz = dz * k;
                dx = dx * k;
            }
            const f32 dw = f32(p.w) - pw;
            const f32 kk = f(t, 0x50);
            const f32 vx = f32(f(t, 0x10)) / speed, vy = f32(f(t, 0x14)) / speed;
            const f32 vz = f32(f(t, 0x18)) / speed, vw = f32(f(t, 0x1c)) / speed;
            f(t, 0x10) = std::fmaf(dt, (dx * kk) * 60.0f, vx);
            f(t, 0x14) = std::fmaf(dt, (kk * 0.0f) * 60.0f, vy);
            f(t, 0x18) = std::fmaf(dt, (kk * dz) * 60.0f, vz);
            f(t, 0x1c) = std::fmaf(dt, (dw * kk) * 60.0f, vw);
        }
    }
    {   // a random wander
        const f32 r1 = engine::rng_next(&engine::g_rng);
        const f32 r2 = engine::rng_next(&engine::g_rng);
        f(t, 0x14) = f32(f(t, 0x14)) + 0.0f;
        f(t, 0x1c) = f32(f(t, 0x1c)) + 0.0f;
        f(t, 0x18) = std::fmaf((r2 + r2) - 1.0f, 0.2f, f32(f(t, 0x18)));
        f(t, 0x10) = std::fmaf((r1 + r1) - 1.0f, 0.2f, f32(f(t, 0x10)));
    }
    f32 vx = f(t, 0x10), vy = f(t, 0x14), vz = f(t, 0x18), vw = f(t, 0x1c);
    {
        const f32 l = std::sqrt(std::fmaf(vz, vz, std::fmaf(vx, vx, vy * vy)));
        if (l != 0.0f) {
            const f32 k = 1.0f / l;
            vz = vz * k;
            vx = vx * k;
            vy = vy * k;
        }
    }
    vw = speed * vw;
    vx = vx * speed;
    vz = speed * vz;
    vy = speed * vy;
    const f32 nw = std::fmaf(dt, vw, pw), nx = std::fmaf(dt, vx, px), nz = std::fmaf(dt, vz, pz);
    const f32 ny = std::fmaf(dt, vy, py);
    f(t, 0x1c) = vw;
    f(t, 0x10) = vx;
    f(t, 0x18) = vz;
    f(t, 0x14) = vy;
    f32 ground = f(t, 0x3c);
    {
        const Vec4 from{nx + 0.0f, ground + 32.0f, nz + 0.0f, nw + 0.0f};
        const Vec4 to{nx, ground - 32.0f, nz, nw};
        CollQuery2& q = coll_query2();
        q._00 = 0x80000000u;
        q._20 = 0u;
        q.mask = 0x4d330042u;
        q.flags = 2u;
        q.report = nullptr;
        q._10[0] = 0u;
        q._10[1] = 0u;
        q._10[2] = 0u;
        q.data = 0u;
        if (level_hit_segment2(u32(g_006b9ce8), from, to)) {
            const CollHit2& h = coll_hit2();
            const f32 up = std::fmaf(f32(h.normal.z), 0.0f, std::fmaf(f32(h.normal.x), 0.0f, f32(h.normal.y)));
            if (up > f32(g_005434b0)) {
                ground = h.point.y;
                f(t, 0x3c) = ground;
            }
        }
    }
    {
        const f32 k = (dt * 60.0f) * f32(f(t, 0x38));
        const f32 sc = f(t, 0x30);
        for (u32 i = 0; i < 12; ++i) a.m[i] = f32(a.m[i]) * sc;
        a.m[12] = std::fmaf(nx - nx, k, nx);
        a.m[13] = std::fmaf(ground - ny, k, ny);
        a.m[14] = std::fmaf(nz - nz, k, nz);
        a.m[15] = std::fmaf(nw - nw, k, nw);
        set_matrix(in, a);
    }
    if (u8* player = p8(u32(g_00577968))) {
        const s32 n = targets_gather_at2(f32(f(t, 0x2c)) * f32(f(t, 0x30)), player, Vec4{nx, ground, nz, nw},
                                         0x100002u, nullptr, 0);
        for (s32 i = 0; i < n; ++i) {
            be<u32> h;
            target_handle2(&h, player, i);
            u8* o = handle_actor(h);
            if (!o) continue;
            u8* hv = p8(w(o, 0x1c0));
            if (!hv) {
                engine::InstanceEvent ev{};
                ev.type = 0x40f;
                ev.a = u32(s32(f32(f(t, 0x28))));
                ev.b = 1u;
                ev.c = 0u;
                ev.d = 0u;
                engine::message_post2(engine::obj_class_by_index(19), p8(w(o, 4)), &ev);
            } else if (wind_tornado_not_hit_c9(t, w(o, 4)) && hv_hittable(hv) &&
                       !hv_try_block2(hv, p8(w(p8(w(player, 4)), 4)), 0, s32(u32(w(t, 0x40))), w(t, 0x44)) &&
                       !(hv_move_flags(hv) & u32(w(t, 0x44)))) {
                player_hits_add2(1.0f, addr_of(player), p8(w(o, 4)));
                hv_take_hit2(f(t, 0x28), hv, 0, 0, s32(u32(w(t, 0x40))), -1, 0, Vec4{0.0f, 0.0f, 0.0f, 0.0f}, 1, 0);
                const u32 c = w(t, 0x58);
                w(t, 0x58) = c + 1;
                w(t, 0x5c + c * 4) = u32(w(o, 4));
            }
            w(t, 0x4c) = 0u;
        }
    }
    const f32 life = f(t, 0x24);
    f32 alpha;
    if (life <= 0.0f) alpha = 0.0f;
    else alpha = life < 1.0f ? life : 1.0f;
    {
        const u32 ch = w(in, 0xb8 + u32(g_007eec74[15]) * 4);
        // (the PS3 passes 0 without a model part)
        if (ch) c13_part_set_alpha2(ptr<engine::C13Part>(ch - 0x14), alpha);
    }
    u32 done = 1;
    for (u32 link = w(in, 0xb8 + u32(g_007eec74[25]) * 4); link;) {
        u8* e = p8(link - 0x1c);   // (the PS3 tests the link against 0x14, the class-4 offset)
        if (((u32(w(e, 8)) >> 16) & 0xfff) <= 10) {
            u8* x = p8(w(e, 0xa0));
            f(e, 0xac) = alpha;
            if (!(u32(w(p8(w(x, 0x1c)), 0x54)) & 0x8000)) done &= s32(u32(w(x, 0x160))) <= 0 ? 1u : 0u;
        }
        link = w(p8(link), 0);
    }
    if (f32(f(t, 0x24)) <= 0.0f && done) wind_tornado_free2(t);
}

}  // namespace gowc::game
