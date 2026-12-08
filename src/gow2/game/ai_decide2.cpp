// SuperMedo God of War Collection PC - decompiled GOW2: the enemy AI's decisions. GOW1 walked
// decision trees of DtScript leaves (src/gow1/foe/decision_tree.cpp); GOW2's AI keeps a decision block at its +0x10:
// +0 the tree (its +0 the root node, self-relative), +4 the action it took (pending until the creature is free again),
// +8 the leaf it picked. A node is {kind byte (0: a test, 1: a leaf), +4 the test (self-relative), +8 / +0xc the
// nodes after a true / false answer (self-relative)}. A test is {+0 the condition's index in the AI function table
// (0x570330, 35 entries of 16 bytes: +0xc the kind of its answer), +1 the comparison, +4 the value (a float)}. A leaf
// holds its actions at +4 (count in the low 12 bits, the list self-relative in the top 20). An action is {+0 its kind
// (0: a move set), +4 its weight, +8 its tests (like a leaf's actions), +0xc / +0xe the distance range (half floats,
// in 16ths), +0x10 / +0x12 its shares of the target's fight counts, +0x14 the creature's action pause, +0x16 a pause
// shared by all AIs (half floats, scaled by the difficulty), +0x18 the move set (self-relative)}.
#include <cmath>
#include <cstring>

#include "gowc/types.h"
#include "gow1/core/trig.h"
#include "gow1/engine/object.h"
#include "gow1/core/trig.h"
#include "gow1/engine/object.h"
#include "gow1/engine/util_rng.h"

extern "C" {
extern gowc::u8 g_00570330[0x250];        // the AI function table (unit_inits.cpp); +0x250 (0x570580) the shared pause
extern gowc::be<gowc::f32> g_00570580;    // the shared pause (counted down by the first AI to think each frame)
extern gowc::be<gowc::u32> g_00577968;   // the player
extern gowc::be<gowc::u32> g_00577518;   // the object handle table
extern gowc::be<gowc::u32> g_00577968;   // the player
extern gowc::be<gowc::u32> g_00577518;   // the object handle table
}

extern "C" {
extern gowc::be<gowc::u32> g_00821fc8[2];   // the frame registry; +4 the level list (slot 20: a level by its id)
}

namespace gowc::game {
u8* difficulty_row2();   // GBL_Global +0xc4 row of the difficulty (creature2.cpp)
s32 sphere_in_view2(engine::Vec4 s);              // 0x8a670 (follow_cam2.cpp)
u32 held_target2();                               // 0x11f430 (camera_object2.cpp)
u32 in_screen_sphere2(engine::Vec4 p);            // 0x120a7c (camera_object2.cpp)
void* record_handler2(u16 id, void* level);       // 0x19f04 (act_level_obj2.cpp)
s32 spawner_ready2(u8* o);                        // 0x2d9f0 (act_level_obj2.cpp)
}

