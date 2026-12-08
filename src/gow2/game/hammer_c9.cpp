// SuperMedo God of War Collection PC - decompiled GOW2: the Hammer's souls: the soul release
// (0x110f5c), SCR_HammerSouls' run and hero state bit 0x800's frame: the soul spawner 0x110aa0, a soul's
// death 0x111384 and frame 0x112010, the Hammer handle's frame 0x11226c. Each checked against the asm.
//
// A soul slot (0x48 bytes): +0 its place, +0x10 its offset on the circle, +0x20 its release point, +0x24 its
// instance, +0x28 its target's handle, +0x2c / +0x34 times (+0x34 its age), +0x30 its life, +0x38..+0x40 three
// angles, +0x44 bit 0 live.
//
// The Hammer block g_0058d7f4: +0x24 eight 0x48-byte soul slots, +0x240 the time since the last release, +0x244 its
// class-4 handle object, +0x24c set while the hero's health is high and a release was tried.
// The Hammer's GBL rows (GBL +0xe4, self-relative, 0x14 bytes each, by the hero's Hammer level, item 0xf): +4 the
// souls a release spawns, +5 the releases a second, +0xc the release points (self-relative, 0x28 bytes each), +0x10
// bit 0 on: releases at high health.
#include "gowc/types.h"
#include <cmath>
#include <cstdint>
#include <cstring>
#include "gow1/core/trig.h"
#include "gow1/engine/model.h"
#include "gow1/engine/model_obj.h"
#include "gow2/game/effect_handle2.h"
#include "gow1/engine/c4_object.h"
#include "gow1/engine/object.h"
#include "gow1/engine/world_level.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577968;    // the player
extern gowc::be<gowc::u32> g_00576790;    // the "GBL_Global" block
extern gowc::u8 g_0058d7f4[0x24c];        // the Hammer sub-weapon (hero_stats2.cpp)
extern gowc::be<gowc::f32> g_0056baf0;    // the frame step (60ths)
extern gowc::be<gowc::f32> g_0056bafc[3]; // the time-scale groups' rates
extern gowc::be<gowc::u32> g_00577658;    // the hero state flags
extern gowc::be<gowc::u32> g_007eec74[];  // the instances' child-list slots by class
}

namespace gowc::engine {
Instance* instance_from_name2(const char* name);           // 0x24ee58 (instance2.cpp)
void instance_set_time_group2(Instance* in, s16 group);    // 0x24c484 (instance2.cpp)
void instance_def_release2(Instance* in);                  // 0x24ea98 (instance_put2.cpp)
}  // namespace gowc::engine

namespace gowc::orb {
FxHandle2* fx_handle_alloc2(u8* level);                    // 0xc683c (effect_handle2.cpp)
void fx_handle_construct_named_at2(FxHandle2* h, const char* name, u32 flags, engine::Mat4 m, engine::Instance* parent,
                                   s32 joint);             // 0xc7ad4 (effect_handle2.cpp)
}  // namespace gowc::orb

namespace gowc::game {
void hammer_soul_flight_c11(u8* s);   // 0x1114a0 (hammer_c11.cpp)
s32 model_find_joint2(engine::Model* m, u32 hash);         // 0x256c6c (creature2.cpp)
s32 targets_gather2(f32 radius, u8* obj, u32 cat, u8* owner, s32 spheres);   // 0x91edc (lightning_bolts2.cpp)
be<u32>* target_handle2(be<u32>* out, u8* player, s32 i);  // 0x89e14 (lightning_bolts2.cpp)
void hammer_clear_c7(engine::C4Obj*);                      // 0x1107d8 (vslots_c7.cpp)
void hammer_souls_spawn_c10(u8* point, s32 slots);
void hammer_frame_c10(engine::C4Obj* co);
u8 hero_item_byte2(u32 item);                    // 0x89a50 (hero_stats2.cpp)
engine::WorldLevel* level_sub_weapon_hammer2();  // 0x110964 (hero_stats2.cpp)
engine::ObjHdr* c4_handle_create2(u16 f1e, void* cb);   // (game_init.cpp)

namespace {
be<u32>& w(void* base, u32 off) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(base) + off); }
be<f32>& f(void* base, u32 off) { return *reinterpret_cast<be<f32>*>(static_cast<u8*>(base) + off); }
u8* p8(u32 a) { return ptr<u8>(a); }
u8* rel12(u8* at_) {
    const u32 v = w(at_, 0);
    return v ? at_ + (s32(v) >> 12) : nullptr;
}
// fctiwz: toward zero, saturating (NaN gives the most negative)
s32 fctiwz(f32 v) {
    if (!(v > -2147483648.0f)) return INT32_MIN;
    if (v >= 2147483648.0f) return INT32_MAX;
    return s32(v);
}
// the GBL row of the hero's Hammer level (no table: the PS3 reads from address 0)
u8* hammer_row() {
    const u32 lv = hero_item_byte2(0xf);
    return rel12(p8(u32(g_00576790)) + 0xe4) + lv * 0x14;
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
// a new stamp after a local matrix change; the node keeps it only without a joint (+0x60 -1)
void node_touched(u8* in) {
    engine::g_xform_stamp = u64(engine::g_xform_stamp) + 1;
    const bool own = s16(*reinterpret_cast<be<u16>*>(in + 0x60)) == -1;
    *reinterpret_cast<be<u64>*>(in + 0x68) = own ? u64(engine::g_xform_stamp) : u64(0);
}
}  // namespace

