// SuperMedo God of War Collection PC - decompiled GOW1: the arrow unit (0xaa1d0-0xae594): the pools' frees,
// the arrow handle (a GameHandle owning the arrow's instance, from its own pool at 0x53b610), the emitter's
// firing (aim joint, accuracy and muzzle spread, the ballistic solution for a target), the flight (gravity,
// homing, the segment test from the last position), the hits (deflect, water, damage, concussion, the hit
// effect, sticking into the creature's joint) and the stuck arrow's fade.
#include "gow1/foe/actor_util.h"
#include "gow1/foe/combat_ctl.h"
#include "gow1/game/script_entities.h"
#include "gow1/game/player.h"
#include "gow1/foe/foe.h"
#include "gow1/orb/arrow.h"
#include <cmath>
#include "gow1/core/trig.h"
#include "gow1/engine/c13_part.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/model.h"
#include "gow1/engine/name_hash.h"
#include "gow1/engine/util_rng.h"
#include "gow1/magic/lightning.h"
#include "gow1/render/video.h"
#include "gow1/render/view.h"
#include "gow1/engine/collision.h"
#include "gow1/engine/instance.h"
#include "gow1/engine/object.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/mem/heap.h"
#include "gow1/engine/coll_query.h"

extern "C" {
extern gowc::bep<void> g_0053a6b4;                       // the object handle table (level_loader.cpp)
extern gowc::bep<gowc::u8> g_00539c40;                   // the collision materials' base
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053b618;   // the Arrow template
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053b180;   // the MFX template
extern gowc::bep<gowc::vfs::TweakTemplate> g_00561ebc;   // the Concussion template
extern gowc::bep<void> g_00563984;                       // the default level
extern gowc::bep<gowc::u8> g_00539c60;                   // the material record's MFX field (+2: the index)
extern gowc::bep<gowc::u8> g_00539c3c;                   // the material record's flag word (2: water)
extern gowc::be<gowc::f32> g_0052b750;                   // the frame's scaled step (seconds)
extern gowc::be<gowc::u32> g_player_obj;                   // the player object
// the hit's material effect: (k = 1, its template, at pos along dir, level, instance, joint); the PS3 passes
// k last (f1 after the seven GPR arguments), declared here as in rope/bar_soldier.cpp
}
namespace {
// the arrow handle's kind: 0 (the PS3 shares one "return 0" body)
gowc::s32 arrow_vt_kind(gowc::orb::GameHandle*) { return 0; }
}


namespace gowc::engine {
struct HandleTable;
be<u32>* obj_handle_create(be<u32>* out, HandleTable* t, Instance* in, void* obj, u32 kind);   // 0x66600 actor.cpp
}

namespace gowc::game {
extern bep<mem::Pool> g_tu_000a9104_pools[2];   // effects_misc.cpp 0x53b608, Arrow [0] / ArrowEmitter [1]
u8* level_perm_or_innermost();                  // 0x36de8 level_loader.cpp
}

namespace gowc::engine {
struct C26Obj;
void c26_obj_play(C26Obj* o, u32 sound);        // 0x1af2f0 level_sets.cpp
}

