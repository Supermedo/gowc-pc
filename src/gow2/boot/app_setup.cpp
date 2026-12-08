// SuperMedo God of War Collection PC - decompiled GOW2: the app setup and the subsystems' init main calls
// (GOW1: src/gow1/boot/app_init.cpp app_setup, src/gow1/boot/main.cpp subsystems_init). GOW2 moves the engine
// init (the renderer, assets, sysutil) from the app setup to the start of the subsystems' init and has no
// legal-screen load between them.
#include "gowc/types.h"
#include "gow1/render/video.h"

extern "C" {
extern gowc::u8 g_00822428[0x6c];   // the display-mode records (GOW1 0x6d0430; data_static_init.cpp)
// not decompiled yet (GOW2)
}

namespace gowc::boot {
void set_object_capacity();   // app_init.cpp
}
namespace gowc::engine {
void class_registry_init();   // class_registry.cpp
void frame_stack_init();      // 0x2aa898 (src/engine/engine/frame_stack.cpp)
void rb_node_pool_init();     // 0x2abf3c (src/gow2/engine/rb_node_pool.cpp)
void dyna_desc_register_pending();   // 0x2aaf0c (same file)
void pad_init();              // 0x2b5750
void script_types_register(); // 0x2d22ac (src/gow2/engine/script_types.cpp)
void sine_table_init();       // 0x2283bc (src/engine/engine/sine_table.cpp)
void frame_timing_update2();  // 0x2b6c44 (src/gow2/engine/frame_timing2.cpp)
void game_frame2();           // 0x2b29e4 (src/gow2/engine/main_loop2.cpp)
}
namespace gowc::sound {
void boot_init();             // 0x2b4fc4
}
namespace gowc::game {
void engine_init(void (*frame)());   // factory_init.cpp (GOW2 0x24a3d8)
void game_init2();                   // 0xb775c (src/gow2/game/game_init.cpp)
void view_packets_build2();          // 0x23b264 (src/gow2/game/view_packets2.cpp)
}

namespace gowc::boot {

// @gow2 002b2b00
void app_setup2() {
    set_object_capacity();
    engine::class_registry_init();
    render::video_init(reinterpret_cast<const render::DisplayMode*>(g_00822428 + 4));
}

// the subsystems, in order
// @gow2 002b2a88
void subsystems_init2() {
    game::engine_init(engine::game_frame2);
    engine::frame_stack_init();
    engine::rb_node_pool_init();
    engine::dyna_desc_register_pending();
    engine::pad_init();
    sound::boot_init();
    engine::script_types_register();
    engine::sine_table_init();
    game::game_init2();
    game::view_packets_build2();   // 0x23b264 (src/gow2/game/view_packets2.cpp)
    engine::frame_timing_update2();   // 0x2b6c44 (src/gow2/engine/frame_timing2.cpp)
}

}  // namespace gowc::boot
