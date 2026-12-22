// SuperMedo GoW Collection decomp: GOW2's Earth magic scripts (SCR_EarthStomp / SCR_EarthEcho / SCR_EarthEnter;
// registered by scripts_register_10814c in tmove2.cpp).
//
// The three are one body with a different burst template and effect name: the "WAD_R_M_Earth" level entered, the
// player's Earth magic level (hero item 6) picks a row of GBL +0xf0 (0x68 bytes each; the script's template is the
// self-relative link at +0x60 / +8 / +4 of the row), a concussion burst at the player's synch joint with the damage
// from the template's sub-block (+0xc link, half float at +0x16), then a plain effect at the same matrix, run in time
// group 2.

#include <bit>
#include <cmath>
#include <cstring>

#include "gow1/core/trig.h"
#include "gow1/engine/util_rng.h"
#include "gow2/game/c4_handle2.h"
#include "gow2/game/follow_cam2.h"

#include "gow1/engine/c4_object.h"
#include "gow1/engine/model.h"
#include "gow1/engine/name_hash.h"
#include "gow1/engine/object.h"
#include "gow1/engine/world_level.h"
#include "gow2/game/effect_handle2.h"

extern "C" {
extern gowc::be<gowc::u32> g_00576790;   // the "GBL_Global" block
extern gowc::be<gowc::u32> g_00577968;   // the player
extern gowc::u8 g_0058cfc8[0x620];        // the earth magic's state: +0 how many SCR_EarthTrigger objects run,
                                          // +4 20 thrown rocks (0x4c each), +0x5f8 the rocks' command object,
                                          // +0x5fc how many rocks were thrown; SCR_EarthRain: +0x5f4 how many
                                          // run, +0x600 set: kept (no rain), +0x604 the charge, +0x608 the time,
                                          // +0x60c set: done, +0x610 / +0x618 the circle-smash prompt's hash made
extern gowc::be<gowc::f32> g_0056bafc[3];   // the time-scale groups' rates
extern gowc::be<gowc::f32> g_0056baf0;      // the frame step (60ths)
extern gowc::be<gowc::f32> g_0056baec;      // the frame step in seconds
extern gowc::be<gowc::u32> g_005761f4;      // the game object
extern gowc::be<gowc::u32> g_00577518;      // the handle table
extern gowc::be<gowc::s32> g_0058dba0;      // how many SCR_MedusaHeadShow objects run (+4.. the beam's cones)
extern gowc::be<gowc::s32> g_0058db98;      // how many SCR_MedusaHeadUpdate objects run
extern gowc::u8 g_0058db78[8];              // the Medusa magic's state (hero_stats2.cpp)
}

namespace gowc::orb {
void fx_handle_construct_named_at2(FxHandle2* h, const char* name, u32 flags, engine::Mat4 m, engine::Instance* parent,
                                   s32 joint);   // 0xc7ad4 (effect_handle2.cpp)
}  // namespace gowc::orb

namespace gowc::engine {
void instance_set_time_group2(Instance* in, s16 group);   // 0x24c484
Instance* instance_from_name2(const char* name);          // 0x24ee58 (instance2.cpp)
void instance_def_release2(Instance* in);                 // 0x24ea98 (instance_put2.cpp)
}  // namespace gowc::engine

