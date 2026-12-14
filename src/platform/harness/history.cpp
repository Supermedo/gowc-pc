// SuperMedo God of War Collection PC - PC harness (no PS3 counterpart): ring of the last commands received
// (see history.h).
#include "platform/harness/history.h"

#include <atomic>
#include <cstring>

#include "platform/harness/harness.h"
#include "platform/harness/internal.h"

namespace gowc::harness {
namespace {

// Constant-initialized and trivially destructible: safe from static init, any thread and the crash handler.
constinit std::atomic_flag g_lock = ATOMIC_FLAG_INIT;
constinit CommandRecord g_ring[kCommandHistoryCap]{};
constinit size_t g_head = 0;    // index of the oldest record
constinit size_t g_size = 0;
constinit uint64_t g_next_seq = 1;

void lock() {
    while (g_lock.test_and_set(std::memory_order_acquire)) {
    }
}
void unlock() { g_lock.clear(std::memory_order_release); }

// takes the lock within a bounded number of tries (the crash handler must not hang on a thread that died holding it)
bool try_lock_bounded() {
    for (int i = 0; i < 100000; ++i)
        if (!g_lock.test_and_set(std::memory_order_acquire)) return true;
    return false;
}

void copy_cut(char* dst, size_t cap, std::string_view src) {
    const size_t n = src.size() < cap - 1 ? src.size() : cap - 1;
    std::memcpy(dst, src.data(), n);
    dst[n] = '\0';
}

CommandRecord* newest() { return g_size ? &g_ring[(g_head + g_size - 1) % kCommandHistoryCap] : nullptr; }

}  // namespace

uint64_t command_received(std::string_view cmd, std::string_view request_line) {
    const uint64_t tick = tick_count();
    const uint64_t frame = detail::frame_count();
    lock();
    // a polling loop (status, wait, state ...) sends the same line again and again: fold it into one record
    if (CommandRecord* last = newest();
        last && last->state != CommandRecord::kRunning && cmd.size() < sizeof last->cmd &&
        request_line.size() < sizeof last->request && cmd == last->cmd && request_line == last->request) {
        ++last->count;
        last->seq = g_next_seq++;
        last->tick = tick;
        last->frame = frame;
        last->state = CommandRecord::kRunning;
        const uint64_t seq = last->seq;
        unlock();
        return seq;
    }
    CommandRecord* r;
    if (g_size == kCommandHistoryCap) {
        r = &g_ring[g_head];
        g_head = (g_head + 1) % kCommandHistoryCap;
    } else {
        r = &g_ring[(g_head + g_size) % kCommandHistoryCap];
        ++g_size;
    }
    r->seq = g_next_seq++;
    r->tick = tick;
    r->frame = frame;
    r->count = 1;
    r->state = CommandRecord::kRunning;
    copy_cut(r->cmd, sizeof r->cmd, cmd);
    copy_cut(r->request, sizeof r->request, request_line);
    const uint64_t seq = r->seq;
    unlock();
    return seq;
}

void command_finished(uint64_t seq, bool ok) {
    lock();
    for (size_t i = 0; i < g_size; ++i) {
        CommandRecord& r = g_ring[(g_head + g_size - 1 - i) % kCommandHistoryCap];
        if (r.seq == seq) {
            r.state = ok ? CommandRecord::kDone : CommandRecord::kFailed;
            break;
        }
    }
    unlock();
}

size_t command_history(CommandRecord* out, size_t max) {
    const bool locked = try_lock_bounded();
    const size_t size = g_size < kCommandHistoryCap ? g_size : kCommandHistoryCap;
    const size_t n = size < max ? size : max;
    const size_t head = g_head % kCommandHistoryCap;
    for (size_t i = 0; i < n; ++i) {
        out[i] = g_ring[(head + size - n + i) % kCommandHistoryCap];
        out[i].cmd[sizeof out[i].cmd - 1] = '\0';
        out[i].request[sizeof out[i].request - 1] = '\0';
    }
    if (locked) unlock();
    return n;
}

}  // namespace gowc::harness
