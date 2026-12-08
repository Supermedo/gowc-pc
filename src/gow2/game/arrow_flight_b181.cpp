// SuperMedo God of War Collection PC - decompiled GOW2: the arrow handle's table, flight and hits (GOW1 arrow_update / arrow_hit / arrow_move / arrow_concuss / arrow_hit_effect in src/gow1/orb/arrow.cpp,
// reworked: GOW2's arrows keep the last four creatures they went into, block on a creature's hit volume, stop on
// a guard and push the creature through its hit volume). The arrow handle (from the "odbArrow" pool, table
// 0x511e70): +4 flags (1 stuck, 2 under water, 4 dropped, 8 concussed, 0x80000000 dead), +8 its object handle,
// +0xc the velocity, +0x1c the aim offset, +0x2c the template, +0x30 its instance, +0x34 the trail effect,
// +0x38 the shooter's handle, +0x3c the target's handle, +0x40 the shooter's instance flags, +0x44 the next of the
// four creature slots +0x48, +0x58 the time, +0x5c the gravity. Checked against the asm.
#include "gowc/types.h"
#include <bit>
#include <cmath>
#include "gow1/engine/c13_part.h"
#include "gow1/engine/model.h"
#include "gow1/engine/object.h"
#include "gow1/render/view.h"
#include "gow2/engine/coll2.h"
#include "gow2/game/effect_handle2.h"
#include "gow1/render/video.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577518;      // the object handle table
extern gowc::be<gowc::u32> g_007eec74[];    // the child-list slot of each class
extern gowc::u8 g_00821fc8[0x414];          // the engine's class table (+4 the level class, +0x4c the post office,
                                            // +0x58 the world)
extern gowc::be<gowc::u32> g_006b9ce8;      // the default level
extern gowc::be<gowc::u32> g_0057683c;      // a material's flags word's offset (bit 0: hard)
extern gowc::be<gowc::u32> g_0057685c;      // a material's MFX name hash's offset
extern gowc::be<gowc::u32> g_00576838;      // a material's kind word's offset (bit 1: water)
extern gowc::be<gowc::u32> g_00577658;      // the hero state flags
extern gowc::be<gowc::u32> g_00576758;      // set: nothing takes damage
extern gowc::be<gowc::u32> g_00577968;      // the player
}

