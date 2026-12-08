// SuperMedo God of War Collection PC - decompiled GOW1: the frame stack's name registries (a red-black tree
// of {upper-case name hash, value} per frame).
#pragma once
#include "gowc/types.h"

namespace gowc::engine {

void* current_frame();                                       // 0x1b6ae8
void* top_frame();                                          // 0x1b69fc
u32 frame_find(void* frame, const char* name);              // 0x1b6fac 0 if none
u32 frame_find_hash(void* frame, u32 hash);                 // 0x1b6c54 0 if none
bool frame_has(void* frame, const char* name);              // 0x1b6fe0
void frame_set(void* frame, const char* name, u32 value);   // 0x1b70a4
u32 frame_get(void* frame, const char* name);               // 0x1b70d8 (the name must be there)
void* find_named(const char* name);                         // 0x1bdde0 current frame, else the world level
s32 find_named_s(const char* name, u32* found);             // 0x1bdbb0 the same, and whether it was found
struct Vec4;
Vec4* waypoint_point(Vec4* out, const u8* wp, u16 i);         // 0x1d14e4 its point i in the world (level_sets.cpp)
void* waypoint_find(const char* name);                       // 0x1d0f40 "CLI_WYP_<name>" (level_sets.cpp)
void* find_hashed(u32 hash);                                // 0x1bdcf0 current frame, else the world level
void frame_remove(void* frame, const char* name);            // 0x1b6e40 (the name must be there; frees it)
void frame_remove_hash(void* frame, u32 hash);               // 0x1b6cbc the same by the name's hash
u32 frame_register(void* frame, const char* name, u32 value);   // 0x1b6db0 the name's hash
u32 frame_register_hash(void* frame, u32 hash, u32 value);       // 0x1b6d20 the same for a hash
void* c24_hashed_find_or_make(u32 hash);                       // 0x1b2a20 a named record by hash, made if not there (c26_record.cpp)
u32 level_find(u8* level, const char* name);                 // 0x1cedc4
u32 level_find_hash(u8* level, u32 hash);                    // 0x1cecec
s32 level_find_s(u8* level, const char* name, u32* found);   // 0x1cee9c
bool level_forget(u8* level, const char* name);              // 0x1cefd4 removes it where level_find sees it

}  // namespace gowc::engine
