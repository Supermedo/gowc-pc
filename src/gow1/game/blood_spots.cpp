// SuperMedo God of War Collection PC - decompiled GOW1: the "/GlobGame/BloodSpots" tweaks: the blood spray
// (0x50e81c) and the six particle systems it uses (names at 0x560974, reloaded when changed).
#include <cstring>

#include "gow1/vfs/variables.h"
#include "gow1/engine/object.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/mem/heap.h"
#include "gow1/game/c4_handle.h"
#include "gow1/engine/collision.h"
#include "gow1/engine/model.h"
#include "gow1/engine/util_rng.h"
#include "gow1/core/trig.h"
#include "gow1/particle/particle_writer.h"
#include "gow1/engine/coll_query.h"
#include <cmath>

namespace gowc::engine {
void c13_part_release(void* part);   // 0x1959dc c13_record.cpp
}

extern "C" {
extern gowc::u8 g_0052b760[0x4];
extern gowc::be<gowc::f32> g_0052b750;          // the frame's scaled step (1/60 s = 1)
extern gowc::be<gowc::u32> g_00563984;          // the default level
extern gowc::be<gowc::u32> g_00539c40;          // offset of the flag word in a collision material record
extern gowc::bep<void> g_0053a6b4;              // the object handle table (level_loader.cpp)
// not decompiled yet
}

