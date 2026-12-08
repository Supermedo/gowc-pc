// SuperMedo God of War Collection PC - SDK replacement: the parts of the PS3 C library whose results
// must live in the game arena (32-bit addresses). String/memory functions map to the host C runtime.
#pragma once
#include "gowc/types.h"

namespace gowc::sdk {

void libc_init();   // creates the C heap inside the arena
void* malloc(u32 size);
void* memalign(u32 align, u32 size);
void* calloc(u32 n, u32 size);
void* realloc(void* p, u32 size);
void free(void* p);

// rand (0x31e884): the PS3 C library's generator, per thread: a linear congruential generator
// (1664525, 1013904223, seed 1) shuffled through a 32-entry table; returns 0..0x3fffffff.
s32 rand();

// strnicmp (0x324498): case-insensitive compare of at most n chars (C locale)
s32 strnicmp(const char* a, const char* b, u32 n);
s32 stricmp(const char* a, const char* b);   // 0x3243d8

}  // namespace gowc::sdk
