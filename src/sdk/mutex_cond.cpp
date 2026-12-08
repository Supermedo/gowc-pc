// SuperMedo God of War Collection PC - lv2 mutexes and condition variables (syscalls 0x64-0x6e).
// One host lock guards every object; each object waits on its own host condition variable.
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <unordered_map>

#include "sdk/ps3_api.h"

using namespace gowc;
using namespace gowc::ps3;

namespace {

constexpr s32 CELL_EINVAL = s32(0x80010002), CELL_ESRCH = s32(0x80010005), CELL_EDEADLK = s32(0x80010008),
              CELL_EBUSY = s32(0x8001000a), CELL_ETIMEDOUT = s32(0x8001000b), CELL_EPERM = s32(0x80010009);

struct Mutex {
    bool recursive;
    std::thread::id owner;
    u32 depth = 0;
    std::condition_variable cv;
};
struct Cond {
    u32 mutex;
    std::condition_variable cv;
};

std::mutex g_lock;
std::unordered_map<u32, Mutex*> g_mutexes;
std::unordered_map<u32, Cond*> g_conds;
u32 g_next_id = 0x8501'0000;

Mutex* find_mutex(u32 id) {
    auto it = g_mutexes.find(id);
    return it == g_mutexes.end() ? nullptr : it->second;
}

// waits for the mutex with g_lock held; false on timeout
bool acquire(std::unique_lock<std::mutex>& g, Mutex* m, u64 timeout_us) {
    const auto me = std::this_thread::get_id();
    auto free = [m] { return m->depth == 0; };
    if (timeout_us) {
        if (!m->cv.wait_for(g, std::chrono::microseconds(timeout_us), free)) return false;
    } else {
        m->cv.wait(g, free);
    }
    m->owner = me;
    m->depth = 1;
    return true;
}

}  // namespace

extern "C" {

// syscall 0x64: attr {protocol, recursive (0x10 yes, 0x20 no), pshared, adaptive, ipc_key, flags, pad, name}
s32 sys_mutex_create(be<u32>* id, const sys_mutex_attribute_t* attr) {
    std::lock_guard<std::mutex> g(g_lock);
    const u32 m = ++g_next_id;
    g_mutexes[m] = new Mutex{attr && u32(attr->recursive) == 0x10, {}, 0, {}};
    *id = m;
    return 0;
}

// syscall 0x65
s32 sys_mutex_destroy(u32 id) {
    std::lock_guard<std::mutex> g(g_lock);
    auto it = g_mutexes.find(id);
    if (it == g_mutexes.end()) return CELL_ESRCH;
    if (it->second->depth) return CELL_EBUSY;
    delete it->second;
    g_mutexes.erase(it);
    return 0;
}

// syscall 0x66: timeout in microseconds, 0 waits forever
s32 sys_mutex_lock(u32 id, u64 timeout_us) {
    std::unique_lock<std::mutex> g(g_lock);
    Mutex* m = find_mutex(id);
    if (!m) return CELL_ESRCH;
    if (m->depth && m->owner == std::this_thread::get_id()) {
        if (!m->recursive) return CELL_EDEADLK;
        ++m->depth;
        return 0;
    }
    return acquire(g, m, timeout_us) ? 0 : CELL_ETIMEDOUT;
}

// syscall 0x67
s32 sys_mutex_trylock(u32 id) {
    std::lock_guard<std::mutex> g(g_lock);
    Mutex* m = find_mutex(id);
    if (!m) return CELL_ESRCH;
    if (m->depth) {
        if (m->owner != std::this_thread::get_id()) return CELL_EBUSY;
        if (!m->recursive) return CELL_EDEADLK;
        ++m->depth;
        return 0;
    }
    m->owner = std::this_thread::get_id();
    m->depth = 1;
    return 0;
}

// syscall 0x68
s32 sys_mutex_unlock(u32 id) {
    std::lock_guard<std::mutex> g(g_lock);
    Mutex* m = find_mutex(id);
    if (!m) return CELL_ESRCH;
    if (!m->depth || m->owner != std::this_thread::get_id()) return CELL_EPERM;
    if (--m->depth == 0) m->cv.notify_one();
    return 0;
}

// syscall 0x69
s32 sys_cond_create(be<u32>* id, u32 mutex, const sys_cond_attribute_t*) {
    std::lock_guard<std::mutex> g(g_lock);
    if (!find_mutex(mutex)) return CELL_ESRCH;
    const u32 c = ++g_next_id;
    g_conds[c] = new Cond{mutex, {}};
    *id = c;
    return 0;
}

// syscall 0x6a
s32 sys_cond_destroy(u32 id) {
    std::lock_guard<std::mutex> g(g_lock);
    auto it = g_conds.find(id);
    if (it == g_conds.end()) return CELL_ESRCH;
    delete it->second;
    g_conds.erase(it);
    return 0;
}

// syscall 0x6b: the caller holds the mutex; released while waiting, taken back (with its depth) after
s32 sys_cond_wait(u32 id, u64 timeout_us) {
    std::unique_lock<std::mutex> g(g_lock);
    auto it = g_conds.find(id);
    if (it == g_conds.end()) return CELL_ESRCH;
    Cond* c = it->second;
    Mutex* m = find_mutex(c->mutex);
    if (!m) return CELL_ESRCH;
    if (!m->depth || m->owner != std::this_thread::get_id()) return CELL_EPERM;
    const u32 depth = m->depth;
    m->depth = 0;
    m->cv.notify_one();
    bool timed_out = false;
    if (timeout_us) timed_out = c->cv.wait_for(g, std::chrono::microseconds(timeout_us)) == std::cv_status::timeout;
    else c->cv.wait(g);
    acquire(g, m, 0);
    m->depth = depth;
    return timed_out ? CELL_ETIMEDOUT : 0;
}

// syscall 0x6c
s32 sys_cond_signal(u32 id) {
    std::lock_guard<std::mutex> g(g_lock);
    auto it = g_conds.find(id);
    if (it == g_conds.end()) return CELL_ESRCH;
    it->second->cv.notify_one();
    return 0;
}

// syscall 0x6d
s32 sys_cond_signal_all(u32 id) {
    std::lock_guard<std::mutex> g(g_lock);
    auto it = g_conds.find(id);
    if (it == g_conds.end()) return CELL_ESRCH;
    it->second->cv.notify_all();
    return 0;
}

}  // extern "C"
