// SuperMedo God of War Collection PC - decompiled GOW1: the BMI boss (bmi.cpp, 0x8c77c-0x90764): the armoured
// Minotaur of the Pandora's temple. A creature (rope/creature.h) with eight steam vents on its back (beaten
// shut one by one, "Damage Per Vent Stage") and then eight armour pieces ("Damage Per Armor Stage"), the
// button-mash meter of its finishing moves and its scripts (SCR_BMI*, SCR_GlowEnemyMeter).
#pragma once
#include "gow1/rope/creature.h"

namespace gowc::engine { struct C4Obj; }

namespace gowc::rope {

// the boss's settings (0x5056ac, script_commands.cpp's BmiTuning, under /GlobGame/BMI)
struct BmiTuning {
    be<f32> camera_target_weight;       // 0x00
    be<f32> camera_target_radius;       // 0x04
    be<f32> damage_per_vent_stage;      // 0x08
    be<f32> damage_per_armor_stage;     // 0x0c
    be<f32> no_armor_health_threshold;  // 0x10
    be<s16> moves[20];                  // 0x14 kBmiMove*
    be<f32> dists[9];                   // 0x3c
};
GOWC_SIZE(BmiTuning, 0x60);

// BmiTuning::moves
enum : u32 {
    kBmiWalkForward, kBmiLeapBack, kBmiDodge, kBmiStaggerFirstTime, kBmiStagger, kBmiStunned, kBmiArmorStagger,
    kBmiArmorStunned, kBmiNoArmorStunned, kBmiPlatformStaggerFirstTime, kBmiPlatformStagger, kBmiPlatformStunned,
    kBmiPlatformArmorStagger, kBmiPlatformArmorStunned, kBmiPlatformNoArmorStunned, kBmiPlatformMount,
    kBmiPlatformDismount, kBmiVictory, kBmiPlatformVictory, kBmiRetreat,
};

// Bmi::flags
enum : u32 {
    kBmiOnPlatform = 0x1,       // the platform moves are used
    kBmiFirstStagger = 0x2,     // the next vent stagger is the first one
    kBmiStageDone = 0x4,        // a stage ended: damage ignored until the meter picks the next one
    kBmiNoDodge = 0x8,          // SCR_BMINoDodge
    kBmiFresh = 0x10,           // set by the construct
};

// the boss (0x3d0 bytes from g_bmi_pool, vtable 0x4d21c8)
struct Bmi : Creature {
    engine::Vec4 home;                  // 0x33c where it was placed
    be<f32> damage;                     // 0x34c taken in this stage
    be<s32> stage;                      // 0x350 0 / 1 vents, 2 armour, 3 no armour
    be<s32> broken;                     // 0x354 vents shut / armour pieces off in this stage
    be<s32> pieces;                     // 0x358 4 (SCR_BMIBrokenPieces)
    be<s32> _35c;                       // 0x35c -1; else the first enemy meter's state to show next frame
    be<s16> vent_joints[8];             // 0x360 "steamAttach%02d"
    bep<engine::Instance> vents[8];     // 0x370 "goSteamVent01" on each
    be<s16> piece_joints[8];            // 0x390
    bep<engine::Instance> armor[8];     // 0x3a0 the breakable armour ("go*BRK")
    be<u32> flags;                      // 0x3c0 kBmi*
    be<f32> move_timer;                 // 0x3c4 a reaction move waits until it runs out
    bep<u8> camera_target;              // 0x3c8 (fn_0005dee8 on "BMI01JOCHEA1")
    bep<engine::Obj> vent_sound;        // 0x3cc the class-26 node "RSE_SNDVents"
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(Bmi, home, 0x33c);
GOWC_OFFSET(Bmi, flags, 0x3c0);
GOWC_OFFSET(Bmi, vent_sound, 0x3cc);
#pragma clang diagnostic pop
GOWC_SIZE(Bmi, 0x3d0);

extern bep<mem::Pool> g_bmi_pool;   // 0x53aec8
extern const engine::ActorFn k_bmi_vt[];   // 0x4d21c8

void bmi_sound_loop(Bmi* b, const char* name);    // 0x8ce80
void bmi_vents_show(Bmi* b);                      // 0x8cef8
void bmi_sound_play(Bmi* b, const char* name);    // 0x8d00c
u32 bmi_walking(Bmi* b);                          // 0x8d084
void bmi_play_move(Bmi* b, s32 move);             // 0x8d130
void bmi_react(f32 wait, Bmi* b, s32 move);       // 0x8d1dc
void bmi_hurt_no_armor(f32 amount, Bmi* b);       // 0x8d26c
void bmi_hurt_armor(Bmi* b);                      // 0x8d340
void bmi_hurt_vents(Bmi* b);                      // 0x8d468
void bmi_release_parts(Bmi* b);                   // 0x8d600
void bmi_pool_destroy();                          // 0x8d678
void bmi_pool_create();                           // 0x8d6b4
void bmi_free(void* p);                           // 0x8d724
void* bmi_alloc();                                // 0x8d754
void bmi_destruct(Bmi* b);                        // 0x8d7c4 / 0x8ddc0
void bmi_delete(Bmi* b);                          // 0x8dd00
u32 bmi_hurt(Bmi* b, f32 amount);                 // 0x8db28 (vtable slot 8; PC: the object first, as every slot-8 caller passes it)
void bmi_construct(Bmi* b, engine::Obj* owner, vfs::TemplateInstance* t, u8* brain);   // 0x8e224 / 0x8e648
void bmi_pieces_update(Bmi* b);                   // 0x8df4c
void bmi_think(Bmi* b);                           // 0x8eee0
u32 bmi_update(Bmi* b, u32 arg);                  // 0x8fb78 (vtable slot 2)
extern bep<const char> g_bmi_camera_joint;        // 0x52cdb4
extern const bep<const char> g_bmi_armor_joints[8];   // 0x4d0424
extern const bep<const char> g_bmi_armor_pieces[8];   // 0x4d0404

void scr_bmi_no_dodge(engine::C4Obj* o);          // 0x8d87c
void scr_bmi_no_dodge_release(engine::C4Obj* o);  // 0x8d964
void scr_bmi_on_platform(engine::C4Obj* o);       // 0x8da9c
void scr_bmi_broken_pieces(engine::C4Obj* o);     // 0x8dc5c
void scr_bmi_turn_off_vents(engine::C4Obj* o);    // 0x8de78
void scr_glow_enemy_meter(engine::C4Obj* o);      // 0x8ea6c SCR_GlowEnemyMeter (any creature's command)
void scr_glow_enemy_meter_release(engine::C4Obj* o);   // 0x8ecd4

}  // namespace gowc::rope
