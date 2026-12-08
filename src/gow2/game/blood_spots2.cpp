// SuperMedo God of War Collection PC - decompiled GOW2: the blood spots' state (GOW1 src/gow1/game/blood_spots.cpp
// BloodSpots / blood_spots_construct 0xc018c; that file is shared, its g_blood is GOW2's 0x58b9c8). GOW2's state is
// 0x650 bytes: the spots are 0x38 bytes, and instead of six particle systems it keeps one instance (found by the hash
// at +0x3d0 of the 0x576790 block, in time group 1) and that instance's class-17 child. Its handle's end callback
// sits at +0x48 of the class-4 object (GOW1 +0x30).
//
// The handle's frame 0xd4f8c = the emitters' update 0xd4af4 + the spots' fall 0xd4004 (GOW1
// blood_emitters_update 0xc0708 / blood_spots_fall 0xc0b28). GOW2 runs both on the state instance's time rate
// (engine::obj_time_rate2) instead of the frame step, keeps the times as floats (seconds scaled like the rate),
// reads its tweaks from the GBL_Global block (+0x3a0), measures the fall as the distance plus (1 - |n.y|) times the
// nominal distance, and registers every landed spot as a blood pool (blood_pool_add2 0x11628, blood_pools2.cpp)
// before its burst of decal particles (the burst itself is GOW1's, line for line).
#include <cmath>

#include "gow1/engine/model.h"
#include <cstring>
#include "gow1/engine/object.h"
#include "gow1/engine/collision.h"
#include "gow1/engine/util_rng.h"
#include "gow1/core/trig.h"
#include "gow1/particle/particle_writer.h"
#include "gow1/mem/heap.h"
#include "gow2/engine/coll2.h"
#include "gow2/game/c4_handle2.h"

extern "C" {
// GOW2 globals (not named yet)
extern gowc::be<gowc::u32> g_00576790;   // the "GBL_Global" block: +0x3a0 the blood tweaks (BloodParams2)
extern gowc::be<gowc::u32> g_00577518;   // the object handle table (GOW1 0x53a6b4)
extern gowc::be<gowc::u32> g_006b9ce8;   // the default level (GOW1 0x563984)
extern gowc::be<gowc::u32> g_0057683c;   // offset of the flag word in a collision material record (GOW1 0x539c40)
// not decompiled yet (GOW2)
}

namespace gowc::engine {
f32 obj_time_rate2(ObjHdr* o, s32 group);   // 0x24be88 (src/gow2/engine/class3_track2.cpp)
}

namespace gowc::engine {
Instance* instance_from_hash2(u32 hash);                     // 0x24edd8 (src/gow2/engine/instance2.cpp)
void instance_set_time_group2(Instance* in, s16 group);      // 0x24c484
void instance_def_release2(Instance* in);                    // 0x24ea98 (instance_put2.cpp)
}

