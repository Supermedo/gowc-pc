// SuperMedo God of War Collection PC - decompiled GOW1: the WWS job library's audit manager (PPU side).
// The SPU policy module writes "audits" (timestamped 64-bit records, optionally followed by data words)
// into one slot of a shared audit buffer per SPU; the PPU reads them back and prints them by name.
// No SPU code runs in the port, so the buffers stay empty, but the structures are kept as on the PS3.
//
// An audit record header (one u64): high word a time, low word bits 29..31 a data-word count (7: the
// count is in bits 0..15 instead and those bits carry no value), bits 16..28 the audit id, bits 0..15 a
// value.
#include <cstdarg>
#include <cstdio>
#include <cstring>

#include "sdk/spurs.h"

#include "gow1/wws/job_queue.h"

// Dinkumware stdio, not decompiled yet
extern "C" {
void* fn_0031b530(const char* name, const char* mode);                          // fopen
gowc::u32 fn_0031bb88(const void* p, gowc::u32 size, gowc::u32 n, void* f);     // fwrite
int fn_0031b150(void* f);                                                        // fclose
}

namespace gowc::wws {

// the job library's audit names, "(NopAudit):" first (the same 0xa6 strings in both games). The PS3 table
// holds string addresses (0x488848..); here it holds host pointers.
// @gow1 004d0914 @gow2 00510c84
const bep<const char> g_audit_names[0xa6] = {
    "(NopAudit):", "\012\012\012begin:, pad, eaWorkload=U32, pad32",
    "end:", "InterruptHandler_begin:",
    "InterruptHandler_end:", "InterruptHandler_real_begin:",
    "InterruptHandler_real_end:", "\012ChangeLoadToRunJob_jobBegin: jobIndex=U16 uniqueID=U64",
    "ChangeLoadToRunJob_jobEnd:\012", "JobApi_begin:",
    "JobApi_end:", "PollSpursKernel_begin:",
    "PollSpursKernel_end:", "setSpursKernelReadyCount_begin (set to 0):",
    "setSpursKernelReadyCount_end (set to 0):", "setSpursKernelReadyCount_begin (restore to old value):",
    "setSpursKernelReadyCount_end (restore to old value):", "WwsMain_waitForLoadDma_begin:",
    "WwsMain_waitForLoadDma_end:", "WwsMain_waitForStoreDma_begin:",
    "WwsMain_waitForStoreDma_end:", "WwsMain_beginLoop: loadJobState=U16",
    "JobApi_TryExecuteCmds_begin:", "JobApi_TryExecuteCmds_end:",
    "JobApi_TryExecuteCmdsDma_end:", "WwsInterrupts_begin: pad pad32 interruptDmaTagMask=U32",
    "JobApi_executeCommands:", "JobApi_loadNextJob:",
    "JobApi_bufferSets: words =dump", "JobApi_logicalToBufNums: bytes =dump",
    "JobApi_buffers: dwords=dump", "JobApi_stopLoadingJobs:",
    "CopyStoreShareBufsToRun_copyBufSetToRun: bufSet#=U16, pad32 bufSetData=U32", "CopyStoreShareBufsToRun_afterCopy: bufSet#=U08, buf#=U08, runBuf=U64, storeBuf=U64",
    "TryDumpAllStoreShareBufs_activeShareBuffer: bufSet#=U08, buf#=U08, buf=U64", "TryDumpShareBuf_writeShareBuf: pageNum=U08, numPages=U08, mmLength=U24, dmaTagId=U08, mmAdrs=U32",
    "TryChangeFreeToLoadJob_readLoadCmds: pad mmaWorkLoad=U32, jobIndex=U32, mmaLoadCmds=U32, loadCmdSize=U32", "TryChangeStoreToFreeJob_clearUsed: bufSet#=U08, buf#=U08, buf=U64",
    "TryChangeStoreToFreeJob_inactivateNonShareBuf: bufSet#=U08, buf#=U08, buf=U64", "TryChangeStoreToFreeJob_jobDone: storeJob#=U16",
    "TryExecuteLoadCmds:", "TryExecuteCmds_reserveBufSet: bufSet#=U16, pad32 page#=U08, #pages/buf=U08, reserved=U01, #bufs=U07, firstBuf#=U08",
    "TryExecuteCmds_unreserveBufSet: bufSet#=U16, pad32 page#=U08, #pages/buf=U08, reserved=U01, #bufs=U07, firstBuf#=U08", "TryExecuteCmds_useBuffer: inputRead=U01, gather=U01, outputShare=U01, shareWriteIfDiscard=U01, pad03 bufSet#=U04, logicalBuf#=U05",
    "TryExecuteCmds_foundMatch: buf#=U16, prevBuf=U64, buf(tmp)=U64", "TryExecuteCmds_takeBuf: buf#=U16, page#=U16, #pages=U16, lsaBufDword=U32",
    "TryExecuteCmds_prevJobBufShareCollide: prevJobBufSet#=U08, prevJobBuf#=U08", "TryExecuteCmds_gatherRead: pad lsListElements=U32, mmAdrs=U32, mmLength=U32, dmaTagId=U32",
    "TryExecuteCmds_read: pad lsAdrs=U32, mmAdrs=U32, mmLength=U32, dmaTagId=U32", "TryExecuteCmds_readyToRunJob: page#=U16, lsaBufDword=U32, lsaParams=U32, paramDword=U64",
    "TryExecuteCmds_cmdCantExecute:", "FreeLogicalBuffer: bufSet#=U08, buf#=U08",
    "GetBufferTag: bufSet#=U16, buf#=U32, useDmaTagId=U32", "GetBufferTag_returnBufTag: pad16 pad16 dmaTagId=U16, lsaWords=U16, lsLenWords=U16, mmAdrs=U32, mmLen=U32",
    "FreeDmaTagId: dmaTagId=U16, pad32 dmaTags=U32", "UseDmaTagId:, dmaTagId=U16, pad32 dmaTags=U32",
    "Initialize: pad mmaWorkLoad=U32, lsaLoadCmds=U32, lsaBufSets=U32 \012lsaBufs=U32, pad32 lsaLogicalToBufNums=U32", "WwsInterrupts_readLoadCommandsDone:",
    "WwsInterrupts_writeRunJobShareBufsDone:", "WwsInterrupts_writeAllStoreJobShareBufsDone:",
    "WwsInterrupts_writeStoreJobBuffersDone:", "WwsInterrupts_tryToExecuteLoadCommands:",
    "WwsInterrupts_end:", "JobApi_getBufferTag:",
    "JobApi_getBufferTags: pad lsaBuf=U32, #entries=U32", "JobApi_useDmaTagId:",
    "JobApi_freeDmaTagId: dmaTagId=U16", "JobApi_freeLogicalBuffer:",
    "JobApi_freeLogicalBuffers: pad lsaBuf=U32, #entries=U32", "JobApi_tryToExecuteLoadCommands:",
    "CopyStoreShareBufsToRun: runJob#=U08, lastStoreJob#=U08", "CopyStoreShareBufsToRun_bufSetActive: bufSet#=U16, pad32 page#=U08, #pages/buf=U08, reserved=U01, #bufs=U07, firstBuf#=U08",
    "CopyStoreShareBufsToRun_runPagesEverReserved: pad pages=dump", "CopyStoreShareBufsToRun_bufSet: bufSet#=U16, runBufSet=U32, storeBufSet=U32",
    "CopyStoreShareBufsToRun_storeBufSetCollides:", "CopyStoreShareBufsToRun_bufIndex: bufIndex(w/job#)=U16, buf=U64",
    "CopyStoreShareBufsToRun_reservedBuf: bufSet#=U16, bufSet=U32, buf#=U32", "CopyStoreShareBufsToRun_prevJobBufSet: prevJobBufsetCompatible=U16, pad32 prevJobBufSet=U32, prevJobBuffer=U64",
    "CopyStoreShareBufsToRun_copyShareStoreBufToRun:", "CopyStoreShareBufsToRun_prevJobBufUsed:",
    "TryDumpAllStoreShareBufs:", "TryDumpAllStoreShareBufs_buf: buf#(with job#)=U16, buf=U64",
    "TryDumpAllStoreShareBufs_activeBuf: bufSet#=U16, bufSet=U32, buf#=U32", "TryDumpAllStoreShareBufs_outputWriteAllShareBufsInt:",
    "TryDumpShareBuf: pad, buf=U64", "TryDumpShareBuf_clearWriteIfDiscard: pad buf=U64",
    "TryDumpShareBuf_bufDmaTagIdExists: bufDmaTagId=U16", "TryDumpShareBuf_ongoingDma:",
    "TryDumpShareBuf_inactivateBuf: pad buf=U64", "TryChangeFreeToLoadJob:",
    "TryChangeFreeToLoadJob_jobExists: loadJob#=U16, loadCmdSize=U16, jobHdrCmd=U16, mmaLoadCmds=U32", "TryChangeFreeToLoadJob_clearBufSetsAndBufs: loadJob#=U16, lsaBufSets=U24, lsaBufs=U20, lsaLog2Buf#s=U20",
    "TryChangeFreeToLoadJob_incTimeStamp: timeStamp=U16", "ChangeRunToStoreJob: storeJob#=U16",
    "ChangeRunToStoreJob_changeDone: loadJobState=U16", "ChangeRunToStoreJob_ongoingDma:",
    "TryChangeStoreToFreeJob: storeJob#=U16", "TryChangeStoreToFreeJob_buf: buf#(with job#)=U16, buf=U64",
    "TryChangeStoreToFreeJob_reservedBufNowInactive:", "TryChangeStoreToFreeJob_activeBuf: bufSet#=U16, bufSet=U32, buf#=U32",
    "TryChangeStoreToFreeJob_bufUsed:", "TryChangeStoreToFreeJob_ongoingDma:",
    "TryChangeStoreToFreeJob_ongoingDmas:", "TryFreeTagAndUsedPages: buf#=U16, buf=U64",
    "TryFreeTagAndUsedPages_tagExists: dmaTagId=U16", "TryFreeTagAndUsedPages_ongoingDma:",
    "TryFreeTagAndUsedPages_nonShareBufFreeTag:", "TryChangeStoreToFreeJob_nowFree: minActive=U16, pad32 mmaWorkload=U32",
    "TryExecuteLoadCmds_runDmaOngoing:", "TryExecuteLoadCmds_allCmdsFinished:",
    "TryExecuteLoadCmds_end:", "TryExecuteCmds: prevJob#=U08, job#=U08, pad32 lsaCmds=U32",
    "TryExecuteCmds_tryReserveBufSet: bufSet#=U16", "TryExecuteCmds_tryUnreserveBufSet: bufSetMask=U16",
    "TryExecuteCmds_continueAfterDumpShare:", "TryExecuteCmds_findInputMatch:",
    "TryExecuteCmds_getBufToTake:", "TryExecuteCmds_bufIsReserved: buf#=U16",
    "TryExecuteCmds_noPagesUsed:", "TryExecuteCmds_sharedPagesAndPrevDiscards:",
    "TryExecuteCmds_prevJobBufAllocated:", "TryExecuteCmds_takePreference: pad pad32 takePreference=U32",
    "TryExecuteCmds_bestSoFar: buf#=U16", "TryExecuteCmds_allBufsInUse:",
    "TryExecuteCmds_someSharePageCollisions:", "TryExecuteCmds_prevJobBuf: prevJobBufIndex=U16, prevJobBuf=U64",
    "TryExecuteCmds_prevJobBufShare: prevJobBufSet#=U08, prevJobBuf#=U08, pad32 bufSet=U32", "TryExecuteCmds_prevJobBufBeingDumped:",
    "TryExecuteCmds_mustContinueLater: pad lsaBuf=U32, lsaLog2Buf#=U32, buf=U64", "TryExecuteCmds_inputReadOn:",
    "TryExecuteCmds_storeShareDmaOngoing:", "TryExecuteCmds_inputGatherOn:",
    "TryExecuteCmds_finallySaveBuf: logicalBuf#=U08, buf#=U08, buf=U64", "TryExecuteCmds_setLogicalToBufNum: logicalBuf#=U08, buf#=U08, pad32 lsaLog2Buf#=U32",
    "TryExecuteCmds_clearBufSetReservedPages: bufSet#=U16", "TryExecuteCmds_requestDepDec: pad mmaDependency=U32",
    "TryExecuteCmds_runJob:", "TryExecuteCmds_startWriteShareBufInt:",
    "TryExecuteCmds_abortRunSomeCmdsNotDone:", "TryExecuteCmds_endCmd:",
    "ChangeLoadToRunJob: loadJob#=U16", "ChangeLoadToRunJob_aboutToRunJob:, pad lsaJobCodeBuf=U32, spursWorkloadId=U16, jobIndex=U16",
    "FreeLogicalBuffer_setInactive: pad buf=U64", "GetBufferTag_sharedToLaterJob: next: job#=U08, buf#(w/job#)=U08, buf=U64",
    "GetBufferTag_gotDmaTagFromLoadJob: dmaTagId=U16, loadJobBuf=U64", "GetBufferTag_gotDmaTag: dmaTagId=U16, buf=U64",
    "GetLogicalBuffer: job#=U04, logicalBufSet#=U06, logicalBuf#=U06", "GetLogicalBuffer_bufferSet: pad lsaBufSet=U32, page#=U08, #pages/buf=U08, reserved=U01, #bufs=U07, firstBuf#=U08",
    "GetLogicalBuffer_buffer: buf#=U08, page#=U08, p8Bufs=U24, pBuf=U20, pLog2Buf#s=U20, buf=U64", "GetJobFromJobList:",
    "GetJobFromJobList_noWork:", "GetJobFromJobList_2ndTryHasWork:",
    "ReturnToSpursKernel:", "DisableInterrupts:",
    "EnableInterrupts:", "GetPageMasks: page#=U08, #pages=U08",
    "IsDmaTagMaskDone: pad dmaTagMask=U32, done=U32", "SetDwordMem: pad lsaMem=U32, size=U32, data=U64",
    "SetQwordMem: pad lsaMem=U32, size=U32, data=U64", "WwsMain_noLoadJob: nextLoadJobNum=I16",
    "WwsMain_stillNoLoadJob:", "WwsMain_noLoadOrStoreJob:",
    "WwsMain_waitForStoreJobShareBufsDma:", "dmaTags: pad pad32 dmaTags=U32",
    "reservedPages:  pad reserved pages=dump", "usedPages:      pad used     pages=dump",
};

// the shared buffer's header; slot n's records start at +0x100 + n * bytes_per_slot
struct AuditBufferHeader {
    be<u32> _00;               // 0x00
    u8 _04[0xc];
    be<u32> _10;               // 0x10
    u8 _14[0xc];
    be<u32> _20;               // 0x20 group * slots_per_group (0x23b560)
    u8 _24[0xc];
    be<u32> bytes_per_slot;    // 0x30
    u8 _34[0xc];
    struct Slot {
        be<s32> status;        // +0 -1 while the SPU writes, then its record word count
        u8 _04[0xc];
    } slot[12];                // 0x40
};
GOWC_SIZE(AuditBufferHeader, 0x100);

// a block of audit ids with their names ("<prefix><name>")
struct AuditRange {
    be<u16> first, last;                  // 0x00, 0x02
    bep<const char> prefix;               // 0x04
    bep<const bep<const char>> names;     // 0x08 one per id
};
GOWC_SIZE(AuditRange, 0xc);

// what the callback gets for each record
using AuditCallback = void (*)(AuditManager* m, u32 spu, u32 id, u32 time, bool short_form, u16 value,
                               u32 words, const be<u64>* data, void* user);

struct AuditManager {
    bep<AuditBufferHeader> buffer;   // 0x000
    be<u32> bytes_per_slot;          // 0x004
    bep<ps3::CellSpurs> spurs;       // 0x008 the first registered queue's
    AuditRange range[32];            // 0x00c
    be<u32> range_count;             // 0x18c
    be<u32> slots_per_group;         // 0x190
    be<u32> groups;                  // 0x194
    be<u32> next_id;                 // 0x198 ids are handed out downwards from 0x1fff
    u8 half_pending[6];              // 0x19c a record word's high half arrived (0x23c0b8)
    u8 _1a2[2];
    be<u32> half_high[6];            // 0x1a4 that high half
    be<u32> pending_count[6];        // 0x1bc records gathered per SPU (0x23b880)
    u8 _1d4[4];
    be<u64> pending[6][64];          // 0x1d8
    bep<JobQueue> queue[16];         // 0xdd8 by workload id
};
GOWC_OFFSET(AuditManager, range_count, 0x18c);
GOWC_OFFSET(AuditManager, half_high, 0x1a4);
GOWC_OFFSET(AuditManager, pending_count, 0x1bc);
GOWC_OFFSET(AuditManager, pending, 0x1d8);
GOWC_SIZE(AuditManager, 0xe18);


namespace {
AuditBufferHeader::Slot& slot_of(AuditManager* m, u32 group, u32 slot) {
    return m->buffer->slot[slot + group * u32(m->slots_per_group)];
}
void wait_slot(const AuditBufferHeader::Slot& s) {
    while (s32(s.status) == -1) {}
}
}  // namespace

u32 audit_buffer_address(const AuditManager* m) { return u32(addr_of(m->buffer.get())); }

// @gow1 0023b3b0 @gow2 002f5d80  @gow1 0023c720 @gow2 002f70f0  @gow1 0023c358 @gow2 002f6d28  @gow1 0023c290 @gow2 002f6c60
void audit_construct(AuditManager* m) {
    m->next_id = 0x1fff;
    m->slots_per_group = 0xffffffffu;
    m->groups = 0xffffffffu;
    m->buffer = nullptr;
    m->bytes_per_slot = 0;
    m->spurs = nullptr;
    for (int i = 0; i < 6; ++i) {
        m->half_pending[i] = 0;
        m->pending_count[i] = 0;
    }
    for (auto& q : m->queue) q = nullptr;
    m->range_count = 1;
    m->range[0].names = &g_audit_names[0];
    m->range[0].first = 0;
    m->range[0].last = 0xa6;   // (one past the table, as on the PS3)
    m->range[0].prefix = "WwsJob_";   // 0x488658
}

// the buffer split into groups * slots_per_group slots (each a multiple of 128 bytes), then every slot
// waited for and emptied
// @gow1 0023b478 @gow2 002f5e48
void audit_set_buffer(AuditManager* m, AuditBufferHeader* buffer, u32 bytes, u32 slots_per_group, u32 groups) {
    m->slots_per_group = slots_per_group;
    m->groups = groups;
    if (!buffer) {
        m->buffer = nullptr;
        m->bytes_per_slot = 0;
        return;
    }
    m->buffer = buffer;
    const u32 per_slot = ((bytes - 0x100) / (groups * slots_per_group)) & ~0x7fu;
    m->bytes_per_slot = per_slot;
    buffer->bytes_per_slot = per_slot;
    buffer->_00 = 0;
    buffer->_10 = 0;
    buffer->_20 = 0;
    const u32 n = m->slots_per_group, g = m->groups;
    for (u32 i = 0; i < g; ++i) {
        for (u32 j = 0; j < n; ++j) {
            auto& s = buffer->slot[i * n + j];
            wait_slot(s);
            s.status = 0;
        }
    }
}

// construct and set_buffer in one (inlined copies)
// @gow1 0023c420 @gow2 002f6df0  @gow1 0023c5a0 @gow2 002f6f70
void audit_construct_with_buffer(AuditManager* m, AuditBufferHeader* buffer, u32 bytes, u32 slots_per_group,
                                 u32 groups) {
    audit_construct(m);
    audit_set_buffer(m, buffer, bytes, slots_per_group, groups);
}

// @gow1 0023b540 @gow2 002f5f10
void audit_set_word0(AuditManager* m, u32 v) { m->buffer->_00 = v; }
// @gow1 0023b550 @gow2 002f5f20
void audit_set_word10(AuditManager* m, u32 v) { m->buffer->_10 = v; }
// @gow1 0023b560 @gow2 002f5f30
void audit_select_group(AuditManager* m, u32 group) { m->buffer->_20 = group * u32(m->slots_per_group); }

// @gow1 0023b578 @gow2 002f5f48
void audit_clear_slot(AuditManager* m, u32 group, u32 slot) {
    auto& s = slot_of(m, group, slot);
    wait_slot(s);
    s.status = 0;
}

// @gow1 0023b5b0 @gow2 002f5f80
void audit_clear_group(AuditManager* m, u32 group) {
    for (u32 j = 0; j < u32(m->slots_per_group); ++j) audit_clear_slot(m, group, j);
}

// @gow1 0023b608 @gow2 002f5fd8
u32 audit_slot_data(AuditManager* m, u32 group, u32 slot) {
    return audit_buffer_address(m) + 0x100 + (group * u32(m->slots_per_group) + slot) * u32(m->bytes_per_slot);
}

// @gow1 0023b630 @gow2 002f6000
s32 audit_slot_status(AuditManager* m, u32 group, u32 slot) { return slot_of(m, group, slot).status; }

// @gow1 0023b658 @gow2 002f6028
void audit_wait_slot(AuditManager* m, u32 group, u32 slot) { wait_slot(slot_of(m, group, slot)); }

// @gow1 0023b688 @gow2 002f6058
void audit_wait_group(AuditManager* m, u32 group) {
    for (u32 j = 0; j < u32(m->slots_per_group); ++j) wait_slot(slot_of(m, group, j));
}

// n ids taken from the top; the first of them
// @gow1 0023b6d0 @gow2 002f60a0
u16 audit_reserve_ids(AuditManager* m, u32 n) {
    const u32 first = u32(m->next_id) - n;
    m->next_id = first;
    return u16(first);
}

// @gow1 0023b6e8 @gow2 002f60b8
void audit_add_range(AuditManager* m, u16 first, u16 count, const char* prefix, const bep<const char>* names) {
    AuditRange& r = m->range[u32(m->range_count)];
    m->range_count = u32(m->range_count) + 1;
    r.names = names;
    r.first = first;
    r.last = u16(first + count - 1);
    r.prefix = prefix;
}

// ids reserved and named in one go; the first id
// @gow1 0023c060 @gow2 002f6a30
u16 audit_add_names(AuditManager* m, u32 count, const char* prefix, const bep<const char>* names) {
    const u32 first = u32(m->next_id) - count;
    AuditRange& r = m->range[u32(m->range_count)];
    m->next_id = first;
    m->range_count = u32(m->range_count) + 1;
    r.names = names;
    r.last = u16(first + count - 1);
    r.prefix = prefix;
    r.first = u16(first);
    return u16(first);
}

// @gow1 0023b728 @gow2 002f60f8
void audit_find_name(AuditManager* m, u16 id, const char** prefix, const char** name) {
    for (u32 i = 0; i < u32(m->range_count); ++i) {
        const AuditRange& r = m->range[i];
        if (r.first <= id && id <= r.last) {
            *prefix = r.prefix.get();
            *name = r.names.get()[id - r.first].get();
            return;
        }
    }
    *prefix = nullptr;
    *name = nullptr;
}

// @gow1 0023b9e8 @gow2 002f63b8
void audit_register_queue(AuditManager* m, JobQueue* q) {
    ps3::CellSpurs* spurs = q->spurs.get();
    m->queue[u32(q->workload)] = q;
    if (!m->spurs) m->spurs = spurs;
}

namespace {
u32 record_words(u64 header, bool& short_form) {
    const u32 lo = u32(header);
    short_form = (lo >> 29) != 7;
    return short_form ? lo >> 29 : (lo & 0xffff);
}
}  // namespace

// one u64 of an SPU's audit stream gathered; when the record is complete it goes to the callback
// @gow1 0023b880 @gow2 002f6250
void audit_receive(AuditManager* m, u64 word, u32 spu, AuditCallback callback, void* user) {
    be<u64>* rec = m->pending[spu];
    rec[u32(m->pending_count[spu])] = word;
    const u32 have = u32(m->pending_count[spu]) + 1;
    m->pending_count[spu] = have;
    bool short_form;
    const u32 words = record_words(rec[0], short_form);
    if (words + 1 != have) return;
    const u64 h = rec[0];
    const u32 id = (u32(h) >> 16) & 0x1fff;
    if (id != 0) callback(m, spu, id, u32(h >> 32), short_form, u16(h), u16(words), &rec[1], user);
    m->pending_count[spu] = 0;
}

// the same with the stream arriving in 32-bit halves (high half first)
// @gow1 0023c0b8 @gow2 002f6a88
void audit_receive_half(AuditManager* m, u32 half, u32 spu, AuditCallback callback, void* user) {
    if (!m->half_pending[spu]) {
        m->half_pending[spu] = 1;
        m->half_high[spu] = half;
        return;
    }
    be<u64>* rec = m->pending[spu];
    rec[u32(m->pending_count[spu])] = u64(u32(m->half_high[spu])) << 32 | half;
    const u32 have = u32(m->pending_count[spu]) + 1;
    m->pending_count[spu] = have;
    bool short_form;
    const u32 words = record_words(rec[0], short_form);
    if (words + 1 == have) {
        const u64 h = rec[0];
        const u32 id = (u32(h) >> 16) & 0x1fff;
        if (id != 0) callback(m, spu, id, u32(h >> 32), short_form, u16(h), u16(words), &rec[1], user);
        m->pending_count[spu] = 0;
    }
    m->half_pending[spu] = 0;
}

namespace {
// the header of an audit dump file: then the whole shared buffer follows
struct AuditDumpHeader {
    be<u32> slots_per_group;   // 0x00
    be<u32> version;           // 0x04 1
    be<u32> spu_threads[6];    // 0x08 from CellSpursInfo
    char workload_name[16][16];   // 0x20 each queue's name by workload id ("NO WORKLOAD")
};
static_assert(sizeof(AuditDumpHeader) == 0x120);
}  // namespace

// every slot waited for, then the header and the audit buffer written to a file
// @gow1 0023be78 @gow2 002f6848
void audit_dump(AuditManager* m, ps3::CellSpurs* spurs, const char* path) {
    const u32 n = m->slots_per_group;
    for (u32 g = 0; g < u32(m->groups); ++g)
        for (u32 j = 0; j < n; ++j) wait_slot(m->buffer->slot[g * n + j]);
    AuditDumpHeader h;
    h.slots_per_group = m->slots_per_group;
    h.version = 1;
    ps3::CellSpursInfo info;
    ps3::cellSpursGetInfo(spurs, &info);
    for (int i = 0; i < 6; ++i) h.spu_threads[i] = info.spuThreads[i];
    for (int i = 0; i < 16; ++i) {
        const JobQueue* q = m->queue[i].get();
        std::strncpy(h.workload_name[i], q ? q->name : "NO WORKLOAD", 16);   // @lib strncpy 0x324134
    }
    const u32 bytes = u32(m->slots_per_group) * u32(m->groups) * u32(m->bytes_per_slot) + 0x100;
    void* f = fn_0031b530(path, "wb");
    fn_0031bb88(&h, sizeof h, 1, f);
    fn_0031bb88(m->buffer.get(), bytes, 1, f);
    fn_0031b150(f);
}

// up to `max` records of one slot sent to the callback (print == 1: with notes)
// @gow1 0023ba18 @gow2 002f63e8
void audit_print_slot(AuditManager* m, u32 group, u32 slot, u32 max, AuditCallback callback, u32 print,
                      void* user) {
    const u32 index = slot + group * u32(m->slots_per_group);
    const auto& s = m->buffer->slot[index];
    wait_slot(s);
    const u32 bytes = m->bytes_per_slot;
    u32 left = u32(s32(s.status));
    if (max == 0) return;
    if (left == 0) {
        if (print == 1) wws_printf("No audits to print for SPU%d\n", slot);   // 0x488660
        return;
    }
    u32 p = audit_buffer_address(m) + 0x100 + index * bytes;
    if (print == 1)
        wws_printf("Printing Audits buffer for SPU%d (baseTime=0x%08X):\n", slot, u32(*ptr<be<u32>>(p)));
    const u32 end = p + (bytes & ~7u);
    if (p < end) {
        for (u32 n = 1;; ++n) {
            const u64 h = *ptr<be<u64>>(p);
            bool short_form;
            const u32 words = record_words(h, short_form);
            const u32 id = (u32(h) >> 16) & 0x1fff;
            if (p + words * 8 + 8 > end) {
                if (print == 1) wws_printf("***NOTE: SPU%d Audit buffer overflowed.  Data lost.\n", slot);
                break;
            }
            const u32 data = p + 8;
            p = data + words * 8;
            if (id != 0)
                callback(m, slot, id, u32(h >> 32), short_form, u16(h), u16(words), ptr<be<u64>>(data), user);
            if (max == n) return;
            left = left - words - 1;
            if (end <= p || left == 0) break;
        }
    }
    if (end == p && print == 1)
        wws_printf("***NOTE: SPU%d Audit buffer filled.  Data may have been lost.\n", slot);   // 0x4886f0
}

// @gow1 0023bc58 @gow2 002f6628
void audit_process(AuditManager* m, u32 group, AuditCallback callback, u32 print, void* user) {
    if (print == 1) wws_printf("Processing audit buffer (0x%X)\n", audit_buffer_address(m));   // 0x488730
    for (u32 slot = 0; slot < u32(m->slots_per_group); ++slot)
        audit_print_slot(m, group, slot, 0xffffffffu, callback, print, user);
}

// ---- TextLine output

// @gow1 0023bd40 @gow2 002f6710
void line_print(TextLine* l) {
    if (u32(addr_of(l->cursor.get()) - addr_of(l)) < 0x100) {
        *l->cursor.get() = '\n';
        l->cursor = l->cursor.get() + 1;
    }
    if (u32(addr_of(l->cursor.get()) - addr_of(l)) < 0x100) {
        *l->cursor.get() = 0;
        l->cursor = l->cursor.get() + 1;
    }
    wws_printf(l->text);
}

// @gow1 0023bdd0 @gow2 002f67a0
void print_text(const char* s) { wws_printf(s); }

// formatted text appended at the cursor (vsnprintf 0x31f194; the cursor moves by its result)
// @gow1 0023bdf8 @gow2 002f67c8
u32 line_printf(TextLine* l, const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    const u32 room = 0x100 - u32(addr_of(l->cursor.get()) - addr_of(l));
    const int n = std::vsnprintf(l->cursor.get(), room, fmt, args);
    va_end(args);
    l->cursor = l->cursor.get() + n;
    return u32(n);
}

// ---- the default audit printer

namespace {
// sld / srd take 7 bits of the count (64 and up give 0); slw takes 6 (32 and up give 0)
u64 sld(u64 v, s32 n) { const u32 k = u32(n) & 0x7f; return k >= 64 ? 0 : v << k; }
u64 srd(u64 v, s32 n) { const u32 k = u32(n) & 0x7f; return k >= 64 ? 0 : v >> k; }
u32 slw(u32 v, s32 n) { const u32 k = u32(n) & 0x3f; return k >= 32 ? 0 : v << k; }
u32 hi(u64 v) { return u32(v >> 32); }
u32 lo(u64 v) { return u32(v); }
bool is_separator(char c) { return c == '\t' || c == ' ' || c == ','; }
// a bit count written as two decimal digits (no check that the second one is a digit)
s32 two_digits(const char* p) { return s32(s8(p[0])) * 10 + s32(s8(p[1])) - 0x210; }
u32 used(const TextLine& l) { return u32(addr_of(l.cursor.get()) - addr_of(&l)); }
}  // namespace

// The default audit callback: one line per record. A named audit prints "SPU<n>: <time> <prefix><label>"
// and then the fields its name describes; the name is "[\n...]<label>:<fields>" with fields separated by
// tabs, spaces or commas (copied to the line):
//   <name>=U<nn>   nn bits as unsigned hex        <name>=I<nn>   nn bits as sign and magnitude
//   <name>=F32     32 bits as a float             <name>=dump    every remaining data word, 4 per line
//   pad<nn>        nn bits skipped (pad without digits: the rest of the word)
//   \n             the line printed, the next one indented to column 56
// Bits are taken from the top of the record's 16-bit value (short records), then of each data word.
// An unknown id prints the raw words. 1 for a named audit, 0 otherwise. Nothing in GOW1 installs it.
// (A field without '=' makes the PS3 copy a huge length; the port does the same.)
// @gow1 0023c7e8 @gow2 002f71b8
s32 audit_default_print(AuditManager* m, u32 spu, u32 id, u32 time, bool short_form, u16 value, u32 words,
                        const be<u64>* data, void* user) {
    (void)user;
    static TextLine line;   // (on the PS3 stack; static keeps the bep<> cursor below 4 GB)
    line.cursor = line.text;
    const u32 key = id & 0xffff;

    const char* prefix = nullptr;
    const char* name = nullptr;
    for (u32 i = 0; i < u32(m->range_count); ++i) {
        const AuditRange& r = m->range[i];
        if (key >= u32(r.first) && key <= u32(r.last)) {
            prefix = r.prefix.get();
            name = r.names.get()[key - u32(r.first)].get();
            break;
        }
    }

    if (!prefix) {
        const u32 n = line_printf(&line, "SPU%d: %08X UNKNOWN AUDIT (Id = 0x%03x)", spu, time, key);
        line_spaces(&line, 0x38 - n);
        if (short_form) line_printf(&line, "0x%04X ", u32(value));
        for (u32 i = 0; i < (words & 0xffff); ++i) {
            const u64 w = data[i];
            if (used(line) + 0x14 > 0x8b) {   // the line is full: go on under column 56
                line_print(&line);
                line.cursor = line.text;
                line_spaces(&line, 0x38);
                if (short_form) line_printf(&line, "       ");
            }
            line_printf(&line, "0x%08X_%08X ", hi(w), lo(w));
        }
        line_print(&line);
        return 0;
    }

    const u32 len = u32(std::strlen(name));
    char field[0x51];   // labels and the formats built for the fields
    field[0] = 0;       // (from "" at 0x479558)
    std::memset(field + 1, 0, 0x50);

    // leading newlines: an empty line each
    u32 pos = 0;
    while (name[pos] == '\n') {
        ++pos;
        line_print(&line);
        line.cursor = line.text;
    }
    // the label up to ':' padded so that prefix + label fill 41 columns
    s32 colon = -1;
    for (u32 k = pos; name[k] != 0; ++k) {
        if (name[k] == ':') {
            colon = s32(k);
            break;
        }
    }
    if (colon >= 0) {
        const u32 n = u32(colon) + 1 - pos;
        std::strncpy(field, name + pos, n);
        const s32 pad = 0x29 - s32(n) - s32(std::strlen(prefix));
        if (pad > 0) {
            std::memset(field + n, ' ', u32(pad));
            field[n + u32(pad)] = 0;
        }
        pos = u32(colon) + 1;
        while (is_separator(name[pos])) ++pos;
    }
    line_printf(&line, "SPU%d: %08X %s%s", spu, time, prefix, field);

    u64 bits;                       // what is left of the current word, from the top
    s32 left;                       // its bit count
    u32 remaining = words;          // data words still to come (for dump)
    const be<u64>* next = data;
    if (short_form) {
        bits = u64(value) << 48;
        remaining = words + 1;
        left = 16;
    } else {
        bits = *next++;
        left = 0x40;
    }

    while (pos < len) {
        const char* p = name + pos;
        if (p[0] == '\n') {
            line_print(&line);
            line.cursor = line.text;
            line_spaces(&line, 0x38);
            ++pos;
        } else if (p[0] == 'p' && p[1] == 'a' && p[2] == 'd') {
            pos += 3;
            if (u8(name[pos] - '0') <= 6) {
                const s32 n = two_digits(name + pos);
                pos += 2;
                left -= n;
                bits = sld(bits, n);
            } else {
                left = 0;
            }
            while (is_separator(name[pos])) ++pos;
        } else {
            // "<name>=" printed ("_=" prints "_")
            s32 eq = -1;
            for (u32 k = pos;; ++k) {
                if (name[k] == '=') {
                    eq = s32(k);
                    break;
                }
                if (name[k] == 0) break;
            }
            const u32 n = u32(eq - s32(pos) + 1);
            std::strncpy(field, p, n);
            if (n == 2 && p[0] == '_')
                field[1] = 0;
            else
                field[n] = 0;
            line_printf(&line, field);
            pos += n;

            const char* t = name + pos;
            if (t[0] == 'U') {
                const s32 nbits = two_digits(t + 1);
                const u64 v = srd(bits, 64 - nbits);
                if (nbits > 32) {
                    std::snprintf(field, 0x51, "%%08X_%%%02dX", (nbits - 29) >> 2);   // @lib snprintf 0x324770
                    line_printf(&line, field, hi(v), lo(v));
                } else {
                    std::snprintf(field, 0x51, "%%%02dX", (nbits + 3) >> 2);
                    line_printf(&line, field, lo(v));
                }
                pos += 3;
                left -= nbits;
                bits = sld(bits, nbits);
            } else if (t[0] == 'I') {
                const s32 nbits = two_digits(t + 1);
                u64 v = srd(bits, 64 - nbits);
                int sign = '+';
                // (the sign bit is made with a 32-bit shift: fields over 32 bits are never negative)
                if (u64(s64(s32(slw(1, nbits - 1)))) & v) {
                    sign = '-';
                    v = (0 - v) & u64(s64(s32(slw(1, nbits) - 1)));
                }
                if (nbits > 32) {
                    std::snprintf(field, 0x51, "%%c%%08X_%%%02dX", (nbits - 29) >> 2);
                    line_printf(&line, field, sign, hi(v), lo(v));
                } else {
                    std::snprintf(field, 0x51, "%%c%%%02dX", (nbits + 3) >> 2);
                    line_printf(&line, field, sign, lo(v));
                }
                pos += 3;
                left -= nbits;
                bits = sld(bits, nbits);
            } else if (t[0] == 'F' && t[1] == '3' && t[2] == '2') {
                const u32 raw = hi(bits);
                float f;
                std::memcpy(&f, &raw, 4);
                line_printf(&line, "%13.6e", double(f));
                pos += 3;
                bits <<= 32;
                left -= 32;
            } else if (t[0] == 'd' && t[1] == 'u' && t[2] == 'm' && t[3] == 'p') {
                // continuation lines start with the label's width in spaces and the byte offset
                u32 indent = 0;
                if (n > 3) {
                    indent = n - 4;
                    std::memset(field, ' ', indent);
                }
                field[indent] = 0;
                for (u32 j = 0;; ++j) {
                    const u32 col = j & 3;
                    if (col == 0) {
                        if (j != 0) {
                            line_spaces(&line, 0x38);
                            line_printf(&line, "%s%03X:", field, j * 8);
                        }
                        line_printf(&line, "%08X_%08X", hi(bits), lo(bits));
                    } else if (col == 2) {
                        line_printf(&line, "  %08X_%08X", hi(bits), lo(bits));
                    } else {
                        line_printf(&line, "_%08X_%08X", hi(bits), lo(bits));
                        if (col == 3 && u16(remaining) > 1) {
                            line_print(&line);
                            line.cursor = line.text;
                        }
                    }
                    if (u16(remaining) == 1) break;
                    bits = *next++;
                    --remaining;
                }
                pos += 4;
                left = 0;
            }
        }

        // the separators after a field go to the line as they are
        u32 end = pos;
        while (is_separator(name[end])) ++end;
        if (end != pos) {
            std::strncpy(field, name + pos, end - pos);
            field[end - pos] = 0;
            line_printf(&line, field);
            pos = end;
        }
        if (left == 0) {   // the word is used up: the next one
            bits = *next++;
            --remaining;
            left = 0x40;
        }
    }
    line_print(&line);
    return 1;
}

}  // namespace gowc::wws
