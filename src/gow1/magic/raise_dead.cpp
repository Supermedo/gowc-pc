// SuperMedo God of War Collection PC - decompiled GOW1: Raise the Dead (0xf6d20-0xf6f98, 0xf723c, 0xf7d1c): the
// six risen soldiers' slots, the magic's level ("WAD_R_Rdead"), ending the casting command, keeping the magic
// away (a cut scene), a soldier's death ("goDeadDie" where it stood), SCR_RaiseTheDead and a soldier's hover.
//
// The magic's block (0x5622d0): three 0x20-byte stages (script_commands.cpp's RaiseTheDeadStage, tweakable
// under /Player/RaiseTheDead), six 0x3c-byte soldier slots, the casting command, the keep flag.
#include <bit>
#include <cmath>

#include "gow1/foe/combat_ctl.h"
#include "gow1/engine/world_level.h"
#include "gow1/magic/raise_dead.h"
#include "gow1/magic/magic.h"
#include "gow1/core/trig.h"
#include "gow1/engine/c4_object.h"
#include "gow1/engine/collision.h"
#include "gow1/engine/instance.h"
#include "gow1/engine/level_set.h"
#include "gow1/game/c4_handle.h"
#include "gow1/mem/heap.h"
#include "gow1/orb/effect_handle.h"
#include "gow1/game/player.h"
#include "gow1/engine/coll_query.h"
#include "gow1/game/player_aim_b.h"

using gowc::engine::Instance;

extern "C" {
// the three names (these were gen/stubs.cpp byte copies holding the PS3's string addresses
// 0x481858.., so casting Army of Hades crashed in instance_from_name)
gowc::bep<const char> g_raise_dead_guy_name = "goDedRed";    // @gow1 0052cf44 the soldier
gowc::bep<const char> g_raise_dead_hit_fx = "goDeadHit";   // @gow1 0052cf48 a soldier's hit effect
gowc::bep<const char> g_raise_dead_die_fx = "goDeadDie";   // @gow1 0052cf4c the soldier's death effect
// not decompiled yet
extern gowc::u8 g_005622d0[];              // the three stages (script_commands.cpp)
extern gowc::be<gowc::s32> g_0050e908;     // the hit context ("Hit Context")
extern gowc::bep<gowc::engine::ObjClass> g_00563984;   // the collision world
}

namespace gowc::game {
void ghost_trail_frame(void* state);   // 0x661f8 game/ghost_trail_b.cpp: the soldier's trail and its glow
}

namespace gowc::rope {
struct Creature;
void creature_bleed(Creature* s, engine::Vec4 dir);   // 0x83350 bar_soldier.cpp
}

