// SuperMedo God of War Collection PC - decompiled GOW2: main() (GOW1: src/gow1/boot/main.cpp game_main). The
// same order as GOW1's, with two calls where GOW1 has three (app setup, the legal screen, the subsystems):
// 0x2b2b00 (near GOW1's app setup) and 0x2b2a88 (the subsystems: frame stack, rb pool, vfs, pads, sound, ...).
#include <cstring>

#include "gowc/types.h"

extern "C" {
extern gowc::be<gowc::s32> g_00822494;   // argc (GOW1 0x6d049c)
extern gowc::be<gowc::u32> g_00822498;   // argv (GOW1 0x6d04a0)
// not decompiled yet (GOW2)
}

namespace gowc::boot {
void spurs_setup();          // src/engine/boot/spurs_setup.cpp
void platform_boot_hook();   // app_init.cpp
void app_setup2();           // app_setup.cpp
void subsystems_init2();     // app_setup.cpp
}
namespace gowc::media {
extern be<s32> g_media_type;   // gow1/platform/media.cpp (GOW2 0x56ba5c, -1 until main sets it)
void media_fios_init();     // gow1/platform/media_fios.cpp (GOW2 0x2b49e8: "/gow2.psarc")
}
namespace gowc::mem {
void setup_pools();          // src/gow2/mem/setup.cpp
}
namespace gowc::engine {
void main_shutdown();        // src/engine/engine/main_loop.cpp
void main_loop2();           // 0x2b2a18 (src/gow2/engine/main_loop2.cpp)
}

namespace gowc::boot {

// the media the game runs from: 0 the disc ("cdrom..."), 1 anything else; GOW2 has no host-root case (GOW1
// copies the boot arguments' root when argc is 0) and keeps the type when argc is 0
// @gow2 002b33e8
s32 media_init2(s32 argc, char** argv) {
    if (argc != 0) media::g_media_type = std::strncmp(argv[0], "cdrom", 5) == 0 ? 0 : 1;
    return media::g_media_type;
}

// @gow2 0025c444
int game_main2(int argc, char** argv) {
    g_00822494 = argc;
    g_00822498 = u32(uintptr_t(argv));
    media_init2(argc, argv);   // (the boot arguments word 0x7efb80 is passed too, unused)
    spurs_setup();
    media::media_fios_init();
    mem::setup_pools();
    platform_boot_hook();
    app_setup2();
    subsystems_init2();
    engine::main_loop2();   // 0x2b2a18 (src/gow2/engine/main_loop2.cpp)
    engine::main_shutdown();
    return 0;
}

}  // namespace gowc::boot
