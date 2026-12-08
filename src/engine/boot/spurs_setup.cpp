// SuperMedo God of War Collection PC - decompiled GOW1 / GOW2 (same code): the SPURS manager made at boot.
// Moved verbatim from src/gow1/boot/main.cpp so gow2 builds it too.
#include "gow1/mem/heap.h"

// not decompiled yet
extern "C" {
extern gowc::bep<void> g_00810340;       // the SPURS manager
}

namespace gowc::engine {
void spurs_manager_construct(void* self);   // spurs_manager.cpp
}

namespace gowc::boot {

// @gow1 0014f3dc @gow2 00242310
void spurs_setup() {
    mem::heap_push(mem::g_heaps.bp);
    void* spurs = mem::alloc(0x38);
    engine::spurs_manager_construct(spurs);
    g_00810340 = spurs;
    mem::heap_pop();
}

}  // namespace gowc::boot
