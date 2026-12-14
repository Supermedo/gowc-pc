// SuperMedo God of War Collection PC - decompiled GOW1: a contact between two creatures' collision shapes (the "CombatFile" unit 0xca234-0xd906c, layout in foe/combat_ctl.h).
//
// The combat controller makes every creature's shapes report their contacts to combat_collision_report
// (0xd2d00, the g_coll_query callback). Each contact is handed to combat_contact twice, once per side: the
// side whose material was hit is the victim, the other the attacker. When the attacker's playing move has a
// hit event (CombatHitEvent) for the attacker's shape kind that has not hit this victim yet, the victim takes
// it: blocked (the victim's controller plays a block, the attacker reacts with link kind 0x16) or dealt
// (combat_deal_hit: contact effects and blood, the damage on the victim's actor, messages and the script
// event 0x40f) followed by the victim's reaction (combat_react) and the attacker's follow-up (link kind 0x11).
// Two other pairings go elsewhere: instance flag 0x100000 (a kind-2 handle owner, breakable.cpp's 0x4f6bc)
// and 0x400000 (chest.cpp's 0x6c694).
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "gow1/foe/combat_ctl.h"
#include "gow1/engine/collision.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/model.h"
#include "gow1/game/actor.h"
#include "gow1/game/player.h"
#include "gow1/game/script_entities.h"
#include "gow1/orb/effect_handle.h"
#include "gow1/render/video.h"
#include "gow1/render/view.h"
#include "gow1/vfs/tweak_template.h"
#include "gow1/harness/harness_gow1.h"

namespace gowc::engine { struct BreakRecord; u32 breakable_attacked(BreakRecord* r, u8* attacker, s32 kind); struct Chest; u32 chest_attacked(Chest* c, u8* attacker, s32 kind); }   // 0x4f6bc breakable.cpp
extern "C" {
extern gowc::bep<void> g_0053a6b4;                       // the object handle table
extern gowc::be<gowc::u32> g_player_obj;                 // the player object (player.cpp)
extern gowc::be<gowc::u32> g_hero_cam;                   // the hero camera (hero_camera.cpp)
extern gowc::be<gowc::u32> g_00539c40;                   // the material's flags word offset (bit 0: can be hit)
extern gowc::be<gowc::u32> g_00539c4c;                   // the material's shape kind word offset
extern gowc::be<gowc::u32> g_00539c60;                   // the material's "SheetFX" offset (actor.cpp)
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053b180;   // the MFX template (game_templates.cpp)

// not decompiled yet (units)
}

namespace gowc::game {
void camera_shake_start(u8* camera, s32 ref);   // 0x510e4 force_feedback.cpp
void blood_spurt_start(u32 handle, s16 joint, engine::Vec4 dir, engine::Vec4 pos);   // 0xc0544 blood_spots_b.cpp
}