namespace gowc::game {
namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
be<f32>& f(void* base, u32 off) { return at<be<f32>>(base, off); }
be<u16>& h16(void* base, u32 off) { return at<be<u16>>(base, off); }
// a self-relative word (0: none; 32-bit wrap)
u8* rel(u8* p) {
    const u32 o = w(p, 0);
    return o ? ptr<u8>(addr_of(p) + o) : nullptr;
}
// a self-relative list: the count in the low 12 bits, the offset in the top 20
u8* rel12(u8* p) {
    const s32 v = s32(u32(w(p, 0)));
    return v ? ptr<u8>(addr_of(p) + u32(v >> 12)) : nullptr;
}
u32 count12(u8* p) { return u32(w(p, 0)) & 0xfff; }
u8* p8(u32 a) { return ptr<u8>(a); }
// a half float (sign, then exponent and mantissa shifted down 13) over the PPU's 2^-112 divisor
f32 half2(u16 h) {
    const u32 bits = ((u32(h) << 16) & 0x80000000u) | ((u32(h) << 13) & 0x0fffe000u);
    f32 v;
    std::memcpy(&v, &bits, 4);
    return v * 5.19229685853482763e33f;
}
// a pause: a half float x the difficulty's scale (+0x30)
f32 pause2(u16 h) { return half2(h) * f32(f(difficulty_row2(), 0x30)); }

using Cond = u32 (*)(u8* c, u8* obj, u8* t);
using Placeholder = void (*)();

constexpr f32 kUnit = 0.0625f;       // 0x5391fc: world units to 16ths
constexpr f32 kDegrees = 57.2958f;   // 0x5392cc

u32 bits(f32 v) {
    u32 r;
    std::memcpy(&r, &v, 4);
    return r;
}
f32 as_f32(u32 b) {
    f32 v;
    std::memcpy(&v, &b, 4);
    return v;
}
// a creature's position (+0x80) and rows (+0x50 / +0x60 / +0x70)
f32 P(u8* c, u32 i) { return f(c, 0x80 + i * 4); }
f32 R(u8* c, u32 row, u32 i) { return f(c, 0x50 + row * 0x10 + i * 4); }

// the angle (degrees, signed by the side row 0 of `a` points to) of the way from a to b off the -row 2 of `a`
f32 signed_bearing(u8* a, u8* b) {
    f32 dx = P(b, 0) - P(a, 0), dy = P(b, 1) - P(a, 1), dz = P(b, 2) - P(a, 2);
    const f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
    if (len != 0.0f) {
        const f32 inv = 1.0f / len;
        dx = dx * inv;
        dy = dy * inv;
        dz = dz * inv;
    }
    const f32 ac = math::acos_poly(std::fmaf(-R(a, 2, 2), dz, std::fmaf(-R(a, 2, 1), dy, -(R(a, 2, 0) * dx))));
    const f32 side = std::fmaf(R(a, 0, 2), dz, std::fmaf(R(a, 0, 0), dx, R(a, 0, 1) * dy));
    return (side < 0.0f ? -kDegrees : kDegrees) * ac;
}
// the way from c to obj along a row of c (summed y, x, z), and along its negation
f32 along_row(u8* c, u8* obj, u32 row) {
    const f32 dx = P(obj, 0) - P(c, 0), dy = P(obj, 1) - P(c, 1), dz = P(obj, 2) - P(c, 2);
    return std::fmaf(dz, R(c, row, 2), std::fmaf(dx, R(c, row, 0), dy * R(c, row, 1)));
}
f32 along_neg_row(u8* c, u8* obj, u32 row) {
    const f32 dx = P(obj, 0) - P(c, 0), dy = P(obj, 1) - P(c, 1), dz = P(obj, 2) - P(c, 2);
    return std::fmaf(dz, -R(c, row, 2), std::fmaf(dy, -R(c, row, 1), -(R(c, row, 0) * dx)));
}
// an object's world matrix (its node at +4: +0x20 when it has no parent, else +0x70 brought up to date)
u8* world_matrix(u8* obj) {
    auto* node = ptr<engine::WorldNode>(u32(w(obj, 4)));
    u8* n = reinterpret_cast<u8*>(node);
    if (s16(u16(h16(n, 0x60))) == -1) return n + 0x20;
    if (u64(at<be<u64>>(n, 0x68)) != u64(engine::g_xform_stamp)) engine::node_update_world(node, engine::g_xform_stamp);
    return n + 0x70;
}
// the way from c to obj against a row (at m) of obj's matrix: negated (dot summed x, y, z) or not (y, x, z)
f32 obj_neg_row(u8* c, u8* obj, u8* m) {
    const f32 dx = P(obj, 0) - P(c, 0), dy = P(obj, 1) - P(c, 1), dz = P(obj, 2) - P(c, 2);
    return std::fmaf(dz, -f32(f(m, 8)), std::fmaf(dy, -f32(f(m, 4)), -(f32(f(m, 0)) * dx)));
}
f32 obj_row(u8* c, u8* obj, u8* m) {
    const f32 dx = P(obj, 0) - P(c, 0), dy = P(obj, 1) - P(c, 1), dz = P(obj, 2) - P(c, 2);
    return std::fmaf(dz, f32(f(m, 8)), std::fmaf(dx, f32(f(m, 0)), dy * f32(f(m, 4))));
}

// @gow2 00012458  (GOW1 0x13784) a creature's state from its flags (+0x168): 0x20 1, 4 2, 0x400 3, 0x800 4,
// 0x8000 5, else 0
u32 state_of(u8* x) {
    const u32 fl = w(x, 0x168);
    if (fl & 0x20) return 1;
    if (fl & 4) return 2;
    if (fl & 0x400) return 3;
    if (fl & 0x800) return 4;
    return (fl & 0x8000) ? 5 : 0;
}
// @gow2 000125d8  (GOW1 0x136c8 meter) its health (+0x170) over its maximum (+0x174)
f32 meter(u8* x) { return f32(f(x, 0x170)) / f32(f(x, 0x174)); }

// @gow2 00014668  (GOW1 ai_foe_azimuth 0x14990) the elevation of obj seen from c (degrees from the level)
u32 c_azimuth(u8* c, u8* obj, u8*) {
    if (!obj) return 0;
    const f32 dx = P(obj, 0) - P(c, 0), dz = P(obj, 2) - P(c, 2), dy = P(obj, 1) - P(c, 1);
    f32 xx = dx * dx, zz = dz * dz, hx = dx, hz = dz;
    const f32 len = std::sqrt(std::fmaf(dy, dy, xx) + zz);
    if (len != 0.0f) {
        const f32 inv = 1.0f / len;
        hz = dz * inv;
        hx = dx * inv;
        zz = hz * hz;
        xx = hx * hx;
    }
    f32 cv = (xx + 0.0f) + zz;
    const f32 flat = std::sqrt(cv);
    if (flat != 0.0f) {
        const f32 inv = 1.0f / flat;
        const f32 ux = hx * inv, uy = inv * 0.0f, uz = hz * inv;
        cv = std::fmaf(hz, uz, std::fmaf(uy, 0.0f, hx * ux));
    }
    return bits(math::acos_poly(cv) * kDegrees);
}
// @gow2 00014480  (GOW1 ai_foe_bearing 0x14848) obj's bearing from c
u32 c_bearing(u8* c, u8* obj, u8*) { return obj ? bits(signed_bearing(c, obj)) : 0; }
// @gow2 00012ca0  the distance between them, /16
u32 c_distance(u8* c, u8* obj, u8*) {
    if (!obj) return 0;
    const f32 dx = P(c, 0) - P(obj, 0), dy = P(c, 1) - P(obj, 1), dz = P(c, 2) - P(obj, 2);
    return bits(std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy))) * kUnit);
}
// @gow2 00012450  @gow2 000124d8  (GOW1 0x13820) always 0
u32 c_zero(u8*, u8*, u8*) { return 0; }
// @gow2 000124bc  the creature's state
u32 c_state(u8* c, u8*, u8*) { return state_of(c); }
// @gow2 000124c0  obj's state (-1: none)
u32 c_obj_state(u8*, u8* obj, u8*) { return obj ? state_of(obj) : 0xffffffffu; }
// @gow2 00013630  obj in front of c (on the - side of its row 2; the creature faces -row 2)
u32 c_row2_neg(u8* c, u8* obj, u8*) { return obj && along_row(c, obj, 2) < 0.0f ? 1 : 0; }
// @gow2 00013538  obj on the - side of c's row 0
u32 c_row0_neg(u8* c, u8* obj, u8*) { return obj && along_row(c, obj, 0) < 0.0f ? 1 : 0; }
// @gow2 000125f4  the creature's health fraction
u32 c_meter(u8* c, u8*, u8*) { return bits(meter(c)); }
// @gow2 000125f8  obj's health fraction
u32 c_obj_meter(u8*, u8* obj, u8*) { return obj ? bits(meter(obj)) : 0; }
// @gow2 0001260c  obj's hit volumes (+0x1c0: their +0x44) or any move on their ring (+0xa8) has bit 0 in its +0x10
u32 c_obj_hit_flag(u8*, u8* obj, u8*) {
    if (!obj) return 0;
    u8* hv = p8(w(obj, 0x1c0));
    u8* head = hv + 0xa8;
    u32 v = w(p8(w(hv, 0x44)), 0x10);
    for (u8* n = p8(w(head, 0)); n != head; n = p8(w(n, 0))) v |= u32(w(p8(w(n, 8)), 0x10));
    return v & 1;
}
// @gow2 000124e0  (GOW1 ai_foe_above) obj above c (on the + side of its row 1)
u32 c_above(u8* c, u8* obj, u8*) { return obj && along_row(c, obj, 1) > 0.0f ? 1 : 0; }
// @gow2 00012364  (GOW1 ai_foe_side) how far obj is along c's -row 0, /16
u32 c_side(u8* c, u8* obj, u8*) { return obj ? bits(along_neg_row(c, obj, 0) * kUnit) : 0; }
// @gow2 00012278  (GOW1 ai_foe_ahead 0x13548) how far obj is along c's -row 2 (ahead), /16
u32 c_ahead(u8* c, u8* obj, u8*) { return obj ? bits(along_neg_row(c, obj, 2) * kUnit) : 0; }
// @gow2 00012cf8  how far obj is along c's row 1 (up), /16
u32 c_height(u8* c, u8* obj, u8*) { return obj ? bits(along_row(c, obj, 1) * kUnit) : 0; }
// @gow2 00013804  (GOW1 ai_foe_on_top 0x1469c) obj stands on c: above it and within 8 (128) along rows 0 and 2
u32 c_on_top(u8* c, u8* obj, u8* t) {
    if (!obj) return 0;
    if (!c_above(c, obj, t)) return 0;
    if (std::fabs(as_f32(c_side(c, obj, t))) >= 8.0f) return 0;
    return std::fabs(as_f32(c_ahead(c, obj, t))) >= 8.0f ? 0 : 1;
}
// @gow2 00012664  obj's slot 27 below 0.01 (0x539204)
u32 c_obj_slot27_low(u8*, u8* obj, u8*) {
    if (!obj) return 0;
    return engine::vcall<f32>(obj, 27) < 0.01f ? 1 : 0;
}
// @gow2 000134d8  obj's hit volumes have a move on their ring (not while their owner has flag 0x2000)
u32 c_obj_moving(u8*, u8* obj, u8*) {
    if (!obj) return 0;
    u8* hv = p8(w(obj, 0x1c0));
    if (u32(w(p8(w(hv, 0x30)), 0x168)) & 0x2000) return 0;
    u8* head = hv + 0xa8;
    return p8(w(head, 0)) != head ? 1 : 0;
}
// @gow2 00013968  (GOW1 ai_foe_flat_distance 0x147fc) the distance across (x and z), /16
u32 c_flat_distance(u8* c, u8* obj, u8*) {
    if (!obj) return 0;
    const f32 dx = P(obj, 0) - P(c, 0), dz = P(obj, 2) - P(c, 2);
    return bits(std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, 0.0f))) * kUnit);
}
// @gow2 000141f4  (GOW1 ai_self_bearing_from_foe 0x14a6c) c's bearing from obj
u32 c_bearing_from_obj(u8* c, u8* obj, u8*) { return obj ? bits(signed_bearing(obj, c)) : 0; }
// @gow2 000126d0  the creature's flags 0x104c
u32 c_flags_104c(u8* c, u8*, u8*) { return u32(w(c, 0x168)) & 0x104c; }
// @gow2 00013a58  (GOW1 ai_foe_move_id 0x14780) the move obj's volumes play (+0xb0, its +0x6c, its +0xc; -1 with
// no volumes, owner flag 0x2000 or an empty ring) is the test's +8
u32 c_obj_move_is(u8*, u8* obj, u8* t) {
    if (!obj) return 0;
    u32 id = 0xffffffffu;
    if (u8* hv = p8(w(obj, 0x1c0))) {
        u8* head = hv + 0xa8;
        if (!(u32(w(p8(w(hv, 0x30)), 0x168)) & 0x2000) && p8(w(head, 0)) != head) {
            u8* n = p8(w(hv, 0xb0));
            if (!n) return 0;
            u8* m = p8(w(n, 0x6c));
            if (!m) return 0;
            id = w(m, 0xc);
        }
    }
    return id == u32(w(t, 8)) ? 1 : 0;
}
// @gow2 00013728  the creature is outside its group's fight square (link +0x1a bit 2 clear)
u32 c_outside_square(u8* c, u8*, u8*) {
    if (!c) return 0;
    u8* link = p8(w(c, 0x1c4));
    if (!link) return 0;
    return ((u32(link[0x1a]) ^ 2) >> 1) & 1;
}
// @gow2 000134b4  the player's +0x54
u32 c_player_54(u8*, u8*, u8*) {
    const u32 pl = g_00577968;
    return pl ? u32(w(p8(pl), 0x54)) : 0;
}
// @gow2 00013484  the player's +0x28 as an integer
u32 c_player_28(u8*, u8*, u8*) {
    const u32 pl = g_00577968;
    return pl ? u32(s32(f32(f(p8(pl), 0x28)))) : 0;
}
// @gow2 000126e0  the object the creature holds (handle +0x1b8) has flag 0x2000
u32 c_held_flag(u8* c, u8*, u8*) {
    const u32 hd = w(c, 0x1b8);
    if (hd & 0xe0000000u) return 0;
    u8* e = p8(u32(g_00577518) + 8 + (hd & 0x1ff) * 12);
    if (u32(w(e, 0)) != hd) return 0;
    u8* o = p8(w(e, 8));
    return o ? (u32(w(o, 0x168)) >> 13) & 1 : 0;
}
// @gow2 00013e74  obj is on the - side of its own matrix row 2 from c (c in front of obj)
u32 c_obj_row2(u8* c, u8* obj, u8*) { return obj && obj_neg_row(c, obj, world_matrix(obj) + 0x20) > 0.0f ? 1 : 0; }
// @gow2 00014038  the way from c to obj along obj's matrix row 1 is positive
u32 c_obj_row1(u8* c, u8* obj, u8*) { return obj && obj_row(c, obj, world_matrix(obj) + 0x10) > 0.0f ? 1 : 0; }
// @gow2 00012ddc  obj is on the - side of its own matrix row 0 from c
u32 c_obj_row0(u8* c, u8* obj, u8*) { return obj && obj_neg_row(c, obj, world_matrix(obj)) > 0.0f ? 1 : 0; }
// @gow2 0001274c  the creature's owner (c - 0x38) has +0x5ee 4
u32 c_owner_mode4(u8* c, u8*, u8*) {
    u8* base = c ? c - 0x38 : nullptr;
    return u32(h16(base, 0x5ee)) == 4 ? 1 : 0;
}