namespace gowc::orb {

using engine::Instance;

bep<mem::Pool> g_arrow_pool;   // @gow1 0053b610

namespace {

struct HEntry {           // an entry of the object handle table (magic.h's HandleEntry)
    be<u32> handle;
    bep<Instance> instance;
    bep<void> obj;
};
HEntry* hentry(u32 h) { return ptr<HEntry>(addr_of(g_0053a6b4.get()) + 8 + (h & 0x1ff) * 12); }

void arrow_vt_dtor(GameHandle* h) { arrow_handle_dtor(static_cast<ArrowHandle*>(h)); }
void arrow_vt_destroy(GameHandle* h) { arrow_handle_destroy(static_cast<ArrowHandle*>(h)); }
void arrow_vt_update(GameHandle* h) { arrow_update(static_cast<ArrowHandle*>(h)); }
void arrow_vt_nop(GameHandle*) {}

}  // namespace

const GameHandleVt g_arrow_handle_vt = {   // @gow1 004d2400
    arrow_vt_dtor, arrow_vt_destroy, arrow_vt_kind, arrow_vt_update, arrow_vt_nop,
};

// @gow1 000aa1d0
void arrow_emitter_free(void* p) { mem::pool_free(game::g_tu_000a9104_pools[1].get(), p); }
// @gow1 000aa200
void arrow_free(void* p) { mem::pool_free(game::g_tu_000a9104_pools[0].get(), p); }
// @gow1 000aa230
void arrow_handle_free(void* p) { mem::pool_free(g_arrow_pool.get(), p); }

// @gow1 000aa260 @gow1 000ab234  the arrow's instance released, then the base's destruct (its handle freed)
void arrow_handle_dtor(ArrowHandle* h) {
    h->vt = &g_arrow_handle_vt;
    if (h->instance) engine::instance_def_release(h->instance.get());
    game_handle_destruct(h);   // (inlined on the PS3)
}

// @gow1 000aa3bc
void arrow_pool_destroy() {
    mem::pool_destroy(g_arrow_pool.get());
    g_arrow_pool = nullptr;
}

// @gow1 000aa3f8  (once) the arrows' pool on the current level's heap: 0x20 of 0x50 bytes, growing by 8
void arrow_pool_create() {
    if (g_arrow_pool) return;
    u8* level = game::level_perm_or_innermost();
    g_arrow_pool = mem::pool_create(ptr<mem::Heap>(u32(*reinterpret_cast<be<u32>*>(level + 0x74))), 0x50, 0x20, 8, 0x10);
}

// @gow1 000aa468
void* arrow_handle_alloc() {
    if (!g_arrow_pool) arrow_pool_create();
    return mem::pool_alloc(g_arrow_pool.get());
}

// @gow1 000aa4d8  the flight's collision filter: the shooter's own instance (the top owner of the shape hit) is
// passed through, and so is a creature (instance flags & 3, with a live object on its handle list) unless
// the material hit has flag 1; anything else stops the arrow (0)
s32 arrow_hit_filter(ArrowHandle* a) {
    const engine::CollHit& hit = engine::g_coll_hit;
    u8* hi = static_cast<u8*>(hit.instance.get());
    u8* root = nullptr;
    if (hi) {
        root = hi;
        while (u32(*reinterpret_cast<be<u32>*>(root + 0x18)) != 0) root = ptr<u8>(u32(*reinterpret_cast<be<u32>*>(root + 0x18)));
    }
    Instance* own = nullptr;
    const u32 oh = a->owner;
    if (u32(hentry(oh)->handle) == oh) own = hentry(oh)->instance.get();
    void* obj = nullptr;
    bool flagged = false;
    if (root) {
        if (static_cast<void*>(own) == static_cast<void*>(root)) return engine::kCollContinue;
        if (u32(*reinterpret_cast<be<u32>*>(root + 0xec)) & 3) {
            // the first live handle on the instance's list
            u32 h = 0;
            const u32 head = *reinterpret_cast<be<u32>*>(root + 0xf4);
            if (head) {
                for (u32 n = *ptr<be<u32>>(head); n != head; n = *ptr<be<u32>>(n)) {
                    const u32 w = *ptr<be<u32>>(n + 8);
                    if (!(w & 0xe0000000)) { h = w; break; }
                }
            }
            if (!(h & 0xe0000000) && u32(hentry(h)->handle) == h) {
                obj = hentry(h)->obj.get();
                if (obj) {
                    const u32 at = u32(hit.material) + addr_of(g_00539c40.get());
                    flagged = (u32(*ptr<be<u32>>(at)) & 1) != 0;
                }
            }
        }
    }
    if (!hi || !obj || flagged) return 0;
    return engine::kCollContinue;
}

// @gow1 000aa6f0  the report callback: the filter for the arrow in the query's user word (+0x20)
s32 arrow_hit_report() { return arrow_hit_filter(ptr<ArrowHandle>(u32(engine::g_coll_query._10[4]))); }

// @gow1 000aa6fc  a named sound (in the level of the arrow's instance) on the arrow's sound objects: the first
// louder than 25, else the last
void arrow_play_sound(ArrowHandle* a, const char* name) {
    if (!name[0]) return;
    engine::ObjClass* c1 = g_006cffd0[1].get();
    u8* level = reinterpret_cast<u8*>(c1->vt->slot_50(c1, reinterpret_cast<engine::ObjHdr*>(a->instance.get())));
    const u32 sound = engine::level_find(ptr<u8>(u32(*reinterpret_cast<be<u32>*>(level + 0x88))), name);
    if (!sound) return;
    void* link = a->instance->children[engine::child_slot(26)].get();
    if (!link) return;
    engine::Obj* o = nullptr;
    for (u32 l = addr_of(link); l; l = *ptr<be<u32>>(l)) {
        o = ptr<engine::Obj>(l - 0x14);
        if (o && f32(*reinterpret_cast<be<f32>*>(reinterpret_cast<u8*>(o) + 0xc8)) > 25.0f) break;
    }
    if (!o) return;
    engine::c26_obj_play(reinterpret_cast<engine::C26Obj*>(o), sound);
}

// @gow1 000ab298  (GameHandleVt::destroy) destructed and given back to the arrows' pool
void arrow_handle_destroy(ArrowHandle* h) {
    arrow_handle_dtor(h);
    arrow_handle_free(h);
}


// ---------------------------------------------------------------------------------------------------------
// the flight

namespace {

using engine::Mat4;
using engine::Vec4;

template <class T>
T& fld(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }

// the word of a material record at the offset a level bitfield global holds
u32 mat_word(const bep<u8>& field, u32 material) { return *ptr<be<u32>>(material + addr_of(field.get())); }

// the first handle on an instance's handle list (+0xf4) with no kind bits (0: none)
u32 first_live_handle(Instance* in) {
    const u32 head = fld<be<u32>>(in, 0xf4);
    if (!head) return 0;
    for (u32 n = *ptr<be<u32>>(head); n != head; n = *ptr<be<u32>>(n)) {
        const u32 w = *ptr<be<u32>>(n + 8);
        if (!(w & 0xe0000000)) return w;
    }
    return 0;
}

// a handle's effect stopped (flags bit 0) while the handle is the entry's, and the field cleared
void stop_effect(be<u32>& field) {
    const u32 h = field;
    HEntry* e = hentry(h);
    if (u32(e->handle) != h || !e->obj) return;
    auto* g = static_cast<GameHandle*>(e->obj.get());
    g->flags = u32(g->flags) | 1u;
    field = 0;
}

Vec4 row(const Mat4& m, u32 r) { return Vec4{m.m[r * 4], m.m[r * 4 + 1], m.m[r * 4 + 2], m.m[r * 4 + 3]}; }
void set_row(Mat4* m, u32 r, Vec4 v) {
    m->m[r * 4] = f32(v.x), m->m[r * 4 + 1] = f32(v.y), m->m[r * 4 + 2] = f32(v.z), m->m[r * 4 + 3] = f32(v.w);
}

// the arrow's model part (its class-15 child, link at +0x14)
engine::Node* model_part(Instance* in) {
    void* link = in->children[engine::child_slot(15)].get();
    return link ? reinterpret_cast<engine::Node*>(static_cast<u8*>(link) - 0x14) : nullptr;
}

// v (a row vector) times m, summed as the PS3 does (y, x, z, w)
Vec4 xform(f32 x, f32 y, f32 z, f32 w, const Mat4& m) {
    f32 r[4];
    for (u32 j = 0; j < 4; ++j)
        r[j] = std::fma(w, f32(m.m[12 + j]), std::fma(z, f32(m.m[8 + j]), std::fma(x, f32(m.m[j]), y * f32(m.m[4 + j]))));
    return Vec4{r[0], r[1], r[2], r[3]};
}

// the level the world makes objects in (the top of its level stack at +0x48, +0x80 the index), inlined from
// the world class's slot 0x48
u32 world_top_level() {
    auto* w = reinterpret_cast<u8*>(engine::world_class()) + 0x48;
    const u32 l = fld<be<u32>>(w, u32(s32(fld<be<s32>>(w, 0x80)) * 4));
    return (l == 0 || l == 0xfffffffcu) ? 0 : l;
}

void push_level(engine::ObjClass* level) {
    engine::ObjClass* c = engine::obj_class_of(&level->hdr);
    c->vt->slot_40(c, &level->hdr);
}

}  // namespace

// arrow_aim (0xab30c) moved to src/engine/orb/arrow_aim.cpp (GOW2 0xbdb84, its quarter turn rounded)

// @gow1 000ab528  `step` of the frame's travel (vel x 16 x dt) added to the position; a moving arrow (|vel|^2 >
// 0.01) also turns to look along -vel: row 2 = -vel (w: -vel.w), row 0 = up x row 2 ((1, 0, 0) x row 2 when
// that is short), row 1 = row 2 x row 0 (the zeros multiplied out as on the PS3)
void arrow_move(ArrowHandle* h, Mat4* m, f32 step) {
    const f32 vx = h->vel.x, vy = h->vel.y, vz = h->vel.z, vw = h->vel.w;
    const f32 len2 = std::fma(vz, vz, std::fma(vx, vx, vy * vy));
    const f32 dt = g_0052b750;
    const f32 sx = vx * 16.0f * dt, sw = vw * 16.0f * dt, sy = vy * 16.0f * dt, sz = vz * 16.0f * dt;
    const f32 px = std::fma(sx, step, f32(m->m[12]));
    const f32 pw = std::fma(sw, step, f32(m->m[15]));
    const f32 py = std::fma(sy, step, f32(m->m[13]));
    const f32 pz = std::fma(sz, step, f32(m->m[14]));
    if (len2 > 0.01f) {
        f32 fx = -vx, fy = -vy, fz = -vz;
        const f32 fl = std::sqrt(std::fma(fz, fz, std::fma(fx, fx, fy * fy)));
        if (fl != 0.0f) {
            const f32 inv = 1.0f / fl;
            fz *= inv;
            fx *= inv;
            fy *= inv;
        }
        const f32 zero = 0.0f;
        const f32 x0 = fx * zero, z0 = fz * zero, y0 = fy * zero;
        f32 rx = fz - y0, ry = x0 - z0, rz = y0 - fx;
        f32 r2 = std::fma(rz, rz, std::fma(rx, rx, ry * ry));
        const f32 rl = std::sqrt(r2);
        if (rl != 0.0f) {
            const f32 inv = 1.0f / rl;
            rx *= inv;
            ry *= inv;
            rz *= inv;
            r2 = std::fma(rz, rz, std::fma(ry, ry, rx * rx));
        }
        if (!(r2 >= 0.5f)) {
            const f32 ax = z0 - y0, ay = x0 - fz, az = fy - x0;
            rx = ax, ry = ay, rz = az;
            const f32 al = std::sqrt(std::fma(az, az, std::fma(ax, ax, ay * ay)));
            if (al != 0.0f) {
                const f32 inv = 1.0f / al;
                rx = ax * inv;
                ry = ay * inv;
                rz = az * inv;
            }
        }
        const f32 v[12] = {rx, ry, rz, 0.0f,
                           std::fma(fy, rz, -(fz * ry)), std::fma(fz, rx, -(rz * fx)), std::fma(ry, fx, -(fy * rx)), 0.0f,
                           fx, fy, fz, -vw};
        for (u32 i = 0; i < 12; ++i) m->m[i] = v[i];
    }
    m->m[12] = px, m->m[13] = py, m->m[14] = pz, m->m[15] = pw;
}

// @gow1 000ab7b8  the hit effect (an animated effect named by the template) at `m`, made in the arrow's level
// (pushed when the world makes objects elsewhere); attached to the creature's joint when the template says so
// (then placed at `m` relative to the joint)
void arrow_hit_effect(ArrowHandle* h, const Mat4* m, Instance* hit, s32 joint) {
    if (!h->tmpl->hit_effect[0]) return;
    const u32 cur = world_top_level();
    engine::ObjClass* c1 = g_006cffd0[1].get();
    u8* lvl = static_cast<u8*>(c1->vt->slot_50(c1, reinterpret_cast<engine::ObjHdr*>(h->instance.get())));
    const bool pushed = cur != u32(fld<be<u32>>(lvl, 0x88));
    if (pushed) {
        c1 = g_006cffd0[1].get();
        lvl = static_cast<u8*>(c1->vt->slot_50(c1, reinterpret_cast<engine::ObjHdr*>(h->instance.get())));
        push_level(ptr<engine::ObjClass>(u32(fld<be<u32>>(lvl, 0x88))));
    }
    if (!(u32(h->tmpl->flags) & kArrowAttachHitEffect)) {
        AnimEffectHandle* a = anim_effect_handle_alloc();
        anim_effect_construct_named(a, h->tmpl->hit_effect, *m, nullptr, -1);
    } else {
        AnimEffectHandle* a = anim_effect_handle_alloc();
        anim_effect_construct_named(a, h->tmpl->hit_effect, *m, hit, joint);
        if (hit && hit->model && joint >= 0) {
            engine::Model* md = hit->model.get();
            if (u64(md->stamp) != u64(engine::g_xform_stamp)) engine::model_update(md, engine::g_xform_stamp);
            Mat4 inv;
            render::mat4_inverse_affine(&inv, &md->world_joints.get()[joint]);
            if (s32(u32(a->flags)) >= 0) {
                Instance* ai = a->instance.get();
                Mat4 out;
                render::mat4_mul(&out, m, &inv);
                ai->local = out;
                engine::node_touch(ai);
            }
        }
    }
    if (pushed) {
        engine::ObjClass* world = engine::world_class();
        world->vt->slot_44(world);
    }
}

// @gow1 000abd70 @gow1 000acadc  a new arrow: its object spawned at `pos` (dead at once when it cannot be), the
// shooter's +0xec word kept, its model part reset (identity, alpha 1), its trail, the velocity along `dir`
void arrow_construct(ArrowHandle* h, ArrowTemplate* t, u32 owner, Vec4 pos, Vec4 dir, f32 gravity, u32 target,
                     Vec4 aim) {
    h->vt = &g_game_handle_vt;
    h->flags = 0;
    be<u32> handle;
    engine::obj_handle_create(&handle, static_cast<engine::HandleTable*>(g_0053a6b4.get()), nullptr, h, 3);
    h->handle = handle;
    h->vt = &g_arrow_handle_vt;
    h->tmpl = t;
    Instance* in = engine::instance_from_name(t->go_name);
    h->instance = in;
    if (!in) {
        h->flags = u32(h->flags) | kHandleDead;
        return;
    }
    const f32 id[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
    for (u32 i = 0; i < 12; ++i) in->local.m[i] = id[i];
    set_row(&in->local, 3, pos);
    engine::node_touch(in);
    h->owner = owner;
    u32 team = 0;
    if (u32(hentry(owner)->handle) == owner && hentry(owner)->instance)
        team = fld<be<u32>>(hentry(owner)->instance.get(), 0xec);
    h->team = team;
    // NB the model part is not checked (every arrow object has one)
    engine::Node* part = model_part(in);
    const f32 pid[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    for (u32 i = 0; i < 16; ++i) part->local.m[i] = pid[i];
    engine::node_touch(part);
    engine::c13_part_set_alpha(reinterpret_cast<engine::C13Part*>(part), 1.0f);
    if (s8(t->trail_name[0]) != 0) {
        const Vec4 p = row(in->local, 3), up = row(in->local, 0);
        EffectHandle* e = effect_handle_alloc();
        effect_construct_named_up(e, t->trail_name, p, up, nullptr, -3);
        h->trail = s32(u32(e->flags)) >= 0 ? u32(e->handle) : 0u;
    } else {
        h->trail = 0;
    }
    const f32 v = h->tmpl->velocity;
    h->vel = Vec4{f32(dir.x) * v, f32(dir.y) * v, f32(dir.z) * v, f32(dir.w) * v};
    h->time = 0.0f;
    h->gravity = gravity;
    h->target = target;
    h->flags = 0;
    h->aim = aim;
}

// @gow1 000ac1dc  an arrow emitter fires its `count` arrows from `from` (at `joint`, else its aim joint, else its
// node), each from a random point of the muzzle disc and aimed at a random point of the accuracy sphere around:
// a homing arrow along the joint's forward row spread by up to half the spread angle; at a target its position
// + `aim` (moved on by `lead` over the flight time; NB the lead adds up from one arrow to the next) through the
// ballistic solution; else along `aim`. The arrows are made in `level`.
void arrow_emitter_fire(ArrowEmitterTemplate* em, engine::ObjClass* level, Instance* from, Instance* target,
                        Vec4 aim, Vec4 lead, s32 joint) {
    auto* t = static_cast<ArrowTemplate*>(vfs::template_instance(g_0053b618.get(), u16(s32(em->arrow_template)), true));
    f32 gravity = 0.0f;
    if (u32(t->flags) & kArrowGravity) gravity = t->gravity;
    engine::Model* model = from->model.get();
    const Mat4* src;
    if ((joint == -1 || !model) && (!em->aim_joint[0] || !model)) {
        src = &from->local;
        if (s16(from->joint) != -1) {
            if (u64(from->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(from, engine::g_xform_stamp);
            src = &from->world;
        }
    } else {
        if (joint == -1 || !model) joint = engine::model_find_joint(model, engine::name_hash(em->aim_joint, 0));
        if (u64(model->stamp) != u64(engine::g_xform_stamp)) engine::model_update(model, engine::g_xform_stamp);
        src = &model->world_joints.get()[joint];
    }
    f32 M[16];
    for (u32 i = 0; i < 16; ++i) M[i] = src->m[i];
    engine::ObjClass* world = engine::world_class();
    bool pushed = false;
    if (ptr<engine::ObjClass>(u32(world->vt->slot_48(world))) != level) {
        pushed = true;
        push_level(level);
    }
    f32 ax = aim.x, ay = aim.y, az = aim.z, aw = aim.w;
    const f32 lx = lead.x, ly = lead.y, lz = lead.z, lw = lead.w;
    for (s32 i = 0; i < s32(em->count);) {
        // a random point of the accuracy sphere
        const f32 r0 = engine::rng_next(&engine::g_rng) - 0.5f;
        const f32 a0 = engine::rng_next(&engine::g_rng) * 6.28318405151367f;
        const f32 z0 = r0 + r0;
        f32 q0 = 1.0f - z0 * z0;
        const f32 c0 = math::sin_cos(a0, 1);
        q0 = std::sqrt(q0);
        const f32 s0 = math::sin_cos(a0, 0);
        const f32 rad = f32(em->accuracy_radius) * 16.0f;
        const f32 acc_w = rad * 0.0f, acc_x = q0 * c0 * rad, acc_z = z0 * rad, acc_y = q0 * s0 * rad;
        // a random point of the muzzle disc (rows 0 and 1 of the aim matrix)
        f32 r1 = engine::rng_next(&engine::g_rng) - 0.5f;
        const f32 a1 = engine::rng_next(&engine::g_rng) * 6.28318405151367f;
        r1 = r1 + r1;
        r1 = 1.0f - r1 * r1;
        const f32 c1 = math::sin_cos(a1, 1);
        r1 = std::sqrt(r1);
        const f32 s1 = math::sin_cos(a1, 0);
        const f32 my = r1 * s1, mx = r1 * c1;
        const f32 muzzle = f32(em->muzzle_radius) * 16.0f;
        const f32 o1[4] = {M[4] * my, M[5] * my, M[6] * my, M[7] * my};
        const f32 o0[4] = {M[0] * mx, M[1] * mx, M[2] * mx, M[3] * mx};
        f32 dx, dy, dz, dw;
        u32 target_h = 0;
        if (f32(t->homing) != 0.0f) {
            const f32 half = f32(em->spread_angle) * 0.5f / 180.0f * 3.14159274101257f;
            const f32 tc = math::sin_cos(half, 1);
            const f32 k = math::sin_cos(half, 0) / tc;
            const f32 y = std::fma(o0[1], k, std::fma(o1[1], k, M[9]));
            const f32 x = std::fma(o0[0], k, std::fma(o1[0], k, M[8]));
            const f32 z = std::fma(o0[2], k, std::fma(o1[2], k, M[10]));
            const f32 w = std::fma(o0[3], k, std::fma(o1[3], k, M[11]));
            dx = x, dy = y, dz = z, dw = w;
            const f32 len = std::sqrt(std::fma(z, z, std::fma(x, x, y * y)));
            if (len != 0.0f) {
                const f32 inv = 1.0f / len;
                dz = z * inv;
                dx = x * inv;
                dy = y * inv;
            }
            if (target) target_h = first_live_handle(target);
        } else if (target) {
            const be<f32>* tp = &target->local.m[12];
            const f32 ey = (ay + f32(tp[1])) - M[13];
            const f32 ex = (ax + f32(tp[0])) - M[12];
            const f32 ez = (az + f32(tp[2])) - M[14];
            const f32 tt = std::sqrt(std::fma(ez, ez, std::fma(ex, ex, ey * ey))) / (f32(t->velocity) * 16.0f);
            aw = std::fma(lw, tt, aw);
            ax = std::fma(lx, tt, ax);
            ay = std::fma(ly, tt, ay);
            az = std::fma(lz, tt, az);
            const Vec4 to{acc_x + (ax + f32(tp[0])), acc_y + (ay + f32(tp[1])), acc_z + (az + f32(tp[2])),
                          acc_w + (aw + f32(tp[3]))};
            be<f32> out[4];
            arrow_aim(out, Vec4{M[12], M[13], M[14], M[15]}, to, t->velocity, gravity);
            dx = out[0], dy = out[1], dz = out[2], dw = out[3];
            target_h = first_live_handle(target);
        } else {
            dx = ax, dy = ay, dz = az, dw = aw;
            const f32 len = std::sqrt(std::fma(az, az, std::fma(ax, ax, ay * ay)));
            if (len != 0.0f) {
                const f32 inv = 1.0f / len;
                dz = az * inv;
                dx = ax * inv;
                dy = ay * inv;
            }
        }
        const u32 owner_h = first_live_handle(from);
        const Vec4 pos{std::fma(muzzle, o0[0], std::fma(muzzle, o1[0], M[12])),
                       std::fma(muzzle, o0[1], std::fma(muzzle, o1[1], M[13])),
                       std::fma(muzzle, o0[2], std::fma(muzzle, o1[2], M[14])),
                       std::fma(muzzle, o0[3], std::fma(muzzle, o1[3], M[15]))};
        const Vec4 at{ax + acc_x, ay + acc_y, az + acc_z, aw + acc_w};
        ++i;
        auto* h = static_cast<ArrowHandle*>(arrow_handle_alloc());
        arrow_construct(h, t, owner_h, pos, Vec4{dx, dy, dz, dw}, gravity, target_h, at);
        handle_register(h);
    }
    if (pushed) {
        world = engine::world_class();
        world->vt->slot_44(world);
    }
}

// @gow1 000acf48  (once, for a template with a concussion) the concussion goes off at the arrow: the arrow's
// matrix with its rows 0..2 the identity (the concussion's flag 8) or turned (rows 1, 2, 0)
void arrow_concuss(ArrowHandle* h) {
    if (u32(h->flags) & kArrowConcussed) return;
    if (s16(h->tmpl->concussion) <= 0) return;
    Instance* in = h->instance.get();
    const Mat4* src = &in->local;
    if (s16(in->joint) != -1) {
        if (u64(in->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(in, engine::g_xform_stamp);
        src = &in->world;
    }
    Mat4 m = *src;
    auto* conc = reinterpret_cast<u8*>(vfs::template_instance(g_00561ebc.get(), u16(s16(h->tmpl->concussion)), true));
    if (fld<be<u32>>(conc, 0x50) & 8) {
        const f32 id[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
        for (u32 i = 0; i < 12; ++i) m.m[i] = id[i];
    } else {
        const Vec4 r0 = row(m, 0), r1 = row(m, 1), r2 = row(m, 2);
        set_row(&m, 0, r1);
        set_row(&m, 1, r2);
        set_row(&m, 2, r0);
    }
    engine::ObjClass* c1 = g_006cffd0[1].get();
    void* lvl = c1->vt->slot_50(c1, reinterpret_cast<engine::ObjHdr*>(h->instance.get()));
    const u32 owner = h->owner;
    c1 = g_006cffd0[1].get();
    u8* lvl2 = static_cast<u8*>(c1->vt->slot_50(c1, reinterpret_cast<engine::ObjHdr*>(h->instance.get())));
    foe::concussion_burst(f32(s8(conc[0x2d])), owner, static_cast<engine::ObjClass*>(lvl),
                          ptr<engine::ObjClass>(u32(fld<be<u32>>(lvl2, 0x88))), conc, &m);
    h->flags = u32(h->flags) | kHandleDead | kArrowConcussed;
}

// @gow1 000ad208  the flight's segment test hit g_coll_hit (the new matrix is the query's +0x24): the shooter
// and creatures' soft parts are passed through; a deflecting hit (a blocking creature, a deflecting material)
// bounces the arrow (down / straight back / mirrored) for the rest of the step; water slows it; anything else
// plays the material's sound and effect, sticks the arrow in (into the creature's joint), and hurts the
// creature (or tells it it was hit while invulnerable)
void arrow_hit(ArrowHandle* h) {
    const engine::CollHit& hit = engine::g_coll_hit;
    Mat4* m = ptr<Mat4>(u32(engine::g_coll_query._10[5]));
    auto* hi = static_cast<Instance*>(hit.instance.get());
    Instance* root = nullptr;
    if (hi) {
        root = hi;
        while (u32(fld<be<u32>>(root, 0x18)) != 0) root = ptr<Instance>(u32(fld<be<u32>>(root, 0x18)));
    }
    const u32 oh = h->owner;
    Instance* own = u32(hentry(oh)->handle) == oh ? hentry(oh)->instance.get() : nullptr;
    void* creature = nullptr;
    bool hard = false;
    const u32 mat = hit.material;
    if (root) {
        if (root == own) return;
        if (fld<be<u32>>(root, 0xec) & 3) {
            const u32 ch = first_live_handle(root);
            if (!(ch & 0xe0000000) && u32(hentry(ch)->handle) == ch) {
                creature = hentry(ch)->obj.get();
                hard = creature && (mat_word(g_00539c40, mat) & 1);
            }
        }
    }
    f32 P[4] = {hit.point.x, hit.point.y, hit.point.z, hit.point.w};
    const f32 nx = hit.normal.x, ny = hit.normal.y, nz = hit.normal.z, nw = hit.normal.w;
    if (creature && !hard) return;
    bool deflect = false;
    if (creature && engine::vcall<u8*>(creature, 12)) {
        u8* ctl = engine::vcall<u8*>(creature, 12);
        gowc::foe::combat_refresh(reinterpret_cast<gowc::foe::CombatCtl*>(ctl));
        if (fld<be<u32>>(ctl, 0x4c)) deflect = s8(ptr<u8>(u32(fld<be<u32>>(ctl, 0x54)))[0x13]) == 1;
    }
    auto* mfx = reinterpret_cast<u8*>(
        vfs::template_instance(g_0053b180.get(), *ptr<be<u16>>(mat + addr_of(g_00539c60.get()) + 2), true));
    if (u32(h->flags) & kArrowUnderwater) {
        const s16 alt = fld<be<s16>>(mfx, 0x1c);
        if (alt != -1) mfx = reinterpret_cast<u8*>(vfs::template_instance(g_0053b180.get(), u16(alt), true));
    }
    if (!deflect && (fld<be<u32>>(mfx, 0x18) & 1) && (u32(h->tmpl->flags) & kArrowDeflect)) deflect = true;
    const Vec4 pv{P[0], P[1], P[2], P[3]};
    if (deflect) {
        set_row(m, 3, pv);
        arrow_play_sound(h, h->tmpl->block_sound);
        const u32 fl = h->tmpl->flags;
        be<f32>* v = &h->vel.x;
        if (fl & kArrowBlockDown) {
            f32 d = std::fma(nz, f32(v[2]), std::fma(nx, f32(v[0]), ny * f32(v[1])));
            d = d + d;
            v[0] = f32(v[0]) - nx * d, v[1] = f32(v[1]) - ny * d, v[2] = f32(v[2]) - nz * d, v[3] = f32(v[3]) - nw * d;
            arrow_move(h, m, 1.0f - f32(hit.t));
            const f32 vy = v[1], vx = v[0], vz = v[2];
            v[3] = 0.0f, v[0] = 0.0f, v[2] = 0.0f;
            v[1] = -std::sqrt(std::fma(vz, vz, std::fma(vx, vx, vy * vy)));
            h->flags = u32(h->flags) | kArrowDropped;
            arrow_move(h, m, 0.0f);
        } else if (fl & kArrowStraightBack) {
            v[1] = -f32(v[1]), v[2] = -f32(v[2]), v[3] = -f32(v[3]), v[0] = -f32(v[0]);
            h->owner = 0;
            arrow_move(h, m, 1.0f - f32(hit.t));
        } else {
            f32 d = std::fma(nz, f32(v[2]), std::fma(nx, f32(v[0]), ny * f32(v[1])));
            d = d + d;
            v[0] = f32(v[0]) - nx * d, v[1] = f32(v[1]) - ny * d, v[2] = f32(v[2]) - nz * d, v[3] = f32(v[3]) - nw * d;
            arrow_move(h, m, 1.0f - f32(hit.t));
        }
        return;
    }
    arrow_play_sound(h, h->tmpl->hit_sounds[mfx[0x21]]);
    const u16 hj = hit.joint;
    if (!hi) {
        // the level: the hit effect at the hit point (the arrow's rotation), the material's effect
        Mat4 l = h->instance->local;
        set_row(&l, 3, pv);
        arrow_hit_effect(h, &l, nullptr, -1);
        foe::mfx_contact_effect(1.0f, mfx, pv, row(*m, 2), ptr<engine::ObjClass>(u32(hit.group)), nullptr, -1);
        if (mat_word(g_00539c3c, mat) & 2) {
            // water: slowed once, the under-water trail
            if (u32(h->flags) & kArrowUnderwater) return;
            be<f32>* v = &h->vel.x;
            for (u32 i = 0; i < 4; ++i) v[i] = f32(v[i]) * 0.4f;
            h->flags = u32(h->flags) | kArrowUnderwater;
            stop_effect(h->trail);
            if (s8(h->tmpl->uw_trail_name[0]) != 0) {
                Instance* ai = h->instance.get();
                const Vec4 p = row(ai->local, 3), up = row(ai->local, 0);
                EffectHandle* e = effect_handle_alloc();
                effect_construct_named_up(e, h->tmpl->uw_trail_name, p, up, nullptr, -3);
                h->trail = s32(u32(e->flags)) < 0 ? 0u : u32(e->handle);
            } else {
                h->trail = 0;
            }
            return;
        }
        stop_effect(h->trail);
        set_row(m, 3, pv);
    } else {
        Mat4 l = h->instance->local;
        engine::Model* model = hi->model.get();
        s32 joint = s16(hj);
        if (joint == -1) {
            foe::mfx_contact_effect(1.0f, mfx, pv, row(*m, 2), ptr<engine::ObjClass>(u32(hit.group)), hi, -1);
        } else if (model) {
            if (fld<be<u32>>(hi, 0xec) & 0x80000) {
                Vec4 best{P[0], P[1], P[2], P[3]}, dir{};
                joint = s16(engine::model_bones_closest(model, pv, u32(joint), 4, &best, &dir));
                P[0] = best.x, P[1] = best.y, P[2] = best.z, P[3] = best.w;
            }
            P[3] = 1.0f;
            const Vec4 p1{P[0], P[1], P[2], P[3]};
            if (u64(model->stamp) != u64(engine::g_xform_stamp)) engine::model_update(model, engine::g_xform_stamp);
            l = model->world_joints.get()[joint];
            Mat4 inv;
            render::mat4_inverse_affine(&inv, &l);
            foe::mfx_contact_effect(1.0f, mfx, p1, row(*m, 2), ptr<engine::ObjClass>(u32(hit.group)), hi, joint);
            // the material's mark on the creature, in the joint's space (NB the first handle, live or not)
            u32 sh = 0;
            const u32 head = fld<be<u32>>(hi, 0xf4);
            if (head && u32(*ptr<be<u32>>(head)) != head) sh = *ptr<be<u32>>(u32(*ptr<be<u32>>(head)) + 8);
            const Vec4 ld = xform(-f32(m->m[8]), -f32(m->m[9]), -f32(m->m[10]), -f32(m->m[11]), inv);
            const Vec4 lp = xform(P[0], P[1], P[2], P[3], inv);
            foe::mfx_blood(mfx, sh, s16(joint), ld, lp);
            // the arrow sticks in: its matrix relative to the joint, attached to it
            set_row(m, 3, p1);
            Mat4 out;
            render::mat4_mul(&out, m, &inv);
            Instance* ai = h->instance.get();
            ai->local = out;
            engine::node_touch(ai);
            engine::instance_attach(hi, h->instance.get(), s16(joint));
        }
        const Vec4 p2{P[0], P[1], P[2], P[3]};
        set_row(&l, 3, p2);
        arrow_hit_effect(h, &l, hi, joint);
        set_row(m, 3, p2);
        bool told = true;   // the creature is told (message 0x3fc) instead of damaged
        if (creature && engine::vcall<u8*>(creature, 12)) {
            u8* ctl = engine::vcall<u8*>(creature, 12);
            if (fld<be<u32>>(ctl, 0x4c) && u32(fld<be<u32>>(ctl, 0x98)) != u32(s32(render::g_video.frame))) {
                fld<be<u32>>(ctl, 0x98) = u32(s32(render::g_video.frame));   // (0x6d09ac)
                gowc::foe::combat_events_update(reinterpret_cast<gowc::foe::CombatCtl*>(ctl));
            }
            const bool invulnerable = (fld<be<u32>>(ctl, 0x1ac) & 2) || ::gowc::game::game_var0();
            told = invulnerable && !(u32(h->tmpl->flags) & kArrowIgnoreInvulnerable);
            if (!told) {
                arrow_concuss(h);
                const u32 o = h->owner;
                if (!(o & 0xe0000000) && u32(hentry(o)->handle) == o && hentry(o)->obj &&
                    s32(fld<be<s32>>(hentry(o)->obj.get(), 0x160)) < 0)
                    gowc::foe::player_hit_count(ptr<void>(u32(g_player_obj)));
                ArrowTemplate* tp = h->tmpl.get();
                magic::lightning_flash_start(s16(s32(tp->fog_template)), s16(s32(tp->bright_filter)),
                                             s16(s32(tp->dark_filter)), s16(s32(tp->flash_freq)), tp->fog_flash_time);
                u8* ctl2 = engine::vcall<u8*>(creature, 12);
                tp = h->tmpl.get();
                const f32 dealt = gowc::foe::combat_hit_by(reinterpret_cast<gowc::foe::CombatCtl*>(ctl2), f32(s16(tp->damage)),
                                                          s32(tp->context), -1,
                                                          reinterpret_cast<const be<u16>*>(&tp->impulses[0]),
                                                          h->vel, s32(h->team), 2);
                const u32 di = u32(s64(dealt));
                auto* cin = ptr<engine::Instance>(u32(fld<be<u32>>(creature, 4)));
                game::script_event_post(0x40f, di, u32(s64(f32(fld<be<f32>>(creature, 0x164)))), 0, cin);
                if (own && (fld<be<u32>>(own, 0xec) & 1))
                    game::script_event_post(0x3fc, di, u32(s64(f32(fld<be<f32>>(creature, 0x164)))), 0,
                                ptr<engine::Instance>(u32(fld<be<u32>>(creature, 4))));
                const s16 mr = h->tmpl->mfx_template;
                if (mr != 0) {
                    void* hm = vfs::template_instance(g_0053b180.get(), u16(mr), true);
                    void* ci = ptr<void>(u32(fld<be<u32>>(creature, 4)));
                    engine::ObjClass* c1 = g_006cffd0[1].get();
                    u8* lvl = static_cast<u8*>(c1->vt->slot_50(c1, static_cast<engine::ObjHdr*>(ci)));
                    foe::mfx_contact_effect(1.0f, static_cast<u8*>(hm), p2, Vec4{-nx, -ny, -nz, -nw},
                                            ptr<engine::ObjClass>(u32(fld<be<u32>>(lvl, 0x88))), static_cast<Instance*>(ci), joint);
                }
            }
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
            msg.damage = s32(s16(h->tmpl->damage));
            msg.a = 0;
            msg.b = 0;
            msg.owner = u32(h->owner);
            engine::message_post(g_006cffd0[21].get(), root, &msg);
        }
        stop_effect(h->trail);
    }
    h->flags = u32(h->flags) | kArrowStuck;
    h->time = 0.0f;
}

// @gow1 000ae594  (GameHandleVt::update) a stuck arrow fades over its stuck time (no fade with a concussion)
// and then goes (its concussion first); a flying one ends after its life span, falls (half gravity under
// water), turns towards a live target (homing), moves and tests the segment it moved along (in the first 0.1
// s also backwards), and drags its trail along
void arrow_update(ArrowHandle* h) {
    Instance* in = h->instance.get();
    if (!in) return;
    const f32 t = f32(h->time) + f32(g_0052b750);
    h->time = t;
    if (u32(h->flags) & kArrowStuck) {
        engine::Node* part = model_part(in);
        ArrowTemplate* tp = h->tmpl.get();
        f32 now = t;
        if (s16(tp->concussion) <= 0) {
            const f32 stuck = tp->stuck_time;
            f32 a;
            if (!(stuck > 0.0f)) {
                a = 1.0f;
            } else {
                a = (stuck - t) / stuck;
                if (!(a > 0.0f)) a = 0.0f;
                else if (!(a < 1.0f)) a = 1.0f;
            }
            engine::c13_part_set_alpha(reinterpret_cast<engine::C13Part*>(part), a);
            tp = h->tmpl.get();
            now = h->time;
        }
        if (now > f32(tp->stuck_time)) {
            arrow_concuss(h);
            h->flags = u32(h->flags) | kHandleDead;
        }
        return;
    }
    if (t > f32(h->tmpl->life_span)) {
        h->flags = u32(h->flags) | kHandleDead;
        stop_effect(h->trail);
        return;
    }
    Mat4 m = in->local;
    const f32 ox = m.m[12], oy = m.m[13], oz = m.m[14], ow = m.m[15];
    const f32 g = (u32(h->flags) & kArrowUnderwater) ? f32(h->gravity) * -0.5f : -f32(h->gravity);
    const f32 dt = g_0052b750;
    const f32 zdt = dt * 0.0f;
    be<f32>* v = &h->vel.x;
    v[1] = std::fma(g, dt, f32(v[1]));
    v[3] = zdt + f32(v[3]);
    v[0] = zdt + f32(v[0]);
    v[2] = zdt + f32(v[2]);
    const u32 tg = h->target;
    ArrowTemplate* tp = h->tmpl.get();
    if (u32(hentry(tg)->handle) == tg && hentry(tg)->instance && f32(tp->homing) > 0.0f) {
        const be<f32>* tpos = &hentry(tg)->instance->local.m[12];
        f32 ey = (f32(h->aim.y) + f32(tpos[1])) - oy;
        f32 ex = (f32(h->aim.x) + f32(tpos[0])) - ox;
        f32 ez = (f32(h->aim.z) + f32(tpos[2])) - oz;
        const f32 len = std::sqrt(std::fma(ez, ez, std::fma(ex, ex, ey * ey)));
        if (len != 0.0f) {
            const f32 inv = 1.0f / len;
            ez *= inv;
            ex *= inv;
            ey *= inv;
        }
        const f32 ew = (f32(h->aim.w) + f32(tpos[3])) - ow;
        const f32 sp = tp->velocity, hm = tp->homing;
        v[0] = std::fma(hm * (sp * ex) * 10.0f, dt, f32(v[0]));
        v[2] = std::fma(hm * (ez * sp) * 10.0f, dt, f32(v[2]));
        v[1] = std::fma(hm * (ey * sp) * 10.0f, dt, f32(v[1]));
        v[3] = std::fma(hm * (ew * sp) * 10.0f, dt, f32(v[3]));
        // back to the arrow's speed
        f32 vx = v[0], vy = v[1], vz = v[2];
        const f32 vw = v[3];
        const f32 l = std::sqrt(std::fma(vz, vz, std::fma(vx, vx, vy * vy)));
        if (l != 0.0f) {
            const f32 inv = 1.0f / l;
            vz *= inv;
            vx *= inv;
            vy *= inv;
        }
        const f32 s = h->tmpl->velocity;
        v[3] = s * vw, v[0] = s * vx, v[1] = s * vy, v[2] = s * vz;
    }
    arrow_move(h, &m, 1.0f);
    engine::CollQuery& q = engine::g_coll_query;
    q._00 = ((u32(h->flags) & kArrowDropped) ? 0u : 0x80003u) + 0xff94e00cu;
    q.mask = 0xd330040;
    q.report = arrow_hit_report;
    q.flags = 2;
    q._10[3] = 0;
    q._10[4] = addr_of(h);
    q._10[0] = 0, q._10[1] = 0, q._10[2] = 0;
    q._10[5] = addr_of(&m);
    const Vec4 from{ox, oy, oz, ow};
    const Vec4 to{m.m[12], m.m[13], m.m[14], m.m[15]};
    if (gowc::engine::level_hit_segment(static_cast<gowc::engine::ObjClass*>(g_00563984.get()), from, to)) arrow_hit(h);
    else if (f32(h->time) < 0.1f && gowc::engine::level_hit_segment(static_cast<gowc::engine::ObjClass*>(g_00563984.get()), to, from)) arrow_hit(h);
    Instance* ai = h->instance.get();
    // (the instance's +0xb0 record's +0xb0 word set: the arrow stays put)
    if (u32(fld<be<u32>>(ptr<void>(u32(fld<be<u32>>(ai, 0xb0))), 0xb0)) != 0) return;
    const u32 tr = h->trail;
    if (u32(hentry(tr)->handle) == tr && hentry(tr)->obj) {
        auto* e = static_cast<EffectHandle*>(hentry(tr)->obj.get());
        if (Instance* ti = e->instance.get()) {
            ti->local = m;
            engine::node_touch(ti);
            effect_set_velocity(e, h->vel);
            ai = h->instance.get();
        }
    }
    ai->local = m;
    engine::node_touch(ai);
}

}  // namespace gowc::orb