namespace gowc::foe {

using engine::Actor;
using engine::CollHit;
using engine::Instance;
using engine::Mat4;
using engine::ObjClass;
using engine::ObjHdr;
using engine::ObjLink;
using engine::Vec4;
using engine::vcall;

namespace {

template <class T>
T& fld(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }

u32 inst_flags(Instance* in) { return fld<be<u32>>(in, 0xec); }

// the object a handle's table entry holds when the entry is still that handle's (no kind test: the callers
// test the kind themselves; handle 0 reads entry 0 like any other)
u8* handle_entry_obj(u32 h, bool* live) {
    u8* e = ptr<u8>(addr_of(g_0053a6b4.get()) + 8 + (h & 0x1ff) * 12);
    *live = u32(fld<be<u32>>(e, 0)) == h;
    return *live ? ptr<u8>(u32(fld<be<u32>>(e, 8))) : nullptr;
}
u8* handle_obj(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    bool live;
    return handle_entry_obj(h, &live);
}

// the first handle of kind `kind` (top three bits) in the instance's handle list (+0xf4), 0 without one
u32 first_handle(Instance* in, u32 kind) {
    auto* head = ptr<ObjLink>(u32(fld<be<u32>>(in, 0xf4)));
    if (!head) return 0;
    for (ObjLink* l = head->next.get(); l != head; l = l->next.get()) {
        const u32 v = fld<be<u32>>(l, 8);
        if ((v & 0xe0000000u) == kind) return v;
    }
    return 0;
}

Vec4 vec(f32 x, f32 y, f32 z, f32 w) {
    Vec4 v;
    v.x = x;
    v.y = y;
    v.z = z;
    v.w = w;
    return v;
}

f32 half(u16 h) {
    const u32 bits = (u32(h & 0x8000) << 16) | (u32(h & 0x7fff) << 13);
    return std::bit_cast<f32>(bits) / std::bit_cast<f32>(0x07800000u);
}

// v times the matrix (rows), summed y, x, z, w as the PS3 does
Vec4 row_times(const Vec4& v, const Mat4& m) {
    Vec4 r;
    for (int c = 0; c < 4; ++c) {
        f32 acc = f32(v.y) * f32(m.m[4 + c]);
        acc = std::fmaf(f32(v.x), f32(m.m[c]), acc);
        acc = std::fmaf(f32(v.z), f32(m.m[8 + c]), acc);
        acc = std::fmaf(f32(v.w), f32(m.m[12 + c]), acc);
        (&r.x)[c] = acc;
    }
    return r;
}

// a controller's listener mode (its creature's +0x19c, slot 3) and its creature's +0x164 as an integer
s32 ctl_mode(Actor* a) { return s16(vcall<u32>(a->listener.get(), 3)); }
s32 ctl_health(Actor* a) { return s32(f32(a->_164)); }

void play_link(CombatCtl* c, const CombatLink* l, u8 tail) {
    c->queue_tail = tail;
    c->queue_head = 0xff;
    combat_queue_link(c, l, 0.0f);
    combat_play_queued(c);
}

void push_set(ObjClass* set) {
    ObjClass* c = engine::obj_class_of(reinterpret_cast<ObjHdr*>(reinterpret_cast<u8*>(set) + 4));
    c->vt->slot_40(c, reinterpret_cast<ObjHdr*>(reinterpret_cast<u8*>(set) + 4));
}
void pop_set() {
    ObjClass* world = engine::world_class();
    world->vt->slot_44(world);
}

}  // namespace

// @gow1 000c9d78  the playing move's hit event for the attacker's shape kind whose window holds the move's
// point (0..1), only on the target when it says so (flag 1), and not yet in the controller's hit records for
// this victim. Null when the records are full (more than 31) or no move plays
const CombatHitEvent* combat_hit_event(CombatCtl* c, u32 victim, s32 kind) {
    const s32 n = c->slot;
    if (n > 31) return nullptr;
    if (!c->playing) return nullptr;
    u8* ev = c->eval.get();
    f32 len = 0.0f;
    if (u8* clip = ptr<u8>(u32(fld<be<u32>>(ev, 0x3c)))) len = fld<be<f32>>(clip, 0x1c);
    f32 frac = f32(fld<be<f32>>(ev, 0xc)) / len;
    if (frac <= 0.0f)   // NaN: 1 (ble is false for NaN)
        frac = 0.0f;
    else if (!(frac < 1.0f))
        frac = 1.0f;
    u8* move = c->move.get();
    const u32 count = fld<u8>(move, 0x15);
    u8* entry = move + u16(fld<be<u16>>(move, 8));
    for (u32 i = 0; i < count; ++i, entry += 4) {
        auto* e = reinterpret_cast<const CombatHitEvent*>(entry + u16(fld<be<u16>>(entry, 0)));
        if (e->kind != kind) continue;
        if (!(f32(u16(e->start)) / 65535.0f <= frac)) continue;
        if (!(f32(u16(e->end)) / 65535.0f >= frac)) continue;
        if ((e->flags & 1) && u32(c->target) != victim) continue;
        bool done = false;
        for (s32 k = 0; k < n; ++k) {
            if (u32(fld<be<u32>>(c, 0xac + k * 8)) == victim && u32(fld<be<u32>>(c, 0xb0 + k * 8)) == addr_of(e)) {
                done = true;
                break;
            }
        }
        if (!done) return e;
    }
    return nullptr;
}

// @gow1 000c9f10  the hit event e hit `victim` in this move (a new hit record)
void combat_note_hit(CombatCtl* c, u32 victim, const CombatHitEvent* e) {
    const s32 i = c->slot;
    fld<be<u32>>(c, 0xb0 + i * 8) = addr_of(e);
    fld<be<u32>>(c, 0xac + i * 8) = victim;
    c->slot = s8(c->slot + 1);
}

// @gow1 000c9f68  one more of the controller's hits blocked, in this frame
void combat_count_blocked(CombatCtl* c) {
    ++c->_9e;
    c->_a8 = render::g_video.frame;
}

// @gow1 000c9f84  one more hit given, in this frame
void combat_count_hit(CombatCtl* c) {
    ++c->_9d;
    c->_a4 = render::g_video.frame;
}

// @gow1 000c9fa0  one more kill, in this frame
void combat_count_kill(CombatCtl* c) {
    ++c->_9c;
    c->_a0 = render::g_video.frame;
}

// @gow1 000c9fbc  the damage scale of the controller's creature (its listener's slot 2)
f32 combat_damage_scale(CombatCtl* c) { return vcall<f32>(c->creature->listener.get(), 2); }

// @gow1 000cf2d8  a push in the frame of the line between the two (its horizontal direction n, the side
// s = n x up): s * push.x + up * push.y + n * push.z (push = three half-floats scaled by the combat file's
// +0x38..+0x40; w = line.w * push.z). The line's y is not used
Vec4* combat_push(Vec4* out, CombatCtl* c, Vec4 line, const be<u16>* push) {
    const f32 x = line.x, z = line.z, w = line.w;
    f32 len = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, 0.0f)));
    f32 nx = x, ny = 0.0f, nz = z, ny0 = 0.0f;   // ny0: ny * 0 as the PS3 keeps it
    if (len != 0.0f) {
        const f32 inv = 1.0f / len;
        ny = inv * 0.0f;
        nz = z * inv;
        nx = x * inv;
        ny0 = ny * 0.0f;
    }
    const f32 nx0 = nx * 0.0f;
    f32 sx = ny0 - nz;
    f32 sz = nx - ny0;
    f32 sy = std::fmaf(nz, 0.0f, -nx0);
    len = std::sqrt(std::fmaf(sz, sz, std::fmaf(sx, sx, sy * sy)));
    if (len != 0.0f) {
        const f32 inv = 1.0f / len;
        sz = sz * inv;
        sx = sx * inv;
        sy = sy * inv;
    }
    u8* scale = c->combat_file.get() + 0x38;
    const f32 pz = half(push[2]) * f32(fld<be<f32>>(scale, 8));
    const f32 px = half(push[0]) * f32(fld<be<f32>>(scale, 0));
    const f32 py = half(push[1]) * f32(fld<be<f32>>(scale, 4));
    const f32 py0 = py * 0.0f;
    out->y = std::fmaf(sy, px, std::fmaf(pz, ny, py));
    out->w = std::fmaf(px, 0.0f, std::fmaf(w, pz, py0));
    out->x = std::fmaf(sx, px, std::fmaf(nx, pz, py0));
    out->z = std::fmaf(sz, px, std::fmaf(pz, nz, py0));
    return out;
}

