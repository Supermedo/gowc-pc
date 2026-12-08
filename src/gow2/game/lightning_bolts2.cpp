// SuperMedo God of War Collection PC - decompiled GOW2: SCR_Lightning (registered in tmove2.cpp), Zeus' Fury's
// beam (GOW2's lightning magic held on the hero): while it runs the hero's arms glow, he turns slowly, and up to five
// bolts ("goLghtnSingleBolt") reach from his two wrists to whatever stands inside his radius, each hurting its target
// a set number of times a second. Plus the shared target gatherer (0x91edc / 0x8e88c, with its touch report
// 0x8fa50) that lists the objects a sphere about an object touches.
#include "gow1/engine/c4_object.h"
#include "gow1/engine/model.h"
#include "gow1/engine/name_hash.h"
#include "gow1/engine/object.h"
#include "gow1/engine/world_level.h"
#include "gow1/render/view.h"
#include "gow2/engine/coll2.h"

#include <cmath>
#include <cstring>
#include "gow1/render/video.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577968;    // the player
extern gowc::be<gowc::u32> g_00576790;    // the "GBL_Global" block
extern gowc::be<gowc::u32> g_00577518;    // the handle table
extern gowc::be<gowc::u32> g_007eec74[];  // the instances' child-list slots by class
extern gowc::be<gowc::u32> g_006b9ce8;    // the default (collision) level
extern gowc::be<gowc::u32> g_005761f4;    // the game object
extern gowc::be<gowc::u32> g_0057677c;    // an unlock switch (the stronger damage column)
extern gowc::be<gowc::u32> g_00576758;    // nothing can be hit while set
extern gowc::be<gowc::u32> g_0057683c;    // offset of the flag word in a collision material record
extern gowc::be<gowc::f32> g_0056bafc[3];  // the time-scale groups' rates
extern gowc::be<gowc::f32> g_0056baf0;    // the frame step (60ths)
// the lightning state: +0 goLghtnMain, +4 five bolt records of 0x10 (+0 instance, +4 target handle, +8 its joint,
// +0xc the time to the next hit), +0x54 the six arm instances, +0x6c goLghtnHide, +0x70 goLghtnRadius, +0x74 a
// stop flag, +0x78 the running objects, +0x7c / +0x80 the wrist joints, +0x84 the mash, +0x88 the time, +0x8c the
// eased radius, +0x90 the prompt's hash made, +0x98 that hash
extern gowc::u8 g_0058dad8[0xa0];
// the target list (0x8e88c): +0xa4 128 handles, +0x2a4 their joints (u16)
extern gowc::u8 g_005775b8[0x3b4];
// +4 its count, +8 -1, +0xc the float max, +0x10 the centre, +0x20 "touching spheres" (the material and
// duplicate checks)
extern gowc::u8 g_00577a24[0x98];
}

namespace gowc::engine {
Instance* instance_from_name2(const char* name);                    // 0x24ee58 (instance2.cpp)
void instance_def_release2(Instance* in);                           // 0x24ea98 (instance_put2.cpp)
void instance_set_time_group2(Instance* in, s16 group);             // 0x24c484 (instance2.cpp)
void instance_attach2(Instance* in, Instance* child, s32 joint);   // 0x24caa0 (instance2.cpp)
void message_post2(ObjClass* sys, void* instance, const void* msg);   // 0x2347b4 (post_office.cpp)
void anim_player_seek2(void* anim, f32 time);                       // 0x20e36c (class3_track2.cpp)
f32 anim_player_length2(void* anim);                                // 0x20ea10 (class3_track2.cpp)
ObjClass* c4_obj_parent_level(ObjHdr* o);                           // 0x24eed8 (instance_level.cpp)
void mat_from_angles(f32 x, f32 y, f32 z, Mat4* out);               // 0x2b8f94 (object.cpp)
}  // namespace gowc::engine
namespace gowc::render { void mat4_mul(engine::Mat4* out, const engine::Mat4* a, const engine::Mat4* b); }   // 0x2b7cc0
namespace gowc::foe { void instance_tint_models(engine::Instance* in, engine::Vec4 tint); }   // 0x621c0

