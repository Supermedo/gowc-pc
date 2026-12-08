// SuperMedo God of War Collection PC - decompiled GOW1: the WWS job library's SPURS exception event handler.
// queue_add_workload (0x237d10) installs it on the "Wws_Job" workload. When an SPU running the policy module
// faults it prints the faulting thread's code around $NPC, a few local-store landmarks (the policy module's
// entry, the job area at 0x4000 with the job binary's name), the cause, the SPURS instance and the job array
// that was active. In the port no SPU code runs on an SPU, so SPURS never raises it.
#include "gow1/wws/job_queue.h"

#include "sdk/ps3_api.h"
#include "sdk/spurs.h"

namespace gowc::wws {

namespace {
const char* const kRule = "--------------------------------------------------------\n";   // 0x48bcd0

// two 8-byte reads of the local store; the four words, or false when a read failed
bool read_ls_qword(u32 thread, u32 lsa, be<u64> (&q)[2]) {
    if (sys_spu_thread_read_ls(thread, lsa, &q[0], 8) != 0) return false;
    return sys_spu_thread_read_ls(thread, lsa + 8, &q[1], 8) == 0;
}

u32 hi(u64 v) { return u32(v >> 32); }
u32 lo(u64 v) { return u32(v); }

// the SYS_SPU_EXCEPTION_* names, and what the option word means for each
void print_cause(u32 cause, u64 option) {
    switch (cause) {
    case 0x0: wws_printf("SYS_SPU_EXCEPTION_NO_VALUE:\n"); break;
    case 0x1: wws_printf("SYS_SPU_EXCEPTION_DMA_ALIGNMENT:\n"); break;
    case 0x2: wws_printf("SYS_SPU_EXCEPTION_DMA_COMMAND:\n"); break;
    case 0x4: wws_printf("SYS_SPU_EXCEPTION_SPU_ERROR:\n"); break;
    case 0x8: wws_printf("SYS_SPU_EXCEPTION_MFC_FIR:\n"); break;
    case 0x10:
        wws_printf("SYS_SPU_EXCEPTION_MFC_SEGMENT:\n");
        wws_printf("MFC_DAR ?= 0x%016llX\n", option);
        break;
    case 0x20:
        wws_printf("SYS_SPU_EXCEPTION_MFC_STORAGE:\n");
        wws_printf("MFC_DAR ?= 0x%016llX\n", option);
        break;
    case 0x100: wws_printf("SYS_SPU_EXCEPTION_STOP_CALL:\n"); break;
    case 0x200: wws_printf("SYS_SPU_EXCEPTION_STOP_BREAK:\n"); break;
    case 0x400: wws_printf("SYS_SPU_EXCEPTION_HALT:\n"); break;
    case 0x800:
        wws_printf("SYS_SPU_EXCEPTION_UNKNOWN_SIGNAL:\n");
        wws_printf("SPU_Status ?= 0x%08X_%08X\n", hi(option), lo(option));
        break;
    default: wws_printf("unknown cause(%d), option=0%16llX\n", cause, option); break;
    }
}
}  // namespace

// (the PS3 code reads its third argument, the workload id in the SDK's handler type, as the queue it was
// registered with; the fourth is never read)
// @gow1 0023f220 @gow2 002f9bf0
void exception_handler(ps3::CellSpurs* spurs, const ps3::CellSpursExceptionInfo* info, u32 id, void* arg) {
    (void)arg;
    const auto* q = ptr<const JobQueue>(id);
    wws_printf(kRule);

    // the code around $NPC, one word per line
    const u32 thread = info->spu_thread;
    const u32 npc_word = info->spu_npc;
    const u32 npc = npc_word & ~1u;
    if (npc_word & 1)
        wws_printf("$NPC = 0x%X [Interrupts Enabled]\n", npc);
    else
        wws_printf("$NPC = 0x%X\n", npc);
    be<u64> code;
    for (u32 a = npc - 0x10; a < npc + 0x10; a += 4) {
        if (sys_spu_thread_read_ls(thread, a & ~7u, &code, 8) != 0) break;
        const u32 word = (a & 7) ? lo(code) : hi(code);
        if (a == npc)
            wws_printf("\t0x%05X\t0x%08x <-- $NPC\n", npc, word);
        else
            wws_printf("\t0x%05X\t0x%08x\n", a, word);
    }

    // local-store landmarks: the policy module's start, its data, the job area (a job binary's header)
    wws_printf(kRule);
    be<u64> q16[2];
    if (read_ls_qword(thread, 0x0, q16))
        wws_printf("LS[0x00000] = 0x%08X_%08X_%08X_%08X\n", hi(q16[0]), lo(q16[0]), hi(q16[1]), lo(q16[1]));
    if (read_ls_qword(thread, 0x280, q16))
        wws_printf("LS[0x00280] = 0x%08X_%08X_%08X_%08X\n", hi(q16[0]), lo(q16[0]), hi(q16[1]), lo(q16[1]));
    if (read_ls_qword(thread, 0xa00, q16))
        wws_printf("LS[0x00A00] = 0x%08X_%08X_%08X_%08X\n", hi(q16[0]), lo(q16[0]), hi(q16[1]), lo(q16[1]));
    if (read_ls_qword(thread, 0x4000, q16)) {
        const be<u32> h[4] = {hi(q16[0]), lo(q16[0]), hi(q16[1]), lo(q16[1])};
        if (!is_module_guid(h)) {
            wws_printf("LS[0x04000] = 0x%08X_%08X_%08X_%08X\n", u32(h[0]), u32(h[1]), u32(h[2]), u32(h[3]));
        } else {
            char name[0x20];
            if (binary_name_for_id(header_id(h), name, 0x20))
                wws_printf("LS[0x04000] = 0x%08X_%08X_%08X_%08X\t\"%s\"\n", u32(h[0]), u32(h[1]), u32(h[2]),
                           u32(h[3]), name);
            else
                wws_printf("LS[0x04000] = 0x%08X_%08X_%08X_%08X\t(unknown module)\n", u32(h[0]), u32(h[1]),
                           u32(h[2]), u32(h[3]));
        }
    }
    if (read_ls_qword(thread, 0x3e000, q16))
        wws_printf("LS[0x3E000] = 0x%08X_%08X_%08X_%08X\n", hi(q16[0]), lo(q16[0]), hi(q16[1]), lo(q16[1]));
    wws_printf(kRule);

    print_cause(info->cause, info->option);
    wws_printf(kRule);

    // the SPURS instance (on failure the PS3 goes on with whatever the stack held; the port's is zeroed)
    ps3::CellSpursInfo si{};
    if (ps3::cellSpursGetInfo(spurs, &si) != 0) {
        wws_printf("cellSpursGetInfoFailed\n");
    } else {
        wws_printf("spursInfo.nspus                                = %d\n", s32(si.nSpus));
        wws_printf("spursInfo.spuThreadGroupPriority               = %d\n", s32(si.spuThreadGroupPriority));
        wws_printf("spursInfo.ppuThreadPriority                    = %d\n", s32(si.ppuThreadPriority));
        wws_printf("spursInfo.exitIfNoWork                         = %d\n", u32(si.exitIfNoWork));
        wws_printf("spursInfo.traceBuffer                          = 0x%08X\n", u32(si.traceBuffer));
        wws_printf("spursInfo.traceBufferSize                      = 0x%llX\n", u64(si.traceBufferSize));
        wws_printf("spursInfo.traceMode                            = %d\n", u32(si.traceMode));
        wws_printf("spursInfo.spuThreadGroup                       = 0x%08X\n", u32(si.spuThreadGroup));
        for (s32 i = 0; i < s32(si.nSpus); ++i)
            wws_printf("spursInfo.spuThreads[%d]                        = 0x%08X\n", i, u32(si.spuThreads[i]));
        // (the low words of the two 64-bit thread ids)
        wws_printf("spursInfo.spursHandelerThread0                 = 0x%08X\n", lo(si.spursHandlerThread0));
        wws_printf("spursInfo.spursHandelerThread1                 = 0x%08X\n", lo(si.spursHandlerThread1));
    }
    wws_printf(kRule);

    // the active job array: its lock counters, per-SPU slots and the job headers up to the first empty one
    const SharedBlock* shared = q->shared.get();
    const u32 array = shared->state;   // the active array id
    const ListLock* lock = &shared->lock[array];
    const u32 headers = shared->list_buffer[array];
    wws_printf("JobArrayContainer.m_name                           = \"%s\"\n", q->name);
    wws_printf("JobArray[%d].m_numJobsTaken                         = %d\n", array, u32(lock->tail));
    wws_printf("JobArray[%d].m_numJobsInArrayHint                   = %d\n", array, u32(lock->head));
    for (s32 i = 0; i < s32(si.nSpus); ++i)
        wws_printf("JobArray[%d].m_minActive[%d]                         = %d\n", array, i, u32(lock->owner[i]));
    wws_printf("JobArray[%d].m_jobHeaderArrayEa                     = 0x%08X\n", array, headers);
    for (u32 j = 0; j < 0x1000; ++j) {
        const u64 w = *ptr<const be<u64>>(headers + j * 8);
        if (w == 0) break;
        wws_printf("JobArray[%d].m_jobHeader[%d]                         = 0x%08X_%08X\n", array, j, hi(w), lo(w));
    }
    wws_printf(kRule);
}

}  // namespace gowc::wws
