// SuperMedo God of War Collection PC - decompiled GOW1: the game's effect handles (0xaed60-0xaf504 and
// 0xb21c0-0xb5394, with their out-of-line virtuals at 0x35b58c.. / 0x35ddb4..).
//
// A spawned effect (a named object made in the current level: a particle effect, an eye beam, a flash, a
// health orb, an arrow) is owned by a small C++ object with a vtable and an object handle of kind 3. The
// handle registers itself in the handle set of the level that is current when it is made (one set per
// level, keyed by the level in the skip map g_0053b61c, three lists by the handle's kind); each frame the
// sets are updated and a handle whose flags went negative is destroyed. Code that made the effect keeps
// only the object handle and stops it by setting bit 0 of its flags (it then fades out: the emitters stop
// emitting and the handle ends once their last particle is gone).
#pragma once
#include "gowc/types.h"
#include "gow1/engine/instance.h"
#include "gow1/engine/object.h"

namespace gowc::engine { struct SkipMap; struct Model; }

namespace gowc::orb {

// GameHandle::flags
enum : u32 {
    kHandleStop = 0x1,          // asked to stop (the effect fades out)
    kHandleAttached = 0x2,      // made attached to an instance: stops by itself once detached
    kHandleDead = 0x80000000,   // finished: the handle set destroys it
};

struct GameHandle;
struct GameHandleVt {
    void (*dtor)(GameHandle* self);          // 0x00
    void (*destroy)(GameHandle* self);       // 0x04 dtor + free
    s32 (*kind)(GameHandle* self);           // 0x08 the handle set list (0..2)
    void (*update)(GameHandle* self);        // 0x0c each frame
    void (*stop)(GameHandle* self);          // 0x10 before a forced destroy (no-op in all of these)
};

// the base (0xc bytes, vtable 0x4d2420)
struct GameHandle {
    bep<const GameHandleVt> vt;   // 0x00
    be<u32> flags;                // 0x04 kHandle*
    be<u32> handle;               // 0x08 the object handle naming this object (kind 3)
};
GOWC_SIZE(GameHandle, 0x0c);

// a handle owning a spawned instance (0x10 bytes, vtable 0x4d2708): removes it when destroyed
struct SpawnHandle : GameHandle {
    bep<engine::Instance> instance;   // 0x0c
};
GOWC_SIZE(SpawnHandle, 0x10);

// a spawned particle effect (vtable 0x4d26e8, 0x10 bytes from the pool 0x53b644): stopping it stops the
// emission of its class-30 emitters; it ends when they have no particles left
using EffectHandle = SpawnHandle;

// an effect whose animation ends it (0x1c bytes from the pool 0x53b640, vtable 0x4d26b8): its clips tell
// the listener (+0x10, a second vtable 0x4d26d8) when they end; the last one ends the effect
struct AnimEffectHandle;
struct AnimListenerVt {
    void (*clip_done)(void* self, u8* eval);   // 0x00 (self = the listener field)
};
struct AnimEffectHandle : SpawnHandle {
    bep<const AnimListenerVt> listener;            // 0x10
    bfn<void(AnimEffectHandle*)> on_end;           // 0x14 called when the last clip ends (0: none)
    be<u16> clips_left;                            // 0x18
    u8 _1a[2];
};
GOWC_SIZE(AnimEffectHandle, 0x1c);

// the handles of one level (0x10 bytes)
struct HandleSet {
    bep<engine::DList> lists[3];   // 0x00 by GameHandle::kind
    bep<void> level;               // 0x0c
};
GOWC_SIZE(HandleSet, 0x10);

// the longest bones of a model (b2c84): 32 lengths, longest first, divided by their sum, and their joints
struct BoneWeights {
    be<f32> length[32];   // 0x00
    u8 joint[32];         // 0x80
};
GOWC_SIZE(BoneWeights, 0xa0);

extern const GameHandleVt g_game_handle_vt;      // 0x4d2420 the base's

// handle sets
void handle_set_construct(HandleSet* s, void* level);   // 0xaee5c / 0xaeec4
void handle_set_clear(HandleSet* s, u32 kind);          // 0xaed60 every handle of that kind destroyed
void handle_set_add(HandleSet* s, GameHandle* h);       // 0xaef2c
void handle_set_destruct(HandleSet* s);                 // 0xaf15c / 0xaf42c
void handle_set_update(HandleSet* s);                   // 0xaf290
void handles_clear_kind(u32 kind);                      // 0xaefd4 in every level
void handle_register(GameHandle* h);                    // 0xaf044 in the current level's set
void handles_update();                                  // 0xaf3cc
void handles_release_level(void* level);                // 0xaf504

// the base's and the spawn handle's virtuals
void game_handle_destruct(GameHandle* h);               // 0x35b644
void spawn_handle_destruct(SpawnHandle* h);             // 0xb3ed4 / 0xb2410

// effect handles: made from a definition (`def`) or a name, at a matrix / a position and an up direction
// / identity; `parent` (with `joint`, -1: the instance itself) attaches the effect
void effect_spawn_def(SpawnHandle* h, const void* def, engine::Mat4 m, engine::Instance* parent, s32 joint);   // 0xb2fc8
void effect_spawn_named(SpawnHandle* h, const char* name, engine::Mat4 m, engine::Instance* parent, s32 joint);   // 0xb32c8
void effect_construct_named(EffectHandle* h, const char* name, engine::Mat4 m, engine::Instance* parent, s32 joint);   // 0xb3558 / 0xb36e4
void effect_construct_def(EffectHandle* h, const void* def, engine::Mat4 m, engine::Instance* parent, s32 joint);   // 0xb39d8 / 0xb3b64
void effect_construct_named_up(EffectHandle* h, const char* name, engine::Vec4 pos, engine::Vec4 up,
                               engine::Instance* parent, s32 joint);   // 0xb3f38 / 0xb4a78
void effect_construct_def_up(EffectHandle* h, const void* def, engine::Vec4 pos, engine::Vec4 up,
                             engine::Instance* parent, s32 joint);     // 0xb4368 / 0xb4648
void effect_construct_def_identity(EffectHandle* h, const void* def);          // 0xb4d58 / 0xb4e80
void effect_construct_named_identity(EffectHandle* h, const char* name);       // 0xb5038 / 0xb5160
void anim_effect_construct_named(AnimEffectHandle* h, const char* name, engine::Mat4 m, engine::Instance* parent,
                                 s32 joint);   // 0xb3870 / 0xb3924
void anim_effect_construct_def(AnimEffectHandle* h, const void* def, engine::Mat4 m, engine::Instance* parent,
                               s32 joint);     // 0xb3cf0 / 0xb3da4
void anim_effect_construct_named_up(AnimEffectHandle* h, const char* name, engine::Vec4 pos, engine::Vec4 up,
                                    engine::Instance* parent, s32 joint);   // 0xb4218 / 0xb42c0
void anim_effect_construct_def_up(AnimEffectHandle* h, const void* def, engine::Vec4 pos, engine::Vec4 up,
                                  engine::Instance* parent, s32 joint);     // 0xb4928 / 0xb49d0
void anim_effect_construct_def_identity(AnimEffectHandle* h, const void* def);      // 0xb4fa8 / 0xb4ff0
void anim_effect_construct_named_identity(AnimEffectHandle* h, const char* name);   // 0xb5288 / 0xb52d0

// pools
EffectHandle* effect_handle_alloc();             // 0xb2728
AnimEffectHandle* anim_effect_handle_alloc();    // 0xb26b8
void effect_handle_free(void* p);                // 0xb25fc
void anim_effect_handle_free(void* p);           // 0xb25cc

// the effect's emitters
void effect_set_rate(EffectHandle* h, f32 scale);             // 0xb28a4 every emitter's rate scale
void effect_set_velocity(EffectHandle* h, engine::Vec4 v);    // 0xb291c every emitter's velocity offset
void effect_set_target(EffectHandle* h, void* target);        // 0xb29c0 the type-10 emitters' target
void* effect_target(EffectHandle* h);                         // 0xb2798 the first type-10 emitter's target
void* effect_emitter(EffectHandle* h, s32 i);                 // 0xb281c the i-th emitter
void effect_reset_translates(EffectHandle* h, engine::Vec4 pos);   // 0xb33c8 (type-12 objects, unused)

void model_bone_weights(engine::Model* m, BoneWeights* out);   // 0xb2c84

}  // namespace gowc::orb