// @gow2 000138d4  the creature's sphere (its position, radius slot 25 x 16) in the follow camera's view
u32 c_in_view(u8* c, u8*, u8*) {
    const f32 r = engine::vcall<f32>(c, 25);
    return u32(sphere_in_view2(engine::Vec4{P(c, 0), P(c, 1), P(c, 2), r * 16.0f}));
}
// @gow2 00013758  the spawner handler +8 (an id; 0: none) of the creature's level (the registry's level list +4,
// slot 20, by the creature's +4; its +0x88) may spawn now (spawner_ready2)
u32 c_spawner_ready(u8* c, u8*, u8* t) {
    const u32 id = w(t, 8);
    if (!id) return 0;
    u8* levels = p8(u32(g_00821fc8[1]));
    u8* lv = engine::vcall<u8*>(levels, 20, u32(w(c, 4)));
    void* h = record_handler2(u16(id), p8(w(lv, 0x88)));
    if (!h) return 0;
    return u32(spawner_ready2(static_cast<u8*>(h)));
}
// @gow2 00012bf8  the creature is the screen object's held target
u32 c_is_held_target(u8* c, u8*, u8*) {
    const u32 x = held_target2();
    return (x ? x + 0x38 : 0u) == addr_of(c) ? 1 : 0;
}
// @gow2 00012c50  the creature inside the screen object's sphere
u32 c_in_screen_sphere(u8* c, u8*, u8*) { return in_screen_sphere2(engine::Vec4{P(c, 0), P(c, 1), P(c, 2), P(c, 3)}); }

