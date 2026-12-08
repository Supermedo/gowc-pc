// SuperMedo God of War Collection PC - lv2 event queues and event ports (syscalls 0x80-0x8a).
//
// A queue holds up to `size` events of four u64 words; a local port connected to a queue sends to it.
// Destroying a queue wakes its receivers with ECANCELED, as the PS3 kernel does.
#include <condition_variable>
#include <deque>
#include <mutex>
#include <unordered_map>

#include "sdk/ps3_api.h"

using namespace gowc;
using namespace gowc::ps3;

namespace {

constexpr s32 CELL_EINVAL = s32(0x80010002), CELL_ESRCH = s32(0x80010005), CELL_EBUSY = s32(0x8001000a),
              CELL_ETIMEDOUT = s32(0x8001000b), CELL_ECANCELED = s32(0x80010013), CELL_EISCONN = s32(0x80010029),
              CELL_ENOTCONN = s32(0x8001002a);

struct Queue {
    std::deque<sys_event_t> events;
    u32 size = 0;
    bool destroyed = false;
    u32 waiters = 0;
    std::condition_variable cv;
};
struct Port {
    u64 name = 0;
    u32 queue = 0;   // 0: not connected
};

std::mutex g_lock;
std::unordered_map<u32, Queue*> g_queues;
std::unordered_map<u32, Port> g_ports;
u32 g_next_id = 0x8006'0000;

}  // namespace

extern "C" {

// syscall 0x80
s32 sys_event_queue_create(be<u32>* id, const sys_event_queue_attribute_t*, u64, u32 size) {
    if (size == 0 || size > 127) return CELL_EINVAL;
    std::lock_guard<std::mutex> g(g_lock);
    const u32 q = ++g_next_id;
    auto* queue = new Queue;
    queue->size = size;
    g_queues[q] = queue;
    *id = q;
    return 0;
}

// syscall 0x81: mode 1 (SYS_EVENT_QUEUE_DESTROY_FORCE) also when receivers wait
s32 sys_event_queue_destroy(u32 id, s32 mode) {
    std::unique_lock<std::mutex> g(g_lock);
    auto it = g_queues.find(id);
    if (it == g_queues.end()) return CELL_ESRCH;
    Queue* q = it->second;
    if (q->waiters && mode != 1) return CELL_EBUSY;
    g_queues.erase(it);
    for (auto& [_, p] : g_ports)
        if (p.queue == id) p.queue = 0;
    q->destroyed = true;
    q->cv.notify_all();
    if (!q->waiters) delete q;   // otherwise the last receiver frees it
    return 0;
}

// syscall 0x82: timeout in microseconds, 0 waits forever
s32 sys_event_queue_receive(u32 id, sys_event_t* ev, u64 timeout_us) {
    std::unique_lock<std::mutex> g(g_lock);
    auto it = g_queues.find(id);
    if (it == g_queues.end()) return CELL_ESRCH;
    Queue* q = it->second;
    ++q->waiters;
    auto ready = [q] { return q->destroyed || !q->events.empty(); };
    bool ok = true;
    if (timeout_us) ok = q->cv.wait_for(g, std::chrono::microseconds(timeout_us), ready);
    else q->cv.wait(g, ready);
    --q->waiters;
    if (q->destroyed) {
        if (!q->waiters) delete q;
        return CELL_ECANCELED;
    }
    if (!ok) return CELL_ETIMEDOUT;
    *ev = q->events.front();
    q->events.pop_front();
    return 0;
}

// syscall 0x86: type 1 = SYS_EVENT_PORT_LOCAL
s32 sys_event_port_create(be<u32>* id, s32 type, u64 name) {
    if (type != 1) return CELL_EINVAL;
    std::lock_guard<std::mutex> g(g_lock);
    const u32 p = ++g_next_id;
    g_ports[p] = Port{name ? name : p, 0};
    *id = p;
    return 0;
}

// syscall 0x87
s32 sys_event_port_destroy(u32 id) {
    std::lock_guard<std::mutex> g(g_lock);
    auto it = g_ports.find(id);
    if (it == g_ports.end()) return CELL_ESRCH;
    if (it->second.queue) return CELL_EISCONN;
    g_ports.erase(it);
    return 0;
}

// syscall 0x88
s32 sys_event_port_connect_local(u32 port, u32 queue) {
    std::lock_guard<std::mutex> g(g_lock);
    auto it = g_ports.find(port);
    if (it == g_ports.end() || !g_queues.count(queue)) return CELL_ESRCH;
    if (it->second.queue) return CELL_EISCONN;
    it->second.queue = queue;
    return 0;
}

// syscall 0x89
s32 sys_event_port_disconnect(u32 port) {
    std::lock_guard<std::mutex> g(g_lock);
    auto it = g_ports.find(port);
    if (it == g_ports.end()) return CELL_ESRCH;
    if (!it->second.queue) return CELL_ENOTCONN;
    it->second.queue = 0;
    return 0;
}

// syscall 0x8a
s32 sys_event_port_send(u32 port, u64 data1, u64 data2, u64 data3) {
    std::lock_guard<std::mutex> g(g_lock);
    auto it = g_ports.find(port);
    if (it == g_ports.end()) return CELL_ESRCH;
    auto qi = g_queues.find(it->second.queue);
    if (qi == g_queues.end()) return CELL_ENOTCONN;
    Queue* q = qi->second;
    if (q->events.size() >= q->size) return CELL_EBUSY;
    q->events.push_back(sys_event_t{it->second.name, data1, data2, data3});
    q->cv.notify_one();
    return 0;
}

}  // extern "C"
