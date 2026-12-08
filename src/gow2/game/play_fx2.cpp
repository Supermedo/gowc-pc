// SuperMedo God of War Collection PC - decompiled GOW2: the "SCR_PlayFX" script type (0x12da18-0x12f980; GOW1
// src/gow1/magic/play_fx.cpp, SCR_PlayEffect) and the hit volume set's command ring it uses (0xe4800-0xe4bc8).
// A move event (move_events2.cpp, event 13: move_script2) makes the class-4 object: +0x64 the creature's handle (the
// first live handle of its instance ring), +0x68 the move, +0x6c the event, +0x70 the type hash, +0x74 the FX data.
// Its run plays the data's effect for the creature: an instance found by name in a WAD level (by the data's +0x32),
// in the creature's effect level, in the other loaded levels or in the creature's own level; owned by an effect
// handle (effect_handle2.cpp, its id kept at +0x7c) and placed by the data at a weapon, a joint or the creature,
// attached (flag 0x10) or left in the world. Flag 4 stops the effects of that name instead, flag 0x80 adds a blood
// emitter at the joint. With an event the creature's move holds the object until it is released (+0x48).
//
// The FX data (PlayFxData2):
//   +0x00 the effect's name hash (0: none)  +0x04 the joint's name hash (0: none)  +0x08 the emitters' rate scale
//   +0x0c scale x/y/z  +0x18 offset x/y/z (times 16)  +0x24 angles x/y/z (degrees)  +0x30 flags  +0x32 the WAD kind
#include "gow2/game/effect_handle2.h"

#include <cmath>

#include "gow1/engine/model.h"
#include "gow1/engine/name_hash.h"
#include "gow1/engine/world_level.h"
#include "gow1/engine/c4_object.h"
#include "gow1/engine/level_set.h"
#include "gow1/mem/heap.h"
#include "gow1/render/view.h"
#include "gow2/game/c4_handle2.h"

extern "C" {
extern gowc::bep<void> g_00577518;   // the object handle table
// not decompiled yet (GOW2)
}

namespace gowc::engine {
Instance* instance_from_hash2(u32 hash);                                                   // 0x24edd8
void instance_attach2(Instance* in, Instance* child, s32 joint);                          // 0x24caa0
void instance_detach2(Instance* in, Instance* child, u32 keep);                           // 0x24d574
void instance_set_time_group2(Instance* in, s16 group);                                   // 0x24c484
u32 anim_play_clip2(f32 blend, Obj* anim, u32 clip, be<u32>* out, u32 max, s32 a, s32 b);   // 0x20f384
void anim_player_seek2(void* anim, f32 time);                                              // 0x20e36c
f32 anim_player_length2(void* anim);                                                       // 0x20ea10
f32 anim_player_time2(void* anim);                                                         // 0x20f250 (class3_track2.cpp)
}  // namespace gowc::engine

namespace gowc::game {

s32 model_find_joint2(engine::Model* m, u32 hash);   // 0x256c6c (creature2.cpp)
u8* screen_obj2();                                   // 0x11f528 (camera_object2.cpp)
void blood_emitter_add2(u32 handle, s16 joint, engine::Vec4 dir, engine::Vec4 pos, u8 world_dir);   // 0xd3b50

void play_fx_run2(engine::C4Obj* co);

namespace {
using engine::Instance;
using engine::Mat4;
using orb::FxHandle2;

struct PlayFxData2 {
    be<u32> name;        // 0x00
    be<u32> joint;       // 0x04
    be<f32> rate;        // 0x08
    be<f32> scale[3];    // 0x0c
    be<f32> offset[3];   // 0x18
    be<f32> angles[3];   // 0x24
    be<u16> flags;       // 0x30 kPfx*
    u8 wad;              // 0x32 0: none, 1..8 a WAD level (wad_level_by_kind2)
};
GOWC_OFFSET(PlayFxData2, flags, 0x30);

enum : u16 {
    kPfxLooped = 0x1,      // the effect handle stays when its clips end
    kPfxWatched = 0x2,     // a watcher (a class-4 child of the effect) ends it with the creature (else: the release)
    kPfxStop = 0x4,        // stops the creature's effects of this name instead
    kPfxDriven = 0x8,      // its model's animations stand still and follow the creature's animation
    kPfxAttached = 0x10,   // attached to the weapon / joint / creature (else left in the world)
    kPfxWeapon0 = 0x20,    // at the creature's first weapon
    kPfxWeapon1 = 0x40,    // at the creature's second weapon
    kPfxBlood = 0x80,      // also a blood emitter at the joint
    kPfxRider = 0x100,     // played on the creature the creature's +0x1b8 handle names (when there is one)
};

be<u32>& w(void* base, u32 off) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(base) + off); }
be<u16>& h16(void* base, u32 off) { return *reinterpret_cast<be<u16>*>(static_cast<u8*>(base) + off); }
be<f32>& f(void* base, u32 off) { return *reinterpret_cast<be<f32>*>(static_cast<u8*>(base) + off); }
u8* p8(u32 a) { return ptr<u8>(a); }
u32 fn_addr(void (*fn)(engine::C4Obj*)) { return u32(uintptr_t(reinterpret_cast<void*>(fn))); }

