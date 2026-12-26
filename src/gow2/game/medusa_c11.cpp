// SuperMedo God of War Collection PC - decompiled GOW2: the Medusa head's flash and effects. Each
// checked against the asm.
//
// The Medusa state g_0058db78: +8 the gaze effect's handle, +0xc its dyna descriptor, +0x34 the flash's cone cosine,
// +0x38 the flash's reach (feet). The head's row (GBL +0xe8, 0x4c bytes by hero item 0x10): +0x10 the gaze effect's
// hash, +0x18 the flash's reach (feet), +0x24 the stun time, +0x28 the flash effect's hash, +0x2c the cost.
// The flash's touch data is the gaze's (medusa_c10.cpp): +0 the eye, +0x10 the direction, +0x20 the far end, +0x30
// the reach squared, +0x34 the cosine, +0x38 the near range squared (-1: none), +0x3c the creatures found.
#include <cmath>

#include "gowc/types.h"
#include "gow1/core/trig.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/model.h"
#include "gow1/engine/model_obj.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"
#include "gow1/render/view.h"
#include "gow2/engine/coll2.h"
#include "gow2/engine/dyna_desc.h"
#include "gow2/game/effect_handle2.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577968;   // the player
extern gowc::be<gowc::u32> g_00576790;   // the "GBL_Global" block
extern gowc::be<gowc::u32> g_006b9ce8;   // the default collision level
extern gowc::u8 g_0058db78[0x40];        // the Medusa magic's state
extern gowc::u8 g_0058dc08[];            // the modulate element's dyna descriptor (modulate2.cpp)
extern gowc::be<gowc::u32> g_00577518;      // the object handle table (12-byte entries: +8 the handle)
extern gowc::be<gowc::f32> g_0056baf0;      // the frame step (60ths)
extern gowc::be<gowc::f32> g_0056bafc[3];   // the time-scale groups' rates
}

namespace gowc::engine {
void instance_attach2(Instance* in, Instance* child, s32 joint);   // 0x24caa0 (instance2.cpp)
void c26_obj_play2(void* emitter, u32 sound);                      // 0x2a3f68 (c26_server2.cpp)
}  // namespace gowc::engine

namespace gowc::magic {
void medusa_nuke_refused();   // 0x119164 (vslots_c7.cpp)
}  // namespace gowc::magic

namespace gowc::game {
using engine::Vec4;
u8 hero_item_byte2(u32 item);                 // 0x89a50 (hero_stats2.cpp)
s32 magic_affordable2(u8* p, f32 cost);       // 0x8a270 (player_hud2.cpp)
void magic_spend2(u8* p, f32 v);              // 0x8cc6c (hero_stats2.cpp)
u32 player_slot14_target_c9();                // 0x1184a8 (medusa_c9.cpp)
s32 medusa_line_hits_c10(Vec4 from, Vec4 to, u32 in);   // 0x11882c (medusa_c10.cpp)
s32 medusa_touch_report_c10();                // 0x11941c (medusa_c10.cpp)
void creature_stun2(f32 t, u8* c, u8* by, u32 unused, u32 hold);   // 0x633cc (combat_contact2.cpp)
s32 model_find_joint2(engine::Model* m, u32 hash);   // 0x256c6c (creature2.cpp)

namespace {
be<u32>& w(void* base, u32 off) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(base) + off); }
be<f32>& f(void* base, u32 off) { return *reinterpret_cast<be<f32>*>(static_cast<u8*>(base) + off); }
u8* p8(u32 a) { return ptr<u8>(a); }
u8* rel12(u8* at) {
    const u32 v = w(at, 0);
    return v ? at + (s32(v) >> 12) : nullptr;
}
u8* head_row() { return rel12(p8(u32(g_00576790)) + 0xe8) + hero_item_byte2(0x10) * 0x4c; }
// an instance's world matrix (+0x20 without a parent, else +0x70 brought up to date)
u8* world_matrix(u8* in) {
    if (s16(u16(*reinterpret_cast<be<u16>*>(in + 0x60))) == -1) return in + 0x20;
    if (u64(*reinterpret_cast<be<u64>*>(in + 0x68)) != u64(engine::g_xform_stamp))
        engine::node_update_world(reinterpret_cast<engine::WorldNode*>(in), engine::g_xform_stamp);
    return in + 0x70;
}
// the object of a handle whose table entry is its own (no flag test), else null
u8* live_obj(u32 h) {
    u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
    return u32(w(e, 0)) == h ? p8(w(e, 8)) : nullptr;
}
// the same for a plain handle (top three bits clear)
u8* live_obj_plain(u32 h) { return (h & 0xe0000000u) ? nullptr : live_obj(h); }
orb::FxHandle2* fx_new() {
    engine::ObjClass* c22 = engine::class_by_type(22);
    return orb::fx_handle_alloc2(p8(c22->vt->slot_48(c22)));
}
}  // namespace

