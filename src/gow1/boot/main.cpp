// SuperMedo God of War Collection PC - decompiled GOW1: main() and its file.
#include "gow1/boot/boot.h"
#include "gow1/engine/object.h"
#include "gow1/render/gs_layout.h"
#include "gow1/render/video.h"
#include "gow1/game/level_system.h"
#include "gow1/game/player.h"
#include "gow1/mem/heap.h"
#include "gow1/platform/media.h"
#include "gow1/sound/sound_init.h"

// not decompiled yet
extern "C" {
extern gowc::be<gowc::u32> g_00539c68;   // ProgressiveScan: the 480p mode chosen
extern gowc::be<gowc::u32> g_0053b07c;   // the 480p choice the display mode was last set for
extern gowc::be<gowc::u32> g_0052b280;   // set: the display mode changed
extern gowc::be<gowc::u16> g_0052b4d4;
extern gowc::be<gowc::s32> g_0053b080;   // the game flow state (0xb: playing)
extern gowc::be<gowc::u32> g_0053b084;
extern gowc::u8 g_006d0430[0x6c];        // the two display modes (+4: 720p, +0x38: 480p)
}
extern gowc::be<gowc::u32> g_player_obj;   // the player object (game/player.cpp)

namespace gowc::render { void draw_rings_mark_pending(engine::ObjClass* c); }   // 0x19b790 src/engine/render/frame_tables.cpp
namespace gowc::game {
void script_requests_run();   // script_requests.cpp 0x292b0
void level_queue_frame();     // level_queue.cpp 0x37e48
}
namespace gowc::engine {
void main_loop();       // main_loop.cpp 0x1bdf08
void main_shutdown();   // main_loop.cpp 0x1bdf54
struct LevelSet;
}
namespace gowc::render {
void texture_vram_drop(engine::LevelSet* set);                         // 0x184760 texture_vram.cpp
void texture_vram_rebuild(engine::LevelSet* set, u32 mask, s32 reclaim);   // 0x1862e0 texture_vram.cpp
}

namespace gowc::boot {

void platform_boot_hook();   // app_init.cpp
void app_setup();            // app_init.cpp

s32 g_argc;        // @gow1 006d049c
char** g_argv;     // @gow1 006d04a0

void spurs_setup();   // src/engine/boot/spurs_setup.cpp

void legal_screen_load();   // legal_screen.cpp

extern be<u32> g_loading_no_overlay;   // legal_screen.cpp 0x53b050
extern be<u32> g_loading_hidden;       // legal_screen.cpp 0x53b054

// @gow1 000a224c  nonzero when the game draws its own frames instead of the loading frame (the overlay-only
// flag or the hidden flag set)
u32 loading_frames_off() {
    if (u32(g_loading_no_overlay) != 0) return 1;
    return s32(g_loading_hidden) != 0 ? 1 : 0;
}

void lock_print(const char* name);   // app_init.cpp

// @gow1 000a2ae0  the game's part of the frame start: a changed 480p choice resets the display mode and
// rebuilds the screen layout (in the level heap); then the scripts' requests (0x292b0), the level queue (0x37e48) and, in the
// states that run it, the player's frame step (0x7a958)
void game_frame_start() {
    if (u32(g_0053b07c) != u32(g_00539c68)) {
        lock_print("480P Toggle Lock");
        const auto* mode = reinterpret_cast<const render::DisplayMode*>(g_006d0430 + (u32(g_00539c68) == 0 ? 4 : 0x38));
        render::video_set_display_mode(mode);   // (the PS3 passes 1, unused)
        engine::ObjClass* c12 = g_006cffd0[12].get();
        g_0052b280 = 1;
        mem::heap_push(ptr<mem::Heap>(u32(render::g_gs_vram.heap)));
        render::texture_vram_drop(reinterpret_cast<engine::LevelSet*>(c12));
        render::gs_layout_init();
        render::texture_vram_rebuild(reinterpret_cast<engine::LevelSet*>(c12), u32(u16(g_0052b4d4)), 1);
        mem::heap_pop();
        render::draw_rings_mark_pending(g_006cffd0[2].get());
    }
    g_0053b07c = u32(g_00539c68);
    game::script_requests_run();
    game::level_queue_frame();
    const s32 state = g_0053b080;
    const bool runs = state == 0xb || u32(g_0053b084) != 0 || state == 0xd || state == 0xe || state == 0xc ||
                      state == 0x12 || (state == 4 && !game::level_savept_loading());
    if (runs && u32(g_player_obj) != 0) game::player_items_frame(ptr<game::PlayerCtl>(u32(g_player_obj)));
}
}  // namespace gowc::boot
namespace gowc::vfs {
void init();
}
namespace gowc::engine {
void frame_stack_init();    // subsystems.cpp
void rb_node_pool_init();
void pad_init();
void script_types_register();
void sine_table_init();
void tweak_templates_init();
void frame_timing_update();
}  // namespace gowc::engine
namespace gowc::game {
void game_init();   // game_init.cpp
}
namespace gowc::boot {

// @gow1 001bdf78  the subsystems, in order
void subsystems_init() {
    engine::frame_stack_init();
    engine::rb_node_pool_init();
    vfs::init();
    engine::pad_init();
    sound::boot_init();
    engine::script_types_register();
    engine::sine_table_init();
    engine::tweak_templates_init();
    game::game_init();
    engine::frame_timing_update();
}

// @gow1 0016670c
int game_main(int argc, char** argv) {
    g_argc = argc;
    g_argv = argv;
    media::media_init(argc, argv, mem::g_heaps.boot_args.get());
    spurs_setup();
    media::media_fios_init();
    mem::setup_pools();
    platform_boot_hook();
    app_setup();
    legal_screen_load();
    subsystems_init();
    engine::main_loop();
    engine::main_shutdown();
    return 0;
}

// __static_initialization_and_destruction(1, 0xffff) of main's file: nothing to construct
// @gow1-inline 0016691c @gow2-twin 0025c4e0
// @gow1 00166920 @gow2-twin 000108ac @gow2-twin 000fbea4 @gow2-twin 00233a6c
void main_static_init() {}

}  // namespace gowc::boot