namespace gowc::game {
engine::WorldLevel* level_earth2();   // 0x1082c8 (hero_stats2.cpp)
engine::WorldLevel* level_medusa2();  // 0x1186a4 (hero_stats2.cpp)
void aura_attach2(u8* a, const char* name);   // 0xd0a1c (creature2.cpp)
void hero_aura_pick2(u32 player);             // 0x8ca58 (hero_stats2.cpp)
void hero_bank_push2(u32 player, const char* bank);   // 0x91190 (hero_stats2.cpp)
void hero_bank_pop2(u32 player, const char* bank);    // 0x8d200 (hero_stats2.cpp)
u8 hero_item_byte2(u32 item);         // 0x89a50 (hero_stats2.cpp)
void cam_shake_at2(u32 cam, u8* def);   // 0x56794 (move_events2.cpp)
void hit_volumes_clear2(u8* hv);        // 0xe56a0 (creature2.cpp)
void hud_slot_set2(u32 slot, s32 v);    // 0xb3e38 (player_hud2.cpp)
void rumble_play_effect2(u8* def);      // 0xc9de0 (rumble2.cpp)
u8* move_event_pick2(u8* m, s32 kind, u32 tgt, s32 tmove, s32 tcls, s32 thp, u32 want);   // 0xe6a78 (hit_volume2.cpp)
void move_queue2(f32 t, u8* m, u8* e);                                                    // 0xe3aa8 (hit_volume2.cpp)
void magic_spend2(u8* p, f32 v);                                                          // 0x8cc6c (hero_stats2.cpp)
s32 magic_affordable2(u8* p, f32 cost);                                                   // 0x8a270 (player_hud2.cpp)
engine::Instance* concussion_burst2(f32 damage, u32 owner_h, u8* inner, u8* level, const u8* t,
                                    const engine::Mat4* m);   // 0x104af8 (concussion2.cpp)

namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
u32 w(const void* base, u32 off) { return *reinterpret_cast<const be<u32>*>(static_cast<const u8*>(base) + off); }
u8* p8(u32 a) { return ptr<u8>(a); }

// a self-relative link (the word plus its own address; 0: none)
u8* rel(u8* at_) {
    const u32 v = w(at_, 0);
    return v ? ptr<u8>(addr_of(at_) + v) : nullptr;   // (32-bit wrap: offsets may be negative)
}
// a packed table link: the top 20 bits (signed) an offset from the word itself
u8* rel12(u8* at_) {
    const u32 v = w(at_, 0);
    return v ? at_ + (s32(v) >> 12) : nullptr;
}
// a half float as the PS3 widens it
f32 half(u16 h) {
    const u32 bits = (u32(h & 0x8000) << 16) | (u32(h & 0x7fff) << 13);
    return std::bit_cast<f32>(bits) / std::bit_cast<f32>(0x07800000u);
}
void level_enter(u8* lvl) {
    engine::ObjClass* c = engine::obj_class_by_index(at<be<u16>>(lvl, 6));
    c->vt->slot_40(c, reinterpret_cast<engine::ObjHdr*>(lvl + 4));
}
be<f32>& f(void* base, u32 off) { return at<be<f32>>(base, off); }
// the stamp after a local matrix change (inlined by the PS3)
void touch(u8* in) {
    const u64 st = u64(engine::g_xform_stamp) + 1;
    engine::g_xform_stamp = st;
    at<be<u64>>(in, 0x68) = s16(u16(at<be<u16>>(in, 0x60))) == -1 ? st : 0;
}
// the magic level's GBL row (GBL +0xf0, 0x68 each)
u8* earth_row() {
    const u32 lv = hero_item_byte2(6);
    return reinterpret_cast<u8*>(reinterpret_cast<uintptr_t>(rel12(p8(u32(g_00576790)) + 0xf0)) + lv * 0x68);
}
u8* rock(u32 i) { return g_0058cfc8 + 4 + i * 0x4c; }

// the shared body: `row_off` picks the template in the magic level's GBL row, `name` the effect's definition
void earth_burst(engine::C4Obj* s, u32 row_off, const char* name) {
    level_enter(reinterpret_cast<u8*>(level_earth2()));
    const u32 owner = w(s, 0x64);
    const u32 lv = hero_item_byte2(6);
    u8* rows = rel12(p8(u32(g_00576790)) + 0xf0);
    u8* t = rel(rows + lv * 0x68 + row_off);
    // the player's synch joint (+0xec of its control) in world space
    u8* hero = p8(w(p8(u32(g_00577968)), 4));
    engine::Model* model = ptr<engine::Instance>(w(hero, 4))->model.get();
    u8* ctl = engine::vcall<u8*>(hero, 13);
    const s32 joint = s16(u16(at<be<u16>>(ctl, 0xec)));
    if (u64(model->stamp) != u64(engine::g_xform_stamp)) engine::model_update(model, engine::g_xform_stamp);
    engine::Mat4 m;
    std::memcpy(&m, &model->world_joints.get()[joint], sizeof m);
    u8* level = reinterpret_cast<u8*>(level_earth2());
    u8* sub = rel(t + 0xc);
    concussion_burst2(half(at<be<u16>>(sub, 0x16)), owner, nullptr, level, t, &m);
    engine::ObjClass* c22 = engine::class_by_type(22);
    orb::FxHandle2* fx = orb::fx_handle_alloc2(p8(c22->vt->slot_48(c22)));
    orb::fx_handle_construct_named_at2(fx, name, 0, m, nullptr, -1);   // NB fx is not checked first (as the PS3)
    if (fx && s32(u32(fx->flags)) >= 0) engine::instance_set_time_group2(fx->instance.get(), 2);
    s->delay = -1;
    c22->vt->slot_44(c22);
}
}  // namespace

// @gow2 001080ec  SCR_EarthTrigger's release: one trigger fewer
void scr_earth_trigger_release2(engine::C4Obj*) {
    auto& n = *reinterpret_cast<be<u32>*>(g_0058cfc8);
    n = u32(n) - 1;
}

// @gow2 001097e4  SCR_EarthTrigger run. The first run marks the object (+0x2c = 0x4000) and sets its release
// (scr_earth_trigger_release2); the first trigger of all pays the magic level's cost (row +0) from the player. Then,
// when the row's +0x64 bit 0 is set, the move (+0x68) picks its event of kind 0x1e (bit 1) or 0x1c, and queues it
// with the ring's +5 / +6 reset; at 0 for an event with flag 0x400, else at the event's half float +0x12.
void scr_earth_trigger2(engine::C4Obj* s) {
    u8* o = reinterpret_cast<u8*>(s);
    const u32 lv = hero_item_byte2(6);
    u8* row = rel12(p8(u32(g_00576790)) + 0xf0) + lv * 0x68;
    if (!(u32(at<be<u16>>(o, 0x2c)) & 0x4000)) {
        at<be<u16>>(o, 0x2c) = 0x4000;
        reinterpret_cast<bep<void>*>(o + 0x48)->operator=(reinterpret_cast<void*>(scr_earth_trigger_release2));
        auto& n = *reinterpret_cast<be<u32>*>(g_0058cfc8);
        n = u32(n) + 1;
        if (u32(n) == 1) magic_spend2(p8(u32(g_00577968)), f32(at<be<f32>>(row, 0)));
    }
    const u8 b = row[0x64];
    if (!(b & 1)) return;
    u8* m = p8(w(o, 0x68));
    u8* e = move_event_pick2(m, (b & 2) ? 0x1e : 0x1c, 0, -1, -1, -1, 0);
    if (!e) return;
    m[0x2b8 + 6] = 0;
    m[0x2b8 + 5] = 0xff;
    const f32 t = (w(e, 8) & 0x400) ? 0.0f : half(at<be<u16>>(e, 0x12));
    move_queue2(t, m, e);
}