// @gow2 00118a2c  a Medusa list node given back to the pool (the state's dyna descriptor, +0xc) of the level's heap
// (+0x9c); nothing when that heap has none
void medusa_node_free_c11(u8* node, u8* level) {
    mem::Pool* pool = engine::dyna_pool_find(g_0058db78 + 0xc, ptr<mem::Heap>(u32(w(level, 0x9c))));
    if (pool) mem::pool_free(pool, node);
}

// @gow2 0011dcc0  a modulate element given back to the pool of the level's heap (+0x9c); nothing when it has none
void modulate_free_in_c11(u8* e, u8* level) {
    mem::Pool* pool = engine::dyna_pool_find(g_0058dc08, ptr<mem::Heap>(u32(w(level, 0x9c))));
    if (pool) mem::pool_free(pool, e);
}

// @gow2 0011a3f8  the gaze effect started: the head row's effect (+0x10) as a new effect handle (flag 1); when it
// lives it is hung on the player's current target (joint -2) and its handle kept (the state's +8), else 0 is kept
void medusa_gaze_fx_c11() {
    const auto* def = static_cast<const engine::ObjDef*>(engine::find_hashed(w(head_row(), 0x10)));
    orb::FxHandle2* fx = fx_new();
    orb::fx_handle_construct_def2(fx, def, 1);
    if (!fx || s32(u32(fx->flags)) < 0) {
        w(g_0058db78, 8) = 0u;
        return;
    }
    if (const u32 t = player_slot14_target_c9())
        engine::instance_attach2(ptr<engine::Instance>(t), fx->instance.get(), -2);
    w(g_0058db78, 8) = u32(fx->handle);
}

// @gow2 0011a528  the flash effect (the head row's +0x28) placed by `m`, no parent
void medusa_flash_fx_c11(engine::Mat4 m) {
    const auto* def = static_cast<const engine::ObjDef*>(engine::find_hashed(w(head_row(), 0x28)));
    orb::FxHandle2* fx = fx_new();
    orb::fx_handle_construct_def_at2(fx, def, 0, m, nullptr, -1);
}

