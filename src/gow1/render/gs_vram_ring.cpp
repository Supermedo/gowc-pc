// SuperMedo God of War Collection PC - decompiled GOW1: the texture VRAM ring.
//
// Textures without a slot pool of their own (g_006a0754[block table] null) get their VRAM from a ring of
// pages starting at g_006a0048: each new one goes right after the newest (g_006a0040) when it fits below
// page 0x200, else back at the start of the ring (it becomes the oldest, g_006a0044); textures in the ring
// whose slot the new one now overlaps are evicted (slot freed, no longer in VRAM). The textures are linked
// through +0x48 (towards older) / +0x4c (towards newer). PSMT8H textures (flag 1) are placed in the page maps
// instead (gs_layout / gs_vram.cpp) and given back with vram_release.
#include "gow1/mem/heap.h"
#include "gow1/render/gs_layout.h"
#include "gow1/render/gs_texture.h"

extern "C" {
}

namespace gowc::render {


// vram_ring_remove (0x184100) moved to src/engine/render/vram_slot.cpp (GOW2 shares it)
void vram_ring_remove(GsTexture* t, void* /*slot*/);

// vram_ring_insert (0x184178) and vram_slot_take (0x184900) moved to src/engine/render/vram_slot.cpp (GOW2 shares them)

// @gow1 00185e9c  a ring texture used this frame becomes the newest (the next one goes after it)
void vram_slot_touch(GsTexture* t) {
    if (t->flags & kGsTexAlpha) return;
    if (u32(render::g_gs_vram.table_pools[u32(t->block_table)]) != 0) return;
    render::g_gs_vram.ring_newest = addr_of(t);
}

// vram_slot_free (0x185ed0) moved to src/engine/render/vram_slot.cpp (GOW2 shares it)
void vram_slot_free(u8* slot);

}  // namespace gowc::render