// the object-handle entry of h ({handle, instance, object} after the table's 8-byte header)
u8* handle_entry(u32 h) { return p8(addr_of(g_00577518.get()) + 8 + (h & 0x1ff) * 12); }
// the object of handle h (null: a special or stale handle)
u8* handle_obj(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    u8* ent = handle_entry(h);
    return u32(w(ent, 0)) == h ? p8(w(ent, 8)) : nullptr;
}
// the object of handle h without the kind test (the effect handles' ids)
u8* handle_obj_any(u32 h) {
    u8* ent = handle_entry(h);
    return u32(w(ent, 0)) == h ? p8(w(ent, 8)) : nullptr;
}

PlayFxData2* data_of(u8* o) { return ptr<PlayFxData2>(u32(w(o, 0x74))); }
u16 flags_of(u8* o) { return data_of(o)->flags; }

// the first value of an instance's handle ring (+0xf4), live or not (0: none)
u32 first_ring_value(u8* in) {
    const u32 ring = w(in, 0xf4);
    if (!ring || u32(w(p8(ring), 0)) == ring) return 0;
    return w(p8(w(p8(ring), 0)), 8);
}

// the first link of an instance's child list of class `cls` (0: none)
u32 child_link(void* in, u32 cls) { return w(in, 0xb8 + engine::child_slot(cls) * 4); }

// the level an instance lives in (the instance class's slot 0x50, +0x88)
u8* level_of(void* in) {
    engine::ObjClass* c1 = engine::class_by_type(engine::kClassInstance);
    return p8(w(static_cast<u8*>(c1->vt->slot_50(c1, static_cast<engine::ObjHdr*>(in))), 0x88));
}
// a level entered (pushed on its class's level stack) / the world's current level left again
void level_push(u8* lvl) {
    engine::ObjClass* c = engine::class_by_type(h16(lvl, 6));
    c->vt->slot_40(c, ptr<engine::ObjHdr>(addr_of(lvl) + 4));
}
void level_pop() {
    engine::ObjClass* world = engine::world_class();
    world->vt->slot_44(world);
}

void activate(engine::ObjHdr* h) {
    engine::ObjClass* c = engine::obj_class_of(h);
    c->vt->activate(c, h);
}
void deactivate(engine::ObjHdr* h) {
    engine::ObjClass* c = engine::obj_class_of(h);
    c->vt->deactivate(c, h);
}
void kill(u8* o) { h16(o, 4) = u16(h16(o, 4) | 3); }

void set_local(Instance* in, const Mat4& m) {
    in->local = m;
    engine::node_touch(in);
}

