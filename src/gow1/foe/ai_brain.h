// SuperMedo God of War Collection PC - decompiled GOW1: an AI creature's brain once it is dead (// foe/ai_brain.cpp). The AI brain (game::PlayerBrain, vtable 0x4d2a68, game/player.cpp) of a killed creature
// counts time and fades the body: first its models darken from white to black, then the whole instance tree
// fades out. When the time reaches the template's fx_time the creature's class 39 objects are switched off
// and the template's death effect (fx) is started on the body, aimed at the body's bones ("<name>_BD").
//
// The tint / class-39 helpers walk an actor's instance and every instance hanging under it (the scene lists
// at Instance +0xb4, depth first; the PS3 walks them with a 16-deep stack).
#pragma once
#include "gowc/types.h"
#include "gow1/engine/object.h"

namespace gowc::engine { struct Actor; }
namespace gowc::game { struct PlayerBrain; }
namespace gowc::orb { struct AnimEffectHandle; }
namespace gowc::rope { struct Creature; }

namespace gowc::foe {

void instance_tint_models(engine::Instance* in, engine::Vec4 tint);   // 0x5f854 its model parts' colour (.xyz)
void actor_deactivate_c39_tree(engine::Actor* a);                     // 0x621a4 class 39 off, whole tree
void actor_tint_tree(engine::Actor* a, engine::Vec4 tint);            // 0x62514 instance_tint_models, whole tree

u32 ai_brain_fade(f32 start, f32 len, game::PlayerBrain* b, rope::Creature* c);   // 0xd4b44 1: faded out
u32 ai_brain_frame(game::PlayerBrain* b, rope::Creature* c);          // 0xd7664 brain vtable slot 5
void ai_brain_fx_end(orb::AnimEffectHandle* e);                       // 0xd49bc the death effect's on_end
u32 player_brain_frame(game::PlayerBrain* b, rope::Creature* c);      // 0xd4fbc hero brain vtable slot 5
void player_brain_hurt_glow(game::PlayerBrain* b, rope::Creature* c);   // 0xd5018
void player_brain_land(game::PlayerBrain* b, rope::Creature* c);      // 0xd5168

}  // namespace gowc::foe
