// SuperMedo God of War Collection PC - decompiled GOW1: the creature walker's steering (foe/group_link.cpp).
#pragma once
#include "gow1/engine/object.h"

namespace gowc::foe {

void walker_turn_flat(f32 dt, u8* walker, u8* c, engine::Vec4 dir);                  // 0xd7fb8
engine::Vec4* walker_step(engine::Vec4* out, u8* walker, u8* c, engine::Vec4 a, engine::Vec4 lean);   // 0xd81a0
void walker_turn_free(f32 dt, u8* walker, u8* c, engine::Vec4 dir);                  // 0xd8518
engine::Vec4* walker_step_wall(engine::Vec4* out, u8* walker, u8* c, engine::Vec4 dir, engine::Vec4 face,
                               engine::Vec4 lean);                                   // 0xd8934

}  // namespace gowc::foe