namespace gowc::game {
engine::WorldLevel* level_lightning2();          // 0x116160 (hero_stats2.cpp)
void bolts_end2();                               // 0x1161dc (hero_stats2.cpp)
u8 hero_item_byte2(u32 item);                    // 0x89a50 (hero_stats2.cpp)
void magic_spend2(u8* p, f32 v);                 // 0x8cc6c (hero_stats2.cpp)
void hud_slot_set2(u32 slot, s32 v);             // 0xb3e38 (player_hud2.cpp)
void actor_hit_volume_mark2(u8* a);              // 0x636bc (creature2.cpp)
s32 actor_moves_8000_2(u8* a);                   // 0x62fbc (player_steps2.cpp)
s32 model_find_joint2(engine::Model* m, u32 hash);   // 0x256c6c (creature2.cpp)
void move_events2(u8* m);                        // 0xea0ec (move_events2.cpp)
s32 hv_try_block2(u8* hv, u8* attacker, u32 data, s32 move, u32 mask);   // 0xe34dc (combat_contact2.cpp)
f32 hv_take_hit2(f32 dmg, u8* hv, u32 r4, u32 attacker, s32 move, s32 cls, u32 want, engine::Vec4 push, u32 team,
                 u32 flags);   // 0xeeeac (combat_contact2.cpp)
void combat_push_apply2(u8* hv, engine::Vec4 line, const be<u16>* push);   // 0xe8b14 (combat_contact2.cpp)
void player_hits_add2(f32 n, u32 player, u8* victim);                     // 0x8a4d4 (rage_titans2.cpp)
void creature_play_hashed2(u8* c, u32 hash);                              // 0x624c0 (rage_titans2.cpp)

namespace {
using engine::Mat4;
using engine::Vec4;

u32 w(const void* base, u32 off) { return *reinterpret_cast<const be<u32>*>(static_cast<const u8*>(base) + off); }
be<u32>& wr(void* base, u32 off) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(base) + off); }
be<f32>& f(void* base, u32 off) { return *reinterpret_cast<be<f32>*>(static_cast<u8*>(base) + off); }
be<u16>& h16(void* base, u32 off) { return *reinterpret_cast<be<u16>*>(static_cast<u8*>(base) + off); }
u8* p8(u32 a) { return ptr<u8>(a); }

u8* S() { return g_0058dad8; }
u8* bolt(u32 i) { return g_0058dad8 + 4 + i * 0x10; }
f32 step() { return f32(g_0056bafc[2]) * f32(g_0056baf0); }
const Vec4 kWhite{1.0f, 1.0f, 1.0f, 1.0f};   // TOC 0x53c594

