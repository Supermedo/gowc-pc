// SuperMedo God of War Collection PC: game memory arena (below 4 GB, see docs/ARCHITECTURE.md).
#pragma once
#include "gowc/types.h"

namespace gowc::arena {

// Reserve the arena at startup. Fatal if the low address range is unavailable.
void init();

// Big blocks for the game's own heap managers (the PS3 code carved its heaps out of a few large
// allocations; the decompiled heap code does the same inside these blocks). Zero-filled, 128-byte aligned.
void* alloc_block(u32 size, u32 align = 128);
void free_block(void* p);

// true if p lies inside the arena
bool contains(const void* p);

}  // namespace gowc::arena

namespace gowc {
[[noreturn]] void fatal(const char* fmt, ...);
// called by the link stubs of functions nobody has decompiled yet (src/<game>/gen/stubs.cpp)
[[noreturn]] void not_decompiled(u32 ps3_addr);
// called by the link stubs of PS3 system functions nobody has implemented yet
[[noreturn]] void not_implemented(const char* ps3_function);
void log(const char* fmt, ...);
}  // namespace gowc
