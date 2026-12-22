// SuperMedo God of War Collection PC - decompiled GOW2: SCR_OlympusOrbs and SCR_OlympusSphere (registered in
// tmove2.cpp, scripts_register_11e460). The Blade of Olympus charge gives orbs from the hero while it fills; its
// sphere drains the orbs of what it touches and knocks it away.
#include <bit>
#include <cmath>
#include <cstring>

#include "gow1/engine/c4_object.h"
#include "gow1/engine/object.h"

extern "C" {
extern gowc::u8 g_0058dc1c[0x10];         // +0 the SCR_OlympusSphere scripts running, +4 the sphere's instance, +0xc the
                                          // orbs SCR_OlympusOrbs gave in this run
extern gowc::be<gowc::f32> g_0058dc2c;    // the sphere's time to its next hit
extern gowc::be<gowc::u32> g_00577518;    // the object handle table (12-byte entries from +8: handle, live, object)
extern gowc::be<gowc::f32> g_0056baf0;    // the frame step (60ths)
extern gowc::be<gowc::f32> g_0056bafc[];  // the time-scale groups' rates
extern gowc::be<gowc::u32> g_00576790;    // the "GBL_Global" block (+0xec a self-relative offset (top 20 bits) to rows)
extern gowc::be<gowc::u32> g_00577968;    // the player (+4 its creature)
}

namespace gowc::engine {
struct WorldNode;
struct Model;
struct WorldLevel;
bool node_update_world(WorldNode* n, u64 stamp);   // 0x24b408
extern be<u64> g_xform_stamp;                      // 0x56b8b0
Instance* instance_from_name2(const char* name);                    // 0x24ee58 (instance2.cpp)
void instance_def_release2(Instance* in);                           // 0x24ea98 (instance_put2.cpp)
void instance_attach2(Instance* in, Instance* child, s32 joint);    // 0x24caa0 (instance2.cpp)
void instance_set_time_group2(Instance* in, s16 group);             // 0x24c484 (instance2.cpp)
void model_update(Model* m, u64 stamp);                             // 0x25881c (gow2/engine/model.cpp)
}
namespace gowc::render {
void mat4_mul(engine::Mat4* out, const engine::Mat4* a, const engine::Mat4* b);   // 0x2b7cc0
void mat4_inverse_affine(engine::Mat4* out, const engine::Mat4* in);             // 0x2b8294
}
namespace gowc::orb {
void orb_emitter_spawn2(u8* em, u8* from, engine::Vec4 at, engine::Vec4 to, u32 no_weapon);   // 0xc5c04 (orb2.cpp)
void actor_orbs_trickle2(u8* c, u32 target);                                                    // 0x62d3c (orb2.cpp)
}