namespace gowc::game {

namespace {

// a blood emitter: follows an instance (by handle) or one of its joints and drops a spot every frame
// while its time lasts
struct BloodEmitter {
    engine::Vec4 dir;                          // 0x00 local spray direction (w used: a full 4D transform)
    engine::Vec4 pos;                          // 0x10 local position
    be<u32> handle;                     // 0x20 the instance's object handle
    be<s16> joint;                      // 0x24 -1: the instance's own matrix
    be<u16> time;                       // 0x26 ms left
    u8 active;                          // 0x28
    u8 _29[3];
};
GOWC_SIZE(BloodEmitter, 0x2c);

// a falling drop of blood; where it lands a decal particle burst is made
struct BloodSpot {
    engine::Vec4 vel;                          // 0x00
    engine::Vec4 pos;                          // 0x10
    engine::Vec4 start;                        // 0x20 where it was dropped
    be<u16> time;                       // 0x30 ms left
    u8 active;                          // 0x32
    u8 kind;                            // 0x33 picks the particle system pair (light/dark)
};
GOWC_SIZE(BloodSpot, 0x34);

struct BloodSpots;
struct BloodSpotsVt;
extern const BloodSpotsVt g_blood_spots_vt;

struct BloodSpots {
    bep<const BloodSpotsVt> vt;         // 0x00
    BloodEmitter emitters[16];          // 0x04 a ring starting at `first_emitter`
    BloodSpot spots[16];                // 0x2c4
    bep<engine::ObjHdr> systems[6];     // 0x604
    bep<engine::Obj> parts[6];          // 0x61c first child of each system
    u8 live_emitters;                   // 0x634
    u8 live_spots;                      // 0x635
    u8 first_emitter;                   // 0x636
    u8 _637;
};
GOWC_SIZE(BloodSpots, 0x638);

struct BloodSpotsVt {
    void (*dtor)(BloodSpots* self);      // 0x00
    void (*destroy)(BloodSpots* self);   // 0x04 dtor + free
};

// @gow1 000bf8b8 @gow1 000bf8c4
void blood_spots_dtor(BloodSpots* s) { s->vt = &g_blood_spots_vt; }
// @gow1 000bf888
void blood_spots_destroy(BloodSpots* s) {
    s->vt = &g_blood_spots_vt;
    mem::free_checked(s);
}

const BloodSpotsVt g_blood_spots_vt = {blood_spots_dtor, blood_spots_destroy};   // @gow1 004d2968

}  // namespace

// the "/GlobGame/BloodSpots" tweaks
struct BloodParams {
    be<s16> fall_time;            // 0x00 "Fall Time" ms a spot falls
    u8 _02[2];
    be<f32> offset;               // 0x04 "Offset" decal lift along the normal
    be<f32> cone;                 // 0x08 "Cone" degrees
    be<f32> impulse;              // 0x0c "Impulse"
    be<f32> gravity;              // 0x10 "Gravity"
    be<f32> nominal_distance;     // 0x14 "Nominal Distance"
    be<f32> nominal_particles;    // 0x18 "Nominal Particles"
    be<f32> nominal_size;         // 0x1c "Nominal Size"
    be<s16> emit_time;            // 0x20 "Emit Time"
    u8 _22[2];
    be<f32> clamp_spread_size;    // 0x24 "Clamp Spread Size"
    be<f32> clamp_part_size;      // 0x28 "Clamp Part Size"
    be<s32> clamp_num_part;       // 0x2c "Clamp Num Part"
};
GOWC_SIZE(BloodParams, 0x30);
BloodParams g_blood_params = {1300, {}, 0.1f, 25.0f, 1.0f, 18.0f, 8.0f, 36.0f, 3.0f, 300, {}, 1.3f, 0.65f, 10};   // @gow1 0050e81c

struct BloodGlobals {
    bep<BloodSpots> state;        // 0x00 made by the first reload
    char names[6][0x18];          // 0x04 the particle systems: 1 light, 1 dark, 2 light, ...
};
GOWC_SIZE(BloodGlobals, 0x94);
BloodGlobals g_blood = {};   // @gow1 00560970 @gow2 0058b9c8

namespace {
bep<BloodSpots>& blood_state() { return g_blood.state; }
char* blood_name(u32 i) { return g_blood.names[i]; }


}  // namespace

// @gow1 0015be1c @gow1 0015bf38
void c4_handle_def_init(C4HandleDef* d, u16 a, u16 b, u16 c, u16 e, void* cb, const u32* xform, const void* src,
                        u32 src_size, u32 cap) {
    d->id = 4;
    d->_04 = 0;
    d->a = a;
    d->b = b;
    d->c = c;
    d->d = e;
    d->cb = cb;
    for (int i = 0; i < 4; ++i) d->xform[i] = xform ? xform[i] : 0;
    if (src && src_size) {
        void* buf = mem::alloc(src_size);
        d->buf_cap = cap;
        d->buf_size = src_size;
        d->buf = buf;
        std::memcpy(buf, src, src_size);
        return;
    }
    d->buf_cap = 0;
    d->buf = nullptr;
    d->buf_size = 0;
}

void blood_spots_update();   // 0xc1620
void blood_spots_kill();     // 0xbf640

// @gow1 000c018c @gow1 000c0000
void blood_spots_construct(BloodSpots* s) {
    s->vt = &g_blood_spots_vt;
    C4HandleDef def{};
    c4_handle_def_init(&def, 0x1000, 0, 0, 0, reinterpret_cast<void*>(blood_spots_update), nullptr, nullptr, 0, 0);
    engine::ObjClass* c4 = g_006cffd0[4];
    auto* o = c4->vt->create(c4, reinterpret_cast<const engine::ObjDef*>(&def));
    if (def.buf) mem::free_checked(def.buf.get());
    // +0x30: the handle's end callback
    *reinterpret_cast<bep<void>*>(reinterpret_cast<u8*>(o) + 0x30) = reinterpret_cast<void*>(blood_spots_kill);
    for (int i = 0; i < 6; ++i) {
        s->systems[i] = nullptr;
        s->parts[i] = nullptr;
    }
    std::memset(s->emitters, 0, sizeof(s->emitters));
    std::memset(s->spots, 0, sizeof(s->spots));
    s->live_emitters = 0;
    s->live_spots = 0;
    engine::ObjClass* m = g_006cffd0[engine::obj_class(u32(o->id))];
    m->vt->activate(m, o);
}

// @gow1 000bf788
void blood_spots_clear() {
    BloodSpots* s = blood_state();
    if (!s) return;
    for (int i = 0; i < 6; ++i) {
        if (s->parts[i]) engine::c13_part_release(s->parts[i].get());
    }
    std::memset(s->emitters, 0, sizeof(s->emitters));
    std::memset(s->spots, 0, sizeof(s->spots));
    s->live_spots = 0;
    s->live_emitters = 0;
}

// @gow1 000c0318  the six particle-system names: instantiate each and keep its first class-19 child
void blood_spots_reload(vfs::Var*) {
    if (!blood_state()) {
        auto* s = static_cast<BloodSpots*>(mem::alloc(sizeof(BloodSpots)));
        blood_spots_construct(s);
        blood_state() = s;
    }
    blood_spots_clear();
    for (u32 row = 0; row < 3; ++row) {
        for (u32 col = 0; col < 2; ++col) {
            const u32 i = row * 2 + col;
            const char* name = blood_name(i);
            if (!name[0]) continue;
            BloodSpots* s = blood_state();
            if (s->systems[i]) continue;
            engine::ObjHdr* o = nullptr;
            if (auto* def = static_cast<const engine::ObjDef*>(engine::find_named(name))) {
                engine::ObjClass* m = g_006cffd0[engine::obj_class(u32(def->id))];
                o = m->vt->create(m, def);
                m = g_006cffd0[engine::obj_class(u32(o->id))];
                m->vt->activate(m, o);
            }
            s = blood_state();
            s->systems[i] = o;
            if (!o) continue;
            engine::Obj* part = nullptr;
            const u32 slot = u32(g_00698648[0x4c / 4]);
            auto* inst = reinterpret_cast<engine::Instance*>(o);
            if (void* link = inst->children[slot].get()) part = engine::obj_from_link(link);
            s->parts[i] = part;
        }
    }
}

// @gow1 000bf8d0  (the names' first chars are cleared first)
void blood_spots_vars_init() {
    vfs::Var* v;
    vfs::make_dir("/GlobGame/BloodSpots");
    g_blood.names[5][0] = 0;
    g_blood.names[0][0] = 0;
    g_blood.names[1][0] = 0;
    g_blood.names[2][0] = 0;
    g_blood.names[3][0] = 0;
    g_blood.names[4][0] = 0;
    vfs::add_f32("/GlobGame/BloodSpots", "Offset", &g_blood_params.offset);
    vfs::add_f32("/GlobGame/BloodSpots", "Cone", &g_blood_params.cone);
    vfs::add_f32("/GlobGame/BloodSpots", "Impulse", &g_blood_params.impulse);
    vfs::add_f32("/GlobGame/BloodSpots", "Gravity", &g_blood_params.gravity);
    vfs::add_f32("/GlobGame/BloodSpots", "Nominal Distance", &g_blood_params.nominal_distance);
    vfs::add_f32("/GlobGame/BloodSpots", "Nominal Particles", &g_blood_params.nominal_particles);
    vfs::add_f32("/GlobGame/BloodSpots", "Nominal Size", &g_blood_params.nominal_size);
    vfs::add_s16("/GlobGame/BloodSpots", "Fall Time", &g_blood_params.fall_time);
    vfs::add_s16("/GlobGame/BloodSpots", "Emit Time", &g_blood_params.emit_time);
    vfs::add_f32("/GlobGame/BloodSpots", "Clamp Spread Size", &g_blood_params.clamp_spread_size);
    vfs::add_f32("/GlobGame/BloodSpots", "Clamp Part Size", &g_blood_params.clamp_part_size);
    vfs::add_s32("/GlobGame/BloodSpots", "Clamp Num Part", &g_blood_params.clamp_num_part);
    v = vfs::add_string("/GlobGame/BloodSpots", "Particle System 1 Light", g_blood.names[0], 0x18);
    vfs::set_handler(v, blood_spots_reload);
    v = vfs::add_string("/GlobGame/BloodSpots", "Particle System 1 Dark", g_blood.names[1], 0x18);
    vfs::set_handler(v, blood_spots_reload);
    v = vfs::add_string("/GlobGame/BloodSpots", "Particle System 2 Light", g_blood.names[2], 0x18);
    vfs::set_handler(v, blood_spots_reload);
    v = vfs::add_string("/GlobGame/BloodSpots", "Particle System 2 Dark", g_blood.names[3], 0x18);
    vfs::set_handler(v, blood_spots_reload);
    v = vfs::add_string("/GlobGame/BloodSpots", "Particle System 3 Light", g_blood.names[4], 0x18);
    vfs::set_handler(v, blood_spots_reload);
    v = vfs::add_string("/GlobGame/BloodSpots", "Particle System 3 Dark", g_blood.names[5], 0x18);
    vfs::set_handler(v, blood_spots_reload);
}

}  // namespace gowc::game

