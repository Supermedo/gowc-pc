// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: the enemy AI's steering record. Moved
// here from src/gow1/foe/enemy_ai.cpp. GOW2's 0x4a324 is GOW1's 0x4049c instruction for
// instruction except the creature's vtable slot that returns the record (12, GOW1 10). Only the AI's creature
// (+4 in both games' AI) is read, so GOW2's 0x9c-byte AI goes through the same EnemyAi pointer.
#include <cmath>

#include "gow1/foe/enemy_ai.h"
#include "gowc/game.h"

namespace gowc::foe {

using engine::Vec4;

// @gow1 0004049c @gow2 0004a324  the creature's steering (its slot 10 / GOW2 12 record): +0 where to move, +0x10
// where to look, +0x20 the facing (`face` flattened to y = 0 and normalised)
void enemy_ai_steer(EnemyAi* a, Vec4 move, Vec4 look, Vec4 face) {
    auto* p = engine::vcall<be<f32>*>(a->creature.get(), GOWC_PICK(10, 12));
    f32 fx = face.x, fz = face.z, fy = 0.0f;
    const f32 len = std::sqrt(std::fmaf(fz, fz, std::fmaf(fx, fx, 0.0f)));
    if (len != 0.0f) {
        const f32 r = 1.0f / len;
        fz = r * fz;
        fx = fx * r;
        fy = r * 0.0f;
    }
    p[8] = fx;
    p[9] = fy;
    p[11] = 0.0f;
    p[10] = fz;
    p[3] = f32(move.w);
    p[0] = f32(move.x);
    p[1] = f32(move.y);
    p[2] = f32(move.z);
    p[7] = f32(look.w);
    p[4] = f32(look.x);
    p[5] = f32(look.y);
    p[6] = f32(look.z);
}

}  // namespace gowc::foe