// a node's current matrix: its world matrix (brought up to date) when it follows a joint, else its local one
const Mat4* node_matrix(Instance* n) {
    if (s16(n->joint) == -1) return &n->local;
    if (u64(n->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(n, engine::g_xform_stamp);
    return &n->world;
}

// a model's joint matrix (the world joints brought up to date)
const Mat4* joint_matrix(engine::Model* m, s32 j) {
    if (u64(m->stamp) != u64(engine::g_xform_stamp)) engine::model_update(m, engine::g_xform_stamp);
    return &m->world_joints.get()[j];
}

// the world's current default level's sub-level `name` (its level class: the default level's link at +0xd4 of the
// world's current bank entry)
u8* wad_level(const char* name) {
    u8* cls = reinterpret_cast<u8*>(engine::world_class());
    u8* entry = p8(w(p8(u32(w(cls, 0x24)) + u32(w(cls, 0x44)) * 12), 0));
    const u32 lw = w(entry, 4 * u32(w(cls, 0xd4)));
    auto* lc = lw ? ptr<engine::LevelClass>(lw - 4) : nullptr;
    return reinterpret_cast<u8*>(engine::level_class_find(lc, name));
}

}  // namespace

// @gow2 00044960  the WAD level of a kind (1 Perm, 2 Weapon, 3 SubWeapon, 4..8 the magics Earth / Elctrc / Lghtn /
// Medusa / Wind); 0 and others: `dflt`
u8* wad_level_by_kind2(u32 kind, u8* dflt) {
    switch (kind) {
    case 1: return wad_level("WAD_R_Perm");
    case 2: return wad_level("WAD_R_Weapon");
    case 3: return wad_level("WAD_R_SubWeapon");
    case 4: return wad_level("WAD_R_M_Earth");
    case 5: return wad_level("WAD_R_M_Elctrc");
    case 6: return wad_level("WAD_R_M_Lghtn");
    case 7: return wad_level("WAD_R_M_Medusa");
    case 8: return wad_level("WAD_R_M_Wind");
    default: return dflt;
    }
}

// @gow2 000681d0  the level a creature's effects come from by its kind flags (+0x168): 1 / 2 its +0x260, 0x20 its
// +0x264, 0x400 the level of its vtable slot 7 object's instance, 0x380 its +0x268, 0x4000 the level of the screen
// object's +0x4fc +0x18 instance; else none
u8* creature_fx_level2(u8* cr) {
    const u32 k = w(cr, 0x168);
    if ((k & 1) || (k & 2)) return p8(w(cr, 0x260));
    if (k & 0x20) return p8(w(cr, 0x264));
    if (k & 0x400) {
        if (!engine::vcall<u8*>(cr, 7)) return nullptr;
        return level_of(p8(w(engine::vcall<u8*>(cr, 7), 4)));
    }
    if (k & 0x380) return p8(w(cr, 0x268));
    if (!(k & 0x4000)) return nullptr;
    if (!screen_obj2() || !w(screen_obj2(), 0x4fc) || !w(p8(w(screen_obj2(), 0x4fc)), 0x18)) return nullptr;
    return level_of(p8(w(p8(w(screen_obj2(), 0x4fc)), 0x18)));
}

// @gow2 0012d7f0  an instance of the definition named by `hash`, made with the level current (entered for it when
// it is not)
Instance* level_instance_from_hash2(u8* lvl, u32 hash) {
    engine::ObjClass* world = engine::world_class();
    if (world->vt->slot_48(world) == addr_of(lvl)) return engine::instance_from_hash2(hash);
    level_push(lvl);
    Instance* in = engine::instance_from_hash2(hash);
    level_pop();
    return in;
}

// @gow2 0012e0b0  the effect's instance: from the data's WAD level; else (a creature of kind 0x880000, +0xec of its
// instance) from its effect level (none: its instance's level), from each other loaded level whose flags (+0x24) have
// bit 8 (the level system's two level slots), from the zone slot's level when its flags (+0x1c) have bit 4; finally (and
// for other creatures) from the creature's own level
Instance* play_fx_spawn2(u8* cr, const PlayFxData2* fx);
}  // namespace gowc::game

extern "C" {
extern gowc::be<gowc::u32> g_0057664c[2];   // the level system's two level slots (level_system2.h LevelSystem2 +0x454)
extern gowc::be<gowc::u32> g_00576644;      // its zone slot (LevelSystem2 +0x44c)
}

