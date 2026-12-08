// SuperMedo God of War Collection PC - GOW1 boot: main() and what runs before it.
#pragma once
#include "gowc/types.h"
#include "sdk/cxxrt.h"

namespace gowc::boot {

extern s32 g_argc;          // 0x6d049c
extern char** g_argv;       // 0x6d04a0 (host pointers: only main() and the media check read them)

void run_static_initializers();   // the PS3 .ctors table, in its run order
void run_static_terminators();    // the PS3 .dtors table, in its run order (static_term.cpp)
int game_main(int argc, char** argv);   // 0x16670c, the PS3 main()

void spurs_setup();          // 0x14f3dc
void main_static_init();     // 0x166920 (this file's statics need no construction)

// ---- the iostream statics of a source file
// Every GOW1 source file that includes <iostream> gets two one-byte static objects from Dinkumware:
// std::ios_base::Init (the first one constructed sets up cin/cout/cerr/clog) and std::_Winit (the same for
// the wide streams). The file's static initializer constructs both; its .dtors entry destroys them in
// reverse order. Their constructors and destructors are C++ library code (src/sdk/ps3std, relinked there).
struct IosInit {
    u8 narrow;   // +0 std::ios_base::Init
    u8 wide;     // +1 std::_Winit
};
GOWC_SIZE(IosInit, 2);

}  // namespace gowc::boot

// not decompiled yet (Dinkumware, being re-implemented in src/sdk/ps3std)
extern "C" {
}

namespace gowc::boot {

inline void construct(IosInit* s) {
    ::gowc::sdk::ios_base_init_construct(&s->narrow);
    ::gowc::sdk::winit_construct(&s->wide);
}
inline void destruct(IosInit* s) {
    ::gowc::sdk::winit_destruct(&s->wide);
    ::gowc::sdk::ios_base_init_destruct(&s->narrow);
}

}  // namespace gowc::boot