namespace gowc::engine {
void instance_def_release2(Instance* in);                             // 0x24ea98 (instance_put2.cpp)
f32 obj_time_rate2(ObjHdr* o, s32 group);                             // 0x24be88 (class3_track2.cpp)
void* find_named_hash2(u32 hash, u8* level);                          // 0x232f44 (named_find.cpp)
void message_post2(ObjClass* sys, void* instance, const void* msg);   // 0x2347b4 (post_office.cpp)
void instance_attach2(Instance* in, Instance* child, s32 joint);      // 0x24caa0 (instance2.cpp)
void instance_set_time_group2(Instance* in, s16 group);               // 0x24c484 (instance2.cpp)
}
namespace gowc::orb {
void fx_handle_construct_named_at2(FxHandle2* h, const char* name, u32 flags, engine::Mat4 m, engine::Instance* parent,
                                   s32 joint);   // 0xc7ad4 (effect_handle2.cpp)
void fx_handle_construct_named_up2(FxHandle2* h, const char* name, u32 flags, engine::Vec4 pos, engine::Vec4 up,
                                   engine::Instance* parent, s32 joint);   // 0xc806c (effect_handle2.cpp)
void fx_handle_set_velocity2(FxHandle2* h, engine::Vec4 v);         // 0xc6a10 (effect_handle2.cpp)
}
namespace gowc::game {
void handle_owner_destruct2(u8* o);                                   // 0xbd63c (twins_b173.cpp)
void pool_bcf20_b173(void* rec);                                      // 0xbcf20 (pools_b173.cpp)
void arrow_play_sound2(u8* a, const char* name);                      // 0xbd15c (twins_b173.cpp)
s32 arrow_hit_report2();                                              // 0xbdb78 (twins_b173.cpp)
engine::Mat4* frame_from_dir_b177(engine::Mat4* out, engine::Vec4 dir, engine::Vec4 pos);   // 0xbdda0 (arrow2_b177.cpp)
engine::Vec4* aim_lead_point_b177(engine::Vec4* out, engine::Vec4 from, engine::Vec4 from_vel, f32 speed,
                                  engine::Vec4 to, engine::Vec4 to_vel, f32 lead);   // 0xbcd08 (aim_lead_b177.cpp)
void c13_part_set_alpha2(engine::C13Part* o, f32 alpha);              // 0x27c620 (creature2.cpp)
engine::Instance* concussion_burst2(f32 damage, u32 owner_h, u8* inner, u8* level, const u8* t,
                                    const engine::Mat4* m);   // 0x104af8 (concussion2.cpp)
s32 hv_try_block2(u8* hv, u8* attacker, u32 data, s32 move, u32 mask);   // 0xe34dc (combat_contact2.cpp)
s32 obj_def_class2(u8* o);                                            // 0x63e08 (hit_volume2.cpp)
void hv_move_event2(u8* hv, s32 kind, u32 tgt, s32 tmove, s32 tcls, s32 thp, u32 want);   // 0xec504 (hit_volume2.cpp)
void combat_push_apply2(u8* hv, engine::Vec4 line, const be<u16>* push);   // 0xe8b14 (combat_contact2.cpp)
engine::Vec4* combat_push2(engine::Vec4* out, u8* hv, engine::Vec4 line, const be<u16>* push);   // 0xe885c
f32 hv_take_hit2(f32 dmg, u8* hv, u32 r4, u32 attacker, s32 move, s32 cls, u32 want, engine::Vec4 push, u32 team,
                 u32 flags);                                          // 0xeeeac (combat_contact2.cpp)
void creature_stun2(f32 t, u8* c, u8* by, u32 unused, u32 hold);      // 0x633cc (combat_contact2.cpp)
void mfx_contact_effect2(f32 rate, u8* entry, engine::Vec4 pos, engine::Vec4 up, u32 set, engine::Instance* parent,
                         s32 joint);                                  // 0xba128 (creature_fx2.cpp)
void mfx_blood2(u8* entry, u32 handle, s32 joint, engine::Vec4 dir, engine::Vec4 pos, s32 world_dir);   // 0xb9b60
void move_events2(u8* m);                                             // 0xea0ec (move_events2.cpp)
u8* screen_obj2();                                                    // 0x11f528 (camera_object2.cpp)
void player_hits_add2(f32 n, u32 player, u8* victim);                 // 0x8a4d4 (rage_titans2.cpp)
void script_event_post2(u32 event, u32 arg, u32 a, u32 b, u32 instance);   // 0x1fc8c (script_frame2.cpp)

void arrow_update_b181(orb::GameHandle* g);

namespace {
using engine::Mat4;
using engine::Vec4;

u32 word(u32 a, u32 off) { return *ptr<be<u32>>(a + off); }
be<u32>& wr(u32 a, u32 off) { return *ptr<be<u32>>(a + off); }
be<f32>& fr(u32 a, u32 off) { return *ptr<be<f32>>(a + off); }
u16 half_word(u32 a, u32 off) { return *ptr<be<u16>>(a + off); }

// a self-relative pointer at a (0: none)
u32 self_rel(u32 a) {
    const u32 o = word(a, 0);
    return o ? o + a : 0u;
}
// the handle table's entry for h (+0 the handle, +4 the instance, +8 the object)
u32 hentry(u32 h) { return u32(g_00577518) + 8 + (h & 0x1ff) * 12; }
// the object of a handle with no kind bits that is its entry's (0: none)
u32 hobject(u32 h) {
    if (h & 0xe0000000u) return 0;
    const u32 e = hentry(h);
    return word(e, 0) == h ? word(e, 8) : 0u;
}
// the first handle with no kind bits on an instance's handle ring (+0xf4), 0 when none
u32 first_live(u32 in) {
    const u32 head = word(in, 0xf4);
    if (head == 0) return 0;
    for (u32 n = word(head, 0); n != head; n = word(n, 0)) {
        const u32 h = word(n, 8);
        if (!(h & 0xe0000000u)) return h;
    }
    return 0;
}
// the trail (or any effect handle at +off) asked to stop (its flag 2) while the entry holds it; `clear` also lets
// the field go then
void stop_effect(u32 h, u32 off, bool clear) {
    const u32 t = word(h, off);
    const u32 e = hentry(t);
    if (word(e, 0) != t) return;
    const u32 o = word(e, 8);
    if (o == 0) return;
    wr(o, 4) = word(o, 4) | 2u;
    if (clear) wr(h, off) = 0u;
}
// a node's world matrix (+0x70, brought up to date) when it hangs on a joint (+0x60 not -1), else its own (+0x20)
u32 node_world(u32 n) {
    if (s16(half_word(n, 0x60)) == -1) return n + 0x20;
    if (u64(*ptr<be<u64>>(n + 0x68)) != u64(engine::g_xform_stamp))
        engine::node_update_world(ptr<engine::WorldNode>(n), engine::g_xform_stamp);
    return n + 0x70;
}
Mat4 mat_at(u32 a) {
    Mat4 m;
    for (u32 i = 0; i < 16; ++i) m.m[i] = fr(a, i * 4);
    return m;
}
void set_mat(u32 a, const Mat4& m) {
    for (u32 i = 0; i < 16; ++i) fr(a, i * 4) = f32(m.m[i]);
}
Vec4 row(const Mat4& m, u32 r) { return Vec4{m.m[r * 4], m.m[r * 4 + 1], m.m[r * 4 + 2], m.m[r * 4 + 3]}; }
void set_row(Mat4& m, u32 r, const f32* v) {
    for (u32 i = 0; i < 4; ++i) m.m[r * 4 + i] = v[i];
}
void set_row(u32 m, u32 r, const f32* v) {
    for (u32 i = 0; i < 4; ++i) fr(m, r * 16 + i * 4) = v[i];
}
Vec4 vec(const f32* v) { return Vec4{v[0], v[1], v[2], v[3]}; }
Vec4 vec_at(u32 a) { return Vec4{fr(a, 0), fr(a, 4), fr(a, 8), fr(a, 0xc)}; }
// a row vector times m, summed as the PS3 does (y, x, z, w)
Vec4 xform(f32 x, f32 y, f32 z, f32 w, const Mat4& m) {
    f32 r[4];
    for (u32 j = 0; j < 4; ++j)
        r[j] = std::fmaf(w, f32(m.m[12 + j]), std::fmaf(z, f32(m.m[8 + j]), std::fmaf(x, f32(m.m[j]), y * f32(m.m[4 + j]))));
    return vec(r);
}
// a half float as a float (its bits moved into place, scaled by 2^112: 0x07800000 is 2^-112)
f32 half(u16 h) {
    return std::bit_cast<f32>(((h & 0x8000u) << 16) | ((h & 0x7fffu) << 13)) / std::bit_cast<f32>(0x07800000u);
}
engine::ObjClass* cls(u32 off) { return ptr<engine::ObjClass>(word(addr_of(g_00821fc8), off)); }
// the level class's slot 0x50: the level an object lives in
u32 level_of(u32 obj) {
    engine::ObjClass* c = cls(4);
    return addr_of(c->vt->slot_50(c, ptr<engine::ObjHdr>(obj)));
}
// the instance's model part (its class-15 child, link at +0x14; 0: none)
u32 model_part(u32 in) {
    const u32 link = word(in, 0xb8 + u32(g_007eec74[15]) * 4);
    return link ? link - 0x14 : 0u;
}
void touch(u32 in) { engine::node_touch(ptr<engine::Node>(in)); }
}  // namespace

// the arrow handle's table (0x511e70): the owner destructor 0xbd63c, 0xbd584, kind 0 (0x3a5ed0), 0xc25e8, nothing
namespace {
void arrow_vt_dtor(orb::GameHandle* g) { handle_owner_destruct2(reinterpret_cast<u8*>(g)); }
void arrow_destroy_b181(orb::GameHandle* g);
s32 arrow_vt_kind(orb::GameHandle*) { return 0; }
void arrow_vt_nop(orb::GameHandle*) {}
}  // namespace
extern const orb::GameHandleVt k_arrow_handle_vt_b181;
const orb::GameHandleVt k_arrow_handle_vt_b181 = {arrow_vt_dtor, arrow_destroy_b181, arrow_vt_kind, arrow_update_b181,
                                                  arrow_vt_nop};

namespace {
// @gow2 000bd584  (table 0x511e70 slot 1) the owner destructor (0xbd63c inlined), then back to its heap's pool
void arrow_destroy_b181(orb::GameHandle* g) {
    handle_owner_destruct2(reinterpret_cast<u8*>(g));
    pool_bcf20_b173(g);
}
}  // namespace

// @gow2 000bce2c  1 when creature instance `in`'s first handle (+0xf4 ring) is not one of the four the arrow went
// into (+0x48), which it then takes in the next slot (+0x44, round); 0 when it is. 1 with no handle.
u32 arrow_seen_add_b181(u8* h, u32 in) {
    const u32 a = addr_of(h);
    const u32 head = word(in, 0xf4);
    if (head == 0 || word(head, 0) == head) return 1;
    const u32 id = word(word(head, 0), 8);
    if (id == 0) return 1;
    for (u32 i = 0; i < 4; ++i)
        if (word(a, 0x48 + i * 4) == id) return 0;
    const u32 n = word(a, 0x44);
    wr(a, 0x44) = (n + 1) & 3u;
    wr(a, 0x48 + n * 4) = id;
    return 1;
}

// @gow2 000bdffc  (GOW1 arrow_move 0xab528) `step` of the frame's travel (the velocity x 16 x the instance's time
// rate) added to the place of m, which then looks along -velocity (0xbdda0)
Mat4* arrow_move_b181(u8* h, Mat4* m, f32 step) {
    const u32 a = addr_of(h);
    f32 x = fr(a, 0xc) * 16.0f, w = fr(a, 0x18) * 16.0f, y = fr(a, 0x10) * 16.0f, z = fr(a, 0x14) * 16.0f;
    const f32 px = m->m[12], pw = m->m[15], pz = m->m[14], py = m->m[13];
    const f32 r = engine::obj_time_rate2(ptr<engine::ObjHdr>(word(a, 0x30)), 0);
    x *= r, w *= r, y *= r, z *= r;
    const Vec4 vel = vec_at(a + 0xc);
    const f32 p[4] = {std::fmaf(x, step, px), std::fmaf(y, step, py), std::fmaf(z, step, pz), std::fmaf(w, step, pw)};
    return frame_from_dir_b177(m, vel, vec(p));
}

// @gow2 000c0d40  the arrow stops: no velocity, the rest of the step moved, the hit effect (no creature, `group`
// the time group), its trail stopped and let go, stuck from now on
void arrow_hit_effect_b181(u8* h, const Mat4* m, u32 hit, s32 joint, s32 group);
void arrow_stop_b181(u8* h, Mat4* m, f32 step, s32 group) {
    const u32 a = addr_of(h);
    for (u32 i = 0; i < 4; ++i) fr(a, 0xc + i * 4) = 0.0f;
    arrow_move_b181(h, m, step);
    arrow_hit_effect_b181(h, m, 0, -1, group);
    stop_effect(a, 0x34, true);
    wr(a, 4) = word(a, 4) | 1u;
    wr(a, 0x58) = 0u;
}

// @gow2 000bd270  (GOW1 arrow_concuss 0xacf48) once, for a template with a concussion record (+0x44): the burst goes
// off at the arrow (its node's world matrix; rows 0..2 the identity with the record's flag 0x20 at +1, else turned
// to rows 1, 2, 0), its radius the half float at +0x16 of the record's +0xc sub-record; then dead and concussed
void arrow_concuss_b181(u8* h) {
    const u32 a = addr_of(h);
    if (word(a, 4) & 8u) return;
    const u32 rec = self_rel(word(a, 0x2c) + 0x44);
    if (rec == 0) return;
    const u32 in = word(a, 0x30);
    Mat4 m = mat_at(node_world(in));
    if (*ptr<u8>(rec + 1) & 0x20) {
        const f32 id[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
        for (u32 i = 0; i < 12; ++i) m.m[i] = id[i];
    } else {
        const Mat4 o = m;
        for (u32 i = 0; i < 4; ++i) {
            m.m[i] = o.m[4 + i];
            m.m[4 + i] = o.m[8 + i];
            m.m[8 + i] = o.m[i];
        }
    }
    const u32 owner = word(a, 0x38);
    const u32 lvl = level_of(in);
    const u32 lvl2 = level_of(word(a, 0x30));
    const u32 sub = self_rel(rec + 0xc);   // (NB the PS3 reads +0x16 of 0 when the sub-record is missing)
    const f32 radius = sub ? half(half_word(sub, 0x16)) : 0.0f;
    concussion_burst2(radius, owner, ptr<u8>(lvl), ptr<u8>(word(lvl2, 0x88)), ptr<u8>(rec), &m);
    wr(a, 4) = word(a, 4) | 0x80000008u;
}

// @gow2 000c0518  (GOW1 arrow_hit_effect 0xab7b8) the hit effect at m, made in the arrow's level (pushed as the
// current one when the world makes objects elsewhere): with the template's attach flag (+0x6e 0x20) its +0x24
// effect on creature instance `hit` at `joint` (then placed at m relative to the joint), else its +0x28 effect (or
// +0x24 when that has none) free; the effect's instance goes to time group `group` with its +0xf0 bit 0x10 cleared
void arrow_hit_effect_b181(u8* h, const Mat4* m, u32 hit, s32 joint, s32 group) {
    const u32 a = addr_of(h);
    u32 t = word(a, 0x2c);
    {
        const u32 n1 = self_rel(t + 0x24);
        if (!n1 || *ptr<const char>(n1) == 0) {   // (NB the PS3 reads the name at 0 when there is none)
            if (half_word(t, 0x6e) & 0x20) return;
            const u32 n2 = self_rel(t + 0x28);
            if (!n2 || *ptr<const char>(n2) == 0) return;
        }
    }
    engine::ObjClass* world = cls(0x58);
    u32 cur;
    {
        const u32 ws = addr_of(world) + 0x48;
        cur = word(ws, u32(s32(s8(*ptr<u8>(ws + 0x80))) * 4));
        if (cur == 0xfffffffcu) cur = 0;
    }
    const bool pushed = cur != word(level_of(word(a, 0x30)), 0x88);
    if (pushed) {
        const u32 l = word(level_of(word(a, 0x30)), 0x88);
        engine::ObjClass* c = cls(u32(half_word(l, 6)) * 4);
        c->vt->slot_40(c, ptr<engine::ObjHdr>(l + 4));
    }
    t = word(a, 0x2c);
    orb::FxHandle2* fx = nullptr;
    if (half_word(t, 0x6e) & 0x20) {
        const u32 name = self_rel(t + 0x24);
        fx = orb::fx_handle_alloc2(ptr<u8>(world->vt->slot_48(world)));
        if (fx) orb::fx_handle_construct_named_at2(fx, ptr<const char>(name), 0, *m, ptr<engine::Instance>(hit), joint);
        if (hit && word(hit, 0xfc) && joint >= 0) {
            auto* md = ptr<engine::Model>(word(hit, 0xfc));
            if (u64(md->stamp) != u64(engine::g_xform_stamp)) engine::model_update(md, engine::g_xform_stamp);
            Mat4 inv;
            render::mat4_inverse_affine(&inv, ptr<Mat4>(word(addr_of(md), 0x54) + u32(joint) * 64));
            if (fx && s32(u32(fx->flags)) >= 0) {
                Mat4 out;
                render::mat4_mul(&out, m, &inv);
                const u32 fi = addr_of(fx->instance.get());
                set_mat(fi + 0x20, out);
                touch(fi);
            }
        }
    } else {
        const u32 n2 = self_rel(t + 0x28);
        const u32 name = (n2 && *ptr<const char>(n2) != 0) ? n2 : self_rel(t + 0x24);
        fx = orb::fx_handle_alloc2(ptr<u8>(world->vt->slot_48(world)));
        if (fx) orb::fx_handle_construct_named_at2(fx, ptr<const char>(name), 0, *m, nullptr, -1);
    }
    if (fx && s32(u32(fx->flags)) >= 0) {
        engine::instance_set_time_group2(fx->instance.get(), s16(group));
        auto* f0 = ptr<be<u16>>(addr_of(fx->instance.get()) + 0xf0);
        *f0 = u16(u16(*f0) & ~0x10u);
    }
    if (pushed) world->vt->slot_44(world);
}

// @gow2 000c0e74  (GOW1 arrow_hit 0xad208) the flight's segment test hit the contact (the new matrix is the query's
// +0x20). The shooter's own instance (the hit instance walked up to the first with +0xec & 3) is passed through,
// and so is a creature's soft part (material flag 1 clear). A hit is turned away when the creature's hit volume
// (+0x1c0) blocks (0xe34dc, or its moves' guard bits +0x10 meet the template's +0x54; not with template flag 0x100)
// or, with no hit volume, when the material's MFX (its under-water one when under water) deflects (+0x2b bit 0)
// a template with a deflect flag (+0x6e 0xe): the block sound (+0x2c), then the arrow drops (flag 4: down; against
// the level only when the normal points up, else it stops), goes straight back (flag 8, the shooter forgotten),
// is mirrored, or (blocked by a guard without the deflect) stops; a guard also gets move event 0x12 and the push
// (+0x68). A creature under the blades' 0x200000 while the hero has 0x20000 just kills the arrow. Anything else
// plays the material's sound (+0x30 list), and: the level (no instance): the hit effect, the MFX effect, water slows
// the arrow once (x 0.4, the under-water trail +0x20) or it sticks; a creature it has not gone into yet: it sticks
// into the hit joint (the closest bone for instance flag 0x80000; template flag 0x200: not), the MFX blood and
// effect, the hit effect, then message 0x3fc (a creature that takes no damage now, unless template flag 0x10, or
// one without a hit volume) or the damage (+0x48 through 0xeeeac with the push +0x5c / +0x62, the concussion,
// events 0x40f / 0x3fc; +0x4c > 0: a stun instead for a creature with 0x880000) and the second MFX (+0x58)
void arrow_hit_b181(u8* h) {
    const u32 a = addr_of(h);
    const CollHit2& hit = coll_hit2();
    const u32 m = coll_query2()._20;
    const u32 t = word(a, 0x2c);
    const u32 tf = half_word(t, 0x6e);
    const u32 owner = word(a, 0x38);
    const u32 own = word(hentry(owner), 0) == owner ? word(hentry(owner), 4) : 0u;
    const u32 own_obj = hobject(owner);
    const u32 shape = hit.shape;
    const u32 hi = shape ? word(shape, 0x18) : 0u;
    u32 root = hi;
    if (root)
        while (word(root, 0x18) != 0 && !(word(root, 0xec) & 3u)) root = word(root, 0x18);
    u32 creature = 0, hv = 0;
    if (root) {
        if (own == root) return;
        if (word(root, 0xec) & 3u) {
            const u32 ch = first_live(root);
            if (!(ch & 0xe0000000u) && word(hentry(ch), 0) == ch) {
                creature = word(hentry(ch), 8);
                hv = creature ? word(creature, 0x1c0) : 0u;
            }
        }
    }
    const f32 P0[4] = {hit.point.x, hit.point.y, hit.point.z, hit.point.w};
    f32 P[4] = {P0[0], P0[1], P0[2], P0[3]};
    const f32 nx = hit.normal.x, ny = hit.normal.y, nz = hit.normal.z, nw = hit.normal.w;
    const u32 mat = hit.material;
    if (hi && creature && !(word(mat + u32(g_0057683c), 0) & 1u)) return;
    // a guard
    bool blocked = false;
    if (hv && !(tf & 0x100)) {
        if (hv_try_block2(ptr<u8>(hv), ptr<u8>(own), 0, -1, word(t, 0x54)) != 0) {
            blocked = true;
        } else {
            u32 bits = word(word(hv, 0x44), 0x10);
            for (u32 n = word(hv + 0xa8, 0); n != hv + 0xa8; n = word(n, 0)) bits |= word(word(n, 8), 0x10);
            blocked = (bits & word(t, 0x54)) != 0;
        }
    }
    // the material's MFX (its under-water one under water)
    u32 mfx = addr_of(engine::find_named_hash2(word(mat + u32(g_0057685c), 0), nullptr));
    if (mfx && (word(a, 4) & 2u)) mfx = self_rel(mfx);
    const bool mfx_deflect = mfx && (*ptr<u8>(mfx + 0x2b) & 1) && (tf & 0xe);
    const f32 rest = 1.0f - f32(hit.t);
    const s32 group = s16(half_word(word(a, 0x30), 0xf2));
    if (hv ? blocked : mfx_deflect) {
        set_row(m, 3, P0);
        arrow_play_sound2(h, ptr<const char>(self_rel(t + 0x2c)));
        if (creature && (word(creature, 0x16c) & 0x200000u) && (u32(g_00577658) & 0x20000u)) {
            wr(a, 4) = word(a, 4) | 0x80000000u;
            stop_effect(a, 0x34, false);
        } else if (blocked && !mfx_deflect) {
            arrow_stop_b181(h, ptr<Mat4>(m), rest, group);
        } else {
            be<f32>* v = ptr<be<f32>>(a + 0xc);
            auto reflect = [&] {
                f32 d = std::fmaf(nz, f32(v[2]), std::fmaf(nx, f32(v[0]), ny * f32(v[1])));
                d = d + d;
                v[0] = f32(v[0]) - d * nx, v[1] = f32(v[1]) - ny * d, v[2] = f32(v[2]) - d * nz, v[3] = f32(v[3]) - d * nw;
            };
            if (tf & 4) {
                reflect();
                if (hv == 0 && !(std::fmaf(nz, 0.0f, std::fmaf(nx, 0.0f, ny)) <= 0.0f)) {
                    arrow_stop_b181(h, ptr<Mat4>(m), rest, group);
                } else {
                    arrow_move_b181(h, ptr<Mat4>(m), rest);
                    const f32 vy = v[1], vx = v[0], vz = v[2];
                    v[3] = 0.0f, v[0] = 0.0f, v[2] = 0.0f;
                    v[1] = -std::sqrt(std::fmaf(vz, vz, std::fmaf(vx, vx, vy * vy)));
                    wr(a, 4) = word(a, 4) | 4u;
                    arrow_move_b181(h, ptr<Mat4>(m), 0.0f);
                }
            } else if (tf & 8) {
                v[1] = -f32(v[1]), v[2] = -f32(v[2]), v[3] = -f32(v[3]), v[0] = -f32(v[0]);
                wr(a, 0x38) = 0u;
                arrow_move_b181(h, ptr<Mat4>(m), rest);
            } else {
                reflect();
                arrow_move_b181(h, ptr<Mat4>(m), rest);
            }
        }
        if (!blocked) return;
        // the guard's move event and the push
        const s32 cl = own_obj ? obj_def_class2(ptr<u8>(own_obj)) : -1;
        hv_move_event2(ptr<u8>(hv), 0x12, own_obj, s8(*ptr<u8>(t + 0x50)), cl, -1, 0);
        combat_push_apply2(ptr<u8>(hv), vec_at(a + 0xc), ptr<be<u16>>(t + 0x68));
        return;
    }
    // the material's sound
    if (mfx) {
        const s32 idx = s8(*ptr<u8>(mfx + 0x2a));
        if (idx < s32(word(t, 0x30) & 0xfff)) {
            const u32 w30 = word(t, 0x30);
            const u32 list = w30 ? u32(s32(w30) >> 12) + (t + 0x30) : 0u;
            arrow_play_sound2(h, ptr<const char>(word(list, u32(idx) * 4)));
        }
    }
    const u32 in = word(a, 0x30);
    if (!hi) {
        // the level: the hit effect at the hit point (the arrow's rotation), the MFX effect
        Mat4 l = mat_at(in + 0x20);
        set_row(l, 3, P0);
        arrow_hit_effect_b181(h, &l, 0, -1, group);
        if (mfx)
            mfx_contact_effect2(1.0f, ptr<u8>(mfx), vec(P0), vec_at(m + 0x20), shape ? word(shape, 0x48) : 0u, nullptr, -1);
        if (word(mat + u32(g_00576838), 0) & 2u) {
            // water: slowed once, the under-water trail
            if (word(a, 4) & 2u) return;
            for (u32 i = 0; i < 4; ++i) fr(a, 0xc + i * 4) = fr(a, 0xc + i * 4) * 0.4f;
            wr(a, 4) = word(a, 4) | 2u;
            stop_effect(a, 0x34, true);
            const u32 name = self_rel(t + 0x20);   // (NB the PS3 reads the name at 0 when there is none)
            if (!name || *ptr<const char>(name) == 0) {
                wr(a, 0x34) = 0u;
                return;
            }
            const u32 ai = word(a, 0x30);
            const Vec4 p = vec_at(ai + 0x50), up = vec_at(ai + 0x20);
            engine::ObjClass* world = cls(0x58);
            orb::FxHandle2* fx = orb::fx_handle_alloc2(ptr<u8>(world->vt->slot_48(world)));
            if (fx) orb::fx_handle_construct_named_up2(fx, ptr<const char>(name), 1, p, up, nullptr, -3);
            wr(a, 0x34) = (fx && s32(u32(fx->flags)) >= 0) ? u32(fx->handle) : 0u;
            return;
        }
        stop_effect(a, 0x34, true);
        set_row(m, 3, P0);
    } else {
        if (!arrow_seen_add_b181(h, hi)) return;
        s32 joint = s16(hit._30);
        Mat4 l = mat_at(in + 0x20);
        const u32 model = word(hi, 0xfc);
        if (!(tf & 0x200) && joint != -1 && model) {
            if (word(hi, 0xec) & 0x80000u) {
                Vec4 best = vec(P), dir{};
                joint = s16(engine::model_bones_closest(ptr<engine::Model>(model), vec(P), u32(joint), 4, &best, &dir));
                P[0] = best.x, P[1] = best.y, P[2] = best.z, P[3] = best.w;
            }
            P[3] = 1.0f;
            auto* md = ptr<engine::Model>(model);
            if (u64(md->stamp) != u64(engine::g_xform_stamp)) engine::model_update(md, engine::g_xform_stamp);
            l = mat_at(word(model, 0x54) + u32(joint) * 64);
            Mat4 inv;
            render::mat4_inverse_affine(&inv, &l);
            if (mfx) {
                // the blood on the creature, in the joint's space (the first handle on its ring, live or not)
                const u32 head = word(hi, 0xf4);
                const u32 sh = (head && word(head, 0) != head) ? word(word(head, 0), 8) : 0u;
                const Vec4 ld = xform(-fr(m, 0x20), -fr(m, 0x24), -fr(m, 0x28), -fr(m, 0x2c), inv);
                const Vec4 lp = xform(P[0], P[1], P[2], P[3], inv);
                mfx_blood2(ptr<u8>(mfx), sh, s16(joint), ld, lp, 0);
            }
            // the arrow sticks in: its matrix relative to the joint, attached to it
            set_row(m, 3, P);
            Mat4 out;
            render::mat4_mul(&out, ptr<Mat4>(m), &inv);
            set_mat(word(a, 0x30) + 0x20, out);
            touch(word(a, 0x30));
            engine::instance_attach2(ptr<engine::Instance>(hi), ptr<engine::Instance>(word(a, 0x30)), joint);
        }
        if (mfx)
            mfx_contact_effect2(1.0f, ptr<u8>(mfx), vec(P), vec_at(m + 0x20), shape ? word(shape, 0x48) : 0u,
                                ptr<engine::Instance>(hi), joint);
        set_row(l, 3, P);
        arrow_hit_effect_b181(h, &l, hi, joint, s16(half_word(word(a, 0x30), 0xf2)));
        set_row(m, 3, P);
        bool told = hv == 0;
        if (hv) {
            const u32 c = word(hv, 0x30);
            const u32 moves = hv + 0xa8;
            if (!(word(c, 0x168) & 0x2000u)) {
                for (u32 n = word(moves, 0); n != moves; n = word(n, 0)) {
                    const u32 mv = word(n, 8);
                    if (word(mv, 0x50) != u32(::gowc::render::g_video.frame)) {
                        wr(mv, 0x50) = u32(::gowc::render::g_video.frame);
                        move_events2(ptr<u8>(mv));
                    }
                }
            }
            u32 safe = word(word(hv, 0x44), 0x5c) & 0x1000000u;
            for (u32 n = word(moves, 0); n != moves; n = word(n, 0)) safe |= word(word(n, 8), 0x2b0) & 0x1000000u;
            told = (safe || u32(g_00576758)) && !(tf & 0x10);
        }
        if (told) {
            // the hit message: {u16 0x3fc, s32 damage, 0, 0, the shooter}
            struct {
                be<u16> type;
                u8 _02[2];
                be<s32> damage;
                be<u32> a, b;
                be<u32> owner;
            } msg{};
            msg.type = 0x3fc;
            msg.damage = s32(f32(fr(t, 0x48)));
            msg.a = 0;
            msg.b = 0;
            msg.owner = word(a, 0x38);
            engine::message_post2(cls(0x4c), ptr<void>(root), &msg);
        } else {
            if (own_obj) {
                u8* so = screen_obj2();
                const bool mine = (so && word(addr_of(screen_obj2()), 4) == own_obj) || (word(own_obj, 0x16c) & 0x200000u);
                if (mine && u32(g_00577968)) player_hits_add2(1.0f, u32(g_00577968), ptr<u8>(root));
            }
            const u32 hv2 = word(creature, 0x1c0);
            const u32 cf = word(word(hv2, 0x30), 0x168);
            f32 push[4] = {0.0f, 0.0f, 0.0f, 0.0f};
            if (cf & 3u) {
                Vec4 o;
                combat_push2(&o, ptr<u8>(hv2), vec_at(a + 0xc), ptr<be<u16>>(t + 0x5c));
                push[0] = o.x, push[1] = o.y, push[2] = o.z, push[3] = o.w;
            } else if (cf & 0x104cu) {
                Vec4 o;
                combat_push2(&o, ptr<u8>(hv2), vec_at(a + 0xc), ptr<be<u16>>(t + 0x62));
                push[0] = o.x, push[1] = o.y, push[2] = o.z, push[3] = o.w;
            }
            arrow_concuss_b181(h);
            const f32 stun = fr(t, 0x4c);
            if (!(stun > 0.0f)) {
                const f32 dmg = fr(t, 0x48);
                const s32 mv = s8(*ptr<u8>(t + 0x50));
                const s32 cl = own_obj ? obj_def_class2(ptr<u8>(own_obj)) : -1;
                const f32 dealt = hv_take_hit2(dmg, ptr<u8>(hv2), hv2, own_obj, mv, cl, 0, vec(push), word(a, 0x40), 2);
                const u32 di = u32(s64(dealt));
                const u32 hp = u32(s64(f32(fr(creature, 0x170))));
                script_event_post2(0x40f, di, hp, 0, word(creature, 4));
                if (own && (word(own, 0xec) & 1u))
                    script_event_post2(0x3fc, di, u32(s64(f32(fr(creature, 0x170)))), 0, word(creature, 4));
            } else if (word(word(creature, 4), 0xec) & 0x880000u) {
                // (NB the PS3 reads the shooter's +4 at 4 when it has none)
                creature_stun2(stun, ptr<u8>(creature), own_obj ? ptr<u8>(word(own_obj, 4)) : nullptr, 0, 0);
            }
            const u32 mfx2 = self_rel(t + 0x58);
            if (mfx2) {
                const u32 cin = word(creature, 4);
                const f32 nn[4] = {-nx, -ny, -nz, -nw};
                mfx_contact_effect2(1.0f, ptr<u8>(mfx2), vec(P), vec(nn), word(level_of(cin), 0x88), ptr<engine::Instance>(cin),
                                    joint);
            }
        }
        if (tf & 0x200) return;
        stop_effect(a, 0x34, true);
    }
    wr(a, 4) = word(a, 4) | 1u;
    wr(a, 0x58) = 0u;
}

// @gow2 000c25e8  (table 0x511e70 slot 3; GOW1 arrow_update 0xae594) a stuck arrow fades over its stuck time
// (template +4; no fade with a concussion record) and then goes (its concussion first); a flying one ends after its
// life span (+0, the concussion first with template flag 0x40; the trail stopped), falls (half gravity under water),
// turns towards a live target (homing +0x10: its object's lead point, or its instance's place, plus the aim offset),
// moves and tests the segment it moved along (in the first 0.1 s also backwards), and drags its trail along. A
// target under the blades' 0x200000 while the hero has 0x20000 gets the shooter's handle at its hit volume's +0x48,
// the shooter's slot 32 point at +0x20 and -1 at +0x5c.
void arrow_update_b181(orb::GameHandle* g) {
    u8* h = reinterpret_cast<u8*>(g);
    const u32 a = addr_of(h);
    const u32 in = word(a, 0x30);
    if (!in) return;
    const f32 dt = engine::obj_time_rate2(ptr<engine::ObjHdr>(in), 0);
    fr(a, 0x58) = dt + fr(a, 0x58);
    const f32 now = fr(a, 0x58);
    if (word(a, 4) & 1u) {
        u32 t = word(a, 0x2c);
        f32 tm = now;
        if (const u32 part = model_part(in)) {
            if (!self_rel(t + 0x44)) {
                const f32 stuck = fr(t, 4);
                f32 al = (stuck - now) / stuck;
                if (!(al > 0.0f)) al = 0.0f;
                else if (!(al < 1.0f)) al = 1.0f;
                c13_part_set_alpha2(ptr<engine::C13Part>(part), al);
                t = word(a, 0x2c);
                tm = fr(a, 0x58);
            }
        }
        if (tm > fr(t, 4)) {
            arrow_concuss_b181(h);
            wr(a, 4) = word(a, 4) | 0x80000000u;
        }
        return;
    }
    {
        const u32 t = word(a, 0x2c);
        if (now > fr(t, 0)) {
            if (half_word(t, 0x6e) & 0x40) arrow_concuss_b181(h);
            wr(a, 4) = word(a, 4) | 0x80000000u;
            stop_effect(a, 0x34, true);
            return;
        }
    }
    Mat4 m = mat_at(in + 0x20);
    const f32 ox = m.m[12], oy = m.m[13], oz = m.m[14], ow = m.m[15];
    const f32 g2 = (word(a, 4) & 2u) ? fr(a, 0x5c) * -0.5f : -fr(a, 0x5c);
    const f32 zdt = dt * 0.0f;
    be<f32>* v = ptr<be<f32>>(a + 0xc);
    v[1] = std::fmaf(g2, dt, f32(v[1]));
    v[3] = zdt + f32(v[3]);
    v[0] = zdt + f32(v[0]);
    v[2] = zdt + f32(v[2]);
    const u32 tg = word(a, 0x3c);
    if (word(hentry(tg), 0) == tg && word(hentry(tg), 4) != 0) {
        u32 tin = word(hentry(tg), 4);
        const u32 tobj = hobject(tg);
        if (tobj && (word(tobj, 0x16c) & 0x200000u) && (u32(g_00577658) & 0x20000u)) {
            const u32 thv = word(tobj, 0x1c0);
            const u32 ow2 = word(a, 0x38);
            wr(thv, 0x48) = ow2;
            if (const u32 oo = hobject(ow2)) {
                alignas(16) Vec4 pt;   // slot 32: the aim point (the vector's address goes first)
                void* const* vt = reinterpret_cast<bep<void* const>*>(ptr<u8>(oo))->get();
                reinterpret_cast<void (*)(Vec4*, void*, u32)>(vt[32])(&pt, ptr<u8>(oo), 0u);
                fr(thv, 0x20) = pt.x, fr(thv, 0x24) = pt.y, fr(thv, 0x28) = pt.z, fr(thv, 0x2c) = pt.w;
                fr(thv, 0x5c) = -1.0f;
            }
        }
        const u32 t = word(a, 0x2c);
        if (fr(t, 0x10) > 0.0f) {
            f32 tx, ty, tz, tw;
            if (tobj) {
                tin = word(tobj, 4);
                const u32 tw0 = node_world(tin);
                const Vec4 lp = vec_at(tw0 + 0x30);
                Vec4 r;
                aim_lead_point_b177(&r, Vec4{ox, oy, oz, ow}, vec_at(a + 0xc), fr(t, 8) * 16.0f, lp, vec_at(tobj + 0xe0),
                                    fr(t, 0xc));
                tx = r.x, ty = r.y, tz = r.z, tw = r.w;
            } else {
                const u32 tw0 = node_world(tin);
                tx = fr(tw0, 0x30), ty = fr(tw0, 0x34), tz = fr(tw0, 0x38), tw = fr(tw0, 0x3c);
            }
            const f32 vx = v[0], vy = v[1], vz = v[2];
            const f32 ex = (tx + fr(a, 0x1c)) - ox, ey = (ty + fr(a, 0x20)) - oy, ez = (tz + fr(a, 0x24)) - oz;
            const f32 vl = std::sqrt(std::fmaf(vz, vz, std::fmaf(vx, vx, vy * vy)));
            f32 dx = vx, dy = vy, dz = vz;
            if (vl != 0.0f) {
                const f32 inv = 1.0f / vl;
                dz = inv * vz, dx = inv * vx, dy = inv * vy;
            }
            const f32 el = std::sqrt(std::fmaf(ez, ez, std::fmaf(ex, ex, ey * ey)));
            f32 ux, uy, uz, uw;
            if (!(el > 0.0001f)) {
                ux = m.m[8], uy = m.m[9], uz = m.m[10], uw = m.m[11];
            } else {
                ux = ex / el, uz = ez / el, uw = ((tw + fr(a, 0x28)) - ow) / el, uy = ey / el;
            }
            const f32 sp = fr(t, 8);
            f32 k = std::fmaf(dz, uz, std::fmaf(dx, ux, dy * uy)) + el / sp;
            if (k < 0.0f) k = 0.0f;
            k = dt * (k * sp * fr(t, 0x10));
            v[3] = std::fmaf(k, uw, f32(v[3]));
            v[0] = std::fmaf(k, ux, f32(v[0]));
            v[1] = std::fmaf(k, uy, f32(v[1]));
            v[2] = std::fmaf(k, uz, f32(v[2]));
            // back to the arrow's speed
            f32 nx = v[0], ny = v[1], nz = v[2];
            const f32 nwv = v[3];
            const f32 l = std::sqrt(std::fmaf(nz, nz, std::fmaf(nx, nx, ny * ny)));
            if (l != 0.0f) {
                const f32 inv = 1.0f / l;
                nz *= inv, nx *= inv, ny *= inv;
            }
            const f32 s = fr(word(a, 0x2c), 8);
            v[3] = s * nwv, v[0] = nx * s, v[1] = s * ny, v[2] = s * nz;
        }
    }
    arrow_move_b181(h, &m, 1.0f);
    CollQuery2& q = coll_query2();
    u32 mask = 0x49030040u;
    {
        const u32 ow2 = word(a, 0x38);
        if (const u32 oo = hobject(ow2)) mask = word(oo, 0x278) | 0x49030040u;
    }
    const Vec4 from{ox, oy, oz, ow};
    const Vec4 to{m.m[12], m.m[13], m.m[14], m.m[15]};
    q.mask = mask;
    q._20 = addr_of(&m);
    q._00 = ((word(a, 4) & 4u) ? 0u : 0x1880007u) + 0xfe14e008u;
    q.report = arrow_hit_report2;
    q.flags = 2;
    q._10[2] = 0;
    q.data = a;
    q._10[0] = 0;
    q._10[1] = 0;
    if (level_hit_segment2(u32(g_006b9ce8), from, to)) arrow_hit_b181(h);
    else if (fr(a, 0x58) < 0.1f && level_hit_segment2(u32(g_006b9ce8), to, from)) arrow_hit_b181(h);
    const u32 ai = word(a, 0x30);
    // (the instance's +0xb0 record's +0xb0 word set: the arrow stays put)
    if (word(word(ai, 0xb0), 0xb0) != 0) return;
    const u32 tr = word(a, 0x34);
    if (word(hentry(tr), 0) == tr) {
        if (const u32 e = word(hentry(tr), 8)) {
            if (const u32 ti = word(e, 0x10)) {
                set_mat(ti + 0x20, m);
                touch(ti);
                orb::fx_handle_set_velocity2(ptr<orb::FxHandle2>(e), vec_at(a + 0xc));
            }
        }
    }
    set_mat(word(a, 0x30) + 0x20, m);
    touch(word(a, 0x30));
}

}  // namespace gowc::game