// @gow2 00108bd8  SCR_EarthStomp run: the burst from the row's +0x60 template, effect "goEarthStomp"
void scr_earth_stomp2(engine::C4Obj* s) { earth_burst(s, 0x60, "goEarthStomp"); }

// @gow2 00108fdc  SCR_EarthEcho run: the row's +8 template, effect "goEarthRainHit"
void scr_earth_echo2(engine::C4Obj* s) { earth_burst(s, 8, "goEarthRainHit"); }

// @gow2 001093e0  SCR_EarthEnter run: the row's +4 template, effect "goEarthStomp"
void scr_earth_enter2(engine::C4Obj* s) { earth_burst(s, 4, "goEarthStomp"); }

// ---- the thrown rocks (SCR_EarthRockTrigger). A rock (0x4c): +0 the landing point, +0x10 the start, +0x20 the spin
// axis, +0x2c the spin angle, +0x30 its rate, +0x34 the "goEarthRock" instance, +0x38 / +0x3c the start / end scale,
// +0x40 the scale time, +0x44 the flight time, +0x48 the time so far.

// @gow2 0010821c  a rock's instance given back
void earth_rock_release2(u8* r) {
    if (const u32 in = w(r, 0x34)) {
        engine::instance_def_release2(ptr<engine::Instance>(in));
        at<be<u32>>(r, 0x34) = 0u;
    }
}

// @gow2 00108264  the rocks' command object's release: every rock given back, none thrown, no command object
void earth_rocks_release2(engine::C4Obj*) {
    for (u32 i = 0; i < 20; ++i) earth_rock_release2(rock(i));
    at<be<u32>>(g_0058cfc8, 0x5fc) = 0u;
    at<be<u32>>(g_0058cfc8, 0x5f8) = 0u;
}

// @gow2 0010890c  rock `r` thrown from `from`: a "goEarthRock" instance (time group 2) placed there; its landing
// point `dist` x 16 away in the direction of the throw count's low byte bit-reversed (x 2 pi / 256, so the throws
// spread over the circle; y and w: from's); the scales s0 -> s1 over `scale_t`, the flight time `fly_t`, a random
// unit spin axis spinning at `spin`
void earth_rock_throw2(u8* r, engine::Vec4 from, f32 dist, f32 fly_t, f32 spin, f32 s0, f32 s1, f32 scale_t) {
    u8* in = reinterpret_cast<u8*>(engine::instance_from_name2("goEarthRock"));
    at<be<u32>>(r, 0x34) = addr_of(in);
    engine::instance_set_time_group2(reinterpret_cast<engine::Instance*>(in), 2);
    const u64 b = g_0058cfc8[0x5ff];
    const u32 rev = u32((((b * 0x80200802ull) & 0x0884422110ull) * 0x0101010101ull) >> 32) & 0xff;
    const f32 a = f32(rev) * 6.2831855f * 0.00390625f;
    const f32 cx = math::sin_cos(a, 1) * dist;
    const f32 sz = math::sin_cos(a, 0) * dist;
    const f32 x = f32(from.x), y = f32(from.y), z = f32(from.z), wv = f32(from.w);
    f(r, 4) = y + 0.0f;
    f(r, 0xc) = wv + 0.0f;
    f(r, 0) = std::fmaf(cx, 16.0f, x);
    f(r, 8) = std::fmaf(sz, 16.0f, z);
    f(in, 0x50) = x;
    f(in, 0x5c) = wv;
    f(in, 0x54) = y;
    f(in, 0x58) = z;
    touch(in);
    f(r, 0x10) = x;
    f(r, 0x1c) = wv;
    f(r, 0x14) = y;
    f(r, 0x18) = z;
    f(r, 0x38) = s0;
    f(r, 0x3c) = s1;
    f(r, 0x40) = scale_t;
    f(r, 0x44) = fly_t;
    f(r, 0x48) = 0.0f;
    f32 v = engine::rng_next(&engine::g_rng);
    const f32 ax = (v + v) - 1.0f;
    v = engine::rng_next(&engine::g_rng);
    const f32 ay = (v + v) - 1.0f;
    v = engine::rng_next(&engine::g_rng);
    const f32 az = (v + v) - 1.0f;
    const f32 len = std::sqrt(std::fmaf(az, az, std::fmaf(ax, ax, ay * ay)));
    f32 ux = ax, uy = ay, uz = az;
    if (len != 0.0f) {
        const f32 k = 1.0f / len;
        uz = az * k;
        ux = ax * k;
        uy = ay * k;
    }
    f(r, 0x20) = ux;
    at<be<u32>>(r, 0x2c) = 0u;
    f(r, 0x24) = uy;
    f(r, 0x28) = uz;
    f(r, 0x30) = spin;
}

