// SuperMedo God of War Collection PC - decompiled GOW1: the "Breakable" behaviour (create 0xdf290, enter
// 0xdf1a8; states 0x36250c..0x362f90).
// A Breakable keeps a small break-state record (+0x04, init 0x4f4f0), a root state and five child states;
// it starts in the first one.
#include "gow1/core/behavior_types.h"
#include "gow1/engine/c13_part.h"
#include "gow1/engine/collision.h"
#include "gow1/engine/coll_query.h"
#include "gow1/engine/instance.h"
#include "gow1/engine/model.h"
#include "gow1/foe/spawn_handler.h"
#include "gow1/orb/health_orb.h"
#include "gow1/render/view.h"
#include "gow1/engine/object.h"
#include "gow1/foe/combat_ctl.h"
#include "gow1/vfs/tweak_template.h"
#include "gow1/game/hfsm.h"
#include "gow1/game/script_entities.h"
#include "gow1/mem/heap.h"
#include <cmath>

extern "C" {
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053b63c;   // the OrbEmitter template (game_templates.cpp)
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053ad48;   // the Bonus template (game_templates.cpp)
extern gowc::be<gowc::f32> g_0052b750;                   // the frame step (60ths)
extern gowc::be<gowc::u32> g_player_obj;                 // 0x53ad38 the player (player.cpp)
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053a09c;   // the Brkb template (+8 of 0x53a094)
extern gowc::bep<void> g_00563984;                       // the collision world
extern gowc::bep<void> g_0053a6b4;                       // the object handle table (level_loader.cpp)
}

namespace gowc::game {
void instance_children_switch(engine::Instance* in, u32 mode, u32 cls, u32 kind);   // 0x1d21c script_handlers.cpp
void player_combo_reward(vfs::TemplateInstance* t);                                  // 0x72898 player_frame.cpp
struct PlayerCtl;
void player_stat_give(PlayerCtl* p, s32 stat, u32 arg);                              // 0x74994 player_frame.cpp
u8* level_perm_or_innermost();                                                       // 0x36de8 level_loader.cpp
void rumble_start(s32 ref, u32 keep);                                                // 0xb57f8 force_feedback.cpp
}

namespace gowc::foe {
// the shared child-state exit (foe/enemy1.cpp; 0x362518 and its copies)
void enemy1_child_exit(engine::HfsmState* self, engine::HfsmState* next, engine::Hfsm* h, engine::HfsmMsg* msg);
}

