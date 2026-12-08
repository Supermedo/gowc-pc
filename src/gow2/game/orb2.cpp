// SuperMedo God of War Collection PC - decompiled GOW2: the orbs (0xc3a90-0xc5c04; GOW1: src/gow1/orb/health_orb.cpp).
// An orb emitter (a named "ORBE_" object) is asked for orbs when a creature dies, a breakable breaks or a chest opens:
// it rolls how many of each of its four orb templates to give (only health orbs when the player is under its health
// threshold, only magic ones under its magic threshold), deals them out in a ring from its emitter joint to around its
// target joint, and each orb (a kind-1 game handle owning a particle-only instance) flies to its spot, bobs there and,
// when the player comes within its attract radius, flies into one of his joints and pays its points.
// What GOW2 changed (beyond the layouts):
// - the emitter and the orb templates are named objects with self-relative strings and templates (+0 x4 the orb
//   templates, +0x10 emitter joint, +0x18 target joint, +0x28 the player joint the orbs fly into);
// - a chance is packed into 4 bytes (a half-float probability, signed byte min and max), and the type picker scales
//   one random number instead of drawing below the total;
// - four orb types (0 health, 1 magic, 2 red, 3 rage) and the points scaled by GBL_Global's hero-level and difficulty
//   rows; the target is the player's kind-0 object handle (gone or dead: the orb just goes), a joint of his model and
//   two offsets along it; the flight and life randomization amounts come from the template;
// - the orbs' particles are placed in their system's space (its world matrix's inverse, kept at +0xdc), and an
//   emitter whose system holds over 500 particles emits less (down to 1% at 2000);
// - the handles come from the "odbOrb" dyna pool of the level's heap; the count of live orbs is the word after its
//   descriptor (0x5786ac); the object handle is kind 5.
// Emitter (ORBE_) fields: +0x14 emitter radius, +0x1c / +0x20 the target point along the target joint's Y / Z (x16),
// +0x24 target radius, +0x2c / +0x30 the player-joint offsets (along its Y / Z, x16), +0x34..+0x40 the normal chances,
// +0x44 health threshold, +0x48 its health chance, +0x4c magic threshold, +0x50 its magic chance.
// Orb template fields: +0 bob turns per second, +4 bob amplitude, +8 bob height (x16), +0xc life, +0x10 its spread,
// +0x14 flight time, +0x18 its spread, +0x1c attract flight time, +0x20 attract radius (x16), +0x24 points, +0x28 gravity
// (x16), +0x2c pickup sound name, +0x30 instance name, +0x34 type byte.
#include <bit>
#include <cmath>

#include "engine/game/obj_handles.h"
#include "gow1/core/trig.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/instance.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/model.h"
#include "gow1/engine/name_hash.h"
#include "gow1/engine/object.h"
#include "gow1/engine/util_rng.h"
#include "gow1/mem/heap.h"
#include "gow1/particle/particle_writer.h"
#include "gow1/render/view.h"
#include "gow2/engine/dyna_desc.h"
#include "gow2/game/effect_handle2.h"
#include "sdk/libc.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577518;   // the object handle table (12-byte entries from +8: handle, instance, object)
extern gowc::u8 g_00578698[];             // the "odbOrb" dyna descriptor (unit_inits.cpp); +0x14 the orbs alive
extern gowc::be<gowc::u32> g_00577968;   // the player
extern gowc::u8 g_005775b8[];             // the hero state (+0x60 magic, +0x87 magic level)
extern gowc::be<gowc::u32> g_00576758;   // set: the orbs do not age (unless fading)
extern gowc::be<gowc::f32> g_0056baec;   // the frame's step in seconds
extern gowc::be<gowc::u32> g_00576790;   // the "GBL_Global" block (+0xc0 / +0xc4 tables, self-relative << 12; +0xc8)
extern gowc::be<gowc::u32> g_00576730;   // a tweak block (+4: the hero level row)
extern gowc::be<gowc::u16> g_005434a0;   // the difficulty
extern gowc::be<gowc::u32> g_00576780;   // set: red orbs scaled by GBL_Global +0xc8
extern gowc::be<gowc::u32> g_00578694;   // the effect handle sets by level (a skip map)
extern gowc::be<gowc::f32> g_0056baf0;   // the frame step (60ths)
extern gowc::be<gowc::f32> g_0056bafc[];   // the time-scale groups' rates
}

namespace gowc::engine {
Instance* instance_from_name2(const char* name);                // 0x24ee58 (instance2.cpp)
void instance_set_time_group2(Instance* in, s16 group);          // 0x24c484
void instance_def_release2(Instance* in);                        // 0x24ea98
f32 obj_time_rate2(ObjHdr* o, s32 group);                        // 0x24be88 (class3_track2.cpp)
void c26_obj_play2(void* emitter, u32 sound);                    // 0x2a3f68 (c26_server2.cpp)
bool part_update_world2(C13Part* p, u64 stamp);                  // 0x28d048 (c13_frame2.cpp)
void c13_part_release2(C13Part* o);                              // 0x28bfec (c13_frame2.cpp)
}  // namespace gowc::engine
namespace gowc::game {
s32 model_find_joint2(engine::Model* m, u32 hash);               // 0x256c6c (creature2.cpp)
u8* level_perm_or_innermost2();                                  // 0x40cbc (level_system.cpp)
void handle_release2(u32 t, u32 handle);                         // 0x7240c (creature2.cpp)
void hero_orbs_gain2(u8* p, f32 health, f32 magic, f32 rage, f32 red);   // 0x9002c (hero_stats2.cpp)
}  // namespace gowc::game

