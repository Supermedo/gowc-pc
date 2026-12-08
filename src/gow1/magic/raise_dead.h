// SuperMedo God of War Collection PC - decompiled GOW1: Raise the Dead's housekeeping (raise_dead.cpp).
#pragma once
#include "gowc/types.h"

namespace gowc::engine { struct C4Obj; struct ObjClass; struct Instance; }

namespace gowc::magic {

// a risen soldier's slot (0x3c bytes)
struct RaiseDeadSlot {
    bep<engine::Instance> guy;   // 0x00
    be<u32> target;              // 0x04 the handle of the enemy it flies at (0: none, it hovers)
    be<f32> home[4];             // 0x08 where it hovers: around the player, the phases' sines
    be<f32> vel[4];              // 0x18 units a frame step (times 16)
    be<f32> damage;              // 0x28 damage dealt so far (it dies at the stage's max)
    be<f32> timer;               // 0x2c seconds since its last hit (starts at 100)
    be<f32> phase[3];            // 0x30 x (pi/2 a second), y (4.18879), z (2.96706), wrapped past 2 pi to 0
};
GOWC_SIZE(RaiseDeadSlot, 0x3c);

extern RaiseDeadSlot g_raise_dead_slots[6];   // 0x562330
extern bep<engine::C4Obj> g_raise_dead_cmd;   // 0x562498 the casting command
extern be<u32> g_raise_dead_kept;             // 0x56249c
extern be<f32> g_raise_dead_time;             // 0x5624a0 seconds the casting has run

// a stage of the magic (script_commands.cpp's RaiseTheDeadStage at 0x5622d0)
struct RaiseDeadStage {
    be<s32> num_dead_guys;       // 0x00
    be<f32> magic_drain;         // 0x04
    be<f32> max_time;            // 0x08
    be<f32> max_damage;          // 0x0c
    be<f32> damage_per_hit;      // 0x10
    be<f32> max_velocity;        // 0x14
    be<f32> max_reach;           // 0x18
    be<f32> homing_amount;       // 0x1c
};
GOWC_SIZE(RaiseDeadStage, 0x20);

void raise_dead_clear(engine::C4Obj* = nullptr);      // 0xf6d20 (the casting object's release; it ignores it)
engine::ObjClass* raise_dead_level();                 // 0xf6d9c "WAD_R_Rdead"
void raise_dead_end();                                // 0xf6e18
void raise_dead_keep(u32 keep);                       // 0xf6ea0
void raise_dead_guy_die(bep<engine::Instance>* slot); // 0xf6eb4
void raise_dead_guy_frame(RaiseDeadSlot* s);           // 0xf7430
void raise_dead_cast_run(engine::C4Obj* o);            // 0xf7ef0
void raise_dead_guy_hover(RaiseDeadSlot* s);           // 0xf7d1c
void scr_raise_the_dead(engine::C4Obj* o);            // 0xf723c SCR_RaiseTheDead

}  // namespace gowc::magic