namespace gowc::engine {
struct HandleTable;
be<u32>* obj_handle_create(be<u32>* out, HandleTable* t, Instance* in, void* obj, u32 kind);   // 0x66600 actor.cpp
struct HandleNode {   // the ring of an instance's handles (Instance::_f4)
    bep<HandleNode> next;   // 0x00
    bep<HandleNode> prev;   // 0x04
    be<u32> handle;         // 0x08
};
}  // namespace gowc::engine
namespace gowc::foe {
void handle_release(engine::HandleTable* t, u32 handle);   // 0x664b4 actor_util.cpp
}
namespace gowc::engine {
struct PushPullData;
PushPullData* push_pull_data(Hfsm* h);   // 0xe052c push_pull.cpp (0xdf194 the same code)

// the break-state record at Breakable +0x04
struct BreakRecord {
    be<f32> centre[4];            // 0x00 the model's first bounding sphere: x, y, z, radius (break_record_start)
    be<f32> radius;               // 0x10 the largest bounding sphere radius
    be<u32> _14;                  // 0x14 the falling pieces (BreakPieces, from g_break_piece_pool; 0: none)
    bep<vfs::TemplateInstance> tmpl;   // 0x18 the Brkb template entry
    bep<Instance> owner;          // 0x1c the instance
    bep<Obj> piece;               // 0x20 its first class 17 child whose +0x48 object's slot 2 says 0
    be<f32> time;                 // 0x24 seconds since it broke (0 at the start)
    be<f32> _28;                  // 0x28 the entry's +0x18
    u8 broken;                    // 0x2c 1: it came back already broken (its level's record had it)
    u8 _2d;                       // 0x2d 1 once the template's stat (+0x16) was given
    u8 always_on;                 // 0x2e low byte of g_script_entity_lists._f8 (0x539594) at creation
    u8 _2f;
    be<u32> _30;                  // 0x30 0; set by message 0x415 (its word)
};
GOWC_SIZE(BreakRecord, 0x34);

struct Breakable : Behaviour {
    BreakRecord rec;              // 0x04
    HfsmState root;               // 0x38
    HfsmChildState states[5];     // 0x3c the first one is entered
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(Breakable, root, 0x38);
GOWC_OFFSET(Breakable, states, 0x3c);
#pragma clang diagnostic pop
GOWC_SIZE(Breakable, 0x64);

// Clears bit 0 of the flags (+0xf0) of class 1's current object (manager +0xd8) and resets the record.
// @gow1 0004f4f0 @gow1 0004f2b0
void break_record_init(BreakRecord* r) {
    auto* mgr = reinterpret_cast<u8*>(g_006cffd0[1].get());
    if (u8* cur = *reinterpret_cast<bep<u8>*>(mgr + 0xd8)) {
        auto* f = reinterpret_cast<be<u32>*>(cur + 0xf0);
        *f = u32(*f) & ~1u;
    }
    r->tmpl = nullptr;
    r->always_on = u8(u32(game::g_script_entity_lists._f8));
    r->owner = nullptr;
    r->_30 = 0;
    r->_14 = 0;
    r->piece = nullptr;
}

namespace {
// the instance's class 15 child (its model part), or null
u8* model_part_of(Instance* in) {
    void* link = in->children[child_slot(15)].get();
    return link ? reinterpret_cast<u8*>(obj_from_link(link)) : nullptr;
}
f32 rdf(const u8* p, u32 off) { return f32(*reinterpret_cast<const be<f32>*>(p + off)); }
u32 rdw(const u8* p, u32 off) { return u32(*reinterpret_cast<const be<u32>*>(p + off)); }
}  // namespace

// The model part keeps `count` (+0xe4) bounding spheres of 0x14 bytes from +0x124 (+4 radius, +8 x y z).
// @gow1 0004e650  the largest sphere radius (0 without a model part)
f32 instance_bound_radius(Instance* in) {
    f32 r = 0.0f;
    u8* m = model_part_of(in);
    if (!m) return r;
    const s32 n = s32(rdw(m, 0xe4));
    if (n <= 0) return r;
    for (s32 i = 0; i < n; ++i) {
        const f32 v = rdf(m, 0x128 + i * 0x14);
        if (!(r > v)) r = v;
    }
    return r;
}

// @gow1 0004e6c8  the first sphere (x, y, z, radius); the model data's own when its flags (+0x20) have bit 4
void instance_bound_sphere(Vec4* out, Instance* in) {
    u8* m = model_part_of(in);
    if (!m) {
        out->w = 0.0f;
        out->x = 0.0f;
        out->y = 0.0f;
        out->z = 0.0f;
        return;
    }
    const u8* s = m + 0x124;
    const u8* data = ptr<u8>(rdw(ptr<u8>(rdw(m, 0xe8)), 0));
    if (rdw(data, 0x20) & 0x10) s = data + (rdw(data, 8) + 5) * 4 + 0x3c;
    out->w = rdf(s, 4);
    out->x = rdf(s, 8);
    out->y = rdf(s, 0xc);
    out->z = rdf(s, 0x10);
}

// @gow1 0004ef38  the record set up for the instance: its kind flags, its bounding sphere, a handle, the Brkb
// entry `entry`; one its level's record kept as broken stays broken (1 in +0x2c, the entry added back);
// otherwise its animation back at 0 (and stopped), the first intact piece (class 17) active, the actor
// collision handler on it, its particle part's colours and alpha reset
void break_record_start(BreakRecord* r, Hfsm* h, s32 entry) {
    r->owner = h->obj.owner.get();
    auto& kind = *reinterpret_cast<be<u32>*>(&r->owner->children[13]);
    kind = u32(kind) | 0x80100000u;
    Vec4 c;
    instance_bound_sphere(&c, r->owner.get());
    r->centre[0] = f32(c.x);
    r->centre[1] = f32(c.y);
    r->centre[2] = f32(c.z);
    r->centre[3] = f32(c.w);
    r->radius = instance_bound_radius(r->owner.get());
    be<u32> handle;
    obj_handle_create(&handle, static_cast<HandleTable*>(g_0053a6b4.get()), r->owner.get(), r, 2);
    vfs::TemplateInstance* t = vfs::template_instance(g_0053a09c.get(), u16(entry), true);
    const u8* tb = reinterpret_cast<const u8*>(t);
    r->tmpl = t;
    r->piece = nullptr;
    r->_28 = rdf(tb, 0x18);
    r->time = 0.0f;
    r->_2d = 0;
    r->broken = 0;
    if (u16(*reinterpret_cast<const be<u16>*>(tb + 0x14)) == 0 && r->always_on == 0 &&
        game::saved_broken_take(r->owner.get())) {
        r->broken = 1;
        game::saved_broken_add(r->owner.get());
        return;
    }
    if (void* link = r->owner->children[child_slot(3)].get()) {
        if (Obj* anim = obj_from_link(link)) {
            anim_player_seek(anim, 0.0f);
            *reinterpret_cast<be<f32>*>(reinterpret_cast<u8*>(anim) + 0x3c) = 0.0f;
            if (u16(anim->state) & kObjStateActive) {
                ObjClass* cls = obj_class_of(anim);
                cls->vt->deactivate(cls, anim);
            }
        }
    }
    for (void* link = r->owner->children[child_slot(17)].get(); link;) {
        Obj* o = obj_from_link(link);
        r->piece = o;
        void* part = ptr<void>(rdw(reinterpret_cast<const u8*>(o), 0x48));
        if (vcall<s32>(part, 2) == 0) break;
        r->piece = nullptr;
        link = static_cast<bep<void>*>(link)->get();
    }
    Obj* piece = r->piece.get();   // (the PS3 code assumes one was found)
    if (!(u16(piece->state) & kObjStateActive)) {
        ObjClass* cls = obj_class_of(piece);
        cls->vt->activate(cls, piece);
    }
    CollHandler ch{};
    ch.flags = 0x303;
    ch.callback = bfn<s32()>::to_addr(foe::combat_collision_report);
    ch.object = ptr<u8>(addr_of(r->owner.get()));
    ch._20 = addr_of(r);
    coll_handler_set(g_00563984.get(), &ch);
    if (void* link = r->owner->children[child_slot(15)].get()) {
        if (auto* p = reinterpret_cast<C13Part*>(obj_from_link(link))) {
            c13_part_reset_colours(p);
            c13_part_set_alpha(p, 1.0f);
        }
    }
    r->owner->_f8 = -1;
}

// @gow1 00362758  the root: message 0x415 sets the record's +0x30 from its word; nothing else is taken
HfsmState* breakable_root_handle(HfsmState*, Hfsm* h, HfsmMsg* msg) {
    auto* b = static_cast<Breakable*>(h->behaviour.get());
    if (u16(*reinterpret_cast<const be<u16>*>(msg)) != 0x415) return nullptr;
    b->rec._30 = u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(msg) + 4));
    return nullptr;
}