namespace gowc::game {

struct BloodGlobals;
extern BloodGlobals g_blood;   // blood_spots.cpp (GOW2 0x58b9c8): +0 the state
void blood_spots_kill();       // 0xbf640 blood_spots.cpp (shared)
void blood_spots_frame2();     // 0xd4f8c below
// 0x11628 (blood_pools2.cpp): a landed spot becomes a blood pool (or grows the one it lands in)
s32 blood_pool_add2(engine::Vec4 pos, f32 radius, f32 life, f32 reach, f32 fade, u32 flags, u16 kind, u16 key);

namespace {

struct BloodSpots2;
struct BloodSpotsVt2 {
    void (*dtor)(BloodSpots2* self);      // 0x00
    void (*destroy)(BloodSpots2* self);   // 0x04
};
extern const BloodSpotsVt2 g_blood_spots_vt2;

// an emitter (GOW1 BloodEmitter): follows an instance (by handle) or one of its joints and drops a spot every frame
struct BloodEmitter2 {
    engine::Vec4 dir;              // 0x00 spray direction (local unless world_dir)
    engine::Vec4 pos;              // 0x10 local position
    be<u32> handle;                // 0x20 the instance's object handle
    be<f32> time;                  // 0x24 left (counted down by the time rate)
    be<s16> joint;                 // 0x28 -1: the instance's own matrix
    u8 active;                     // 0x2a
    u8 world_dir;                  // 0x2b dir is already in world space
};
GOWC_SIZE(BloodEmitter2, 0x2c);

// a falling drop (GOW1 BloodSpot)
struct BloodSpot2 {
    engine::Vec4 vel;              // 0x00
    engine::Vec4 pos;              // 0x10
    engine::Vec4 start;            // 0x20 where it was dropped
    be<f32> time;                  // 0x30 left
    u8 active;                     // 0x34
    u8 _35[3];
};
GOWC_SIZE(BloodSpot2, 0x38);

struct BloodSpots2 {
    bep<const BloodSpotsVt2> vt;   // 0x000
    BloodEmitter2 emitters[16];    // 0x004 a ring starting at first_emitter
    BloodSpot2 spots[16];          // 0x2c4
    be<u32> instance;              // 0x644
    be<u32> child;                 // 0x648 the instance's class-17 child (0: none)
    u8 live_emitters;              // 0x64c
    u8 live_spots;                 // 0x64d
    u8 first_emitter;              // 0x64e
    u8 _64f;
};
GOWC_SIZE(BloodSpots2, 0x650);

// the blood tweaks in the GBL_Global block (+0x3a0; GOW1 g_blood_params 0x50e81c)
struct BloodParams2 {
    be<f32> offset;                // 0x00 decal lift along the normal
    be<f32> cone;                  // 0x04 degrees
    be<f32> impulse;               // 0x08
    be<f32> gravity;               // 0x0c
    be<f32> nominal_distance;      // 0x10
    be<f32> nominal_particles;     // 0x14
    be<f32> nominal_size;          // 0x18
    be<f32> fall_time;             // 0x1c
    be<f32> pool_size;             // 0x20 the blood pool's size (x10, x20)
    be<f32> clamp_spread_size;     // 0x24
    be<f32> clamp_part_size;       // 0x28
    be<s16> clamp_num_part;        // 0x2c
    u8 _2e[2];
    be<u32> instance_hash;         // 0x30 the blood particle instance's name hash
};
GOWC_SIZE(BloodParams2, 0x34);
BloodParams2& blood_params2() { return *ptr<BloodParams2>(u32(g_00576790) + 0x3a0); }

// one column of a row vector times a row-major 4x4 matrix (the PS3's fmadds chain)
inline f32 xform(const be<f32>* m, int c, const engine::Vec4& v) {
    return std::fmaf(f32(v.w), f32(m[12 + c]),
                     std::fmaf(f32(v.z), f32(m[8 + c]), std::fmaf(f32(v.x), f32(m[c]), f32(v.y) * f32(m[4 + c]))));
}
inline f32 len3(f32 x, f32 y, f32 z) { return std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y))); }

f32 state_rate(BloodSpots2* s) {
    return engine::obj_time_rate2(ptr<engine::ObjHdr>(u32(s->instance)), 0);
}

// @gow2 000d3ae8 @gow2 000d3b1c
void blood_spots_dtor2(BloodSpots2* s) {
    s->vt = &g_blood_spots_vt2;
    engine::instance_def_release2(ptr<engine::Instance>(u32(s->instance)));
}

// @gow2 000d3aa0
void blood_spots_destroy2(BloodSpots2* s) {
    s->vt = &g_blood_spots_vt2;
    engine::instance_def_release2(ptr<engine::Instance>(u32(s->instance)));
    mem::free_checked(s);
}

const BloodSpotsVt2 g_blood_spots_vt2 = {blood_spots_dtor2, blood_spots_destroy2};   // @gow2 00511f70

BloodSpots2* blood_state2() { return ptr<BloodSpots2>(u32(*reinterpret_cast<be<u32>*>(&g_blood))); }

// @gow2 000d3740  GOW1 blood_spot_drop 0xbf6a4: a spot into the first free slot (none free: nothing)
void blood_spot_drop2(BloodSpots2* s, engine::Vec4 pos, engine::Vec4 vel) {
    for (BloodSpot2& sp : s->spots) {
        if (sp.active) continue;
        if (!sp.active) {   // (the PS3 tests it again)
            sp.active = 1;
            s->live_spots = u8(s->live_spots + 1);
        }
        sp.vel = vel;
        sp.start = pos;
        sp.pos = pos;
        sp.time = f32(blood_params2().fall_time);
        return;
    }
}

