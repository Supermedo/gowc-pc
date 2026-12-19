// SuperMedo God of War Collection PC - PS3 lightweight synchronization, threads and clocks on Windows.
//
// sys_lwmutex_t / sys_lwcond_t live in game memory with their PS3 sizes; the port keeps a native object
// per primitive in a table and stores its index in the PS3 structure.
#ifdef _WIN32
#include <windows.h>
#else
#include <cstdlib>
#include <pthread.h>
#include <unistd.h>
#include "platform/linux_compat.h"
#endif

#include <atomic>
#include <condition_variable>
#include <string>
#include <tuple>
#include <deque>
#include <mutex>
#include <thread>
#include <unordered_map>

#include "gowc/arena.h"
#include "platform/exit_trace.h"
#include "platform/time.h"
#include "platform/harness/harness.h"
#include "sdk/ps3_api.h"

// fn(arg) called with the stack pointer moved to `top` (rounded down to 16 bytes); back on the old stack after
extern "C" void gowc_call_on_stack(void (*fn)(void*), void* arg, void* top);
#ifdef _WIN32
__asm__(
    ".text\n"
    ".globl gowc_call_on_stack\n"
    "gowc_call_on_stack:\n"
    "    pushq %rbp\n"
    "    movq %rsp, %rbp\n"
    "    movq %r8, %rsp\n"
    "    andq $-16, %rsp\n"
    "    subq $32, %rsp\n"
    "    movq %rcx, %rax\n"
    "    movq %rdx, %rcx\n"
    "    callq *%rax\n"
    "    movq %rbp, %rsp\n"
    "    popq %rbp\n"
    "    retq\n");
#else
__asm__(
    ".text\n"
    ".globl gowc_call_on_stack\n"
    ".type gowc_call_on_stack, @function\n"
    "gowc_call_on_stack:\n"
    ".cfi_startproc\n"
    "    pushq %rbp\n"
    ".cfi_def_cfa_offset 16\n"
    ".cfi_offset 6, -16\n"
    "    movq %rsp, %rbp\n"
    ".cfi_def_cfa_register 6\n"
    "    movq %rdx, %rsp\n"
    "    andq $-16, %rsp\n"
    "    movq %rdi, %rax\n"
    "    movq %rsi, %rdi\n"
    "    callq *%rax\n"
    "    movq %rbp, %rsp\n"
    "    popq %rbp\n"
    ".cfi_def_cfa 7, 8\n"
    "    retq\n"
    ".cfi_endproc\n"
    ".size gowc_call_on_stack, .-gowc_call_on_stack\n");
#endif

namespace gowc::ps3 {

constexpr s32 CELL_OK = 0;
constexpr s32 CELL_ENOMEM = s32(0x80010004), CELL_EINVAL = s32(0x80010002), CELL_ESRCH = s32(0x80010005),
              CELL_EDEADLK = s32(0x80010008), CELL_EPERM = s32(0x80010009), CELL_EBUSY = s32(0x8001000A),
              CELL_ETIMEDOUT = s32(0x8001000B);
constexpr u32 SYS_SYNC_RECURSIVE = 0x10;

namespace {

u64 self_id();

// A mutex with an owner, a recursion count and timeouts, so lwcond can release and re-take it fully.
struct LwMutex {
    std::mutex m;
    std::condition_variable cv;
    u64 owner = 0;
    u32 count = 0;
    bool recursive = false;
};

struct LwCond {
    std::condition_variable_any cv;
    u32 mutex_index = 0;
    u64 signals = 0;   // generation counter; waiters leave when it moves past their ticket
};

// The native objects, by 1-based index. Lock, unlock, wait and signal look an index up on every call, from any
// thread and without g_table_lock, while create may add an entry: a std::deque here let that lookup read the
// deque's block map while emplace_back moved it (a rare crash). Entries live in fixed chunks that are never
// moved or freed; create (under g_table_lock) fills a chunk pointer, then raises the count, and a lookup reads
// the count first, so it only follows chunk pointers already set.
template <class T>
class Table {
public:
    static constexpr u32 kChunk = 256, kChunks = 4096;   // up to 1M entries (the PS3 itself allows far fewer)

