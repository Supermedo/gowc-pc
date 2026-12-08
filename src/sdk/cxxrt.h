// SuperMedo God of War Collection PC - SDK replacement: the C++ runtime (see cxxrt.cpp).
#pragma once
#include "gowc/types.h"

namespace gowc::sdk {

// stands for the Dinkumware/libsupc++ static initializers in the PS3 .ctors table
void cxx_runtime_static_init();

// The one-byte std::ios_base::Init / std::_Winit objects every <iostream> user has. On the PS3 the first
// construction builds cin/cout/cerr/clog (wide: wcin/...) and the last destruction flushes them. The game
// writes nothing through the standard streams, so natively only the reference count is kept.
void ios_base_init_construct(u8* obj);
void ios_base_init_destruct(u8* obj);
void winit_construct(u8* obj);
void winit_destruct(u8* obj);

// __cxa_pure_virtual (0x341a70): a call through an abstract slot ends the program
[[noreturn]] void pure_virtual_called();

}  // namespace gowc::sdk