// @gow1 00362514  the root's exit (nothing)
void breakable_root_exit(HfsmState*, HfsmState*, Hfsm*, HfsmMsg*) {}

// @gow1 00362e2c  the first state: on 0x7c, or on a frame (0x64) once the instance is active, the record is
// started from the behaviour's data and the second state follows; the rest goes to the root
HfsmState* breakable_wait_handle(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    auto* b = static_cast<Breakable*>(h->behaviour.get());
    const u16 what = u16(*reinterpret_cast<const be<u16>*>(msg));
    HfsmState* parent = static_cast<HfsmChildState*>(self)->parent.get();
    if (what == 0x7c || (what == 0x64 && (u16(h->obj.owner->state) & kObjStateActive))) {
        HfsmState* cur = h->state.get();
        cur->vt->exit(cur, self, h, msg);
        const s32 entry = *reinterpret_cast<const be<s32>*>(push_pull_data(h));
        break_record_start(&b->rec, h, entry);
        return reinterpret_cast<HfsmState*>(reinterpret_cast<u8*>(parent) + 0xc);
    }
    return parent->vt->handle(parent, h, msg);
}

mem::Pool* g_break_piece_pool;   // @gow1 0053a098 the records' +0x14 objects

// @gow1 0004ed70
void break_piece_free(void* p) { mem::pool_free(g_break_piece_pool, p); }

// @gow1 0004f53c @gow1 0004f5fc  the record let go: its +0x14 object freed, the instance's first kind 2 handle (the one
// break_record_start made) released
void break_record_release(BreakRecord* r) {
    if (void* p = ptr<void>(u32(r->_14))) {
        break_piece_free(p);
        r->_14 = 0;
    }
    if (Instance* in = r->owner.get()) {
        if (auto* ring = static_cast<HandleNode*>(in->_f4.get())) {
            for (HandleNode* n = ring->next.get(); n != ring; n = n->next.get()) {
                if ((u32(n->handle) & 0xe0000000u) != 0x40000000u) continue;
                if (u32(n->handle)) foe::handle_release(static_cast<HandleTable*>(g_0053a6b4.get()), n->handle);
                break;
            }
        }
        r->owner = nullptr;
    }
}

// ---- breaking (0x4e774-0x50d68)

namespace {
const u8* tmpl_of(const BreakRecord* r) { return reinterpret_cast<const u8*>(r->tmpl.get()); }
s16 tmpl_s16(const BreakRecord* r, u32 off) { return s16(*reinterpret_cast<const be<s16>*>(tmpl_of(r) + off)); }
f32 tmpl_f32(const BreakRecord* r, u32 off) { return f32(*reinterpret_cast<const be<f32>*>(tmpl_of(r) + off)); }

// a 0x14-byte instance message with only its id (and word +4) set
struct BreakMsg {
    be<u16> id;
    u8 _02[2];
    be<u32> word;
    be<u32> _08, _0c, _10;
};
static_assert(sizeof(BreakMsg) == 0x14);
void post(Instance* to, u16 id, u32 word = 0) {
    BreakMsg m{};
    m.id = id;
    m.word = word;
    message_post(g_006cffd0[0x15].get(), to, &m);
}

// the object handle table's entry for `h` ({handle, instance, object}, 12 bytes from +8)
u8* handle_entry(u32 h) { return static_cast<u8*>(g_0053a6b4.get()) + 8 + (h & 0x1ff) * 12; }
}  // namespace

// @gow1 0004e774  every bounding sphere of the model part given radius `r`
void instance_bound_radius_set(Instance* in, f32 r) {
    u8* m = model_part_of(in);
    if (!m) return;
    for (s32 i = 0; i < s32(rdw(m, 0xe4)); ++i) *reinterpret_cast<be<f32>*>(m + 0x128 + i * 0x14) = r;
}

// @gow1 0004e7dc  the first bounding sphere set (x, y, z, radius in w): the model data's own when its flags
// (+0x20) have bit 4 (instance_bound_sphere's mirror)
void instance_bound_sphere_set(Instance* in, Vec4 c) {
    u8* m = model_part_of(in);
    if (!m) return;
    u8* s = m + 0x124;
    u8* data = ptr<u8>(rdw(ptr<u8>(rdw(m, 0xe8)), 0));
    if (rdw(data, 0x20) & 0x10) s = data + (rdw(data, 8) + 5) * 4 + 0x3c;
    *reinterpret_cast<be<f32>*>(s + 4) = f32(c.w);
    *reinterpret_cast<be<f32>*>(s + 8) = f32(c.x);
    *reinterpret_cast<be<f32>*>(s + 0xc) = f32(c.y);
    *reinterpret_cast<be<f32>*>(s + 0x10) = f32(c.z);
}

// @gow1 0004eaa4  the instance told it can be hit (0x3f9)
void break_record_hit_notify(BreakRecord* r) { post(r->owner.get(), 0x3f9); }