    T* at(u64 index) const {
        if (index == 0 || index > count_.load(std::memory_order_acquire)) return nullptr;
        const u64 i = index - 1;
        T* chunk = chunks_[i / kChunk].load(std::memory_order_acquire);
        return chunk ? chunk + i % kChunk : nullptr;
    }
    // a new entry's index, or 0 when full (caller holds g_table_lock)
    u32 add() {
        const u32 n = count_.load(std::memory_order_relaxed);
        if (n >= kChunk * kChunks) return 0;
        std::atomic<T*>& chunk = chunks_[n / kChunk];
        if (!chunk.load(std::memory_order_relaxed)) chunk.store(new T[kChunk], std::memory_order_release);
        count_.store(n + 1, std::memory_order_release);
        return n + 1;
    }

private:
    std::atomic<T*> chunks_[kChunks] = {};
    std::atomic<u32> count_{0};
};

std::mutex g_table_lock;
Table<LwMutex> g_mutexes;
Table<LwCond> g_conds;
std::deque<u32> g_free_mutex, g_free_cond;   // (under g_table_lock)

LwMutex* mutex_of(sys_lwmutex_t* m) { return m ? g_mutexes.at(u64(m->lock_var)) : nullptr; }

LwCond* cond_of(sys_lwcond_t* c) { return c ? g_conds.at(u32(c->lwcond_queue)) : nullptr; }

// lock with optional timeout (0 = wait forever, like the PS3)
s32 lock(LwMutex* mx, u64 timeout_us) {
    u64 me = self_id();
    std::unique_lock lk(mx->m);
    if (mx->owner == me) {
        if (!mx->recursive) return CELL_EDEADLK;
        mx->count++;
        return CELL_OK;
    }
    auto free = [&] { return mx->owner == 0; };
    if (timeout_us == 0) {
        mx->cv.wait(lk, free);
    } else if (!mx->cv.wait_for(lk, std::chrono::microseconds(timeout_us), free)) {
        return CELL_ETIMEDOUT;
    }
    mx->owner = me;
    mx->count = 1;
    return CELL_OK;
}

s32 unlock(LwMutex* mx) {
    std::unique_lock lk(mx->m);
    if (mx->owner != self_id()) return CELL_EPERM;
    if (--mx->count == 0) {
        mx->owner = 0;
        lk.unlock();
        mx->cv.notify_one();
    }
    return CELL_OK;
}

// ---- threads: PS3 thread ids are 64-bit numbers handed out from 0x01000000
struct ThreadExit {
    u64 value;
};
std::mutex g_thread_lock;
#ifdef _WIN32
using HostTid = DWORD;
using HostThread = HANDLE;
inline HostTid current_host_tid() { return GetCurrentThreadId(); }
#else
using HostTid = u64;
using HostThread = pthread_t;
inline HostTid current_host_tid() { return u64(::pthread_self()); }
thread_local uintptr_t g_arena_stack_lo = 0;
thread_local uintptr_t g_arena_stack_hi = 0;
#endif
std::unordered_map<HostTid, u64> g_thread_ids;
// joinable threads: PS3 id -> handle, and the exit value once the thread ended
std::unordered_map<u64, HostThread> g_thread_handles;
std::unordered_map<u64, u64> g_thread_exit_values;
std::unordered_map<u64, s32> g_thread_prios;   // creation priority (the main thread: 1001)
u64 g_next_thread_id = 0x01000000;

// what a new thread starts with
struct ThreadStart {
    u64 tid;
    sys_ppu_thread_entry fn;
    u64 arg;
    std::string name;
    u32 stack_bytes;
    bool joinable = true;
    u8* stack_lo = nullptr;
    u8* stack_hi = nullptr;
};

// the thread's body on its arena stack: the entry, its exit value kept
void thread_body(void* p) {
    auto* a = static_cast<ThreadStart*>(p);
    u64 exit_value = 0;
    try {
        a->fn(a->arg);
    } catch (ThreadExit& e) {
        exit_value = e.value;
    }
    std::lock_guard lk(g_thread_lock);
    // Erase host tid mapping on exit so reused pthread_t handles never inherit a stale PS3 thread id
    g_thread_ids.erase(current_host_tid());
    if (a->joinable) {
        g_thread_exit_values[a->tid] = exit_value;
    } else {
        g_thread_prios.erase(a->tid);
    }
}

u64 self_id() {
    HostTid tid = current_host_tid();
    std::lock_guard lk(g_thread_lock);
    auto it = g_thread_ids.find(tid);
    if (it != g_thread_ids.end()) return it->second;
    u64 id = g_next_thread_id++;   // the main thread, or a thread the port created itself
    g_thread_ids[tid] = id;
    return id;
}

}  // namespace
}  // namespace gowc::ps3