// the conditions by table index: decompiled ones (non-null), else the placeholder that stops the run
struct CondEntry {
    Cond fn;
    Placeholder todo;
};
const CondEntry k_conds[35] = {
    {c_azimuth, nullptr},          {c_bearing, nullptr},        {c_distance, nullptr},   {c_zero, nullptr},
    {c_state, nullptr},            {c_obj_state, nullptr},      {c_zero, nullptr},       {c_row2_neg, nullptr},
    {c_row0_neg, nullptr},         {c_meter, nullptr},          {c_obj_meter, nullptr},  {c_obj_hit_flag, nullptr},
    {c_above, nullptr},            {c_side, nullptr},           {c_ahead, nullptr},      {c_height, nullptr},
    {c_on_top, nullptr},           {c_obj_slot27_low, nullptr}, {c_obj_moving, nullptr}, {c_flat_distance, nullptr},
    {c_bearing_from_obj, nullptr}, {c_flags_104c, nullptr},     {c_in_view, nullptr},  {c_obj_move_is, nullptr},
    {c_outside_square, nullptr},   {c_spawner_ready, nullptr},      {c_player_54, nullptr},  {c_player_28, nullptr},
    {c_held_flag, nullptr},        {c_obj_row2, nullptr},       {c_obj_row1, nullptr},   {c_obj_row0, nullptr},
    {c_is_held_target, nullptr},   {c_in_screen_sphere, nullptr},      {c_owner_mode4, nullptr},
};
}  // namespace

