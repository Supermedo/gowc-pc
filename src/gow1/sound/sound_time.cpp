// SuperMedo God of War Collection PC - decompiled GOW1: small time helpers in the audio glue range
// (next to the already-tagged stopwatch at 0x274e90 / 0x274ea0).
#include "gow1/engine/stopwatch.h"
#include "gowc/types.h"
#include "sdk/ps3_api.h"

#include "gow1/assets/signal.h"

namespace gowc::sound {

// ms -> usleep (syscall 0x8d). The multiply runs before the syscall; r3 is the usleep result after.
// @gow1 00274e70 @gow2 00195938
s64 sleep_ms(s64 ms) {
    return s64(::sys_timer_usleep(u64(ms * 1000)));
}

// Identical twin of engine::stopwatch_construct (0x274ea0).
// @gow1 00274f00 @gow2 00195968 @gow2 001959c8
void stopwatch_construct_alt(engine::Stopwatch* w) { engine::stopwatch_construct(w); }

// @gow1 00274e40 @gow2 00329158  the signal `p` called with itself: 1 when it returned false
u8 signal_returned_false(void* p) {
    return assets::signal1_call_bool(static_cast<const render::SharedPtr<assets::BoundSignal>*>(p), addr_of(p)) ? 0 : 1;
}

}  // namespace gowc::sound

