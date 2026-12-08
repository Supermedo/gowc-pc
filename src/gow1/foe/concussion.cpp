// SuperMedo God of War Collection PC - decompiled GOW1: concussion bursts (0xe49e0-0xe6194). A burst is
// a "Concussion" template (g_00561ebc, field layout in script_commands.cpp) spawned at a matrix: an optional
// effect ("Effect Name"), and a class-4 command whose state (0x60 bytes, pool g_concussion_pool) grows a sphere from
// "Start Radius" to "End Radius" over "Duration" seconds (Type 0 / 3: grows; 1: grows to the end at half time,
// then shrinks back, the hit list reset; 2: a column rising with the burst). Every frame the level is queried
// in the sphere; each instance found once (ten at most, the burst's owner first) is hit: a creature that blocks
// is pushed back by the block impulses, else damaged (or frozen, "Freeze"), others get the damage message 0x40f.
// SCR_ConcussionBurst (0xe54c4) is the script command; Medusa's gaze, Poseidon's... the sonic scream and the
// arrows spawn bursts directly.
#include <bit>
#include <cmath>
#include "gow1/foe/actor_util.h"
#include "gow1/foe/combat_ctl.h"
#include "gow1/foe/foe.h"
#include "gow1/engine/c4_object.h"
#include "gow1/engine/collision.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/level_set.h"
#include "gow1/core/trig.h"
#include "gow1/engine/model.h"
#include "gow1/engine/object.h"
#include "gow1/game/c4_handle.h"
#include "gow1/mem/heap.h"
#include "gow1/orb/effect_handle.h"
#include "gow1/vfs/tweak_template.h"
#include "gow1/engine/coll_query.h"

extern "C" {
// not decompiled yet
extern gowc::bep<void> g_0053a6b4;                                 // the object handle table
extern gowc::bep<gowc::vfs::TweakTemplate> g_00561ebc;             // the Concussion template (script_commands.cpp)
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053b180;             // the MFX template (game_templates.cpp)
extern gowc::bep<gowc::engine::ObjClass> g_00563984;               // the collision world
extern gowc::be<gowc::u32> g_player_obj;                             // the player object
extern gowc::be<gowc::f32> g_0052b750;                             // the frame time

gowc::bep<gowc::mem::Pool> g_concussion_pool;                             // @gow1 00561eb8 the bursts' state pool
}

namespace gowc::game {
extern mem::Pool* g_grow_adult_pool;   // 0x561eb4 behaviours.cpp: the Concussion template instances' pool
u8* level_perm_or_innermost();         // 0x36de8 level_loader.cpp
}