namespace gowc::magic {

RaiseDeadSlot g_raise_dead_slots[6];          // @gow1 00562330
bep<engine::C4Obj> g_raise_dead_cmd;          // @gow1 00562498
be<u32> g_raise_dead_kept;                    // @gow1 0056249c
be<f32> g_raise_dead_time;                    // @gow1 005624a0

namespace {
const RaiseDeadStage& stage() {
    return reinterpret_cast<const RaiseDeadStage*>(g_005622d0)[game::player_item_level(static_cast<game::PlayerCtl*>(static_cast<void*>(ptr<void>(u32(g_player_obj)))), 6)];
}
}  // namespace

// @gow1 000f6d20  every soldier removed and the casting command forgotten
void raise_dead_clear(engine::C4Obj*) {
    for (RaiseDeadSlot& s : g_raise_dead_slots) {
        if (s.guy) engine::instance_def_release(s.guy.get());
        s.guy = nullptr;
    }
    g_raise_dead_cmd = nullptr;
}

// @gow1 000f6d9c  the magic's level ("WAD_R_Rdead") under the world's current default level
engine::ObjClass* raise_dead_level() {
    auto* world = static_cast<engine::World*>(static_cast<engine::ClassSet*>(
        static_cast<void*>(engine::world_class())));
    const engine::Bank& bank = world->banks.get()[u32(world->bank)];
    engine::ObjHdr* h = bank.items.get()[u32(world->base_slot)].get();
    auto* base = h ? reinterpret_cast<engine::ObjClass*>(reinterpret_cast<u8*>(h) - 4) : nullptr;
    return reinterpret_cast<engine::ObjClass*>(
        engine::level_class_find(reinterpret_cast<engine::LevelClass*>(base), "WAD_R_Rdead"));
}

// @gow1 000f6e18 @gow2-open 00108344  the casting command (if any) killed and deactivated, then the handles of the magic's level
// released
void raise_dead_end() {
    // NB the command stays set (raise_dead_clear forgets it)
    if (engine::C4Obj* o = g_raise_dead_cmd.get()) {
        o->state = u16(u16(o->state) | 3);
        engine::ObjHdr* h = g_raise_dead_cmd.get();
        engine::ObjClass* c = engine::obj_class_of(h);
        c->vt->deactivate(c, h);
    }
    orb::handles_release_level(raise_dead_level());
}

// @gow1 000f6ea0  keeping the magic (a cut scene owns it) ends it
void raise_dead_keep(u32 keep) {
    g_raise_dead_kept = keep;
    if (keep) raise_dead_end();
}

// @gow1 000f6eb4  a soldier gone: "goDeadDie" at its local matrix (no parent) and the slot emptied
void raise_dead_guy_die(bep<Instance>* slot) {
    if (Instance* guy = slot->get()) {
        const engine::Mat4 m = guy->local;
        orb::AnimEffectHandle* h = orb::anim_effect_handle_alloc();
        orb::anim_effect_construct_named(h, g_raise_dead_die_fx.get(), m, nullptr, -1);
        engine::instance_def_release(slot->get());
    }
    *slot = nullptr;
}

// @gow1 000f7430  a soldier's frame: it flies (homing at the stage's rate, at the max velocity) at its target's
// middle, else at its home; within 32 units of the target and half a second after its last strike it strikes
// ("goDeadHit", the target bleeds and takes the stage's damage per hit; at the max damage the soldier dies);
// "goDeadDie" where its path meets the level; it faces along its velocity (y up), its glow follows
void raise_dead_guy_frame(RaiseDeadSlot* s) {
    const RaiseDeadStage& st = stage();
    Instance* guy = s->guy.get();
    const engine::Mat4 at = guy->local;   // the PS3 keeps all 16 in registers
    const f32 px = at.m[12], py = at.m[13], pz = at.m[14], pw = at.m[15];
    f32 dx, dy, dz, to_w, len2, timer;
    void* target = handle_obj(s->target);
    if (target && f32(fld<be<f32>>(target, 0x164)) != 0.0f) {
        const be<f32>* t = position(instance_of(target));
        to_w = f32(t[3]) + 0.0f;
        const f32 tx0 = t[0], tz0 = t[2], ty0 = t[1];
        const f32 h = engine::vcall<f32>(target, 23);   // its height
        timer = s->timer;
        const f32 tx = tx0 + 0.0f, tz = tz0 + 0.0f;
        const f32 ty = std::fma(h * 0.5f, 16.0f, ty0);
        if (timer > 0.5f) {
            dy = ty - py;
            dx = tx - px;
            dz = tz - pz;
            len2 = std::fma(dz, dz, std::fma(dx, dx, dy * dy));
            if (!(std::sqrt(len2) >= 32.0f)) {
                // a strike
                if (u32(fld<be<u32>>(instance_of(target), 0xec)) & 0x80000)
                    rope::creature_bleed(static_cast<rope::Creature*>(target),
                                         engine::Vec4{-f32(at.m[8]), -f32(at.m[9]), -f32(at.m[10]), -f32(at.m[11])});
                orb::AnimEffectHandle* fx = orb::anim_effect_handle_alloc();
                orb::anim_effect_construct_named(fx, g_raise_dead_hit_fx.get(), at, nullptr, -1);
                gowc::foe::player_hit_count(player());
                gowc::foe::combat_hit(gowc::foe::combat_ctl(engine::vcall<u8*>(target, 12)), st.damage_per_hit, s32(g_0050e908), -1, -1,
                            engine::Vec4{0.0f, 0.0f, 0.0f, 0.0f}, 1, 0);
                s->timer = 0.0f;
                const f32 dmg = f32(s->damage) + f32(st.damage_per_hit);
                s->damage = dmg;
                if (f32(st.max_damage) <= dmg) {
                    raise_dead_guy_die(&s->guy);
                    return;
                }
                timer = 0.0f;
            }
        } else {
            dx = tx - px;
            dy = ty - py;
            dz = tz - pz;
            len2 = std::fma(dz, dz, std::fma(dy, dy, dx * dx));
        }
    } else {
        dx = f32(s->home[0]) - px;
        dy = f32(s->home[1]) - py;
        dz = f32(s->home[2]) - pz;
        to_w = s->home[3];
        timer = s->timer;
        s->target = 0;
        len2 = std::fma(dz, dz, std::fma(dy, dy, dx * dx));
    }

    s->timer = timer + f32(g_0052b750);
    const f32 len = std::sqrt(len2);
    f32 nx = dx, ny = dy, nz = dz;
    if (len != 0.0f) {
        const f32 k = 1.0f / len;
        nz = k * dz;
        nx = k * dx;
        ny = k * dy;
    }
    // homing: the velocity pulled towards the target (w not normalised), then scaled to the max velocity
    const f32 step = g_0052b750;
    const f32 vmax = st.max_velocity, homing = st.homing_amount;
    const f32 dw = to_w - pw;
    s->vel[0] = std::fma((vmax * nx) * homing, step, f32(s->vel[0]));
    s->vel[1] = std::fma((vmax * ny) * homing, step, f32(s->vel[1]));
    s->vel[2] = std::fma((vmax * nz) * homing, step, f32(s->vel[2]));
    s->vel[3] = std::fma((dw * vmax) * homing, step, f32(s->vel[3]));
    f32 vx = s->vel[0], vy = s->vel[1], vz = s->vel[2];
    const f32 vw = s->vel[3];
    const f32 vlen = std::sqrt(std::fma(vz, vz, std::fma(vx, vx, vy * vy)));
    if (vlen != 0.0f) {
        const f32 k = 1.0f / vlen;
        vz = vz * k;
        vx = vx * k;
        vy = vy * k;
    }
    const f32 v = st.max_velocity;
    const f32 nvw = vw * v, nvx = v * vx, nvy = v * vy, nvz = v * vz;
    s->vel[3] = nvw;
    s->vel[0] = nvx;
    s->vel[1] = nvy;
    s->vel[2] = nvz;
    const f32 step2 = g_0052b750;
    const f32 qw = std::fma(nvw * 16.0f, step2, pw);
    const f32 qx = std::fma(nvx * 16.0f, step2, px);
    const f32 qy = std::fma(nvy * 16.0f, step2, py);
    const f32 qz = std::fma(nvz * 16.0f, step2, pz);
    engine::CollQuery& q = engine::g_coll_query;
    q._00 = 0x80000000;
    q._10[5] = 0;
    q.mask = 0xd330042;
    q.flags = 2;
    q.report = nullptr;
    for (int i = 0; i < 5; ++i) q._10[i] = 0;
    if (gowc::engine::level_hit_segment(g_00563984.get(), engine::Vec4{px, py, pz, pw}, engine::Vec4{qx, qy, qz, qw}) != 0) {
        const engine::CollHit& hit = engine::g_coll_hit;
        orb::AnimEffectHandle* fx = orb::anim_effect_handle_alloc();
        orb::anim_effect_construct_named_up(fx, g_raise_dead_die_fx.get(), hit.point, hit.normal, nullptr, -1);
    }

    // facing (when it moves at all, else the rows stay): row 2 = the velocity's direction (its w as is),
    // row 0 = (0, 1, 0) x row 2, row 1 = row 2 x row 0 (the zero products kept as the PS3 computes them)
    f32 r[12];
    for (int i = 0; i < 12; ++i) r[i] = at.m[i];
    const f32 fy0 = s->vel[1], fx0 = s->vel[0], fz0 = s->vel[2], fw = s->vel[3];
    const f32 f2 = std::fma(fz0, fz0, std::fma(fx0, fx0, fy0 * fy0));
    if (!(f2 <= 0.01f)) {
        const f32 fl = std::sqrt(f2);
        f32 fz = fz0, fy = fy0, fx = fx0;
        if (fl != 0.0f) {
            const f32 k = 1.0f / fl;
            fz = fz0 * k;
            fx = fx0 * k;
            fy = fy0 * k;
        }
        const f32 zero = 0.0f;
        const f32 fzz = fz * zero, fyz = fy * zero;
        const f32 sy0 = std::fma(fx, zero, -fzz);
        const f32 sx0 = fz - fyz;
        const f32 sz0 = fyz - fx;
        const f32 sl = std::sqrt(std::fma(sz0, sz0, std::fma(sx0, sx0, sy0 * sy0)));
        f32 sy = sy0, sz = sz0, sx = sx0;
        if (sl != 0.0f) {
            const f32 k = 1.0f / sl;
            sz = sz0 * k;
            sx = sx0 * k;
            sy = sy0 * k;
        }
        const f32 a = sx * fy, b = sz * fx, c = sy * fz;
        const f32 rows[12] = {sx, sy, sz, 0.0f,
                              std::fma(sz, fy, -c), std::fma(sx, fz, -b), std::fma(sy, fx, -a), 0.0f,
                              fx, fy, fz, fw};
        for (int i = 0; i < 12; ++i) r[i] = rows[i];
    }
    for (int i = 0; i < 12; ++i) guy->local.m[i] = r[i];
    guy->local.m[12] = qx, guy->local.m[13] = qy, guy->local.m[14] = qz, guy->local.m[15] = qw;
    engine::node_touch(guy);
    if (void* link = s->guy->children[engine::child_slot(4)].get()) {
        if (engine::Obj* script = engine::obj_from_link(link))
            game::ghost_trail_frame(static_cast<engine::C4Obj*>(script)->type_state.get());
    }
}

// @gow1 000f7ef0  (C4Obj::run) of the casting object: its release forgets the soldiers. On its first run the
// stage's soldiers ("goDedRed", at the player, phases spread round the circle, flying outwards) are made in
// the empty slots (made inactive past the stage's number), each costing the stage's magic. Each frame the
// targets in reach are handed round the soldiers without one and every soldier hovers / flies; past the
// stage's time, or with no soldier left, they all die and the object kills itself. Kept away (a cut scene):
// it just kills itself.
void raise_dead_cast_run(engine::C4Obj* o) {
    o->release = raise_dead_clear;
    if (g_raise_dead_kept != 0) {
        o->state = u16(u16(o->state) | 3);
        return;
    }
    const RaiseDeadStage& st = stage();
    u8* pc = player_creature();
    if (!(u16(o->flags) & 0x4000)) {
        o->flags = 0x4000;
        const s32 n = st.num_dead_guys;
        for (s32 i = 0; i < 6; ++i) {
            RaiseDeadSlot& s = g_raise_dead_slots[i];
            if (s.guy) continue;
            Instance* guy = engine::instance_from_name(g_raise_dead_guy_name.get());
            s.guy = guy;
            if (!guy) break;
            if (void* link = guy->children[engine::child_slot(4)].get()) {
                if (engine::Obj* script = engine::obj_from_link(link))
                    fld<be<u32>>(static_cast<engine::C4Obj*>(script)->type_state.get(), 0x20) = 0;
            }
            s.target = 0;
            s.damage = 0.0f;
            s.timer = 100.0f;
            const Instance* pi = instance_of(pc);
            s.home[0] = pi->local.m[12], s.home[1] = pi->local.m[13];
            s.home[2] = pi->local.m[14], s.home[3] = pi->local.m[15];
            guy->local = instance_of(pc)->local;
            engine::node_touch(guy);
            const f32 phase = (std::bit_cast<f32>(0x40c90fd8u) / f32(n)) * f32(i);
            s.phase[0] = phase, s.phase[1] = phase, s.phase[2] = phase;
            const f32 c = math::sin_cos(phase, 1);
            const f32 sn = math::sin_cos(phase, 0);
            const f32 v = st.max_velocity;
            const f32 v0 = v * 0.0f;
            s.vel[3] = v0;
            s.vel[2] = c * v;
            s.vel[0] = sn * v;
            s.vel[1] = v0;
            engine::ObjClass* c1 = engine::obj_class_of(s.guy.get());
            c1->vt->deactivate(c1, s.guy.get());
            if (n > i) {
                c1 = engine::obj_class_of(s.guy.get());
                c1->vt->activate(c1, s.guy.get());
                game::player_magic_spend(reinterpret_cast<game::PlayerCtl*>(player()), st.magic_drain);
            }
        }
        g_raise_dead_time = 0.0f;
    }
    const s32 found = game::player_find_around(reinterpret_cast<game::PlayerCtl*>(player()), st.max_reach, 2, nullptr);
    if (found > 0) {
        const s32 n = st.num_dead_guys;
        s32 k = 0;
        for (s32 j = 0; j < n; ++j) {
            be<u32> h;
            game::player_found(&h, reinterpret_cast<game::PlayerCtl*>(player()), k);
            ++k;
            if (g_raise_dead_slots[j].target == 0u) g_raise_dead_slots[j].target = u32(h);
            if (!(found > k)) k = 0;
        }
    }
    s32 alive = 0;
    const s32 n = st.num_dead_guys;
    for (s32 j = 0; j < n; ++j) {
        raise_dead_guy_hover(&g_raise_dead_slots[j]);
        if (g_raise_dead_slots[j].guy) ++alive;
    }
    const f32 t = f32(g_0052b750) + f32(g_raise_dead_time);
    g_raise_dead_time = t;
    if (!(f32(st.max_time) < t) && alive != 0) return;
    for (RaiseDeadSlot& s : g_raise_dead_slots) raise_dead_guy_die(&s.guy);
    o->state = u16(u16(o->state) | 3);
}

// @gow1 000f7d1c  a soldier's home moved on (each phase at its rate, wrapped past 2 pi to 0): 48 units to the
// sides (x, z) and 16 up and down about 32 over the player, then its frame
void raise_dead_guy_hover(RaiseDeadSlot* s) {
    if (!s->guy) return;
    const f32 step = g_0052b750;
    const f32 two_pi = std::bit_cast<f32>(0x40c90fd8u);   // TOC 0x4feafc
    f32 a = std::fma(step, std::bit_cast<f32>(0x3fc90fd8u), f32(s->phase[0]));
    s->phase[0] = a;
    if (a > two_pi) s->phase[0] = a = 0.0f;
    f32 b = std::fma(step, std::bit_cast<f32>(0x40860a90u), f32(s->phase[1]));
    s->phase[1] = b;
    if (b > two_pi) s->phase[1] = b = 0.0f;
    f32 c = std::fma(step, std::bit_cast<f32>(0x403de44cu), f32(s->phase[2]));
    s->phase[2] = c;
    if (c > two_pi) s->phase[2] = 0.0f;
    const f32 sa = math::sin_cos(a, 0);
    const f32 sb = math::sin_cos(s->phase[1], 0);
    const f32 sc = math::sin_cos(s->phase[2], 0);
    const be<f32>* p = position(instance_of(player_creature()));
    const f32 unit = 16.0f;
    s->home[0] = std::fma(sa * 3.0f, unit, f32(p[0]));
    s->home[1] = std::fma(sb, unit, unit + unit) + f32(p[1]);
    s->home[2] = std::fma(sc * 3.0f, unit, f32(p[2]));
    s->home[3] = f32(p[3]) + 0.0f;
    raise_dead_guy_frame(s);
}

// @gow1 000f723c  SCR_RaiseTheDead: in the magic's level, the soldiers of an earlier casting die and its
// object is killed; a new casting object (class 4, run raise_dead_cast_run) is made and activated
void scr_raise_the_dead(engine::C4Obj* o) {
    engine::ObjHdr* lh = &raise_dead_level()->hdr;
    engine::ObjClass* lc = engine::obj_class_of(lh);
    lc->vt->slot_40(lc, lh);
    if (g_raise_dead_cmd) {
        for (RaiseDeadSlot& s : g_raise_dead_slots) raise_dead_guy_die(&s.guy);
        engine::C4Obj* old = g_raise_dead_cmd.get();
        old->state = u16(u16(old->state) | 3);
        engine::ObjClass* c = engine::obj_class_of(g_raise_dead_cmd.get());
        c->vt->deactivate(c, g_raise_dead_cmd.get());
    }
    game::C4HandleDef def;
    game::c4_handle_def_init(&def, 0x1000, 0, 0, 0, reinterpret_cast<void*>(raise_dead_cast_run), nullptr, nullptr, 0, 0);
    engine::ObjClass* c4 = g_006cffd0[4];
    auto* cast = static_cast<engine::C4Obj*>(c4->vt->create(c4, reinterpret_cast<const engine::ObjDef*>(&def)));
    if (def.buf) mem::free_checked(def.buf.get());
    g_raise_dead_cmd = cast;
    engine::ObjClass* m = engine::obj_class_of(cast);
    m->vt->activate(m, cast);
    engine::ObjClass* world = engine::world_class();
    world->vt->slot_44(world);
    o->delay = -1;
}

}  // namespace gowc::magic
