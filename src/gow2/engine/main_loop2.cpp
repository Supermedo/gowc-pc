// SuperMedo God of War Collection PC - decompiled GOW2: the main loop (GOW1 src/gow1/engine/main_loop.cpp). The
// same code: the run loop pumps the system events, runs the per-frame callback (the game frame: every class
// manager, the game update, the frame timing) and gives the asset manager 5 ms, until the system asks the game to
// exit. GOW2's renderer state keeps the callback and the asset manager at +0x3460c / +0x34610, its game update and
// frame timing are its own.
#include "gowc/types.h"
#include "gow1/mem/heap.h"
#include "gow1/platform/sysutil_manager.h"

namespace gowc::render { extern u8 g_renderer_state[]; }   // 0x6ba098 (src/gow2/render/renderer_state.cpp)
namespace gowc::assets {
struct AssetManager;
void asset_manager_tick(AssetManager* m, f64 budget);   // 0x1e50f0
}

extern "C" {
// GOW2 globals (not named yet)
extern gowc::be<gowc::u32> g_00822428;   // the main loop is over
// not decompiled yet (GOW2)
}

namespace gowc::game {
u32 game_update2();   // 0xb9ab8 (src/gow2/game/game_flow2.cpp)
}

namespace gowc::engine {

void classes_update();          // 0x2b2274 (src/engine/engine/main_loop.cpp)
void frame_timing_update2();    // 0x2b6c44 (src/gow2/engine/frame_timing2.cpp)

namespace {

bfn<void()>& frame_callback() { return *reinterpret_cast<bfn<void()>*>(render::g_renderer_state + 0x3460c); }
assets::AssetManager* asset_manager() {
    return reinterpret_cast<bep<assets::AssetManager>*>(render::g_renderer_state + 0x34610)->get();
}

}  // namespace

// @gow2 002b29e4  GOW1 game_frame 0x1bded4
void game_frame2() {
    classes_update();
    game::game_update2();
    frame_timing_update2();
}

// @gow2 002428a4  GOW1 app_run 0x14fda8 (data pair)
void app_run2() {
    for (;;) {
        platform::sysutil_poll(platform::g_sysutil.get());
        platform::SysutilBase* s = platform::g_sysutil.get();
        if (s->exit_requested && s->_05) break;
        frame_callback()();
        mem::heap_push(mem::g_heaps.bp);
        assets::asset_manager_tick(asset_manager(), 0.005f);
        mem::heap_pop();
    }
    g_00822428 = 1;
}

// @gow2 002b2a18  GOW1 main_loop 0x1bdf08
void main_loop2() {
    app_run2();
    while (!u32(g_00822428)) game_frame2();
}

}  // namespace gowc::engine
