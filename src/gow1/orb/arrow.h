// SuperMedo God of War Collection PC - decompiled GOW1: arrows (arrow.cpp). An arrow emitter (a tweak
// template "ArrowEmitter") fires `count` arrows (template "Arrow") from a creature's aim joint; each arrow is a
// game handle owning its instance, flying under gravity (half of it under water), optionally homing on a
// target, and hitting the level or a creature (damage, concussion, hit effect, sticking in).
#pragma once
#include "gow1/orb/effect_handle.h"
#include "gow1/vfs/tweak_template.h"

namespace gowc::mem { struct Pool; }

namespace gowc::orb {

// ArrowTemplate::flags
enum : u32 {
    kArrowGravity = 0x01,            // "Gravity Flag": Gravity applies
    kArrowDeflect = 0x02,            // "Deflect": a deflecting material (MFX flag 1) bounces it
    kArrowBlockDown = 0x04,          // "Block Down": a block sends it straight down
    kArrowStraightBack = 0x08,       // "DeflectStraightBack": a block reverses it (and forgets the shooter)
    kArrowIgnoreInvulnerable = 0x10, // "Ignore Invulnerable"
    kArrowAttachHitEffect = 0x20,    // "Attach Hit Effect"
};

// an "Arrow" tweak template instance (0x190 bytes, pool g_tu_000a9104_pools[0])
struct ArrowTemplate : vfs::TemplateInstance {
    be<f32> life_span;          // 0x14 seconds in flight
    be<f32> stuck_time;         // 0x18 seconds stuck before it fades / goes
    be<f32> impulse;            // 0x1c
    be<s32> context;            // 0x20 the hit context
    be<f32> velocity;           // 0x24 speed (x16 world units)
    be<f32> homing;             // 0x28 (0: none)
    be<f32> gravity;            // 0x2c
    be<u32> flags;              // 0x30 kArrow*
    be<s16> concussion;         // 0x34 a Concussion template (<= 0: none)
    be<s16> damage;             // 0x36
    char go_name[0x18];         // 0x38 the arrow's object
    char trail_name[0x18];      // 0x50
    char uw_trail_name[0x18];   // 0x68 under water
    char hit_sounds[7][0x18];   // 0x80 generic, 1..6 (by the material's "Arrow Sound Index")
    char hit_effect[0x18];      // 0x128
    char block_sound[0x18];     // 0x140
    be<s32> bright_filter;      // 0x158
    be<s32> dark_filter;        // 0x15c
    be<s32> fog_template;       // 0x160
    be<s32> flash_freq;         // 0x164
    be<f32> fog_flash_time;     // 0x168
    be<u16> impulses[6];        // 0x16c ground right / up / away, air right / up / away (f16)
    u8 _178[0xa];
    be<s16> mfx_template;       // 0x182
    u8 _184[0xc];
};
GOWC_SIZE(ArrowTemplate, 0x190);

// an "ArrowEmitter" tweak template instance (0x44 bytes, pool g_tu_000a9104_pools[1])
struct ArrowEmitterTemplate : vfs::TemplateInstance {
    be<s32> arrow_template;     // 0x14
    be<s32> count;              // 0x18 arrows per shot
    be<f32> accuracy_radius;    // 0x1c around the aim point (x16)
    be<f32> spread_angle;       // 0x20 degrees (homing arrows)
    be<f32> muzzle_radius;      // 0x24 around the aim joint (x16)
    u8 _28[4];
    char aim_joint[0x18];       // 0x2c
};
GOWC_SIZE(ArrowEmitterTemplate, 0x44);

// ArrowHandle flags (GameHandle::flags, besides kHandleDead)
enum : u32 {
    kArrowStuck = 0x1,          // hit something: stuck, fading
    kArrowUnderwater = 0x2,     // went into water (slowed, half gravity, the under-water trail)
    kArrowDropped = 0x4,        // blocked down: its collision ignores 0x80003 more categories
    kArrowConcussed = 0x8,      // its concussion went off
};

// an arrow in flight (0x50 bytes from g_arrow_pool, vtable 0x4d2400): a game handle owning its instance
struct ArrowHandle : GameHandle {
    engine::Vec4 vel;                  // 0x0c per second (x16 world units)
    engine::Vec4 aim;                  // 0x1c aim offset from the target's position (homing)
    be<u32> target;                    // 0x2c the target's object handle
    be<u32> owner;                     // 0x30 the handle of the creature that shot it
    be<u32> team;                      // 0x34 the shooter's instance word +0xec when fired
    bep<engine::Instance> instance;    // 0x38
    be<f32> time;                      // 0x3c in flight / stuck
    be<f32> gravity;                   // 0x40
    be<u32> trail;                     // 0x44 the trail effect's handle (0: none)
    bep<ArrowTemplate> tmpl;           // 0x48
    u8 _4c[4];
};
GOWC_SIZE(ArrowHandle, 0x50);

extern const GameHandleVt g_arrow_handle_vt;   // 0x4d2400
extern bep<mem::Pool> g_arrow_pool;   // 0x53b610 the arrows in flight (0x20 of 0x50 bytes, growing by 8)

void arrow_emitter_free(void* p);                  // 0xaa1d0 (an ArrowEmitter template instance)
void arrow_free(void* p);                          // 0xaa200 (an Arrow template instance)
void arrow_handle_free(void* p);                   // 0xaa230
void arrow_handle_dtor(ArrowHandle* h);            // 0xaa260 (and its twin 0xab234)
void arrow_pool_destroy();                         // 0xaa3bc
void arrow_pool_create();                          // 0xaa3f8
void* arrow_handle_alloc();                        // 0xaa468
s32 arrow_hit_filter(ArrowHandle* a);              // 0xaa4d8
s32 arrow_hit_report();                            // 0xaa6f0
void arrow_play_sound(ArrowHandle* a, const char* name);   // 0xaa6fc
void arrow_handle_destroy(ArrowHandle* h);         // 0xab298

// the launch direction (unit, out[0..3]) that reaches `to` from `from` at `speed` under `gravity`
be<f32>* arrow_aim(be<f32>* out, engine::Vec4 from, engine::Vec4 to, f32 speed, f32 gravity);   // 0xab30c
void arrow_move(ArrowHandle* h, engine::Mat4* m, f32 step);        // 0xab528 a step of the frame along vel
void arrow_hit_effect(ArrowHandle* h, const engine::Mat4* m, engine::Instance* hit, s32 joint);   // 0xab7b8
void arrow_construct(ArrowHandle* h, ArrowTemplate* t, u32 owner, engine::Vec4 pos, engine::Vec4 dir,
                     f32 gravity, u32 target, engine::Vec4 aim);   // 0xabd70 / 0xacadc
void arrow_emitter_fire(ArrowEmitterTemplate* em, engine::ObjClass* level, engine::Instance* from,
                        engine::Instance* target, engine::Vec4 aim, engine::Vec4 lead, s32 joint);   // 0xac1dc
void arrow_concuss(ArrowHandle* h);                // 0xacf48 its concussion (once)
void arrow_hit(ArrowHandle* h);                    // 0xad208 the flight's collision found something
void arrow_update(ArrowHandle* h);                 // 0xae594 (GameHandleVt::update)

}  // namespace gowc::orb