namespace gowc::game {

Instance* play_fx_spawn2(u8* cr, const PlayFxData2* fx) {
    const u32 hash = fx->name;
    if (u8* lvl = wad_level_by_kind2(fx->wad, nullptr)) return level_instance_from_hash2(lvl, hash);
    u8* ci = p8(w(cr, 4));
    if (u32(w(ci, 0xec)) & 0x880000) {
        u8* own = creature_fx_level2(cr);
        u8* lvl = own ? own : level_of(ci);
        if (lvl) {
            if (Instance* in = level_instance_from_hash2(lvl, hash)) return in;
        }
        for (u32 i = 0; i < 2; ++i) {
            u8* rec = p8(g_0057664c[i]);
            u8* l = p8(w(rec, 0x14));
            if (l == own) continue;
            if (!(u32(w(rec, 0x24)) & 8)) continue;
            if (Instance* in = level_instance_from_hash2(l, hash)) return in;
        }
        u8* rec = p8(g_00576644);
        if (u32(w(rec, 0x1c)) & 4) {
            if (Instance* in = level_instance_from_hash2(p8(w(rec, 0x14)), hash)) return in;
        }
        ci = p8(w(cr, 4));
    }
    return level_instance_from_hash2(level_of(ci), hash);
}

// @gow2 0012e528  (GOW1 fx_placement) the data's placement: scale (and offset times 16) after the rotation by its
// angles (x, then y, then z)
void play_fx_placement2(Mat4* out, const PlayFxData2* fx) {
    const f32 k = 6.2831855f;   // 0x40c90fdb
    Mat4 rot;
    static const f32 id[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    for (u32 i = 0; i < 16; ++i) rot.m[i] = id[i];
    engine::mat_rotate_xyz(&rot, (f32(fx->angles[0]) / 360.0f) * k, (f32(fx->angles[1]) / 360.0f) * k,
                           (f32(fx->angles[2]) / 360.0f) * k);
    const f32 sx = fx->scale[0], sy = fx->scale[1], sz = fx->scale[2];
    const f32 x0 = sx * 0.0f, y0 = sy * 0.0f, z0 = sz * 0.0f;
    Mat4 s;
    const f32 v[16] = {sx, y0, z0, 0.0f,
                       x0, sy, z0, 0.0f,
                       x0, y0, sz, 0.0f,
                       std::fma(f32(fx->offset[0]), 16.0f, x0), std::fma(f32(fx->offset[1]), 16.0f, y0),
                       std::fma(f32(fx->offset[2]), 16.0f, z0), 1.0f};
    for (u32 i = 0; i < 16; ++i) s.m[i] = v[i];
    render::mat4_mul(out, &s, &rot);
}

// ---- the hit volume set's command ring (+0xa0: nodes {next, prev, object} from the 12-byte pool)

// @gow2 000e4bc8  (GOW1 combat_cmd_add 0xca324) the object at the ring's end
void move_cmd_add2(u8* hv, u8* o) {
    u8* n = static_cast<u8*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
    u8* head = hv + 0xa0;
    w(n, 8) = addr_of(o);
    w(n, 4) = 0u;
    const u32 tail = w(head, 4);
    w(n, 0) = addr_of(head);
    w(head, 4) = addr_of(n);
    w(n, 4) = tail;
    w(p8(tail), 0) = addr_of(n);
}

// @gow2 000e4800  (GOW1 combat_cmd_find_like 0xcad28) another object of the ring with an event (+0x6c) like `o`:
// flags 1 the same event, 2 the same type hash (+0x70), 4 the same argument (+0x74). Null: none.
u8* move_cmd_find_like2(u8* hv, u8* o, u32 flags) {
    u8* head = hv + 0xa0;
    for (u32 n = w(head, 0); n != addr_of(head); n = w(p8(n), 0)) {
        u8* other = p8(w(p8(n), 8));
        if (other == o || !w(other, 0x6c)) continue;
        bool like = (flags & 1) ? u32(w(other, 0x6c)) == u32(w(o, 0x6c)) : true;
        if (flags & 2) like = like && u32(w(other, 0x70)) == u32(w(o, 0x70));
        if (flags & 4) like = like && u32(w(other, 0x74)) == u32(w(o, 0x74));
        if (like) return other;
    }
    return nullptr;
}

// @gow2 000e4aa4  (GOW1 combat_cmd_remove 0xcaea8) the object taken out of the ring (its node freed); nothing when it
// is not there
void move_cmd_remove2(u8* hv, u8* o) {
    u8* head = hv + 0xa0;
    for (u32 n = w(head, 0); n != addr_of(head); n = w(p8(n), 0)) {
        u8* nd = p8(n);
        if (u32(w(nd, 8)) != addr_of(o)) continue;
        const u32 prev = w(nd, 4);
        w(p8(prev), 0) = u32(w(nd, 0));
        const u32 next = w(nd, 0);
        w(nd, 0) = 0u;
        w(p8(next), 4) = prev;
        w(nd, 4) = 0u;
        mem::pool_free(mem::g_heaps.pool_12.get(), nd);
        return;
    }
}

// ---- the PlayFX object's callbacks

// @gow2 0012dbf4  (C4Obj +0x48, the release) the creature's move lets go of it (unless another object of the same
// type and argument still holds the move), then its effect is asked to stop
void play_fx_release2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    if (u8* cr = handle_obj(w(o, 0x64))) {
        u8* hv = p8(w(cr, 0x1c0));
        move_cmd_remove2(hv, o);
        if (w(o, 0x6c) && move_cmd_find_like2(hv, o, 6)) return;
    }
    if (u8* eh = handle_obj_any(w(o, 0x7c))) w(eh, 4) = u32(w(eh, 4)) | orb::kFx2Stop;
}

// @gow2 0012dd64  (C4Obj run) the watcher of a watched effect: without its creature it ends (and the effect stops);
// without the effect it ends
void play_fx_watch2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    u8* cr = handle_obj(w(o, 0x64));
    u8* eh = handle_obj_any(w(o, 0x7c));
    if (!cr) {
        deactivate(reinterpret_cast<engine::ObjHdr*>(o));
        if (eh) w(eh, 4) = u32(w(eh, 4)) | orb::kFx2Stop;
    } else if (!eh) {
        deactivate(reinterpret_cast<engine::ObjHdr*>(o));
    }
}