// @gow1 000cf464  push the controller's creature (slot 9) by combat_push divided by its mass (slot 22) * 16;
// _2c = _30 = 1, _34 = 0
void combat_push_apply(CombatCtl* c, Vec4 line, const be<u16>* push) {
    Vec4 v;
    combat_push(&v, c, line, push);
    Actor* cr = c->creature.get();
    const f32 mass = vcall<f32>(cr, 22);
    vcall<void>(cr, 9, vec(f32(v.x) / mass * 16.0f, f32(v.y) / mass * 16.0f, f32(v.z) / mass * 16.0f, 0.0f));
    c->_34 = 0.0f;
    c->_2c = 1.0f;
    c->_30 = 1.0f;
}

// @gow1 000a6d8c  the MFX entry's camera shake (+0x1e, -1: none) on the hero camera
void mfx_camera_shake(u8* entry) {
    const s16 shake = fld<be<s16>>(entry, 0x1e);
    if (shake > -1) game::camera_shake_start(ptr<u8>(u32(g_hero_cam)), shake);
}

// @gow1 000a6f2c  the MFX entry's contact effect (+0x24, a hash found with `set` pushed) at pos facing up,
// following `parent`'s joint, its emitters' rate scaled; and its camera shake
void mfx_contact_effect(f32 rate, u8* entry, Vec4 pos, Vec4 up, ObjClass* set, Instance* parent, s32 joint) {
    if (!fld<be<u32>>(entry, 0x24)) return;
    push_set(set);
    mfx_camera_shake(entry);
    if (void* fx = engine::find_hashed(fld<be<u32>>(entry, 0x24))) {
        orb::AnimEffectHandle* h = orb::anim_effect_handle_alloc();
        orb::anim_effect_construct_def_up(h, fx, pos, up, parent, joint);
        orb::effect_set_rate(h, rate);
    }
    pop_set();
}

