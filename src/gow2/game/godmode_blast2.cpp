// SuperMedo God of War Collection PC - decompiled GOW2: SCR_GodModeComboBlast (0x10ddf0-0x10e844;
// registered in tmove2.cpp). While it runs, the "goGodModeComboBlast" effect sits at a joint of the hero, scaled by
// the blast's radius; every 1/count seconds a blast hurts and pushes what is in that radius, and the player's hit
// count drains away over the blast's time. The blast is the row of the GBL table (+0xbc) for the magic level
// (hero state +0x8a) reached by the hit count. GOW1 has no such script.
//
// The row (0x24 bytes): +0x00 s16 the hit count threshold   +0x04 the damage   +0x08 s8 the blasts a second
//   +0x09 s8 the hits' move number   +0x0c the time   +0x10 the radius (and the effect's scale)   +0x14 the joint's
//   name hash   +0x18 the push halves for a creature in the air (+0x168 states 1..3)   +0x1e the push halves else
// The state g_0058d778 (shared with the lightning magic's words +8..): +0x00 the scripts running   +0x04 the effect's
//   instance   +0x40 the row   +0x44 the time so far   +0x48 the time to the next blast
#include <bit>
#include <cmath>

#include "gow1/engine/c4_object.h"
#include "gow1/engine/model.h"
#include "gow1/engine/object.h"
#include "gow1/engine/world_level.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577518;    // the object handle table (12-byte entries from +8: handle, live, object)
extern gowc::be<gowc::u32> g_00577968;    // the player
extern gowc::be<gowc::u32> g_00576790;    // the "GBL_Global" block
extern gowc::u8 g_005775b8[0x3b4];        // the hero state: +0x8a the magic level
extern gowc::u8 g_0058d778[0x54];         // the blast's state (above)
extern gowc::be<gowc::f32> g_0056baf0;    // the frame step (60ths)
extern gowc::be<gowc::f32> g_0056bafc[];  // the time-scale groups' rates
extern gowc::be<gowc::f32> g_0056baec;    // the frame time (seconds)
}

namespace gowc::engine {
Instance* instance_from_name2(const char* name);   // 0x24ee58 (instance2.cpp)
void instance_def_release2(Instance* in);          // 0x24ea98 (instance_put2.cpp)
}  // namespace gowc::engine

