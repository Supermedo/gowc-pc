// SuperMedo God of War Collection PC - decompiled GOW1: the main loop. game_main hands the frame to the run
// loop (0x14fda8), which pumps the system events, runs the per-frame callback app_setup registered (the
// game frame 0x1bded4: every class manager, the game update, the frame timing) and gives the asset manager
// 5 ms, until the system asks the game to exit.
#include "gowc/types.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"
#include "gow1/platform/sysutil_manager.h"

namespace gowc::render { extern u8 g_renderer_state[0x134980]; }   // 0x563a78
namespace gowc::assets {
struct AssetManager;
void asset_manager_tick(AssetManager* m, f64 budget);   // 0x2c1f18
}

extern "C" {
extern gowc::u8 g_006d0430[0x6c];   // +0: the main loop is over (boot/app_init.cpp owns the rest)
// not decompiled yet
}
namespace gowc::render {
void render_shutdown();   // 0x14f43c screen_fade.cpp
}


namespace gowc::game {
u32 game_update();   // 0xa6b84 game_flow.cpp
}

namespace gowc::engine {

void classes_update();   // src/engine/engine/main_loop.cpp
void frame_timing_update();   // subsystems.cpp

namespace {

be<u32>& main_loop_done() { return *reinterpret_cast<be<u32>*>(g_006d0430); }

// the renderer state's run-loop words (factory_init.cpp writes them)
bfn<void()>& frame_callback() { return *reinterpret_cast<bfn<void()>*>(render::g_renderer_state + 0x34624); }
assets::AssetManager* asset_manager() {
    return reinterpret_cast<bep<assets::AssetManager>*>(render::g_renderer_state + 0x34628)->get();
}

}  // namespace

// @gow1 001bded4 @gow2-open 002b29e4  the game's frame (the run loop's callback)
void game_frame() {
    classes_update();
    game::game_update();
    frame_timing_update();
}

// @gow1 0014fda8  the run loop: system events, the frame, then 5 ms for the asset manager on the boot
// heap; until the system asked to exit and nothing holds the exit back. Then the main loop is over.
void app_run() {
    for (;;) {
        platform::sysutil_poll(platform::g_sysutil.get());
        platform::SysutilBase* s = platform::g_sysutil.get();
        if (s->exit_requested && s->_05) break;
        frame_callback()();
        mem::heap_push(mem::g_heaps.bp);
        assets::asset_manager_tick(asset_manager(), 0.005f);
        mem::heap_pop();
    }
    main_loop_done() = 1;
}

// @gow1 001bdf08 @gow2-open 002b2a18  the main loop (game_main): the run loop, then frames until the loop is over (the run loop
// only returns once it is, so the frames after it never run)
void main_loop() {
    app_run();
    while (!u32(main_loop_done())) game_frame();
}

}  // namespace gowc::engine