namespace gowc::foe {

using engine::C4Obj;
using engine::Instance;
using engine::Mat4;
using engine::ObjClass;
using engine::ObjHdr;
using engine::Vec4;
using engine::vcall;

namespace {
template <class T>
T& fld(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
template <class T>
const T& fld(const void* base, u32 off) { return *reinterpret_cast<const T*>(static_cast<const u8*>(base) + off); }

// the Concussion template's fields (0x60 bytes)
struct Concussion {
    u8 _00[0x14];
    be<u16> impulse[3];      // 0x14 ground right / up / away (half floats), then air 0x1a, block 0x20
    be<u16> air[3];          // 0x1a
    be<u16> block[3];        // 0x20
    u8 _26[4];
    be<s16> mfx;             // 0x2a "MFX Template" (0: none)
    u8 _2c;
    s8 damage;               // 0x2d
    u8 _2e[6];
    be<f32> start_radius;    // 0x34
    be<f32> end_radius;      // 0x38
    be<f32> duration;        // 0x3c
    be<f32> angle;           // 0x40 degrees (Type 3: the cone's half angle)
    be<f32> angle_offset;    // 0x44 degrees about y
    be<s32> context;         // 0x48
    be<s32> id;              // 0x4c
    be<u32> flags;           // 0x50 kConc*
    be<s16> type;            // 0x54
    be<u16> freeze_factor;   // 0x56
    be<u32> effect;          // 0x58 "Effect Name" hash (0: none)
    be<u32> joint;           // 0x5c "Joint Name" hash (0: the instance's matrix)
};
static_assert(sizeof(Concussion) == 0x60);

enum : u32 {
    kConcScaleX = 0x01, kConcScaleY = 0x02, kConcScaleZ = 0x04,   // the effect scaled with the radius
    kConcNoOrient = 0x08,
    kConcLinkDuration = 0x10,   // the effect's clips follow the burst (plain effect handle)
    kConcFreeze = 0x20,
    kConcUnblockable = 0x40,
};

// a burst's state (0x60 bytes, g_concussion_pool)
struct ConcState {
    Vec4 dir;                // 0x00 the burst's facing (-row 2 of its matrix, normalised; w = -row2.w)
    Vec4 pos;                // 0x10 its centre
    bep<Vec4> sphere;        // 0x20 this frame's query sphere (a local of the run, read by the report)
    be<f32> time;            // 0x24 seconds since the start
    be<f32> damage;          // 0x28
    be<f32> radius;          // 0x2c the current radius * 16
    be<u32> team;            // 0x30 the owner instance's +0xec (0: no owner object)
    be<u32> hit[10];         // 0x34 the instances hit so far (the owner's first)
    be<u16> hits;            // 0x5c
    be<u16> flags;           // 0x5e 1: growing (Type 1), 2: shrinking
};
static_assert(sizeof(ConcState) == 0x60);

// a handle's table entry {handle, instance, object}; null when the entry is another handle's (no high-bit
// check, unlike handle_obj)
u8* handle_entry(u32 h) {
    const u32 e = addr_of(g_0053a6b4.get()) + 8 + (h & 0x1ff) * 12;
    return u32(*ptr<be<u32>>(e)) == h ? ptr<u8>(e) : nullptr;
}

// the PS3's pi (0x40490fd8, a little below M_PI)
constexpr f32 kPi = std::bit_cast<f32>(0x40490fd8u);

void push_level(ObjClass* level) {
    ObjClass* c = engine::obj_class_of(&level->hdr);
    c->vt->slot_40(c, &level->hdr);
}

// the first child object of `in` of class `cls` (null: none)
u8* first_child(Instance* in, u32 cls) {
    u8* link = static_cast<u8*>(in->children[engine::child_slot(cls)].get());
    return link ? link - 0x14 : nullptr;
}

void conc_setup(C4Obj* o);
void conc_release(C4Obj* o);
void conc_run(C4Obj* o);
s32 conc_report();
}  // namespace

// @gow1 000e49e0  a creature that blocked the burst: knocked back along `dir` by the block impulses, then
// told the burst's context / id
void concussion_blocked(void* creature, const void* tmpl, Vec4 dir) {
    auto* t = static_cast<const Concussion*>(tmpl);
    void* ctl = vcall<void*>(creature, 12);
    if (!ctl) return;
    combat_push_apply(combat_ctl(ctl), dir, t->block);
    combat_react_now(combat_ctl(ctl), s32(t->context), s32(t->id));
}

// @gow1 000e4ac4  a burst's state freed
void concussion_state_free(void* p) { mem::pool_free(g_concussion_pool.get(), p); }

// @gow1 000e4af4  a Concussion template instance freed
void concussion_tmpl_free(void* p) { mem::pool_free(game::g_grow_adult_pool, p); }

// @gow1 000e4ba0  the states' pool destroyed
void concussion_pool_destroy() {
    mem::pool_destroy(g_concussion_pool.get());
    g_concussion_pool = nullptr;
}

// @gow1 000e4bdc  the states' pool made (on the permanent / innermost level's heap: 2 of 0x60, grows by 2)
void concussion_pool_create() {
    if (g_concussion_pool) return;
    u8* lvl = game::level_perm_or_innermost();
    g_concussion_pool = mem::pool_create(fld<bep<mem::Heap>>(lvl, 0x74).get(), 0x60, 2, 2, 0x10);
}

// @gow1 000e4c4c  a burst's state
void* concussion_state_alloc() {
    if (!g_concussion_pool) concussion_pool_create();
    return mem::pool_alloc(g_concussion_pool.get());
}

namespace {

// @gow1 000e4cbc  (the command's creation callback, also called directly) the state made from the matrix at
// +0x6c: facing, centre, the target's instance (+0x68's entry, no high-bit check) as the first hit; run and
// release set
void conc_setup(C4Obj* o) {
    auto* s = static_cast<ConcState*>(concussion_state_alloc());
    s->flags = 1;
    s->hits = 0;
    s->time = 0.0f;
    s->radius = 0.0f;
    const Mat4* m = ptr<Mat4>(u32(fld<be<u32>>(o, 0x6c)));
    const f32 y = -f32(m->m[9]);
    const f32 x = -f32(m->m[8]);
    const f32 z = -f32(m->m[10]);
    const f32 w = -f32(m->m[11]);
    f32 nx = x, ny = y, nz = z;
    const f32 len = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y)));
    if (len != 0.0f) {
        const f32 inv = 1.0f / len;
        nz = z * inv;
        nx = x * inv;
        ny = y * inv;
    }
    s->dir = Vec4{nx, ny, nz, w};
    s->pos = Vec4{m->m[12], m->m[13], m->m[14], m->m[15]};
    u32 first = 0;
    if (u8* e = handle_entry(fld<be<u32>>(o, 0x68))) first = fld<be<u32>>(e, 4);
    s->hit[u16(s->hits)] = first;
    s->hits = u16(u16(s->hits) + 1);
    o->run = conc_run;
    o->type_state = s;
    o->release = conc_release;
}