namespace gowc::game {
u8* move_event_pick2(u8* m, s32 kind, u32 tgt, s32 tmove, s32 tcls, s32 thp, u32 want);   // 0xe6a78 (hit_volume2.cpp)
void move_queue2(f32 t, u8* m, u8* e);                                                    // 0xe3aa8 (hit_volume2.cpp)
s32 table_level2(u8* t, s32 v, be<s32>* pct);                                             // 0x10dca0 (player_hud2.cpp)
engine::WorldLevel* level_perm2();                                                        // 0x10e080 (hero_stats2.cpp)
s32 model_find_joint2(engine::Model* m, u32 hash);                                        // 0x256c6c (creature2.cpp)
void player_hits_add2(f32 n, u32 player, u8* victim);                                     // 0x8a4d4 (rage_titans2.cpp)
s32 targets_gather2(f32 radius, u8* obj, u32 cat, u8* owner, s32 spheres);                // 0x91edc (lightning_bolts2.cpp)
be<u32>* target_handle2(be<u32>* out, u8* player, s32 i);                                 // 0x89e14 (lightning_bolts2.cpp)
f32 hv_take_hit2(f32 dmg, u8* hv, u32 r4, u32 attacker, s32 move, s32 cls, u32 want, engine::Vec4 push, u32 team,
                 u32 flags);                                                              // 0xeeeac (combat_contact2.cpp)
void combat_push_apply2(u8* hv, engine::Vec4 line, const be<u16>* push);                  // 0xe8b14 (combat_contact2.cpp)

namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
be<f32>& f(void* base, u32 off) { return at<be<f32>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }
u8* S() { return g_0058d778; }
u8* handle_obj(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
    return u32(w(e, 0)) == h ? p8(w(e, 8)) : nullptr;
}
// a 20-bit self-relative offset (the word's top 20 bits; 0: none)
u8* rel12(u8* a) {
    const u32 off = w(a, 0);
    return off ? a + (s32(off) >> 12) : nullptr;
}
// a node's matrix: its local one without a joint (+0x60 -1), else its world one (+0x70), brought up to date
const be<f32>* node_m(u8* n) {
    if (s16(at<be<s16>>(n, 0x60)) == -1) return &at<be<f32>>(n, 0x20);
    if (u64(at<be<u64>>(n, 0x68)) != u64(engine::g_xform_stamp))
        engine::node_update_world(reinterpret_cast<engine::WorldNode*>(n), engine::g_xform_stamp);
    return &at<be<f32>>(n, 0x70);
}
// fctiwz: truncation toward 0, saturating (NaN gives the minimum)
s32 trunc_s32(f32 v) {
    if (v != v) return INT32_MIN;
    if (v >= 2147483648.0f) return INT32_MAX;
    if (v < -2147483648.0f) return INT32_MIN;
    return s32(v);
}

// @gow2 0010ddf0  (scr_hermes_line_of_sight2's tail with the kind given) the object's (+0x68) move event of `kind`
// (any target) picked, its +0x2be cleared and +0x2bd 0xff, and its move queued at the event's half-float time
// (+0x12; with event flag 0x400: at 0)
void move_event_play2(u8* o, s32 kind) {
    u8* m = p8(w(o, 0x68));
    u8* e = move_event_pick2(m, kind, 0, -1, -1, -1, 0);
    if (!e) return;
    m[0x2be] = 0;
    m[0x2bd] = 0xff;
    if (u32(w(e, 8)) & 0x400) {
        move_queue2(0.0f, m, e);
        return;
    }
    const u32 h = u16(at<be<u16>>(e, 0x12));
    move_queue2(std::bit_cast<f32>(((h & 0x8000u) << 16) | ((h & 0x7fffu) << 13)) / std::bit_cast<f32>(0x07800000u), m, e);
}

// @gow2 0010dec4  the release: the last script out puts the effect's instance back
void blast_release2(u8*) {
    w(S(), 0) = u32(w(S(), 0)) - 1;
    if (u32(w(S(), 0)) != 0) return;
    if (const u32 in = w(S(), 4)) engine::instance_def_release2(ptr<engine::Instance>(in));
}

// the first script in: the row for the magic level by the hit count (none: the blast is over at once); the effect
// made (in the permanent level) and put at the hero's joint (+0x14), scaled by the radius
bool blast_begin2(u8* hero) {
    u8* tab = rel12(p8(u32(g_00576790)) + 0xbc);
    u8* t = tab + u32(g_005775b8[0x8a]) * 0x50;
    const s32 lvl = table_level2(t, trunc_s32(f(hero, 0x28)), nullptr);
    u8* row = lvl >= 0 ? rel12(t + 0x3c) + u32(lvl) * 0x24 : nullptr;
    w(S(), 0x48) = 0u;
    w(S(), 4) = 0u;
    w(S(), 0x40) = addr_of(row);
    w(S(), 0x44) = 0u;
    if (!row) return false;
    {
        auto* hdr = reinterpret_cast<engine::ObjHdr*>(reinterpret_cast<u8*>(level_perm2()) + 4);
        engine::ObjClass* c = engine::obj_class_of(hdr);
        c->vt->slot_40(c, hdr);
    }
    w(S(), 4) = addr_of(engine::instance_from_name2("goGodModeComboBlast"));
    engine::ObjClass* c22 = engine::obj_class_by_index(22);
    c22->vt->slot_44(c22);
    auto* model = ptr<engine::Model>(u32(w(p8(w(p8(w(hero, 4)), 4)), 0xfc)));
    const s32 j = model_find_joint2(model, w(p8(w(S(), 0x40)), 0x14));
    engine::Mat4 jw;
    if (u64(model->stamp) != u64(engine::g_xform_stamp)) engine::model_joint_world(&jw, model, j);
    else jw = model->world_joints.get()[j];
    u8* in = p8(w(S(), 4));   // (the PS3 writes through a missing effect too)
    if (!in) return true;
    const f32 s = f(p8(w(S(), 0x40)), 0x10);
    const f32 z = s * 0.0f;
    for (u32 r = 0; r < 3; ++r)
        for (u32 k = 0; k < 4; ++k) f(in, 0x20 + r * 16 + k * 4) = k == 3 ? 0.0f : k == r ? s : z;
    for (u32 k = 0; k < 4; ++k) f(in, 0x50 + k * 4) = f32(jw.m[12 + k]);
    engine::g_xform_stamp = u64(engine::g_xform_stamp) + 1;
    at<be<u64>>(in, 0x68) = s16(at<be<s16>>(in, 0x60)) == -1 ? u64(engine::g_xform_stamp) : 0u;
    return true;
}

// one blast: the next in 1 / (row +8) seconds; each target within the radius (category 2, spheres) hurt by the row's
// damage (move +9, team 1) and pushed away from the hero (the air or ground push halves)
void blast_fire2(u8* hero, u8* row) {
    f(S(), 0x48) = 1.0f / f32(s32(s8(row[8])));
    const s32 n = targets_gather2(f(row, 0x10), hero, 2, nullptr, 1);
    for (s32 i = 0; i < n; ++i) {
        be<u32> h;
        target_handle2(&h, hero, i);
        u8* c = handle_obj(h);
        if (!c) continue;
        u8* hv = p8(w(c, 0x1c0));
        hv_take_hit2(f(row, 4), hv, 0u /* (the PS3 leaves the last call's r4) */, 0u, s32(s8(row[9])), -1, 0u,
                     engine::Vec4{0.0f, 0.0f, 0.0f, 0.0f}, 1u, 0u);
        const be<f32>* hm = node_m(p8(w(p8(w(hero, 4)), 4)));
        const f32 hx = hm[12], hy = hm[13], hz = hm[14], hw = hm[15];
        const be<f32>* tm = node_m(p8(w(c, 4)));
        f32 x = f32(tm[12]) - hx, y = f32(tm[13]) - hy, z = f32(tm[14]) - hz;
        const f32 dw = f32(tm[15]) - hw;
        const f32 len = std::sqrt(x * x + y * y + z * z);
        if (len != 0.0f) {
            const f32 k = 1.0f / len;
            x *= k;
            y *= k;
            z *= k;
        }
        const u32 push = (u32(w(c, 0x168)) & 3) ? 0x18u : 0x1eu;
        combat_push_apply2(hv, engine::Vec4{x, y, z, dw}, &at<be<u16>>(row, push));
    }
}
}  // namespace