// @gow2 000d4af4  GOW1 blood_emitters_update 0xc0708: every live emitter whose instance still exists drops a spot
// from its (joint's) world matrix; it ends when its time runs out or its instance is gone
void blood_emitters_update2(BloodSpots2* s) {
    u32 alive = 0;
    for (u32 i = 0; i < 16; ++i) {
        if (s->live_emitters <= alive) return;
        if (s->live_spots > 15) return;
        BloodEmitter2& e = s->emitters[(s->first_emitter + i) & 0xf];
        if (!e.active) continue;
        bool gone = true;
        const u32 handle = e.handle;
        // the object handle table: entries of {handle, instance, obj} after an 8-byte header
        const auto* entry = ptr<be<u32>>(u32(g_00577518) + 8 + (handle & 0x1ff) * 12);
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
                engine::instance_joint_matrix(reinterpret_cast<engine::Instance*>(in), s16(e.joint), &m);
            }
            f32 dx, dy, dz, dw;
            if (!e.world_dir) {
                dx = xform(m.m, 0, e.dir);
                dy = xform(m.m, 1, e.dir);
                dz = xform(m.m, 2, e.dir);
                dw = xform(m.m, 3, e.dir);
            } else {
                dx = e.dir.x;
                dy = e.dir.y;
                dz = e.dir.z;
                dw = e.dir.w;
            }
            if (const f32 l = len3(dx, dy, dz); l != 0.0f) {   // (w is left as it is)
                const f32 k = 1.0f / l;
                dz *= k;
                dx *= k;
                dy *= k;
            }
            engine::Vec4 pos, vel;
            pos.x = xform(m.m, 0, e.pos);
            pos.y = xform(m.m, 1, e.pos);
            pos.z = xform(m.m, 2, e.pos);
            pos.w = xform(m.m, 3, e.pos);
            const f32 impulse = *ptr<be<f32>>(u32(g_00576790) + 0x3a8);   // BloodParams2::impulse
            vel.x = impulse * dx * 16.0f;
            vel.y = impulse * dy * 16.0f;
            vel.w = impulse * dw * 16.0f;
            vel.z = impulse * dz * 16.0f;
            blood_spot_drop2(s, pos, vel);
            // (the PS3 adds the loop index to the ring start here)
            s->first_emitter = u8((i + s->first_emitter + 1) & 0xf);
            gone = false;
        }
        const f32 left = f32(e.time) - state_rate(s);
        if (left < 0.0f || gone) {
            s->live_emitters = u8(s->live_emitters - 1);
            e.active = 0;
        } else {
            ++alive;
            e.time = left;
        }
    }
}