// @gow2 0012da18  (C4Obj +0x44, when it goes) the watcher: a live effect is taken off the creature (when attached),
// loses its watcher and stops; the watcher ends
void play_fx_watch_off2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    u8* cr = handle_obj(w(o, 0x64));
    u8* eh = handle_obj_any(w(o, 0x7c));
    if (eh && s32(u32(w(eh, 4))) >= 0) {
        auto* ei = ptr<Instance>(u32(w(eh, 0x10)));
        if (cr && (flags_of(o) & kPfxAttached)) engine::instance_detach2(ptr<Instance>(u32(w(cr, 4))), ei, 0);
        engine::instance_remove_child(ei, reinterpret_cast<engine::Obj*>(o));
        w(eh, 4) = u32(w(eh, 4)) | orb::kFx2Stop;
    }
    kill(o);
}

// @gow2 0012df14  (C4Obj run, GOW1 driven_anim_follow) a driven effect's animation (and its model's parts') kept at
// the phase of the animation of the instance its handle (+0x64) names
void play_fx_follow2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    const u32 hd = w(o, 0x64);
    u8* ent = handle_entry(hd);
    if (u32(w(ent, 0)) != hd || !w(ent, 4)) return;
    u8* from = p8(w(p8(w(p8(w(ent, 4)), 0xfc)), 0x8c));
    u8* to = p8(w(p8(w(p8(w(o, 0x18)), 0xfc)), 0x8c));
    const f32 phase = engine::anim_player_time2(from) / engine::anim_player_length2(from);
    engine::anim_player_seek2(to, phase * engine::anim_player_length2(to));
    const u32 link = child_link(p8(w(o, 0x18)), 15);
    if (!link || link == 0x14) return;
    u8* model = p8(link - 0x14);
    const s32 n = s32(u32(w(p8(w(model, 0xd0)), 4)));
    for (s32 i = 0; i < n; ++i) {
        u8* part = p8(w(p8(u32(w(p8(w(model, 0xd0)), 8)) + u32(i) * 4), 0));
        if (u8* anim = p8(w(part, 0x4c))) engine::anim_player_seek2(anim, phase * engine::anim_player_length2(anim));
    }
}

// @gow2 0012db98  (C4Obj +0x44) the follower goes: its source forgotten, off its owner's children, ended
void play_fx_follow_off2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    w(o, 0x64) = 0u;
    if (const u32 owner = w(o, 0x18)) engine::instance_remove_child(ptr<Instance>(owner), reinterpret_cast<engine::Obj*>(o));
    kill(o);
}