namespace gowc::game {

namespace {

using particle::ParticleWriter;
using particle::writer_field;

// one column of a row-vector times 4x4 row-major matrix product (the PS3's fmadds chain)
inline f32 xform(const be<f32>* m, int c, const engine::Vec4& v) {
    return std::fmaf(f32(v.w), f32(m[12 + c]),
                     std::fmaf(f32(v.z), f32(m[8 + c]), std::fmaf(f32(v.x), f32(m[c]), f32(v.y) * f32(m[4 + c]))));
}

inline f32 len3(f32 x, f32 y, f32 z) { return std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y))); }

}  // namespace

// @gow1 000bf640 @gow2 000d36dc  the class-4 handle's +0x30 callback: the blood spots go
void blood_spots_kill() {
    if (BloodSpots* s = blood_state()) s->vt->destroy(s);
    blood_state() = nullptr;
}

// @gow1 000bf6a4  a spot is dropped into the first free slot (none free: nothing)
void blood_spot_drop(BloodSpots* s, const engine::Vec4& pos, const engine::Vec4& vel) {
    for (BloodSpot& sp : s->spots) {
        if (sp.active) continue;
        sp.active = 1;
        s->live_spots = u8(s->live_spots + 1);
        sp.vel = vel;
        sp.start = pos;
        sp.pos = pos;
        sp.time = u16(s16(g_blood_params.fall_time));
        return;
    }
}