// @gow2 0010e0fc  SCR_GodModeComboBlast's run: the first run counts the script in (the release set; the first one
// in makes the blast); then a blast whenever its timer is out, the time runs (time group 2) and the player's hit count
// drains by its share of the time left (at most all of it). Once the row's time is up (or with no row) the object's
// move event 0x1c plays and it ends.
void scr_god_mode_combo_blast2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    u8* hero = p8(u32(g_00577968));
    if (!(u32(at<be<u16>>(o, 0x2c)) & 0x4000)) {
        at<be<u16>>(o, 0x2c) = 0x4000;
        at<bfn<void(u8*)>>(o, 0x48) = blast_release2;
        w(S(), 0) = u32(w(S(), 0)) + 1;
        if (u32(w(S(), 0)) == 1 && !blast_begin2(hero)) {
            move_event_play2(o, 0x1c);
            at<be<s16>>(o, 0x2a) = -1;
            return;
        }
    }
    u8* row = p8(w(S(), 0x40));
    if (!row) {
        move_event_play2(o, 0x1c);
        at<be<s16>>(o, 0x2a) = -1;
        return;
    }
    if (f32(f(S(), 0x48)) <= 0.0f) blast_fire2(hero, row);
    const f32 step = f32(g_0056bafc[2]) * f32(g_0056baf0);
    f(S(), 0x44) = step + f32(f(S(), 0x44));
    f(S(), 0x48) = f32(f(S(), 0x48)) - step;
    row = p8(w(S(), 0x40));
    const f32 left = f32(f(row, 0xc)) - f32(f(S(), 0x44));
    if (!(left <= 0.0f)) {
        const f32 hits = f(hero, 0x28);
        f32 d = hits / left * f32(g_0056baec);
        if (hits <= d) d = hits;
        player_hits_add2(-d, addr_of(hero), nullptr);
    }
    if (f32(f(p8(w(S(), 0x40)), 0xc)) <= f32(f(S(), 0x44))) {
        move_event_play2(o, 0x1c);
        at<be<s16>>(o, 0x2a) = -1;
    }
}

}  // namespace gowc::game
