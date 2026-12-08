// SuperMedo God of War Collection PC - decompiled GOW1: chests (the "CSM" tweak template, 0x6bc88..0x6d8b4)
// and the "IO_CSM" behaviour that drives them (0xdfd3c..0xdff04, 0x36705c..0x367824).
// A chest is an actor (vtable 0x4d1c88) on the chest instance: its lid animation player plays IO Anim1
// (opening) / IO Anim2 (open) / IO Idle Anim, its joints "magic", "health", "power", "plain" light the kind
// of orbs inside, and when it opens it hands out orbs from the template's Orb Emitter Template(s).
#pragma once
#include "gow1/game/actor.h"

namespace gowc::engine {

// the CSM template entry (0xb8 bytes, csm_init 0x6bc90 in game_templates.cpp)
struct CsmTemplate {
    u8 _00[0x14];
    char pl_anim1[0x18];          // 0x14
    char pl_anim2[0x18];          // 0x2c
    char io_anim1[0x18];          // 0x44 opening
    char io_anim2[0x18];          // 0x5c open
    char io_idle_anim[0x18];      // 0x74
    be<s32> orb_templates[3];     // 0x8c OrbEmitter template entries (-1: none)
    be<s16> pickup;               // 0x98 what the player gets (player stat index; <= 0: none)
    be<s16> chest_type;           // 0x9a 0 plain, 5 Raiden (cycles its kinds), 2..5 three kinds
    be<f32> pickup_delay;         // 0x9c
    be<f32> raiden_cycle_time;    // 0xa0
    be<f32> handle_y_range;       // 0xa4
    be<f32> handle_xz_range;      // 0xa8
    be<f32> handle_angle;         // 0xac degrees
    be<f32> handle_behind_range;  // 0xb0
    be<u32> bits;                 // 0xb4 1 Hold Use World, 2 Breakable, 4 Show R2
};
GOWC_SIZE(CsmTemplate, 0xb8);

// a chest's flags (+0x1dc)
enum : u32 {
    kChestHasIdle = 0x01,     // the lid has an IO Idle Anim
    kChestOpen = 0x02,        // opened (or open in the level's saved state)
    kChestGiving = 0x04,      // opened, the pickup still to come
    kChestForceOpen = 0x08,   // open now (0x6c694)
    kChestFirstFrame = 0x10,  // set by init, cleared by the first update
    kChestFull = 0x20,        // the player's pickup stat is full (shows kind 4)
    kChestUpgraded = 0x40,    // the player has every upgrade (shows kind 3)
};

struct Chest : Actor {
    bep<CsmTemplate> tmpl;      // 0x1ac
    be<s32> percent;            // 0x1b0 the open percentage last posted (event 0x3ff)
    be<s32> speed_percent;      // 0x1b4 ... and the lid speed * 100
    be<u32> event_arg;          // 0x1b8 the IO_CSM data's +4 (low 15 bits)
    be<s32> current_anim;       // 0x1bc 0 opening, 1 open, 2 idle (-1 none)
    be<u32> event_instance;     // 0x1c0 the tied actor's instance (posted with the event)
    bep<Obj> anim;              // 0x1c4 the instance model's animation player
    bep<GrabHandles> handles;   // 0x1c8
    be<f32> speed;              // 0x1cc the lid's play speed (negative: closing / waiting to give)
    be<s32> kind;               // 0x1d0 the kind of orbs it shows (template Chest Type at first)
    be<s32> shown_kind;         // 0x1d4 the kind its joints light (-1)
    be<f32> timer;              // 0x1d8 Raiden cycle / the light's delay
    be<u32> flags;              // 0x1dc kChest*
    u8 always_on;               // 0x1e0 g_00539594 or a WadInfo prefill was running at construction
    u8 _1e1[3];
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(Chest, tmpl, 0x1ac);
GOWC_OFFSET(Chest, anim, 0x1c4);
GOWC_OFFSET(Chest, flags, 0x1dc);
GOWC_OFFSET(Chest, always_on, 0x1e0);
#pragma clang diagnostic pop
GOWC_SIZE(Chest, 0x1e4);

// the chest unit's statics (0x53a6d8): chest_state's block, the CSM template entries' pool, the chest pool
// and the template
struct ChestStatics {
    u8 state_guard;                   // 0x00 chest_state's static block made
    u8 _01[7];
    u8 state;                         // 0x08 (0x53a6e0) bit 1 of the chest's flags: open
    u8 _09[3];
    bep<mem::Pool> tmpl_pool;         // 0x0c (0x53a6e4) the CSM entries (0xb8)
    bep<mem::Pool> pool;              // 0x10 (0x53a6e8) the chests (0x1f0 slots)
    bep<vfs::TweakTemplate> tmpl;     // 0x14 (0x53a6ec) the "CSM" template
};
GOWC_SIZE(ChestStatics, 0x18);
extern ChestStatics g_chest_statics;

// the TAndF unit's statics (0x53a6f0, effects_misc.cpp): the same shape
struct TandfStatics {
    u8 state_guard;                   // 0x00
    u8 _01[7];
    be<u32> state;                    // 0x08 (0x53a6f8) the TAndF actor's +0x1d0
    bep<mem::Pool> tmpl_pool;         // 0x0c (0x53a6fc) the TAndF entries (0x170)
    bep<mem::Pool> pool;              // 0x10 (0x53a700)
    bep<vfs::TweakTemplate> tmpl;     // 0x14 (0x53a704) the "TAndF" template
};
GOWC_SIZE(TandfStatics, 0x18);
extern TandfStatics g_tandf_statics;

const u8* chest_state(Chest* c);                                             // 0x6bd00
void* chest_alloc(u32 size);                                                 // 0x6c624
void chest_construct(Chest* c, Obj* owner, CsmTemplate* t, u32 arg);         // 0x6d818
void chest_init(Chest* c, CsmTemplate* t, u32 arg);                          // 0x6d4cc
void chest_close(Chest* c);                                                  // 0x6d378

}  // namespace gowc::engine

namespace gowc::game {
void chest_static_init();   // 0x6bd84
void tandf_static_init();   // 0x6dcac
}  // namespace gowc::game