// @gow2 001083e0  a thrown rock's frame (`gravity`: the row's +0x40): its time goes on (group 2's rate). In the air it
// spins about its axis and is scaled from s0 to s1 over the scale time; x / z run straight to the landing point and
// y on the arc that lands there (the flight's rest under gravity x 16). On its last frame it is put on the landing
// point and bursts there (template t; owned by the player's first plain handle), the camera shakes (`shake`), the pad
// rumbles (`rumble`) and the rock is given back. (r4 is not read.)
void earth_rock_update2(u8* r, u32, u8* t, u8* shake, u8* rumble, f32 gravity) {
    u8* in = p8(w(r, 0x34));
    if (!in) return;
    const f32 dt = f32(g_0056bafc[2]) * f32(g_0056baf0);
    const f32 so_far = dt + f32(f(r, 0x48));
    const f32 left = f32(f(r, 0x44)) - so_far;
    f(r, 0x48) = so_far;
    const f32 cy = f(in, 0x54);
    if (left > f32(g_0056baec)) {
        const f32 total = f(r, 0x44);
        const f32 ty = f(r, 4), tz = f(r, 8), tx = f(r, 0);
        const f32 frac = left / total;
        const f32 sz0 = f(r, 0x18), sx0 = f(r, 0x10);
        f32 ang = std::fmaf(dt, f32(f(r, 0x30)), f32(f(r, 0x2c)));
        f(r, 0x2c) = ang;
        ang = ang * 0.5f;
        const f32 az = f(r, 0x28), ay = f(r, 0x24), axv = f(r, 0x20);
        const f32 qw = math::sin_cos(ang, 1);
        const f32 sn = math::sin_cos(ang, 0);
        const f32 qx = axv * sn, qz = az * sn, qy = ay * sn;
        f32 k = f32(f(r, 0x48)) / f32(f(r, 0x40));
        const f32 x2 = qx + qx, z2 = qz + qz, y2 = qy + qy;
        const f32 wx = qw * x2, zz = qz * z2, wz = qw * z2, wy = qw * y2, yy = qy * y2, xx = qx * x2;
        const f32 xz = qx * z2, yz = qy * z2, xy = qx * y2;
        if (k > 0.0f) {
            if (!(k < 1.0f)) k = 1.0f;
        } else {
            k = 0.0f;
        }
        const f32 s0 = f(r, 0x38);
        const f32 sc = std::fmaf(k, f32(f(r, 0x3c)) - s0, s0);
        f(in, 0x2c) = 0.0f;
        f(in, 0x20) = (1.0f - (zz + yy)) * sc;
        f(in, 0x24) = (wz + xy) * sc;
        f(in, 0x28) = (xz - wy) * sc;
        f(in, 0x30) = (xy - wz) * sc;
        f(in, 0x34) = (1.0f - (zz + xx)) * sc;
        f(in, 0x38) = (yz + wx) * sc;
        f(in, 0x3c) = 0.0f;
        f(in, 0x4c) = 0.0f;
        f(in, 0x40) = (xz + wy) * sc;
        f(in, 0x44) = (yz - wx) * sc;
        f(in, 0x48) = (1.0f - (yy + xx)) * sc;
        const f32 vy = std::fmaf(left * (gravity * 16.0f), 0.5f, (ty - cy) / left);
        f(in, 0x5c) = 1.0f;
        f(in, 0x50) = tx - (tx - sx0) * frac;
        f(in, 0x58) = tz - (tz - sz0) * frac;
        f(in, 0x54) = std::fmaf(dt, vy, cy);
        touch(in);
        return;
    }
    f(in, 0x54) = f(r, 4);
    f(in, 0x5c) = f(r, 0xc);
    f(in, 0x50) = f(r, 0);
    f(in, 0x58) = f(r, 8);
    touch(in);
    // the player's first handle (its instance's +0xf4 ring) that is not a special one (top 3 bits clear)
    u32 owner = 0;
    u8* pin = p8(w(p8(w(p8(u32(g_00577968)), 4)), 4));
    if (const u32 head = w(pin, 0xf4)) {
        for (u32 n = w(p8(head), 0); n != head; n = w(p8(n), 0)) {
            if (!(w(p8(n), 8) & 0xe0000000u)) {
                owner = w(p8(n), 8);
                break;
            }
        }
    }
    engine::Mat4 m;
    for (u32 i = 0; i < 16; ++i) m.m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
    m.m[12] = f(in, 0x50);
    m.m[13] = f(in, 0x54);
    m.m[14] = f(in, 0x58);
    m.m[15] = f(in, 0x5c);
    u8* level = reinterpret_cast<u8*>(level_earth2());
    u8* sub = rel(t + 0xc);
    concussion_burst2(half(at<be<u16>>(sub, 0x16)), owner, nullptr, level, t, &m);
    cam_shake_at2(u32(g_follow_vols2.state), shake);
    rumble_play_effect2(rumble);
    earth_rock_release2(r);
}

