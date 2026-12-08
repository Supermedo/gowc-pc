// SuperMedo God of War Collection PC - decompiled GOW1: SCR_PlayEffect and its neighbours (0xf2370-0xf3e08):
// the "PlayFX" script command (an effect, a particle effect or a driven animation played on a creature, at a
// joint or a weapon, attached or left behind), the driven animation's phase follower, SCR_SwitchNavBanks and
// SCR_SendBreakEvent.
//
// A script command's words after the class-4 object's header: +0x60 the creature's handle, +0x64 a flag,
// +0x68 the PlayFX template reference, +0x6c (PlayEffect's own) the effect's handle.
#include "gow1/foe/combat_ctl.h"
#include "gow1/magic/play_fx.h"
#include "gow1/engine/object.h"

#include <bit>
#include <cmath>

#include "gow1/magic/magic.h"
#include "gow1/engine/c4_object.h"
#include "gow1/engine/instance.h"
#include "gow1/engine/model.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/name_hash.h"
#include "gow1/game/c4_handle.h"
#include "gow1/render/view.h"
#include "gow1/mem/heap.h"
#include "gow1/orb/effect_handle.h"
#include "gow1/vfs/tweak_template.h"

using gowc::engine::C4Obj;
using gowc::engine::Instance;
using gowc::engine::Mat4;

extern "C" {
// not decompiled yet
// the command of `kind` (6: PlayFX) the creature's move already waits on, else null
// an MFX effect at a joint (bar_soldier.cpp's signature)
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053b180;                   // the MFX template (game_templates.cpp)
extern gowc::bep<gowc::vfs::TweakTemplate> g_00562264;                   // the PlayFX template (script_commands.cpp)
}

namespace gowc::foe { void weapon_drop(void* aura, engine::Instance* piece); }   // 0xbe678 creature_weapon.cpp
namespace gowc::game { extern mem::Pool* g_magic_pool; }   // 0x562260 behaviours.cpp
namespace gowc::rope {
struct Creature;
void creature_set_aura(Creature* s, u32 on);   // 0x81080 bar_soldier.cpp
}

