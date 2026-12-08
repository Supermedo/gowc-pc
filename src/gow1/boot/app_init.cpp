// SuperMedo God of War Collection PC - decompiled GOW1: small boot steps main and the app setup call.
#include "gowc/types.h"
#include "gow1/render/video.h"

extern "C" {
extern gowc::u8 g_006d0430[0x6c];
extern gowc::be<gowc::u32> g_0069e1dc;
}
namespace gowc::engine { void class_registry_init(); }   // class_registry.cpp
namespace gowc::game { void engine_init(void (*frame)()); }   // factory_init.cpp
namespace gowc::engine { void game_frame(); }   // main_loop.cpp 0x1bded4

namespace gowc::boot {

// main's platform hook: empty in the retail build
// @gow1 001cb308 @gow2 002b71a8
void platform_boot_hook() {}

// the video frame counters: frame at the frame start, _00 just before the frame end
// @gow1 001cb064 @gow2 002b6e84
void video_frame_begin() { render::g_video.frame = s32(render::g_video.frame) + 1; }
// @gow1 001cb04c @gow2 002b6e6c
void video_frame_counted() { render::g_video._00 = u32(render::g_video._00) + 1; }

// debug hooks, empty in the retail build
// @gow1 001cb048 @gow2 002b6e68
void frame_end_hook() {}
// @gow1 001dcf0c @gow2 002d5c80
void video_wait_hook() {}
// @gow1 001cb254 @gow2 002b70d0  a profiler marker (empty)
void lock_print(const char*) {}
// @gow1 001c42e8  (called before the frame's FINISH packet)
void frame_finish_hook() {}

// 0x69e1d0 +0xc: a capacity of 0x100 set before the app's object type tables are built
// @gow1 00170758 @gow2 00266518
void set_object_capacity() { g_0069e1dc = 0x100; }

// the app setup main calls after the memory pools
// @gow1 001bdfe4
void app_setup() {
    set_object_capacity();
    engine::class_registry_init();
    render::video_init(reinterpret_cast<const render::DisplayMode*>(g_006d0430 + 4));
    game::engine_init(engine::game_frame);
}

}  // namespace gowc::boot
