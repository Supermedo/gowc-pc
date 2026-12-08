// SuperMedo God of War Collection PC - CRT recursive lwmutex + pthread_once helpers.
#include "gowc/types.h"
#include "sdk/ps3_api.h"

extern "C" {
[[noreturn]] void fn_0032cfc0();
}

namespace gowc::ps3std {

using gowc::ps3::sys_lwmutex_attribute_t;
using gowc::ps3::sys_lwmutex_t;

// Layout matches the CRT object: count @0, owner @8, sys_lwmutex_t @16.
struct RecLock {
    be<s32> count;
    u32 pad;
    be<u64> owner;
    sys_lwmutex_t mtx;
};
static_assert(sizeof(RecLock) >= 16 + 24);

namespace {

sys_lwmutex_t g_once_mtx{};
bool g_once_mtx_ready = false;

sys_lwmutex_attribute_t default_attr() {
    sys_lwmutex_attribute_t a{};
    a.protocol = 2;      // SYS_SYNC_PRIORITY
    a.recursive = 0x20;  // NOT_RECURSIVE (inner mutex; recursion is software)
    return a;
}

}  // namespace

// Recursive unlock.
// @gow1 003282b8 @gow2 00377070
void rec_unlock(RecLock* L) {
    s32 n = s32(L->count) - 1;
    L->count = n;
    if (n == 0) sys_lwmutex_unlock(&L->mtx);
}

// Recursive lock (same-thread reenter).
// @gow1 003282fc @gow2 003770b4
void rec_lock(RecLock* L) {
    be<u64> tid = 0;
    sys_ppu_thread_get_id(&tid);
    if (s32(L->count) != 0 && u64(L->owner) == u64(tid)) {
        L->count = s32(L->count) + 1;
        return;
    }
    if (sys_lwmutex_lock(&L->mtx, 0) == 0) {
        L->owner = u64(tid);
        L->count = 1;
    }
}

// Destroy the inner lwmutex of a RecLock.
// @gow1 003283a4 @gow2 0037715c
void rec_destroy(RecLock* L) { sys_lwmutex_destroy(&L->mtx); }

// Destroy the process-wide once mutex (crt teardown).
// @gow1 003283d0 @gow2 00377188
void once_mutex_destroy() {
    if (g_once_mtx_ready) {
        sys_lwmutex_destroy(&g_once_mtx);
        g_once_mtx_ready = false;
    }
}

// Construct a RecLock (count=0, owner=0, create mutex). Aborts on failure on PS3.
// @gow1 003283f8 @gow2 003771b0
void rec_create(RecLock* L) {
    L->count = 0;
    L->owner = 0;
    auto attr = default_attr();
    if (sys_lwmutex_create(&L->mtx, &attr) != 0) fn_0032cfc0();
}

// pthread_once-style: *ctrl stays 0 until init runs, then 2.
// @gow1 0032844c @gow2 00377204
void once_call(be<s32>* ctrl, void (**init)()) {
    if (s32(*ctrl) != 0) return;
    if (!g_once_mtx_ready) {
        // crt_start should have created it; create defensively.
        auto attr = default_attr();
        if (sys_lwmutex_create(&g_once_mtx, &attr) != 0) fn_0032cfc0();
        g_once_mtx_ready = true;
    }
    if (sys_lwmutex_lock(&g_once_mtx, 0) != 0) fn_0032cfc0();
    if (s32(*ctrl) == 0) {
        (**init)();
        *ctrl = 2;
    }
    if (sys_lwmutex_unlock(&g_once_mtx) != 0) fn_0032cfc0();
}

// Create the process-wide once mutex (crt_start).
// @gow1 00328500 @gow2 003772b8
void once_mutex_create() {
    auto attr = default_attr();
    if (sys_lwmutex_create(&g_once_mtx, &attr) != 0) fn_0032cfc0();
    g_once_mtx_ready = true;
}

}  // namespace gowc::ps3std

extern "C" {
void fn_003282b8(void* L) { gowc::ps3std::rec_unlock(static_cast<gowc::ps3std::RecLock*>(L)); }
void fn_003282fc(void* L) { gowc::ps3std::rec_lock(static_cast<gowc::ps3std::RecLock*>(L)); }
void fn_003283a4(void* L) { gowc::ps3std::rec_destroy(static_cast<gowc::ps3std::RecLock*>(L)); }
void fn_003283d0() { gowc::ps3std::once_mutex_destroy(); }
void fn_003283f8(void* L) { gowc::ps3std::rec_create(static_cast<gowc::ps3std::RecLock*>(L)); }
void fn_0032844c(gowc::be<gowc::s32>* ctrl, void (**init)()) { gowc::ps3std::once_call(ctrl, init); }
void fn_00328500() { gowc::ps3std::once_mutex_create(); }
}
