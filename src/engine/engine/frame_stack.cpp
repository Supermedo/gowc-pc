// SuperMedo God of War Collection PC - decompiled GOW1 / GOW2 (same code): the frame stack (frames of named
// values, frame_registry.h). Moved verbatim from src/gow1/engine/subsystems.cpp so gow2
// builds them too; the rest of that file stays there.
#include "gow1/engine/frame_registry.h"
#include "gow1/mem/heap.h"

extern "C" {
extern gowc::u8 g_006cffa0[0x10];
}

namespace gowc::engine {

namespace {

// a stack of 8-byte frames filled from the top of a fixed array (P22 allocates 16 words)
struct FrameStack {
    bep<void> top;        // 0x00 the latest frame
    bep<bep<void>> data;  // 0x04
    be<u32> index;        // 0x08 the next free slot + 1, counting down
    be<u32> capacity;     // 0x0c
};
static_assert(sizeof(FrameStack) == 0x10);

FrameStack& frames() { return *reinterpret_cast<FrameStack*>(g_006cffa0); }

}  // namespace

// @gow1 001b6ec4 @gow2 002aa898  the base frame, pushed
void frame_stack_init() {
    auto* f = static_cast<be<u32>*>(mem::alloc(8));
    f[1] = 0;
    FrameStack& s = frames();
    s.top = f;
    s.index = u32(s.index) - 1;
    s.data.get()[u32(s.index)] = f;
}

// @gow1 001b69fc @gow2 002aa754
void* top_frame() { return frames().top.get(); }

// @gow1 001b6ae8 @gow2 002aa778
void* current_frame() { return frames().data.get()[u32(frames().index)].get(); }

}  // namespace gowc::engine