// @gow2 0010a200  the rocks' command object's frame. The first run sets its release (earth_rocks_release2); a later
// run with no rock in the air marks the object done (+4 bits 0 / 1). Then, the Earth level entered, every rock's
// frame with the row's burst template (+0x54), camera shake (+0x58), rumble (+0x5c) and gravity (+0x40).
void earth_rocks_frame2(engine::C4Obj* s) {
    u8* o = reinterpret_cast<u8*>(s);
    if (!(u32(at<be<u16>>(o, 0x2c)) & 0x4000)) {
        reinterpret_cast<bep<void>*>(o + 0x48)->operator=(reinterpret_cast<void*>(earth_rocks_release2));
        at<be<u16>>(o, 0x2c) = 0x4000;
    } else {
        bool any = false;
        for (u32 i = 0; i < 20 && !any; ++i) any = w(rock(i), 0x34) != 0;
        if (!any) at<be<u16>>(o, 4) = u16(u32(at<be<u16>>(o, 4)) | 3);
    }
    level_enter(reinterpret_cast<u8*>(level_earth2()));
    u8* row = earth_row();
    const f32 g = f(row, 0x40);
    u8* t = rel(row + 0x54);
    u8* shake = rel(row + 0x58);
    u8* rumble = rel(row + 0x5c);
    for (u32 i = 0; i < 20; ++i) earth_rock_update2(rock(i), 0, t, shake, rumble, g);
    engine::ObjClass* c22 = engine::class_by_type(22);
    c22->vt->slot_44(c22);
}

// @gow2 00109970  SCR_EarthRockTrigger run: while fewer rocks were thrown than the row allows (s8 +0x24): the Earth
// level entered, the rocks' command object made and activated if there is none, and the next rock thrown from the
// player's synch joint; each a random pick between two bounds: distance +0x2c..+0x28, flight time +0x34..+0x30, spin
// (degrees) +0x38..+0x3c, end scale +0x48..+0x4c (start scale +0x44, scale time +0x50)
void scr_earth_rock_trigger2(engine::C4Obj* s) {
    u8* row = earth_row();
    if (!(s32(s8(row[0x24])) > s32(w(g_0058cfc8, 0x5fc)))) return;
    level_enter(reinterpret_cast<u8*>(level_earth2()));
    if (!w(g_0058cfc8, 0x5f8)) {
        engine::ObjHdr* h = c4_handle_create2(0x1000, reinterpret_cast<void*>(earth_rocks_frame2));
        at<be<u32>>(g_0058cfc8, 0x5f8) = addr_of(h);
        engine::ObjClass* c = engine::obj_class_of(h);
        c->vt->activate(c, h);
    }
    u8* hero = p8(w(p8(u32(g_00577968)), 4));
    engine::Model* model = ptr<engine::Instance>(w(hero, 4))->model.get();
    u8* ctl = engine::vcall<u8*>(hero, 13);
    const s32 joint = s16(u16(at<be<u16>>(ctl, 0xec)));
    if (u64(model->stamp) != u64(engine::g_xform_stamp)) engine::model_update(model, engine::g_xform_stamp);
    const engine::Mat4& jm = model->world_joints.get()[joint];
    const engine::Vec4 pos{f32(jm.m[12]), f32(jm.m[13]), f32(jm.m[14]), f32(jm.m[15])};
    const f32 d_lo = f(row, 0x2c), d_span = f32(f(row, 0x28)) - d_lo;
    const f32 r1 = engine::rng_next(&engine::g_rng);
    const f32 t_lo = f(row, 0x34), t_span = f32(f(row, 0x30)) - t_lo;
    const f32 r2 = engine::rng_next(&engine::g_rng);
    const f32 a_lo = f(row, 0x38), a_span = f32(f(row, 0x3c)) - a_lo;
    const f32 r3 = engine::rng_next(&engine::g_rng);
    const f32 e_lo = f(row, 0x48), e_span = f32(f(row, 0x4c)) - e_lo;
    const f32 r4 = engine::rng_next(&engine::g_rng);
    const u32 n = w(g_0058cfc8, 0x5fc);
    at<be<u32>>(g_0058cfc8, 0x5fc) = n + 1;
    const f32 spin = std::fmaf(r3, a_span, a_lo) / 180.0f * 3.1415927f;
    earth_rock_throw2(rock(n), pos, std::fmaf(r1, d_span, d_lo), std::fmaf(r2, t_span, t_lo), spin, f(row, 0x44),
                      std::fmaf(r4, e_span, e_lo), f(row, 0x50));
    s->delay = -1;
    engine::ObjClass* c22 = engine::class_by_type(22);
    c22->vt->slot_44(c22);
}

// ---- SCR_EarthRain: the charge (circle smashes) before the rain move

// @gow2 001081c8  SCR_EarthRain's release: one fewer; the last one takes the prompt (HUD slot 4) away
void scr_earth_rain_release2(engine::C4Obj*) {
    auto& n = at<be<u32>>(g_0058cfc8, 0x5f4);
    n = u32(n) - 1;
    if (u32(n) == 0 && u32(g_005761f4)) hud_slot_set2(4, 0);
}