using namespace gowc;
using namespace gowc::ps3;

extern "C" {

// @sdk sys_lwmutex_create
s32 sys_lwmutex_create(sys_lwmutex_t* m, const sys_lwmutex_attribute_t* attr) {
    std::lock_guard lk(g_table_lock);
    u32 index;
    if (!g_free_mutex.empty()) {
        index = g_free_mutex.front();
        g_free_mutex.pop_front();
    } else if (!(index = g_mutexes.add())) {
        return CELL_ENOMEM;
    }
    LwMutex& mx = *g_mutexes.at(index);
    mx.owner = 0;
    mx.count = 0;
    mx.recursive = (u32(attr->recursive) & SYS_SYNC_RECURSIVE) != 0;
    m->lock_var = index;
    m->attribute = u32(attr->protocol) | u32(attr->recursive);
    m->recursive_count = 0;
    m->sleep_queue = index;
    m->pad = 0;
    return CELL_OK;
}

// @sdk sys_lwmutex_destroy
s32 sys_lwmutex_destroy(sys_lwmutex_t* m) {
    std::lock_guard lk(g_table_lock);
    LwMutex* mx = mutex_of(m);
    if (!mx) return CELL_ESRCH;
    if (mx->owner) return CELL_EBUSY;
    g_free_mutex.push_back(u32(u64(m->lock_var)));
    m->lock_var = 0;
    return CELL_OK;
}

// @sdk sys_lwmutex_lock
s32 sys_lwmutex_lock(sys_lwmutex_t* m, u64 timeout_us) {
    LwMutex* mx = mutex_of(m);
    return mx ? lock(mx, timeout_us) : CELL_ESRCH;
}

// @sdk sys_lwmutex_trylock
s32 sys_lwmutex_trylock(sys_lwmutex_t* m) {
    LwMutex* mx = mutex_of(m);
    if (!mx) return CELL_ESRCH;
    u64 me = ps3::self_id();
    std::lock_guard lk(mx->m);
    if (mx->owner == me) {
        if (!mx->recursive) return CELL_EDEADLK;
        mx->count++;
        return CELL_OK;
    }
    if (mx->owner) return CELL_EBUSY;
    mx->owner = me;
    mx->count = 1;
    return CELL_OK;
}

// @sdk sys_lwmutex_unlock
s32 sys_lwmutex_unlock(sys_lwmutex_t* m) {
    LwMutex* mx = mutex_of(m);
    return mx ? unlock(mx) : CELL_ESRCH;
}

// @sdk sys_lwcond_create
s32 sys_lwcond_create(sys_lwcond_t* c, sys_lwmutex_t* m, const sys_lwcond_attribute_t*) {
    std::lock_guard lk(g_table_lock);
    u32 index;
    if (!g_free_cond.empty()) {
        index = g_free_cond.front();
        g_free_cond.pop_front();
    } else if (!(index = g_conds.add())) {
        return CELL_ENOMEM;
    }
    g_conds.at(index)->mutex_index = u32(u64(m->lock_var));
    c->lwmutex = m;
    c->lwcond_queue = index;
    return CELL_OK;
}

// @sdk sys_lwcond_destroy
s32 sys_lwcond_destroy(sys_lwcond_t* c) {
    std::lock_guard lk(g_table_lock);
    if (!cond_of(c)) return CELL_ESRCH;
    g_free_cond.push_back(c->lwcond_queue);
    c->lwcond_queue = 0;
    return CELL_OK;
}

// Waits with the mutex released completely (whatever its recursion depth), then re-takes it.
// @sdk sys_lwcond_wait
s32 sys_lwcond_wait(sys_lwcond_t* c, u64 timeout_us) {
    LwCond* cv = cond_of(c);
    if (!cv) return CELL_ESRCH;
    LwMutex* mx = mutex_of(c->lwmutex);
    if (!mx) return CELL_ESRCH;
    u64 me = ps3::self_id();
    std::unique_lock lk(mx->m);
    if (mx->owner != me) return CELL_EPERM;
    u32 depth = mx->count;
    mx->owner = 0;
    mx->count = 0;
    mx->cv.notify_one();
    u64 ticket = cv->signals;
    bool signalled = true;
    auto woken = [&] { return cv->signals != ticket; };
    if (timeout_us == 0) {
        cv->cv.wait(lk, woken);
    } else {
        signalled = cv->cv.wait_for(lk, std::chrono::microseconds(timeout_us), woken);
    }
    mx->cv.wait(lk, [&] { return mx->owner == 0; });
    mx->owner = me;
    mx->count = depth;
    return signalled ? CELL_OK : CELL_ETIMEDOUT;
}

// @sdk sys_lwcond_signal
s32 sys_lwcond_signal(sys_lwcond_t* c) {
    LwCond* cv = cond_of(c);
    if (!cv) return CELL_ESRCH;
    LwMutex* mx = mutex_of(c->lwmutex);
    if (!mx) return CELL_ESRCH;
    {
        std::lock_guard lk(mx->m);
        cv->signals++;
    }
    cv->cv.notify_one();
    return CELL_OK;
}

// @sdk sys_lwcond_signal_all
s32 sys_lwcond_signal_all(sys_lwcond_t* c) {
    LwCond* cv = cond_of(c);
    if (!cv) return CELL_ESRCH;
    LwMutex* mx = mutex_of(c->lwmutex);
    if (!mx) return CELL_ESRCH;
    {
        std::lock_guard lk(mx->m);
        cv->signals++;
    }
    cv->cv.notify_all();
    return CELL_OK;
}

// @sdk sys_ppu_thread_create
s32 sys_ppu_thread_create(be<u64>* thread_id, sys_ppu_thread_entry entry, u64 arg, s32 prio, u32 stacksize, u64 flags,
                          const char* name) {
    const bool joinable = (flags & 1u) != 0;   // SYS_PPU_THREAD_CREATE_JOINABLE = 1
    u64 id;
    {
        std::lock_guard lk(g_thread_lock);
        id = g_next_thread_id++;
        g_thread_prios[id] = prio;
    }
    if (thread_id) *thread_id = id;
    std::string nm = name ? name : "";
    // the game stores addresses of stack variables in 32-bit fields (file reads into stack buffers, request
    // blocks): a thread's stack must be below 4 GB. Windows puts thread stacks where it likes (above 4 GB
    // once the little free space low down is used), so the thread's body runs on a stack from the arena.
    const u32 stack_bytes = stacksize < 0x100000 ? 0x100000 : (stacksize + 0xffff) & ~0xffffu;
#ifdef _WIN32
    HANDLE h = CreateThread(
        nullptr, 0x40000,
        [](LPVOID p) -> DWORD {
            auto* a = static_cast<ThreadStart*>(p);
            {
                std::lock_guard lk(g_thread_lock);
                g_thread_ids[GetCurrentThreadId()] = a->tid;
            }
            u8* stack = static_cast<u8*>(gowc::arena::alloc_block(a->stack_bytes, 0x10000));
            a->stack_lo = stack;
            a->stack_hi = stack + a->stack_bytes;
            // the TEB's stack limits follow the switch (the exception dispatcher checks frames against them)
            auto* tib = reinterpret_cast<NT_TIB*>(NtCurrentTeb());
            void* old_base = tib->StackBase;
            void* old_limit = tib->StackLimit;
            tib->StackBase = a->stack_hi;
            tib->StackLimit = a->stack_lo;
            gowc_call_on_stack(thread_body, a, a->stack_hi - 64);
            tib->StackBase = old_base;
            tib->StackLimit = old_limit;
            gowc::arena::free_block(stack);
            delete a;
            return 0;
        },
        new ThreadStart{id, entry, arg, nm, stack_bytes, joinable}, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr);
    if (!h) {
        std::lock_guard lk(g_thread_lock);
        g_thread_prios.erase(id);
        return CELL_EINVAL;
    }
    if (joinable) {
        std::lock_guard lk(g_thread_lock);
        g_thread_handles[id] = h;
    } else {
        CloseHandle(h);
    }
#else
    pthread_t h{};
    pthread_attr_t attr;
    ::pthread_attr_init(&attr);
    if (!joinable) ::pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
    auto* ts = new ThreadStart{id, entry, arg, nm, stack_bytes, joinable};
    const int rc = ::pthread_create(
        &h, &attr,
        [](void* p) -> void* {
            auto* a = static_cast<ThreadStart*>(p);
            if (!a->name.empty()) gowc::linux_compat::set_thread_name(a->name.c_str());
            {
                std::lock_guard lk(g_thread_lock);
                g_thread_ids[current_host_tid()] = a->tid;
            }
            u8* stack = static_cast<u8*>(gowc::arena::alloc_block(a->stack_bytes, 0x10000));
            a->stack_lo = stack;
            a->stack_hi = stack + a->stack_bytes;
            g_arena_stack_lo = reinterpret_cast<uintptr_t>(a->stack_lo);
            g_arena_stack_hi = reinterpret_cast<uintptr_t>(a->stack_hi);
            gowc_call_on_stack(thread_body, a, a->stack_hi - 64);
            g_arena_stack_lo = 0;
            g_arena_stack_hi = 0;
            gowc::arena::free_block(stack);
            delete a;
            return nullptr;
        },
        ts);
    ::pthread_attr_destroy(&attr);
    if (rc != 0) {
        delete ts;
        std::lock_guard lk(g_thread_lock);
        g_thread_prios.erase(id);
        return CELL_EINVAL;
    }
    if (joinable) {
        std::lock_guard lk(g_thread_lock);
        g_thread_handles[id] = h;
    }
#endif
    gowc::log("[ps3] thread %llx '%s' created (%s)\n", (unsigned long long)id, nm.c_str(),
              joinable ? "joinable" : "detached");
    return CELL_OK;
}

// @sdk sys_ppu_thread_join
s32 sys_ppu_thread_join(u64 thread_id, be<u64>* exit_value) {
    HostThread h;
    {
        std::lock_guard lk(g_thread_lock);
        auto it = g_thread_handles.find(thread_id);
        if (it == g_thread_handles.end()) return CELL_ESRCH;
        if (thread_id == ps3::self_id()) return CELL_EDEADLK;
        h = it->second;
        g_thread_handles.erase(it);
    }
#ifdef _WIN32
    WaitForSingleObject(h, INFINITE);
    CloseHandle(h);
#else
    ::pthread_join(h, nullptr);
#endif
    std::lock_guard lk(g_thread_lock);
    if (exit_value) *exit_value = g_thread_exit_values[thread_id];
    g_thread_exit_values.erase(thread_id);
    g_thread_prios.erase(thread_id);
    return CELL_OK;
}

// @sdk sys_timer_usleep
s32 sys_timer_usleep(u64 usec) {
    const bool track = gowc::harness::enabled();   // PC harness: exclude usleep from game_ms
    const auto t0 = track ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
    std::this_thread::sleep_for(std::chrono::microseconds(usec));
    if (track) {
        const auto dt = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0).count();
        if (dt > 0) gowc::harness::on_game_wait_ns(uint64_t(dt));
    }
    return CELL_OK;
}

