// SuperMedo God of War Collection PC - lv2 semaphores (syscalls 0x5a-0x5e, 0x72).
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <unordered_map>

#include "platform/harness/harness.h"
#include "sdk/ps3_api.h"

using namespace gowc;
using namespace gowc::ps3;

namespace {

constexpr s32 CELL_EINVAL = s32(0x80010002), CELL_ESRCH = s32(0x80010005), CELL_EBUSY = s32(0x8001000a),
              CELL_ETIMEDOUT = s32(0x8001000b);

struct Semaphore {
    s32 value, max;
    std::condition_variable cv;
};

std::mutex g_lock;
std::unordered_map<u32, Semaphore*> g_sems;
u32 g_next_id = 0x9600'0000;

Semaphore* find(u32 id) {
    auto it = g_sems.find(id);
    return it == g_sems.end() ? nullptr : it->second;
}

}  // namespace

extern "C" {

// syscall 0x5a
s32 sys_semaphore_create(be<u32>* id, const sys_semaphore_attribute_t*, s32 initial, s32 max) {
    if (max <= 0 || initial < 0 || initial > max) return CELL_EINVAL;
    std::lock_guard<std::mutex> g(g_lock);
    const u32 s = ++g_next_id;
    g_sems[s] = new Semaphore{initial, max, {}};
    *id = s;
    return 0;
}

// syscall 0x5b
s32 sys_semaphore_destroy(u32 id) {
    std::lock_guard<std::mutex> g(g_lock);
    auto it = g_sems.find(id);
    if (it == g_sems.end()) return CELL_ESRCH;
    delete it->second;
    g_sems.erase(it);
    return 0;
}

// syscall 0x5c: timeout in microseconds, 0 waits forever
s32 sys_semaphore_wait(u32 id, u64 timeout_us) {
    std::unique_lock<std::mutex> g(g_lock);
    Semaphore* s = find(id);
    if (!s) return CELL_ESRCH;
    auto ready = [s] { return s->value > 0; };
    if (!ready()) {
        const bool track = gowc::harness::enabled();   // PC harness: exclude flip/sync wait from game_ms
        const auto t0 = track ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
        bool ok = true;
        if (timeout_us) {
            ok = s->cv.wait_for(g, std::chrono::microseconds(timeout_us), ready);
        } else {
            s->cv.wait(g, ready);
        }
        if (track) {
            const auto dt = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0).count();
            if (dt > 0) gowc::harness::on_game_wait_ns(uint64_t(dt));
        }
        if (!ok) return CELL_ETIMEDOUT;
    }
    --s->value;
    return 0;
}

// syscall 0x5d
s32 sys_semaphore_trywait(u32 id) {
    std::lock_guard<std::mutex> g(g_lock);
    Semaphore* s = find(id);
    if (!s) return CELL_ESRCH;
    if (s->value <= 0) return CELL_EBUSY;
    --s->value;
    return 0;
}

// syscall 0x5e
s32 sys_semaphore_post(u32 id, s32 count) {
    std::lock_guard<std::mutex> g(g_lock);
    Semaphore* s = find(id);
    if (!s) return CELL_ESRCH;
    if (count <= 0 || s->value > s->max - count) return CELL_EINVAL;
    s->value += count;
    s->cv.notify_all();
    return 0;
}

// syscall 0x72
s32 sys_semaphore_get_value(u32 id, be<s32>* value) {
    std::lock_guard<std::mutex> g(g_lock);
    Semaphore* s = find(id);
    if (!s) return CELL_ESRCH;
    *value = s->value;
    return 0;
}

}  // extern "C"