// @gow2 000d4004  GOW1 blood_spots_fall 0xc0b28: every falling spot moves (gravity); when its path hits the level
// (collision category 0x80000000, mask 0x4d330042) on a material without flag 4 and the blood instance has its
// particle system, the spot becomes a blood pool and a burst of decal particles spread around the hit
void blood_spots_fall2(BloodSpots2* s) {
    BloodParams2& p = blood_params2();
    u32 alive = 0;
    for (u32 i = 0; i < 16; ++i) {
        if (s->live_spots <= alive) return;
        BloodSpot2& sp = s->spots[i];
        if (!sp.active) continue;
        const engine::Vec4 from = sp.pos;
        const f32 vx = sp.vel.x, vy = sp.vel.y, vz = sp.vel.z, vw = sp.vel.w;
        f32 rate = state_rate(s);
        sp.pos.w = std::fmaf(rate, vw, f32(sp.pos.w));
        sp.pos.x = std::fmaf(rate, vx, f32(sp.pos.x));
        sp.pos.y = std::fmaf(rate, vy, f32(sp.pos.y));
        sp.pos.z = std::fmaf(rate, vz, f32(sp.pos.z));
        const f32 fall = f32(p.gravity) * 16.0f;
        rate = state_rate(s);
        sp.vel.y = f32(sp.vel.y) - fall * rate;

        CollQuery2& q = coll_query2();
        q._00 = 0x80000000u;
        q.mask = 0x4d330042u;
        q.flags = 2;
        q.report = nullptr;
        q._10[0] = 0;
        q._10[1] = 0;
        q._10[2] = 0;
        q.data = 0;
        q._20 = 0;
        const engine::Vec4 to = sp.pos;

        engine::Obj* part = nullptr;
        if (level_hit_segment2(u32(g_006b9ce8), from, to) != 0) {
            const u32 flags = *ptr<be<u32>>(u32(coll_hit2().material) + u32(g_0057683c));
            if (!(flags & 4)) part = ptr<engine::Obj>(u32(blood_state2()->child));
        }
        bool hit = false;
        if (part) {
            hit = true;
            const CollHit2& h = coll_hit2();
            const f32 px = h.point.x, py = h.point.y, pz = h.point.z, pw = h.point.w;
            const f32 nx = h.normal.x, ny = h.normal.y, nz = h.normal.z;
            // the distance fallen (a drop of 16 or more counts as 16 * sqrt(dy / 16) in y), plus the nominal
            // distance times how far the surface is from level (1 - |n.y|)
            f32 dy = f32(sp.start.y) - py;
            if (dy >= 16.0f) dy = std::sqrt(dy * 0.0625f) * 16.0f;
            const f32 ex0 = f32(sp.start.x) - px, ez0 = f32(sp.start.z) - pz;
            const f32 nominal = f32(p.nominal_distance) * 16.0f;
            const f32 tilt = 1.0f - std::fabs(std::fmaf(nz, 0.0f, std::fmaf(nx, 0.0f, ny)));
            const f32 dist = std::fmaf(tilt, nominal, std::sqrt(std::fmaf(ez0, ez0, std::fmaf(ex0, ex0, dy * dy))));
            f32 ratio = dist / nominal;
            if (!(ratio < 1.0f)) ratio = 1.0f;
            f32 size = f32(p.clamp_part_size);
            if (ratio * f32(p.nominal_size) <= size) size = ratio * f32(p.nominal_size);
            const s32 clamp_num = s16(p.clamp_num_part);
            const f32 cone = math::sin_cos(f32(p.cone) / 360.0f * 6.28319f, 0);
            f32 spread = f32(p.clamp_spread_size) * 16.0f;
            if (dist * cone <= spread) spread = dist * cone;

            engine::Vec4 at;
            at.x = px;
            at.y = py;
            at.z = pz;
            at.w = pw;
            blood_pool_add2(at, spread, f32(p.pool_size) * 10.0f, spread, f32(p.pool_size) * 20.0f, 0x80000u, 2, 2);

            // d = the fall direction, u = d x n, w = n x u (each normalized unless zero)
            f32 dx = vx, dyv = vy, dz = vz;
            if (const f32 l = len3(dx, dyv, dz); l != 0.0f) {
                const f32 k = 1.0f / l;
                dz *= k;
                dx *= k;
                dyv *= k;
            }
            f32 ux = std::fmaf(dz, ny, -(dyv * nz)), uy = std::fmaf(dx, nz, -(dz * nx)),
                uz = std::fmaf(dyv, nx, -(dx * ny));
            if (const f32 l = len3(ux, uy, uz); l != 0.0f) {
                const f32 k = 1.0f / l;
                uz *= k;
                ux *= k;
                uy *= k;
            }
            f32 wx = std::fmaf(uy, nz, -(uz * ny)), wy = std::fmaf(uz, nx, -(ux * nz)),
                wz = std::fmaf(ux, ny, -(uy * nx));
            if (const f32 l = len3(wx, wy, wz); l != 0.0f) {
                const f32 k = 1.0f / l;
                wz *= k;
                wx *= k;
                wy *= k;
            }
            s32 count = s32(ratio * f32(p.nominal_particles));
            if (count > clamp_num) count = clamp_num;

            // the burst: GOW1's (blood_spots_fall), line for line
            particle::ParticleWriter wr;
            particle::writer_begin(&wr, reinterpret_cast<engine::C13Part*>(part), count);
            s32 n = wr.count;
            while (n != 0) {
                const u8* fmt = wr.format.get();
                *particle::writer_field(wr, fmt[0], 0xfc) = f32(wr.birth) + 0.0f;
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
                be<f32>* f1 = particle::writer_field(wr, fmt[1], 0xf0);
                f1[0] = ox;
                f1[2] = oz;
                f1[1] = oy;
                const f32 scale = std::fmaf(r4, 0.75f, 0.25f);
                const f32 zero_term = m12 * 0.0f;   // (the PS3 adds this to every component)
                // the decal's two edges: u and w turned by q
                const f32 ex = size * (std::fmaf(m02, uz, std::fmaf(m00, ux, m01 * uy)) + zero_term);
                const f32 ey = size * (std::fmaf(m12, uz, std::fmaf(m10, ux, m11 * uy)) + zero_term);
                const f32 ez = size * (std::fmaf(m22, uz, std::fmaf(m20, ux, m21 * uy)) + zero_term);
                be<f32>* f2 = particle::writer_field(wr, fmt[2], 0xf0);
                f2[2] = 0.0f;
                f2[0] = 0.0f;
                f2[1] = 0.0f;
                const f32 gx = std::fmaf(m02, wz, std::fmaf(m00, wx, m01 * wy));
                const f32 gy = std::fmaf(m12, wz, std::fmaf(m10, wx, m11 * wy));
                const f32 gz = std::fmaf(m22, wz, std::fmaf(m20, wx, m21 * wy));
                be<f32>* f4 = particle::writer_field(wr, fmt[4], 0xf0);
                f4[2] = scale * (c * ez);
                f4[0] = scale * (c * ex);
                f4[1] = scale * (c * ey);
                const f32 hx = size * (zero_term + gx), hy = size * (zero_term + gy), hz = size * (zero_term + gz);
                be<f32>* f5 = particle::writer_field(wr, fmt[5], 0xf0);
                f5[2] = scale * (c * hz);
                f5[0] = scale * (c * hx);
                f5[1] = scale * (c * hy);
                n = particle::writer_advance(wr);   // (memcpy: @lib gow2 0036ade0)
            }
        }
        const f32 left = f32(sp.time) - state_rate(s);
        if (left < 0.0f || hit) {
            s->live_spots = u8(s->live_spots - 1);
            sp.active = 0;
        } else {
            ++alive;
            sp.time = left;
        }
    }
}

}  // namespace