// @gow2 0011b714  the Medusa head's flash (no player: nothing). Without the magic for its cost (+0x2c) the "no
// magic" sound; else the cost is paid and SND_MEDUSA_RAY_SHOT plays on the hero. The flash leaves the player's
// current target's model place along minus its z row (none: the origin, along -z), straightened against the hero's
// node's x row (its component along minus that row taken out), with its effect placed by the look matrix's
// inverse. Every creature the touch about the point 8 x the reach (+0x18) ahead finds (0x11941c: ahead within
// (reach + the state's +0x38) x 16, in the state's cone +0x34) and that the eye sees (0x11882c, to its height
// x 8) is stunned for the row's +0x24.
void medusa_head_flash_c11() {
    u8* pl = p8(u32(g_00577968));
    if (!pl) return;
    u8* row = head_row();
    if (!magic_affordable2(pl, f(row, 0x2c))) {
        magic::medusa_nuke_refused();
        return;
    }
    magic_spend2(pl, f(row, 0x2c));
    u8* hero = p8(w(pl, 4));
    if (void* snd = engine::find_named("SND_MEDUSA_RAY_SHOT"))
        engine::c26_obj_play2(ptr<void>(u32(w(hero, 0x1a0))), addr_of(snd));
    f32 dx, dy, dz, dw, px, py, pz, pw;
    if (player_slot14_target_c9()) {
        engine::Mat4 tm;
        engine::instance_model_matrix(&tm, ptr<engine::Instance>(player_slot14_target_c9()));
        // (issue #134) minus the z row (the matrix's +0x20, as the beam's 0x11be54 too): the port once took the y row,
        // so the flash pointed at the floor from the raised head, showed as an upright pillar and stunned nothing
        dx = -f32(tm.m[8]);
        dy = -f32(tm.m[9]);
        dz = -f32(tm.m[10]);
        dw = -f32(tm.m[11]);
        px = tm.m[12];
        py = tm.m[13];
        pz = tm.m[14];
        pw = tm.m[15];
    } else {
        dx = -0.0f;
        dy = -0.0f;
        dz = -1.0f;
        dw = -0.0f;
        px = 0.0f;
        py = 0.0f;
        pz = 0.0f;
        pw = 1.0f;
    }
    u8* nm = world_matrix(p8(w(p8(w(pl, 4)), 4)));
    const f32 ax = -f32(f(nm, 0)), ay = -f32(f(nm, 4)), az = -f32(f(nm, 8));
    const f32 nw = f(nm, 0xc);
    f32 sx = ax, sy = ay, sz = az;
    const f32 sl = std::sqrt(std::fmaf(az, az, std::fmaf(ax, ax, ay * ay)));
    if (sl != 0.0f) {
        const f32 r = 1.0f / sl;
        sz = az * r;
        sx = ax * r;
        sy = ay * r;
    }
    const f32 dot = std::fmaf(dz, sz, std::fmaf(sx, dx, dy * sy));
    const f32 qx0 = dx - dot * sx, qy0 = dy - dot * sy, qz0 = dz - dot * sz;
    f32 qx = qx0, qy = qy0, qz = qz0;
    const f32 ql = std::sqrt(std::fmaf(qz0, qz0, std::fmaf(qx0, qx0, qy0 * qy0)));
    if (ql != 0.0f) {
        const f32 r = 1.0f / ql;
        qz = qz0 * r;
        qx = qx0 * r;
        qy = qy0 * r;
    }
    const f32 qw = std::fmaf(nw, dot, dw);
    const Vec4 eye{px, py, pz, pw};
    engine::Mat4 look, inv;
    engine::mat_look_at(&look, eye, Vec4{px + qx, py + qy, pz + qz, pw + qw}, Vec4{0.0f, 1.0f, 0.0f, 0.0f}, 0.0f,
                        &inv);
    medusa_flash_fx_c11(inv);
    u8* st = g_0058db78;
    const f32 m8 = inv.m[8], m9 = inv.m[9], m10 = inv.m[10], m11 = inv.m[11];
    const f32 reach = f(st, 0x38);
    alignas(16) u8 d[0x40];
    f(d, 0x34) = f32(f(st, 0x34));
    f(d, 0) = px;
    f(d, 4) = py;
    f(d, 8) = pz;
    f(d, 0xc) = pw;
    f(d, 0x10) = -m8;
    f(d, 0x14) = -m9;
    f(d, 0x18) = -m10;
    f(d, 0x1c) = -m11;
    f(d, 0x20) = std::fmaf(reach * m8, 16.0f, px);
    f(d, 0x24) = std::fmaf(reach * m9, 16.0f, py);
    f(d, 0x28) = std::fmaf(reach * m10, 16.0f, pz);
    f(d, 0x2c) = std::fmaf(reach * m11, 16.0f, pw);
    const f32 far = (f32(f(row, 0x18)) + reach) * 16.0f;
    *reinterpret_cast<be<s16>*>(d + 0x3c) = s16(0);
    f(d, 0x38) = -1.0f;
    f(d, 0x30) = far * far;
    const f32 ahead = f32(f(row, 0x18)) * 8.0f;
    CollQuery2& q = coll_query2();
    q._00 = 0x880000u;
    q.mask = 0u;
    q.report = medusa_touch_report_c10;
    q.flags = 2u;
    q._20 = 0u;
    q.data = addr_of(d);
    q._10[1] = u32(w(p8(w(pl, 4)), 4));
    q._10[0] = 0u;
    q._10[2] = 0u;
    const Vec4 center{std::fmaf(ahead, -m8, px), std::fmaf(ahead, -m9, py), std::fmaf(ahead, -m10, pz),
                      std::fmaf(ahead, -m11, pw)};
    level_touch_bounds2(f32(f(row, 0x18)) * 8.0f, u32(g_006b9ce8), center);
    const s32 n = s16(u16(*reinterpret_cast<be<u16>*>(d + 0x3c)));
    if (n <= 0) return;
    for (s32 i = 0; i < n;) {
        u8* list = static_cast<u8*>(mem::g_mem.scratch.get());
        u8* obj = p8(w(list, u32(i) * 4));
        ++i;
        const Vec4 from{f32(f(d, 0)), f32(f(d, 4)), f32(f(d, 8)), f32(f(d, 0xc))};
        u8* om = world_matrix(p8(w(obj, 4)));
        const f32 tx = f32(f(om, 0x30)) + 0.0f, tw = f32(f(om, 0x3c)) + 0.0f, tz = f32(f(om, 0x38)) + 0.0f;
        const f32 ty0 = f(om, 0x34);
        const f32 h = engine::vcall<f32>(obj, 24);
        const Vec4 to{tx, std::fmaf(h, 8.0f, ty0), tz, tw};
        if (!medusa_line_hits_c10(from, to, u32(w(p8(w(pl, 4)), 4))))
            creature_stun2(f(row, 0x24), obj, p8(w(hero, 4)), 0, 0);   // (r5: not set by the PS3; 0 here)
        if (!(s16(u16(*reinterpret_cast<be<u16>*>(d + 0x3c))) > i)) break;
    }
}

}  // namespace gowc::game