// a handle's table entry when it holds that handle (any kind; the index is its low 9 bits)
u8* handle_entry(u32 h) {
    u8* e = p8(u32(g_00577518) + (h & 0x1ff) * 12 + 8);
    return w(e, 0) == h ? e : nullptr;
}
// the live object of a plain handle (null: a special or stale one)
u8* handle_obj(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    u8* e = handle_entry(h);
    return e ? p8(w(e, 8)) : nullptr;
}
// a node's world matrix (its local one when it hangs on nothing)
const Mat4* node_matrix(u8* in) {
    auto* n = reinterpret_cast<engine::WorldNode*>(in);
    if (s16(n->joint) == engine::kJointNone) return &n->local;
    if (u64(n->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(n, engine::g_xform_stamp);
    return &n->world;
}
Vec4 node_point(u8* in) {
    const Mat4* m = node_matrix(in);
    return Vec4{m->m[12], m->m[13], m->m[14], m->m[15]};
}
// a joint's world matrix in a model, without bringing the whole model up to date
Mat4 joint_world(engine::Model* m, s32 j) {
    Mat4 r;
    if (u64(m->stamp) == u64(engine::g_xform_stamp)) r = m->world_joints.get()[j];
    else engine::model_joint_world(&r, m, j);
    return r;
}
// a new local matrix taken: the next stamp when the instance hangs from no joint, else 0
void local_changed(u8* in) {
    engine::g_xform_stamp = u64(engine::g_xform_stamp) + 1;
    *reinterpret_cast<be<u64>*>(in + 0x68) = s16(h16(in, 0x60)) == -1 ? u64(engine::g_xform_stamp) : 0u;
}
// an instance's local matrix: `scale` on the diagonal (the rest scale * 0) at point p
void place(u8* in, f32 scale, Vec4 p) {
    auto* l = reinterpret_cast<be<f32>*>(in + 0x20);
    const f32 z = scale * 0.0f;
    const f32 v[16] = {scale, z, z, 0.0f, z, scale, z, 0.0f, z, z, scale, 0.0f, p.x, p.y, p.z, p.w};
    for (int i = 0; i < 16; ++i) l[i] = v[i];
    local_changed(in);
}
// the first child of class 15 (its list link at +0x14) of an instance, 0 without one
u8* first_part(u8* in) {
    const u32 link = w(in, 0xb8 + u32(g_007eec74[15]) * 4);
    return link ? p8(link - 0x14) : nullptr;
}
u8* lightning_row() {
    const u32 lv = hero_item_byte2(1);
    u8* at = p8(u32(g_00576790) + 0x110);
    const u32 v = w(at, 0);
    return (v ? at + (s32(v) >> 12) : nullptr) + lv * 0x60;
}
void tint(u8* in, const be<f32>* c) { foe::instance_tint_models(ptr<engine::Instance>(addr_of(in)), Vec4{c[0], c[1], c[2], c[3]}); }

}  // namespace

// @gow2 00063688  the hit volume set's (+0x1c0) owner's (+0xb0) bit 2 of +0x2b4 cleared (actor_hit_volume_mark2's
// undo; also used by enemy1_2.cpp). Checked against the asm.
void actor_hit_volume_unmark2(u8* a) {
    u8* hv = p8(w(a, 0x1c0));
    if (!hv) return;
    u8* o = p8(w(hv, 0xb0));
    if (!o) return;
    wr(o, 0x2b4) = w(o, 0x2b4) & ~2u;
}

// @gow2 00089e14  the target list's entry i (a handle) written to *out. Checked against the asm.
be<u32>* target_handle2(be<u32>* out, u8* /*player*/, s32 i) {
    *out = w(g_005775b8, 0xa4 + u32(i) * 4);
    return out;
}
// @gow2 00089e38  the joint the target list's entry i was touched at. Checked against the asm.
u16 target_joint2(u8* /*player*/, s32 i) { return h16(g_005775b8, 0x2a4 + u32(i) * 2); }

// @gow2 0008fa50  the target gatherer's touch report: the touched shape's instance's (+0x18) first plain handle in
// its ring (+0xf4; a 0 one, or none, falls to its first handle of kind 0x40000000). A live object's handle is
// skipped (0xb) while one of its moves holds 0x8000; when spheres are touched, also on materials without flag bit 0
// and when the list has it already. The rest go into the list with the touched joint (_30); returns 0. Checked
// against the asm.
s32 targets_report2() {
    const CollHit2& hit = coll_hit2();
    const u32 shape = hit.shape;
    u8* in = p8(shape ? w(p8(shape), 0x18) : 0u);
    u8* ring = p8(w(in, 0xf4));   // (no shape: the PS3 reads address 0xf4)
    u32 h = 0;
    if (ring) {
        for (u8* l = p8(w(ring, 0)); l != ring; l = p8(w(l, 0)))
            if (!(w(l, 8) & 0xe0000000u)) {
                h = w(l, 8);
                break;
            }
        if (!h)
            for (u8* l = p8(w(ring, 0)); l != ring; l = p8(w(l, 0)))
                if ((w(l, 8) & 0xe0000000u) == 0x40000000u) {
                    h = w(l, 8);
                    break;
                }
    }
    if (u8* obj = handle_obj(h)) {
        if (actor_moves_8000_2(obj)) return 0xb;
        if (w(g_00577a24, 0x20)) {
            if (!(w(p8(u32(hit.material) + u32(g_0057683c)), 0) & 1)) return 0xb;
            const s32 n = s32(w(g_00577a24, 4));
            for (s32 i = 0; i < n; ++i)
                if (w(g_005775b8, 0xa4 + u32(i) * 4) == h) return 0xb;
        }
    }
    const u32 n = w(g_00577a24, 4);
    wr(g_00577a24, 4) = n + 1;
    h16(g_005775b8, 0x2a4 + n * 2) = u16(hit._30);
    wr(g_005775b8, 0xa4 + n * 4) = h;
    return 0;
}

// @gow2 0008e88c  the target list filled from a touch query (category `cat`, the report above) about `center`,
// radius 16 x `radius`, that skips `owner`'s (default: `obj`'s +4) +4: spheres (with their checks) when `spheres`,
// else bounds. Returns the count. Checked against the asm.
s32 targets_gather_at2(f32 radius, u8* obj, Vec4 center, u32 cat, u8* owner, u32 spheres) {
    wr(g_00577a24, 8) = 0xffffffffu;
    f(g_00577a24, 0xc) = 3.40282347e38f;   // (the float at 0x56bcb8)
    wr(g_00577a24, 4) = 0u;
    if (!owner) owner = p8(w(obj, 4));
    CollQuery2& q = coll_query2();
    wr(g_00577a24, 0x20) = spheres;
    f(g_00577a24, 0x10) = center.x;
    q._00 = cat;
    q.report = targets_report2;
    q.mask = 0u;
    q.flags = 0u;
    q._10[0] = 0u;
    q._10[1] = w(owner, 4);
    q._20 = 0u;
    q._10[2] = 0u;
    q.data = 0u;
    f(g_00577a24, 0x14) = center.y;
    f(g_00577a24, 0x18) = center.z;
    f(g_00577a24, 0x1c) = center.w;
    if (spheres) level_touch_spheres2(radius * 16.0f, u32(g_006b9ce8), center);
    else level_touch_bounds2(radius * 16.0f, u32(g_006b9ce8), center);
    return s32(w(g_00577a24, 4));
}

// @gow2 00091edc  targets_gather_at2 about the point of `obj`'s node (+4's +4). Checked against the asm.
s32 targets_gather2(f32 radius, u8* obj, u32 cat, u8* owner, s32 spheres) {
    const Vec4 p = node_point(p8(w(p8(w(obj, 4)), 4)));
    return targets_gather_at2(radius, obj, p, cat, owner, u32(spheres));
}

namespace {
// @gow2 00115ea0  1 while goLghtnMain is made. Checked against the asm.
u32 lightning_live2() { return w(S(), 0) != 0; }

// @gow2 00115f44  message 0x40f (hurt) to an instance, `dmg` as a whole number. Checked against the asm.
void lightning_hurt2(u8* in, f32 dmg) {
    engine::InstanceEvent ev{};
    ev.type = 0x40f;
    ev.a = u32(s64(dmg));
    ev.b = 0u;
    ev.c = 0u;
    ev.d = 0u;
    engine::message_post2(engine::obj_class_by_index(19), in, &ev);
}

// @gow2 00115fa0  a bolt aimed at an instance without hit volumes (handle h, joint j): a new target turns the old
// one (a live object) back to white; then every 1 / min(rate, dmg) seconds it gets dmg / min(rate, dmg). Checked
// against the asm.
void bolt_hit_instance2(u8* r, u8* in, u32 h, u16 j, f32 dmg, f32 rate) {
    const u32 old = w(r, 4);
    if (old != h)
        if (u8* o = handle_obj(old)) foe::instance_tint_models(ptr<engine::Instance>(w(o, 4)), kWhite);
    wr(r, 4) = h;
    h16(r, 8) = j;
    const f32 n = rate < dmg ? rate : dmg;
    f(r, 0xc) = f32(f(r, 0xc)) - step();
    if (f32(f(r, 0xc)) <= 0.0f) {
        lightning_hurt2(in, dmg / n);
        f(r, 0xc) = f32(f(r, 0xc)) + 1.0f / n;
    }
}

// the set's moves' events brought up to this frame (unless its owner's +0x168 has 0x2000); 1 when it, a move,
// or 0x576758 says nothing can be hit
bool hv_untouchable(u8* hv) {
    u8* head = hv + 0xa8;
    if (!(w(p8(w(hv, 0x30)), 0x168) & 0x2000u)) {
        for (u8* n = p8(w(head, 0)); n != head; n = p8(w(n, 0))) {
            u8* m = p8(w(n, 8));
            const u32 now = ::gowc::render::g_video.frame;
            if (w(m, 0x50) != now) {
                wr(m, 0x50) = now;
                move_events2(m);
            }
        }
    }
    u32 bits = w(p8(w(hv, 0x44)), 0x5c) & 0x1000000u;
    for (u8* n = p8(w(head, 0)); n != head; n = p8(w(n, 0))) bits |= w(p8(w(n, 8)), 0x2b0) & 0x1000000u;
    return bits || u32(g_00576758) != 0;
}

// @gow2 0011659c  a creature (with hit volumes) struck by a bolt for `dmg` (move `move`, resist mask `mask`):
// nothing while it is untouchable, blocks, or resists; else a player hit, the GBL +0xf8 sound, the damage (team 1),
// and a push along the line from the hero to it (normalised in x y z): `push`, else GBL +0xfc for a creature with
// +0x168 bits 0..1, +0x102 without. Checked against the asm.
void bolt_strike2(u8* obj, f32 dmg, s32 move, u32 mask, const be<u16>* push) {
    u8* hv = p8(w(obj, 0x1c0));
    const u32 hero = g_00577968;
    if (hv_untouchable(hv)) return;
    if (hv_try_block2(hv, p8(w(p8(w(p8(hero), 4)), 4)), 0, move, mask)) return;
    u8* head = hv + 0xa8;
    u32 have = w(p8(w(hv, 0x44)), 0x10);
    for (u8* n = p8(w(head, 0)); n != head; n = p8(w(n, 0))) have |= w(p8(w(n, 8)), 0x10);
    if (mask & have) return;
    player_hits_add2(1.0f, hero, p8(w(obj, 4)));
    creature_play_hashed2(obj, w(p8(u32(g_00576790)), 0xf8));
    // (r4: whatever creature_play_hashed2 left there on the PS3; 0 here)
    hv_take_hit2(dmg, hv, 0, 0, move, -1, 0, Vec4{0.0f, 0.0f, 0.0f, 0.0f}, 1, 0);
    const Vec4 p = node_point(p8(w(obj, 4)));
    const Vec4 hp = node_point(p8(w(p8(w(p8(u32(g_00577968)), 4)), 4)));
    f32 dx = f32(p.x) - f32(hp.x), dy = f32(p.y) - f32(hp.y), dz = f32(p.z) - f32(hp.z);
    const f32 dw = f32(p.w) - f32(hp.w);
    const f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
    if (len != 0.0f) {
        const f32 k = 1.0f / len;
        dz *= k;
        dx *= k;
        dy *= k;
    }
    const Vec4 line{dx, dy, dz, dw};
    if (push) combat_push_apply2(hv, line, push);
    else if (w(obj, 0x168) & 3)
        combat_push_apply2(hv, line, ptr<const be<u16>>(u32(g_00576790) + 0xfc));
    else combat_push_apply2(hv, line, ptr<const be<u16>>(u32(g_00576790) + 0x102));
}

// @gow2 001169b0  a bolt aimed at a creature with hit volumes (handle h, joint j): a new target turns the old one
// (a live object) back to white and itself the row's tint (+0x20); then every 1 / min(rate, dmg) seconds it is
// struck for dmg / min(rate, dmg) (move `move`, mask `mask`). Checked against the asm.
void bolt_hit_creature2(u8* r, u8* obj, u32 h, u16 j, f32 dmg, f32 rate, s32 move, u32 mask) {
    u8* row = lightning_row();
    const u32 old = w(r, 4);
    if (old != h) {
        if (u8* o = handle_obj(old)) foe::instance_tint_models(ptr<engine::Instance>(w(o, 4)), kWhite);
        tint(p8(w(obj, 4)), reinterpret_cast<const be<f32>*>(row + 0x20));
    }
    wr(r, 4) = h;
    h16(r, 8) = j;
    f(r, 0xc) = f32(f(r, 0xc)) - step();
    if (f32(f(r, 0xc)) <= 0.0f) {
        bolt_strike2(obj, dmg / rate, move, mask, nullptr);
        f(r, 0xc) = f32(f(r, 0xc)) + 1.0f / rate;
    }
}

// @gow2 001164a4  bolt record i, its "goLghtnSingleBolt" made (time group 2, in the lightning level) when it has
// none. Checked against the asm.
u8* bolt_get2(s32 i) {
    u8* r = bolt(u32(i));
    if (w(r, 0)) return r;
    u8* lv = reinterpret_cast<u8*>(level_lightning2());
    engine::ObjClass* lc = engine::obj_class_by_index(h16(lv, 6));
    lc->vt->slot_40(lc, reinterpret_cast<engine::ObjHdr*>(lv + 4));
    engine::Instance* in = engine::instance_from_name2("goLghtnSingleBolt");
    wr(r, 0) = addr_of(in);
    engine::instance_set_time_group2(in, 2);
    engine::ObjClass* c22 = engine::obj_class_by_index(22);
    c22->vt->slot_44(c22);
    return r;
}

// @gow2 00116bf4  a bolt drawn from the nearer of two points (a, b) to its target's joint (+8) world point: the
// target an object's instance (a live plain handle), else the entry's instance (+4). The bolt's local matrix the
// identity at that origin; its "sourceJoint" and "targetJoint" turned along the line (rows: side, the unit line
// (w: the w difference), their cross), the target joint's point the line; its first part's material gets 1600 at
// +4 and its model's stamp is cleared. Checked against the asm.
void bolt_draw2(u8* r, Vec4 a, Vec4 b) {
    u8* in = p8(w(r, 0));
    if (!in) return;
    const s32 src = model_find_joint2(ptr<engine::Model>(w(in, 0xfc)), engine::name_hash("sourceJoint", 0));
    const s32 dst = model_find_joint2(ptr<engine::Model>(w(in, 0xfc)), engine::name_hash("targetJoint", 0));
    const u32 h = w(r, 4);
    u8* tin = nullptr;
    if (u8* o = handle_obj(h)) tin = p8(w(o, 4));
    else if (u8* e = handle_entry(h)) tin = p8(w(e, 4));
    if (!tin) return;
    const Mat4 tm = joint_world(ptr<engine::Model>(w(tin, 0xfc)), s32(h16(r, 8)));
    const f32 px = tm.m[12], py = tm.m[13], pz = tm.m[14], pw = tm.m[15];
    const f32 byd = py - b.y, ayd = py - a.y, bxd = px - b.x, axd = px - a.x, bzd = pz - b.z, azd = pz - a.z;
    const f32 db2 = std::fmaf(bzd, bzd, std::fmaf(bxd, bxd, byd * byd));
    const f32 da2 = std::fmaf(azd, azd, std::fmaf(axd, axd, ayd * ayd));
    const bool use_a = std::sqrt(da2) < std::sqrt(db2);
    const Vec4 o = use_a ? a : b;
    const f32 dx = use_a ? axd : bxd, dy = use_a ? ayd : byd, dz = use_a ? azd : bzd;
    const f32 dw = pw - f32(o.w);
    const f32 dist = std::sqrt(use_a ? da2 : db2);
    {
        auto* l = reinterpret_cast<be<f32>*>(in + 0x20);
        const f32 v[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, o.x, o.y, o.z, o.w};
        for (int i = 0; i < 16; ++i) l[i] = v[i];
        local_changed(in);
    }
    f32 nx = dx, ny = dy, nz = dz;
    if (dist != 0.0f) {
        const f32 k = 1.0f / dist;
        nz = dz * k;
        nx = k * dx;
        ny = dy * k;
    }
    f32 ax = ny - nz * 0.0f, ay = nz * 0.0f - nx, az = std::fmaf(nx, 0.0f, -(ny * 0.0f));
    const f32 al = std::sqrt(std::fmaf(az, az, std::fmaf(ax, ax, ay * ay)));
    if (al != 0.0f) {
        const f32 k = 1.0f / al;
        az *= k;
        ax *= k;
        ay *= k;
    }
    const f32 bx = std::fmaf(az, ny, -(ay * nz)), by = std::fmaf(ax, nz, -(az * nx)), bz = std::fmaf(ay, nx, -(ax * ny));
    const f32 rows[16] = {ax, ay, az, 0, nx, ny, nz, dw, bx, by, bz, 0, 0, 0, 0, 1};
    Mat4* lj = ptr<engine::Model>(w(in, 0xfc))->local_joints.get();
    for (int i = 0; i < 16; ++i) lj[src].m[i] = rows[i];
    for (int i = 0; i < 16; ++i) lj[dst].m[i] = rows[i];
    lj[dst].m[12] = dx;
    lj[dst].m[13] = dy;
    lj[dst].m[14] = dz;
    if (u8* part = first_part(in)) {   // (the PS3 code goes on from address 0 when there is none)
        u8* mat = p8(w(p8(w(part, 0xe8)), 0));
        u8* slot = part + 0x128;
        if (h16(mat, 0xc) & 0x10) slot = mat + (u32(h16(mat, 8)) + 5) * 4 + 4;
        f(slot, 4) = 1600.0f;
    }
    engine::g_xform_stamp = u64(engine::g_xform_stamp) + 1;
    ptr<engine::Model>(w(in, 0xfc))->stamp = 0u;
}

// @gow2 001163c0  SCR_Lightning's release: the last one out takes the prompt off (HUD slot 4), and unless its level
// is being torn down (+8 bit 2) ends the bolts and gives the hero's creature back its hit volumes and white.
// Checked against the asm.
void scr_lightning_release2(u8* o) {
    wr(S(), 0x78) = w(S(), 0x78) - 1;
    if (w(S(), 0x78) != 0) return;
    if (u32(g_005761f4)) hud_slot_set2(4, 0);
    u8* lv = reinterpret_cast<u8*>(engine::c4_obj_parent_level(reinterpret_cast<engine::ObjHdr*>(o)));
    if (h16(lv, 8) & 2) return;
    bolts_end2();
    const u32 hero = g_00577968;
    if (!hero) return;
    u8* cr = p8(w(p8(hero), 4));
    actor_hit_volume_unmark2(cr);
    foe::instance_tint_models(ptr<engine::Instance>(w(cr, 4)), kWhite);
}
}  // namespace

// @gow2 0011728c  SCR_Lightning's run. A stop flag (+0x74) marks the hero's creature's hit volumes and ends it. The
// first run takes the 0x4000 bit and the release; the first object in brings the level in, makes goLghtnMain /
// goLghtnHide (time group 2) / goLghtnRadius and the six arm pieces (Wrist, Elbow, Shoulder on the L / R wrist,
// radius and humerus joints; the wrists' joints kept), clears the bolts, spends the row's magic (+0xc) and tints the
// arms (+0x20). Each frame (while goLghtnMain lives; else the hit volumes are marked): with mashing (row +0x18 bit
// 0) the "PB_CircleBtnSmash" prompt, the mash draining (+0x50 a second, at most +0x54) and gaining 1 a circle
// press; its fraction k scales the damage (+4 with the unlock, else +0), the hits a second (+8) and the radius (+0x14)
// by 1 + k (+0x38 / +0x3c / +0x44 - 1). goLghtnMain and goLghtnHide sit at the hero; he turns (+0x4c degrees a
// second, times k); up to five bolts go to the targets in his radius (16 x radius in x z for plain instances), the
// spare ones are freed; goLghtnRadius eases to the radius and its animations follow the time over the duration
// (+0x10); the bolts are drawn from the wrists. At the end of the duration the hit volumes are marked. Checked
// against the asm.
void scr_lightning2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    const u32 hero = g_00577968;
    u8* cr = p8(w(p8(hero), 4));
    if (w(S(), 0x74)) {
        actor_hit_volume_mark2(cr);
        h16(o, 0x2a) = 0xffff;
        return;
    }
    u8* lv = reinterpret_cast<u8*>(level_lightning2());
    u8* row = lightning_row();
    if (!(h16(o, 0x2c) & 0x4000)) {
        h16(o, 0x2c) = 0x4000;
        *reinterpret_cast<bfn<void(u8*)>*>(o + 0x48) = scr_lightning_release2;
        wr(S(), 0x78) = w(S(), 0x78) + 1;
        if (w(S(), 0x78) == 1) {
            engine::ObjClass* lc = engine::obj_class_by_index(h16(lv, 6));
            lc->vt->slot_40(lc, reinterpret_cast<engine::ObjHdr*>(lv + 4));
            engine::Instance* m = engine::instance_from_name2("goLghtnMain");
            wr(S(), 0) = addr_of(m);
            engine::instance_set_time_group2(m, 2);
            engine::Instance* hide = engine::instance_from_name2("goLghtnHide");
            wr(S(), 0x6c) = addr_of(hide);
            engine::instance_set_time_group2(hide, 2);
            wr(S(), 0x70) = addr_of(engine::instance_from_name2("goLghtnRadius"));
            static const char* const kJoints[6] = {"Lwrist", "Rwrist", "Lradius", "Rradius", "Lhumerus", "Rhumerus"};
            static const char* const kPieces[3] = {"goLghtnWrist", "goLghtnElbow", "goLghtnShoulder"};
            s32 joint[6];
            for (u32 k = 0; k < 6; ++k) {
                u8* hin = p8(w(cr, 4));
                engine::Instance* piece = engine::instance_from_name2(kPieces[k / 2]);
                wr(S(), 0x54 + k * 4) = addr_of(piece);
                joint[k] = model_find_joint2(ptr<engine::Model>(w(hin, 0xfc)), engine::name_hash(kJoints[k], 0));
                if (piece) {
                    engine::instance_set_time_group2(piece, 2);
                    engine::instance_attach2(ptr<engine::Instance>(addr_of(hin)), piece, joint[k]);
                }
            }
            wr(S(), 0x7c) = u32(joint[0]);
            wr(S(), 0x80) = u32(joint[1]);
            engine::ObjClass* c22 = engine::obj_class_by_index(22);
            c22->vt->slot_44(c22);
            for (u32 i = 0; i < 5; ++i) {
                wr(bolt(i), 0xc) = 0u;
                wr(bolt(i), 0) = 0u;
                wr(bolt(i), 4) = 0u;
            }
            wr(S(), 0x88) = 0u;
            wr(S(), 0x84) = 0u;
            f(S(), 0x8c) = 1.0f;
            magic_spend2(p8(hero), f(row, 0xc));
            tint(p8(w(cr, 4)), reinterpret_cast<const be<f32>*>(row + 0x20));
        }
    }
    if (!lightning_live2()) {
        actor_hit_volume_mark2(cr);
        return;
    }
    if (row[0x18] & 1) {
        if (u32(g_005761f4)) {
            if (S()[0x90] == 0) {
                wr(S(), 0x98) = engine::name_hash("PB_CircleBtnSmash", 0);
                S()[0x90] = 1;
            }
            hud_slot_set2(4, s32(w(S(), 0x98)));
        }
        f32 mash = f32(f(S(), 0x84)) - step() * f32(f(row, 0x50));
        f(S(), 0x84) = mash;
        if (mash <= 0.0f) mash = 0.0f;
        if (!(mash < f32(f(row, 0x54)))) mash = f(row, 0x54);
        f(S(), 0x84) = mash;
        u8* pad = p8(w(p8(w(p8(u32(g_00577968)), 8)), 4));
        if ((w(pad, 0x28) & ~w(pad, 0x2c)) & 0x20) f(S(), 0x84) = mash + 1.0f;
    }
    const f32 k = f32(f(S(), 0x84)) / f32(f(row, 0x54));
    const f32 base = u32(g_0057677c) ? f32(f(row, 4)) : f32(f(row, 0));
    const f32 dmg = base * std::fmaf(k, f32(f(row, 0x38)) - 1.0f, 1.0f);
    const f32 radius = std::fmaf(k, f32(f(row, 0x44)) - 1.0f, 1.0f) * f32(f(row, 0x14));
    const f32 rate = std::fmaf(k, f32(f(row, 0x3c)) - 1.0f, 1.0f) * f32(s8(row[8]));
    const Vec4 hp = node_point(p8(w(cr, 4)));
    if (u8* m = p8(w(S(), 0))) place(m, 1.0f, hp);
    if (u8* hide = p8(w(S(), 0x6c))) place(hide, 1.0f, hp);
    // the turn: the creature's matrix (+0x50) after a turn about y
    {
        Mat4 cm;
        std::memcpy(&cm, cr + 0x50, sizeof cm);
        f(p8(w(cr, 0x1c0)), 0x38) = 0.0f;
        Mat4 rot, out;
        const f32 yaw = k * (f32(f(row, 0x4c)) / 180.0f * 3.14159274f) * step();
        engine::mat_from_angles(0.0f, yaw, 0.0f, &rot);
        render::mat4_mul(&out, &rot, &cm);
        std::memcpy(cr + 0x50, &out, sizeof out);
    }
    const s32 count = targets_gather2(radius, p8(u32(g_00577968)), 0x100002u, nullptr, 1);
    s32 used = 0;
    if (count > 0) {
        for (s32 i = 0;;) {
            be<u32> hv;
            target_handle2(&hv, p8(hero), i);
            const u32 h = hv;
            const u16 j = target_joint2(p8(hero), i);
            ++i;
            u8* e = handle_entry(h);
            u8* in = e ? p8(w(e, 4)) : nullptr;
            u8* obj = (!(h & 0xe0000000u) && e) ? p8(w(e, 8)) : nullptr;
            if (obj && w(obj, 0x1c0)) {
                bolt_hit_creature2(bolt_get2(used++), obj, h, j, dmg, rate, s8(row[0x30]), w(row, 0x34));
            } else if (obj) {
                bolt_hit_instance2(bolt_get2(used++), in, h, j, dmg, rate);
            } else if (in) {   // (no instance: the PS3 reads its matrix from address 0)
                Mat4 mm;
                engine::instance_model_matrix(&mm, ptr<engine::Instance>(addr_of(in)));
                const Vec4 me = node_point(p8(w(cr, 4)));
                const f32 dx = f32(mm.m[12]) - f32(me.x), dz = f32(mm.m[14]) - f32(me.z);
                const f32 d = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, 0.0f)));
                if (!(radius * 16.0f < d)) bolt_hit_instance2(bolt_get2(used++), in, h, j, dmg, rate);
            }
            if (count == i) break;
            if (used > 4) break;
        }
    }
    // the spare bolts freed, their targets back to white
    for (; used <= 4; ++used) {
        u8* r = bolt(u32(used));
        if (const u32 in = w(r, 0)) engine::instance_def_release2(ptr<engine::Instance>(in));
        wr(r, 0) = 0u;
        if (w(r, 4)) {
            if (u8* ob = handle_obj(w(r, 4))) foe::instance_tint_models(ptr<engine::Instance>(w(ob, 4)), kWhite);
            wr(r, 4) = 0u;
        }
    }
    const f32 prev = f(S(), 0x8c);
    const f32 eased = std::fmaf(radius - prev, 0.05f, prev);
    f(S(), 0x8c) = eased;
    const Vec4 cp = node_point(p8(w(cr, 4)));
    if (u8* rad = p8(w(S(), 0x70))) {
        place(rad, eased, cp);
        if (u8* part = first_part(rad)) {
            f32 t = f32(f(S(), 0x88)) / f32(f(row, 0x10));
            if (t >= 1.0f) t = 1.0f;
            const s32 n = s32(w(p8(w(part, 0xd0)), 4));
            for (s32 a = 0; a < n; ++a) {
                u8* ent = p8(w(p8(w(part, 0xd0)), 8) + u32(a) * 4);
                u8* player = p8(w(p8(w(ent, 0)), 0x4c));
                if (!player) continue;
                engine::anim_player_seek2(player, t * engine::anim_player_length2(player));
                f(player, 0x2c) = 0.0f;
            }
        }
    }
    auto* hm = ptr<engine::Model>(w(p8(w(cr, 4)), 0xfc));
    const Mat4 ja = joint_world(hm, s32(w(S(), 0x7c)));
    const Mat4 jb = joint_world(hm, s32(w(S(), 0x80)));
    const Vec4 a{ja.m[12], ja.m[13], ja.m[14], ja.m[15]};
    const Vec4 b{jb.m[12], jb.m[13], jb.m[14], jb.m[15]};
    for (u32 i = 0; i < 5; ++i) bolt_draw2(bolt(i), a, b);
    f(S(), 0x88) = std::fmaf(f32(g_0056bafc[2]), f32(g_0056baf0), f32(f(S(), 0x88)));
    if (f32(f(row, 0x10)) <= f32(f(S(), 0x88))) actor_hit_volume_mark2(cr);
}
}  // namespace gowc::game
