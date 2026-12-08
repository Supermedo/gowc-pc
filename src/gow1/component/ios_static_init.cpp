// SuperMedo God of War Collection PC - decompiled GOW1: the <iostream> static initializers of the
// component translation units. Same shape as src/gow1/xpath/static_init.cpp: each unit owns an
// ios_base::Init and a _Winit byte, constructed by the .ctors wrapper and destroyed by the .dtors one.
#include "gowc/types.h"
#include "sdk/cxxrt.h"

extern "C" {
extern gowc::u8 g_008106a8, g_008106a9;
}

namespace gowc::component {

static void iostream_objects(int initialize, int priority, u8* init, u8* winit) {
    if (initialize == 1) {
        if (priority == 0xffff) {
            ::gowc::sdk::ios_base_init_construct(init);
            ::gowc::sdk::winit_construct(winit);
        }
    } else if (initialize == 0 && priority == 0xffff) {
        ::gowc::sdk::winit_destruct(winit);
        ::gowc::sdk::ios_base_init_destruct(init);
    }
}

// component system (XML-defined components)
// @gow1 002f2d30 @gow2 00343be8
static void component_init_and_destruction(int i, int p) { iostream_objects(i, p, &g_008106a8, &g_008106a9); }
// @gow1 002f2de8 @gow2 00343ca0
void component_static_init() { component_init_and_destruction(1, 0xffff); }
// @gow1 002f2dd8 @gow2 00343c90
void component_static_term() { component_init_and_destruction(0, 0xffff); }

// @gow1 002f2d00 @gow2 00343bb8 @gow1 002f2d18 @gow2 00343bd0
void component_clear_quad(u32* p) {
    p[3] = 0;
    p[0] = 0;
    p[1] = 0;
    p[2] = 0;
}

}  // namespace gowc::component