// @gow1 0004eafc  a hit of `damage` (heavy: the second set of entries): the health (+0x28) goes down; at 0 the
// instance hears 0x3f1 (word 1), its OrbEmitter entry (+0x24 / +0x26, -1: none) gives orbs at its place
// unless the handler that spawned it (a kind 0 handle at +0x30) already has its count, and its Bonus entry
// (+0x28 / +0x2a) gives the player its combo reward
void break_record_hit(BreakRecord* r, f32 damage, s32 heavy) {
    r->_28 = f32(r->_28) - damage;
    if (f32(r->_28) > 0.0f) return;
    post(r->owner.get(), 0x3f1, 1);
    const s32 emitter = tmpl_s16(r, heavy ? 0x26 : 0x24);
    if (emitter >= 0) {
        bool skip = false;
        const u32 h = u32(r->_30);
        if ((h & 0xe0000000u) == 0) {
            u8* e = handle_entry(h);
            if (u32(*reinterpret_cast<be<u32>*>(e)) == h) {
                if (u8* obj = ptr<u8>(u32(*reinterpret_cast<be<u32>*>(e + 8)))) {
                    auto* in = ptr<Instance>(u32(*reinterpret_cast<be<u32>*>(obj + 4)));
                    if (game::LevelScriptObj* sh = game::script_instance_handler(in))
                        skip = foe::spawn_handler_count_reached(sh) != 0;
                }
            }
        }
        if (!skip) {
            auto* em = static_cast<orb::OrbEmitterTemplate*>(vfs::template_instance(g_0053b63c.get(), u16(emitter), true));
            Mat4 m;
            instance_model_matrix(&m, r->owner.get());
            Vec4 at{m.m[12], m.m[13], m.m[14], m.m[15]};
            orb::orb_emitter_spawn(em, r->owner.get(), at, at, 0);
        }
    }
    const s32 reward = tmpl_s16(r, heavy ? 0x2a : 0x28);
    if (reward < 0) return;
    game::player_combo_reward(vfs::template_instance(g_0053ad48.get(), u16(reward), true));
}

// @gow1 0004f6bc  the breakable hit by an attacker (combat contact on a kind-2 handle owner; `attacker` the
// actor of the attacker's first handle): unless the attacker has no combat control or is the breakable's own
// instance owner (+0xb0), the attacker's playing move is looked up against the breakable's first 0x40000000
// handle (0 when none): a hit takes its damage (+0x19) and is noted (counted when the Brkb entry's +0x2c
// has bit 2); without one, an attacker whose instance and creature both have flag 0x80000 breaks it at once
// (damage 1000) when faster than its soldier template's +0x214 (x16), with the template's rumble (+0x210)
// when the entry has bit 2. Always 0xb.
u32 breakable_attacked(BreakRecord* r, u8* attacker, s32 kind) {
    auto* ctl = vcall<foe::CombatCtl*>(attacker, 12);
    const u32 att_inst = u32(*reinterpret_cast<be<u32>*>(attacker + 4));
    if (!ctl) return 0xb;
    Instance* owner = r->owner.get();
    if (u32(owner->_b0) == att_inst) return 0xb;
    u32 victim = 0;
    if (auto* head = static_cast<HandleNode*>(owner->_f4.get())) {
        for (HandleNode* n = head->next.get(); n != head; n = n->next.get()) {
            if ((u32(n->handle) & 0xe0000000u) == 0x40000000u) {
                victim = u32(n->handle);
                break;
            }
        }
    }
    const auto tmpl_flags = [r] { return u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(r->tmpl.get()) + 0x2c)); };
    if (const foe::CombatHitEvent* e = foe::combat_hit_event(ctl, victim, kind)) {
        break_record_hit(r, f32(s64(e->damage)), 0);
        foe::combat_note_hit(ctl, victim, e);
        if (tmpl_flags() & 2) foe::combat_count_hit(ctl);
        return 0xb;
    }
    if (!(u32(*ptr<be<u32>>(att_inst + 0xec)) & 0x80000)) return 0xb;
    if (!(u32(*reinterpret_cast<be<u32>*>(attacker + 0x2c0)) & 0x80000)) return 0xb;
    const auto* v = reinterpret_cast<const be<f32>*>(attacker + 0xd8);
    const f32 vx = v[0], vy = v[1], vz = v[2];
    const u8* data = ptr<u8>(u32(*ptr<be<u32>>(u32(*reinterpret_cast<be<u32>*>(attacker + 0x2fc)) + 8)));
    const f32 speed = std::sqrt(std::fmaf(vz, vz, std::fmaf(vx, vx, vy * vy))) * 0.0625f;
    if (!(speed > f32(*reinterpret_cast<const be<f32>*>(data + 0x214)))) return 0xb;
    break_record_hit(r, 1000.0f, 0);
    if (tmpl_flags() & 2) {
        const u8* d2 = ptr<u8>(u32(*ptr<be<u32>>(u32(*reinterpret_cast<be<u32>*>(attacker + 0x2fc)) + 8)));
        game::rumble_start(s32(*reinterpret_cast<const be<s32>*>(d2 + 0x210)), 0);
    }
    return 0xb;
}