namespace gowc::magic {

namespace {

u32 cmd_word(C4Obj* o, u32 off) { return fld<be<u32>>(o, off); }

// the object a command's handle names (kind 0 and still its entry's), possibly null
void* cmd_creature(C4Obj* o) {
    const u32 h = cmd_word(o, 0x60);
    if (h & 0xe0000000) return nullptr;
    HandleEntry* e = handle_entry(h);
    return u32(e->handle) == h ? e->obj.get() : nullptr;
}

// the object an effect handle names (its kind not checked), possibly null
orb::GameHandle* effect_of(u32 h) {
    HandleEntry* e = handle_entry(h);
    return u32(e->handle) == h ? static_cast<orb::GameHandle*>(e->obj.get()) : nullptr;
}

// a PlayFX tweak instance (the template's fields the code reads)
struct PlayFxTweak {
    u8 _unk_00[0x14];
    be<f32> scale[3];      // 0x14
    be<f32> offset[3];     // 0x20 (times 16)
    be<f32> angles[3];     // 0x2c degrees, applied x, y, z
    be<f32> rate;          // 0x38 a particle effect's rate scale
    be<u16> flags;         // 0x3c kFx*
    char effect[0x18];     // 0x3e the effect's name (also: the named object to take off, kFxRemove)
    char joint[0x18];      // 0x56 the joint it plays at
};
GOWC_OFFSET(PlayFxTweak, flags, 0x3c);
GOWC_OFFSET(PlayFxTweak, joint, 0x56);

enum : u16 {
    kFxParticle = 0x1,     // a particle effect (else a plain effect)
    kFxLooped = 0x2,       // ... made as a plain effect handle (looped)
    kFxDriven = 0x4,       // its animations stand still and follow the creature's animation
    kFxAttached = 0x8,     // attached to its creature / weapon / joint (else left in the world)
    kFxSeparate = 0x10,    // run by a copy of the command, not by the command
    kFxWeapon1 = 0x20,     // at the creature's second weapon
    kFxWeapon0 = 0x40,     // at the creature's first weapon
    kFxRemove = 0x80,      // takes the named objects' PlayFX effects off the creature instead
    kFxAlignUp = 0x100,    // each frame: the effect's up row kept on its owner's
    kFxFaceTarget = 0x200, // each frame: the effect turned towards the creature's target
    kFxMfx = 0x400,        // also the creature's MFX effect at the joint
};

PlayFxTweak* tweak_of(C4Obj* o) {
    return reinterpret_cast<PlayFxTweak*>(vfs::template_instance(g_00562264.get(), u16(cmd_word(o, 0x68)), true));
}

// a node's current matrix: its world matrix (brought up to date) when it follows a joint, else its local one
const Mat4* node_matrix(engine::WorldNode* n) {
    if (s16(n->joint) == -1) return &n->local;
    if (u64(n->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(n, engine::g_xform_stamp);
    return &n->world;
}

// the inverse of an instance's parent's matrix (+0xb0), the identity when the parent has no parent itself
void parent_inverse(Mat4* out, Instance* in) {
    auto* parent = fld<bep<Instance>>(in, 0xb0).get();
    if (fld<be<u32>>(parent, 0xb0) != 0) {
        render::mat4_inverse_affine(out, node_matrix(parent));
        return;
    }
    static const f32 id[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    for (int i = 0; i < 16; ++i) out->m[i] = id[i];
}

// a frame with row 1 = `up` (w as given), row 2 = up x (0, 1, 0), row 0 = row 1 x row 2 and the instance's own
// position (the zero products kept as the PS3 computes them)
void frame_from_up(Mat4* m, f32 x, f32 y, f32 z, f32 w, const Instance* pos) {
    const f32 zero = 0.0f;
    const f32 yz = y * zero, xz = x * zero;
    const f32 r2x = yz - z;
    const f32 r2y = std::fma(z, zero, -xz);
    const f32 r2z = x - yz;
    const f32 v[16] = {std::fma(r2z, y, -(r2y * z)), std::fma(r2x, z, -(r2z * x)), std::fma(r2y, x, -(r2x * y)), 0.0f,
                       x, y, z, w,
                       r2x, r2y, r2z, 0.0f,
                       pos->local.m[12], pos->local.m[13], pos->local.m[14], pos->local.m[15]};
    for (int i = 0; i < 16; ++i) m->m[i] = v[i];
}

// the tweak's placement: scale (and offset times 16) after the rotation by its angles
void fx_placement(Mat4* out, const PlayFxTweak* fx, Mat4* rot) {
    static const f32 id[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    for (int i = 0; i < 16; ++i) rot->m[i] = id[i];
    const f32 k = std::bit_cast<f32>(0x40c90fd8u);   // 2 pi as the PS3 rounds it
    engine::mat_rotate_xyz(rot, (f32(fx->angles[0]) / 360.0f) * k, (f32(fx->angles[1]) / 360.0f) * k,
                (f32(fx->angles[2]) / 360.0f) * k);
    const f32 sx = fx->scale[0], sy = fx->scale[1], sz = fx->scale[2];
    const f32 x0 = sx * 0.0f, y0 = sy * 0.0f, z0 = sz * 0.0f;
    Mat4 s;
    const f32 v[16] = {sx, y0, z0, 0.0f,
                       x0, sy, z0, 0.0f,
                       x0, y0, sz, 0.0f,
                       std::fma(f32(fx->offset[0]), 16.0f, x0), std::fma(f32(fx->offset[1]), 16.0f, y0),
                       std::fma(f32(fx->offset[2]), 16.0f, z0), 1.0f};
    for (int i = 0; i < 16; ++i) s.m[i] = v[i];
    render::mat4_mul(out, &s, rot);
}

void set_local(Instance* in, const Mat4& m) {
    in->local = m;
    engine::node_touch(in);
}

// a level object pushed on the level stack (its manager's slot 16)
void push_level(engine::ObjClass* level) {
    engine::ObjHdr* h = &level->hdr;
    engine::ObjClass* c = engine::obj_class_of(h);
    c->vt->slot_40(c, h);
}

// a default class-4 handle object running `cb`, made by the class-4 manager (not activated)
C4Obj* make_handle(void (*cb)(C4Obj*)) {
    game::C4HandleDef def;
    game::c4_handle_def_init(&def, 0x1000, 0, 0, 0, reinterpret_cast<void*>(cb), nullptr, nullptr, 0, 0);
    engine::ObjClass* c4 = g_006cffd0[4];
    auto* h = static_cast<C4Obj*>(c4->vt->create(c4, reinterpret_cast<const engine::ObjDef*>(&def)));
    if (def.buf) mem::free_checked(def.buf.get());
    return h;
}

void activate(C4Obj* h) {
    engine::ObjClass* m = engine::obj_class_of(h);
    m->vt->activate(m, h);
}

// (part of 0xf3e08) the new effect's instance placed: by a copy of the command (kFxSeparate) or this one's
// release; at the creature's weapon, at a joint or at the creature, attached (kFxAttached) or left at that
// place in the world; its model's animations restarted (standing still and following the creature when
// driven)
void play_fx_place(C4Obj* o, const PlayFxTweak* fx, void* creature, Instance* ei) {
    Instance* ci = instance_of(creature);
    if (u16(fx->flags) & kFxSeparate) {
        engine::ObjClass* c1 = g_006cffd0[1];
        auto* level = static_cast<u8*>(c1->vt->slot_50(c1, ei));
        push_level(fld<bep<engine::ObjClass>>(level, 0x88).get());
        C4Obj* copy = make_handle(play_fx_run);
        engine::ObjClass* world = engine::world_class();
        world->vt->slot_44(world);
        for (u32 off = 0x60; off != 0x70; off += 4) fld<be<u32>>(copy, off) = cmd_word(o, off);
        activate(copy);
    } else {
        o->release = play_fx_release;
    }
    Mat4 rot, m, out;
    fx_placement(&m, fx, &rot);
    const u16 flags = fx->flags;
    if (flags & (kFxWeapon0 | kFxWeapon1)) {
        if (u8* weapons = engine::vcall<u8*>(creature, 13)) {
            const u32 which = ((flags >> 6) & 1) ^ 1;   // the first weapon for kFxWeapon0
            if (Instance* wi = fld<bep<Instance>>(weapons, which * 0x34 + 4).get()) {
                if (flags & kFxAttached) {
                    set_local(ei, m);
                    engine::instance_attach(wi, ei, -3);
                } else {
                    render::mat4_mul(&out, &m, node_matrix(wi));
                    set_local(ei, out);
                }
            }
        }
    } else if (fx->joint[0] != 0) {
        engine::Model* model = ci->model.get();
        const s32 j = engine::model_find_joint(model, engine::name_hash(fx->joint, 0));
        if (u16(fx->flags) & kFxAttached) {
            set_local(ei, m);
            engine::instance_attach(ci, ei, s16(j));
        } else {
            if (u64(model->stamp) != u64(engine::g_xform_stamp)) engine::model_update(model, engine::g_xform_stamp);
            render::mat4_mul(&out, &m, &model->world_joints.get()[j]);
            set_local(ei, out);
        }
    } else {
        const bool attached = (flags >> 3) & 1;
        Mat4 at;
        if (attached) {
            static const f32 id[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
            for (int i = 0; i < 16; ++i) at.m[i] = id[i];
        } else {
            at = ci->local;
        }
        render::mat4_mul(&out, &m, &at);
        set_local(ei, out);
        if (attached) engine::instance_attach(ci, ei, -3);
    }

    // the effect model's parts: their animations restarted at 0 (speed 0 when driven)
    if (void* link = ei->children[engine::child_slot(15)].get()) {
        if (engine::Obj* model = engine::obj_from_link(link)) {
            const s32 n = fld<be<s32>>(fld<bep<u8>>(model, 0xd0).get(), 4);
            for (s32 i = 0; i < n; ++i) {
                u8* parts = fld<bep<u8>>(fld<bep<u8>>(model, 0xd0).get(), 8).get();
                auto* anim = fld<bep<engine::Obj>>(fld<bep<u8>>(parts, u32(i) * 4).get(), 0x44).get();
                if (!anim) continue;
                engine::anim_play_clip(anim, 0, nullptr, 0, 1, 0);
                engine::anim_player_seek(anim, 0.0f);
                fld<be<f32>>(anim, 0x3c) = (u16(fx->flags) & kFxDriven) ? 0.0f : 1.0f;
            }
        }
    }
    if (u16(fx->flags) & kFxDriven) {
        // a follower that keeps the effect's animation at the creature's phase
        C4Obj* f = make_handle(driven_anim_follow);
        reinterpret_cast<bfn<void(C4Obj*)>&>(f->_38) = driven_anim_reset;
        fld<bep<Instance>>(f, 0x60) = ci;
        engine::instance_add_child(ei, f);
        activate(f);
    }
}

// (part of 0xf3e08) kFxMfx: the creature's MFX effect (its tweak's kind, +0x26e) at the joint, placed by the
// tweak (in the joint's space unless attached), along the placement's row 1 at its row 3
void play_fx_mfx(C4Obj* o, const PlayFxTweak* fx) {
    void* creature = cmd_creature(o);   // assumed there
    Instance* ci = instance_of(creature);
    engine::Model* model = ci->model.get();
    const s32 j = engine::model_find_joint(model, engine::name_hash(fx->joint, 0));
    Mat4 rot, m;
    fx_placement(&m, fx, &rot);
    if (!(u16(fx->flags) & kFxAttached)) {
        if (u64(model->stamp) != u64(engine::g_xform_stamp)) engine::model_update(model, engine::g_xform_stamp);
        Mat4 out;
        render::mat4_mul(&out, &m, &model->world_joints.get()[j]);
        m = out;
    }
    const u8* tdata = fld<bep<u8>>(fld<bep<u8>>(creature, 0x2fc).get(), 8).get();
    void* t = vfs::template_instance(g_0053b180.get(), fld<be<u16>>(const_cast<u8*>(tdata), 0x26e), true);
    if (!t) return;
    u32 scene = 0;
    auto* l = static_cast<engine::DList*>(ci->_f4.get());
    if (l && l->next.get() != l) scene = addr_of(l->next->value.get());
    const engine::Vec4 dir{m.m[4], m.m[5], m.m[6], m.m[7]};
    const engine::Vec4 pos{m.m[12], m.m[13], m.m[14], m.m[15]};
    foe::mfx_blood(static_cast<u8*>(t), scene, s16(j), dir, pos);
}

}  // namespace

// @gow1 000f2370  (C4Obj::reset) of the driven-animation follower: its source is gone
void driven_anim_reset(C4Obj* o) { fld<be<u32>>(o, 0x60) = 0; }

// @gow1 000f23dc  a PlayFX tweak instance back to the magic pool
void play_fx_free(void* p) { mem::pool_free(game::g_magic_pool, p); }

// @gow1 000f2488  SCR_SwitchNavBanks: with the flag set, the creature's navigation (vtable slot 11) +0xa0 set
// to the bank in the third word
void scr_switch_nav_banks(C4Obj* o) {
    const u32 h = cmd_word(o, 0x60);
    if (!(h & 0xe0000000)) {
        HandleEntry* e = handle_entry(h);
        if (u32(e->handle) == h) {
            void* creature = e->obj.get();
            const u32 bank = cmd_word(o, 0x68);
            if (creature && cmd_word(o, 0x64) != 0) {
                if (u8* nav = engine::vcall<u8*>(creature, 11)) fld<be<u16>>(nav, 0xa0) = u16(bank);
            }
        }
    }
    o->delay = -1;
}

// @gow1 000f2558  (C4Obj::run) of the driven animation: the owner's animation (and those of its class-15
// child's parts) kept at the source instance's (+0x60) phase; without a source the object kills itself
void driven_anim_follow(C4Obj* o) {
    auto* src = fld<bep<Instance>>(o, 0x60).get();
    if (!src) {
        o->state = u16(u16(o->state) | 3);
        return;
    }
    engine::Obj* from = fld<bep<engine::Obj>>(src->model.get(), 0x88).get();
    engine::Obj* to = fld<bep<engine::Obj>>(o->owner->model.get(), 0x88).get();
    const f32 phase = ::gowc::engine::anim_player_time(from) / engine::anim_player_length(from);
    engine::anim_player_seek(to, phase * engine::anim_player_length(to));
    void* link = o->owner->children[engine::child_slot(15)].get();
    if (!link) return;
    engine::Obj* model = engine::obj_from_link(link);
    if (!model) return;
    // the model's part list (+0xd0: +4 count, +8 the parts; each part's animation player at +0x44)
    const s32 n = fld<be<s32>>(fld<bep<u8>>(model, 0xd0).get(), 4);
    if (n <= 0) return;
    for (s32 i = 0; i != n;) {
        u8* parts = fld<bep<u8>>(fld<bep<u8>>(model, 0xd0).get(), 8).get();
        u8* part = fld<bep<u8>>(parts, u32(i) * 4).get();
        ++i;
        if (auto* anim = fld<bep<engine::Obj>>(part, 0x44).get())
            engine::anim_player_seek(anim, phase * engine::anim_player_length(anim));
    }
}

// @gow1 000f26cc  SCR_SendBreakEvent: every instance in the creature's scene list gets its +0xec bits 8 and 9
// cleared, is taken off the creature's weapons (vtable slot 13) and is sent event 0x3f1; the aura goes off
void scr_send_break_event(C4Obj* o) {
    void* creature = cmd_creature(o);
    if (!creature) {
        o->delay = -1;
        return;
    }
    engine::InstanceEvent msg;
    msg.type = 0x3f1;
    msg.a = 0;
    msg.b = 0;
    msg.c = 0;
    msg.d = 0;
    // the PS3 walks it with its scene-tree iterator, which never goes below the first level here
    auto* list = static_cast<engine::DList*>(instance_of(creature)->scene_list.get());
    if (list && list->next.get() != list) {
        for (engine::DList* n = list->next.get(); n != list;) {
            auto* in = static_cast<Instance*>(n->value.get());
            n = n->next.get();
            fld<be<u32>>(in, 0xec) = u32(fld<be<u32>>(in, 0xec)) & ~0x300u;
            if (engine::vcall<void*>(creature, 13)) foe::weapon_drop(engine::vcall<void*>(creature, 13), in);
            engine::message_post(g_006cffd0[21].get(), in, &msg);
        }
    }
    rope::creature_set_aura(static_cast<rope::Creature*>(creature), 0);
    o->delay = -1;
}

// @gow1 000f2eb8  (C4Obj::release) of SCR_PlayEffect: the creature's move ends (unless one still waits on
// the command); the effect is stopped (a particle effect only when looped or driven), and an attached
// effect that is not a particle effect is left where it is, taken off its parent at its world matrix
void play_fx_release(C4Obj* o) {
    auto* fx = reinterpret_cast<u8*>(vfs::template_instance(g_00562264.get(), u16(cmd_word(o, 0x68)), true));
    if (void* creature = cmd_creature(o)) {
        u8* ctl = engine::vcall<u8*>(creature, 12);
        foe::combat_cmd_remove(foe::combat_ctl(ctl), o);
        if (cmd_word(o, 0x64) != 0 && foe::combat_cmd_find_like(foe::combat_ctl(ctl), o, 6) != nullptr) return;
    }
    const u16 flags = fld<be<u16>>(fx, 0x3c);
    orb::GameHandle* effect = effect_of(cmd_word(o, 0x6c));
    if (!effect) return;
    if ((flags & 1) && !(flags & 2) && !(flags & 4)) return;
    auto* ei = static_cast<orb::SpawnHandle*>(effect)->instance.get();
    effect->flags = u32(effect->flags) | orb::kHandleStop;
    if (!ei) return;
    const u16 f = fld<be<u16>>(fx, 0x3c);
    if (!(f & 8) || (f & 1)) return;
    auto* parent = fld<bep<Instance>>(ei, 0xb0).get();
    if (!parent || !fld<bep<void>>(parent, 0xb0)) return;
    const Mat4* m = &ei->local;
    if (s16(ei->joint) != -1) {
        if (u64(ei->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(ei, engine::g_xform_stamp);
        m = &ei->world;
    }
    const Mat4 at = *m;
    engine::instance_detach(parent, ei);
    ei->local = at;
    engine::node_touch(ei);
}

// @gow1 000f3334  (C4Obj::run) of SCR_PlayEffect for an effect that turns each frame: kFxFaceTarget turns it
// (row 1) away from the creature's target (kFxAlignUp: level), kFxAlignUp alone keeps its up row on its
// owner's; both in the effect's parent's space. Without the creature (or its move controller) the object
// kills itself.
void play_fx_frame(C4Obj* o) {
    void* creature = cmd_creature(o);
    if (!creature || !engine::vcall<u8*>(creature, 12)) {
        o->state = u16(u16(o->state) | 3);
        return;
    }
    const PlayFxTweak* fx = tweak_of(o);
    Mat4 frame, inv, out;
    Instance* in = o->owner.get();
    if (u16(fx->flags) & kFxFaceTarget) {
        u8* target = reinterpret_cast<u8*>(foe::combat_target(engine::vcall<foe::CombatCtl*>(creature, 12)));
        if (!target) return;
        const Mat4* tm = node_matrix(fld<bep<Instance>>(target, 4).get());
        const f32 tx = tm->m[12], ty = tm->m[13], tz = tm->m[14], tw = tm->m[15];
        const Mat4* om = node_matrix(in);
        const f32 dz = tz - f32(om->m[14]);
        const f32 dx = tx - f32(om->m[12]);
        const f32 ow = om->m[15], oy = om->m[13];
        parent_inverse(&inv, in);
        f32 dy = 0.0f, dy2 = 0.0f;
        if (!(u16(fx->flags) & kFxAlignUp)) {
            dy = ty - oy;
            dy2 = dy * dy;
        }
        const f32 len = std::sqrt(std::fma(dz, dz, std::fma(dx, dx, dy2)));
        f32 nx = dx, ny = dy, nz = dz;
        if (len != 0.0f) {
            const f32 k = 1.0f / len;
            nz = dz * k;
            nx = dx * k;
            ny = dy * k;
        }
        frame_from_up(&frame, -nx, -ny, -nz, -(tw - ow), in);
    } else {
        if (!(u16(fx->flags) & kFxAlignUp)) return;
        const Mat4* m = node_matrix(in);
        const f32 x = m->m[4], y = m->m[5], z = m->m[6], w = m->m[7];
        parent_inverse(&inv, in);
        const f32 len = std::sqrt(std::fma(z, z, std::fma(x, x, y * y)));
        f32 nx = x, ny = y, nz = z;
        if (len != 0.0f) {
            const f32 k = 1.0f / len;
            nz = z * k;
            nx = x * k;
            ny = y * k;
        }
        frame_from_up(&frame, nx, ny, nz, w, in);
    }
    render::mat4_mul(&out, &frame, &inv);
    set_local(in, out);
}

// @gow1 000f3e08  SCR_PlayEffect: plays the tweak's effect for the creature (a plain or particle effect,
// placed by the tweak at the creature, a weapon or a joint, attached or left in the world), or with
// kFxRemove takes the named objects' PlayFX effects off the creature; kFxMfx adds the creature's MFX effect
// at the joint. With the flag word set the creature's move waits on the command (a command of the kind it
// already waits on is taken over instead). Effects that turn keep running (play_fx_frame).
void scr_play_effect(C4Obj* o) {
    void* creature = cmd_creature(o);   // assumed there (the PS3 reads through it)
    PlayFxTweak* fx = tweak_of(o);
    u8* ctl = engine::vcall<u8*>(creature, 12);
    if (cmd_word(o, 0x64) != 0) {
        foe::combat_cmd_add(foe::combat_ctl(ctl), o);
        if (C4Obj* other = foe::combat_cmd_find_like(foe::combat_ctl(ctl), o, 6)) {
            o->delay = -1;
            o->release.addr = u32(other->release.addr);
            fld<be<u32>>(o, 0x6c) = cmd_word(other, 0x6c);
            return;
        }
    }
    if (fx->effect[0] != 0) {
        Instance* ci = instance_of(creature);
        const u16 flags = fx->flags;
        if (flags & kFxRemove) {
            void* named = engine::find_named(fx->effect);
            // the PS3 walks it with its scene-tree iterator, which never goes below the first level here
            auto* list = static_cast<engine::DList*>(ci->scene_list.get());
            if (list && list->next.get() != list) {
                for (engine::DList* n = list->next.get(); n != list;) {
                    auto* in = static_cast<Instance*>(n->value.get());
                    n = n->next.get();
                    if (in->def.get() != named) continue;
                    // its PlayFX command (a class-4 child running play_fx_run)
                    C4Obj* cmd = nullptr;
                    for (void* link = in->children[engine::child_slot(4)].get(); link;
                         link = fld<bep<void>>(link, 0).get()) {
                        auto* c = static_cast<C4Obj*>(engine::obj_from_link(link));
                        if (c->run.get() == play_fx_run) {
                            cmd = c;
                            break;
                        }
                    }
                    if (!cmd) continue;
                    engine::instance_detach(ci, in);
                    engine::ObjClass* c = engine::obj_class_of(cmd);
                    c->vt->deactivate(c, cmd);
                    c = engine::obj_class_of(cmd);
                    c->vt->destroy(c, cmd);
                    engine::instance_def_release(in);
                }
            }
            o->delay = -1;
        } else {
            orb::SpawnHandle* h;
            if (!(flags & kFxParticle) || (flags & kFxLooped)) {
                orb::EffectHandle* e = orb::effect_handle_alloc();
                orb::effect_construct_named_identity(e, fx->effect);
                h = e;
            } else {
                orb::AnimEffectHandle* e = orb::anim_effect_handle_alloc();
                orb::anim_effect_construct_named_identity(e, fx->effect);
                h = e;
            }
            Instance* ei = nullptr;
            if (s32(u32(h->flags)) < 0) {
                fld<be<u32>>(o, 0x6c) = 0;
            } else {
                ei = h->instance.get();
                if (flags & kFxParticle) orb::effect_set_rate(static_cast<orb::EffectHandle*>(h), fx->rate);
                fld<be<u32>>(o, 0x6c) = u32(h->handle);
            }
            if (ei) play_fx_place(o, fx, creature, ei);
        }
    }
    if ((u16(fx->flags) & kFxMfx) && fx->joint[0] != 0) play_fx_mfx(o, fx);
    if (!o->release) foe::combat_cmd_remove(foe::combat_ctl(ctl), o);
    const u16 flags = fx->flags;
    if (!(flags & kFxSeparate) && (flags & (kFxFaceTarget | kFxAlignUp)))
        o->run = play_fx_frame;
    else
        o->delay = -1;
}

// @gow1 000f3c28  (C4Obj::run) of SCR_PlayEffect after its start: with the creature and the effect still
// there its frame; else the object is deactivated and destroyed and the effect stopped
void play_fx_run(C4Obj* o) {
    void* creature = cmd_creature(o);
    orb::GameHandle* effect = effect_of(cmd_word(o, 0x6c));
    if (creature && effect) {
        play_fx_frame(o);
        return;
    }
    engine::ObjClass* c = engine::obj_class_of(o);
    c->vt->deactivate(c, o);
    c = engine::obj_class_of(o);
    c->vt->destroy(c, o);
    if (effect) effect->flags = u32(effect->flags) | orb::kHandleStop;
}

}  // namespace gowc::magic
