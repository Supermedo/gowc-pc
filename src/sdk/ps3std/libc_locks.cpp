// SuperMedo God of War Collection PC - decompiled GOW1: the C library's lock table (xmtx / _Lockit).
//
// 0x8107d8: the number of usable slots (0 until crt_start runs _Initlocks, 5 after), then five recursive
// locks for _Lockit(0..4) (0 locale, 1 malloc, 2 stream, 3 debug, 4 file table) and one per standard FILE.
// _Lockit on a slot past the count does nothing (that is how the library runs before _Initlocks).
#include <mutex>

#include "gowc/types.h"
#include "sdk/ps3std/locale.h"

namespace gowc::ps3std {

void rec_unlock(RecLock* L);   // 0x3282b8
void rec_lock(RecLock* L);     // 0x3282fc
void rec_destroy(RecLock* L);  // 0x3283a4
void rec_create(RecLock* L);   // 0x3283f8

namespace {

struct RecLockSpace {
    alignas(8) u8 bytes[0x28];   // a RecLock (count, owner, sys_lwmutex_t)
};

struct LockTable {
    be<s32> count;                 // 0x000
    u8 _pad4[4];
    RecLockSpace locks[5];         // 0x008 _Lockit slots
    RecLockSpace file_locks[3];    // 0x0d0 stdin / stdout / stderr
    be<s32> filemax;               // 0x148 0x100
};

LockTable g_locks;   // 0x8107d8

RecLock* lock_at(RecLockSpace& s) { return reinterpret_cast<RecLock*>(s.bytes); }

// The host has no crt_start: the table is set up the first time a lock is taken (after the host's static
// constructors, which the native lwmutex table needs).
void ensure_initlocks() {
    static std::once_flag once;
    std::call_once(once, [] { locks_init(); });
}

}  // namespace

// _Lockit's unlock
// @gow1 00322f90 @gow2 00371d48
void unlock_stdio_slot(s32 idx) {
    if (idx < s32(g_locks.count)) rec_unlock(lock_at(g_locks.locks[idx]));
}

// _Unlockfile(f): the FILE's own lock (+0x44)
// @gow1 00322fdc @gow2 00371d94
void unlock_file(void* f) {
    if (f) rec_unlock(ptr<RecLock>(*reinterpret_cast<be<u32>*>(static_cast<u8*>(f) + 0x44)));
}

// _Lockit's lock
// @gow1 0032300c @gow2 00371dc4
void lock_stdio_slot(s32 idx) {
    ensure_initlocks();
    if (idx < s32(g_locks.count)) rec_lock(lock_at(g_locks.locks[idx]));
}

// _Lockfile(f)
// @gow1 00323058 @gow2 00371e10
void lock_file(void* f) {
    if (f) rec_lock(ptr<RecLock>(*reinterpret_cast<be<u32>*>(static_cast<u8*>(f) + 0x44)));
}

// _Initlocks (crt_start): the standard FILEs' locks, then the _Lockit slots. The PS3 also points each
// standard FILE's lock (+0x44) at file_locks[its fd]; the port's stdio is the host's (sdk/ps3std/
// libc_stdio.cpp) and has no PS3 FILE objects to point.
// @gow1 00323088 @gow2 00371e40
void locks_init() {
    for (auto& l : g_locks.file_locks) rec_create(lock_at(l));
    g_locks.filemax = 0x100;
    for (auto& l : g_locks.locks) rec_create(lock_at(l));
    g_locks.count = 5;
}

// _Termlocks
// @gow1 00323180 @gow2 00371f38
void locks_fini() {
    g_locks.count = 0;
    g_locks.filemax = 0;
    for (auto& l : g_locks.locks) rec_destroy(lock_at(l));
}

// _Getptolower(): the "C" tolower table (indexable by -1..255)
// @gow1 003231dc @gow2 00371f94
const be<s16>* get_ptolower() { return &g_c_tables.lower[1]; }

}  // namespace gowc::ps3std

extern "C" {
void fn_00322f90(gowc::s32 idx) { gowc::ps3std::unlock_stdio_slot(idx); }
void fn_00322fdc(void* f) { gowc::ps3std::unlock_file(f); }
void fn_0032300c(gowc::s32 idx) { gowc::ps3std::lock_stdio_slot(idx); }
void fn_00323058(void* f) { gowc::ps3std::lock_file(f); }
void fn_00323088() { gowc::ps3std::locks_init(); }
void fn_00323180() { gowc::ps3std::locks_fini(); }
}
