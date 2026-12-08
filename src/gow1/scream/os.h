// SuperMedo God of War Collection PC - decompiled GOW1: SCREAM core, the PS3 OS layer (0x3dfcc0..0x3e0188):
// the tick lock as a blocking/non-blocking pair, SCREAM's 8 recursive mutexes (g_mutexes), threads and
// cellFs file access with SCREAM's error messages.
#pragma once
#include "gow1/scream/scream.h"
#include "sdk/ps3_api.h"

namespace gowc::snd {

s32 acquire_tick_lock(s32 wait);           // 0x3dfcc0 1 if locked (wait != 0 always locks)
s32 join_thread(u64 thread_id);            // 0x3dfd10
void mutex_unlock(s32 i);                  // 0x3dfd30
void mutex_lock(s32 i);                    // 0x3dfd68
s32 mutex_trylock(s32 i);                  // 0x3dfda8 0, or CELL_EBUSY (0x8001000a) on any error
void mutex_destroy(s32 i);                 // 0x3dfe10
s32 mutex_create(const char* name);        // 0x3dfec0 index, -1 if none is free or creation fails
u64 current_thread_id();                   // 0x3dfff0 0 on error
u64 create_thread(const char* name, sys_ppu_thread_entry entry, s32 priority, u32 stack_size);   // 0x3e0030 0 on error
s32 file_read(s32 fd, void* buf, u32 size);   // 0x3e0080 bytes read
s32 file_seek(s32 fd, s64 offset, s32 whence);   // 0x3e00d0 new position (low 32 bits), 0 on error
s32 file_open(const char* path, s32 flags);   // 0x3e0120 fd, -1 on error

}  // namespace gowc::snd