// @gow1 000e4e0c  (C4Obj::release) a "Link Duration" effect is told to stop (its instance's +0xf8 cleared)
// unless this command is being torn down; the state freed
void conc_release(C4Obj* o) {
    u8* fx = nullptr;
    if (u8* e = handle_entry(fld<be<u32>>(o, 0x60))) fx = ptr<u8>(u32(fld<be<u32>>(e, 8)));
    void* s = o->type_state.get();
    auto* t = ptr<const Concussion>(u32(fld<be<u32>>(o, 0x64)));
    if (!(u32(fld<be<u16>>(reinterpret_cast<gowc::u8*>(gowc::engine::c4_obj_parent_level(reinterpret_cast<gowc::engine::ObjHdr*>(o))), 8)) & 2) && fx && (u32(t->flags) & kConcLinkDuration)) {
        auto* h = reinterpret_cast<orb::EffectHandle*>(fx);
        h->flags = u32(h->flags) | orb::kHandleStop;
        h->instance->_f8 = 0;
    }
    o->type_state = nullptr;
    concussion_state_free(s);
}

}  // namespace

// @gow1 000e4f00  a burst: damage `damage` (scaled by the target creature's factor), owned by `target` (a
// handle), at `at`. The effect ("Effect Name") is made with `level` (and `inner`, when given) pushed: a plain
// effect handle for "Link Duration", else an animated one; its instance is moved to `at` and its class-15
// part's clips restarted (rate 0 for "Link Duration": the run seeks them, else 1). The command is created
// (creation callback conc_setup), given the effect's handle (+0x60), the template (+0x64), the target (+0x68)
// and the matrix (+0x6c, read at once), set up, given the damage and the owner's team, and activated. Returns
// the effect's instance (null: no effect).
Instance* concussion_burst(f32 damage, u32 target, ObjClass* inner, ObjClass* level, const void* tmpl,
                           const Mat4* at) {
    auto* t = static_cast<const Concussion*>(tmpl);
    u8* owner = nullptr;
    if (!(target & 0xe0000000)) {
        if (u8* e = handle_entry(target)) {
            owner = ptr<u8>(u32(fld<be<u32>>(e, 8)));
            if (owner && vcall<void*>(owner, 12)) damage = damage * combat_damage_scale(combat_ctl(vcall<void*>(owner, 12)));
        }
    }
    Instance* in = nullptr;
    orb::SpawnHandle* fx = nullptr;
    if (u32(t->effect)) {
        push_level(level);
        const void* def = engine::find_hashed(t->effect);
        if (inner) push_level(inner);
        if (u32(t->flags) & kConcLinkDuration) {
            fx = orb::effect_handle_alloc();
            orb::effect_construct_def_identity(fx, def);
        } else {
            orb::AnimEffectHandle* a = orb::anim_effect_handle_alloc();
            orb::anim_effect_construct_def_identity(a, def);
            fx = a;
        }
        if (inner) {
            ObjClass* c1 = g_006cffd0[1];
            c1->vt->slot_44(c1);
        }
        ObjClass* world = engine::world_class();
        world->vt->slot_44(world);
        if (s32(u32(fx->flags)) < 0) fx = nullptr;   // NB the handle is forgotten, not freed
        else in = fx->instance;
    }
    game::C4HandleDef def;
    game::c4_handle_def_init(&def, 0x1000, 0, 0, 0, reinterpret_cast<void*>(conc_setup), nullptr, nullptr, 0, 0);
    ObjClass* c4 = g_006cffd0[4];
    auto* h = static_cast<C4Obj*>(c4->vt->create(c4, reinterpret_cast<const engine::ObjDef*>(&def)));
    if (def.buf) mem::free_checked(def.buf.get());
    if (in) {
        in->local = *at;
        engine::node_touch(in);
        if (u8* part = first_child(in, 15)) {
            const s32 n = fld<be<s32>>(fld<bep<u8>>(part, 0xd0).get(), 4);
            for (s32 i = 0; i < n; ++i) {
                u8* list = fld<bep<u8>>(part, 0xd0).get();
                u8* clip = fld<bep<u8>>(ptr<u8>(u32(fld<be<u32>>(fld<bep<u8>>(list, 8).get(), u32(i) * 4))), 0x44).get();
                if (!clip) continue;
                auto* player = reinterpret_cast<engine::Obj*>(clip);
                engine::anim_play_clip(player, 0, nullptr, 0, 1, 0);
                engine::anim_player_seek(player, 0.0f);
                fld<be<f32>>(clip, 0x3c) = (u32(t->flags) & kConcLinkDuration) ? 0.0f : 1.0f;
            }
        }
    }
    fld<be<u32>>(h, 0x60) = fx ? u32(fx->handle) : 0u;
    fld<be<u32>>(h, 0x64) = addr_of(tmpl);
    fld<be<u32>>(h, 0x68) = target;
    fld<be<u32>>(h, 0x6c) = addr_of(at);
    conc_setup(h);
    auto* s = static_cast<ConcState*>(h->type_state.get());
    s->damage = damage;
    s->team = owner ? u32(fld<be<u32>>(ptr<u8>(u32(fld<be<u32>>(owner, 4))), 0xec)) : 0u;
    ObjClass* hc = engine::obj_class_of(h);
    hc->vt->activate(hc, h);
    return in;
}

