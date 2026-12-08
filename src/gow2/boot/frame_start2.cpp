// SuperMedo God of War Collection PC - decompiled GOW2: the game's part of the frame start (GOW1 boot/main.cpp
// game_frame_start 0xa2ae0). As in GOW1: a changed 480p choice resets the display mode (keeping the video's mode
// bits 0x70) and rebuilds the texture layout in the VRAM heap; then the scripts' requests, the level queue and, in
// the states that run it, the player's frame step. GOW2 runs the step in states 2..7 and 0x14 too (GOW1: 4 while no
// save point loads, and 0x12).
#include "engine/render/frame_tables.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"
#include "gow1/render/gs_layout.h"
#include "gow1/render/video.h"

extern "C" {
extern gowc::be<gowc::u32> g_00576864;   // ProgressiveScan's setting (game_object2.cpp)
extern gowc::be<gowc::u32> g_00577e6c;   // the setting the display mode was last made for (GOW1 0x53b07c)
extern gowc::be<gowc::s32> g_00577de8;   // the game state (GOW1 0x53b080)
extern gowc::be<gowc::u32> g_00577e70;   // set: the player steps in any state (GOW1 0x53b084)
extern gowc::be<gowc::u32> g_00577968;   // the player
extern gowc::be<gowc::u32> g_0056b914;   // (GOW1 0x52b280)
extern gowc::be<gowc::u16> g_0056b9ac;   // the texture layout's page mask (texture_vram2.cpp)
extern gowc::u8 g_00822428[0x6c];        // the display-mode records (data_static_init.cpp)
}

namespace gowc::game {
void script_requests_run2();   // 0x2c3d8 (src/gow2/game/script_entities2.cpp)
void level_queue_frame2();     // 0x4227c (src/gow2/game/level_queue2.cpp)
void hero_items_frame2(u32 player);   // 0x8d340 the player's frame step (src/gow2/game/hero_stats2.cpp)
}
namespace gowc::boot {
void lock_print(const char* name);   // 0x2b70d0 (empty)
}
namespace gowc::render {
void texture_vram_drop2(engine::LevelSet* set);                                   // 0x27bb04 (texture_vram2.cpp)
void texture_vram_rebuild2(engine::LevelSet* set, u16 mask, s32 reclaim, s32 no_pools);   // 0x27b320
}

namespace gowc::boot {

namespace {

// @gow2 002b7038  a display mode set, the video's mode bits 0x70 kept
void video_set_display_mode_keep2(const render::DisplayMode* m) {
    const u32 kept = u32(render::g_video.mode) & 0x70;
    render::video_set_display_mode(m);
    render::g_video.mode = kept | u32(render::g_video.mode);
}

}  // namespace

// @gow2 000b7bf8  (GOW1 game_frame_start 0xa2ae0)
void game_frame_start2() {
    if (u32(g_00577e6c) != u32(g_00576864)) {
        lock_print("480P Toggle Lock");
        const auto* mode = reinterpret_cast<const render::DisplayMode*>(g_00822428 + (u32(g_00576864) == 0 ? 4 : 0x38));
        video_set_display_mode_keep2(mode);
        g_0056b914 = 1;
        auto* c12 = reinterpret_cast<engine::LevelSet*>(engine::obj_class_by_index(12));
        mem::heap_push(ptr<mem::Heap>(u32(render::g_gs_vram.heap)));
        render::texture_vram_drop2(c12);
        render::gs_layout_init();
        render::texture_vram_rebuild2(c12, u16(g_0056b9ac), 1, s32(render::g_gs_vram.no_slot_pools));
        mem::heap_pop();
        render::draw_rings_mark_pending(engine::obj_class_by_index(2));
    }
    g_00577e6c = u32(g_00576864);
    game::script_requests_run2();
    game::level_queue_frame2();
    const s32 state = g_00577de8;
    const bool runs = state == 0xb || u32(g_00577e70) != 0 || state == 0xd || state == 0xe || state == 0xc ||
                      state == 0x14 || u32(state - 2) <= 5;
    if (runs && u32(g_00577968) != 0) game::hero_items_frame2(u32(g_00577968));
}

}  // namespace gowc::boot