// the condition at table index i, for the table's function word (the table is only used by index)
const void* ai_condition2(u32 i) {
    const CondEntry& e = k_conds[i < 35 ? i : 0];
    return e.fn ? reinterpret_cast<const void*>(e.fn) : reinterpret_cast<const void*>(e.todo);
}

// @gow2 00012774  (GOW1 the test in dtree_walk 0x13850) a test asked of the creature `c` against `obj`: its condition
// (table index +0) answers; kind 0 (a float in the answer's bits) compares with the value +4 by the comparison +1 (2:
// value > answer, 3: >=, 4: <, 5: <=; others true); kinds 1 / 2 (an integer) by 0 (equal to the value's integer) or 1
// (not equal; others true); kind 3 by 0..5 (==, !=, >, >=, <, <= of the value's integer against the answer); other
// kinds true
s32 ai_test2(u8* t, u8* c, u8* obj) {
    const u32 i = t[0];
    const f32 value = f(t, 4);
    const u8 op = t[1];
    const s32 iv = s32(value);
    const CondEntry& e = k_conds[i < 35 ? i : 0];
    if (!e.fn) e.todo();
    const u32 r = e.fn(c, obj, t);
    const u16 kind = h16(g_00570330 + i * 0x10, 0xc);
    if (kind > 2) {
        if (kind != 3 || op > 5) return 1;
        switch (op) {
        case 0: return iv == s32(r);
        case 1: return iv != s32(r);
        case 2: return iv > s32(r);
        case 3: return iv >= s32(r);
        case 4: return iv < s32(r);
        default: return iv <= s32(r);
        }
    }
    if (kind >= 1) {
        if (op == 0) return iv == s32(r);
        if (op == 1) return iv != s32(r);
        return 1;
    }
    f32 rf;
    std::memcpy(&rf, &r, 4);
    switch (op) {
    case 2: return value > rf;
    case 3: return value >= rf;
    case 4: return value < rf;
    case 5: return value <= rf;
    default: return 1;
    }
}