// @gow2 00110f5c  a Hammer soul release at point `index`. `at_health` (the hero's frame): only when the row allows
// it, the hero's health (+8 +0xf4) is at least 0.8 (else the try flag is cleared), not tried yet, and a release
// is due (1 / the row's rate not past the timer). The sub-weapon level's object is told (slot 0x40), the row's
// souls spawned at the point, the Hammer's class-4 handle made and activated the first time; class 22's slot 0x44.
void hammer_souls_release_c9(u32 at_health, s32 index) {
    u8* h = g_0058d7f4;
    if (at_health) {
        u8* pl = p8(u32(g_00577968));
        u8* row = hammer_row();
        if (!(row[0x10] & 1)) return;
        if (!(f32(f(p8(w(pl, 8)), 0xf4)) >= 0.8f)) {
            w(h, 0x24c) = 0u;
            return;
        }
        if (w(h, 0x24c)) return;
        w(h, 0x24c) = 1u;
        if (1.0f / f32(s8(row[5])) > f32(f(h, 0x240))) return;
    }
    auto* hd = ptr<engine::ObjHdr>(addr_of(level_sub_weapon_hammer2()) + 4);
    engine::ObjClass* lc = engine::obj_class_of(hd);
    lc->vt->slot_40(lc, hd);
    u8* row = hammer_row();
    hammer_souls_spawn_c10(rel12(row + 0xc) + index * 0x28, s8(row[4]));
    if (!w(h, 0x244)) {
        engine::ObjHdr* o = c4_handle_create2(0x1000, reinterpret_cast<void*>(hammer_frame_c10));
        w(h, 0x244) = addr_of(o);
        engine::ObjClass* m = engine::obj_class_of(o);
        m->vt->activate(m, o);
    }
    engine::ObjClass* c22 = engine::class_by_type(22);
    c22->vt->slot_44(c22);
}

// @gow2 0011129c  SCR_HammerSouls' run: a release at the record's point (+0x10, a float), at high health when the
// record's +0x14 bit 0 is on (the script then keeps running), else at once and the script ends
void scr_hammer_souls_c9(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    u8* rec = p8(w(o, 0x6c));
    const u32 bit = rec[0x14] & 1;
    hammer_souls_release_c9(bit, fctiwz(f(rec, 0x10)));
    if (!bit) *reinterpret_cast<be<s16>*>(o + 0x2a) = s16(-1);
}

// @gow2 00111308  hero state bit 0x800's frame: the release timer runs (time group 2); when every move on the hero's
// hit volumes has record flag 8 (or there are none), a high-health release at point 0
void hammer_souls_frame_c9() {
    u8* h = g_0058d7f4;
    f(h, 0x240) = std::fmaf(g_0056bafc[2], g_0056baf0, f(h, 0x240));
    u8* hv = p8(w(p8(w(p8(u32(g_00577968)), 4)), 0x1c0));
    u8* head = hv + 0xa8;
    u32 flags = 8;
    for (u8* n = p8(w(head, 0)); n != head; n = p8(w(n, 0))) flags &= p8(w(p8(w(n, 8)), 0x6c))[4];
    if (!flags) return;
    hammer_souls_release_c9(1, 0);
}


