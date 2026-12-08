// SuperMedo God of War Collection PC - decompiled GOW1: the <iostream> static initializers of the
// fx translation units. Same shape as src/gow1/xpath/static_init.cpp: each unit owns an
// ios_base::Init and a _Winit byte, constructed by the .ctors wrapper and destroyed by the .dtors one.
#include "gow1/fx/fx_tail.h"
#include "gowc/types.h"
#include "sdk/cxxrt.h"


namespace gowc::fx {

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

// effect evaluators, last unit
// @gow1 002c0e20 @gow2 001e3ff8
static void evaluators_tail_init_and_destruction(int i, int p) { iostream_objects(i, p, &g_asset_log.ios_init, &g_asset_log.winit); }
// @gow1 002c0ed8 @gow2 001e40b0
void evaluators_tail_static_init() { evaluators_tail_init_and_destruction(1, 0xffff); }
// @gow1 002c0ec8 @gow2 001e40a0
void evaluators_tail_static_term() { evaluators_tail_init_and_destruction(0, 0xffff); }

}  // namespace gowc::fx