// @gow2 000d4f8c  the blood spots' frame (the class-4 handle's run callback; GOW1 blood_spots_update 0xc1620)
void blood_spots_frame2() {
    blood_emitters_update2(blood_state2());
    blood_spots_fall2(blood_state2());
}

// @gow2 000d3b50  (GOW1 blood_emitter_add) an emitter into the first free slot of the array (none free: nothing):
// the instance's handle, its joint (-1: the instance's own matrix), the spray direction (w 0) and local position
// (w 1); its time from the GBL_Global block's +0x3c0
void blood_emitter_add2(u32 handle, s16 joint, engine::Vec4 dir, engine::Vec4 pos, u8 world_dir) {
    BloodSpots2* s = blood_state2();
    for (BloodEmitter2& e : s->emitters) {
        if (e.active) continue;
        if (!e.active) {   // (the PS3 tests it again)
            e.active = 1;
            s->live_emitters = u8(s->live_emitters + 1);
        }
        e.dir.x = f32(dir.x);
        e.dir.y = f32(dir.y);
        e.dir.z = f32(dir.z);
        e.dir.w = 0.0f;
        e.pos.x = f32(pos.x);
        e.pos.y = f32(pos.y);
        e.pos.z = f32(pos.z);
        e.pos.w = 1.0f;
        e.handle = handle;
        e.joint = joint;
        e.time = *ptr<be<f32>>(u32(g_00576790) + 0x3c0);
        e.world_dir = world_dir;
        return;
    }
}

namespace {

// @gow2 000d3dec @gow2 000d38cc  GOW1 blood_spots_construct 0xc018c
void blood_spots_construct2(BloodSpots2* s) {
    s->vt = &g_blood_spots_vt2;
    engine::ObjHdr* h = c4_handle_create2(0x1000, reinterpret_cast<void*>(blood_spots_frame2));   // (name 0x4c27c0 empty)
    *reinterpret_cast<bep<void>*>(reinterpret_cast<u8*>(h) + 0x48) = reinterpret_cast<void*>(blood_spots_kill);
    const u32 block = g_00576790;
    engine::Instance* in = engine::instance_from_hash2(*ptr<be<u32>>(block + 0x3d0));
    s->instance = addr_of(in);
    engine::instance_set_time_group2(in, 1);
    const u32 w = addr_of(ptr<engine::Instance>(u32(s->instance))->children[engine::child_slot(0x11)].get());
    s->child = w ? w - 0x14 : 0;
    std::memset(s->emitters, 0, sizeof(s->emitters));
    std::memset(s->spots, 0, sizeof(s->spots));
    s->first_emitter = 0;
    s->live_spots = 0;
    s->live_emitters = 0;
    engine::ObjClass* m = engine::obj_class_of(h);
    m->vt->activate(m, h);
}

}  // namespace

// @gow2 000d3fc0  GOW1 systems_2bbcc's place: the blood spots' state made
void blood_spots_create2() {
    auto* s = static_cast<BloodSpots2*>(mem::alloc(sizeof(BloodSpots2)));
    blood_spots_construct2(s);
    *reinterpret_cast<be<u32>*>(&g_blood) = addr_of(s);
}

}  // namespace gowc::game