// @gow2 00109dd8  SCR_EarthRain run. Kept (+0x600): the player's hit volumes cleared, the prompt away. Else the first
// run sets the release; the first of all starts the charge (+0x604 / +0x608 / +0x60c 0). Until done: the
// "PB_CircleBtnSmash" prompt in HUD slot 4; the charge drains (row +0xc per second, group 2's rate) and is held to
// 0 .. row +0x10, a new circle press adds 1; the move's (+0x68 -> +4) +0x10 is set from row +0x14 to +0x18 by the
// charge; the time goes on. When the time reaches row +0x1c (+0x20 with no charge left), or no more rocks may be
// thrown (row s8 +0x24 <= thrown), it is done: the prompt away and the move's event of kind 0x1d queued (at 0 for
// flag 0x400, else the event's half float +0x12) with the ring's +5 / +6 reset.
void scr_earth_rain2(engine::C4Obj* s) {
    u8* o = reinterpret_cast<u8*>(s);
    const u32 lv = hero_item_byte2(6);
    u8* rows = rel12(p8(u32(g_00576790)) + 0xf0);
    u8* st = g_0058cfc8;
    if (w(st, 0x600)) {
        hit_volumes_clear2(p8(w(p8(w(p8(u32(g_00577968)), 4)), 0x1c0)));
        if (u32(g_005761f4)) hud_slot_set2(4, 0);
        return;
    }
    if (!(u32(at<be<u16>>(o, 0x2c)) & 0x4000)) {
        at<be<u16>>(o, 0x2c) = 0x4000;
        reinterpret_cast<bep<void>*>(o + 0x48)->operator=(reinterpret_cast<void*>(scr_earth_rain_release2));
        auto& n = at<be<u32>>(st, 0x5f4);
        n = u32(n) + 1;
        if (u32(n) == 1) {
            at<be<u32>>(st, 0x60c) = 0u;
            at<be<u32>>(st, 0x608) = 0u;
            at<be<u32>>(st, 0x604) = 0u;
        } else if (w(st, 0x60c)) {
            return;
        }
    } else if (w(st, 0x60c)) {
        return;
    }
    if (u32(g_005761f4)) {
        if (!st[0x610]) {
            at<be<u32>>(st, 0x618) = engine::name_hash("PB_CircleBtnSmash", 0);
            st[0x610] = 1;
        }
        hud_slot_set2(4, s32(w(st, 0x618)));
    }
    u8* row = reinterpret_cast<u8*>(reinterpret_cast<uintptr_t>(rows) + lv * 0x68);
    f32 v = f32(f(st, 0x604)) - f32(g_0056bafc[2]) * f32(g_0056baf0) * f32(f(row, 0xc));
    f(st, 0x604) = v;
    const f32 top = f(row, 0x10);
    if (v <= 0.0f) {
        v = 0.0f;
        if (!(v < top)) v = top;
    } else if (v >= top) {
        v = top;
    }
    f(st, 0x604) = v;
    u8* pad = p8(w(p8(w(p8(u32(g_00577968)), 8)), 4));
    if ((w(pad, 0x28) & ~w(pad, 0x2c)) & 0x20) f(st, 0x604) = v + 1.0f;   // a new circle press
    const f32 top2 = f(row, 0x10);
    const f32 k = top2 != 0.0f ? f32(f(st, 0x604)) / top2 : 0.0f;
    const f32 lo = f(row, 0x14);
    f(p8(w(p8(w(o, 0x68)), 4)), 0x10) = std::fmaf(k, f32(f(row, 0x18)) - lo, lo);
    const f32 t = std::fmaf(f32(g_0056bafc[2]), f32(g_0056baf0), f32(f(st, 0x608)));
    f(st, 0x608) = t;
    const f32 lim = f32(f(st, 0x604)) <= 0.0f ? f32(f(row, 0x20)) : f32(f(row, 0x1c));
    if (!(lim <= t) && s32(s8(row[0x24])) > s32(w(st, 0x5fc))) return;
    at<be<u32>>(st, 0x60c) = 1u;
    if (u32(g_005761f4)) hud_slot_set2(4, 0);
    u8* m = p8(w(o, 0x68));
    u8* e = move_event_pick2(m, 0x1d, 0, -1, -1, -1, 0);
    if (!e) return;
    m[0x2b8 + 6] = 0;
    m[0x2b8 + 5] = 0xff;
    move_queue2((w(e, 8) & 0x400) ? 0.0f : half(at<be<u16>>(e, 0x12)), m, e);
}