// @gow1 000e54c4  SCR_ConcussionBurst: a burst of the Concussion template of +0x68 at the object's matrix
// (its world matrix when it follows a joint), or at the "Joint Name" joint's; turned by "Angle Offset" about y,
// the rotation dropped for "No Orient"; owned by the object, in its level. The command waits for good.
// NB the object's handle is not checked.
void scr_concussion_burst(C4Obj* o) {
    auto* t = reinterpret_cast<const Concussion*>(
        vfs::template_instance(g_00561ebc.get(), u16(s32(fld<be<u32>>(o, 0x68))), true));
    const u32 h = fld<be<u32>>(o, 0x60);
    auto* in = ptr<Instance>(u32(fld<be<u32>>(handle_obj(h), 4)));
    engine::Model* model = in->model;
    Mat4 m;
    if (s16(in->joint) != -1) {
        if (u64(in->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(in, engine::g_xform_stamp);
        m = in->world;
    } else {
        m = in->local;
    }
    if (u32(t->joint)) {
        const s32 j = engine::model_find_joint(model, t->joint);
        if (j > -1) {
            if (u64(model->stamp) != u64(engine::g_xform_stamp)) engine::model_update(model, engine::g_xform_stamp);
            m = model->world_joints.get()[j];
        }
    }
    engine::mat_rotate_y(&m, f32(t->angle_offset) / 180.0f * kPi);
    if (u32(t->flags) & kConcNoOrient) {
        for (int i = 0; i < 12; ++i) m.m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
    }
    ObjClass* c1 = g_006cffd0[1];
    auto* inner = static_cast<ObjClass*>(c1->vt->slot_50(c1, in));
    auto* lvl = static_cast<u8*>(c1->vt->slot_50(c1, in));
    concussion_burst(f32(t->damage), h, inner, fld<bep<ObjClass>>(lvl, 0x88).get(), t, &m);
    o->delay = -1;
}

namespace {

// @gow1 000e5854 @gow1-inline 000e5d38  (C4Obj::run) a frame of the burst: t = time / duration. The radius
// (state +0x2c, * 16) follows the type; the query sphere is the centre with the end radius (Type 2: the
// centre raised by t * end radius, the start radius). The effect's instance (if any) is rebuilt from the facing
// with the y axis, its columns scaled by radius / 16 for "Scale X/Y/Z"; for "Link Duration" its class-3 player
// and class-15 part's clips are seeked to t of their length; when it has collision objects (class 17) the
// sphere becomes their world bounding sphere. Then the level is queried (report conc_report, as the target's
// instance), the time advanced, and past t = 1 the command ends.
void conc_run(C4Obj* o) {
    Instance* in = nullptr;
    if (u8* e = handle_entry(fld<be<u32>>(o, 0x60)); e && fld<be<u32>>(e, 8))
        in = ptr<orb::SpawnHandle>(u32(fld<be<u32>>(e, 8)))->instance;
    auto* t = ptr<const Concussion>(u32(fld<be<u32>>(o, 0x64)));
    auto* s = static_cast<ConcState*>(o->type_state.get());
    const f32 k = f32(s->time) / f32(t->duration);
    Vec4 sphere = s->pos;
    const s32 type = s16(t->type);
    if (type == 1 || type == 0 || type == 3) {
        f32 g = k;
        if (type == 1) {
            if (k < 0.5f) {
                g = k + k;
                s->flags = u16((u32(s->flags) | 1) & ~2u);
            } else {
                if (u32(s->flags) & 1) {
                    s->hits = 1;   // the hit list back to the owner only
                    s->flags = u16((u32(s->flags) | 2) & ~1u);
                }
                const f32 r = 1.0f - k;
                g = r + r;
            }
        }
        const f32 start = t->start_radius;
        s->radius = std::fmaf(g, f32(t->end_radius) - start, start) * 16.0f;
        sphere.w = f32(t->end_radius) * 16.0f;
    } else if (type == 2) {
        const f32 rise = k * f32(t->end_radius);
        sphere = Vec4{f32(sphere.x) + 0.0f, std::fmaf(rise, 16.0f, sphere.y), f32(sphere.z) + 0.0f, f32(sphere.w) + 0.0f};
        s->radius = f32(t->start_radius) * 16.0f;
        sphere.w = f32(t->start_radius) * 16.0f;
    }
    if (in) {
        const u32 fl = t->flags;
        if (fl & (kConcScaleX | kConcScaleY | kConcScaleZ)) {
            const f32 dx = s->dir.x, dy = s->dir.y, dz = s->dir.z, dw = s->dir.w;
            const f32 dy0 = dy * 0.0f;
            f32 sx = 1.0f, sy = 1.0f, sz = 1.0f;
            if (fl & kConcScaleX) sx = f32(s->radius) * 0.0625f;
            if (fl & kConcScaleY) sy = f32(s->radius) * 0.0625f;
            if (fl & kConcScaleZ) sz = f32(s->radius) * 0.0625f;
            Mat4& m = in->local;
            // row 0 = y axis x facing, row 1 = the y axis, row 2 = the facing; column j scaled by s[j]
            m.m[3] = 0.0f;
            m.m[2] = sz * (dy0 - dx);
            m.m[0] = sx * (dz - dy0);
            m.m[1] = sy * std::fmaf(dx, 0.0f, -(dz * 0.0f));
            m.m[7] = 0.0f;
            m.m[4] = sx * 0.0f;
            m.m[6] = sz * 0.0f;
            m.m[5] = sy;
            m.m[11] = dw;
            m.m[8] = sx * dx;
            m.m[9] = sy * dy;
            m.m[10] = sz * dz;
            m.m[15] = s->pos.w;
            m.m[12] = s->pos.x;
            m.m[13] = s->pos.y;
            m.m[14] = s->pos.z;
            engine::node_touch(in);
        }
        if (u8* player = first_child(in, 3); player && (u32(t->flags) & kConcLinkDuration)) {
            auto* p = reinterpret_cast<engine::Obj*>(player);
            engine::anim_player_seek(p, k * engine::anim_player_length(p));
        }
        if (u8* part = first_child(in, 15); part && (u32(t->flags) & kConcLinkDuration)) {
            const s32 n = fld<be<s32>>(fld<bep<u8>>(part, 0xd0).get(), 4);
            for (s32 i = 0; i != n && n > 0; ++i) {
                u8* list = fld<bep<u8>>(part, 0xd0).get();
                u8* clip = fld<bep<u8>>(ptr<u8>(u32(fld<be<u32>>(fld<bep<u8>>(list, 8).get(), u32(i) * 4))), 0x44).get();
                if (!clip) continue;
                auto* p = reinterpret_cast<engine::Obj*>(clip);
                engine::anim_player_seek(p, k * engine::anim_player_length(p));
            }
        }
        for (u8* link = static_cast<u8*>(in->children[engine::child_slot(17)].get()); link;
             link = ptr<u8>(u32(fld<be<u32>>(link, 0)))) {
            auto* cm = static_cast<engine::CollisionMesh*>(fld<bep<engine::CollShape>>(link - 0x14, 0x48).get());
            if (!u32(cm->num_spheres)) continue;
            const u64 now = engine::g_xform_stamp;
            if (u64(cm->stamp) != now) {
                engine::Model* md = cm->owner->owner->model;
                if (u64(md->stamp) != now) engine::model_update(md, now);
                if (u64(cm->stamp) < u64(md->stamp)) {
                    cm->stamp = u64(md->stamp);
                    engine::collision_mesh_transform(cm);
                }
            }
            sphere = cm->world_spheres.get()[0];
        }
    }
    s->sphere = &sphere;
    u32 who = 0;
    if (u8* tgt = handle_obj(fld<be<u32>>(o, 0x68))) who = fld<be<u32>>(tgt, 4);
    engine::CollQuery& q = engine::g_coll_query;
    q._00 = 0x100003;
    q.report = conc_report;
    q._10[1] = who;
    q._10[5] = 0;
    q._10[4] = addr_of(o);
    q.mask = 0;
    q.flags = 0;
    q._10[0] = 0, q._10[2] = 0, q._10[3] = 0;
    gowc::engine::level_touch_bounds(g_00563984.get(), sphere, sphere.w);
    s->time = f32(s->time) + f32(g_0052b750);
    if (k > 1.0f) o->state = u16(o->state) | 3;
}

}  // namespace

// @gow1 000e5eec  a creature caught by the burst: "Freeze" freezes a creature that can be (instance +0xec bit
// 0x80000, its +0x274 below 60000) by "Freeze Factor"; else its control takes the damage (ground impulses,
// along `dir`, the owner's team) and the "MFX Template" plays at its position, pointing up. Returns the damage
// dealt (0 frozen / no control).
f32 concussion_hit(void* creature, const void* state, const void* tmpl, Vec4 dir) {
    auto* t = static_cast<const Concussion*>(tmpl);
    auto* s = static_cast<const ConcState*>(state);
    auto* c = static_cast<u8*>(creature);
    u8* ci = ptr<u8>(u32(fld<be<u32>>(c, 4)));
    if (u32(t->flags) & kConcFreeze) {
        if ((u32(fld<be<u32>>(ci, 0xec)) & 0x80000) && f32(fld<be<f32>>(c, 0x274)) < 60000.0f)
            foe::actor_set_stun(reinterpret_cast<engine::Actor*>(c), f32(u16(t->freeze_factor)));
        return 0.0f;
    }
    f32 dealt = 0.0f;
    if (void* ctl = vcall<void*>(c, 12))
        dealt = combat_hit_by(combat_ctl(ctl), s->damage, s32(t->context), s32(t->id),
                              reinterpret_cast<const be<u16>*>(&t->impulse[0]), dir, s32(s->team), 0);
    if (s16(t->mfx) == 0) return dealt;
    void* mfx = vfs::template_instance(g_0053b180.get(), u16(s32(s16(t->mfx))), true);
    ci = ptr<u8>(u32(fld<be<u32>>(c, 4)));
    const Vec4 pos = fld<Vec4>(ci, 0x50);
    const Vec4 up{0.0f, 1.0f, 0.0f, 0.0f};
    ObjClass* c1 = g_006cffd0[1];
    auto* lvl = static_cast<u8*>(c1->vt->slot_50(c1, reinterpret_cast<ObjHdr*>(ci)));
    mfx_contact_effect(1.0f, static_cast<u8*>(mfx), pos, up, ptr<ObjClass>(u32(fld<be<u32>>(lvl, 0x88))), ptr<Instance>(u32(fld<be<u32>>(c, 4))), -1);
    return dealt;
}

namespace {

// @gow1 000e6194  the burst's query report: an instance already hit is skipped (11); with ten hits (or no
// instance) the query stops (12). A plain instance (no +0xec bit 0x80000) gets the damage message 0x40f. A
// creature instance (its first object handle in its +0xf4 ring) is tested against the burst's shape (the
// creature's point (slot 29) and radius (slot 24 * 16) against the query sphere: Type 0/1 the ring between the
// radii the radius covered in two frames, Type 2 the column, Type 3 the cone of "Angle" about the facing
// between 0.9 and 1.1 of the radius; always within 32 vertically). A creature that blocks ("Unblockable" off,
// its control's guard up, or fn_0xd2004) is pushed back (not added to the list), else it is hit. A hit on the
// player (the target's +0x160 sign bit set) with damage calls player_hit_count (0x71a88).
s32 conc_report() {
    auto* o = ptr<C4Obj>(u32(engine::g_coll_query._10[4]));
    auto* s = static_cast<ConcState*>(o->type_state.get());
    auto* t = ptr<const Concussion>(u32(fld<be<u32>>(o, 0x64)));
    const u32 inst = addr_of(engine::g_coll_hit.instance.get());
    const u32 n = u16(s->hits);
    if (inst == 0 || n > 9) return engine::kCollStop;
    for (u32 i = 0; i < n; ++i)
        if (u32(s->hit[i]) == inst) return engine::kCollContinue;
    u8* tgt = nullptr;
    u32 player_hit = 0;
    if (!(u32(fld<be<u32>>(o, 0x68)) & 0xe0000000)) {
        if (u8* e = handle_entry(fld<be<u32>>(o, 0x68))) {
            tgt = ptr<u8>(u32(fld<be<u32>>(e, 8)));
            if (tgt) player_hit = u32(fld<be<u32>>(tgt, 0x160)) & 0x80000000u;
        }
    }
    u8* in = ptr<u8>(inst);
    if (!(u32(fld<be<u32>>(in, 0xec)) & 0x80000)) {
        struct { be<u16> kind; u16 _02; be<u32> w[4]; } msg{};
        msg.kind = 0x40f;
        msg.w[0] = u32(s64(f32(s->damage)));
        s->hit[u16(s->hits)] = inst;
        s->hits = u16(u16(s->hits) + 1);
        if (player_hit) gowc::foe::player_hit_count(ptr<void>(u32(g_player_obj)));
        engine::message_post(g_006cffd0[21], reinterpret_cast<engine::Instance*>(in), &msg);
        return 0;
    }
    // the creature: the first object handle (no high bits) in the instance's ring (none: handle 0)
    u32 h = 0;
    if (u8* ring = fld<bep<u8>>(in, 0xf4).get()) {
        for (u8* e = fld<bep<u8>>(ring, 0).get(); e != ring; e = fld<bep<u8>>(e, 0).get()) {
            if (!(u32(fld<be<u32>>(e, 8)) & 0xe0000000)) {
                h = fld<be<u32>>(e, 8);
                break;
            }
        }
    }
    u8* c = handle_obj(h);
    if (!c) return 0;
    Vec4 p;
    reinterpret_cast<void (*)(Vec4*, void*, u32)>(static_cast<bep<void* const>*>(static_cast<void*>(c))->get()[29])(&p, c, 0);
    const f32 r = vcall<f32>(c, 24) * 16.0f;
    const Vec4& sp = *s->sphere;
    const f32 dx = f32(p.x) - f32(sp.x);
    const f32 dy = f32(p.y) - f32(sp.y);
    const f32 dz = f32(p.z) - f32(sp.z);
    const f32 pw = p.w, sw = sp.w;
    const f32 dx2 = dx * dx, dz2 = dz * dz;
    const f32 d2 = std::fmaf(dy, dy, dx2) + dz2;
    f32 nx = dx, ny = dy, nz = dz;
    if (std::sqrt(d2) != 0.0f) {
        const f32 inv = 1.0f / std::sqrt(d2);
        nz = dz * inv;
        nx = dx * inv;
        ny = dy * inv;
    }
    const s32 type = s16(t->type);
    if (type == 2) {
        if (std::sqrt(dz2 + (dx2 + 0.0f)) - r >= f32(t->start_radius) * 16.0f) return 0;
        if (!(std::fabs(dy) - r < 32.0f)) return 0;
    } else if (u32(type) < 2) {
        const f32 d = std::sqrt(d2);
        const f32 start = t->start_radius;
        const f32 outer = r + d;
        if (!(start * 16.0f <= outer)) return 0;
        const f32 end = t->end_radius;
        const f32 inner = d - r;
        if (!(end * 16.0f >= inner)) return 0;
        f32 w = (end - start) * 16.0f / f32(t->duration) * f32(g_0052b750);
        w = w + w;
        if (!(f32(s->radius) - w <= outer)) return 0;
        if (!(w + f32(s->radius) >= inner)) return 0;
        if (!(std::fabs(dy) < 32.0f)) return 0;
    } else if (type == 3) {
        const f32 d = std::sqrt(d2);
        const f32 cone = math::sin_cos(f32(t->angle) / 180.0f * kPi, 1);
        f32 hx = dx, hz = dz, hy = 0.0f;
        const f32 flat = std::sqrt(dz2 + (dx2 + 0.0f));
        if (flat != 0.0f) {
            const f32 inv = 1.0f / flat;
            hz = dz * inv;
            hx = dx * inv;
            hy = inv * 0.0f;
        }
        const f32 rad = s->radius;
        if (rad * 0.9f >= d) return 0;
        if (rad * 1.1f <= d) return 0;
        if (std::fabs(dy) >= 32.0f) return 0;
        if (std::fmaf(hz, s->dir.z, std::fmaf(hx, s->dir.x, hy * f32(s->dir.y))) <= cone) return 0;
    } else {
        return 0;
    }
    const Vec4 dir{nx, ny, nz, pw - sw};
    if (!(u32(t->flags) & kConcUnblockable)) {
        if (u8* ctl = vcall<u8*>(c, 12)) {
            bool blocked = fld<be<u32>>(ctl, 0x4c) && fld<bep<u8>>(ctl, 0x54).get()[0x13] == 1;
            if (!blocked && !(u32(fld<be<u32>>(ctl, 0x1ac)) & 0x40)) {
                const u32 from = tgt ? u32(fld<be<u32>>(tgt, 4)) : inst;
                blocked = combat_try_block(combat_ctl(ctl), ptr<Instance>(from), 0xffff, fld<be<u16>>(t, 0x4a)) != 0;   // +0x4a: context's low half
            }
            if (blocked) {
                concussion_blocked(c, t, dir);
                return 0;
            }
        }
    }
    const f32 dealt = concussion_hit(c, s, t, dir);
    s->hit[u16(s->hits)] = inst;
    s->hits = u16(u16(s->hits) + 1);
    if (player_hit && dealt != 0.0f) gowc::foe::player_hit_count(ptr<void>(u32(g_player_obj)));
    return 0;
}

}  // namespace

}  // namespace gowc::foe