// @gow1 000a6cf0  the MFX entry's blood (flag 2): a blood spot on the handle's joint (normal and point in the
// joint's frame)
void mfx_blood(u8* entry, u32 handle, s16 joint, Vec4 normal, Vec4 at) {
    if (u32(fld<be<u32>>(entry, 0x18)) & 2) game::blood_spurt_start(handle, joint, normal, at);
}

// @gow1 000cde0c  the attacker's hit event e lands on the victim; returns the reaction flags for combat_react
// (2 the victim reacts, 3 it died, 6 its actor's damage call asked for more). In order: a 0x3f1 message (the
// victim's shape kind and the attacker's handle) to the victim; contact effects (flag 2): e's own MFX entry
// at the contact (+0x16) and the victim material's entry at the closest point of its bones (rate 1 on the
// attacker's target, else 1/8) with blood on the target; the player's hit count; event 24's 0x414 message
// (arg_b * 1000) to both; the damage (e->damage * the attacker's scale) added to the victim controller's _64
// and given to the victim's actor (slot 8) unless both are team-flagged (instance flags & 3); script event
// 0x40f (damage, the victim's +0x164). A player-team victim hit by a foe-team attacker with flag 8 takes nothing
u32 combat_deal_hit(s32 kind, Instance* attacker, CombatCtl* actl, u16 attacker_joint, Instance* victim,
                    Actor* vactor, CombatCtl* vctl, u32 material, u16 victim_joint, CollHit* hit,
                    const CombatHitEvent* e) {
    (void)attacker_joint;
    if ((inst_flags(victim) & 1) && (inst_flags(attacker) & 2) && (e->flags & 8)) return 0;

    engine::InstanceEvent m1{};
    m1.type = 0x3f1;
    m1.a = u32(kind);
    m1.b = 0;
    m1.c = 0;
    m1.d = first_handle(attacker, 0);
    ObjClass* sys = g_006cffd0[21].get();
    engine::message_post(sys, victim, &m1);

    if (hit && (e->flags & 2)) {
        if (const s16 fx = e->fx; fx != 0) {
            u8* entry = reinterpret_cast<u8*>(vfs::template_instance(g_0053b180.get(), u16(fx), true));
            const Vec4 n = hit->normal;
            const Vec4 pos = hit->point;
            ObjClass* c1 = g_006cffd0[1].get();
            u8* lvl = static_cast<u8*>(c1->vt->slot_50(c1, reinterpret_cast<ObjHdr*>(victim)));
            // the joint goes as an unsigned 16-bit value here (-1 arrives as 65535), unlike the calls below
            mfx_contact_effect(1.0f, entry, pos, vec(-f32(n.x), -f32(n.y), -f32(n.z), -f32(n.w)),
                               ptr<ObjClass>(u32(fld<be<u32>>(lvl, 0x88))), victim, s32(u32(victim_joint)));
        }
        if (material) {
            const s32 ref = *ptr<be<s32>>(material + u32(g_00539c60));
            u8* entry = reinterpret_cast<u8*>(vfs::template_instance(g_0053b180.get(), u16(ref), true));
            Vec4 pt = hit->point;
            const bool on_target = handle_obj(actl->target) == reinterpret_cast<u8*>(vactor);
            const f32 rate = on_target ? 1.0f : 0.125f;
            auto* set = ptr<ObjClass>(u32(hit->group));
            if (!victim || s16(victim_joint) == -1) {
                mfx_contact_effect(rate, entry, pt, hit->normal, set, victim, s16(victim_joint));
            } else if (engine::Model* model = victim->model.get()) {
                Vec4 dir;
                const s16 j = s16(engine::model_bones_closest(model, pt, u32(s32(s16(victim_joint))), 4, &pt, &dir));
                Mat4 jm, inv;
                engine::instance_joint_matrix(victim, j, &jm);
                render::mat4_inverse_affine(&inv, &jm);
                pt.w = 1.0f;
                const Vec4 n = vec(-f32(hit->normal.x), -f32(hit->normal.y), -f32(hit->normal.z), -f32(hit->normal.w));
                mfx_contact_effect(rate, entry, pt, n, set, victim, j);
                if (on_target) {
                    u32 h = 0;
                    auto* head = ptr<ObjLink>(u32(fld<be<u32>>(victim, 0xf4)));
                    if (head && head->next.get() != head) h = fld<be<u32>>(head->next.get(), 8);
                    mfx_blood(entry, h, j, row_times(n, inv), row_times(pt, inv));
                }
            }
        }
    }

    if (s32(u32(actl->creature->state)) < 0 && e->damage > 0 && (inst_flags(victim) & 2))
        player_hit_count(ptr<void>(u32(g_player_obj)));
    if (const CombatEvent* ev = actl->event.get()) {
        engine::InstanceEvent m2{};
        m2.type = 0x414;
        m2.a = u32(s64(half(ev->arg_b) * 1000.0f));
        m2.b = 0;
        m2.c = 0;
        m2.d = 0;
        engine::message_post(sys, attacker, &m2);
        engine::message_post(sys, victim, &m2);
    }

    // port debug aid: GOWC_PLAYER_DMG=n / harness var "player_dmg" (percent) multiplies the damage of the player's hits
    const f32 player_dmg = f32(gowc::harness::g_var_player_dmg.get()) * 0.01f;
    const f32 dmg = f32(e->damage) * combat_damage_scale(actl) *
                    (s32(u32(actl->creature->state)) < 0 ? player_dmg : 1.0f);
    const f32 total = f32(vctl->_64) + dmg;
    vctl->_64 = total;
    u32 r = 2;
    if (vctl->playing) {
        const u16 af = fld<be<u16>>(actl->move.get(), 0xe);
        const s16 limit = fld<be<s16>>(vctl->move.get(), 0x10);
        if (!(af & 2) && !(af & 4) && (total <= f32(limit) || limit == -1)) r = 0;
    }
    combat_count_hit(actl);
    if ((inst_flags(attacker) & inst_flags(victim) & 3) == 0 || (u32(vctl->flags) & 0x2000) || (e->flags & 8)) {
        const f32 hp = vactor->_164;
        if (hp > 0.0f && dmg >= hp) {
            r |= 3;
            combat_count_kill(actl);
        }
        if (vcall<s32>(vactor, 8, dmg)) r |= 6;
    }
    game::script_event_post(0x40f, u32(s64(dmg)), u32(s64(f32(vactor->_164))), 0, victim);
    return r;
}

