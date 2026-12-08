// SuperMedo God of War Collection PC - decompiled GOW1: small leftovers next to the
// render code: class 12's (Tex) set slot 0x3c (the textures laid out in VRAM again after a level's records),
// the script restart-time getter, the object handle table's release and the model pass reset.
#include "gow1/engine/level_set.h"
#include "gow1/engine/object.h"
#include "gow1/game/script_entities.h"
#include "gow1/render/gs_layout.h"
#include "gow1/mem/heap.h"
#include "gowc/types.h"

extern "C" {
extern gowc::be<gowc::u16> g_0052b4d4;   // the VRAM slot mask (main.cpp)
extern gowc::bep<void> g_0053a6b4;       // the object handle table (level_loader.cpp)
}

namespace gowc::render {
void texture_vram_drop(engine::LevelSet* set);                         // 0x184760 texture_vram.cpp
void texture_vram_rebuild(engine::LevelSet* set, u32 mask, s32 reclaim);   // 0x1862e0 texture_vram.cpp

// class 12's set (vtable 0x4d55e0) slot 0x3c, called by 0x1bd83c once a level's records are in: in class
// 12's heap, the textures leave VRAM and are laid out again (no reclaim)
// @gow1 00389c78
void c12_set_textures_relayout(engine::ObjClass* c) {
    mem::heap_push(ptr<mem::Heap>(u32(render::g_gs_vram.heap)));
    auto* set = reinterpret_cast<engine::LevelSet*>(c);
    texture_vram_drop(set);
    texture_vram_rebuild(set, u32(u16(g_0052b4d4)), 0);
    mem::heap_pop();
}
}  // namespace gowc::render

namespace gowc::game {
// @gow1 000187cc  (script_set_4154's getter)
f32 script_get_4154() { return f32(g_script_variables._4154); }

// the object handle table freed (slot_table_create 0x663cc makes it)
// @gow1 00066384
void slot_table_destroy() {
    if (g_0053a6b4) mem::free_checked(g_0053a6b4.get());
    g_0053a6b4 = nullptr;
}
}  // namespace gowc::game

namespace gowc::engine {
// @gow1 0018f5b0 @gow2-twin 002858c8
s32 model_pass_reset() {
    g_model_pass._00 = 0;
    return 0;
}
}  // namespace gowc::engine