namespace gowc::orb {

void orb_emitter_spawn2(u8* em, u8* from, engine::Vec4 at, engine::Vec4 to, u32 no_weapon);

namespace {
using engine::Instance;
using engine::Mat4;
using engine::Vec4;

template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
be<f32>& f(void* base, u32 off) { return at<be<f32>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }

// a self-relative pointer (0: none; the sum wraps at 32 bits)
u8* rel(u8* at_) {
    const u32 o = w(at_, 0);
    return o ? p8(addr_of(at_) + o) : nullptr;
}
// GBL_Global's table at +off (its word: the self-relative offset << 12; 0: address 0, as on the PS3)
u8* gbl_table(u32 off) {
    u8* field = p8(u32(g_00576790) + off);
    const s32 o = s32(u32(w(field, 0)));
    return o ? field + (o >> 12) : nullptr;
}
// the half-float the chances keep their probability in
f32 half(u16 h) {
    const u32 bits = (u32(h & 0x8000) << 16) | (u32(h & 0x7fff) << 13);
    return std::bit_cast<f32>(bits) / std::bit_cast<f32>(0x07800000u);
}

// an orb (0x88 bytes from the "odbOrb" dyna pool, vtable 0x511eb0)
struct OrbHandle2 : GameHandle {
    Vec4 pos;                     // 0x0c
    Vec4 shown;                   // 0x1c last frame's drawn position (with the bob)
    Vec4 dest;                    // 0x2c where it flies to
    Vec4 start;                   // 0x3c where the flight started
    be<u32> target;               // 0x4c the player's object handle (kind 0; gone: the orb goes)
    be<s32> joint;                // 0x50 the player joint it flies into (-1: his instance)
    be<f32> up;                   // 0x54 ... that far along the joint's Y (x16)
    be<f32> ahead;                // 0x58 ... and along its Z (x16)
    be<f32> phase;                // 0x5c of the bob (radians)
    be<f32> flight_time;          // 0x60
    be<f32> flight_t;             // 0x64
    be<f32> life;                 // 0x68
    be<f32> age;                  // 0x6c
    bep<Instance> instance;       // 0x70
    be<f32> alpha;                // 0x74 scales its emitters' rates
    be<f32> emit_carry[3];        // 0x78 the fractions of a particle its first three emitters owe
    bep<u8> tmpl;                 // 0x84
};
GOWC_SIZE(OrbHandle2, 0x88);

enum : u32 {
    kOrbFlying = 0x1,
    kOrbWaiting = 0x2,
    kOrbAttracted = 0x4,
    kOrbDone = 0x8,
    kOrbDead = 0x80000000,
};

be<u32>& orb_count() { return w(g_00578698, 0x14); }   // 0x5786ac
u32 handle_table() { return u32(g_00577518); }
u8* handle_entry(u32 h) { return p8(handle_table() + 8 + (h & 0x1ff) * 12); }

// the first link of an instance's class-25 children (the particle emitters at link - 0x1c)
u32 emitter_link(Instance* in) { return w(in, 0xb8 + engine::child_slot(25) * 4); }
u8* emitter_of(u32 link) { return link == 0x14 ? nullptr : p8(link - 0x1c); }   // (the PS3 tests against 0x14)
u32 emitter_type(u8* e) { return (u32(w(e, 8)) >> 16) & 0xfff; }

// a node's world matrix (its local one when it hangs on nothing)
const Mat4* node_matrix(Instance* in) {
    auto* n = reinterpret_cast<engine::WorldNode*>(in);
    if (s16(n->joint) == engine::kJointNone) return &n->local;
    if (u64(n->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(n, engine::g_xform_stamp);
    return &n->world;
}
// a model joint's world matrix (the kept one when it is current)
Mat4 joint_world(engine::Model* md, s32 joint) {
    Mat4 m;
    if (u64(md->stamp) == u64(engine::g_xform_stamp)) m = md->world_joints.get()[joint];
    else engine::model_joint_world(&m, md, joint);
    return m;
}
f32 M(const Mat4& m, u32 row, u32 col) { return m.m[row * 4 + col]; }

void orb_dtor2(GameHandle* g);
void orb_destroy2(GameHandle* g);
// @gow2 003a6644 (tagged in health_orb.cpp)  the orbs' handle set list
s32 orb_kind2(GameHandle*) { return 1; }
void orb_update2(GameHandle* g);
void orb_stop2(GameHandle* g);

const GameHandleVt k_orb_vt2 = {orb_dtor2, orb_destroy2, orb_kind2, orb_update2, orb_stop2};   // 0x511eb0

// the base's part of the destructors (GOW2 0x3a5f80): the handle let go while it still names this object
void base_release(GameHandle* h) {
    const u32 hd = h->handle;
    u8* ent = handle_entry(hd);
    if (u32(w(ent, 0)) == hd && u32(w(ent, 8)) != 0) game::handle_release2(handle_table(), hd);
}

// @gow2 000c3e80  back to the "odbOrb" pool of the heap it came from
void orb_free2(void* h) {
    if (mem::Pool* pool = engine::dyna_pool_find(g_00578698, mem::heap_of(addr_of(h)))) mem::pool_free(pool, h);
}

// @gow2 000c4758 @gow2 000c3ee0  one orb fewer, the handle let go
void orb_dtor2(GameHandle* g) {
    orb_count() = u32(orb_count()) - 1;
    base_release(g);
}

// @gow2 000c46a8  ... and freed
void orb_destroy2(GameHandle* g) {
    orb_dtor2(g);
    orb_free2(g);
}

// @gow2 000c3fc4  (GOW1 orb_stop 0xaf790) the particle systems of its emitters let go of their particles
void orb_stop2(GameHandle* g) {
    auto* h = static_cast<OrbHandle2*>(g);
    for (u32 link = emitter_link(h->instance.get()); link; link = w(p8(link), 0)) {
        u8* e = emitter_of(link);
        if (emitter_type(e) > 10) continue;
        auto* sys = ptr<engine::C13Part>(u32(w(e, 0xa0)));
        if (s32(u32(w(sys, 0x160))) > 0) engine::c13_part_release2(sys);
    }
}

// @gow2 000c3c30  (GOW1 orb_pick_weighted 0xafc6c) an index picked with the weights given: one random number times
// their total (the last when they run out or n < 1)
s32 orb_pick_weighted2(be<s16>* weights, s32 n) {
    if (n < 1) {
        engine::rng_next(&engine::g_rng);
        return n - 1;
    }
    s32 total = 0;
    for (s32 i = 0; i < n; ++i) total += s16(weights[i]);
    const f32 r = engine::rng_next(&engine::g_rng);
    s32 left = s32(r * f32(total));
    for (s32 i = 0; i < n; ++i) {
        const s32 wt = s16(weights[i]);
        if (wt > left) return i;
        left -= wt;
    }
    return n - 1;
}

// @gow2 000c3d3c  (GOW1 orb_roll_count 0xafbe8) a packed chance: with its probability min..max orbs, else none
s32 orb_roll_count2(const u8* chance) {
    const s32 lo = s8(chance[2]);
    const s32 hi = s8(chance[3]);
    const f32 r = engine::rng_next(&engine::g_rng);
    const f32 prob = half(u16((u32(chance[0]) << 8) | chance[1]));
    if (!(prob > r)) return 0;
    const f32 r2 = engine::rng_next(&engine::g_rng);
    return s32(std::fma(r2, f32(hi + 1 - lo), f32(lo)));
}

// @gow2 000c3f78  an orb from the "odbOrb" pool of the level's heap (+0x9c; no pool: null)
OrbHandle2* orb_alloc2(u8* level) {
    mem::Pool* pool = engine::dyna_pool_find(g_00578698, ptr<mem::Heap>(u32(w(level, 0x9c))));
    return pool ? static_cast<OrbHandle2*>(mem::pool_alloc(pool)) : nullptr;
}

// @gow2 000c3a90  (GOW1 orb_add_points 0xaf678) the points of the orb, times its type's factors in the hero level's
// row (GBL table +0xc0, 0x24 a row) and the difficulty's row (+0xc4, 0x38 a row), added to its type's sum; red orbs
// also times GBL +0xc8 while 0x576780 is set
void orb_add_points2(OrbHandle2* h, be<f32>* health, be<f32>* magic, be<f32>* rage, be<f32>* red) {
    u8* lv = gbl_table(0xc0) + u32(w(p8(u32(g_00576730)), 4)) * 0x24;
    u8* df = gbl_table(0xc4) + s32(s16(u16(g_005434a0))) * 0x38;
    u8* t = h->tmpl.get();
    const f32 pts = f(t, 0x24);
    switch (t[0x34]) {
    case 0: *health = std::fma(pts * f(lv, 0x8), f(df, 0xc), f32(*health)); break;
    case 1: *magic = std::fma(pts * f(lv, 0xc), f(df, 0x10), f32(*magic)); break;
    case 3: *rage = std::fma(pts * f(lv, 0x10), f(df, 0x14), f32(*rage)); break;
    case 2: {
        f32 k = f(lv, 0x14) * f(df, 0x18);
        if (u32(g_00576780)) k = k * f(p8(u32(g_00576790)), 0xc8);
        *red = std::fma(k, pts, f32(*red));
        break;
    }
    default: break;
    }
}

// @gow2 000c47f0  (GOW1 orb_trail 0xb0d04) each particle emitter of the orb (the first three keep the fraction they
// owe; a fourth would write over the template pointer, as on the PS3) emits rate x alpha x dt particles (fewer when its
// system holds over 500), spread evenly from `from` to `to` (the start taken into the system's space, the steps not),
// each at a random point of a ball around its place, at rest
void orb_trail2(OrbHandle2* h, Vec4 to, Vec4 from) {
    const f32 dt = engine::obj_time_rate2(reinterpret_cast<engine::ObjHdr*>(h->instance.get()), 0);
    u32 i = 0;
    for (u32 link = emitter_link(h->instance.get()); link; link = w(p8(link), 0)) {
        u8* e = emitter_of(link);
        if (emitter_type(e) > 10) continue;
        u8* sys = p8(w(e, 0xa0));
        be<f32>& acc = f(h, 0x78 + i * 4);
        f32 rate;
        const s32 live = s32(u32(w(sys, 0x160)));
        if (live <= 500) {
            rate = f(p8(w(e, 0x98)), 0x20);
        } else {
            f32 k = f32(2000 - live) / 1500.0f;
            if (k > 0.01f) {
                if (!(k < 1.0f)) k = 1.0f;
            } else {
                k = 0.01f;
            }
            rate = k * f(p8(w(e, 0x98)), 0x20);
        }
        ++i;
        const f32 want = std::fma(dt, rate * f32(h->alpha), f32(acc));
        const s32 n = s32(want);
        const f32 nf = f32(n);
        acc = want - nf;
        if (n <= 0) continue;
        const f32 sz = (f32(to.z) - f32(from.z)) / nf, sx = (f32(to.x) - f32(from.x)) / nf;
        const f32 sw = (f32(to.w) - f32(from.w)) / nf, sy = (f32(to.y) - f32(from.y)) / nf;
        const f32 px = f32(from.x) + sx, pz = f32(from.z) + sz, pw = f32(from.w) + sw, py = f32(from.y) + sy;
        auto* part = reinterpret_cast<engine::C13Part*>(sys);
        u64 stamp = at<be<u64>>(sys, 0x68);
        if (stamp != u64(engine::g_xform_stamp)) {
            engine::part_update_world2(part, engine::g_xform_stamp);
            stamp = at<be<u64>>(sys, 0x68);
        }
        if (u64(at<be<u64>>(sys, 0x140)) < stamp) {   // the inverse of its world matrix, kept at +0xdc
            at<be<u64>>(sys, 0x140) = stamp;
            Mat4 inv;
            render::mat4_inverse_affine(&inv, &at<Mat4>(sys, 0x70));
            for (u32 k = 0; k < 16; ++k) f(sys, 0xdc + k * 4) = inv.m[k];
        }
        auto R = [sys](u32 row, u32 col) { return f32(f(sys, 0xdc + row * 0x10 + col * 4)); };
        f32 lx = std::fma(pw, R(3, 0), std::fma(pz, R(2, 0), std::fma(px, R(0, 0), py * R(1, 0))));
        f32 ly = std::fma(pw, R(3, 1), std::fma(pz, R(2, 1), std::fma(px, R(0, 1), py * R(1, 1))));
        f32 lz = std::fma(pw, R(3, 2), std::fma(pz, R(2, 2), std::fma(px, R(0, 2), py * R(1, 2))));
        constexpr f32 kRand = 9.31322574615479e-10f;   // 2^-30
        particle::ParticleWriter wr;
        particle::writer_begin(&wr, part, n);
        s32 left = wr.count;
        while (left != 0) {
            const f32 turn = f32(sdk::rand()) * kRand * f(p8(w(e, 0x98)), 0x38);
            f32 u = f32(sdk::rand()) * kRand;
            u = u + u;
            const f32 polar = math::acos_poly(u - 1.0f);
            const f32 rad = render::cube_root(f32(sdk::rand()) * kRand);
            const f32 cp = math::sin_cos(polar, 1);
            const f32 sp = math::sin_cos(polar, 0);
            const f32 rc = rad * math::sin_cos(turn, 1);
            const f32 rs = rad * math::sin_cos(turn, 0);
            const u8* fmt = wr.format.get();
            *particle::writer_field(wr, fmt[0], 0xfc) = f32(wr.birth) + 0.0f;
            be<f32>* p = particle::writer_field(wr, fmt[1], 0xf0);
            p[2] = std::fma(sp, rs, lz);
            p[0] = std::fma(sp, rc, lx);
            p[1] = std::fma(rad, cp, ly);
            be<f32>* v = particle::writer_field(wr, fmt[2], 0xf0);
            v[2] = 0.0f;
            v[0] = 0.0f;
            v[1] = 0.0f;
            left = particle::writer_advance(wr);
            ly = ly + sy;
            lz = lz + sz;
            lx = lx + sx;
        }
    }
}

// whether the orb's target (the player's object) is gone: no live handle, no object, no health, or what his control
// holds has none; else `tgt` is it
bool target_gone(OrbHandle2* h, u8*& tgt) {
    tgt = nullptr;
    const u32 t = h->target;
    if (t & 0xe0000000) return true;
    u8* ent = handle_entry(t);
    if (u32(w(ent, 0)) != t) return true;
    tgt = p8(w(ent, 8));
    if (!tgt) return true;
    if (f32(f(tgt, 0x170)) <= 0.0f) return true;
    if (u8* c = p8(w(tgt, 0x1c0))) {
        if (u32(w(c, 0xb0)) && f32(f(p8(w(c, 0x30)), 0x170)) <= 0.0f) return true;
    }
    return false;
}

// @gow2 000c4e8c  (GOW1 orb_update 0xb1150) the orb ages (not while 0x576758 is set, unless it is fading), flies
// (straight across, a gravity arc up and down) to its spot, bobs and trails its particles; waiting it fades with its
// life and is attracted by the player within its radius (his pickup sound); attracted it chases his joint and pays its
// points on arrival; done (picked up, out of time, the player gone) it goes
void orb_update2(GameHandle* g) {
    auto* h = static_cast<OrbHandle2*>(g);
    Instance* in = h->instance.get();
    if (!in) return;
    const f32 dt = engine::obj_time_rate2(reinterpret_cast<engine::ObjHdr*>(in), 0);
    if (!u32(g_00576758) || f32(h->alpha) < 1.0f) h->age = dt + f32(h->age);
    h->flight_t = dt + f32(h->flight_t);
    if (f32(h->age) > f32(h->life)) h->flags = u32(h->flags) | kOrbDone;
    const f32 rem = f32(h->flight_time) - f32(h->flight_t);
    if (rem > f32(g_0056baec)) {
        const f32 py = h->pos.y;
        const f32 g16 = f32(f(h->tmpl.get(), 0x28)) * 16.0f;
        h->pos.w = 1.0f;
        const f32 frac = rem / f32(h->flight_time);
        const f32 vy = std::fma(rem * g16, 0.5f, (f32(h->dest.y) - py) / rem);
        const f32 x = f32(h->dest.x) - (f32(h->dest.x) - f32(h->start.x)) * frac;
        const f32 z = f32(h->dest.z) - (f32(h->dest.z) - f32(h->start.z)) * frac;
        const f32 y = std::fma(dt, vy, py);
        h->pos.x = x;
        h->pos.z = z;
        h->pos.y = y;
    }
    // the bob
    u8* t = h->tmpl.get();
    constexpr f32 kTwoPi = 6.28318548202515f;
    f32 ph = dt * f32(f(t, 0)) * 3.14159274101257f;
    ph = (ph + ph) + f32(h->phase);
    h->phase = ph;
    if (ph > kTwoPi) h->phase = ph - kTwoPi;
    const f32 yoff = f(t, 8);
    const f32 s = math::sin_cos(h->phase, 0);
    const f32 bob = std::fma(std::fma(s, f32(f(h->tmpl.get(), 4)), yoff), 16.0f, f32(h->pos.y));
    const Vec4 shown{h->pos.x, bob, h->pos.z, h->pos.w};
    orb_trail2(h, shown, h->shown);
    h->shown = shown;
    // the target's matrix: the player's joint (or instance); the orb's own when he is gone
    u8* tgt;
    const bool gone = target_gone(h, tgt);
    Mat4 m;
    if (gone) {
        m = *node_matrix(in);
    } else if (s32(h->joint) < 0) {
        m = *node_matrix(ptr<Instance>(u32(w(tgt, 4))));
    } else {
        m = joint_world(ptr<Instance>(u32(w(tgt, 4)))->model.get(), h->joint);
    }
    u32 fl = h->flags;
    if ((fl & kOrbFlying) && f32(h->flight_time) - f32(h->flight_t) < f32(g_0056baec)) {
        fl = (fl & ~kOrbFlying) | kOrbWaiting;
        h->flags = fl;
    }
    if (gone) {
        fl = (fl & ~(kOrbWaiting | kOrbAttracted)) | kOrbDone;
        h->flags = fl;
    }
    if (fl & kOrbWaiting) {
        const f32 dy = M(m, 3, 1) - f32(h->pos.y), dx = M(m, 3, 0) - f32(h->pos.x), dz = M(m, 3, 2) - f32(h->pos.z);
        const f32 r = f32(f(h->tmpl.get(), 0x20)) * 16.0f;
        if (std::fma(dz, dz, std::fma(dx, dx, dy * dy)) < r * r) {
            h->flags = (fl & ~kOrbWaiting) | kOrbAttracted;
            h->flight_time = f(h->tmpl.get(), 0x1c);
            h->flight_t = 0.0f;
            h->start = h->dest;
            h->pos = h->dest;
            const Mat4* tm = node_matrix(ptr<Instance>(u32(w(tgt, 4))));
            h->dest = Vec4{tm->m[12], tm->m[13], tm->m[14], tm->m[15]};
            u8* name = rel(h->tmpl.get() + 0x2c);
            if (void* snd = name ? engine::find_named(reinterpret_cast<const char*>(name)) : nullptr)
                engine::c26_obj_play2(p8(w(tgt, 0x1a0)), addr_of(snd));
        }
        f32 a = f32(h->life) - f32(h->age);
        if (a <= 0.0f) a = 0.0f;
        else if (!(a < 1.0f)) a = 1.0f;
        h->alpha = a;
        fl = h->flags;
    }
    if (fl & kOrbAttracted) {
        const f32 up = h->up, ahead = h->ahead;
        h->dest.x = std::fma(ahead * M(m, 2, 0), 16.0f, std::fma(up * M(m, 1, 0), 16.0f, M(m, 3, 0)));
        h->dest.w = std::fma(ahead * M(m, 2, 3), 16.0f, std::fma(up * M(m, 1, 3), 16.0f, M(m, 3, 3)));
        h->dest.y = std::fma(ahead * M(m, 2, 1), 16.0f, std::fma(up * M(m, 1, 1), 16.0f, M(m, 3, 1)));
        h->dest.z = std::fma(ahead * M(m, 2, 2), 16.0f, std::fma(up * M(m, 1, 2), 16.0f, M(m, 3, 2)));
        fl = h->flags;
        if (!(f32(h->flight_time) - f32(h->flight_t) >= f32(g_0056baec))) {
            if (!(fl & kOrbDone)) {   // arrived: paid
                be<f32> health = 0.0f, magic = 0.0f, rage = 0.0f, red = 0.0f;
                orb_add_points2(h, &health, &magic, &rage, &red);
                if (u32(w(tgt, 0x16c)) & 0x200000)
                    game::hero_orbs_gain2(p8(u32(g_00577968)), health, magic, rage, red);
                fl = h->flags;
            }
            fl |= kOrbDone;
            h->flags = fl;
        }
    }
    if (fl & kOrbDone) {
        h->alpha = 0.0f;
        h->flags = u32(h->flags) | kOrbDead;
    }
}

// @gow2 000c5754 @gow2 000c434c  (GOW1 orb_construct 0xb0004) a new orb at `pos` flying to `dest`, then into the target's joint: a
// random bob phase, its flight and life times spread by the template's amounts, its emitters' frames reset (dead at
// once when its instance cannot be made)
void orb_construct2(OrbHandle2* h, u8* t, Vec4 pos, Vec4 dest, u32 target, s32 joint, f32 up, f32 ahead) {
    h->flags = 0;
    be<u32> handle;
    engine::obj_handle_create(&handle, ptr<engine::HandleTable>(handle_table()), nullptr, h, 5);
    h->handle = handle;
    h->vt = &k_orb_vt2;
    h->tmpl = t;
    h->target = target;
    h->joint = joint;
    h->up = up;
    h->ahead = ahead;
    orb_count() = u32(orb_count()) + 1;
    u8* name = rel(t + 0x30);
    Instance* in = name ? engine::instance_from_name2(reinterpret_cast<const char*>(name)) : nullptr;
    h->instance = in;
    if (!in) {
        h->flags = u32(h->flags) | kOrbDead;
        return;
    }
    engine::instance_set_time_group2(in, 2);
    h->alpha = 1.0f;
    h->emit_carry[0] = 0.0f;
    h->emit_carry[1] = 0.0f;
    h->emit_carry[2] = 0.0f;
    h->start = pos;
    h->pos = pos;
    h->shown = pos;
    h->dest = dest;
    for (u32 link = emitter_link(h->instance.get()); link; link = w(p8(link), 0)) {
        u8* sys = p8(w(emitter_of(link), 0xa0));   // (every class-25 child, emitter or not)
        static const f32 id[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
        for (u32 k = 0; k < 16; ++k) f(sys, 0x70 + k * 4) = id[k];
    }
    h->phase = engine::rng_next(&engine::g_rng) * 6.28318548202515f;
    const f32 fs = f(h->tmpl.get(), 0x18);
    f32 r = engine::rng_next(&engine::g_rng);
    r = (r + r) - 1.0f;
    h->flight_t = 0.0f;
    h->flight_time = std::fma(fs, r, 1.0f) * f32(f(h->tmpl.get(), 0x14));
    const f32 ls = f(h->tmpl.get(), 0x10);
    r = engine::rng_next(&engine::g_rng);
    r = (r + r) - 1.0f;
    h->age = 0.0f;
    h->flags = kOrbFlying;
    h->life = std::fma(ls, r, 1.0f) * f32(f(h->tmpl.get(), 0xc));
    engine::instance_def_release2(h->instance.get());
}

// @gow2 000c5ab0  one orb of template `t` (none, or 30 alive: nothing) from the level's pool, registered in the
// current level's handle set (NB the PS3 constructs it before testing the pool's answer)
void orb_spawn2(u8* t, Vec4 pos, Vec4 dest, u32 target, s32 joint, f32 up, f32 ahead) {
    if (!t || s32(u32(orb_count())) > 29) return;
    OrbHandle2* h = orb_alloc2(game::level_perm_or_innermost2());
    if (!h) return;
    orb_construct2(h, t, pos, dest, target, joint, up, ahead);
    fx_handle_register2(h);
}

}  // namespace

// @gow2 000c5c04  (GOW1 orb_emitter_spawn 0xb04bc) the orbs an emitter gives: the health chance alone when the
// player is under its health threshold, the magic chance alone under its magic one, else the four normal ones; no
// magic orbs before the player has magic, no red ones when `no_weapon`. They are dealt out in a ring (an equal turn
// each, the type picked at random by what is left) from around the emitter point (Emitter Radius, its height jitter
// the same) to around the target point (two offsets along the target joint, Target Radius), at most 30 alive, made
// in the level `from` lives in; each then flies into the player joint the emitter names
void orb_emitter_spawn2(u8* em, u8* from, Vec4 at_, Vec4 to, u32 no_weapon) {
    f32 ax = at_.x, ay = at_.y, az = at_.z, aw = at_.w;
    f32 bx = to.x, by = to.y, bz = to.z, bw = to.w;
    u8* player = p8(u32(g_00577968));
    s32 pjoint = -1;
    if (player) {
        if (u8* name = rel(em + 0x28)) {
            auto* md = ptr<engine::Model>(u32(w(p8(w(p8(w(player, 4)), 4)), 0xfc)));
            pjoint = game::model_find_joint2(md, engine::name_hash(reinterpret_cast<const char*>(name), 0));
        }
    }
    if (from) {
        if (auto* md = ptr<engine::Model>(u32(w(from, 0xfc)))) {
            u8* ename = rel(em + 0x10);
            if (ename) {
                const s32 j = game::model_find_joint2(md, engine::name_hash(reinterpret_cast<const char*>(ename), 0));
                if (j >= 0) {
                    const Mat4 m = joint_world(md, j);
                    ax = M(m, 3, 0), ay = M(m, 3, 1), az = M(m, 3, 2), aw = M(m, 3, 3);
                }
            }
            if (u8* tname = rel(em + 0x18)) {
                const s32 j = game::model_find_joint2(md, engine::name_hash(reinterpret_cast<const char*>(tname), 0));
                if (j >= 0) {
                    const Mat4 m = joint_world(md, j);
                    const f32 s = f(em, 0x1c), t = f(em, 0x20);
                    bx = std::fma(t * M(m, 2, 0), 16.0f, std::fma(M(m, 1, 0) * s, 16.0f, M(m, 3, 0)));
                    by = std::fma(t * M(m, 2, 1), 16.0f, std::fma(M(m, 1, 1) * s, 16.0f, M(m, 3, 1)));
                    bz = std::fma(t * M(m, 2, 2), 16.0f, std::fma(M(m, 1, 2) * s, 16.0f, M(m, 3, 2)));
                    bw = std::fma(t * M(m, 2, 3), 16.0f, std::fma(M(m, 1, 3) * s, 16.0f, M(m, 3, 3)));
                }
            }
        }
    }
    // made in the level `from` lives in
    engine::ObjClass* c1 = engine::obj_class_by_index(1);
    u8* lvl = static_cast<u8*>(c1->vt->slot_50(c1, reinterpret_cast<engine::ObjHdr*>(from)));
    auto* level = ptr<engine::ObjClass>(u32(w(lvl, 0x88)));
    engine::ObjClass* world = engine::world_class();
    bool pushed = false;
    if (world->vt->slot_48(world) != addr_of(level)) {
        pushed = true;
        engine::ObjClass* c = engine::obj_class_of(&level->hdr);
        c->vt->slot_40(c, &level->hdr);
    }
    // how many of each
    be<s16> counts[4] = {0, 0, 0, 0};
    const u8* hero = g_005775b8;
    if (player && f32(f(p8(w(player, 4)), 0x170)) < f32(f(em, 0x44))) {
        counts[0] = s16(orb_roll_count2(em + 0x48));
    } else if (player && f32(*reinterpret_cast<const be<f32>*>(hero + 0x60)) < f32(f(em, 0x4c))) {
        counts[1] = s16(orb_roll_count2(em + 0x50));
    } else {
        for (u32 i = 0; i < 4; ++i) counts[i] = s16(orb_roll_count2(em + 0x34 + i * 4));
    }
    u8* tmpl[4];
    for (u32 i = 0; i < 4; ++i) tmpl[i] = rel(em + i * 4);
    const u8 has_magic = hero[0x87];
    s32 n = 0;
    for (u32 i = 0; i < 4; ++i) {
        if (u8* t = tmpl[i]) {
            const u8 type = t[0x34];
            if (type == 1) {
                if (!player || !has_magic) counts[i] = 0;
            } else if (type == 2) {
                if (no_weapon) counts[i] = 0;
            }
        }
        n += s16(counts[i]);
    }
    f32 step = 0.0f;
    if (n > 1) step = 6.28318548202515f / f32(n);
    // the player's own object handle (the first kind-0 one on his instance's ring)
    u32 target = 0;
    if (player) {
        auto* ring = ptr<engine::HandleNode>(u32(w(p8(w(p8(w(player, 4)), 4)), 0xf4)));
        if (ring) {
            for (engine::HandleNode* nd = ring->next.get(); nd != ring; nd = nd->next.get()) {
                if (!(u32(nd->handle) & 0xe0000000)) {
                    target = nd->handle;
                    break;
                }
            }
        }
    }
    const f32 pw = aw + 0.0f;
    f32 angle = 0.0f;
    for (s32 i = 0; i < n; ++i) {
        const f32 c = math::sin_cos(angle, 1);
        const f32 cz = c * 0.0f;
        const f32 s = math::sin_cos(angle, 0);
        angle = angle + step;
        const f32 tr = f32(f(em, 0x24)) * 16.0f * engine::rng_next(&engine::g_rng);
        const f32 er = f32(f(em, 0x14)) * 16.0f * engine::rng_next(&engine::g_rng);
        const f32 eh = f32(f(em, 0x14)) * 16.0f;
        const f32 sz = s * 0.0f;
        f32 r3 = engine::rng_next(&engine::g_rng);
        const s32 k = orb_pick_weighted2(counts, 4);
        r3 = r3 + r3;
        counts[k] = s16(s16(counts[k]) - 1);
        const Vec4 pos{std::fma(s, er, ax), std::fma(eh, r3 - 1.0f, ay), std::fma(c, er, az), pw};
        const f32 rise = (sz + cz) * tr;
        const Vec4 dest{std::fma(s + cz, tr, bx), by + rise, std::fma(c + sz, tr, bz), bw + rise};
        orb_spawn2(tmpl[k], pos, dest, target, pjoint, f(em, 0x2c), f(em, 0x30));
    }
    if (pushed) {
        world = engine::world_class();
        world->vt->slot_44(world);
    }
}

// @gow2 000c4148  (GOW1 orbs_pending_points 0xafe6c) the points of the orbs still on their way: those attracted or
// within their attract radius (x16) of the player's instance (its world place when it hangs on a node) counted by
// type (none without a player)
void orbs_pending_points2(be<f32>* health, be<f32>* magic, be<f32>* rage, be<f32>* red) {
    *health = 0.0f;
    *magic = 0.0f;
    *rage = 0.0f;
    *red = 0.0f;
    if (!u32(g_00577968)) return;
    auto* in = ptr<Instance>(u32(w(p8(w(p8(u32(g_00577968)), 4)), 4)));
    const Mat4* m = node_matrix(in);
    const f32 px = M(*m, 3, 0), py = M(*m, 3, 1), pz = M(*m, 3, 2);
    auto* sets = reinterpret_cast<engine::SkipMap*>(p8(u32(g_00578694)));
    engine::SkipNode* head = sets->head.get();
    if (!head) return;
    for (engine::SkipNode* n = head->next[0].get(); n; n = n->next[0].get()) {
        engine::DList* list = static_cast<HandleSet*>(n->value.get())->lists[1].get();
        for (engine::DList* l = list->next.get(); l != list; l = l->next.get()) {
            auto* o = static_cast<OrbHandle2*>(l->value.get());
            bool counts = (u32(o->flags) & kOrbAttracted) != 0;
            if (!counts) {
                const f32 dx = f32(o->pos.x) - px, dy = f32(o->pos.y) - py, dz = f32(o->pos.z) - pz;
                const f32 d = std::sqrt(std::fma(dz, dz, std::fma(dx, dx, dy * dy)));
                counts = f32(f(o->tmpl.get(), 0x20)) * 16.0f > d;
            }
            if (counts) orb_add_points2(o, health, magic, rage, red);
        }
    }
}


// @gow2 00062d3c  an actor's orbs given out over time (SCR_SuckPlayerOrbs, SCR_OlympusSphere): its block (the
// template +8's self-relative +0x10) gives one orb every 1 / +4 seconds (+0x1d4 counting, time-scale group 2); the
// kind is picked at random from the +0x1cc kinds with some left (+0x1cd.. counts, the next one up when empty; the
// orb templates in the block's table, word 0 the self-relative offset << 12), flown from the actor's aim point
// (slot 32) into `target`
void actor_orbs_trickle2(u8* c, u32 target) {
    u8* block = rel(p8(w(c, 8)) + 0x10);
    if (!block) return;
    const f32 t = std::fmaf(f32(g_0056bafc[2]), f32(g_0056baf0), f32(f(c, 0x1d4)));
    f(c, 0x1d4) = t;
    if (!(1.0f / f32(f(block, 4)) < t)) return;
    const s32 n = s8(c[0x1cc]);
    f(c, 0x1d4) = 0.0f;
    const f32 r = engine::rng_next(&engine::g_rng);
    if (n <= 0) return;
    s32 i = s32(std::fmaf(r, f32(n), 0.0f));
    for (s32 k = 0; k < n; ++k) {
        if (c[0x1cd + i]) {
            c[0x1cd + i] = u8(c[0x1cd + i] - 1);
            const s32 o = s32(u32(w(block, 0)));
            u8* table = o ? block + (o >> 12) : nullptr;
            u8* e = rel(table + 4 * i);
            u8* tmpl = e ? rel(e) : nullptr;
            using Slot32 = void (*)(be<f32>*, void*, u32);
            const auto aim = reinterpret_cast<Slot32>(ptr<void (* const)()>(u32(w(c, 0)))[32]);
            be<f32> a[4], b[4];
            aim(a, c, 1);
            aim(b, c, 1);
            orb_spawn2(tmpl, Vec4{f32(a[0]), f32(a[1]), f32(a[2]), f32(a[3])}, Vec4{f32(b[0]), f32(b[1]), f32(b[2]), f32(b[3])},
                       target, -1, 1.0f, 0.0f);
            return;
        }
        if (!(n > ++i)) i = 0;
    }
}

}  // namespace gowc::orb