// @gow1 000d1d58  the victim's reaction to a hit (flags from combat_deal_hit): a link of kind 0xe (it died,
// e's death reaction), 0x15 (flag 4) or 0xd, played at once; then the push for its state (on the ground
// push_ground, in the air push_air)
void combat_react(CombatCtl* c, u32 flags, s32 a, s32 b, s32 y, const CombatHitEvent* e, Vec4 line) {
    const CombatLink* l;
    if (flags & 1)
        l = combat_pick_link(c, 0xe, e->death_reaction, a, b, y, -1);
    else if (flags & 4)
        l = combat_pick_link(c, 0x15, e->reaction, a, b, y, -1);
    else
        l = combat_pick_link(c, 0xd, e->reaction, a, b, y, -1);
    if (l) play_link(c, l, 0);
    const u32 st = c->creature->state;
    if (st & 3)
        combat_push_apply(c, line, e->push_ground);
    else if (st & 0x4c)
        combat_push_apply(c, line, e->push_air);
}

// @gow1 000d2004  the controller's block handler (+0x38, slot 0) takes the hit (attacker, the attacker's move
// id, x): its queued move plays. Not without a handler or while flag 0x40 holds
s32 combat_try_block(CombatCtl* c, Instance* attacker, u16 move_id, u16 x) {
    u8* h = c->move_slot.get();
    if (!h || (u32(c->flags) & 0x40)) return 0;
    if (!vcall<s32>(h, 0, attacker, u32(move_id), u32(x))) return 0;
    combat_play_queued(c);
    return 1;
}


// port debug aid (GOWC_HITLOG): the creature contacts that deal a hit
static void hit_log(Instance* v, Instance* a, s32 kind, s32 dmg) {
    static const bool on = std::getenv("GOWC_HITLOG") != nullptr;
    static u32 n = 0;
    if (!on || n > 6000) return;
    ++n;
    std::fprintf(stderr, "hitlog f%u v %08x(%x) a %08x(%x) kind %d dmg %d\n", u32(render::g_video.frame),
                 addr_of(v), v ? inst_flags(v) : 0, addr_of(a), a ? inst_flags(a) : 0, kind, dmg);
}

