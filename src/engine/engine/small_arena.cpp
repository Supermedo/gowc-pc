// SuperMedo God of War Collection PC - decompiled (both games): the small frame arena's per-frame callback
// (split verbatim from gow1/engine/level_sets.cpp).
#include "gow1/render/vif_packet.h"

namespace gowc::engine {

// @gow1 00397184 @gow2 0042bae4  the small arena's per-frame callback (video_init registers it): the arena's packets end
// with a DMA RET tag on a 16-byte boundary
void small_arena_end() {
    render::vif::align16();
    be<u32>* p = g_0069e1d0.get();
    p[1] = 0u;
    p[0] = 0x60000000u;   // RET
    g_0069e1d0 = p + 2;
}

}  // namespace gowc::engine