namespace gowc::game {

// @gow2 0011be54  the Medusa head's beam, every frame it is held (no player: nothing). The magic is paid by the
// row's rate (+0x14) x the time step; the gaze effect is started when it is not live (0x11a3f8). The gaze leaves
// the player's current target's model matrix M (none: the identity). With a live effect, its look B: along minus
// M's z row straightened against the hero's node's x row (its part along minus that row taken out), turned a tenth
// toward the hero's locked target (the hit volumes' +0x48 object: its place, its height x 14.4 up) when there is
// one; the effect's local matrix is B's inverse look x M's inverse. Without one B is M. Every creature the touch
// about the point 8 x the reach (row +0) ahead along minus B's z row finds (0x11941c: within (reach + the state's
// +0x30) x 16, in the state's cone +0x2c) and that the eye sees (0x11882c) is stunned by the row's +0xc x the time
// step.
void medusa_head_beam_c11() {
    u8* pl = p8(u32(g_00577968));
    if (!pl) return;
    u8* hero = p8(w(pl, 4));
    u8* row = head_row();
    const f32 step = f32(g_0056bafc[2]) * f32(g_0056baf0);
    magic_spend2(pl, step * f32(f(row, 0x14)));
    u8* st = g_0058db78;
    if (!live_obj(w(st, 8))) medusa_gaze_fx_c11();
    engine::Mat4 m;
    if (player_slot14_target_c9()) {
        engine::instance_model_matrix(&m, ptr<engine::Instance>(player_slot14_target_c9()));
    } else {
        for (u32 k = 0; k < 16; ++k) m.m[k] = (k % 5 == 0) ? 1.0f : 0.0f;
    }
    engine::Mat4 b;
    if (u8* fx = live_obj(w(st, 8))) {
        u8* hv = p8(w(hero, 0x1c0));
        u8* tgt = live_obj_plain(w(hv, 0x48));
        const f32 zx = -f32(m.m[8]), zy = -f32(m.m[9]), zz = -f32(m.m[10]);
        const f32 px = m.m[12], py = m.m[13], pz = m.m[14], pw = m.m[15];
        const f32 mw = m.m[11];
        u8* hm = world_matrix(p8(w(hero, 4)));
        const f32 ay = -f32(f(hm, 4)), ax = -f32(f(hm, 0)), az = -f32(f(hm, 8));
        const f32 hw = f(hm, 0xc);
        f32 sx = ax, sy = ay, sz = az;
        const f32 sl = std::sqrt(std::fmaf(az, az, std::fmaf(ax, ax, ay * ay)));
        if (sl != 0.0f) {
            const f32 r = 1.0f / sl;
            sz = az * r;
            sx = ax * r;
            sy = ay * r;
        }
        const f32 dot = std::fmaf(sz, zz, std::fmaf(sx, zx, sy * zy));
        const f32 gw = std::fmaf(hw, dot, -mw);
        const f32 gy0 = zy - sy * dot, gx0 = zx - sx * dot, gz0 = zz - sz * dot;
        f32 gx = gx0, gy = gy0, gz = gz0;
        const f32 gl = std::sqrt(std::fmaf(gz0, gz0, std::fmaf(gx0, gx0, gy0 * gy0)));
        if (gl != 0.0f) {
            const f32 r = 1.0f / gl;
            gz = gz0 * r;
            gx = gx0 * r;
            gy = gy0 * r;
        }
        f32 dx = gx, dy = gy, dz = gz, dw = gw;
        if (tgt) {
            u8* tm = world_matrix(p8(w(tgt, 4)));
            const f32 tx = f(tm, 0x30), tz = f(tm, 0x38), ty = f(tm, 0x34), tw = f(tm, 0x3c);
            const f32 h = engine::vcall<f32>(tgt, 24);
            const f32 vy = std::fmaf(h, 14.4f, ty) - py, vx = (tx + 0.0f) - px, vz = (tz + 0.0f) - pz;
            f32 ux = vx, uy = vy, uz = vz;
            const f32 vl = std::sqrt(std::fmaf(vz, vz, std::fmaf(vx, vx, vy * vy)));
            if (vl != 0.0f) {
                const f32 r = 1.0f / vl;
                uz = vz * r;
                ux = vx * r;
                uy = vy * r;
            }
            const f32 ny = std::fmaf(uy, 0.1f, gy), nx = std::fmaf(ux, 0.1f, gx), nz = std::fmaf(uz, 0.1f, gz);
            dy = ny;
            dz = nz;
            dx = nx;
            const f32 nl = std::sqrt(std::fmaf(nz, nz, std::fmaf(nx, nx, ny * ny)));
            if (nl != 0.0f) {
                const f32 r = 1.0f / nl;
                dz = nz * r;
                dx = nx * r;
                dy = ny * r;
            }
            dw = std::fmaf((tw + 0.0f) - pw, 0.1f, gw);
        }
        engine::Mat4 look;
        engine::mat_look_at(&look, Vec4{px, py, pz, pw}, Vec4{dx + px, dy + py, dz + pz, dw + pw},
                            Vec4{0.0f, 1.0f, 0.0f, 0.0f}, 0.0f, &b);
        u8* fi = p8(w(fx, 0x10));
        engine::Mat4 mi, r;
        render::mat4_inverse_affine(&mi, &m);
        render::mat4_mul(&r, &b, &mi);
        for (u32 k = 0; k < 16; ++k) f(fi, 0x20 + k * 4) = f32(r.m[k]);
        engine::g_xform_stamp = u64(engine::g_xform_stamp) + 1;
        const bool own = s16(u16(*reinterpret_cast<be<u16>*>(fi + 0x60))) == -1;
        *reinterpret_cast<be<u64>*>(fi + 0x68) = own ? u64(engine::g_xform_stamp) : u64(0);
    } else {
        b = m;
    }
    const f32 reach = f(st, 0x30);
    const f32 b8 = b.m[8], b9 = b.m[9], b10 = b.m[10], b11 = b.m[11];
    const f32 b12 = b.m[12], b13 = b.m[13], b14 = b.m[14], b15 = b.m[15];
    alignas(16) u8 d[0x40];
    f(d, 0) = b12;
    f(d, 4) = b13;
    f(d, 8) = b14;
    f(d, 0xc) = b15;
    f(d, 0x34) = f32(f(st, 0x2c));
    f(d, 0x10) = -b8;
    f(d, 0x14) = -b9;
    f(d, 0x18) = -b10;
    f(d, 0x1c) = -b11;
    f(d, 0x20) = std::fmaf(reach * b8, 16.0f, b12);
    f(d, 0x24) = std::fmaf(reach * b9, 16.0f, b13);
    f(d, 0x28) = std::fmaf(reach * b10, 16.0f, b14);
    f(d, 0x2c) = std::fmaf(reach * b11, 16.0f, b15);
    const f32 far = (f32(f(row, 0)) + reach) * 16.0f;
    *reinterpret_cast<be<s16>*>(d + 0x3c) = s16(0);
    f(d, 0x38) = -1.0f;
    f(d, 0x30) = far * far;
    const f32 ahead = f32(f(row, 0)) * 8.0f;
    CollQuery2& q = coll_query2();
    q._00 = 0x880000u;
    q._20 = 0u;
    q.flags = 2u;
    q.report = medusa_touch_report_c10;
    q.data = addr_of(d);
    q._10[1] = u32(w(p8(w(pl, 4)), 4));
    q.mask = 0u;
    q._10[0] = 0u;
    q._10[2] = 0u;
    const Vec4 center{std::fmaf(ahead, -b8, b12), std::fmaf(ahead, -b9, b13), std::fmaf(ahead, -b10, b14),
                      std::fmaf(ahead, -b11, b15)};
    level_touch_bounds2(f32(f(row, 0)) * 8.0f, u32(g_006b9ce8), center);
    if (s16(u16(*reinterpret_cast<be<u16>*>(d + 0x3c))) <= 0) return;
    for (s32 i = 0;;) {
        u8* list = static_cast<u8*>(mem::g_mem.scratch.get());
        u8* obj = p8(w(list, u32(i) * 4));
        ++i;
        const Vec4 from{f32(f(d, 0)), f32(f(d, 4)), f32(f(d, 8)), f32(f(d, 0xc))};
        u8* om = world_matrix(p8(w(obj, 4)));
        const f32 tx = f32(f(om, 0x30)) + 0.0f, tw = f32(f(om, 0x3c)) + 0.0f, tz = f32(f(om, 0x38)) + 0.0f;
        const f32 ty0 = f(om, 0x34);
        const f32 h = engine::vcall<f32>(obj, 24);
        const Vec4 to{tx, std::fmaf(h, 8.0f, ty0), tz, tw};
        if (!medusa_line_hits_c10(from, to, u32(w(hero, 4))))
            creature_stun2(f32(g_0056bafc[2]) * f32(g_0056baf0) * f32(f(row, 0xc)), obj, p8(w(hero, 4)),
                           0, 0);   // (r5: not set by the PS3; 0 here)
        if (!(s16(u16(*reinterpret_cast<be<u16>*>(d + 0x3c))) > i)) break;
    }
}

}  // namespace gowc::game

