// SuperMedo God of War Collection PC - decompiled GOW1: timebase timers next to the sound event queue
// (scoped_timer.cpp).
#pragma once
#include "gowc/types.h"

namespace gowc::engine { struct Stopwatch; }

namespace gowc::sound {

f64 stopwatch_seconds(const engine::Stopwatch* w);   // 0x272fd4 seconds since the stopwatch started

}  // namespace gowc::sound