// @gow2 0011a1f0  SCR_MedusaHeadEvts run: the Medusa head's move (+0x68) picks its event by the player's buttons
// (the player +8 -> +4 pad: +0x28 held, +0x2c held before): 0x1f, or 0x1c with button 0x80 held and 0.01 magic to
// spend; then, for the head's level row (GBL +0xe8, 0x4c each, item 0x10) with +0x48 bit 0, 0x1d on a new button
// 0x10 press affording +0x2c; with bit 2, 0x1e on a new 0x20 press affording +0x34. The event is queued with the
// ring's +5 / +6 reset (at 0 with event flag 0x400, else its half float +0x12). Checked against the asm.
void scr_medusa_head_evts2(engine::C4Obj* s) {
    u8* o = reinterpret_cast<u8*>(s);
    u8* pl = p8(u32(g_00577968));
    u8* pad = p8(w(p8(w(pl, 8)), 4));
    s32 kind = 0x1f;
    if ((w(pad, 0x28) & 0x80) && magic_affordable2(pl, std::bit_cast<f32>(0x3c23d70au))) kind = 0x1c;
    const u32 lv = hero_item_byte2(0x10);
    u8* row = reinterpret_cast<u8*>(reinterpret_cast<uintptr_t>(rel12(p8(u32(g_00576790)) + 0xe8)) + lv * 0x4c);
    if ((row[0x48] & 1) && ((w(pad, 0x28) & ~w(pad, 0x2c)) & 0x10))
        if (magic_affordable2(pl, f32(at<be<f32>>(row, 0x2c)))) kind = 0x1d;
    if ((row[0x48] & 4) && ((w(pad, 0x28) & ~w(pad, 0x2c)) & 0x20))
        if (magic_affordable2(pl, f32(at<be<f32>>(row, 0x34)))) kind = 0x1e;
    u8* m = p8(w(o, 0x68));
    u8* e = move_event_pick2(m, kind, 0, -1, -1, -1, 0);
    if (!e) return;
    m[0x2b8 + 6] = 0;
    m[0x2b8 + 5] = 0xff;
    const f32 t = (w(e, 8) & 0x400) ? 0.0f : half(at<be<u16>>(e, 0x12));
    move_queue2(t, m, e);
}

// @gow2 0011ca0c  SCR_MedusaHeadNuke run: the Medusa magic's level row (GBL +0xe8, packed link, 0x4c a row by hero
// item 0x10) pays its cost (+0x40) from the player; with a burst template (+0x38 self-relative) a concussion burst in
// "WAD_R_M_Medusa" at the creature's (+0x64) matrix (only its position when the template's byte 1 has 0x20), the
// damage from the template's sub-block (+0xc link, half float +0x16); one shot
void scr_medusa_head_nuke2(engine::C4Obj* s) {
    u8* o = reinterpret_cast<u8*>(s);
    const u32 lv = hero_item_byte2(0x10);
    u8* row = rel12(p8(u32(g_00576790)) + 0xe8) + lv * 0x4c;
    const u32 owner = w(o, 0x64);
    u8* c = nullptr;
    if (!(owner & 0xe0000000u)) {
        u8* e = p8(u32(g_00577518) + 8 + (owner & 0x1ff) * 12);
        if (w(e, 0) == owner) c = p8(w(e, 8));
    }
    magic_spend2(p8(u32(g_00577968)), f32(at<be<f32>>(row, 0x40)));
    u8* t = rel(row + 0x38);
    if (t && c) {   // (the PS3 does not check the creature)
        u8* in = p8(w(c, 4));
        u8* src = in + 0x20;
        if (s16(u16(at<be<u16>>(in, 0x60))) != -1) {
            if (u64(at<be<u64>>(in, 0x68)) != u64(engine::g_xform_stamp))
                engine::node_update_world(reinterpret_cast<engine::WorldNode*>(in), engine::g_xform_stamp);
            src = in + 0x70;
        }
        engine::Mat4 m;
        std::memcpy(&m, src, sizeof m);
        if (t[1] & 0x20) {
            u8* mb = reinterpret_cast<u8*>(&m);
            std::memset(mb, 0, 0x30);
            f(mb, 0x00) = 1.0f;
            f(mb, 0x14) = 1.0f;
            f(mb, 0x28) = 1.0f;
        }
        concussion_burst2(half(at<be<u16>>(rel(t + 0xc), 0x16)), owner, nullptr,
                          reinterpret_cast<u8*>(level_medusa2()), t, &m);
    }
    at<be<u16>>(o, 0x2a) = 0xffff;
}

// @gow2 00118c24  SCR_MedusaHeadShow's release: one fewer; the last gives the player its own aura back and clears its
// control's +0x100 bit 0
void scr_medusa_head_show_release2(engine::C4Obj*) {
    g_0058dba0 = s32(g_0058dba0) - 1;
    if (s32(g_0058dba0) != 0 || !u32(g_00577968)) return;
    hero_aura_pick2(u32(g_00577968));
    u8* ctl = engine::vcall<u8*>(p8(w(p8(u32(g_00577968)), 4)), 13);
    at<be<u32>>(ctl, 0x100) = w(ctl, 0x100) & ~1u;
}

