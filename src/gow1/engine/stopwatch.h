// SuperMedo God of War Collection PC - decompiled GOW1: a timebase stopwatch.
#pragma once
#include "gowc/types.h"

namespace gowc::engine {

struct Stopwatch {
    be<u64> start;   // timebase at construction / reset
};

void stopwatch_construct(Stopwatch* w);      // 0x274ea0
f32 stopwatch_elapsed(const Stopwatch* w);   // 0x273030 seconds

}  // namespace gowc::engine