// @gow1 000d20b4  one side of a contact: `victim`'s material was touched by `attacker`'s shape of `kind` (an
// instance flagged 0x300 stands for its owner, +0x18). 1 when the attacker's follow-up after a dealt hit was
// asked for (whether or not one was found), else 0
s32 combat_contact(Instance* victim, u32 material, u16 joint, Instance* attacker, s32 kind, u16 attacker_joint,
                   CollHit* hit) {
    const s32 mkind = *ptr<be<s32>>(material + u32(g_00539c4c));
    if (inst_flags(victim) & 0x300) victim = fld<bep<Instance>>(victim, 0x18).get();
    if (inst_flags(attacker) & 0x300) attacker = fld<bep<Instance>>(attacker, 0x18).get();
    if (victim == attacker) return 0;
    const u32 vf = inst_flags(victim);
    if ((vf & 0x100000) && (inst_flags(attacker) & 3)) {
        const u32 h = first_handle(victim, 0x40000000);
        if ((h & 0xe0000000u) != 0x40000000u) return 0;
        bool live;
        u8* owner = handle_entry_obj(h, &live);
        if (!live || !owner) return 0;
        engine::breakable_attacked(reinterpret_cast<engine::BreakRecord*>(owner), static_cast<u8*>(handle_obj(first_handle(attacker, 0))), kind);
        return 0;
    }
    if ((vf & 0x400000) && (inst_flags(attacker) & 3)) {
        u8* obj = handle_obj(first_handle(victim, 0));
        if (!obj) return 0;
        engine::chest_attacked(reinterpret_cast<engine::Chest*>(obj), static_cast<u8*>(handle_obj(first_handle(attacker, 0))), kind);
        return 0;
    }
    if (!(vf & 3) || !(inst_flags(attacker) & 3)) return 0;

    const u32 vh = first_handle(victim, 0);
    auto* vactor = reinterpret_cast<Actor*>(handle_obj(vh));
    auto* aactor = reinterpret_cast<Actor*>(handle_obj(first_handle(attacker, 0)));
    CombatCtl* actl = vcall<CombatCtl*>(aactor, 12);
    {   // TEMP s79: any contact of the main Hydra head (listener 250)
        static const bool lg = std::getenv("GOWC_HITLOG") != nullptr;
        static u32 n79 = 0;
        auto lid = [](Actor* a) { return a && a->listener ? s32(s16(vcall<u32>(a->listener.get(), 3))) : -1; };
        if (lg && n79 < 400 && (lid(vactor) == 250 || lid(aactor) == 250)) {
            ++n79;
            std::fprintf(stderr, "s79main f%u vlid %d alid %d kind %d mkind %d aplaying %d amove %d\n", u32(render::g_video.frame),
                         lid(vactor), lid(aactor), kind, mkind, actl->playing ? 1 : 0, s32(actl->move_id));
        }
    }
    if (!actl->playing) return 0;
    CombatCtl* vctl = vcall<CombatCtl*>(vactor, 12);
    if (vctl->playing && vctl->stamp != render::g_video.frame) {
        vctl->stamp = render::g_video.frame;
        combat_events_update(vctl);
    }
    {   // TEMP s67: the grab's (Kratos move 200) contacts
        static const bool lg = std::getenv("GOWC_HITLOG") != nullptr;
        if (lg && (s32(actl->move_id) == 200 || s32(actl->move_id) == 800) && s32(u32(aactor->state)) < 0)
            std::fprintf(stderr, "s67grab f%u m%d vh %x target %x kind %d mkind %d vflags %x base %x vmove %d var0 %d e %d slot %d mat %d\n",
                         u32(render::g_video.frame), s32(actl->move_id), vh, u32(actl->target), kind, mkind, u32(vctl->flags), u32(fld<be<u32>>(vctl->combat_file.get(), 0x30)), s32(vctl->move_id),
                         s32(game::game_var0()), combat_hit_event(actl, vh, kind) ? 1 : 0, s32(actl->slot),
                         s32(*ptr<be<u32>>(material + u32(g_00539c40)) & 1));
        static const bool s77tgt = std::getenv("GOWC_S77_TGT") != nullptr;   // TEMP s77 debug aid: 800 takes
        if (s77tgt && s32(actl->move_id) == 800 && u32(actl->target) == 0 && s32(u32(aactor->state)) < 0)   // the
            actl->target = vh;                                                // touched creature as its target
        static bool s77once = false;   // TEMP s77: move 800's hit records, once
        if (lg && !s77once && s32(actl->move_id) == 800 && s32(u32(aactor->state)) < 0) {
            s77once = true;
            u8* mv = actl->move.get();
            u8* en = mv + u16(fld<be<u16>>(mv, 8));
            for (u32 i = 0; i < fld<u8>(mv, 0x15); ++i, en += 4) {
                auto* he = reinterpret_cast<const CombatHitEvent*>(en + u16(fld<be<u16>>(en, 0)));
                std::fprintf(stderr, "s77hit move 800 i %u kind %d win %u..%u flags %x dmg %d react %d\n", i,
                             s32(he->kind), u32(u16(he->start)), u32(u16(he->end)), u32(he->flags), s32(he->damage),
                             s32(he->reaction));
            }
        }
        static u32 s68n = 0;   // TEMP s68: the stunned head's side of a contact with Kratos
        if (lg && s32(u32(vactor->state)) < 0 && s32(actl->move_id) >= 110 && s32(actl->move_id) <= 116 && s68n++ < 3000)
            std::fprintf(stderr, "s68rev f%u amove %d kind %d mkind %d vflags %x kmove %d e %d a1b0 %d\n", u32(render::g_video.frame),
                         s32(actl->move_id), kind, mkind, u32(vctl->flags), s32(vctl->move_id),
                         combat_hit_event(actl, vh, kind) ? 1 : 0, s32(actl->_1b0));
    }
    if (u32(vctl->flags) & 2) return 0;
    if (game::game_var0()) return 0;
    const CombatHitEvent* e = combat_hit_event(actl, vh, kind);
    if (!e) return 0;

    // the line from the attacker to the victim; with flag 4 the attacker's row 2 pulled back along it
    Instance* ai = aactor->instance.get();
    Instance* vi = vactor->instance.get();
    f32 lx = f32(vi->local.m[12]) - f32(ai->local.m[12]);
    f32 ly = f32(vi->local.m[13]) - f32(ai->local.m[13]);
    f32 lz = f32(vi->local.m[14]) - f32(ai->local.m[14]);
    f32 lw = f32(vi->local.m[15]) - f32(ai->local.m[15]);
    if (e->flags & 4) {
        f32 x = lx, y = ly, z = lz;
        const f32 len = std::sqrt(std::fmaf(lz, lz, std::fmaf(lx, lx, ly * ly)));
        if (len != 0.0f) {
            const f32 inv = 1.0f / len;
            z = lz * inv;
            x = lx * inv;
            y = ly * inv;
        }
        lx = std::fmaf(-x, 0.3f, -f32(ai->local.m[8]));
        ly = std::fmaf(-y, 0.3f, -f32(ai->local.m[9]));
        lz = std::fmaf(-z, 0.3f, -f32(ai->local.m[10]));
        lw = std::fmaf(-lw, 0.3f, -f32(ai->local.m[11]));
    }
    const Vec4 line = vec(lx, ly, lz, lw);
    if (!(*ptr<be<u32>>(material + u32(g_00539c40)) & 1)) return 0;
    combat_note_hit(actl, vh, e);
    hit_log(victim, attacker, kind, s32(e->damage));

    auto deal = [&]() -> s32 {
        const u32 r = combat_deal_hit(mkind, attacker, actl, attacker_joint, victim, vactor, vctl, material, joint,
                                      hit, e);
        if (r & 2) combat_react(vctl, r, actl->_1b0, ctl_mode(aactor), ctl_health(aactor), e, line);
        return 0;
    };
    bool blocked;
    if (vctl->playing && s8(fld<u8>(vctl->move.get(), 0x13)) == 1) {
        blocked = true;   // the victim's move blocks
    } else {
        const u16 amf = fld<be<u16>>(actl->move.get(), 0xe);
        blocked = !(u32(vctl->flags) & 0x40) && !(amf & 2) &&
                  combat_try_block(vctl, attacker, u16(u32(actl->move_id)), 0xffff) && vctl->playing &&
                  s8(fld<u8>(vctl->move.get(), 0x13)) == 1;
        if (!blocked) {
            deal();
            const CombatLink* l = combat_pick_link(actl, 0x11, -1, vctl->_1b0, ctl_mode(vactor), ctl_health(vactor), -1);
            if (l) play_link(actl, l, 0);
            return 1;
        }
    }
    combat_push_apply(vctl, line, e->push_block);
    if (u16(fld<be<u16>>(actl->move.get(), 0xe)) & 2) {
        // a move that cannot be blocked: dealt anyway
        deal();
        const CombatLink* l = combat_pick_link(actl, 0x11, -1, vctl->_1b0, ctl_mode(vactor), ctl_health(vactor), -1);
        if (!l) return 0;
        play_link(actl, l, 0);
        return 0;
    }
    if (const CombatLink* l = combat_pick_link(vctl, 0x10, e->block_reaction, actl->_1b0, ctl_mode(aactor),
                                               ctl_health(aactor), -1))
        play_link(vctl, l, 0);
    combat_count_blocked(actl);
    const CombatLink* l = combat_pick_link(actl, 0x16, -1, vctl->_1b0, ctl_mode(vactor), ctl_health(vactor), -1);
    if (!l) return 0;
    play_link(actl, l, 0);
    return 0;
}