// @sdk sys_ppu_thread_exit
void sys_ppu_thread_exit(u64 val) { throw ThreadExit{val}; }

// @sdk sys_ppu_thread_get_id
s32 sys_ppu_thread_get_id(be<u64>* thread_id) {
    *thread_id = ps3::self_id();
    return CELL_OK;
}

// @sdk sys_ppu_thread_get_priority (syscall 0x30)
s32 sys_ppu_thread_get_priority(u64 thread_id, be<s32>* prio) {
    std::lock_guard lk(g_thread_lock);
    auto it = g_thread_prios.find(thread_id);
    *prio = it != g_thread_prios.end() ? it->second : 1001;
    return CELL_OK;
}

// @sdk sys_spu_initialize (syscall 0xa9): SPU programs run as host threads, nothing to reserve
s32 sys_spu_initialize(u32 max_usable_spu, u32 max_raw_spu) {
    (void)max_usable_spu; (void)max_raw_spu;
    return CELL_OK;
}

// @sdk sys_ppu_thread_once
s32 sys_ppu_thread_once(be<s32>* once_ctrl, void (*init)()) {
    static std::mutex once_lock;
    std::lock_guard lk(once_lock);
    if (s32(*once_ctrl) == 0) {   // SYS_PPU_THREAD_ONCE_INIT
        *once_ctrl = 1;
        init();
    }
    return CELL_OK;
}