// @gow2 00118cb8  SCR_MedusaHeadShow run: the first run marks the object (+0x2c = 0x4000) and sets its release; the
// first of all puts "ATT_Medusa" on the creature's (+0x64) aura (slot 14) and sets its control's +0x100 bit 0; one shot
void scr_medusa_head_show2(engine::C4Obj* s) {
    u8* o = reinterpret_cast<u8*>(s);
    if (!(u32(at<be<u16>>(o, 0x2c)) & 0x4000)) {
        at<be<u16>>(o, 0x2c) = 0x4000;
        reinterpret_cast<bep<void>*>(o + 0x48)->operator=(reinterpret_cast<void*>(scr_medusa_head_show_release2));
        g_0058dba0 = s32(g_0058dba0) + 1;
        if (s32(g_0058dba0) == 1) {
            const u32 h = w(o, 0x64);
            u8* c = nullptr;
            if (!(h & 0xe0000000u)) {
                u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
                if (w(e, 0) == h) c = p8(w(e, 8));
            }
            if (c) {   // (the PS3 does not check)
                aura_attach2(engine::vcall<u8*>(c, 14), "ATT_Medusa");
                u8* ctl = engine::vcall<u8*>(c, 13);
                at<be<u32>>(ctl, 0x100) = w(ctl, 0x100) | 1u;
            }
        }
    }
    at<be<u16>>(o, 0x2a) = 0xffff;
}

// @gow2 00118b38  SCR_MedusaHeadUpdate's release: one fewer; the last clears the player creature's +0x364 bit 0 and
// pops its "NB_MedusaBank" animation bank
void scr_medusa_head_update_release2(engine::C4Obj*) {
    g_0058db98 = s32(g_0058db98) - 1;
    if (s32(g_0058db98) != 0 || !u32(g_00577968)) return;
    u8* c = p8(w(p8(u32(g_00577968)), 4));
    at<be<u32>>(c, 0x364) = w(c, 0x364) & ~1u;
    hero_bank_pop2(u32(g_00577968), "NB_MedusaBank");
}

// @gow2 0011928c  SCR_MedusaHeadUpdate run (each frame, with a player): the first run marks the object and sets its
// release; the first of all turns the player's view (slot 12) to face back along its matrix's row 2 and pushes the
// "NB_MedusaBank" animation bank. Then the creature's +0x364 bit 0 is set (its +0x2e0..+0x2ec cleared when it was not)
void scr_medusa_head_update2(engine::C4Obj* s) {
    u8* o = reinterpret_cast<u8*>(s);
    const u32 player = g_00577968;
    if (!player) return;
    u8* c = p8(w(p8(player), 4));
    if (!(u32(at<be<u16>>(o, 0x2c)) & 0x4000)) {
        at<be<u16>>(o, 0x2c) = 0x4000;
        reinterpret_cast<bep<void>*>(o + 0x48)->operator=(reinterpret_cast<void*>(scr_medusa_head_update_release2));
        g_0058db98 = s32(g_0058db98) + 1;
        if (s32(g_0058db98) == 1) {
            if (u8* view = engine::vcall<u8*>(c, 12)) {
                u8* in = p8(w(c, 4));
                u8* m = in + 0x20;
                if (s16(u16(at<be<u16>>(in, 0x60))) != -1) {
                    if (u64(at<be<u64>>(in, 0x68)) != u64(engine::g_xform_stamp))
                        engine::node_update_world(reinterpret_cast<engine::WorldNode*>(in), engine::g_xform_stamp);
                    m = in + 0x70;
                }
                const f32 x = f(m, 0x20), y = f(m, 0x24), z = f(m, 0x28);
                at<be<u32>>(view, 0x2c) = 0u;
                f(view, 0x20) = -x;
                f(view, 0x24) = -y;
                f(view, 0x28) = -z;
            }
            hero_bank_push2(player, "NB_MedusaBank");
        }
    }
    const u32 fl = w(c, 0x364);
    if (!(fl & 1)) std::memset(c + 0x2e0, 0, 0x10);
    at<be<u32>>(c, 0x364) = w(c, 0x364) | 1u;
}

// @gow2 0011906c  the Medusa beam's two cones from the magic's level row (GBL +0xe8, 0x4c a row by hero item 0x10):
// for the rows' (+0, +4, +8) and (+0x18, +0x1c, +0x20) the slope k = (far - near) / length, the cosine of its angle
// into the state's +0x2c / +0x34 and near / k into +0x30 / +0x38; the state's +8 cleared. (The PS3 passes the
// creature, unused.)
void medusa_beam_cones2(u8*) {
    const u32 lv = hero_item_byte2(0x10);
    u8* row = rel12(p8(u32(g_00576790)) + 0xe8) + lv * 0x4c;
    // (0x58db78 +0x2c.. is 0x58dba0 +4.. here: the storage is split at the known globals)
    u8* cone = reinterpret_cast<u8*>(&g_0058dba0) + 4;
    f32 k = (f32(f(row, 8)) - f32(f(row, 4))) / f32(f(row, 0));
    f(cone, 0) = math::sin_cos(math::atan_poly(k), 1);
    f(cone, 4) = f32(f(row, 4)) / k;
    k = (f32(f(row, 0x20)) - f32(f(row, 0x1c))) / f32(f(row, 0x18));
    f(cone, 8) = math::sin_cos(math::atan_poly(k), 1);
    at<be<u32>>(g_0058db78, 8) = 0u;
    f(cone, 0xc) = f32(f(row, 0x1c)) / k;
}

}  // namespace gowc::game
