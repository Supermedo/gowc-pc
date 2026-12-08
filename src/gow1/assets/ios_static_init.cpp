// SuperMedo God of War Collection PC - decompiled GOW1: the <iostream> static initializers of the
// assets translation units. Same shape as src/gow1/xpath/static_init.cpp: each unit owns an
// ios_base::Init and a _Winit byte, constructed by the .ctors wrapper and destroyed by the .dtors one.
#include "gowc/types.h"
#include "sdk/cxxrt.h"

extern "C" {
extern gowc::u8 g_008106a0, g_008106a1, g_00810688, g_00810689, g_00810618, g_00810619;
}

namespace gowc::assets {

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

// GameObject identifiers, second unit
// @gow1 002deb44 @gow2 0033c124
static void identifiers_b_init_and_destruction(int i, int p) { iostream_objects(i, p, &g_008106a0, &g_008106a1); }
// @gow1 002debfc @gow2 0033c1dc
void identifiers_b_static_init() { identifiers_b_init_and_destruction(1, 0xffff); }
// @gow1 002debec @gow2 0033c1cc
void identifiers_b_static_term() { identifiers_b_init_and_destruction(0, 0xffff); }

// GameObject identifiers, first unit
// @gow1 002db424 @gow2 00338a04
static void identifiers_a_init_and_destruction(int i, int p) { iostream_objects(i, p, &g_00810688, &g_00810689); }
// @gow1 002db4dc @gow2 00338abc
void identifiers_a_static_init() { identifiers_a_init_and_destruction(1, 0xffff); }
// @gow1 002db4cc @gow2 00338aac
void identifiers_a_static_term() { identifiers_a_init_and_destruction(0, 0xffff); }

// asset packages (async load)
// @gow1 002c4230 @gow2 00329400
static void packages_init_and_destruction(int i, int p) { iostream_objects(i, p, &g_00810618, &g_00810619); }
// @gow1 002c42e8 @gow2 003294b8
void packages_static_init() { packages_init_and_destruction(1, 0xffff); }
// @gow1 002c42d8 @gow2 003294a8
void packages_static_term() { packages_init_and_destruction(0, 0xffff); }

}  // namespace gowc::assets