// @sdk sys_time_get_system_time
u64 sys_time_get_system_time() { return platform::system_time_us(); }

// @sdk sys_time_get_timebase_frequency
u64 sys_time_get_timebase_frequency() { return platform::timebase_freq(); }

// @sdk sys_process_exit
void sys_process_exit(s32 status) {
    gowc::log("[ps3] sys_process_exit(%d)\n", status);
    gowc::platform::exit_trace::note("sys_process_exit");
#ifdef _WIN32
    ExitProcess(UINT(status));
#else
    std::_Exit(status);
#endif
}

// @sdk sys_process_is_stack
s32 sys_process_is_stack(const void* p) {
#ifdef _WIN32
    ULONG_PTR lo, hi;
    GetCurrentThreadStackLimits(&lo, &hi);
    auto v = reinterpret_cast<ULONG_PTR>(p);
    return v >= lo && v < hi ? 1 : 0;
#else
    const auto v = reinterpret_cast<uintptr_t>(p);
    if (g_arena_stack_lo && v >= g_arena_stack_lo && v < g_arena_stack_hi) return 1;
    pthread_attr_t attr;
    if (::pthread_getattr_np(::pthread_self(), &attr) == 0) {
        void* addr = nullptr;
        size_t sz = 0;
        if (::pthread_attr_getstack(&attr, &addr, &sz) == 0) {
            const auto lo = reinterpret_cast<uintptr_t>(addr);
            ::pthread_attr_destroy(&attr);
            return v >= lo && v < lo + sz ? 1 : 0;
        }
        ::pthread_attr_destroy(&attr);
    }
    return 0;
#endif
}