// @gow2 00110aa0  the souls spawned at release point `point` (0x28 bytes: +0 the souls it takes, +4 the hero joint's
// name hash, +0xc a soul's life, +0x18 its circle's radius). The release timer is reset. Each of the first `slots`
// slots that is free gets a "goHammerSoul" instance (none: the rest stop) until the point has its souls: time group
// 2, its class-4 child's +0x50 +0x20 cleared, life 100 (+0x30), the point kept (+0x20), no target (+0x28), its
// times 0 (+0x2c / +0x34), placed at the joint (+0, and its instance with the hero's matrix there), its three angles
// (+0x38..+0x40) the soul's share of the circle, +0x10 / +0x18 its place on that circle (sin, cos), live (+0x44 1);
// its class switches it off and on
void hammer_souls_spawn_c10(u8* point, s32 slots) {
    u8* pl = p8(u32(g_00577968));
    const s32 count = s8(point[0]);
    u8* hero = p8(w(pl, 4));
    auto* model = ptr<engine::Model>(u32(w(p8(w(hero, 4)), 0xfc)));
    const s32 j = model_find_joint2(model, w(point, 4));
    u8* h = g_0058d7f4;
    f(h, 0x240) = 0.0f;
    if (u64(model->stamp) != u64(engine::g_xform_stamp)) engine::model_update(model, engine::g_xform_stamp);
    u8* jm = reinterpret_cast<u8*>(model->world_joints.get()) + s32(j) * 64;
    const f32 jx = f(jm, 0x30), jy = f(jm, 0x34), jz = f(jm, 0x38), jw = f(jm, 0x3c);
    s32 made = 0;
    for (s32 i = 0; i < slots; ++i) {
        u8* s = h + i * 0x48;
        if (w(s, 0x24) || count <= made) continue;
        engine::Instance* in = engine::instance_from_name2("goHammerSoul");
        w(s, 0x24) = addr_of(in);
        if (!in) return;
        engine::instance_set_time_group2(in, 2);
        u8* ib = reinterpret_cast<u8*>(in);
        if (const u32 link = w(ib + s32(u32(g_007eec74[4])) * 4 + 0xb0, 8)) {
            // (the PS3 stores the slot's old instance word, 0 here)
            if (const u32 c4 = link - 0x14) w(p8(w(p8(c4), 0x50)), 0x20) = 0u;
        }
        f(s, 0x30) = 100.0f;
        w(s, 0x28) = 0u;
        w(s, 0x20) = addr_of(point);
        f(s, 0x2c) = 0.0f;
        f(s, 0x34) = 0.0f;
        f(s, 0) = jx;
        f(s, 4) = jy;
        f(s, 8) = jz;
        f(s, 0xc) = jw;
        const engine::Mat4 m = *xform_of(p8(w(hero, 4)));
        const f32 share = 6.2831855f / f32(count);
        const f32 ang = share * f32(i);
        ++made;
        u8* nb = p8(w(s, 0x24));
        set_row(nb + 0x20, m.m[0], m.m[1], m.m[2], m.m[3]);
        set_row(nb + 0x30, m.m[4], m.m[5], m.m[6], m.m[7]);
        set_row(nb + 0x40, m.m[8], m.m[9], m.m[10], m.m[11]);
        set_row(nb + 0x50, jx, jy, jz, jw);
        node_touched(nb);
        f(s, 0x38) = ang;
        f(s, 0x3c) = ang;
        f(s, 0x40) = ang;
        const f32 c = math::sin_cos(ang, 1);
        const f32 sn = math::sin_cos(ang, 0);
        const f32 r = f(point, 0x18);
        f(s, 0x10) = sn * r;
        f(s, 0x18) = c * r;
        f(s, 0x1c) = r * 0.0f;
        f(s, 0x14) = r * 0.0f;
        w(s, 0x44) = 1u;
        auto* hd = reinterpret_cast<engine::ObjHdr*>(nb);
        engine::ObjClass* oc = engine::obj_class_of(hd);
        oc->vt->deactivate(oc, hd);
        oc = engine::obj_class_of(hd);
        oc->vt->activate(oc, hd);
    }
}

// @gow2 00111384  a soul gone: its instance (when there is one) leaves a "goHammerSoulDeath" effect at its local
// matrix (class 22's level) and is released; the slot is free and not live
void hammer_soul_die_c10(u8* s) {
    if (const u32 iv = w(s, 0x24)) {
        engine::Mat4 m;
        std::memcpy(&m, p8(iv) + 0x20, sizeof m);
        engine::ObjClass* c22 = engine::class_by_type(22);
        orb::FxHandle2* fx = orb::fx_handle_alloc2(p8(c22->vt->slot_48(c22)));
        orb::fx_handle_construct_named_at2(fx, "goHammerSoulDeath", 0, m, nullptr, -1);
        engine::instance_def_release2(ptr<engine::Instance>(u32(w(s, 0x24))));
    }
    w(s, 0x24) = 0u;
    w(s, 0x44) = u32(w(s, 0x44)) & ~1u;
}

