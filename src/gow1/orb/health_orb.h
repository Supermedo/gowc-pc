// SuperMedo God of War Collection PC - decompiled GOW1: the orbs (health_orb.cpp, the unit 0xaf5ac-0xb2278
// with goHealthOrb / SND_ORBPICKUP). An orb emitter (tweak template "OrbEmitter") is asked for orbs when a
// creature dies or a chest opens: it rolls how many health / magic / weapon (red) orbs to give (more of
// what the player is low on), and spawns them in a ring from its emitter joint towards its target joint.
// Each orb is a game handle (kind 1) owning a particle-only instance ("Orb" template "GO Name"): it flies
// to its spot, bobs there, and when the player comes into its attract radius it flies into him and pays
// its points (times the costume's orb multiplier).
#pragma once
#include "gow1/orb/effect_handle.h"
#include "gow1/vfs/tweak_template.h"

namespace gowc::mem { struct Pool; }

namespace gowc::orb {

// OrbTemplate::type
enum : s16 {
    kOrbHealth = 0,
    kOrbMagic = 1,
    kOrbWeapon = 2,   // the red orbs (spent on upgrades)
};

// an "Orb" tweak template instance (0x70 bytes, pool game::g_arrow_pools[2])
struct OrbTemplate : vfs::TemplateInstance {
    be<f32> osc_freq;           // 0x14 "Oscillate Freq" (turns per second)
    be<f32> osc_ampl;           // 0x18 "Oscillate Ampl" (x16)
    be<f32> osc_y_offset;       // 0x1c "Oscillate Y Offset" (x16)
    be<f32> life_span;          // 0x20 seconds (randomized x 0.5..1.5)
    be<f32> spawn_time;         // 0x24 the flight to its spot (randomized x 0.5..1.5)
    be<f32> attract_radius;     // 0x28 (x16)
    be<f32> attract_time;       // 0x2c the flight into the player
    be<f32> gravity;            // 0x30
    be<s16> type;               // 0x34 kOrb*
    u8 _36[2];
    be<f32> points;             // 0x38
    char go_name[0x18];         // 0x3c
    char pickup_sound[0x18];    // 0x54
    be<u32> stamp;              // 0x6c the frame it was last edited
};
GOWC_SIZE(OrbTemplate, 0x70);

// a chance of some orbs of one type: with probability `prob` min..max of them
struct OrbChance {
    be<f32> prob;               // 0x00
    be<s16> min;                // 0x04
    be<s16> max;                // 0x06
};
GOWC_SIZE(OrbChance, 0x8);

// an "OrbEmitter" tweak template instance (0xac bytes, pool game::g_arrow_pools[1])
struct OrbEmitterTemplate : vfs::TemplateInstance {
    be<s32> templates[3];       // 0x14 the Orb templates: health, magic, weapon
    char emitter_joint[0x18];   // 0x20
    char target_joint[0x18];    // 0x38
    be<f32> emitter_radius;     // 0x50 (x16)
    be<f32> target_radius;      // 0x54 (x16)
    OrbChance normal[3];        // 0x58 health, magic, weapon
    be<s32> health_threshold;   // 0x70 below it: low_health
    OrbChance low_health[3];    // 0x74
    be<s32> magic_threshold;    // 0x8c below it: low_magic
    OrbChance low_magic[3];     // 0x90
    be<u32> stamp;              // 0xa8
};
GOWC_SIZE(OrbEmitterTemplate, 0xac);

// a "Translate" tweak template instance (0x2c bytes, pool game::g_arrow_pools[0] = 0x53b620): ten template
// ids (-1: none) by index
struct TranslateTemplate : vfs::TemplateInstance {
    be<s16> templates[10];      // 0x14
    be<u32> stamp;              // 0x28
};
GOWC_SIZE(TranslateTemplate, 0x2c);

// OrbHandle flags (GameHandle::flags, besides kHandleDead)
enum : u32 {
    kOrbFlying = 0x1,           // on its way from the emitter to its spot
    kOrbWaiting = 0x2,          // at its spot: bobs, fades with its life, waits for the player
    kOrbAttracted = 0x4,        // flying into the player
    kOrbDone = 0x8,             // picked up / out of time / the player died: goes next frame
};

// an orb (0x80 bytes from g_orb_handle_pool, vtable 0x4d2530)
struct OrbHandle : GameHandle {
    engine::Vec4 pos;                  // 0x0c
    engine::Vec4 shown;                // 0x1c last frame's drawn position (with the bob)
    engine::Vec4 dest;                 // 0x2c where it flies to
    engine::Vec4 start;                // 0x3c where the flight started
    be<f32> phase;                     // 0x4c of the bob (radians)
    be<f32> flight_time;               // 0x50
    be<f32> flight_t;                  // 0x54
    be<f32> life;                      // 0x58
    be<f32> age;                       // 0x5c
    bep<engine::Instance> instance;    // 0x60
    be<f32> alpha;                     // 0x64 scales its emitters' rates
    be<f32> emit_carry[3];             // 0x68 the fractions of a particle its first three emitters owe
    bep<OrbTemplate> tmpl;             // 0x74
    u8 _78[8];
};
GOWC_SIZE(OrbHandle, 0x80);

extern const GameHandleVt g_orb_handle_vt;   // 0x4d2530
extern bep<mem::Pool> g_orb_handle_pool;     // 0x53b62c (0x20 of 0x80 bytes, growing by 0x10)
extern be<s32> g_orb_count;                  // 0x53b630 the orbs alive

void translate_init(vfs::TemplateInstance* inst, const char* name);   // 0xaf5ac every id -1
s16 translate_template(TranslateTemplate* t, s32 i);                 // 0xaf5d4
void translate_stamp(vfs::TemplateInstance* inst);                    // 0xaf5f0
void* translate_alloc();                                              // 0xafb6c
void translate_free(void* p);                                         // 0xafa44
void orb_free(void* p);                                               // 0xaf9e4 (an Orb template instance)
void orb_emitter_free(void* p);                                       // 0xafa14
void force_feedback_stamp(vfs::TemplateInstance* inst);               // 0xb5394

// the points `t` gives, times the costume's multiplier, added to the one of its type
void orb_add_points(OrbTemplate* t, be<f32>* health, be<f32>* magic, be<f32>* weapon);   // 0xaf678
// the points of every orb flying into the player or within its attract radius of him
void orbs_pending_points(be<f32>* health, be<f32>* magic, be<f32>* weapon);              // 0xafe6c
s32 orb_roll_count(f32 prob, s32 min, s32 max);     // 0xafbe8
s32 orb_pick_weighted(s16* weights, s32 n);         // 0xafc6c

void orb_handle_free(void* p);                      // 0xaf960
void orb_handle_dtor(OrbHandle* h);                 // 0xaf990 / 0xb2224
void orb_handle_destroy(OrbHandle* h);              // 0xb21c0
void orb_handle_pool_destroy();                     // 0xafd50
void orb_handle_pool_create();                      // 0xafd8c
void* orb_handle_alloc();                           // 0xafdfc
void orb_construct(OrbHandle* h, OrbTemplate* t, engine::Vec4 pos, engine::Vec4 dest);   // 0xb0004 / 0xb0260
// the orbs of an emitter: from `from`'s emitter joint (else `at`) towards its target joint (else `to`);
// no weapon orbs when `no_weapon`
void orb_emitter_spawn(OrbEmitterTemplate* em, engine::Instance* from, engine::Vec4 at, engine::Vec4 to,
                       u32 no_weapon);   // 0xb04bc
void orb_trail(OrbHandle* h, engine::Vec4 to, engine::Vec4 from);   // 0xb0d04 its particles along the frame's move
void orb_update(OrbHandle* h);                                      // 0xb1150 (GameHandleVt::update)
void orb_stop(OrbHandle* h);                                        // 0xaf790 (GameHandleVt::stop)

}  // namespace gowc::orb