namespace gowc::game {
u8 hero_item_byte2(u32 item);   // 0x89a50 (hero_stats2.cpp)
u8* hit_volumes_tied2(u8* hv);  // 0xe4f54 (move_events2.cpp)
engine::WorldLevel* level_sub_weapon_olympus2();   // 0x11e61c (hero_stats2.cpp)
s32 model_find_joint2(engine::Model* m, u32 hash);  // 0x256c6c (creature2.cpp)
s32 targets_gather2(f32 radius, u8* obj, u32 cat, u8* owner, s32 spheres);   // 0x91edc (lightning_bolts2.cpp)
be<u32>* target_handle2(be<u32>* out, u8* player, s32 i);                    // 0x89e14 (lightning_bolts2.cpp)
f32 hv_take_hit2(f32 dmg, u8* hv, u32 r4, u32 attacker, s32 move, s32 cls, u32 want, engine::Vec4 push, u32 team,
                 u32 flags);                                                 // 0xeeeac (combat_contact2.cpp)
void combat_push_apply2(u8* hv, engine::Vec4 line, const be<u16>* push);     // 0xe8b14 (combat_contact2.cpp)
engine::WorldLevel* level_sub_weapon_olympus2();   // 0x11e61c (hero_stats2.cpp)
s32 model_find_joint2(engine::Model* m, u32 hash);  // 0x256c6c (creature2.cpp)
s32 targets_gather2(f32 radius, u8* obj, u32 cat, u8* owner, s32 spheres);   // 0x91edc (lightning_bolts2.cpp)
be<u32>* target_handle2(be<u32>* out, u8* player, s32 i);                    // 0x89e14 (lightning_bolts2.cpp)
f32 hv_take_hit2(f32 dmg, u8* hv, u32 r4, u32 attacker, s32 move, s32 cls, u32 want, engine::Vec4 push, u32 team,
                 u32 flags);                                                 // 0xeeeac (combat_contact2.cpp)
void combat_push_apply2(u8* hv, engine::Vec4 line, const be<u16>* push);     // 0xe8b14 (combat_contact2.cpp)
void actor_orbs_trickle2(u8* c, u32 target);                                 // 0x62d3c (orb2.cpp)

namespace {
be<u32>& w(void* base, u32 off) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(base) + off); }
f32 f(const void* base, u32 off) { return *reinterpret_cast<const be<f32>*>(static_cast<const u8*>(base) + off); }
u8* p8(u32 a) { return ptr<u8>(a); }
// a self-relative word (no shift): its address plus its value; 0 stays 0
u8* rel(u8* slot) {
    const u32 v = w(slot, 0);
    return v ? ptr<u8>(addr_of(slot) + v) : nullptr;   // (32-bit wrap: offsets may be negative)
}
// a 20-bit self-relative offset (the word's top 20 bits; 0: none)
u8* rel12(u8* slot) {
    const u32 v = w(slot, 0);
    return v ? slot + (s32(v) >> 12) : nullptr;
}
// a half float (2^-112 scaled; no infinities)
f32 half(const u8* p) {
    const u32 h = u16(*reinterpret_cast<const be<u16>*>(p));
    return std::bit_cast<f32>(((h & 0x8000u) << 16) | ((h & 0x7fffu) << 13)) / std::bit_cast<f32>(0x07800000u);
}
// a node's matrix: its world one (brought up to date) when it hangs on a joint, else its own
const u8* node_matrix(u8* n) {
    if (s16(u16(*reinterpret_cast<be<u16>*>(n + 0x60))) == -1) return n + 0x20;
    if (u64(*reinterpret_cast<be<u64>*>(n + 0x68)) != u64(engine::g_xform_stamp))
        engine::node_update_world(reinterpret_cast<engine::WorldNode*>(n), engine::g_xform_stamp);
    return n + 0x70;
}
}  // namespace

// @gow2 0011e87c  SCR_OlympusOrbs's run: on its first run (+0x2c without 0x4000) +0x2c becomes 0x4000 and the count
// (0x58dc28) 0. The emitter is the hero's Blade of Olympus row (GBL_Global +0xec rows of 0x28, by hero item 0x11):
// +0x1c with health (of the hero's tied volumes' actor) >= 200, +0x20 >= 100, else +0x24. The animation's progress
// (+0x68's anim: time +0xc over the clip length (+0x3c -> +0x14; none: 0), clamped 0..1) between the template's
// halves +4 and +6 (+0x6c), clamped 0..1, x 60 is how many orbs there should be by now; each one missing comes from
// 8 x the hero's slot-24 value above his place, aimed at his place. Checked against the asm.
void scr_olympus_orbs2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    be<s32>& count = *reinterpret_cast<be<s32>*>(g_0058dc1c + 0xc);
    if (!(u16(*reinterpret_cast<be<u16>*>(o + 0x2c)) & 0x4000)) {
        *reinterpret_cast<be<u16>*>(o + 0x2c) = 0x4000;
        count = 0;
    }
    const u32 lv = hero_item_byte2(0x11);
    u8* rows = rel12(p8(u32(g_00576790)) + 0xec);   // PS3 0x11e90c srawi 0xc (issue #51: the unshifted offset gave no emitter)
    u8* row = rows + lv * 0x28;
    u8* c = p8(w(p8(u32(g_00577968)), 4));
    const f32 health = f(hit_volumes_tied2(p8(w(c, 0x1c0))), 0x170);
    u8* em = health >= 200.0f ? rel(row + 0x1c) : health >= 100.0f ? rel(row + 0x20) : rel(row + 0x24);
    u8* anim = p8(w(p8(w(o, 0x68)), 4));
    f32 len = 0.0f;
    if (const u32 clip = w(anim, 0x3c)) len = f(p8(clip), 0x14);
    f32 t = f(anim, 0xc) / len;
    if (!(t > 0.0f)) t = 0.0f;
    else if (!(t < 1.0f)) t = 1.0f;
    const u8* tp = p8(w(o, 0x6c));
    const f32 a = half(tp + 4), b = half(tp + 6);
    f32 k = (t - a) / (b - a);
    f32 want;
    if (!(k > 0.0f)) want = 0.0f * 60.0f;
    else if (k < 1.0f) want = k * 60.0f;
    else want = 60.0f;
    while (f32(s32(count)) < want) {
        u8* node = p8(w(c, 4));
        const u8* m = node_matrix(node);
        const f32 x = f(m, 0x30), y = f(m, 0x34), z = f(m, 0x38), ww = f(m, 0x3c);
        const f32 r = engine::vcall<f32>(c, 24);
        const f32 r0 = r * 0.0f;
        const engine::Vec4 at{r0 + x, std::fmaf(r, 8.0f, y), r0 + z, r0 + ww};
        const u8* m2 = node_matrix(p8(w(c, 4)));
        const engine::Vec4 to{f(m2, 0x30), f(m2, 0x34), f(m2, 0x38), f(m2, 0x3c)};
        orb::orb_emitter_spawn2(em, node, at, to, 0);
        count = s32(count) + 1;
    }
}