// @gow1 0004f8f4  done with: the pieces freed; unless the instance was a script one (removed at once), by the
// template's kind (+0x14): 1 and 2 put the bounding spheres back and let the instance's definition go, 3 also
// first deactivates and destroys its class 4 objects, any other marks the instance kill | destroy
void break_record_finish(BreakRecord* r) {
    if (void* p = ptr<void>(u32(r->_14))) {
        break_piece_free(p);
        r->_14 = 0;
    }
    if (game::script_instance_remove(r->owner.get())) return;
    const s16 kind = tmpl_s16(r, 0x14);
    if (kind == 3) {
        Instance* in = r->owner.get();
        for (void* link = in->children[child_slot(4)].get(); link;) {
            Obj* o = obj_from_link(link);
            link = static_cast<bep<void>*>(link)->get();
            ObjClass* c = obj_class_of(o);
            if (u16(o->state) & kObjStateActive) c->vt->deactivate(c, o);
            c = obj_class_of(o);
            c->vt->destroy(c, o);
        }
    } else if (kind < 1 || kind > 2) {
        r->owner->state = u16(u16(r->owner->state) | 3);
        return;
    }
    instance_bound_radius_set(r->owner.get(), f32(r->radius));
    Vec4 c{r->centre[0], r->centre[1], r->centre[2], r->centre[3]};
    instance_bound_sphere_set(r->owner.get(), c);
    instance_def_release(r->owner.get());
}

// @gow1 0004ee58  the piece pool (0xc10-byte blocks, 4 to a chunk) made in the permanent / innermost level's
// heap when there is none
void break_piece_pool_make() {
    if (g_break_piece_pool) return;
    u8* lvl = game::level_perm_or_innermost();
    g_break_piece_pool = mem::pool_create(ptr<mem::Heap>(rdw(lvl, 0x74)), 0xc10, 4, 0, 0x10);
}

// @gow1 0004eec8  a block from the piece pool (made first when needed); the size is not used
void* break_piece_alloc(u32) {
    if (!g_break_piece_pool) break_piece_pool_make();
    return mem::pool_alloc(g_break_piece_pool);
}

// a falling piece: one leaf joint of the broken model
struct BreakPiece {
    be<f32> pos[4];               // 0x00 its place in the world (w 1)
    be<f32> vel[4];               // 0x10 per second (w 1 at the start)
    bep<Mat4> local;              // 0x20 its joint's local matrix (written while it falls)
    be<s32> joint;                // 0x24
    be<f32> _28;                  // 0x28 9.82 (not read here)
    be<u32> flags;                // 0x2c bit 0: still on its animation (else it falls)
};
static_assert(sizeof(BreakPiece) == 0x30);
struct BreakPieces {
    BreakPiece p[64];             // 0x000
    be<s32> count;                // 0xc00
};

// @gow1 0004fb20 @gow1 0004f2fc  one piece for each leaf joint (no child) from the root joint's first child on, at its
// joint's world place, still, on its animation
void break_pieces_init(BreakPieces* ps, Instance* in) {
    Model* m = in->model.get();
    ps->count = 0;
    for (s32 j = s16(m->joints.get()[u16(m->root_joint)].child); j < s32(u16(m->num_joints)); ++j) {
        if (s16(m->joints.get()[j].child) != -1) continue;
        BreakPiece* p = &ps->p[s32(ps->count)];
        if (u64(m->stamp) != u64(g_xform_stamp)) model_update(m, g_xform_stamp);
        const Mat4& w = m->world_joints.get()[j];
        p->pos[0] = w.m[12];
        p->pos[1] = w.m[13];
        p->pos[2] = w.m[14];
        p->pos[3] = w.m[15];
        p->vel[0] = 0.0f;
        p->vel[1] = 0.0f;
        p->vel[2] = 0.0f;
        p->vel[3] = 1.0f;
        p->local = &m->local_joints.get()[j];
        p->joint = j;
        p->flags = 1;
        p->_28 = 9.82f;
        ps->count = s32(ps->count) + 1;
    }
}

