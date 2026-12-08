// SuperMedo God of War Collection PC - decompiled GOW1: WWS job queue, PPU side (see job_queue.h).
// lwsync becomes a release fence; dcbz (zero one 128-byte line) becomes memset.
#include "gow1/wws/job_queue.h"
#include "gow1/wws/command_checker.h"

#include <atomic>
#include <cstring>

#include "sdk/spurs.h"

namespace gowc::wws {

namespace {
constexpr u32 kPolicyModule = 0x004ba600;   // @gow1 0023f1f0 @gow2 002f9bc0 returns it (TOC 0x502670)
constexpr u32 kPolicyBytes = 0x2cf8;        // TOC 0x502674
// The policy module image (0x4ba600..0x4bd2f8) is Sony's WWS SPU code, replaced by the native job runner;
// the PPU function scan misreads a run of it as a "function":
// @lib gow1 004babd0 wws_policy_module_image
// @lib gow2 004fd4d0 wws_policy_module_image  (GOW2 0x4fd4d0: the same image words)

inline void lwsync() { std::atomic_thread_fence(std::memory_order_release); }

// @gow1 0023f1f0
u32 policy_module_address() { return kPolicyModule; }
// @gow1 0023f1f8 @gow2 002f9bc8
u32 policy_module_size() { return (kPolicyBytes + 0x7f) & ~0x7fu; }

void zero_lines(u32 addr, u32 lines) {
    for (u32 i = 0; i < lines; ++i)
        std::memset(reinterpret_cast<void*>(uintptr_t(addr + i * 0x80)), 0, 0x80);
}

// the lowest of the tail and the six owner slots: every command below it has been run
u16 lock_min(const ListLock& l) {
    u16 m = l.tail;
    for (const auto& o : l.owner)
        if (u16(o) < m) m = o;
    return m;
}

void free_owners(ListLock& l) {
    l.owner[5] = 0xffff;
    for (int i = 0; i < 5; ++i) l.owner[i] = 0xffff;
}

// the assert of Sony's job library (it prints, then traps)
[[noreturn]] void job_assert(const char* file, int line, const char* expr) {
    wws_printf("Assertion failed at %s(%d): %s\n", file, line, expr);   // 0x488410
    __builtin_trap();
}
constexpr const char* kContainerFile = "../../../../job/src/ppu/jobapi/jobarraycontainer.cpp";   // 0x488430
constexpr const char* kJobListFile = "../../../../job/src/ppu/jobapi/joblist.cpp";               // 0x4885c0

// the workload has nothing ready and nothing running
bool workload_idle(JobQueue* q) {
    ps3::CellSpursWorkloadInfo info;
    lwsync();
    ps3::cellSpursGetWorkloadInfo(q->spurs.get(), q->workload, &info);
    if (info.ready_count != 0) return false;
    lwsync();
    ps3::cellSpursGetWorkloadInfo(q->spurs.get(), q->workload, &info);
    return info.contention == 0;
}

// a list's array emptied in the shared block and its lock reset (the end of both detach functions)
void list_unbind(JobQueue* q, u32 list) {
    SharedBlock* s = q->shared;
    s->list_word[list] = 0;
    s->list_buffer[list] = 0;
    s->list_last[list] = 0;
    ListLock& l = q->shared->lock[list];
    lwsync();
    free_owners(l);
    lwsync();
    l.tail = 0;
    l.head = 0;
    lwsync();
}

void lock_reset(ListLock& l) {
    lwsync();
    for (auto& o : l.owner) o = 0xffff;
    lwsync();
    l.tail = 0;
    l.head = 0;
    lwsync();
}
}  // namespace

// @gow1 002381c0 @gow2 002f2b90
void queue_construct(JobQueue* q, SharedBlock* shared, const char* name) {
    q->shared = shared;
    std::memset(shared, 0, sizeof(SharedBlock));
    shared->policy_module = policy_module_address();
    shared->policy_size = policy_module_size();
    shared->state = 0;
    shared->count = 0;
    for (int i = 0; i < 4; ++i) lock_reset(q->shared->lock[i]);
    for (int i = 0; i < 4; ++i) {
        shared->list_word[i] = 0;
        shared->list_last[i] = 0;
        shared->list_buffer[i] = 0;
    }
    std::strncpy(q->name, name ? name : "no name", 16);   // @lib strncpy 0x324134; "no name" at 0x488560
}

// @gow1 00239268 @gow2 002f3c38
void buffer_construct(JobBuffer* b, void* base, u32 bytes) {
    u32 entries = bytes >> 3;
    b->read = 0;
    b->list = -1;
    b->base = u32(uintptr_t(base));
    b->entries = entries;
    b->queue = nullptr;
    zero_lines(u32(uintptr_t(base)), entries >> 4);
}

// @gow1 00238df0 @gow2 002f37c0
void buffer_clear(JobBuffer* b) {
    b->read = 0;
    zero_lines(b->base, b->entries >> 4);
}

// @gow1 00237588 @gow2 002f1f58
void reset_lock(JobQueue* q, u32 list) { lock_reset(q->shared->lock[list]); }

// @gow1-inline 00238ea8 @gow2-inline 002f3878  buffer_bind
// @gow1 00238068 @gow2 002f2a38
void attach_buffer(JobQueue* q, u32 list, JobBuffer* b) {
    lock_reset(q->shared->lock[list]);
    SharedBlock* s = q->shared;
    s->list_word[list] = 0;
    s->list_buffer[list] = b->base;
    s->list_last[list] = u32(b->entries) - 1;
    b->queue = q;
    b->list = s32(list);
}

// @gow1 0023a6d8 @gow2 002f50a8  the queue with one list (3) whose buffer follows the shared block
void queue_init_with_buffer(JobQueue* q, SharedBlock* shared, u32 bytes, const char* name) {
    queue_construct(q, shared, name);
    buffer_construct(&q->buffer, reinterpret_cast<u8*>(shared) + 0x80, bytes - 0x80);
    attach_buffer(q, 3, &q->buffer);
    SharedBlock* s = q->shared;
    s->state = 3;
    s->count = u32(s->count) - 1;
    buffer_clear(&q->buffer);
    reset_lock(q, 3);
}

// @gow1 00237498 @gow2 002f1e68
void queue_reset_locks(JobQueue* q) {
    for (int i = 0; i < 4; ++i) lock_reset(q->shared->lock[i]);
}

// the index after the last command written from the head on (the first empty word; no wrap)
// @gow1 002377a0 @gow2 002f2170  @gow1 00237810 @gow2 002f21e0
u32 list_end(JobQueue* q, u32 list) {
    SharedBlock* s = q->shared;
    u32 index = s->lock[list].head;
    const be<u64>* w = ptr<be<u64>>(u32(s->list_buffer[list]) + index * 8);
    while ((u64(*w) >> 32 & 0xffff) != 0) {
        ++index;
        ++w;
    }
    return index;
}

// @gow1 00237670 @gow2 002f2040
u16 list_completed(JobQueue* q, u32 list) {
    const ListLock& l = q->shared->lock[list];
    lwsync();
    return lock_min(l);
}

// @gow1 00237700 @gow2 002f20d0
bool list_reached(JobQueue* q, u32 list, u32 index) { return index <= list_completed(q, list); }

// @gow1 002375d8 @gow2 002f1fa8
void list_wait_reached(JobQueue* q, u32 list, u32 index) {
    while (list_completed(q, list) < index) {}
}

// the head and tail moved to the end of what is written, the owner slots freed: pending commands skipped
// @gow1 00238118 @gow2 002f2ae8
void list_skip_pending(JobQueue* q, u32 list) {
    const u16 end = u16(list_end(q, list));
    ListLock& l = q->shared->lock[list];
    lwsync();
    l.tail = end;
    l.head = end;
    lwsync();
    free_owners(l);
    lwsync();
}

// everything written has run (checked twice: nothing was added meanwhile) and, when this list is the
// active one, the workload is idle
// @gow1 00238460 @gow2 002f2e30  @gow1-inline 00238604  (its tail, a separate entry)
bool list_done(JobQueue* q, u32 list) {
    const u32 end = list_end(q, list);
    if (end > list_completed(q, list)) return false;
    if (end != list_end(q, list)) return false;
    lwsync();
    if (u32(q->shared->state) != list) return true;
    if (!q->spurs) return true;
    return workload_idle(q);
}

// @gow1 00238660 @gow2 002f3030
void list_wait_done(JobQueue* q, u32 list) {
    u32 end = list_end(q, list);
    for (;;) {
        while (list_completed(q, list) < end) {}
        const u32 again = list_end(q, list);
        if (again == end) break;
        end = again;
    }
    lwsync();
    if (u32(q->shared->state) != list) return;
    while (q->spurs && !workload_idle(q)) {}
}

// @gow1 00237b88 @gow2 002f2558
bool queue_idle(JobQueue* q) {
    if (!q->spurs) return true;
    return workload_idle(q);
}

// @gow1 002383d0 @gow2 002f2da0
void queue_wait_idle(JobQueue* q) {
    while (q->spurs && !workload_idle(q)) {}
}

// @gow1 00237fb8 @gow2 002f2988
void attach_cbuffer(JobQueue* q, u32 list, ConcurrentBuffer* b) {
    lock_reset(q->shared->lock[list]);
    SharedBlock* s = q->shared;
    s->list_word[list] = 1;   // 1: a concurrent array
    s->list_buffer[list] = b->base;
    s->list_last[list] = u32(b->entries) - 1;
    cbuffer_bind(b, q, s32(list));
}

// @gow1 00238860 @gow2 002f3230
void detach_cbuffer(JobQueue* q, u32 list, ConcurrentBuffer* b) {
    list_wait_done(q, list);
    cbuffer_detach(b);
    list_unbind(q, list);
}

// @gow1 00238b20 @gow2 002f34f0
void detach_buffer(JobQueue* q, u32 list, JobBuffer* b) {
    list_wait_done(q, list);
    buffer_detach(b);
    list_unbind(q, list);
}

// Walks the arrays from `list` as the SPU side would: each command is disassembled; a command that
// switches arrays (its result) moves on to that array. Returns the last array | the arrays visited << 16.
// @gow1 002378d0 @gow2 002f22a0
u32 queue_disassemble_arrays(JobQueue* q, u32 list, u32 flags) {
    const s32 max_contention = q->max_contention;
    u32 used = 1u << list;
    u32 last = q->shared->list_last[list];
    u32 buffer = q->shared->list_buffer[list];
    u32 cursor[4] = {};
    for (;;) {
        const u32 i = cursor[list];
        if (last <= i) job_assert(kContainerFile, 0x2e2, "jobIndexCurrArray < maxNumJobsCurrArray");
        const u64 word = *ptr<be<u64>>(buffer + i * 8);
        if ((word >> 32 & 0xffff) == 0) break;
        const s32 next = command_disassemble(word, flags, max_contention);
        cursor[list] = i + 1;
        if (next == -1) continue;
        if (u32(next) == list) job_assert(kContainerFile, 0x2f4, "nextArrayId != currentArrayId");
        used |= 1u << next;
        buffer = q->shared->list_buffer[next];
        last = q->shared->list_last[next];
        list = u32(next);
    }
    return list | used << 16;
}

// @gow1 00237a58 @gow2 002f2428
void queue_disassemble(JobQueue* q, u32 list, u32 flags) {
    if (flags & 1)
        wws_printf("Disassemble JobArrayContainer \"%s\", starting with job array %d (WorkloadHeader at "
                   "0x%08X):\n", q->name, list, u32(addr_of(q->shared.get())));   // 0x4884b0
    queue_disassemble_arrays(q, list, flags);
}

// the one-array queue (a JobList) disassembled: only array 3 may be used
// @gow1 00239a08 @gow2 002f43d8
void job_list_disassemble(JobQueue* q, u32 flags) {
    if (flags & 1)
        wws_printf("Disassemble JobList \"%s\" (WorkloadHeader at 0x%08X):\n", q->name,
                   u32(addr_of(q->shared.get())));   // 0x488568
    const u32 r = queue_disassemble_arrays(q, 3, flags);
    if (u16(r >> 16) != 8) job_assert(kJobListFile, 0x28, "usedArrays == (1 << kJobListActiveArrayId)");
    if ((r & 0xffff) != 3) job_assert(kJobListFile, 0x29, "finalActiveArray == kJobListActiveArrayId");
}

// the policy-module workload the SPUs run the arrays with ("Wws_Job"); the workload data is the shared
// block's address, with the audit buffer's in the high word when auditing
// @gow1 00237d10 @gow2 002f26e0
void queue_add_workload(JobQueue* q, ps3::CellSpurs* spurs, const u8* priorities, s32 max_contention,
                        u32 base_addr, AuditManager* audit) {
    if (base_addr != 0x10) {
        wws_printf("Application thinks baseAddr is 0x%X, Library thinks it's 0x%X\n", base_addr, 0x10);   // 0x488510
        job_assert(kContainerFile, 0xe9, "false");
    }
    ps3::CellSpursInfo info;
    ps3::cellSpursGetInfo(spurs, &info);
    q->spurs = spurs;
    const u32 shared = u32(addr_of(q->shared.get()));
    const u32 module = policy_module_address();
    const u32 module_size = policy_module_size();
    q->max_contention = max_contention;
    u64 data = shared;
    if (audit) data |= u64(audit_buffer_address(audit)) << 32;
    ps3::CellSpursWorkloadAttribute attr;
    ps3::_cellSpursWorkloadAttributeInitialize(&attr, 1, 0x240001, module, module_size, data, priorities, 1,
                                               u32(max_contention));
    ps3::cellSpursWorkloadAttributeSetName(&attr, "Wws_Job", q->name);   // 0x488558
    ps3::cellSpursAddWorkloadWithAttribute(spurs, &q->workload, &attr);
    ps3::cellSpursRequestIdleSpu(spurs, q->workload, 7);
    ps3::cellSpursSetExceptionEventHandler(spurs, q->workload, &exception_handler, q);   // desc 0x5345bc
    if (audit) audit_register_queue(audit, q);
}

// @gow1 00237ad0 @gow2 002f24a0
void queue_remove_workload(JobQueue* q) {
    ps3::cellSpursShutdownWorkload(q->spurs.get(), q->workload);
    ps3::cellSpursWaitForWorkloadShutdown(q->spurs.get(), q->workload);
    while (ps3::cellSpursRemoveWorkload(q->spurs.get(), q->workload) == ps3::CELL_SPURS_POLICY_MODULE_ERROR_BUSY) {}
    q->spurs = nullptr;
    q->max_contention = -1;
    q->workload = 0xffffffffu;
}

// wait until the JobList's array has run up to its buffer's count, then for the workload to go idle
// @gow1 0023a478 @gow2 002f4e48
void job_list_wait(JobQueue* q) {
    const u16 index = u16(u32(q->buffer.read));
    while (!list_reached(q, 3, index)) {}
    queue_wait_idle(q);
}

// the address of the next command slot, then n end commands written there
// @gow1 0023a578 @gow2 002f4f48
u32 job_list_reserve(JobQueue* q, u32 n) {
    const u32 at = u32(q->buffer.base) + u32(q->buffer.read) * 8;
    for (u32 i = 0; i < n; ++i) buffer_push_end(&q->buffer);
    return at;
}

// the JobList over a concurrent buffer (array 3) that follows the shared block
// @gow1 0023a600 @gow2 002f4fd0
void cqueue_init_with_buffer(JobQueue* q, SharedBlock* shared, u32 bytes, const char* name) {
    auto* b = reinterpret_cast<ConcurrentBuffer*>(&q->buffer);
    queue_construct(q, shared, name);
    cbuffer_construct(b, u32(addr_of(shared)) + 0x80, bytes - 0x80);
    attach_cbuffer(q, 3, b);
    SharedBlock* s = q->shared;
    s->state = 3;
    s->count = u32(s->count) - 1;
    cbuffer_clear(b);
    reset_lock(q, 3);
}

}  // namespace gowc::wws