namespace gowc::game {

// @gow2 00119738 @gow2 0011a680  (two identical copies) a Medusa script's state `st` made for creature `c` and record
// `rec`: +0 the record, +0x18 its time 0, +0x1e 0. In the level of the creature's node (class 1's slot 0x50; its
// world level +0x88 entered first when class 22 is elsewhere, and left after) the gaze effect (the record's +0x34)
// is made as a new effect handle (flag 1; its handle kept at +4, 0 when dead); the creature's node is taken off the
// top of that level's node stack (+0x2c, the count +0x6c) while it is made, and put back. Then class 1's slot 0x44;
// +0x14 the cosine of the record's half angle (+0x18 degrees), +0x1c the creature's joint named by the record's
// +0x38. A live effect is placed at that joint, its z row the joint's (record flag 1) or the creature's node's z
// row, its x row up x z and its y row z x x (both unnormalised; the PS3 orthonormalises a copy it never uses).
void medusa_state_init_c11(u8* st, u8* c, u8* rec) {
    engine::ObjClass* c1 = engine::obj_class_by_index(1);
    u8* node = p8(w(c, 4));
    u8* lvl = static_cast<u8*>(c1->vt->slot_50(c1, reinterpret_cast<engine::ObjHdr*>(node)));
    auto* model = ptr<engine::Model>(u32(w(node, 0xfc)));
    u8* world = p8(w(lvl, 0x88));
    w(st, 0x18) = 0u;
    w(st, 0) = addr_of(rec);
    engine::ObjClass* c22 = engine::class_by_type(22);
    bool entered = false;
    if (u32(c22->vt->slot_48(c22)) != addr_of(world)) {
        entered = true;
        engine::ObjClass* m = engine::obj_class_by_index(u16(*reinterpret_cast<be<u16>*>(world + 6)));
        m->vt->slot_40(m, reinterpret_cast<engine::ObjHdr*>(world + 4));
    }
    u8* l2 = static_cast<u8*>(c1->vt->slot_50(c1, reinterpret_cast<engine::ObjHdr*>(node)));
    {
        engine::ObjClass* m = engine::obj_class_by_index(u16(*reinterpret_cast<be<u16>*>(l2 + 6)));
        m->vt->slot_40(m, reinterpret_cast<engine::ObjHdr*>(l2 + 4));
    }
    u8* stack = l2 + 0x2c;
    bool popped = false;
    if (u32(w(stack, u32(s32(s8(stack[0x40]))) * 4)) == addr_of(node)) {
        stack[0x40] = u8(stack[0x40] - 1);
        popped = true;
    }
    const auto* def = static_cast<const engine::ObjDef*>(engine::find_hashed(w(rec, 0x34)));
    orb::FxHandle2* fx = fx_new();
    orb::fx_handle_construct_def2(fx, def, 1);
    const bool live = fx && s32(u32(fx->flags)) >= 0;
    w(st, 4) = live ? u32(fx->handle) : 0u;
    if (popped) {
        stack[0x40] = u8(stack[0x40] + 1);
        w(stack, u32(s32(s8(stack[0x40]))) * 4) = addr_of(node);
    }
    c1->vt->slot_44(c1);
    f(st, 0x14) = math::sin_cos(f32(f(rec, 0x18)) / 180.0f * 3.14159274f, 1);
    const s32 j = model_find_joint2(model, w(rec, 0x38));
    *reinterpret_cast<be<u16>*>(st + 0x1c) = u16(j);
    if (live) {
        if (u64(model->stamp) != u64(engine::g_xform_stamp)) engine::model_update(model, engine::g_xform_stamp);
        u8* jm = p8(u32(w(model, 0x54))) + s16(j) * 64;
        const f32 px = f(jm, 0x30), py = f(jm, 0x34), pz = f(jm, 0x38), pw = f(jm, 0x3c);
        u8* src;
        if (rec[0x14] & 1) {
            const s16 j2 = s16(u16(*reinterpret_cast<be<u16>*>(st + 0x1c)));
            if (u64(model->stamp) != u64(engine::g_xform_stamp)) engine::model_update(model, engine::g_xform_stamp);
            src = p8(u32(w(model, 0x54))) + j2 * 64;
        } else {
            src = world_matrix(p8(w(c, 4)));
        }
        engine::Mat4 t;
        const f32 dx = f(src, 0x20), dy = f(src, 0x24), dz = f(src, 0x28), dw = f(src, 0x2c);
        const f32 k = 0.0f;
        const f32 ay = std::fmaf(dx, k, -(dz * k)), az = dy * k - dx, ax = dz - dy * k;
        t.m[0] = ax;
        t.m[1] = ay;
        t.m[2] = az;
        t.m[3] = 0.0f;
        t.m[4] = std::fmaf(dy, az, -(dz * ay));
        t.m[5] = std::fmaf(dz, ax, -(dx * az));
        t.m[6] = std::fmaf(dx, ay, -(dy * ax));
        t.m[7] = 0.0f;
        t.m[8] = dx;
        t.m[9] = dy;
        t.m[10] = dz;
        t.m[11] = dw;
        t.m[12] = px;
        t.m[13] = py;
        t.m[14] = pz;
        t.m[15] = pw;
        engine::Mat4 unused;
        engine::mat4_orthonormalize(&unused, &t);   // (the PS3's result, never read)
        u8* fi = reinterpret_cast<u8*>(fx->instance.get());
        for (u32 i = 0; i < 16; ++i) f(fi, 0x20 + i * 4) = f32(t.m[i]);
        engine::g_xform_stamp = u64(engine::g_xform_stamp) + 1;
        const bool own = s16(u16(*reinterpret_cast<be<u16>*>(fi + 0x60))) == -1;
        *reinterpret_cast<be<u64>*>(fi + 0x68) = own ? u64(engine::g_xform_stamp) : u64(0);
    }
    *reinterpret_cast<be<u16>*>(st + 0x1e) = u16(0);
    if (entered) c22->vt->slot_44(c22);
}

}  // namespace gowc::game