#ifndef _WIN32
// Linux: run any callback / SDK worker thread on a low-4GB arena stack so stack-local variables passed to
// 32-bit addr_of() / bep<T> inside decompiled PS3 callbacks never abort with fatal_pointer_above_4g.
void gowc_run_on_arena_stack(void (*fn)(void*), void* arg, u32 stack_bytes) {
    const u32 sz = stack_bytes < 0x40000u ? 0x40000u : ((stack_bytes + 0xffffu) & ~0xffffu);
    u8* stack = static_cast<u8*>(gowc::arena::alloc_block(sz, 0x10000));
    const uintptr_t old_lo = g_arena_stack_lo, old_hi = g_arena_stack_hi;
    g_arena_stack_lo = reinterpret_cast<uintptr_t>(stack);
    g_arena_stack_hi = reinterpret_cast<uintptr_t>(stack + sz);
    gowc_call_on_stack(fn, arg, stack + sz - 64);
    g_arena_stack_lo = old_lo;
    g_arena_stack_hi = old_hi;
    gowc::arena::free_block(stack);
}

// Linux: main thread's OS stack lives at ~0x7fff... (above 4 GB). Switch main onto an 8 MB arena stack
// so stack-local variables passed to 32-bit addr_of() / bep<T> fit below 4 GB.
void gowc_run_main_on_arena_stack(int (*fn)(int, char**), int argc, char** argv, int* out_rc) {
    struct Ctx { int (*fn)(int, char**); int argc; char** argv; int* out_rc; } ctx{fn, argc, argv, out_rc};
    gowc_run_on_arena_stack(
        [](void* p) {
            auto* c = static_cast<Ctx*>(p);
            *c->out_rc = c->fn(c->argc, c->argv);
        },
        &ctx, 8u << 20);
}
#endif

}  // extern "C"
