// SuperMedo God of War Collection PC: clocks (replace the Cell timebase and sys_time_* calls).
#pragma once
#include "gowc/types.h"

namespace gowc::platform {

u64 timebase();        // monotonic counter (mftb on the PS3)
u64 timebase_freq();   // its ticks per second (sys_time_get_timebase_frequency)
u64 system_time_us();  // microseconds since boot (sys_time_get_system_time)

}  // namespace gowc::platform