namespace {

// a class-4 handle running cb, made with the instance's level entered (not activated)
engine::ObjHdr* make_child(u8* lvl, void (*cb)(engine::C4Obj*)) {
    level_push(lvl);
    engine::ObjHdr* h = c4_handle_create2(0x1000, reinterpret_cast<void*>(cb));
    return h;
}

// (part of 0x12e688) the effect's instance placed by the data: at the creature's weapon, at a joint or at the
// creature, attached or left at that place in the world
void play_fx_place(u8* cr, Instance* ci, const PlayFxData2* fx, Instance* ei) {
    Mat4 p, out;
    play_fx_placement2(&p, fx);
    const u16 flags = fx->flags;
    const bool attached = flags & kPfxAttached;
    if (flags & (kPfxWeapon0 | kPfxWeapon1)) {
        u8* weapons = engine::vcall<u8*>(cr, 14);
        if (!weapons) return;
        u8* wpn = p8(w(weapons, ((flags & kPfxWeapon0) == 0 ? 1u : 0u) * 4 + 4));
        if (!wpn) return;
        auto* wi = ptr<Instance>(u32(w(wpn, 0xc)));
        if (!wi) return;
        if (attached) {
            set_local(ei, p);
            engine::instance_attach2(wi, ei, -3);
        } else {
            render::mat4_mul(&out, &p, node_matrix(wi));
            set_local(ei, out);
        }
    } else if (fx->joint) {
        engine::Model* model = ci->model.get();
        const s32 j = model_find_joint2(model, fx->joint);
        if (attached) {
            set_local(ei, p);
            engine::instance_attach2(ci, ei, j);
        } else {
            render::mat4_mul(&out, &p, joint_matrix(model, j));
            set_local(ei, out);
        }
    } else {
        Mat4 at;
        if (attached) {
            static const f32 id[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
            for (u32 i = 0; i < 16; ++i) at.m[i] = id[i];
        } else {
            at = *node_matrix(ptr<Instance>(u32(w(cr, 4))));
        }
        render::mat4_mul(&out, &p, &at);
        set_local(ei, out);
        if (attached) engine::instance_attach2(ci, ei, -3);
    }
}

// (part of 0x12e688) the effect model's parts: their animations restarted at 0 (speed 0 when driven)
void play_fx_parts(Instance* ei, const PlayFxData2* fx) {
    const u32 link = child_link(ei, 15);
    if (!link || link == 0x14) return;
    u8* model = p8(link - 0x14);
    const s32 n = s32(u32(w(p8(w(model, 0xd0)), 4)));
    for (s32 i = 0; i < n; ++i) {
        u8* part = p8(w(p8(u32(w(p8(w(model, 0xd0)), 8)) + u32(i) * 4), 0));
        auto* anim = ptr<engine::Obj>(u32(w(part, 0x4c)));
        if (!anim) continue;
        engine::anim_play_clip2(-1.0f, anim, 0, nullptr, 0, 1, 0);
        engine::anim_player_seek2(anim, 0.0f);
        f(anim, 0x2c) = (u16(fx->flags) & kPfxDriven) ? 0.0f : 1.0f;
    }
}

// (part of 0x12e688) flag 4: the PlayFX watchers of the creature's scene instances named like the effect end (the
// PS3 walks the list with its scene-tree iterator, which never goes below the first level here)
void play_fx_stop(Instance* ci, const PlayFxData2* fx) {
    const u32 list = w(ci, 0xb4);
    if (!list || u32(w(p8(list), 0)) == list) return;
    for (u32 n = w(p8(list), 0); n != list; n = w(p8(n), 0)) {
        u8* in = p8(w(p8(n), 8));
        if (engine::name_hash(reinterpret_cast<const char*>(p8(w(in, 0x1c)) + 8), 0) != u32(fx->name)) continue;
        for (u32 link = child_link(in, 4); link; link = w(p8(link), 0)) {
            u8* c = p8(link - 0x14);
            if (u32(w(c, 0x3c)) != fn_addr(play_fx_watch2)) continue;
            kill(c);
            break;
        }
    }
}

}  // namespace

// @gow2 0012e688  (C4Obj run) SCR_PlayFX: see the top of the file. With an event the creature's move holds the object
// (an older object of the same type and argument takes it over instead: its release and effect taken, done).
void play_fx_run2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    u8* cr = handle_obj(w(o, 0x64));   // assumed there (the PS3 reads through it)
    u8* hv = p8(w(cr, 0x1c0));
    if (w(o, 0x6c)) {
        move_cmd_add2(hv, o);
        if (u8* other = move_cmd_find_like2(hv, o, 6)) {
            h16(o, 0x2a) = 0xffff;
            w(o, 0x48) = u32(w(other, 0x48));
            w(o, 0x7c) = u32(w(other, 0x7c));
            return;
        }
    }
    PlayFxData2* fx = data_of(o);
    Instance* ci = nullptr;
    if (fx->name) {
        // kPfxRider: the creature named by the creature's +0x1b8 handle instead (when there is one)
        const u32 rh = w(cr, 0x1b8);
        if (!(rh & 0xe0000000u) && u32(w(handle_entry(rh), 0)) == rh && w(handle_entry(rh), 8) &&
            (u16(fx->flags) & kPfxRider)) {
            cr = handle_obj(w(cr, 0x1b8));
            hv = p8(w(cr, 0x1c0));
        }
        ci = ptr<Instance>(u32(w(cr, 4)));
        if (u16(fx->flags) & kPfxStop) {
            play_fx_stop(ci, fx);
            h16(o, 0x2a) = 0xffff;
        } else if (Instance* fi = play_fx_spawn2(cr, fx)) {
            u8* lvl = level_of(fi);
            level_push(lvl);
            FxHandle2* eh = orb::fx_handle_alloc2(lvl);
            orb::fx_handle_construct2(eh, fi, u16(fx->flags) & kPfxLooped);
            level_pop();
            if (eh && s32(u32(eh->flags)) >= 0) {
                Instance* ei = eh->instance.get();
                orb::fx_handle_set_rate2(eh, fx->rate);
                w(o, 0x7c) = u32(eh->handle);
                if (ei) {
                    if (u32(w(cr, 0x16c)) & 0x200000) engine::instance_set_time_group2(ei, 2);
                    if (u16(fx->flags) & kPfxWatched) {
                        engine::ObjHdr* h = make_child(level_of(ei), play_fx_watch2);
                        level_pop();
                        u8* ho = reinterpret_cast<u8*>(h);
                        w(ho, 0x64) = u32(w(o, 0x64));
                        w(ho, 0x6c) = u32(w(o, 0x6c));
                        w(ho, 0x74) = u32(w(o, 0x74));
                        w(ho, 0x7c) = u32(eh->handle);
                        activate(h);
                        reinterpret_cast<bep<void>*>(ho + 0x44)->operator=(reinterpret_cast<void*>(play_fx_watch_off2));
                        engine::instance_add_child(ei, reinterpret_cast<engine::Obj*>(h));
                    } else {
                        reinterpret_cast<bep<void>*>(o + 0x48)->operator=(reinterpret_cast<void*>(play_fx_release2));
                    }
                    play_fx_place(cr, ci, fx, ei);
                    play_fx_parts(ei, fx);
                    if (u16(fx->flags) & kPfxDriven) {
                        // a follower keeping the effect's animation at the creature's phase
                        engine::ObjHdr* h = make_child(lvl, play_fx_follow2);
                        u8* ho = reinterpret_cast<u8*>(h);
                        reinterpret_cast<bep<void>*>(ho + 0x44)->operator=(reinterpret_cast<void*>(play_fx_follow_off2));
                        w(ho, 0x64) = first_ring_value(reinterpret_cast<u8*>(ci));
                        engine::instance_add_child(ei, reinterpret_cast<engine::Obj*>(h));
                        activate(h);
                        level_pop();
                    }
                }
            }
        }
    }
    if ((u16(fx->flags) & kPfxBlood) && fx->joint) {
        if (!ci) {
            cr = handle_obj(w(o, 0x64));
            ci = ptr<Instance>(u32(w(cr, 4)));
        }
        engine::Model* model = ci->model.get();
        const s32 j = model_find_joint2(model, fx->joint);
        Mat4 p;
        play_fx_placement2(&p, fx);
        if (!(u16(fx->flags) & kPfxAttached)) {
            Mat4 out;
            render::mat4_mul(&out, &p, joint_matrix(model, j));
            p = out;
        }
        const engine::Vec4 zero{0.0f, 0.0f, 0.0f, 0.0f};
        const u32 owner = first_ring_value(reinterpret_cast<u8*>(ci));
        if ((u32(w(cr, 0x168)) & 0x20) || (u32(w(cr, 0x168)) & 0x10)) {
            const engine::Vec4 dir{-f32(f(cr, 0x70)), -f32(f(cr, 0x74)), -f32(f(cr, 0x78)), -f32(f(cr, 0x7c))};
            blood_emitter_add2(owner, s16(j), dir, zero, 1);
        } else {
            const engine::Vec4 dir{p.m[4], p.m[5], p.m[6], p.m[7]};
            blood_emitter_add2(owner, s16(j), dir, zero, 0);
        }
    }
    if (!w(o, 0x48)) move_cmd_remove2(hv, o);
    h16(o, 0x2a) = 0xffff;
}

}  // namespace gowc::game
