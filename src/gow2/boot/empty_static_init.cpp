// SuperMedo God of War Collection PC - decompiled GOW2: .ctors entries with nothing to construct that GOW2
// has on its own (GOW1's are in src/gow1/boot/empty_static_init.cpp, which gow2 compiles too).
#include "gowc/types.h"

namespace gowc::boot {

// a bare blr (the GOW1 copies of this empty function are all tagged on render/default_shader.cpp's nop)
// @gow2 00280988
void empty_static_init_00280988() {}

// __static_initialization_and_destruction(1, 0xffff) of main's file: nothing to construct (GOW1's is in
// src/gow1/boot/main.cpp, which gow2 does not compile: GOW2's main 0x25c444 differs)
// @gow2-inline 0025c4e0
// @gow2 000108ac @gow2 000fbea4 @gow2 00233a6c
void main_static_init() {}

}  // namespace gowc::boot