// @gow1 000c0708  every live emitter whose instance still exists drops a spot from its (joint's) world
// matrix; an emitter ends when its time runs out or its instance is gone
void blood_emitters_update(BloodSpots* s) {
    u32 alive = 0;
    for (u32 i = 0; i < 16; ++i) {
        if (s->live_emitters <= alive) return;
        if (s->live_spots > 15) return;
        BloodEmitter& e = s->emitters[(s->first_emitter + i) & 0xf];
        if (!e.active) continue;
        bool gone = true;
        const u32 handle = e.handle;
        // the object handle table: entries of {handle, instance, obj} after an 8-byte header
        const auto* entry = ptr<be<u32>>(addr_of(g_0053a6b4.get()) + 8 + (handle & 0x1ff) * 12);
        if (u32(entry[0]) == handle && u32(entry[1]) != 0) {
            auto* in = ptr<engine::Instance>(u32(entry[1]));
            engine::Mat4 m;
            if (s16(e.joint) == -1) {
                const engine::Mat4* src = &in->local;
                if (s16(in->joint) != -1) {
                    if (u64(in->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(in, engine::g_xform_stamp);
                    src = &in->world;
                }
                m = *src;
            } else {
                engine::instance_joint_matrix(in, s16(e.joint), &m);
            }
            const f32 impulse = g_blood_params.impulse;
            engine::Vec4 pos, dir;
            pos.x = xform(m.m, 0, e.pos);
            pos.y = xform(m.m, 1, e.pos);
            pos.z = xform(m.m, 2, e.pos);
            pos.w = xform(m.m, 3, e.pos);
            dir.x = xform(m.m, 0, e.dir) * impulse * 16.0f;
            dir.y = xform(m.m, 1, e.dir) * impulse * 16.0f;
            dir.z = xform(m.m, 2, e.dir) * impulse * 16.0f;
            dir.w = xform(m.m, 3, e.dir) * impulse * 16.0f;
            blood_spot_drop(s, pos, dir);
            // (the PS3 adds the loop index to the ring start here)
            s->first_emitter = u8((i + s->first_emitter + 1) & 0xf);
            gone = false;
        }
        const s32 left = s32(u16(e.time)) - s32(f32(g_0052b750) * 1000.0f);
        if (left < 0 || gone) {
            s->live_emitters = u8(s->live_emitters - 1);
            e.active = 0;
        } else {
            ++alive;
            e.time = u16(left);
        }
    }
}

// @gow1 000c0b28  every falling spot moves (gravity); when its path hits the level (collision category
// 0x80000000, mask 0x0d330042) on a material without flag 4 it ends in a burst of decal particles from its
// kind's light or dark system (material flag 8), spread around the hit along the surface
void blood_spots_fall(BloodSpots* s) {
    BloodParams& p = g_blood_params;
    u32 alive = 0;
    for (u32 i = 0; i < 16; ++i) {
        if (s->live_spots <= alive) return;
        BloodSpot& sp = s->spots[i];
        if (!sp.active) continue;
        const f32 dt = g_0052b750;
        const f32 vx = sp.vel.x, vy = sp.vel.y, vz = sp.vel.z;
        const engine::Vec4 from = sp.pos;
        sp.pos.w = std::fmaf(dt, f32(sp.vel.w), f32(sp.pos.w));
        sp.pos.x = std::fmaf(dt, vx, f32(sp.pos.x));
        sp.pos.y = std::fmaf(dt, vy, f32(sp.pos.y));
        sp.pos.z = std::fmaf(dt, vz, f32(sp.pos.z));
        sp.vel.y = f32(sp.vel.y) - f32(p.gravity) * 16.0f * f32(g_0052b750);

        engine::CollQuery& q = engine::g_coll_query;
        q._00 = 0x80000000u;
        q.mask = 0x0d330042u;
        q.flags = 2;
        q.report = nullptr;
        for (auto& w : q._10) w = 0;
        const engine::Vec4 to = sp.pos;

        bool hit = false;
        engine::Obj* part = nullptr;
        if (engine::level_hit_segment(ptr<engine::ObjClass>(u32(g_00563984)), from, to) != 0) {
            const engine::CollHit& h = engine::g_coll_hit;
            const u32 flags = *ptr<be<u32>>(u32(h.material) + u32(g_00539c40));
            if (!(flags & 4)) part = blood_state()->parts[sp.kind * 2 + ((flags >> 3) & 1)].get();
        }
        if (part) {
            hit = true;
            const engine::CollHit& h = engine::g_coll_hit;
            const f32 px = h.point.x, py = h.point.y, pz = h.point.z;
            const f32 nx = h.normal.x, ny = h.normal.y, nz = h.normal.z;
            // the distance fallen (a drop of 16 or more counts as 16 * sqrt(dy / 16) in y)
            f32 dy = f32(sp.start.y) - py;
            const f32 ex0 = f32(sp.start.x) - px, ez0 = f32(sp.start.z) - pz;
            f32 dist, ratio;
            if (dy >= 16.0f) {
                dy = std::sqrt(dy * 0.0625f) * 16.0f;
                dist = std::sqrt(std::fmaf(ez0, ez0, std::fmaf(ex0, ex0, dy * dy)));
                ratio = dist / (f32(p.nominal_distance) * 16.0f);
                if (ratio >= 1.0f) ratio = 1.0f;
            } else {
                dist = std::sqrt(std::fmaf(ez0, ez0, std::fmaf(ex0, ex0, dy * dy)));
                ratio = dist / (f32(p.nominal_distance) * 16.0f);
                if (!(ratio < 1.0f)) ratio = 1.0f;
            }
            f32 size = p.clamp_part_size;
            if (ratio * f32(p.nominal_size) <= size) size = ratio * f32(p.nominal_size);
            const s32 clamp_num = p.clamp_num_part;
            const f32 cone = math::sin_cos(f32(p.cone) / 360.0f * 6.28318f, 0);
            f32 spread = f32(p.clamp_spread_size) * 16.0f;
            if (dist * cone <= spread) spread = dist * cone;

            // d = the fall direction, u = n x d, w = u x n (each normalized unless zero)
            f32 dx = vx, dyv = vy, dz = vz;
            if (const f32 l = len3(dx, dyv, dz); l != 0.0f) {
                const f32 k = 1.0f / l;
                dz *= k;
                dx *= k;
                dyv *= k;
            }
            f32 ux = dz * ny - dyv * nz, uy = dx * nz - dz * nx, uz = dyv * nx - dx * ny;
            if (const f32 l = len3(ux, uy, uz); l != 0.0f) {
                const f32 k = 1.0f / l;
                uz *= k;
                ux *= k;
                uy *= k;
            }
            f32 wx = uy * nz - uz * ny, wy = uz * nx - ux * nz, wz = ux * ny - uy * nx;
            if (const f32 l = len3(wx, wy, wz); l != 0.0f) {
                const f32 k = 1.0f / l;
                wz *= k;
                wx *= k;
                wy *= k;
            }
            s32 count = s32(ratio * f32(p.nominal_particles));
            if (count > clamp_num) count = clamp_num;

            ParticleWriter wr;
            particle::writer_begin(&wr, reinterpret_cast<engine::C13Part*>(part), count);
            s32 n = wr.count;
            while (n != 0) {
                const u8* fmt = wr.format.get();
                *writer_field(wr, fmt[0], 0xfc) = f32(wr.birth) + 0.0f;
                const f32 r1 = engine::rng_next(&engine::g_rng);
                const f32 r2 = engine::rng_next(&engine::g_rng);
                const f32 a = (r2 - 0.5f) + (r2 - 0.5f);
                const f32 b = r1 - 0.5f;
                const f32 dn = std::fabs(std::fmaf(dz, nz, std::fmaf(dx, nx, dyv * ny)));
                const f32 c = std::fmaf(r1, 1.0f - dn, dn);   // more spread on a glancing hit
                const f32 offset = p.offset;
                // a random turn about the normal: q = (n sin(h), cos(h))
                const f32 half = std::fmaf(engine::rng_next(&engine::g_rng), 6.28f, -3.14f) * 0.5f;
                const f32 qw = math::sin_cos(half, 1);
                const f32 sh = math::sin_cos(half, 0);
                const f32 qz = sh * nz, qx = sh * nx, qy = sh * ny;
                const f32 r4 = engine::rng_next(&engine::g_rng);

                const f32 zz = qz * (qz + qz), xx = qx * (qx + qx), yy = qy * (qy + qy);
                const f32 wz2 = qw * (qz + qz), wx2 = qw * (qx + qx), wy2 = qw * (qy + qy);
                const f32 xy = qx * (qy + qy), yz = qy * (qz + qz), xz = qx * (qz + qz);
                const f32 m00 = 1.0f - (zz + yy), m11 = 1.0f - (zz + xx), m22 = 1.0f - (yy + xx);
                const f32 m01 = xy - wz2, m10 = wz2 + xy, m12 = yz - wx2, m21 = yz + wx2;
                const f32 m02 = xz + wy2, m20 = xz - wy2;

                // the particle's position: the hit, spread along u and w, lifted along the normal
                const f32 ox = std::fmaf(offset * nx, 16.0f,
                                         std::fmaf(spread, (b * wx) + (b * wx), std::fmaf(c, spread * (a * ux), px)));
                const f32 oy = std::fmaf(offset * ny, 16.0f,
                                         std::fmaf(spread, (b * wy) + (b * wy), std::fmaf(c, spread * (a * uy), py)));
                const f32 oz = std::fmaf(offset * nz, 16.0f,
                                         std::fmaf(spread, (b * wz) + (b * wz), std::fmaf(c, spread * (a * uz), pz)));
                be<f32>* f1 = writer_field(wr, fmt[1], 0xf0);
                f1[0] = ox;
                f1[2] = oz;
                f1[1] = oy;
                const f32 scale = std::fmaf(r4, 0.75f, 0.25f);
                const f32 zero_term = m12 * 0.0f;   // (the PS3 adds this to every component)
                // the decal's two edges: u and w turned by q
                const f32 ex = size * (std::fmaf(m02, uz, std::fmaf(m00, ux, m01 * uy)) + zero_term);
                const f32 ey = size * (std::fmaf(m12, uz, std::fmaf(m10, ux, m11 * uy)) + zero_term);
                const f32 ez = size * (std::fmaf(m22, uz, std::fmaf(m20, ux, m21 * uy)) + zero_term);
                be<f32>* f2 = writer_field(wr, fmt[2], 0xf0);
                f2[2] = 0.0f;
                f2[0] = 0.0f;
                f2[1] = 0.0f;
                const f32 gx = std::fmaf(m02, wz, std::fmaf(m00, wx, m01 * wy));
                const f32 gy = std::fmaf(m12, wz, std::fmaf(m10, wx, m11 * wy));
                const f32 gz = std::fmaf(m22, wz, std::fmaf(m20, wx, m21 * wy));
                be<f32>* f4 = writer_field(wr, fmt[4], 0xf0);
                f4[2] = scale * (c * ez);
                f4[0] = scale * (c * ex);
                f4[1] = scale * (c * ey);
                const f32 hx = size * (zero_term + gx), hy = size * (zero_term + gy), hz = size * (zero_term + gz);
                be<f32>* f5 = writer_field(wr, fmt[5], 0xf0);
                f5[2] = scale * (c * hz);
                f5[0] = scale * (c * hx);
                f5[1] = scale * (c * hy);

                n = s32(wr.count) - 1;
                wr.stream[0] = u32(wr.stream[0]) + u32(wr.stream[3]) * 16;
                wr.stream[1] = u32(wr.stream[1]) + u32(wr.stride1) * 16;
                wr.count = n;
                if (n == 0) {
                    if (s32(wr.copy_qwords) != 0)   // @lib gow1 0031c028 memcpy
                        std::memcpy(ptr<void>(u32(wr.copy_dst)), ptr<void>(u32(wr.copy_src)), u32(wr.copy_qwords) * 16);
                    if (s32(wr.remaining) != 0) particle::writer_next_batch(&wr);
                    n = wr.count;
                }
            }
        }
        const s32 left = s32(u16(sp.time)) - s32(f32(g_0052b750) * 1000.0f);
        if (left < 0 || hit) {
            s->live_spots = u8(s->live_spots - 1);
            sp.active = 0;
        } else {
            ++alive;
            sp.time = u16(left);
        }
    }
}

// @gow1 000c1620  the blood spots' frame (the class-4 handle's run callback)
void blood_spots_update() {
    blood_emitters_update(blood_state());
    blood_spots_fall(blood_state());
}

// (for blood_spots_b.cpp 0xc0544: the state word and its constructor, BloodSpots being file-local)
bep<void>& blood_state_word() { return *reinterpret_cast<bep<void>*>(&g_blood.state); }
void blood_spots_construct_ext(void* s) { blood_spots_construct(static_cast<BloodSpots*>(s)); }

}  // namespace gowc::game
