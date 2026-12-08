// SuperMedo God of War Collection PC - decompiled GOW1 / GOW2: the sine table the subsystems' init makes.
// Moved verbatim from src/gow1/engine/subsystems.cpp; the step constant differs in its
// last bits between the games (GOW1 0x39c90fd8, GOW2 0x39c90fdb = 2 pi / 16384 rounded).
#include "gowc/game.h"
#include "gow1/mem/heap.h"
#include "gow1/core/trig.h"

extern "C" {
extern gowc::u8 g_00563770[4];      // the sine table
}

namespace gowc::engine {

// @gow1 00135cf4 @gow2 002283bc  4096 sines over a quarter turn
void sine_table_init() {
    auto* t = static_cast<be<f32>*>(mem::heap_alloc(mem::heap_current(), 0x4000, 0x40));
    *reinterpret_cast<bep<be<f32>>*>(g_00563770) = t;
    const f32 step = GOWC_PICK(0.000383495120f, 0.000383495208f);   // 2 pi / 16384
    for (u32 i = 0; i < 0x1000; ++i) t[i] = math::sin_cos(f32(i) * step, 0);
}

}  // namespace gowc::engine