// @gow1-inline 00050698 @gow1-inline 0005071c @gow1-inline 0005076c @gow1-inline 00050a94  (blocks of
// 0x50598 the function table splits off; they are its loop and its tail)
// @gow1 00050598  the pieces' frame. One on its animation follows its joint (its speed from the move) until a
// segment from 1.6 above it down to 16 below the joint finds ground more than 1.6 off the root's height (or
// none where the root is that far above): then it falls. A falling one gets gravity (-640), moves, and
// bounces off what the segment from 1.6 above to 1.6 below its new place hits (a quarter of its speed,
// reflected about the hit normal); its joint's local matrix is its new world place under its parent's
// world matrix (the inverse kept while the parent repeats). The bounding spheres then reach the farthest
// piece from the root (+32), and the model's world joints are made again.
void break_pieces_update(BreakPieces* ps, Instance* in) {
    Model* m = in->model.get();
    if (u64(m->stamp) != u64(g_xform_stamp)) model_update(m, g_xform_stamp);
    const JointDef* joints = m->joints.get();
    const Mat4 root = m->world_joints.get()[u16(m->root_joint)];
    g_coll_query._00 = 0x80000000u;
    g_coll_query.mask = 0x0b330000u;
    g_coll_query.report = 0u;
    g_coll_query.flags = 2;
    for (int i = 0; i < 6; ++i) g_coll_query._10[i] = 0;
    g_coll_query._10[1] = addr_of(in);
    const f32 rx = f32(root.m[12]), ry = f32(root.m[13]), rz = f32(root.m[14]);
    f32 reach = 0.0f;
    s32 inv_of = -1;
    Mat4 inv{};   // (the PS3 leaves it uninitialised until the first falling piece fills it)
    auto* level = reinterpret_cast<ObjClass*>(g_00563984.get());
    const s32 n = ps->count;
    for (s32 i = 0; i < n; ++i) {
        BreakPiece* p = &ps->p[i];
        const s32 j = p->joint;
        if (u64(m->stamp) != u64(g_xform_stamp)) model_update(m, g_xform_stamp);
        Mat4 w = m->world_joints.get()[j];
        f32 px = 0, py = 0, pz = 0, pw = 0, vx = 0, vy = 0, vz = 0, vw = 0;
        if (u32(p->flags) & 1) {
            const f32 dt = f32(g_0052b750);
            const f32 wx = f32(w.m[12]), wy = f32(w.m[13]), wz = f32(w.m[14]), ww = f32(w.m[15]);
            Vec4 from{f32(p->pos[0]) + 0.0f, f32(p->pos[1]) + 1.6f, f32(p->pos[2]) + 0.0f, f32(p->pos[3]) + 0.0f};
            Vec4 to{wx, wy - 16.0f, wz, ww};
            vy = (wy - f32(p->pos[1])) / dt;
            vz = (wz - f32(p->pos[2])) / dt;
            vw = (ww - f32(p->pos[3])) / dt;
            vx = (wx - f32(p->pos[0])) / dt;
            bool off;
            if (level_hit_segment(level, from, to) != 0) off = std::fabs(f32(g_coll_hit.point.y) - ry) > 1.6f;
            else off = ry - 1.6f > wy - 16.0f;
            px = wx;
            py = wy;
            pz = wz;
            pw = ww;
            if (off) p->flags = u32(p->flags) & ~1u;
        }
        if (!(u32(p->flags) & 1)) {
            const s32 parent = s16(joints[j].parent);
            if (parent != inv_of) {
                if (u64(m->stamp) != u64(g_xform_stamp)) model_update(m, g_xform_stamp);
                render::mat4_inverse_affine(&inv, &m->world_joints.get()[parent]);
            }
            const f32 dt = f32(g_0052b750);
            const f32 ox = f32(p->pos[0]), oy = f32(p->pos[1]), oz = f32(p->pos[2]), ow = f32(p->pos[3]);
            const f32 ux = f32(p->vel[0]), uy = f32(p->vel[1]), uz = f32(p->vel[2]), uw = f32(p->vel[3]);
            vy = dt * -640.0f + uy;
            Vec4 from{ox + 0.0f, oy + 1.6f, oz + 0.0f, ow + 0.0f};
            px = dt * ux + ox;
            py = dt * vy + oy;
            pz = dt * uz + oz;
            Vec4 to{px, py - 1.6f, pz, dt * uw + ow};
            vx = ux;
            vz = uz;
            vw = uw;
            if (level_hit_segment(level, from, to) != 0) {
                f32 sx = ux * 0.25f, sy = uy * 0.25f, sz = uz * 0.25f;
                const f32 nx = f32(g_coll_hit.normal.x), ny = f32(g_coll_hit.normal.y);
                const f32 nz = f32(g_coll_hit.normal.z), nw = f32(g_coll_hit.normal.w);
                f32 d = nx * sx + ny * sy + nz * sz;
                d = d + d;
                sx = sx - nx * d;
                sy = sy - ny * d;
                sz = sz - nz * d;
                vw = uw * 0.25f - d * nw;
                px = sx * dt + ox;
                py = sy * dt + oy;
                pz = sz * dt + oz;
                vx = sx;
                vy = sy;
                vz = sz;
            }
            w.m[12] = px;
            w.m[13] = py;
            w.m[14] = pz;
            w.m[15] = 1.0f;
            Mat4 local;
            render::mat4_mul(&local, &w, &inv);
            *p->local.get() = local;
            inv_of = parent;
            pw = 1.0f;
        }
        const f32 dx = px - rx, dy = py - ry, dz = pz - rz;
        const f32 dist = std::sqrt(dy * dy + dx * dx + dz * dz);
        if (dist > reach) reach = dist;
        p->vel[0] = vx;
        p->vel[1] = vy;
        p->vel[2] = vz;
        p->vel[3] = vw;
        p->pos[0] = px;
        p->pos[1] = py;
        p->pos[2] = pz;
        p->pos[3] = pw;
    }
    instance_bound_radius_set(in, n > 0 ? reach + 32.0f : 32.0f);
    g_xform_stamp = u64(g_xform_stamp) + 1;
    m->stamp = 0;
}

// @gow1 0004e8f4  the broken instance's fade: under 0.01 its effects (classes 0xf, 0x1e, 0x27, 0x1c, 0x1a) are
// switched off; otherwise its model part takes the alpha and, when the part is inactive, they are switched on
void break_fade(Instance* in, f32 alpha) {
    static const u32 kClasses[] = {0xf, 0x1e, 0x27, 0x1c, 0x1a};
    if (alpha < 0.01f) {
        for (u32 c : kClasses) game::instance_children_switch(in, 2, c, 0);
        return;
    }
    auto* part = reinterpret_cast<C13Part*>(model_part_of(in));
    if (!part) return;
    c13_part_set_alpha(part, alpha);
    if (u16(reinterpret_cast<Obj*>(part)->state) & kObjStateActive) return;
    for (u32 c : kClasses) game::instance_children_switch(in, 1, c, 0);
}