// @gow2 00112010  a live soul's frame (time group 2): its age (+0x34) grows, past its point's life (+0xc) it stops
// being live; its three angles turn (pi/2, 4pi/3 and 17pi/18 a second; past 2pi back to 0) and it bobs around the
// hero: x / z 48 x the sines of the first / third, y 16 x the second's above 32 over the hero's place; then its
// flight (0x1114a0)
void hammer_soul_frame_c10(u8* s) {
    if (!w(s, 0x24)) return;
    const f32 rate = f32(g_0056bafc[2]) * f32(g_0056baf0);
    const f32 age = rate + f32(f(s, 0x34));
    f(s, 0x34) = age;
    if (f32(f(p8(w(s, 0x20)), 0xc)) < age) w(s, 0x44) = u32(w(s, 0x44)) & ~1u;
    const f32 two_pi = 6.2831855f;
    f32 a = std::fmaf(rate, 1.5707964f, f(s, 0x38));
    if (a > two_pi) a = 0.0f;
    f(s, 0x38) = a;
    f32 b = std::fmaf(rate, 4.1887903f, f(s, 0x3c));
    if (b > two_pi) b = 0.0f;
    f(s, 0x3c) = b;
    f32 c = std::fmaf(rate, 2.9670596f, f(s, 0x40));
    if (c > two_pi) c = 0.0f;
    f(s, 0x40) = c;
    const f32 sa = math::sin_cos(a, 0);
    const f32 sb = math::sin_cos(f(s, 0x3c), 0);
    const f32 sc = math::sin_cos(f(s, 0x40), 0);
    const engine::Mat4& m = *xform_of(p8(w(p8(w(p8(u32(g_00577968)), 4)), 4)));
    f(s, 0xc) = f32(m.m[15]) + 0.0f;
    f(s, 8) = std::fmaf(sc * 3.0f, 16.0f, f32(m.m[14]));
    f(s, 0) = std::fmaf(sa * 3.0f, 16.0f, f32(m.m[12]));
    f(s, 4) = std::fmaf(sb, 16.0f, 16.0f + 16.0f) + f32(m.m[13]);
    hammer_soul_flight_c11(s);
}

// @gow2 0011226c  the Hammer handle's frame (class-4 callback): its release is hammer_clear_c7. Unless the Hammer is
// held off (+0x248), the first frame sets its +0x2c to 0x4000; the targets in the row's range (+8) are gathered and
// handed round the live souls that have none (+0x28); every live soul runs its frame, the others are let go. With no
// live soul, or none of the hero state flags 0x7c00, the handle ends (+4 |= 3)
void hammer_frame_c10(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    *reinterpret_cast<bfn<void(engine::C4Obj*)>*>(o + 0x48) = hammer_clear_c7;
    u8* h = g_0058d7f4;
    if (!w(h, 0x248)) {
        auto& f2c = *reinterpret_cast<be<u16>*>(o + 0x2c);
        if (!(u16(f2c) & 0x4000)) f2c = u16(0x4000);
        u8* pl = p8(u32(g_00577968));
        u8* row = hammer_row();
        const s32 n = targets_gather2(f(row, 8), pl, 2, nullptr, 0);
        if (n > 0) {
            s32 k = 0;
            for (s32 i = 0; i < 8; ++i) {
                u8* s = h + i * 0x48;
                if (!(u32(w(s, 0x44)) & 1)) continue;
                be<u32> t;
                target_handle2(&t, pl, k);
                ++k;
                if (!w(s, 0x28)) w(s, 0x28) = u32(t);
                if (k >= n) k = 0;
            }
        }
        s32 live = 0;
        for (s32 i = 0; i < 8; ++i) {
            u8* s = h + i * 0x48;
            if (u32(w(s, 0x44)) & 1) {
                hammer_soul_frame_c10(s);
                ++live;
            } else {
                hammer_soul_die_c10(s);
            }
        }
        if (live && (u32(g_00577658) & 0x7c00)) return;
    }
    auto& f4 = *reinterpret_cast<be<u16>*>(o + 4);
    f4 = u16(u16(f4) | 3);
}

}  // namespace gowc::game
