// SuperMedo God of War Collection PC - decompiled GOW1: a creature's aura (game/creature_aura.cpp, 0xbd3a8..):
// the slots of attachments and effects a creature shows or hides (the creature's vtable slot 13).
#pragma once
#include "gowc/types.h"

namespace gowc::game {

struct CreatureAura;   // layout in creature_aura.cpp

CreatureAura* aura_alloc(u32 size);                    // 0xbddc4 (size not used)
void aura_construct(CreatureAura* a, u8* owner);       // 0xbdec4
void aura_reset(CreatureAura* a);                      // 0xbd65c
void aura_hide(CreatureAura* a, s32 slot);             // 0xbde34
void aura_show(CreatureAura* a, s32 slot);             // 0xbde48
void aura_release(CreatureAura* a);                    // 0xbd9f0 both slots' attachments and effects gone
void aura_slot_release(CreatureAura* a, s32 slot);     // 0xbd91c
u32 aura_put_away(const CreatureAura* a);              // 0xbde5c (+0x74 bit 1)
void aura_put_away_all(CreatureAura* a);               // 0xbde6c

// the blades' effect (an aura slot's +8, laid out in game/blade_trail.cpp)
void effect_mark_running(u8* e);                       // 0xc1654 (+0xa8 bit 0 set)
void effect_set_grounded(u8* e, s32 on);               // 0xc1664 (+0xa8 bit 1)
void effect_halt(u8* e);                               // 0xc20e0 (the chain links, glow and stencil deactivated)
void effect_stop(u8* e);                               // 0xc22d4 (bit 0 cleared, its pieces deactivated)
void blade_fx_frame(void* effect);                     // 0xc7d0c (blade_trail.cpp)

void effect_destruct(u8* e);   // 0xc22e8 an effect's pieces, holders and rings destroyed
}  // namespace gowc::game
