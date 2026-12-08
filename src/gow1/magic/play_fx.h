// SuperMedo God of War Collection PC - decompiled GOW1: SCR_PlayEffect and its neighbours (play_fx.cpp).
#pragma once
#include "gowc/types.h"

namespace gowc::engine { struct C4Obj; }

namespace gowc::magic {

void driven_anim_reset(engine::C4Obj* o);       // 0xf2370
void play_fx_free(void* p);                     // 0xf23dc
void scr_switch_nav_banks(engine::C4Obj* o);    // 0xf2488 SCR_SwitchNavBanks
void driven_anim_follow(engine::C4Obj* o);      // 0xf2558
void scr_send_break_event(engine::C4Obj* o);    // 0xf26cc SCR_SendBreakEvent
void play_fx_release(engine::C4Obj* o);         // 0xf2eb8
void play_fx_frame(engine::C4Obj* o);           // 0xf3334
void play_fx_run(engine::C4Obj* o);             // 0xf3c28
void scr_play_effect(engine::C4Obj* o);         // 0xf3e08 SCR_PlayEffect

}  // namespace gowc::magic