namespace {
using VFn = void (*)();
u8* handle_obj(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
    return u32(w(e, 0)) == h ? p8(w(e, 8)) : nullptr;
}
// a slot that returns a vector: the PS3 passes the result's address first (r3), then the object
template <class... A>
void vcall_out(void* o, u32 slot, be<f32>* out, A... a) {
    auto* vt = ptr<const VFn>(u32(w(o, 0)));
    reinterpret_cast<void (*)(be<f32>*, void*, A...)>(vt[slot])(out, o, a...);
}
template <class R, class... A>
R vcall(void* o, u32 slot, A... a) {
    auto* vt = ptr<const VFn>(u32(w(o, 0)));
    return reinterpret_cast<R (*)(void*, A...)>(vt[slot])(o, a...);
}

// @gow2 0006215c  1 when none of the actor's orb kinds (+0x1cc count, s8) has any left (+0x1cd.. bytes)
u32 actor_orbs_gone2(const u8* c) {
    const s32 n = s32(s8(c[0x1cc]));
    for (s32 i = 0; i < n; ++i)
        if (c[0x1cd + i]) return 0;
    return 1;
}

// @gow2 0011e4ac  SCR_OlympusSphere's release: the last script out puts the sphere's instance back
void scr_olympus_sphere_release2(u8*) {
    const u32 n = u32(w(g_0058dc1c, 0)) - 1;
    w(g_0058dc1c, 0) = n;
    if (n != 0) return;
    if (const u32 in = w(g_0058dc1c, 4)) {
        engine::instance_def_release2(ptr<engine::Instance>(in));
        w(g_0058dc1c, 4) = n;
    }
}

// the first handle of the instance's owner ring (+0xf4) that is an object handle (top bits clear; none: 0)
u32 first_object_owner(u8* in) {
    const u32 head = w(in, 0xf4);
    if (!head) return 0u;
    for (u32 n = w(p8(head), 0); n != head; n = w(p8(n), 0))
        if (!(u32(w(p8(n), 8)) & 0xe0000000u)) return w(p8(n), 8);
    return 0u;
}
}  // namespace