// @gow2 00012ad8  (GOW1 dtree_walk 0x13850) from `node` down to a leaf: a test node asks its test and goes on to the
// node its answer names; a leaf (kind 1) is the answer, any other kind none
u8* ai_walk2(u8* blk, u8* node, u8* c, u8* obj) {
    while (node) {
        if (node[0] != 0) return node[0] == 1 ? node : nullptr;
        node = ai_test2(rel(node + 4), c, obj) ? rel(node + 8) : rel(node + 0xc);
    }
    return nullptr;   // (the PPU reads address 0)
}

// @gow2 00012bb4  (GOW1 dtree_pick 0x13b78) the tree's leaf for the creature against `obj` (0: no tree)
u8* ai_pick2(u8* blk, u8* c, u8* obj) {
    if (!w(blk, 0)) return nullptr;
    return ai_walk2(blk, rel(p8(w(blk, 0))), c, obj);   // the tree (+0) holds its root self-relative
}

// @gow2 000129e4  an action's tests (+8) all hold (none: true)
s32 ai_tests_hold2(u8*, u8* act, u8* c, u8* obj) {
    const s32 n = s32(count12(act + 8));
    if (n <= 0) return 1;
    u8* list = rel12(act + 8);
    for (s32 i = 0; i < n; ++i) {
        if (!ai_test2(rel(list + u32(i) * 4), c, obj)) return 0;
    }
    return 1;
}

