// SuperMedo God of War Collection PC - decompiled GOW1: the effect handles (see effect_handle.h).
#include <cmath>
#include <cstring>

#include "gow1/foe/actor_util.h"
#include "gow1/engine/instance.h"
#include "gow1/orb/effect_handle.h"
#include "engine/orb/frame_from_up.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/model.h"
#include "gow1/engine/name_hash.h"
#include "gow1/mem/heap.h"
#include "gow1/particle/emitter.h"
#include "gow1/render/view.h"

using gowc::engine::DList;
using gowc::engine::Instance;
using gowc::engine::Mat4;
using gowc::engine::Vec4;

namespace gowc::engine {
struct HandleTable;
be<u32>* obj_handle_create(be<u32>* out, HandleTable* t, Instance* in, void* obj, u32 kind);   // 0x66600 actor.cpp
}

extern "C" {
extern gowc::bep<void> g_0053a6b4;                                        // the object handle table
extern gowc::bep<gowc::engine::SkipMap> g_0053b61c;                       // the handle sets by level
}

namespace gowc::game {
u8* level_perm_or_innermost();   // 0x36de8 level_loader.cpp
}

namespace gowc::orb {

namespace {

engine::HandleTable* handle_table() { return static_cast<engine::HandleTable*>(g_0053a6b4.get()); }

// the level objects are made in (the world's current level)
void* current_level() {
    engine::ObjClass* world = engine::world_class();
    return ptr<void>(world->vt->slot_48(world));
}

DList* list_of(HandleSet* s, u32 kind) { return s->lists[kind].get(); }

void dlist_unlink(DList* n) {
    DList* prev = n->prev.get();
    prev->next = n->next;
    DList* next = n->next.get();
    n->next = nullptr;
    next->prev = prev;
    n->prev = nullptr;
}

// the handle sets in level order (the skip map's level-0 chain)
template <class F>
void for_each_set(F f) {
    engine::SkipNode* head = g_0053b61c->head.get();
    if (!head) return;
    for (engine::SkipNode* n = head->next[0].get(); n;) {
        engine::SkipNode* next = n->next[0].get();
        f(static_cast<HandleSet*>(n->value.get()));
        n = next;
    }
}

// the class-30 objects (emitters and translators) under an instance, link at +0x1c
template <class F>
void for_each_emitter(Instance* in, F f) {
    for (void* link = in->children[engine::child_slot(30)].get(); link;) {
        void* next = static_cast<bep<void>*>(link)->get();
        f(reinterpret_cast<particle::Emitter*>(static_cast<u8*>(link) - 0x1c));
        link = next;
    }
}
u32 emitter_type(const particle::Emitter* e) { return engine::obj_type(u32(e->node.id)); }
// types 0..10 are the particle emitters
bool is_particle_emitter(const particle::Emitter* e) { return emitter_type(e) < 11; }
// a type-10 emitter's target (+0xcc)
bep<void>& emitter_target(particle::Emitter* e) {
    return *reinterpret_cast<bep<void>*>(reinterpret_cast<u8*>(e) + 0xcc);
}

void set_local(Instance* in, const Mat4& m) {
    in->local = m;
    engine::node_touch(in);
}

// frame_from_up moved to src/engine/orb/frame_from_up.cpp (shared with GOW2 0xc9174)

Mat4 identity() {
    Mat4 m;
    for (int i = 0; i < 16; ++i) m.m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
    return m;
}

// the constructors' common start (inlined in each): the base, its object handle, the spawn and effect parts
void effect_begin(EffectHandle* h);
void anim_effect_finish(AnimEffectHandle* h);

}  // namespace

// ---------------------------------------------------------------------------------------------------------
// the vtables

namespace {
s32 game_handle_kind(GameHandle*);
void game_handle_destroy(GameHandle* h);
s32 spawn_handle_kind(GameHandle*);
void handle_nop(GameHandle*);
void spawn_handle_dtor(GameHandle* h);
void spawn_handle_destroy(GameHandle* h);
void effect_handle_dtor(GameHandle* h);
void effect_handle_destroy(GameHandle* h);
void effect_handle_update(GameHandle* h);
void anim_effect_handle_dtor(GameHandle* h);
void anim_effect_handle_destroy(GameHandle* h);
void anim_effect_clip_done(AnimEffectHandle* h, u8* eval);
void anim_effect_listener_clip_done(void* listener, u8* eval);
void game_handle_dtor(GameHandle* h) { game_handle_destruct(h); }
}  // namespace

// the AnimEffectHandle table adds slot 5 (its clip-done) and, after the offset-to-top (-0x10) and RTTI
// words, the listener's own table at 0x4d26d8 (here a separate object)
struct AnimEffectHandleVt : GameHandleVt {
    void (*clip_done)(AnimEffectHandle* self, u8* eval);   // 0x14
};

const GameHandleVt g_game_handle_vt = {            // @gow1 004d2420
    game_handle_dtor, game_handle_destroy, game_handle_kind, handle_nop, handle_nop,
};
const GameHandleVt g_spawn_handle_vt = {           // @gow1 004d2708
    spawn_handle_dtor, spawn_handle_destroy, spawn_handle_kind, handle_nop, handle_nop,
};
const GameHandleVt g_effect_handle_vt = {          // @gow1 004d26e8
    effect_handle_dtor, effect_handle_destroy, spawn_handle_kind, effect_handle_update, handle_nop,
};
const AnimEffectHandleVt g_anim_effect_handle_vt = {   // @gow1 004d26b8
    {anim_effect_handle_dtor, anim_effect_handle_destroy, spawn_handle_kind, effect_handle_update, handle_nop},
    anim_effect_clip_done,
};
const AnimListenerVt g_anim_effect_listener_vt = {   // @gow1 004d26d8
    anim_effect_listener_clip_done,
};

namespace {

// @gow1 0035b58c @gow2-twin 003a5ec0  (the base is never registered)
s32 game_handle_kind(GameHandle*) { return -1; }
// @gow1 0035ddb4
s32 spawn_handle_kind(GameHandle*) { return 2; }
// @gow1 0035b594 @gow1 0035b598 @gow2-twin 003a5ec8 @gow2-twin 003a5ecc
void handle_nop(GameHandle*) {}

// @gow1 0035b7c0
void game_handle_destroy(GameHandle* h) {
    game_handle_destruct(h);
    mem::free_checked(h);
}

// @gow1 000b3ed4
void spawn_handle_dtor(GameHandle* h) { spawn_handle_destruct(static_cast<SpawnHandle*>(h)); }

// @gow1 000b3e58
void spawn_handle_destroy(GameHandle* h) {
    spawn_handle_destruct(static_cast<SpawnHandle*>(h));
    mem::free_checked(h);
}

// the emitters' rate scale back to 1 (inlined in the effect handle's destructors)
void effect_restore_rates(EffectHandle* h) {
    if (!h->instance) return;
    for_each_emitter(h->instance.get(), [](particle::Emitter* e) {
        if (is_particle_emitter(e)) e->scale = 1.0f;
    });
}

// @gow1 000b2af4
void effect_handle_dtor(GameHandle* g) {
    auto* h = static_cast<EffectHandle*>(g);
    h->vt = &g_effect_handle_vt;
    effect_restore_rates(h);
    spawn_handle_destruct(h);
}

// @gow1 000b2a3c
void effect_handle_destroy(GameHandle* g) {
    auto* h = static_cast<EffectHandle*>(g);
    h->vt = &g_effect_handle_vt;
    effect_restore_rates(h);
    spawn_handle_destruct(h);
    effect_handle_free(h);
}

// @gow1 000b262c  (the AnimEffectHandle's base part)
void effect_handle_destruct(EffectHandle* h) {
    h->vt = &g_effect_handle_vt;
    effect_restore_rates(h);
    spawn_handle_destruct(h);
}

// @gow1 0035de04
void anim_effect_handle_dtor(GameHandle* g) {
    auto* h = static_cast<AnimEffectHandle*>(g);
    h->vt = &g_anim_effect_handle_vt;
    h->listener = &g_anim_effect_listener_vt;
    effect_handle_destruct(h);
}

// @gow1 0035ddc4
void anim_effect_handle_destroy(GameHandle* g) {
    auto* h = static_cast<AnimEffectHandle*>(g);
    h->vt = &g_anim_effect_handle_vt;
    h->listener = &g_anim_effect_listener_vt;
    effect_handle_destruct(h);
    anim_effect_handle_free(h);
}

// @gow1 000b2b80  a detached attached effect stops; a stopping one stops its emitters and is dead once
// none of them (but the persistent ones, system flag 0x8000) has a particle left
void effect_handle_update(GameHandle* g) {
    auto* h = static_cast<EffectHandle*>(g);
    Instance* in = h->instance.get();
    if (!in) return;
    if (!in->owner && (u32(h->flags) & kHandleAttached)) h->flags = u32(h->flags) | kHandleStop;
    if (!(u32(h->flags) & kHandleStop)) return;
    void* link = in->children[engine::child_slot(30)].get();
    if (link) {
        bool done = true;
        for_each_emitter(in, [&](particle::Emitter* e) {
            if (!is_particle_emitter(e)) return;
            e->scale = 0.0f;
            u8* sys = reinterpret_cast<u8*>(e->system.get());
            const u8* def = *reinterpret_cast<bep<u8>*>(sys + 0x1c);
            if (u32(*reinterpret_cast<const be<u32>*>(def + 0x54)) & 0x8000) return;
            if (s32(*reinterpret_cast<be<s32>*>(sys + 0x160)) > 0) done = false;
        });
        if (!done) return;
    }
    h->flags = u32(h->flags) | kHandleDead;
}

// @gow1 000b2278  one of the effect's clips ended: after the last one, the clip's listener is cleared, the
// end callback runs, the instance's +0xf8 is cleared and the effect stops
void anim_effect_clip_done(AnimEffectHandle* h, u8* eval) {
    const u16 left = u16(h->clips_left);
    if (left == 0) return;
    h->clips_left = u16(left - 1);
    if (u16(left - 1) != 0) return;
    *reinterpret_cast<be<u32>*>(eval + 0x44) = 0;
    if (h->on_end) h->on_end(h);
    h->instance->_f8 = 0;
    h->flags = u32(h->flags) | kHandleStop;
}

// @gow1 0035ddbc  (the listener's thunk: the handle is 0x10 before it)
void anim_effect_listener_clip_done(void* listener, u8* eval) {
    anim_effect_clip_done(reinterpret_cast<AnimEffectHandle*>(static_cast<u8*>(listener) - 0x10), eval);
}

// the base and the spawn and effect parts (each constructor inlines these)
void effect_begin(EffectHandle* h) {
    h->vt = &g_game_handle_vt;
    h->flags = 0;
    be<u32> handle;
    engine::obj_handle_create(&handle, handle_table(), nullptr, h, 3);
    h->handle = handle;
    h->vt = &g_spawn_handle_vt;
    h->instance = nullptr;
    h->vt = &g_effect_handle_vt;
}

// @gow1 000b2318  the AnimEffectHandle's start: its animation's clips played from the start, each one
// telling the listener when it ends
void anim_effect_start(AnimEffectHandle* h) {
    Instance* in = h->instance.get();
    if (!in) return;
    void* link = in->children[engine::child_slot(3)].get();
    engine::Obj* anim = link ? engine::obj_from_link(link) : nullptr;
    bep<engine::Obj> clips[64];
    const u16 n = u16(engine::anim_play_clip(anim, 0, clips, 0x40, 1, 0));
    h->clips_left = n;
    for (s32 i = 0; i < s32(u32(u16(h->clips_left))); ++i)
        *reinterpret_cast<bep<const void>*>(reinterpret_cast<u8*>(clips[i].get()) + 0x44) = &h->listener;
    engine::anim_player_seek(anim, 0.0f);
}

void anim_effect_finish(AnimEffectHandle* h) {
    h->on_end = nullptr;
    h->listener = &g_anim_effect_listener_vt;
    h->vt = &g_anim_effect_handle_vt;
    anim_effect_start(h);
}

}  // namespace

// @gow1 0035b644
void game_handle_destruct(GameHandle* h) {
    h->vt = &g_game_handle_vt;
    foe::handle_release(reinterpret_cast<engine::HandleTable*>(handle_table()), h->handle);
}

// @gow1 000b2410
void spawn_handle_destruct(SpawnHandle* h) {
    h->vt = &g_spawn_handle_vt;
    if (h->instance) engine::instance_def_release(h->instance.get());
    h->vt = &g_game_handle_vt;
    foe::handle_release(reinterpret_cast<engine::HandleTable*>(handle_table()), h->handle);
}

// ---------------------------------------------------------------------------------------------------------
// handle sets

// handle_set_construct: src/engine/orb/handle_sets.cpp

// handle_set_clear 0xaed60 (GOW2 0xc3670) moved to src/engine/orb/handle_sets.cpp

// handle_set_add 0xaef2c (GOW2 0xc335c) moved to src/engine/orb/handle_sets.cpp

// handle_set_destruct 0xaf15c / 0xaf42c (GOW2 0xc37dc / 0xc39b8) moved to src/engine/orb/handle_sets.cpp

// handle_set_update 0xaf290 (GOW2 0xc3150) moved to src/engine/orb/handle_sets.cpp

// handles_clear_kind 0xaefd4 (GOW2 0xc376c) moved to src/engine/orb/handle_sets.cpp

// @gow1 000af044  the set of the current level (made on first use)
void handle_register(GameHandle* h) {
    be<u32> key;
    key = addr_of(current_level());
    auto* s = static_cast<HandleSet*>(engine::skipmap_find(g_0053b61c.get(), &key));
    if (!s) {
        s = static_cast<HandleSet*>(mem::alloc(sizeof(HandleSet)));
        handle_set_construct(s, ptr<void>(u32(key)));
        engine::skipmap_insert(g_0053b61c.get(), &key, s);
    }
    handle_set_add(s, h);
}

// @gow1 000af3cc
void handles_update() {
    for_each_set([](HandleSet* s) { handle_set_update(s); });
}

// @gow1 000af504  a level going away takes its handles with it
void handles_release_level(void* level) {
    be<u32> key;
    key = addr_of(level);
    auto* s = static_cast<HandleSet*>(engine::skipmap_find(g_0053b61c.get(), &key));
    if (!s) return;
    engine::skipmap_remove(g_0053b61c.get(), &key, s);
    handle_set_destruct(s);
    mem::free_checked(s);
}

// ---------------------------------------------------------------------------------------------------------
// spawning

// @gow1 000b2fc8  the instance of `def` at `m` (relative to the parent's joint when attached), then the
// handle registered (also when nothing could be spawned: it is then dead at once)
void effect_spawn_def(SpawnHandle* h, const void* def, Mat4 m, Instance* parent, s32 joint) {
    Instance* in = def ? engine::instance_from_def(static_cast<const engine::ObjDef*>(def)) : nullptr;
    h->instance = in;
    if (!in) {
        h->flags = u32(h->flags) | kHandleDead;
    } else {
        set_local(in, m);
        if (parent) {
            if (joint >= 0) {
                Mat4 jm, inv, local;
                engine::instance_joint_matrix(parent, joint, &jm);
                Instance* me = h->instance.get();
                render::mat4_inverse_affine(&inv, &jm);
                render::mat4_mul(&local, &m, &inv);
                set_local(me, local);
            }
            engine::instance_attach(parent, h->instance.get(), s16(joint));
        }
    }
    handle_register(h);
}

// @gow1 000b32c8
void effect_spawn_named(SpawnHandle* h, const char* name, Mat4 m, Instance* parent, s32 joint) {
    effect_spawn_def(h, engine::find_named(name), m, parent, joint);
}

// @gow1 000b3558 @gow1 000b36e4
void effect_construct_named(EffectHandle* h, const char* name, Mat4 m, Instance* parent, s32 joint) {
    effect_begin(h);
    effect_spawn_named(h, name, m, parent, joint);
    if (parent) h->flags = u32(h->flags) | kHandleAttached;
}

// @gow1 000b39d8 @gow1 000b3b64
void effect_construct_def(EffectHandle* h, const void* def, Mat4 m, Instance* parent, s32 joint) {
    effect_begin(h);
    effect_spawn_def(h, def, m, parent, joint);
    if (parent) h->flags = u32(h->flags) | kHandleAttached;
}

// @gow1 000b3f38 @gow1 000b4a78
void effect_construct_named_up(EffectHandle* h, const char* name, Vec4 pos, Vec4 up, Instance* parent, s32 joint) {
    effect_begin(h);
    effect_spawn_named(h, name, frame_from_up(pos, up), parent, joint);
    if (parent) h->flags = u32(h->flags) | kHandleAttached;
}

// @gow1 000b4368 @gow1 000b4648
void effect_construct_def_up(EffectHandle* h, const void* def, Vec4 pos, Vec4 up, Instance* parent, s32 joint) {
    effect_begin(h);
    effect_spawn_def(h, def, frame_from_up(pos, up), parent, joint);
    if (parent) h->flags = u32(h->flags) | kHandleAttached;
}

// @gow1 000b4d58 @gow1 000b4e80
void effect_construct_def_identity(EffectHandle* h, const void* def) {
    effect_begin(h);
    effect_spawn_def(h, def, identity(), nullptr, 0);
}

// @gow1 000b5038 @gow1 000b5160
void effect_construct_named_identity(EffectHandle* h, const char* name) {
    effect_begin(h);
    effect_spawn_named(h, name, identity(), nullptr, 0);
}

// @gow1 000b3870 @gow1 000b3924
void anim_effect_construct_named(AnimEffectHandle* h, const char* name, Mat4 m, Instance* parent, s32 joint) {
    effect_construct_named(h, name, m, parent, joint);
    anim_effect_finish(h);
}

// @gow1 000b3cf0 @gow1 000b3da4
void anim_effect_construct_def(AnimEffectHandle* h, const void* def, Mat4 m, Instance* parent, s32 joint) {
    effect_construct_def(h, def, m, parent, joint);
    anim_effect_finish(h);
}

// @gow1 000b4218 @gow1 000b42c0
void anim_effect_construct_named_up(AnimEffectHandle* h, const char* name, Vec4 pos, Vec4 up, Instance* parent,
                                    s32 joint) {
    effect_construct_named_up(h, name, pos, up, parent, joint);
    anim_effect_finish(h);
}

// @gow1 000b4928 @gow1 000b49d0
void anim_effect_construct_def_up(AnimEffectHandle* h, const void* def, Vec4 pos, Vec4 up, Instance* parent,
                                  s32 joint) {
    effect_construct_def_up(h, def, pos, up, parent, joint);
    anim_effect_finish(h);
}

// @gow1 000b4fa8 @gow1 000b4ff0
void anim_effect_construct_def_identity(AnimEffectHandle* h, const void* def) {
    effect_construct_def_identity(h, def);
    anim_effect_finish(h);
}

// @gow1 000b5288 @gow1 000b52d0
void anim_effect_construct_named_identity(AnimEffectHandle* h, const char* name) {
    effect_construct_named_identity(h, name);
    anim_effect_finish(h);
}

// ---------------------------------------------------------------------------------------------------------
// pools (on the permanent or innermost level's heap, made on first use)

bep<mem::Pool> g_anim_effect_pool;   // @gow1 0053b640 0x1c-byte AnimEffectHandles
bep<mem::Pool> g_effect_pool;        // @gow1 0053b644 0x10-byte EffectHandles

namespace {

mem::Pool* make_pool(u32 size) {
    u8* level = game::level_perm_or_innermost();
    return mem::pool_create(*reinterpret_cast<bep<mem::Heap>*>(level + 0x74), size, 0x20, 0x10, 4);
}

}  // namespace

// @gow1 000b2474
void anim_effect_pool_destroy() {
    mem::pool_destroy(g_anim_effect_pool.get());
    g_anim_effect_pool = nullptr;
}

// @gow1 000b24b0
void effect_pool_destroy() {
    mem::pool_destroy(g_effect_pool.get());
    g_effect_pool = nullptr;
}

// @gow1 000b24ec
void anim_effect_pool_create() {
    if (g_anim_effect_pool) return;
    g_anim_effect_pool = make_pool(sizeof(AnimEffectHandle));
}

// @gow1 000b255c
void effect_pool_create() {
    if (g_effect_pool) return;
    g_effect_pool = make_pool(sizeof(EffectHandle));
}

// @gow1 000b25cc
void anim_effect_handle_free(void* p) { mem::pool_free(g_anim_effect_pool.get(), p); }

// @gow1 000b25fc
void effect_handle_free(void* p) { mem::pool_free(g_effect_pool.get(), p); }

// @gow1 000b26b8
AnimEffectHandle* anim_effect_handle_alloc() {
    if (!g_anim_effect_pool) anim_effect_pool_create();
    return static_cast<AnimEffectHandle*>(mem::pool_alloc(g_anim_effect_pool.get()));
}

// @gow1 000b2728
EffectHandle* effect_handle_alloc() {
    if (!g_effect_pool) effect_pool_create();
    return static_cast<EffectHandle*>(mem::pool_alloc(g_effect_pool.get()));
}

// ---------------------------------------------------------------------------------------------------------
// the effect's emitters

// @gow1 000b2798
void* effect_target(EffectHandle* h) {
    if (!h->instance) return nullptr;
    for (void* link = h->instance->children[engine::child_slot(30)].get(); link;
         link = static_cast<bep<void>*>(link)->get()) {
        auto* e = reinterpret_cast<particle::Emitter*>(static_cast<u8*>(link) - 0x1c);
        if (emitter_type(e) == 10 && emitter_target(e)) return emitter_target(e).get();
    }
    return nullptr;
}

// @gow1 000b281c
void* effect_emitter(EffectHandle* h, s32 i) {
    if (!h->instance) return nullptr;
    s32 n = 0;
    for (void* link = h->instance->children[engine::child_slot(30)].get(); link;
         link = static_cast<bep<void>*>(link)->get()) {
        auto* e = reinterpret_cast<particle::Emitter*>(static_cast<u8*>(link) - 0x1c);
        if (is_particle_emitter(e)) {
            const bool hit = n == i;
            ++n;
            if (hit) return e;
        }
    }
    return nullptr;
}

// @gow1 000b28a4
void effect_set_rate(EffectHandle* h, f32 scale) {
    if (!h->instance) return;
    for_each_emitter(h->instance.get(), [&](particle::Emitter* e) {
        if (is_particle_emitter(e)) e->scale = scale;
    });
}

// @gow1 000b291c
void effect_set_velocity(EffectHandle* h, Vec4 v) {
    if (!h->instance) return;
    for_each_emitter(h->instance.get(), [&](particle::Emitter* e) {
        if (is_particle_emitter(e)) e->vel_offset = v;
    });
}

// @gow1 000b29c0
void effect_set_target(EffectHandle* h, void* target) {
    if (!h->instance) return;
    for_each_emitter(h->instance.get(), [&](particle::Emitter* e) {
        if (emitter_type(e) == 10) emitter_target(e) = target;
    });
}

// @gow1 000b33c8  every type-12 class-30 node put at `pos` (identity rotation, no joint)
void effect_reset_translates(EffectHandle* h, Vec4 pos) {
    if (!h->instance) return;
    for_each_emitter(h->instance.get(), [&](particle::Emitter* e) {
        if (emitter_type(e) != 12) return;
        engine::Node* n = &e->node;
        n->joint = -1;
        engine::node_touch(n);
        be<f32>* m = n->local.m;
        const f32 v[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
        for (int i = 0; i < 12; ++i) m[i] = v[i];
        n->local.m[12] = pos.x, n->local.m[13] = pos.y, n->local.m[14] = pos.z, n->local.m[15] = pos.w;
        engine::node_touch(n);
    });
}

// @gow1 000b2c84  every bone (a joint and its parent, but the root, "zeroJoint" and "synchJoint") sorted by
// length into the 32 slots (which start at 1); the slots end up divided by the sum of the lengths put in
// minus the ones pushed out
// @lib gow1 0031c028 memcpy
void model_bone_weights(engine::Model* m, BoneWeights* out) {
    if (!m) return;
    const be<u32>* ids = m->def->joint_ids.get();
    for (int i = 0; i < 32; ++i) out->length[i] = 1.0f;
    f32 total = 0.0f;
    for (u32 j = 0; j < u32(u16(m->num_joints)); ++j) {
        const u32 id = ids[j];
        if (id == engine::name_hash("zeroJoint", 0) || ids[j] == engine::name_hash("synchJoint", 0)) continue;
        const s32 parent = s16(m->joints.get()[j].parent);
        if (parent <= 0 || s32(u32(u16(m->num_joints))) <= parent) continue;
        if (u64(m->stamp) != u64(engine::g_xform_stamp)) engine::model_update(m, engine::g_xform_stamp);
        const Mat4& pm = m->world_joints.get()[parent];
        const f32 px = pm.m[12], pz = pm.m[14], py = pm.m[13];
        if (u64(m->stamp) != u64(engine::g_xform_stamp)) engine::model_update(m, engine::g_xform_stamp);
        const Mat4& jm = m->world_joints.get()[j];
        const f32 dy = py - f32(jm.m[13]);
        const f32 dx = px - f32(jm.m[12]);
        const f32 dz = pz - f32(jm.m[14]);
        const f32 len = std::sqrt(std::fma(dz, dz, std::fma(dx, dx, dy * dy)));
        for (u32 i = 0; i < 32; ++i) {
            if (f32(out->length[i]) >= len) continue;
            total = (total + len) - f32(out->length[31]);
            const u32 n = 31 - i;
            u8 tmp[0x80];
            std::memcpy(tmp, &out->length[i], n * 4);
            std::memcpy(&out->length[i + 1], tmp, n * 4);
            std::memcpy(tmp, &out->joint[i], n);
            std::memcpy(&out->joint[i + 1], tmp, n);
            out->length[i] = len;
            out->joint[i] = u8(j);
            break;
        }
    }
    for (int i = 0; i < 32; ++i) out->length[i] = f32(out->length[i]) / total;
}

}  // namespace gowc::orb