// @gow1 00050d68  the broken instance's frame: its time on, its pieces moved, its fade over the template's
// window (+0x1c start, +0x20 length), its stat (+0x16) given once past the start. 1: the window is over
u32 break_record_frame(BreakRecord* r) {
    f32 t = f32(r->time) + f32(g_0052b750);
    r->time = t;
    if (void* p = ptr<void>(u32(r->_14))) {
        break_pieces_update(static_cast<BreakPieces*>(p), r->owner.get());
        t = r->time;
    }
    const f32 start = tmpl_f32(r, 0x1c);
    if (t >= start && start + tmpl_f32(r, 0x20) >= t) {
        break_fade(r->owner.get(), 1.0f - (t - start) / tmpl_f32(r, 0x20));
        t = r->time;
    }
    if (r->_2d == 0 && t > tmpl_f32(r, 0x1c)) {
        game::player_stat_give(ptr<game::PlayerCtl>(u32(g_player_obj)), tmpl_s16(r, 0x16), 0);
        r->_2d = 1;
        t = r->time;
    }
    return t > tmpl_f32(r, 0x1c) + tmpl_f32(r, 0x20) ? 1 : 0;
}

// @gow1 0004fd14  it breaks: the handle break_record_start made let go, broken; one of a level kept (kind 0)
// that is not always on goes on the level's record of broken ones. No more hits reach it; its intact piece
// goes; a kind 3 one attached under a parent comes off it where it is; it stops being a script instance; its
// animation starts from 0 at full speed; it hears 0x3fa; with the template's flag 1 and an animation, its
// leaf joints fall as pieces (while the pool has room)
void break_record_shatter(BreakRecord* r) {
    Instance* in = r->owner.get();
    u32 handle = 0;
    if (auto* ring = static_cast<HandleNode*>(in->_f4.get())) {
        for (HandleNode* n = ring->next.get(); n != ring; n = n->next.get()) {
            if ((u32(n->handle) & 0xe0000000u) == 0x40000000u) {
                handle = n->handle;
                break;
            }
        }
    }
    foe::handle_release(static_cast<HandleTable*>(g_0053a6b4.get()), handle);
    r->broken = 1;
    if (tmpl_s16(r, 0x14) == 0 && r->always_on == 0) game::saved_broken_add(r->owner.get());
    CollHandler ch{};
    ch.object = ptr<u8>(addr_of(r->owner.get()));
    coll_handler_set(g_00563984.get(), &ch);
    if (Obj* piece = r->piece.get(); u16(piece->state) & kObjStateActive) {
        ObjClass* c = obj_class_of(piece);
        c->vt->deactivate(c, piece);
    }
    if (tmpl_s16(r, 0x14) == 3) {
        Instance* o = r->owner.get();
        auto* parent = ptr<Instance>(u32(o->_b0));
        if (u32(parent->_b0) != 0) {
            Mat4 at;
            if (s16(o->joint) == kJointNone) {
                at = o->local;
            } else {
                if (u64(o->stamp) != u64(g_xform_stamp)) node_update_world(o, g_xform_stamp);
                at = o->world;
            }
            instance_detach(parent, o);
            o->local = at;
            node_touch(o);
        }
    }
    game::script_instance_end(r->owner.get());
    Obj* anim = nullptr;
    if (void* link = r->owner->children[child_slot(3)].get()) anim = obj_from_link(link);
    if (anim) {
        anim_player_seek(anim, 0.0f);
        *reinterpret_cast<be<f32>*>(reinterpret_cast<u8*>(anim) + 0x3c) = 1.0f;
        if (!(u16(anim->state) & kObjStateActive)) {
            ObjClass* c = obj_class_of(anim);
            c->vt->activate(c, anim);
        }
    }
    post(r->owner.get(), 0x3fa);
    if (!(u32(*reinterpret_cast<const be<u32>*>(tmpl_of(r) + 0x2c)) & 1) || !anim) return;
    if (g_break_piece_pool && !g_break_piece_pool->free) return;
    Instance* o = r->owner.get();
    auto* ps = static_cast<BreakPieces*>(break_piece_alloc(0xc04));
    break_pieces_init(ps, o);
    r->_14 = addr_of(ps);
}

// ---- the states (0x36277c-0x362f90); each child returns its parent + 0xc / 0x14 / 0x1c / 0x24 for states 1..4

namespace {
HfsmState* sibling(HfsmState* self, u32 off) {
    return reinterpret_cast<HfsmState*>(reinterpret_cast<u8*>(static_cast<HfsmChildState*>(self)->parent.get()) + off);
}
HfsmState* to_parent(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    HfsmState* parent = static_cast<HfsmChildState*>(self)->parent.get();
    return parent->vt->handle(parent, h, msg);
}
void leave(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    HfsmState* cur = h->state.get();
    cur->vt->exit(cur, self, h, msg);
}
u16 msg_id(const HfsmMsg* msg) { return u16(*reinterpret_cast<const be<u16>*>(msg)); }
}  // namespace

// @gow1 00362904  the second state (intact, started): on a frame one that came back broken finishes (fifth
// state); else told it can be hit (0x3f9) and on to the third. 0x3f7 finishes it
HfsmState* breakable_ready_handle(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    auto* b = static_cast<Breakable*>(h->behaviour.get());
    const u16 what = msg_id(msg);
    if (what == 0x64) {
        leave(self, h, msg);
        if (b->rec.broken == 1) {
            break_record_finish(&b->rec);
            return sibling(self, 0x24);
        }
        break_record_hit_notify(&b->rec);
        return sibling(self, 0x14);
    }
    if (what == 0x3f7) {
        leave(self, h, msg);
        break_record_finish(&b->rec);
        return sibling(self, 0x24);
    }
    return to_parent(self, h, msg);
}