// @gow2 0011ec84  SCR_OlympusSphere's run (runs on), in the sub-weapon level: the hero's Blade of Olympus row
// (GBL_Global +0xec rows of 0x28 by hero item 0x11). The first script in makes "goOlympusSphere" (time group 2) and
// hangs it on the hero's instance (joint -3) at the row's joint (+0xc) as seen from the hero. Each target in the
// row's radius (+8, category 2) that still has orbs and whose aim point (slot 32) is within 16 x (radius + its own
// size, slot 25) of the hero: when the hit timer is out it is hit (no damage, move s8 +0x10, team 1) and pushed away
// from the hero (the halves at +0x12); then its orbs trickle out to the hero's first owner handle. The timer restarts
// at 1 / s8 +0x18 seconds and runs down (time group 2). Checked against the asm.
void scr_olympus_sphere2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    {
        auto* hdr = reinterpret_cast<engine::ObjHdr*>(reinterpret_cast<u8*>(level_sub_weapon_olympus2()) + 4);
        engine::ObjClass* c = engine::obj_class_of(hdr);
        c->vt->slot_40(c, hdr);
    }
    u8* pl = p8(u32(g_00577968));
    const u32 lv = hero_item_byte2(0x11);
    u8* row = rel12(p8(u32(g_00576790)) + 0xec) + lv * 0x28;
    if (!(u16(*reinterpret_cast<be<u16>*>(o + 0x2c)) & 0x4000)) {
        *reinterpret_cast<be<u16>*>(o + 0x2c) = 0x4000;
        *reinterpret_cast<bfn<void(u8*)>*>(o + 0x48) = scr_olympus_sphere_release2;
        w(g_0058dc1c, 0) = u32(w(g_0058dc1c, 0)) + 1;
        if (u32(w(g_0058dc1c, 0)) == 1) {
            u8* hin = p8(w(p8(w(pl, 4)), 4));
            auto* model = ptr<engine::Model>(u32(w(hin, 0xfc)));
            const s32 j = model_find_joint2(model, w(row, 0xc));
            if (u64(*reinterpret_cast<be<u64>*>(reinterpret_cast<u8*>(model) + 0x40)) != u64(engine::g_xform_stamp))
                engine::model_update(model, engine::g_xform_stamp);
            const auto* jw = ptr<engine::Mat4>(u32(w(reinterpret_cast<u8*>(model), 0x54)) + (u32(j) << 6));
            engine::Mat4 inv, m;
            render::mat4_inverse_affine(&inv, reinterpret_cast<const engine::Mat4*>(hin + 0x20));
            render::mat4_mul(&m, jw, &inv);
            engine::Instance* sp = engine::instance_from_name2("goOlympusSphere");
            w(g_0058dc1c, 4) = addr_of(sp);
            engine::instance_set_time_group2(sp, 2);
            u8* si = p8(w(g_0058dc1c, 4));
            std::memcpy(si + 0x20, &m, sizeof m);
            engine::g_xform_stamp = u64(engine::g_xform_stamp) + 1;
            *reinterpret_cast<be<u64>*>(si + 0x68) =
                s16(u16(*reinterpret_cast<be<u16>*>(si + 0x60))) == -1 ? u64(engine::g_xform_stamp) : 0u;
            engine::instance_attach2(ptr<engine::Instance>(addr_of(hin)), ptr<engine::Instance>(addr_of(si)), -3);
            g_0058dc2c = 0.0f;
        }
    }
    const f32 radius = f(row, 8);
    const s32 n = targets_gather2(radius, pl, 2, nullptr, 0);
    for (s32 i = 0; i < n; ++i) {
        be<u32> h;
        target_handle2(&h, pl, i);
        u8* c = handle_obj(h);
        if (!c || actor_orbs_gone2(c)) continue;
        be<f32> aim[4];
        vcall_out(c, 32, aim, 1u);
        const f32 size = vcall<f32>(c, 25);
        const u8* hm = node_matrix(p8(w(p8(w(pl, 4)), 4)));
        const f32 dx = f32(aim[0]) - f(hm, 0x30), dy = f32(aim[1]) - f(hm, 0x34), dz = f32(aim[2]) - f(hm, 0x38);
        if (!((radius + size) * 16.0f > std::sqrt(dx * dx + dy * dy + dz * dz))) continue;
        if (f32(g_0058dc2c) <= 0.0f) {
            if (u8* hv = p8(w(c, 0x1c0))) {
                hv_take_hit2(0.0f, hv, 0u /* (the PS3 leaves the r4 of the last call) */, 0u, s32(s8(row[0x10])), -1,
                             0u, engine::Vec4{0.0f, 0.0f, 0.0f, 0.0f}, 1u, 0u);
                const u8* tm = node_matrix(p8(w(c, 4)));
                const f32 tx = f(tm, 0x30), ty = f(tm, 0x34), tz = f(tm, 0x38), tw = f(tm, 0x3c);
                const u8* pm = node_matrix(p8(w(p8(w(pl, 4)), 4)));
                f32 x = tx - f(pm, 0x30), y = ty - f(pm, 0x34), z = tz - f(pm, 0x38);
                const f32 len = std::sqrt(x * x + y * y + z * z);
                if (len != 0.0f) {
                    const f32 k = 1.0f / len;
                    x *= k;
                    y *= k;
                    z *= k;
                }
                combat_push_apply2(hv, engine::Vec4{x, y, z, tw - f(pm, 0x3c)},
                                   reinterpret_cast<const be<u16>*>(row + 0x12));
            }
        }
        orb::actor_orbs_trickle2(c, first_object_owner(p8(w(p8(w(pl, 4)), 4))));
    }
    f32 t = g_0058dc2c;
    if (t <= 0.0f) {
        t = 1.0f / f32(s32(s8(row[0x18])));
        g_0058dc2c = t;
    }
    g_0058dc2c = t - f32(g_0056bafc[2]) * f32(g_0056baf0);
    engine::ObjClass* c22 = engine::obj_class_by_index(22);
    c22->vt->slot_44(c22);
}

}  // namespace gowc::game