// @gow1 000d2d00  the g_coll_query report callback of creature shapes: both sides of the contact in g_coll_hit
// (the hit shape's instance, material and joint against the querying instance's, _30 and joint2), each side
// with the other's shape kind (a kind 2 on an instance flagged 0x200 counts as 3; both tests read the hit
// instance's flags). Keeps the query going
s32 combat_collision_report() {
    CollHit& hit = engine::g_coll_hit;
    const u32 mat_a = hit.material;
    auto* inst_a = static_cast<Instance*>(hit.instance.get());
    const u16 joint_a = hit.joint;
    s32 kind_a = *ptr<be<s32>>(mat_a + u32(g_00539c4c));
    if (kind_a == 2 && (inst_flags(inst_a) & 0x200)) kind_a = 3;
    const u32 mat_b = hit._30;
    const u16 joint_b = hit.joint2;
    auto* inst_b = ptr<Instance>(u32(engine::g_coll_query._10[1]));
    s32 kind_b = *ptr<be<s32>>(mat_b + u32(g_00539c4c));
    if (kind_b == 2 && (inst_flags(inst_a) & 0x200)) kind_b = 3;
    combat_contact(inst_a, mat_a, joint_a, inst_b, kind_b, joint_b, &hit);
    combat_contact(inst_b, mat_b, joint_b, inst_a, kind_a, joint_a, &hit);
    return engine::kCollContinue;
}