// @gow1 00362ad8  the third state (intact): 0x3f1 (its health gone; whoever its +0x30 handle names hears
// 0x405) and 0x40c break it (fourth state); hits (0x3fc, 0x40f: damage, heavy) take health; 0x3f7 finishes
HfsmState* breakable_intact_handle(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    auto* b = static_cast<Breakable*>(h->behaviour.get());
    BreakRecord* r = &b->rec;
    const u16 what = msg_id(msg);
    const u8* mb = reinterpret_cast<const u8*>(msg);
    switch (what) {
    case 0x3f1: {
        leave(self, h, msg);
        const u32 hd = u32(r->_30);
        u8* e = handle_entry(hd);
        if (u32(*reinterpret_cast<be<u32>*>(e)) == hd) {
            if (u32 to = u32(*reinterpret_cast<be<u32>*>(e + 4))) post(ptr<Instance>(to), 0x405);
        }
        break_record_shatter(r);
        return sibling(self, 0x1c);
    }
    case 0x40c:
        leave(self, h, msg);
        break_record_shatter(r);
        return sibling(self, 0x1c);
    case 0x3fc:
    case 0x40f:
        break_record_hit(r, f32(u32(*reinterpret_cast<const be<u32>*>(mb + 4))),
                         s32(*reinterpret_cast<const be<s32>*>(mb + 8)));
        return nullptr;
    case 0x3f7:
        leave(self, h, msg);
        break_record_finish(r);
        return sibling(self, 0x24);
    default:
        return to_parent(self, h, msg);
    }
}

// @gow1 0036277c  the fourth state (broken): each frame the record's frame; when its window is over, or on
// 0x3f7, it finishes (fifth state)
HfsmState* breakable_broken_handle(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    auto* b = static_cast<Breakable*>(h->behaviour.get());
    const u16 what = msg_id(msg);
    if (what == 0x3f7 || (what == 0x64 && break_record_frame(&b->rec))) {
        leave(self, h, msg);
        break_record_finish(&b->rec);
        return sibling(self, 0x24);
    }
    return to_parent(self, h, msg);
}

// @gow1 00362f90  the fifth state (done): 0x7c or 0x3f7 start it again from the behaviour's data (second state)
HfsmState* breakable_done_handle(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    auto* b = static_cast<Breakable*>(h->behaviour.get());
    const u16 what = msg_id(msg);
    if (what == 0x7c || what == 0x3f7) {
        leave(self, h, msg);
        const s32 entry = *reinterpret_cast<const be<s32>*>(push_pull_data(h));
        break_record_start(&b->rec, h, entry);
        return sibling(self, 0xc);
    }
    return to_parent(self, h, msg);
}

// @gow1 000df1a8 @gow2-twin 000f7ed0
HfsmState* breakable_enter(Behaviour* b, Hfsm*, HfsmMsg*) { return &static_cast<Breakable*>(b)->states[0]; }

void breakable_destruct(Behaviour* b);
void breakable_destroy(Behaviour* b);
static const BehaviourVt k_breakable_behaviour_vt = {breakable_destruct, breakable_destroy, breakable_enter};   // @gow1 004d2e78

// @gow1 00362d54 @gow2-open 003a905c @gow2-open 003aed6c @gow2-open 003af9ec @gow2-open 003b1ff4 @gow2-open 003a8420  the Breakable's destructor: its record let go, then the base's vtable
void breakable_destruct(Behaviour* b) {
    b->vt = &k_breakable_behaviour_vt;
    break_record_release(&static_cast<Breakable*>(b)->rec);
    b->vt = &g_behaviour_base_vt;
}

// @gow1 00362dcc  ... and freed
void breakable_destroy(Behaviour* b) {
    b->vt = &k_breakable_behaviour_vt;
    break_record_release(&static_cast<Breakable*>(b)->rec);
    b->vt = &g_behaviour_base_vt;
    mem::free(b);
}
static const HfsmStateVt k_breakable_root_vt = {breakable_root_handle, breakable_root_exit};   // @gow1 004d2eb0
static const HfsmStateVt k_breakable_state_vt[5] = {
    {breakable_wait_handle, foe::enemy1_child_exit},   // @gow1 004d2ec0
    {breakable_ready_handle, foe::enemy1_child_exit},   // @gow1 004d2ed0
    {breakable_intact_handle, foe::enemy1_child_exit},   // @gow1 004d2ee0
    {breakable_broken_handle, foe::enemy1_child_exit},   // @gow1 004d2ef0
    {breakable_done_handle, foe::enemy1_child_exit},   // @gow1 004d2f00
};

// @gow1 000df290  Breakable's behaviour-type create slot
void* breakable_create(behavior::BehaviorType*) {
    auto* o = static_cast<Breakable*>(mem::heap_alloc(mem::heap_current(), sizeof(Breakable), 0x10));
    o->vt = &k_breakable_behaviour_vt;
    break_record_init(&o->rec);
    o->root.vt = &k_breakable_root_vt;
    for (int i = 0; i < 5; ++i) {
        o->states[i].parent = &o->root;
        o->states[i].vt = &k_breakable_state_vt[i];
    }
    return o;
}

}  // namespace gowc::engine
