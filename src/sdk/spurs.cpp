// SuperMedo God of War Collection PC - SPURS re-implemented natively (see spurs.h).
//
// One mutex and one condition variable guard every SPURS object: the games create a handful of tasksets,
// queues and flags, and every wait is a "wait until this state changes" loop.
// Deviation from the PS3, on purpose: a blocking wait inside a taskset that is being shut down returns
// CELL_SPURS_TASK_ERROR_SHUTDOWN instead of hanging, so cellSpursJoinTaskset can always finish.
#include "sdk/spurs.h"
#include "sdk/ps3_api.h"

#include <condition_variable>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "gowc/arena.h"

#ifndef _WIN32
extern "C" void gowc_run_on_arena_stack(void (*fn)(void*), void* arg, gowc::u32 stack_bytes);
#endif

namespace gowc::ps3 {

struct SpuTask;

namespace {

constexpr s32 CELL_OK = 0;
constexpr u32 kSpursAttrMagic = 0x53415454;    // 'SATT'
constexpr u32 kTasksetAttrMagic = 0x54415454;  // 'TATT'

// what the attribute calls record (the port's own layout inside the opaque attribute structs)
struct SpursAttr {
    u32 magic;
    u32 n_spus;
    s32 spu_priority, ppu_priority;
    s32 group_type;
    bool exit_if_no_work, spu_printf;
    char prefix[16];
};
static_assert(sizeof(SpursAttr) <= sizeof(CellSpursAttribute));

struct TasksetAttr {
    u32 magic;
    u32 max_contention;
    u64 args;
    u8 priority[8];
    u32 size;
    char name[32];
};
static_assert(sizeof(TasksetAttr) <= sizeof(CellSpursTasksetAttribute));

struct Spurs {
    std::string prefix;
    u32 n_spus = 0;
};

struct Taskset {
    Spurs* spurs = nullptr;
    std::string name;
    u64 args = 0;
    bool shutdown = false;
    u32 next_id = 0;
    std::vector<std::unique_ptr<SpuTask>> tasks;
};

struct EventFlag {
    Taskset* taskset = nullptr;   // null: PPU-only flag
    u32 clear_mode = 0, direction = 0;
    u16 bits = 0;
};

struct LFQueue {
    Taskset* taskset = nullptr;
    u8* buffer = nullptr;
    u32 entry_size = 0, depth = 0, direction = 0;
    u64 pushed = 0, popped = 0;
    u32 count() const { return u32(pushed - popped); }
};

std::mutex g_mx;
std::condition_variable g_cv;
std::unordered_map<const void*, std::unique_ptr<Spurs>> g_instances;
std::unordered_map<const void*, std::unique_ptr<Taskset>> g_tasksets;
std::unordered_map<const void*, std::unique_ptr<EventFlag>> g_flags;
std::unordered_map<const void*, std::unique_ptr<LFQueue>> g_queues;

template <class T>
T* find(std::unordered_map<const void*, std::unique_ptr<T>>& m, const void* key) {
    auto it = m.find(key);
    return it == m.end() ? nullptr : it->second.get();
}

bool aligned(const void* p, uintptr_t a) { return (reinterpret_cast<uintptr_t>(p) & (a - 1)) == 0; }

struct TaskExit {
    s32 code;
};

}  // namespace

struct SpuTask {
    Taskset* taskset = nullptr;
    CellSpursTaskset* ps3_taskset = nullptr;
    u32 id = 0;
    const SpuProgram* program = nullptr;
    CellSpursTaskArgument argument{};
    std::thread thread;
    bool running = false;
    s32 exit_code = 0;
};

namespace {

thread_local SpuTask* t_task = nullptr;

// in a task whose taskset is shutting down (caller holds g_mx)
bool task_shutting_down() { return t_task && t_task->taskset->shutdown; }

void run_task(SpuTask* task) {
    t_task = task;
    s32 code = 0;
    try {
        task->program->task_main(task->argument);
    } catch (const TaskExit& e) {
        code = e.code;
    }
    std::lock_guard lk(g_mx);
    task->exit_code = code;
    task->running = false;
    g_cv.notify_all();
}

s32 flag_wait(CellSpursEventFlag* flag, be<u16>* mask, u32 mode, bool block) {
    if (!flag || !mask) return CELL_SPURS_TASK_ERROR_NULL_POINTER;
    if (!aligned(flag, 128)) return CELL_SPURS_TASK_ERROR_ALIGN;
    const u16 want = *mask;
    if (mode > CELL_SPURS_EVENT_FLAG_AND || want == 0) return CELL_SPURS_TASK_ERROR_INVAL;
    std::unique_lock lk(g_mx);
    EventFlag* f = find(g_flags, flag);
    if (!f) return CELL_SPURS_TASK_ERROR_SRCH;
    for (;;) {
        const u16 hit = f->bits & want;
        if (mode == CELL_SPURS_EVENT_FLAG_OR ? hit != 0 : hit == want) {
            *mask = hit;
            if (f->clear_mode == CELL_SPURS_EVENT_FLAG_CLEAR_AUTO) f->bits &= u16(~hit);
            return CELL_OK;
        }
        if (!block) return CELL_SPURS_TASK_ERROR_BUSY;
        if (task_shutting_down()) return CELL_SPURS_TASK_ERROR_SHUTDOWN;
        g_cv.wait(lk);
    }
}

s32 queue_push(CellSpursLFQueue* queue, const void* entry, bool block) {
    if (!queue || !entry) return CELL_SYNC_ERROR_NULL_POINTER;
    std::unique_lock lk(g_mx);
    LFQueue* q = find(g_queues, queue);
    if (!q) return CELL_SYNC_ERROR_STAT;
    while (q->count() >= q->depth) {
        if (!block) return CELL_SYNC_ERROR_AGAIN;
        if (task_shutting_down()) return CELL_SPURS_TASK_ERROR_SHUTDOWN;
        g_cv.wait(lk);
    }
    std::memcpy(q->buffer + (q->pushed % q->depth) * q->entry_size, entry, q->entry_size);
    q->pushed++;
    g_cv.notify_all();
    return CELL_OK;
}

s32 queue_pop(CellSpursLFQueue* queue, void* entry, bool block) {
    if (!queue || !entry) return CELL_SYNC_ERROR_NULL_POINTER;
    std::unique_lock lk(g_mx);
    LFQueue* q = find(g_queues, queue);
    if (!q) return CELL_SYNC_ERROR_STAT;
    while (q->count() == 0) {
        if (!block) return CELL_SYNC_ERROR_AGAIN;
        if (task_shutting_down()) return CELL_SPURS_TASK_ERROR_SHUTDOWN;
        g_cv.wait(lk);
    }
    std::memcpy(entry, q->buffer + (q->popped % q->depth) * q->entry_size, q->entry_size);
    q->popped++;
    g_cv.notify_all();
    return CELL_OK;
}

}  // namespace

extern "C" {

// ---------------------------------------------------------------- SPURS instance

// @sdk _cellSpursAttributeInitialize
s32 _cellSpursAttributeInitialize(CellSpursAttribute* attr, u32 revision, u32 sdk_version, u32 n_spus,
                                  s32 spu_priority, s32 ppu_priority, bool exit_if_no_work) {
    (void)revision;
    (void)sdk_version;
    if (!attr) return CELL_SPURS_CORE_ERROR_NULL_POINTER;
    std::memset(attr, 0, sizeof(*attr));
    auto* a = reinterpret_cast<SpursAttr*>(attr->opaque);
    a->magic = kSpursAttrMagic;
    a->n_spus = n_spus;
    a->spu_priority = spu_priority;
    a->ppu_priority = ppu_priority;
    a->exit_if_no_work = exit_if_no_work;
    return CELL_OK;
}

// @sdk cellSpursAttributeSetNamePrefix
s32 cellSpursAttributeSetNamePrefix(CellSpursAttribute* attr, const char* prefix, u32 size) {
    if (!attr || !prefix) return CELL_SPURS_CORE_ERROR_NULL_POINTER;
    auto* a = reinterpret_cast<SpursAttr*>(attr->opaque);
    if (size > 15) return CELL_SPURS_CORE_ERROR_INVAL;
    std::memcpy(a->prefix, prefix, size);
    a->prefix[size] = 0;
    return CELL_OK;
}

// @lib gow1 00326bf4 spu_printf_initialize @lib gow2 003759ac spu_printf_initialize
s32 spu_printf_initialize(s32 prio, void (*handler)(u32 arg)) {
    (void)prio; (void)handler;
    return CELL_OK;
}

// @sdk cellSpursAttributeEnableSpuPrintfIfAvailable
s32 cellSpursAttributeEnableSpuPrintfIfAvailable(CellSpursAttribute* attr) {
    if (!attr) return CELL_SPURS_CORE_ERROR_NULL_POINTER;
    reinterpret_cast<SpursAttr*>(attr->opaque)->spu_printf = true;
    return CELL_OK;
}

// @sdk cellSpursAttributeSetSpuThreadGroupType
s32 cellSpursAttributeSetSpuThreadGroupType(CellSpursAttribute* attr, s32 type) {
    if (!attr) return CELL_SPURS_CORE_ERROR_NULL_POINTER;
    reinterpret_cast<SpursAttr*>(attr->opaque)->group_type = type;
    return CELL_OK;
}

// @sdk cellSpursInitializeWithAttribute
s32 cellSpursInitializeWithAttribute(CellSpurs* spurs, const CellSpursAttribute* attr) {
    if (!spurs || !attr) return CELL_SPURS_CORE_ERROR_NULL_POINTER;
    auto* a = reinterpret_cast<const SpursAttr*>(attr->opaque);
    if (a->magic != kSpursAttrMagic) return CELL_SPURS_CORE_ERROR_INVAL;
    std::lock_guard lk(g_mx);
    if (find(g_instances, spurs)) return CELL_SPURS_CORE_ERROR_STAT;
    auto s = std::make_unique<Spurs>();
    s->prefix = a->prefix;
    s->n_spus = a->n_spus;
    log("spurs: instance '%s' (%u SPUs) at %p\n", s->prefix.c_str(), s->n_spus, (void*)spurs);
    g_instances[spurs] = std::move(s);
    return CELL_OK;
}

// @sdk cellSpursFinalize
s32 cellSpursFinalize(CellSpurs* spurs) {
    if (!spurs) return CELL_SPURS_CORE_ERROR_NULL_POINTER;
    std::lock_guard lk(g_mx);
    Spurs* s = find(g_instances, spurs);
    if (!s) return CELL_SPURS_CORE_ERROR_STAT;
    for (auto& [key, ts] : g_tasksets)
        if (ts->spurs == s) return CELL_SPURS_CORE_ERROR_STAT;   // a taskset still uses it
    g_instances.erase(spurs);
    return CELL_OK;
}

// ---------------------------------------------------------------- tasksets and tasks

// @sdk _cellSpursTasksetAttributeInitialize
s32 _cellSpursTasksetAttributeInitialize(CellSpursTasksetAttribute* attr, u32 revision, u32 sdk_version,
                                         u64 args, const u8* priority, u32 max_contention) {
    (void)revision;
    (void)sdk_version;
    if (!attr || !priority) return CELL_SPURS_TASK_ERROR_NULL_POINTER;
    std::memset(attr, 0, sizeof(*attr));
    auto* a = reinterpret_cast<TasksetAttr*>(attr->opaque);
    a->magic = kTasksetAttrMagic;
    a->args = args;
    std::memcpy(a->priority, priority, 8);
    a->max_contention = max_contention;
    a->size = sizeof(CellSpursTaskset);
    return CELL_OK;
}

// @sdk cellSpursTasksetAttributeSetName
s32 cellSpursTasksetAttributeSetName(CellSpursTasksetAttribute* attr, const char* name) {
    if (!attr || !name) return CELL_SPURS_TASK_ERROR_NULL_POINTER;
    auto* a = reinterpret_cast<TasksetAttr*>(attr->opaque);
    std::strncpy(a->name, name, sizeof(a->name) - 1);
    return CELL_OK;
}

// @sdk cellSpursTasksetAttributeSetTasksetSize
s32 cellSpursTasksetAttributeSetTasksetSize(CellSpursTasksetAttribute* attr, u32 size) {
    if (!attr) return CELL_SPURS_TASK_ERROR_NULL_POINTER;
    if (size != 6400 && size != 10496) return CELL_SPURS_TASK_ERROR_INVAL;   // CellSpursTaskset / Taskset2
    reinterpret_cast<TasksetAttr*>(attr->opaque)->size = size;
    return CELL_OK;
}

// @sdk cellSpursCreateTasksetWithAttribute
s32 cellSpursCreateTasksetWithAttribute(CellSpurs* spurs, CellSpursTaskset* taskset,
                                        const CellSpursTasksetAttribute* attr) {
    if (!spurs || !taskset || !attr) return CELL_SPURS_TASK_ERROR_NULL_POINTER;
    if (!aligned(taskset, 128)) return CELL_SPURS_TASK_ERROR_ALIGN;
    auto* a = reinterpret_cast<const TasksetAttr*>(attr->opaque);
    if (a->magic != kTasksetAttrMagic) return CELL_SPURS_TASK_ERROR_INVAL;
    std::lock_guard lk(g_mx);
    Spurs* s = find(g_instances, spurs);
    if (!s) return CELL_SPURS_TASK_ERROR_SRCH;
    if (find(g_tasksets, taskset)) return CELL_SPURS_TASK_ERROR_BUSY;
    std::memset(taskset, 0, a->size);
    auto ts = std::make_unique<Taskset>();
    ts->spurs = s;
    ts->name = a->name;
    ts->args = a->args;
    log("spurs: taskset '%s' at %p\n", ts->name.c_str(), (void*)taskset);
    g_tasksets[taskset] = std::move(ts);
    return CELL_OK;
}

// @sdk cellSpursCreateTask
s32 cellSpursCreateTask(CellSpursTaskset* taskset, be<u32>* id, const SpuProgram* elf, const void* context_save,
                        u32 context_size, const CellSpursTaskLsPattern* ls_pattern,
                        const CellSpursTaskArgument* argument) {
    (void)context_save;
    (void)context_size;
    (void)ls_pattern;   // natively a task keeps its state on its own thread; nothing is swapped out
    if (!taskset || !id || !elf) return CELL_SPURS_TASK_ERROR_NULL_POINTER;
    if (!elf->task_main) fatal("SPU program '%s' (PS3 image %08x) is not decompiled yet", elf->name, elf->ps3_image);
    std::lock_guard lk(g_mx);
    Taskset* ts = find(g_tasksets, taskset);
    if (!ts) return CELL_SPURS_TASK_ERROR_SRCH;
    if (ts->shutdown) return CELL_SPURS_TASK_ERROR_STAT;
    if (ts->next_id >= 128) return CELL_SPURS_TASK_ERROR_AGAIN;   // CELL_SPURS_MAX_TASK
    auto task = std::make_unique<SpuTask>();
    task->taskset = ts;
    task->ps3_taskset = taskset;
    task->id = ts->next_id++;
    task->program = elf;
    if (argument) task->argument = *argument;
    task->running = true;
    SpuTask* t = task.get();
    ts->tasks.push_back(std::move(task));
#ifdef _WIN32
    t->thread = std::thread(run_task, t);
#else
    // Linux: run SPU task threads on a low-4GB arena stack so stack addresses fit in 32-bit PS3 pointers
    t->thread = std::thread([t] {
        gowc_run_on_arena_stack([](void* p) { run_task(static_cast<SpuTask*>(p)); }, t, 1u << 20);
    });
#endif
    *id = t->id;
    log("spurs: task %u '%s' in taskset '%s'\n", t->id, elf->name, ts->name.c_str());
    return CELL_OK;
}

// @sdk cellSpursShutdownTaskset
s32 cellSpursShutdownTaskset(CellSpursTaskset* taskset) {
    if (!taskset) return CELL_SPURS_TASK_ERROR_NULL_POINTER;
    std::lock_guard lk(g_mx);
    Taskset* ts = find(g_tasksets, taskset);
    if (!ts) return CELL_SPURS_TASK_ERROR_SRCH;
    if (ts->shutdown) return CELL_SPURS_TASK_ERROR_STAT;
    ts->shutdown = true;
    g_cv.notify_all();
    return CELL_OK;
}

// @sdk cellSpursJoinTaskset
s32 cellSpursJoinTaskset(CellSpursTaskset* taskset) {
    if (!taskset) return CELL_SPURS_TASK_ERROR_NULL_POINTER;
    std::unique_ptr<Taskset> ts;
    {
        std::unique_lock lk(g_mx);
        Taskset* t = find(g_tasksets, taskset);
        if (!t) return CELL_SPURS_TASK_ERROR_SRCH;
        if (!t->shutdown) return CELL_SPURS_TASK_ERROR_STAT;
        g_cv.wait(lk, [t] {
            for (auto& task : t->tasks)
                if (task->running) return false;
            return true;
        });
        ts = std::move(g_tasksets[taskset]);
        g_tasksets.erase(taskset);
    }
    for (auto& task : ts->tasks)
        if (task->thread.joinable()) task->thread.join();
    return CELL_OK;
}

// ---------------------------------------------------------------- event flags

// @sdk _cellSpursEventFlagInitialize
s32 _cellSpursEventFlagInitialize(CellSpurs* spurs, CellSpursTaskset* taskset, CellSpursEventFlag* flag,
                                  u32 clear_mode, u32 direction) {
    (void)spurs;
    if (!flag) return CELL_SPURS_TASK_ERROR_NULL_POINTER;
    if (!aligned(flag, 128)) return CELL_SPURS_TASK_ERROR_ALIGN;
    if (clear_mode > CELL_SPURS_EVENT_FLAG_CLEAR_MANUAL || direction > CELL_SPURS_EVENT_FLAG_ANY2ANY)
        return CELL_SPURS_TASK_ERROR_INVAL;
    std::lock_guard lk(g_mx);
    std::memset(flag, 0, sizeof(*flag));
    auto f = std::make_unique<EventFlag>();
    f->taskset = taskset ? find(g_tasksets, taskset) : nullptr;
    f->clear_mode = clear_mode;
    f->direction = direction;
    g_flags[flag] = std::move(f);
    return CELL_OK;
}

// The PPU waits on SPU-set flags through an lv2 event queue on the PS3; natively it just waits.
// @sdk cellSpursEventFlagAttachLv2EventQueue
s32 cellSpursEventFlagAttachLv2EventQueue(CellSpursEventFlag* flag) {
    if (!flag) return CELL_SPURS_TASK_ERROR_NULL_POINTER;
    std::lock_guard lk(g_mx);
    return find(g_flags, flag) ? CELL_OK : CELL_SPURS_TASK_ERROR_SRCH;
}

// @sdk cellSpursEventFlagDetachLv2EventQueue
s32 cellSpursEventFlagDetachLv2EventQueue(CellSpursEventFlag* flag) {
    if (!flag) return CELL_SPURS_TASK_ERROR_NULL_POINTER;
    std::lock_guard lk(g_mx);
    return find(g_flags, flag) ? CELL_OK : CELL_SPURS_TASK_ERROR_SRCH;
}

// @sdk cellSpursEventFlagSet
s32 cellSpursEventFlagSet(CellSpursEventFlag* flag, u16 bits) {
    if (!flag) return CELL_SPURS_TASK_ERROR_NULL_POINTER;
    std::lock_guard lk(g_mx);
    EventFlag* f = find(g_flags, flag);
    if (!f) return CELL_SPURS_TASK_ERROR_SRCH;
    f->bits |= bits;
    g_cv.notify_all();
    return CELL_OK;
}

// @sdk cellSpursEventFlagClear
s32 cellSpursEventFlagClear(CellSpursEventFlag* flag, u16 bits) {
    if (!flag) return CELL_SPURS_TASK_ERROR_NULL_POINTER;
    std::lock_guard lk(g_mx);
    EventFlag* f = find(g_flags, flag);
    if (!f) return CELL_SPURS_TASK_ERROR_SRCH;
    f->bits &= u16(~bits);
    return CELL_OK;
}

// @sdk cellSpursEventFlagWait
s32 cellSpursEventFlagWait(CellSpursEventFlag* flag, be<u16>* mask, u32 mode) {
    return flag_wait(flag, mask, mode, true);
}

// @sdk cellSpursEventFlagTryWait
s32 cellSpursEventFlagTryWait(CellSpursEventFlag* flag, be<u16>* mask, u32 mode) {
    return flag_wait(flag, mask, mode, false);
}

// ---------------------------------------------------------------- lock-free queues

// @sdk _cellSpursLFQueueInitialize
s32 _cellSpursLFQueueInitialize(CellSpursTaskset* taskset, CellSpursLFQueue* queue, void* buffer, u32 size,
                                u32 depth, u32 direction) {
    if (!queue || !buffer) return CELL_SYNC_ERROR_NULL_POINTER;
    if (!aligned(queue, 128) || !aligned(buffer, 16)) return CELL_SYNC_ERROR_INVAL;
    if (size == 0 || size > 0x4000 || (size & 15) || depth == 0 || depth > 0x7fff ||
        direction > CELL_SYNC_QUEUE_ANY2ANY)
        return CELL_SYNC_ERROR_INVAL;
    std::lock_guard lk(g_mx);
    std::memset(queue, 0, sizeof(*queue));
    auto q = std::make_unique<LFQueue>();
    q->taskset = taskset ? find(g_tasksets, taskset) : nullptr;
    q->buffer = static_cast<u8*>(buffer);
    q->entry_size = size;
    q->depth = depth;
    q->direction = direction;
    g_queues[queue] = std::move(q);
    return CELL_OK;
}

// @sdk cellSpursLFQueueAttachLv2EventQueue
s32 cellSpursLFQueueAttachLv2EventQueue(CellSpursLFQueue* queue) {
    if (!queue) return CELL_SYNC_ERROR_NULL_POINTER;
    std::lock_guard lk(g_mx);
    return find(g_queues, queue) ? CELL_OK : CELL_SYNC_ERROR_STAT;
}

// @sdk cellSpursLFQueueDetachLv2EventQueue
s32 cellSpursLFQueueDetachLv2EventQueue(CellSpursLFQueue* queue) {
    if (!queue) return CELL_SYNC_ERROR_NULL_POINTER;
    std::lock_guard lk(g_mx);
    return find(g_queues, queue) ? CELL_OK : CELL_SYNC_ERROR_STAT;
}

// @sdk _cellSpursLFQueuePushBody
s32 _cellSpursLFQueuePushBody(CellSpursLFQueue* queue, const void* entry, u32 is_blocking) {
    return queue_push(queue, entry, is_blocking != 0);
}

// @sdk _cellSpursLFQueuePopBody
s32 _cellSpursLFQueuePopBody(CellSpursLFQueue* queue, void* entry, u32 is_blocking) {
    return queue_pop(queue, entry, is_blocking != 0);
}

// @sdk cellSyncLFQueueSize
s32 cellSyncLFQueueSize(CellSyncLFQueue* queue, be<u32>* size) {
    if (!queue || !size) return CELL_SYNC_ERROR_NULL_POINTER;
    std::lock_guard lk(g_mx);
    LFQueue* q = find(g_queues, queue);
    if (!q) return CELL_SYNC_ERROR_STAT;
    *size = q->count();
    return CELL_OK;
}

// The custom "Wws_Job" workload: no SPU policy module runs in the port (its jobs are native code), so
// the workload calls keep only their bookkeeping.
namespace {
struct WorkloadState {
    u8 priority[8];
    u8 ready_count;
};
std::map<std::pair<const CellSpurs*, u32>, WorkloadState> g_workloads;

// what the port keeps of a workload attribute (inside the attribute's own 512 bytes)
struct WorkloadAttr {
    u64 data;
    u8 priority[8];
    u32 policy_module, size, min_contention, max_contention;
    const char* name_class;
    const char* name_instance;
};
static_assert(sizeof(WorkloadAttr) <= sizeof(CellSpursWorkloadAttribute));
std::map<const CellSpurs*, u32> g_next_wid;
}  // namespace

// @sdk cellSpursSetPriorities
s32 cellSpursSetPriorities(CellSpurs* spurs, u32 wid, const u8* priorities) {
    if (!spurs || !priorities) return CELL_SPURS_CORE_ERROR_NULL_POINTER;
    std::lock_guard lk(g_mx);
    std::memcpy(g_workloads[{spurs, wid}].priority, priorities, 8);
    return CELL_OK;
}

// @sdk cellSpursGetWorkloadInfo
s32 cellSpursGetWorkloadInfo(CellSpurs* spurs, u32 wid, CellSpursWorkloadInfo* info) {
    if (!spurs || !info) return CELL_SPURS_CORE_ERROR_NULL_POINTER;
    std::lock_guard lk(g_mx);
    const WorkloadState& w = g_workloads[{spurs, wid}];
    std::memset(info, 0, sizeof(*info));
    std::memcpy(info->priority, w.priority, 8);
    info->ready_count = w.ready_count;
    return CELL_OK;
}

// @sdk cellSpursGetInfo
s32 cellSpursGetInfo(CellSpurs* spurs, CellSpursInfo* info) {
    if (!spurs || !info) return CELL_SPURS_CORE_ERROR_NULL_POINTER;
    std::memset(info, 0, sizeof(*info));
    return CELL_OK;
}

// @sdk _cellSpursWorkloadAttributeInitialize
s32 _cellSpursWorkloadAttributeInitialize(CellSpursWorkloadAttribute* attr, u32 revision, u32 sdk_version,
                                          u32 policy_module, u32 size, u64 data, const u8* priority,
                                          u32 min_contention, u32 max_contention) {
    (void)revision;
    (void)sdk_version;
    if (!attr || !priority) return CELL_SPURS_CORE_ERROR_NULL_POINTER;
    std::memset(attr, 0, sizeof(*attr));
    auto* a = reinterpret_cast<WorkloadAttr*>(attr);
    a->data = data;
    std::memcpy(a->priority, priority, 8);
    a->policy_module = policy_module;
    a->size = size;
    a->min_contention = min_contention;
    a->max_contention = max_contention;
    return CELL_OK;
}

// @sdk cellSpursWorkloadAttributeSetName
s32 cellSpursWorkloadAttributeSetName(CellSpursWorkloadAttribute* attr, const char* name_class,
                                      const char* name_instance) {
    if (!attr) return CELL_SPURS_CORE_ERROR_NULL_POINTER;
    auto* a = reinterpret_cast<WorkloadAttr*>(attr);
    a->name_class = name_class;
    a->name_instance = name_instance;
    return CELL_OK;
}

// @sdk cellSpursAddWorkloadWithAttribute
s32 cellSpursAddWorkloadWithAttribute(CellSpurs* spurs, be<u32>* wid, const CellSpursWorkloadAttribute* attr) {
    if (!spurs || !wid || !attr) return CELL_SPURS_CORE_ERROR_NULL_POINTER;
    const auto* a = reinterpret_cast<const WorkloadAttr*>(attr);
    std::lock_guard lk(g_mx);
    const u32 id = g_next_wid[spurs]++;
    WorkloadState& w = g_workloads[{spurs, id}];
    std::memcpy(w.priority, a->priority, 8);
    w.ready_count = 0;
    *wid = id;
    return CELL_OK;
}

// @sdk cellSpursRequestIdleSpu
s32 cellSpursRequestIdleSpu(CellSpurs* spurs, u32 wid, u32 count) {
    (void)wid;
    (void)count;
    return spurs ? CELL_OK : CELL_SPURS_CORE_ERROR_NULL_POINTER;
}

// @sdk cellSpursSetExceptionEventHandler
s32 cellSpursSetExceptionEventHandler(CellSpurs* spurs, u32 wid, CellSpursExceptionEventHandler handler,
                                      void* arg) {
    (void)wid;
    (void)arg;
    return spurs && handler ? CELL_OK : CELL_SPURS_CORE_ERROR_NULL_POINTER;
}

// @sdk cellSpursShutdownWorkload
s32 cellSpursShutdownWorkload(CellSpurs* spurs, u32 wid) {
    (void)wid;
    return spurs ? CELL_OK : CELL_SPURS_CORE_ERROR_NULL_POINTER;
}

// @sdk cellSpursWaitForWorkloadShutdown
s32 cellSpursWaitForWorkloadShutdown(CellSpurs* spurs, u32 wid) {
    (void)wid;
    return spurs ? CELL_OK : CELL_SPURS_CORE_ERROR_NULL_POINTER;
}

// @sdk cellSpursRemoveWorkload
s32 cellSpursRemoveWorkload(CellSpurs* spurs, u32 wid) {
    if (!spurs) return CELL_SPURS_CORE_ERROR_NULL_POINTER;
    std::lock_guard lk(g_mx);
    g_workloads.erase({spurs, wid});
    return CELL_OK;
}

// @sdk cellSpursReadyCountStore
s32 cellSpursReadyCountStore(CellSpurs* spurs, u32 wid, u32 value) {
    if (!spurs) return CELL_SPURS_CORE_ERROR_NULL_POINTER;
    if (value > 0xff) return CELL_SPURS_CORE_ERROR_INVAL;
    std::lock_guard lk(g_mx);
    g_workloads[{spurs, wid}].ready_count = u8(value);
    return CELL_OK;
}

// sys_memory_get_page_attribute (syscall 0x15f): the WWS command-list checker asks it whether SPUs may read
// an address. All game memory in the port is one read/write arena (or the exe image), reachable from every
// thread, so every address below 4 GB reports read/write 64 KB pages with all access rights.
// @sdk sys_memory_get_page_attribute
s32 sys_memory_get_page_attribute(u32 addr, sys_page_attr_t* attr) {
    (void)addr;
    if (!attr) return s32(0x8001000d);   // CELL_EFAULT
    attr->attribute = 0x40000;           // SYS_MEMORY_PROT_READ_WRITE
    attr->access_right = 0xf;            // PPU thread, handler, SPU thread, raw SPU
    attr->page_size = 0x10000;
    attr->pad = 0;
    return CELL_OK;
}

// sys_spu_thread_read_ls (syscall 0xb6): reads 1/2/4/8 bytes of an SPU thread's local store. The port has
// no SPU threads (SPU programs run as host threads without a local store), so every thread id is unknown.
// Only the WWS exception handler calls it, and nothing raises SPU exceptions in the port.
// @sdk sys_spu_thread_read_ls
s32 sys_spu_thread_read_ls(u32 thread, u32 lsa, be<u64>* value, u32 type) {
    (void)thread;
    if (!value) return s32(0x8001000d);   // CELL_EFAULT
    if ((type != 1 && type != 2 && type != 4 && type != 8) || lsa >= 0x40000 || (lsa & (type - 1)) != 0)
        return s32(0x80010002);           // CELL_EINVAL
    return s32(0x80010005);               // CELL_ESRCH: no such SPU thread
}

}  // extern "C"

// ---------------------------------------------------------------- SPU side

namespace spurs_task {

static SpuTask& current() {
    if (!t_task) fatal("spurs_task: called outside a SPURS task");
    return *t_task;
}

u32 task_id() { return current().id; }
CellSpursTaskset* taskset() { return current().ps3_taskset; }
const CellSpursTaskArgument& argument() { return current().argument; }

void exit(s32 code) {
    current();
    throw TaskExit{code};
}

bool shutdown_requested() {
    std::lock_guard lk(g_mx);
    return current().taskset->shutdown;
}

void yield() { std::this_thread::yield(); }

s32 lfqueue_pop(CellSpursLFQueue* queue, void* entry, bool blocking) { return queue_pop(queue, entry, blocking); }
s32 lfqueue_push(CellSpursLFQueue* queue, const void* entry, bool blocking) {
    return queue_push(queue, entry, blocking);
}

}  // namespace spurs_task

}  // namespace gowc::ps3