// @gow2 00013af4  (GOW1 dt_choice_step 0xb7628) an action of the leaf at random, each by its weight (+4), among those
// whose tests hold, whose distance range holds `dist` / 16 (min <= d < max), whose shares fit the room left in the
// target's counts (`room_a`, `room_b`) and that have no shared pause while one runs. The shared pause (0x570580) is
// set from the picked action's +0x16. (The generator steps once even when there is no action.)
u8* ai_choose2(f32 dist, u8* blk, u8* leaf, u8* c, u8* obj, u32, u16 room_a, u16 room_b) {
    const f32 d = dist * 0.0625f;
    const s32 n = s32(count12(leaf + 4));
    if (n <= 0) {
        engine::rng_next(&engine::g_rng);
        return nullptr;
    }
    u8* list = rel12(leaf + 4);
    u8* cand[0x40];
    s32 count = 0;
    f32 total = 0.0f;
    for (s32 i = 0; i < n; ++i) {
        u8* e = rel(list + u32(i) * 4);
        if (!ai_tests_hold2(blk, e, c, obj)) continue;
        if (!(half2(h16(e, 0xe)) > d)) continue;
        if (!(half2(h16(e, 0xc)) <= d)) continue;
        if (s32(room_a) < s32(s16(h16(e, 0x10)))) continue;
        if (s32(room_b) < s32(s16(h16(e, 0x12)))) continue;
        if (pause2(h16(e, 0x16)) > 0.0f && f32(g_00570580) > 0.0f) continue;
        total = total + f32(f(e, 4));
        if (count < 0x40) cand[count++] = e;
    }
    f32 r = engine::rng_next(&engine::g_rng);
    if (count <= 0) return nullptr;
    r = r * total;
    for (s32 k = 0; k < count; ++k) {
        const f32 wgt = f(cand[k], 4);
        if (wgt > r) {
            const f32 p = pause2(h16(cand[k], 0x16));
            if (p > 0.0f) g_00570580 = p;
            return cand[k];
        }
        r = r - wgt;
    }
    return nullptr;
}

}  // namespace gowc::game
