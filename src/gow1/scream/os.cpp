// SuperMedo God of War Collection PC - decompiled GOW1: SCREAM core, the PS3 OS layer (see os.h).
#include "gow1/scream/os.h"

namespace gowc::snd {

static sys_lwmutex_t* lwmutex_of(s32 i) { return reinterpret_cast<sys_lwmutex_t*>(g_mutexes[i].lwmutex); }

// @gow1 003dfcc0 @gow2 00449f90
s32 acquire_tick_lock(s32 wait) {
    if (wait == 0) return tick_trylock();
    tick_lock();
    return 1;
}

// @gow1 003dfd10 @gow2 00449fe0
s32 join_thread(u64 thread_id) {
    be<u64> exit_value;   // the PS3 passes a scratch slot below its stack pointer
    return sys_ppu_thread_join(thread_id, &exit_value);
}

// @gow1 003dfd30 @gow2 0044a000
void mutex_unlock(s32 i) { sys_lwmutex_unlock(lwmutex_of(i)); }

// @gow1 003dfd68 @gow2 0044a038
void mutex_lock(s32 i) { sys_lwmutex_lock(lwmutex_of(i), 0); }

// @gow1 003dfda8 @gow2 0044a078
s32 mutex_trylock(s32 i) {
    if (sys_lwmutex_trylock(lwmutex_of(i)) == 0) return 0;
    return s32(0x8001000au);   // CELL_EBUSY, whatever the error was
}

// @gow1 003dfe10 @gow2 0044a0e0
void mutex_destroy(s32 i) {
    if (g_mutexes[i].used == 0) return;
    if (sys_lwmutex_destroy(lwmutex_of(i)) == 0)
        g_mutexes[i].used = 0;
    else
        print("SCREAM: couldn't destroy mutex!\n");
}

// @gow1 003dfec0 @gow2 0044a190
s32 mutex_create(const char* name) {
    if (g_mutexes_ready == 0) {
        for (ScreamMutex& m : g_mutexes) m.used = 0;
        g_mutexes_ready = 1;
    }
    for (s32 i = 0; i < 8; i++) {
        if (g_mutexes[i].used != 0) continue;
        sys_lwmutex_attribute_t attr;
        attr.protocol = 2;      // SYS_SYNC_PRIORITY
        attr.recursive = 0x10;  // SYS_SYNC_RECURSIVE
        attr.name[0] = 0;       // (the PS3 leaves the rest of the name as stack garbage)
        if (sys_lwmutex_create(lwmutex_of(i), &attr) != 0) break;
        g_mutexes[i].used = 1;
        return i;
    }
    print("SCREAM: couldn't create mutex %s\n", name);
    return -1;
}

// @gow1 003dfff0 @gow2 0044a2c0
u64 current_thread_id() {
    be<u64> id;
    if (sys_ppu_thread_get_id(&id) != 0) id = 0;
    return id;
}

// @gow1 003e0030 @gow2 0044a300
u64 create_thread(const char* name, sys_ppu_thread_entry entry, s32 priority, u32 stack_size) {
    be<u64> id;
    if (sys_ppu_thread_create(&id, entry, 0, priority, stack_size, 1, name) != 0) return 0;   // 1 = joinable
    return id;
}

// @gow1 003e0080 @gow2 0044a350
s32 file_read(s32 fd, void* buf, u32 size) {
    be<u64> nread = 0;   // left unset on the PS3 when the read fails
    s32 err = cellFsRead(fd, buf, size, &nread);
    if (err != 0) print("SCREAM: cellFsRead failed with error code -> %d\n", err);
    return s32(u32(u64(nread)));
}

// @gow1 003e00d0 @gow2 0044a3a0
s32 file_seek(s32 fd, s64 offset, s32 whence) {
    be<u64> pos;
    s32 err = cellFsLseek(fd, offset, whence, &pos);
    if (err != 0) {
        pos = 0;
        print("SCREAM: cellFsLSeek failed with error code -> %d\n", err);
    }
    return s32(u32(u64(pos)));
}

// @gow1 003e0120 @gow2 0044a3f0
s32 file_open(const char* path, s32 flags) {
    be<s32> fd;
    if (cellFsOpen(path, flags, &fd, nullptr, 0) != 0) {
        fd = -1;
        print("SCREAM: cellFsOpen failed for -> %s\n", path);
    }
    return fd;
}

}  // namespace gowc::snd