// @gow1 000d1b50  a hit from outside a move (a projectile, a shock wave): its push picked by the creature's
// state (+0x160 bits 0..1: the first of the impulse's two half-float triples; bits 0x4c: the second; else
// none), then combat_hit with no attacker. The damage dealt.
f32 combat_hit_by(CombatCtl* c, f32 damage, s32 a, s32 b, const be<u16>* impulses, engine::Vec4 line, s32 mask,
                  s32 kind) {
    const u32 state = c->creature->state;
    engine::Vec4 push{0.0f, 0.0f, 0.0f, 0.0f};
    if (state & 3) combat_push(&push, c, line, impulses);
    else if (state & 0x4c) combat_push(&push, c, line, impulses + 3);
    return combat_hit(c, damage, a, b, -1, push, mask, kind);
}

// @gow1 000d1cb8  the reaction link (kind 0x10) for (a, b) played at once: the queue emptied first
void combat_react_now(CombatCtl* c, s32 a, s32 b) {
    const CombatLink* l = combat_pick_link(c, 0x10, -1, a, b, -1, -1);
    if (!l) return;
    c->queue_tail = 0;
    c->queue_head = 0xff;
    combat_queue_link(c, l, 0.0f);
    combat_play_queued(c);
}

// @gow1 000d1f78  without flag 0x40, a move slot whose slot 1 says so plays what is queued
void combat_refresh(CombatCtl* c) {
    u8* slot = c->move_slot.get();
    if (!slot || (u32(c->flags) & 0x40)) return;
    if (engine::vcall<u32>(slot, 1)) combat_play_queued(c);
}

// @gow1 000a70f0  the MFX entries the hits use made ready (10..60 by tens, 500..502, 505..507, 510, 520, 521);
// no callers
void hit_mfx_preload() {
    static const u16 kEntries[] = {10, 20, 30, 40, 50, 60, 500, 501, 502, 505, 506, 507, 510, 520, 521};
    for (u16 e : kEntries) vfs::template_instance(g_0053b180.get(), e, true);
}

}  // namespace gowc::foe
