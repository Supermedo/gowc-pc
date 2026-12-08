// SuperMedo God of War Collection PC - SDK replacement: EDGE zlib inflate queue (see edge_zlib.h).
#include "sdk/edge_zlib.h"

#include <atomic>
#include <cstdio>
#include <cstring>

#include "gowc/arena.h"
#include "sdk/libc.h"
#include "sdk/ps3_api.h"

namespace gowc::edge {

using namespace ps3;

static void check(bool ok, const char* what) {   // the library's assertions (0x326588)
    if (!ok) fatal("edgezlib_inflate_queue.cpp: assertion failed: %s", what);
}

// @lib gow1 00264508 edgeZlibGetInflateTaskContextSaveSize @lib gow2 0031eed8 edgeZlibGetInflateTaskContextSaveSize
// @lib gow1 00264510 edgeZlibGetInflateTaskContextSaveSize @lib gow2 0031eee0 edgeZlibGetInflateTaskContextSaveSize (second copy)
u32 zlib_inflate_task_context_save_size() { return 1024 + 2048; }

// @lib gow1 00264554 edgeZlibGetInflateQueueSize @lib gow2 0031ef24 edgeZlibGetInflateQueueSize
u32 zlib_inflate_queue_size(u32 max_entries) {
    check(max_entries > 0, "maxNumQueueEntries > 0");
    return (max_entries * 32 + 0x80) & ~0x1fu;
}

// @lib gow1 00264b48 edgeZlibCreateInflateQueue @lib gow2 0031f518 edgeZlibCreateInflateQueue
CellSpursLFQueue* zlib_create_inflate_queue(CellSpurs* spurs, u32 max_entries, void* buffer, u32 buffer_size) {
    check(buffer_size == zlib_inflate_queue_size(max_entries),
          "bufferSize == edgeZlibGetInflateQueueSize( maxNumQueueEntries )");
    check(buffer_size == 128 + max_entries * 32, "bufferSize == (128 + (maxNumQueueEntries * 32))");
    check((reinterpret_cast<uintptr_t>(buffer) & 0x7f) == 0, "(((uint32_t)pBuffer) & 0x7F) == 0");
    std::memset(buffer, 0, buffer_size);
    auto* queue = static_cast<CellSpursLFQueue*>(buffer);   // the queue header, entries after it
    check(spurs && (reinterpret_cast<uintptr_t>(spurs) & 0x7f) == 0, "0 == ret");
    // the PS3 tags a CellSpurs with bit 0; the port's queue only needs to know it is not a taskset
    s32 ret = _cellSpursLFQueueInitialize(nullptr, queue, static_cast<u8*>(buffer) + 0x80, 0x20, max_entries,
                                          CELL_SYNC_QUEUE_ANY2ANY);
    check(ret == 0, "0 == ret");
    ret = cellSpursLFQueueAttachLv2EventQueue(queue);
    check(ret == 0, "0 == ret");
    return queue;
}

// @lib gow1 00264518 edgeZlibDestroyInflateQueue @lib gow2 0031eee8 edgeZlibDestroyInflateQueue
void zlib_destroy_inflate_queue(CellSpursLFQueue* queue) {
    check(cellSpursLFQueueDetachLv2EventQueue(queue) == 0, "0 == ret");
}

// @lib gow1 00264cac edgeZlibCreateInflateTask @lib gow2 0031f67c edgeZlibCreateInflateTask
u32 zlib_create_inflate_task(CellSpursTaskset* taskset, void* context_save, CellSpursLFQueue* queue) {
    check(zlib_inflate_task_context_save_size() == 1024 + 2048,
          "(1024+2048) == edgeZlibGetInflateTaskContextSaveSize()");
    static const CellSpursTaskLsPattern ls_pattern = {{0, 0, 0, 1}};   // 0x479718
    CellSpursTaskArgument arg{};
    arg.u32v[0] = u32(reinterpret_cast<uintptr_t>(queue));
    be<u32> id;
    s32 ret = cellSpursCreateTask(taskset, &id, &spu_edge_zlib_inflate, context_save, 0xc00, &ls_pattern, &arg);
    check(ret == 0, "0 == ret");
    return id;
}

// ---- queue elements (0x20 bytes, what the inflate task pops):
//   +0x00 compressed input, +0x04 output, +0x08 input size, +0x0c output size, +0x10 the work-to-do counter
//   (4-aligned) ORed with the flags (bits 0-1), +0x14 the event flag, +0x18 its bits (u16), +0x1a the bytes
//   to skip before the output (u16), +0x1c the bytes to skip after it (u16), +0x1e 0
struct InflateElement {
    bep<const void> in;        // 0x00
    bep<void> out;             // 0x04
    be<u32> in_size;           // 0x08
    be<u32> out_size;          // 0x0c
    be<u32> counter_flags;     // 0x10
    bep<CellSpursEventFlag> event_flag;   // 0x14
    be<u16> event_bits;        // 0x18
    be<u16> skip_before;       // 0x1a
    be<u16> skip_after;        // 0x1c
    be<u16> _1e;               // 0x1e
};
GOWC_SIZE(InflateElement, 0x20);

// the checks and the element both adders make (the assertion texts differ only by line)
static void make_element(InflateElement* e, const void* in, u32 in_size, void* out, u16 skip_before, u32 out_size,
                         u16 skip_after, be<u32>* counter, CellSpursEventFlag* ef, u16 bits, u32 flags) {
    const u32 total = u32(skip_before) + out_size + u32(skip_after);
    if (sys_process_is_stack(in)) {
        std::puts("EDGE ZLIB ERROR: Input compressed data is on stack (which is illegal)");
        check(!sys_process_is_stack(in), "!sys_process_is_stack((void*)pInputCompressedData)");
    }
    if (sys_process_is_stack(out)) {
        std::puts("EDGE ZLIB ERROR: Output uncompressed data is on stack (which is illegal)");
        check(!sys_process_is_stack(out), "!sys_process_is_stack(pOutputUncompPartialBuff)");
    }
    if (total < u32(skip_before) + u32(skip_after)) {
        std::printf("EDGE ZLIB ERROR: outputUncompSkipBeginSize(%d) + outputUncompSkipEndSize(%d) > expectedUncompressedSize(%d)\n",
                    s32(skip_before), s32(skip_after), total);
        check(false, "total >= skip_before + skip_after");
    }
    if (counter && u32(*counter) == 0) check(false, "(pWorkToDoCounter == 0) || ((*pWorkToDoCounter) > 0)");
    if (total < in_size)
        std::printf("Warning: Compressed data at address 0x%08X is *bigger* than master data (%d > %d).  Pointless?\n",
                    addr_of(in), in_size, total);
    check((addr_of(counter) & 3) == 0, "(((uint32_t)pWorkToDoCounter) & 0x3) == 0");
    e->in = in;
    e->out = out;
    e->in_size = in_size;
    e->out_size = out_size;
    e->counter_flags = addr_of(counter) | flags;
    e->event_flag = ef;
    e->event_bits = bits;
    e->skip_before = skip_before;
    e->skip_after = skip_after;
    e->_1e = 0;
    std::atomic_thread_fence(std::memory_order_release);   // lwsync
}

// @lib gow1 002645a0 edgeZlibTryAddInflateQueueElement @lib gow2 0031ef70 edgeZlibTryAddInflateQueueElement (partial output): false when the queue is full
bool zlib_try_add_inflate_queue_element(CellSpursLFQueue* q, const void* in, u32 in_size, void* out, u16 skip_before,
                                        u32 out_size, u16 skip_after, be<u32>* counter, CellSpursEventFlag* ef,
                                        u16 bits, u32 flags) {
    InflateElement e;
    make_element(&e, in, in_size, out, skip_before, out_size, skip_after, counter, ef, bits, flags);
    const s32 ret = _cellSpursLFQueuePushBody(q, &e, 0);
    if (ret == CELL_SPURS_TASK_ERROR_AGAIN) return false;
    check(ret == 0, "0 == ret");
    return true;
}

// @lib gow1 00264840 edgeZlibTryAddInflateQueueElement @lib gow2 0031f210 edgeZlibTryAddInflateQueueElement (whole output)
bool zlib_try_add_inflate_queue_element(CellSpursLFQueue* q, const void* in, u32 in_size, void* out, u32 out_size,
                                        be<u32>* counter, CellSpursEventFlag* ef, u16 bits, u32 flags) {
    return zlib_try_add_inflate_queue_element(q, in, in_size, out, 0, out_size, 0, counter, ef, bits, flags);
}

// @lib gow1 00264888 edgeZlibAddInflateQueueElement @lib gow2 0031f258 edgeZlibAddInflateQueueElement (partial output): waits while the queue is full
void zlib_add_inflate_queue_element(CellSpursLFQueue* q, const void* in, u32 in_size, void* out, u16 skip_before,
                                    u32 out_size, u16 skip_after, be<u32>* counter, CellSpursEventFlag* ef, u16 bits,
                                    u32 flags) {
    InflateElement e;
    make_element(&e, in, in_size, out, skip_before, out_size, skip_after, counter, ef, bits, flags);
    check(_cellSpursLFQueuePushBody(q, &e, 3) == 0, "0 == ret");
}

// @lib gow1 00264b04 edgeZlibAddInflateQueueElement @lib gow2 0031f4d4 edgeZlibAddInflateQueueElement (whole output)
void zlib_add_inflate_queue_element(CellSpursLFQueue* q, const void* in, u32 in_size, void* out, u32 out_size,
                                    be<u32>* counter, CellSpursEventFlag* ef, u16 bits, u32 flags) {
    zlib_add_inflate_queue_element(q, in, in_size, out, 0, out_size, 0, counter, ef, bits, flags);
}

// ---- the inflate task (SPU ELF 0x4a2980): waits for requests on the queue its argument names. No code in
// the port pushes requests yet (FIOS inflates on the CPU; the game decompressor's start/wait slots are not
// decompiled), so a request means that path was reached: stop rather than guess the SPU inflate (the
// element layout is InflateElement above).
static void inflate_task_main(const CellSpursTaskArgument& arg) {
    auto* queue = reinterpret_cast<CellSpursLFQueue*>(uintptr_t(u32(arg.u32v[0])));
    u8 entry[0x20];
    for (;;) {
        s32 ret = spurs_task::lfqueue_pop(queue, entry, true);
        if (ret == CELL_SPURS_TASK_ERROR_SHUTDOWN) spurs_task::exit(0);
        if (ret == 0) fatal("EDGE zlib inflate request received: the SPU inflate task is not decompiled yet");
    }
}

}  // namespace gowc::edge

namespace gowc::ps3 {
const SpuProgram spu_edge_zlib_inflate = {"edgezlib_inflate_task", 0x004a2980, edge::inflate_task_main};
}  // namespace gowc::ps3
