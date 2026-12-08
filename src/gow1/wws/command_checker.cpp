// SuperMedo God of War Collection PC - decompiled GOW1: the WWS job library's command-list checker
// (Sony's job/src/common/jobapi/commandlistchecker.cpp). The PPU disassembler of a job array (0x2378d0)
// hands every 64-bit job-array word to command_disassemble; a "job exists" word points at the job's load
// command list, which command_list_check walks. With flag bit 0 everything is printed; the asserts run
// either way. Only debug code reaches it (nothing in GOW1 calls the disassemblers).
//
// A job-array word (one u64):
//   bits 60..63 enableBreakpoint, bits 48..59 loadCommandsSize (bytes), bits 32..47 the command,
//   bits 0..31  mmaLoadCommands (the load command list's address) or the command's operand.
#include "gow1/wws/job_queue.h"
#include "gow1/wws/command_checker.h"

#include "sdk/ps3_api.h"

namespace gowc::wws {

namespace {
constexpr const char* kCheckerFile = "../../../../job/src/common/jobapi/commandlistchecker.cpp";   // 0x48a9a8

[[noreturn]] void checker_assert(int line, const char* expr) {
    wws_printf("Assertion failed at %s(%d): %s\n", kCheckerFile, line, expr);   // 0x48a988
    __builtin_trap();
}

// the job-array commands (the word's bits 32..47)
enum JobCommand : u32 {
    kNoJobYet = 0,
    kJobExists = 1,
    kGeneralBarrier = 2,
    kNopJob = 3,
    kSetNextActiveArray = 4,
};

u32 header_breakpoint(u64 w) { return u32(w >> 60); }
u32 header_load_size(u64 w) { return u32(w >> 48) & 0xfff; }
u32 header_operand(u64 w) { return u32(w); }

// the dependency counter a general barrier waits on (in main memory, written by SPUs)
struct DependencyCounter {
    be<u16> counter;     // 0x00 m_counter
    u8 workload_id;      // 0x02 m_workloadId
    u8 ready_count;      // 0x03 m_readyCount
};

// an SPU may DMA from the address: the page is readable by SPU threads
bool spu_readable(u32 addr) {
    sys_page_attr_t attr;
    if (sys_memory_get_page_attribute(addr, &attr) != 0) return false;
    if ((u64(attr.access_right) & 2) == 0) return false;   // SYS_MEMORY_ACCESS_RIGHT_SPU_THR
    const u64 a = attr.attribute;
    return (a & 0x80000) != 0 || (a & 0x40000) != 0;         // PROT_READ_ONLY or PROT_READ_WRITE
}

// the counter's fields as an SPU would see them now
void print_counter(u32 addr) {
    const char* const kValue = "\t\t%s =\t0x%X\n";   // 0x48b488
    const auto* d = ptr<const DependencyCounter>(addr);
    wws_printf("\t\t%s\n", "{");
    wws_printf("\t\t%s\n", "\tAt time of disassembly:");
    wws_printf(kValue, "\tmmDependencyAddress->m_counter", u32(d->counter));
    wws_printf(kValue, "\tmmDependencyAddress->m_workloadId", u32(d->workload_id));
    wws_printf(kValue, "\tmmDependencyAddress->m_readyCount", u32(d->ready_count));
    wws_printf("\t\t%s\n", "}");
}

void print_dependency(u32 addr) {
    wws_printf("\t\t%s =\t0x%X\n", "mmDependencyAddress", addr);
    const bool valid = spu_readable(addr) && spu_readable(addr + 3);
    if (!valid) checker_assert(0x7b, "validSpuRead");
    print_counter(addr);
}

// an SPU may DMA to the address: the page is read/write for SPU threads
bool spu_writable(u32 addr) {
    sys_page_attr_t attr;
    if (sys_memory_get_page_attribute(addr, &attr) != 0) return false;
    if ((u64(attr.access_right) & 2) == 0) return false;   // SYS_MEMORY_ACCESS_RIGHT_SPU_THR
    return (u64(attr.attribute) & 0x40000) != 0;            // PROT_READ_WRITE
}

// command_list_check's options (the flags argument)
enum CheckOptions : u32 {
    kPrint = 1,           // disassemble every command
    kWarnings = 2,        // print warnings
    kHints = 4,           // print optimisation hints
    kErrorCheckJob = 8,   // the list belongs to a job (it must end in RunJob, not AddEndCommand)
};

// the load commands (a command's bits 41..43)
enum LoadCommandKind : u32 {
    kNop = 0,
    kReserveBufferSet = 1,
    kUseBuffer = 2,
    kUnreserveBufferSets = 3,
    kRequestDependencyDecrement = 4,
    kRunJob = 5,
    kEndCommand = 6,
};

constexpr u32 kMaxBufferSetsPerJob = 16;   // WWSJOB_MAX_NUM_BUFFER_SETS_PER_JOB
constexpr u32 kMaxBuffersPerJob = 32;      // WWSJOB_MAX_NUM_BUFFERS_PER_JOB

// fields every buffer command has: the logical buffer set (bits 37..40) and buffer (bits 32..36)
u32 cmd_kind(u64 w) { return u32(w >> 41) & 7; }
u32 cmd_buffer_set(u64 w) { return u32(w >> 37) & 0xf; }
u32 cmd_buffer(u64 w) { return u32(w >> 32) & 0x1f; }

// ReserveBufferSet: numBuffers bits 8..14, firstPageNum byte 4 (bits 24..31), numPagesPerBuffer byte 5
// (bits 16..23); a page is 1 KB of local store
u32 set_num_buffers(u64 w) { return u32(w >> 8) & 0x7f; }
u32 set_first_page(u64 w) { return u32(w >> 24) & 0xff; }
u32 set_pages_per_buffer(u64 w) { return u32(w >> 16) & 0xff; }
u32 set_end_page(u64 w) { return set_first_page(w) + set_num_buffers(w) * set_pages_per_buffer(w); }
u32 pages_to_bytes(u32 pages) { return pages << 10; }

// UseBuffer: numPadQwordsBelowListElements bits 0..2, mmAddressInQwords bits 4..31, flags at 44..48,
// mmLengthInQwords bits 50..63
struct UseBuffer {
    u32 pad_qwords;                      // numPadQwordsBelowListElements
    u32 address_qwords;                  // mmAddressInQwords
    u32 length_qwords;                   // mmLengthInQwords
    u32 set, buffer;
    bool shareable_write_if_discarded;   // bit 44
    bool shareable;                      // bit 45 (cached; "shareable to next job")
    bool gather;                         // bit 46 inputGather (filled by a DMA list)
    bool read;                           // bit 47 inputRead
    bool continue_after_discard_write;   // bit 48
};

UseBuffer decode_use_buffer(u64 w) {
    UseBuffer b;
    b.pad_qwords = u32(w) & 7;
    b.address_qwords = u32(w >> 4) & 0xfffffff;
    b.length_qwords = u32(w >> 50) & 0x3fff;
    b.set = cmd_buffer_set(w);
    b.buffer = cmd_buffer(w);
    b.shareable_write_if_discarded = (w >> 44) & 1;
    b.shareable = (w >> 45) & 1;
    b.gather = (w >> 46) & 1;
    b.read = (w >> 47) & 1;
    b.continue_after_discard_write = (w >> 48) & 1;
    return b;
}

// the header of an SPU job module (the code buffer RunJob starts)
struct ModuleHeader {
    be<u32> guid[4];          // 0x00 four `ila` instructions carrying the 64-bit id
    be<u32> entry_offset;     // 0x10 m_entryOffset
    be<u32> bss_offset;       // 0x14 m_bssOffset
    be<u32> bss_size;         // 0x18 m_bssSize
    be<u32> data_size;        // 0x1c ".data" bytes
    be<u32> code_marker;      // 0x20 m_codeMarker (kSpuModuleMarker 0xc0dec0de)
    be<u32> ctor_dtor_bytes;  // 0x24 4 bytes per global constructor / destructor
    be<u32> upload_addr;      // 0x28 m_uploadAddr (0: relocatable)
};
GOWC_OFFSET(ModuleHeader, code_marker, 0x20);
GOWC_OFFSET(ModuleHeader, upload_addr, 0x28);

// with kPrint: the name of the job binary a buffer holds, when it starts with a module id
void print_code_name(u32 addr) {
    const auto* h = ptr<const be<u32>>(addr);
    if (!is_module_guid(h)) return;
    const u64 id = header_id(h);
    char name[0x20];
    if (binary_name_for_id(id, name, 0x20))
        wws_printf("\t\t\t\tSPU Code: \"%s\"\n", name);
    else
        wws_printf("\t\t\t\tSPU Code: Name not found (guid = 0x%08X_%08X)\n", u32(id >> 32), u32(id));
}
}  // namespace

// The load command list of one job (or a list of commands only) checked: buffer sets do not overlap and
// fit the job area, every used buffer lies in a reserved set and is DMA-able, DMA lists are well formed,
// RunJob points at a valid module. Everything is printed with kPrint; asserts trap.
// @gow1 0023d510 @gow2 002f7ee0
void command_list_check(u32 ea, u32 words, u32 flags, s32 max_contention) {
    const bool print = (flags & kPrint) != 0;
    const bool warnings = (flags & kWarnings) != 0;
    const bool hints = (flags & kHints) != 0;
    const bool job = (flags & kErrorCheckJob) != 0;

    const bool readable = spu_readable(ea) && spu_readable(ea + words * 8 - 1);
    if (!readable) checker_assert(0xc7, "validSpuReadLoadCommands");

    u32 buffers_used[kMaxBufferSetsPerJob] = {};   // numBuffersUsedInBufferSet
    u64 buffer_sets[kMaxBufferSetsPerJob];         // the ReserveBufferSet commands seen
    u64 use_buffers[kMaxBuffersPerJob];            // the UseBuffer commands seen
    if (print) wws_printf("    Command list (ea = 0x%08X):\n", ea);
    if (job && words > 0x20) checker_assert(0xe1, "numU64s <= ((MAX_LOAD_COMMANDS_SIZE)/sizeof(U64))");

    u32 num_sets = 0;          // numBufferSetsInJob
    u32 num_buffers = 0;       // numBuffersInJob (UseBuffer commands)
    u32 num_reserved = 0;      // numBuffersReservedInJob
    u32 reserved_sets = 0;     // reservedBufferSets (mask)
    u32 unreserved_sets = 0;   // unreservedBufferSets (mask)
    u32 num_decrements = 0;    // numDependencyDecrementsRequested
    bool commands = true;      // false after RunJob: the rest are the job's parameters

    for (u32 i = 0; i < words; ++i) {
        const auto* cmd = ptr<const be<u64>>(ea + i * 8);
        if (!commands) {
            if (print) wws_printf("\t\t%s = 0x%016llX\n", "Params", u64(*cmd));
            continue;
        }
        const u64 w = *cmd;
        const u32 kind = cmd_kind(w);
        switch (kind) {
        case kNop:
            if (print) wws_printf("      0x%016llX  AddNop()\n", u64(*cmd));
            if (hints) wws_printf("HINT: Nops aren't needed\n");
            break;

        case kReserveBufferSet: {
            const u32 first = set_first_page(w);
            const u32 count = set_num_buffers(w);
            const u32 pages = set_pages_per_buffer(w);
            const u32 set = cmd_buffer_set(w);
            if (print)
                wws_printf("      0x%016llX  ReserveBufferSet( %d, %d, %d, %d )\n", w, set, count, first, pages);
            if (first < 0x10) checker_assert(0xf7, "firstPageNum >= LsMemoryLimits::kJobAreaBasePageNum");
            const u32 end = first + count * pages;
            if (end > 0xf8)
                checker_assert(0xf8, "(firstPageNum + numBuffers*numPagesPerBuffer) <= "
                                     "LsMemoryLimits::kJobAreaEndPageNum");
            if (first > end) checker_assert(0xfb, "firstPageNum <= endPageNum");
            if (first == end && warnings) wws_printf("WARNING: logical buffer set %d is zero-sized\n", set);
            for (u32 k = 0; k < num_sets; ++k) {
                const u64 other = buffer_sets[k];
                if (cmd_buffer_set(other) == set)
                    checker_assert(0x10a, "logicalBufferSetNum != pCheckBufferSet->m_flags.m_logicalBufferSetNum");
                if (end > set_first_page(other) && first < set_end_page(other))
                    checker_assert(0x110, "(endPageNum <= checkFirstPageNum) || (checkEndPageNum <= firstPageNum )");
            }
            // (the PS3 stores the command before the count check: a 17th set lands on use_buffers[0] just
            // before the trap)
            if (num_sets + 1 > kMaxBufferSetsPerJob)
                checker_assert(0x116, "numBufferSetsInJob <= WWSJOB_MAX_NUM_BUFFER_SETS_PER_JOB");
            buffer_sets[num_sets++] = *cmd;
            num_reserved += count;
            if (num_reserved > kMaxBuffersPerJob)
                checker_assert(0x11b, "numBuffersReservedInJob <= WWSJOB_MAX_NUM_BUFFERS_PER_JOB");
            reserved_sets |= 1u << set;
            break;
        }

        case kUseBuffer: {
            const UseBuffer b = decode_use_buffer(w);
            const u32 addr = b.address_qwords << 4;
            if (print) {
                const char* cache;
                if (!b.shareable && !b.shareable_write_if_discarded)
                    cache = "kNonCached";
                else if (b.shareable && !b.shareable_write_if_discarded)
                    cache = "kReadOnlyCached";
                else if (b.shareable && b.shareable_write_if_discarded)
                    cache = "kReadWriteCached";
                else
                    checker_assert(0x15b, "false");
                const u32 bytes = (b.length_qwords << 4) & 0x3fff0;
                if (!b.read) {
                    wws_printf("      0x%016llX  UseUninitializedBuffer( %d, %d, 0x%08X, 0x%X, %s )\n", u64(*cmd),
                               b.set, b.buffer, addr, bytes, cache);
                    if (b.pad_qwords != 0) checker_assert(0x161, "numPadQwordsBelowListElements == 0");
                    if (b.gather) checker_assert(0x162, "inputGather == 0");
                } else if (b.gather) {
                    wws_printf("      0x%016llX  UseInputDmaListBuffer( %d, %d, 0x%08X, 0x%X, %s, %d )\n", u64(*cmd),
                               b.set, b.buffer, addr, bytes, cache, b.pad_qwords);
                } else {
                    wws_printf("      0x%016llX  UseInputBuffer( %d, %d, 0x%08X, 0x%X, %s )\n", u64(*cmd), b.set,
                               b.buffer, addr, bytes, cache);
                    if (b.pad_qwords != 0) checker_assert(0x16b, "numPadQwordsBelowListElements == 0");
                }
            }
            if (b.continue_after_discard_write)
                checker_assert(0x16e, "pCmd->m_useBufferCommand.m_flags.m_continueAfterDiscardWrite == 0");

            // a buffer read in or written back: main memory must be there for the DMA
            const bool dma = b.read || b.shareable_write_if_discarded;
            if (dma) {
                if (b.length_qwords == 0) checker_assert(0x172, "mmLengthInQwords > 0");
                if (sys_process_is_stack(ptr<const void>(addr))) checker_assert(0x175, "!isStack");
                const u32 last = addr + (b.length_qwords << 4) - 1;
                if (!(spu_readable(addr) && spu_readable(last))) checker_assert(0x17a, "validReadBuffer");
                if (b.shareable_write_if_discarded && !(spu_writable(addr) && spu_writable(last)))
                    checker_assert(0x17f, "validWriteBuffer");
                if (print) print_code_name(addr);
            }

            // the reserved set the buffer lives in
            const u64* set = nullptr;
            u32 set_index = 0;
            for (u32 k = 0; k < num_sets; ++k) {
                if (cmd_buffer_set(buffer_sets[k]) == b.set) {
                    set = &buffer_sets[k];
                    set_index = k;
                    break;
                }
            }
            if (job && !set) checker_assert(0x1a6, "pBufferSet");
            if (set) {
                if (set_num_buffers(*set) <= buffers_used[set_index])
                    checker_assert(0x1af, "numBuffersUsedInBufferSet[buffsetIndex] < "
                                          "pBufferSet->m_bufferSet.m_numBuffers");
                if (unreserved_sets & (1u << cmd_buffer_set(*set)))
                    checker_assert(0x1b1, "!(unreservedBufferSets & (1<<pBufferSet->m_flags.m_logicalBufferSetNum))");
                ++buffers_used[set_index];
            }

            if (num_buffers >= kMaxBuffersPerJob)
                checker_assert(0x1b6, "numBuffersInJob < WWSJOB_MAX_NUM_BUFFERS_PER_JOB");
            for (u32 k = 0; k < num_buffers; ++k)
                if (cmd_buffer_set(use_buffers[k]) == b.set && cmd_buffer(use_buffers[k]) == b.buffer)
                    checker_assert(0x1bf, "logicalBufferNum != useBufferCommand[i].m_flags.m_logicalBufferNum");
            use_buffers[num_buffers++] = *cmd;
            if (!b.read && !b.gather && b.shareable && !b.shareable_write_if_discarded)
                checker_assert(0x1cd, "(outputShareable == 0) || (shareableWriteIfDiscarded == 1)");

            if (dma) {
                if (set && pages_to_bytes(set_pages_per_buffer(*set)) < (b.length_qwords << 4))
                    checker_assert(0x1d5, "(mmLengthInQwords * 16) <= "
                                          "NumPagesToNumBytes(pBufferSet->m_bufferSet.m_numPagesPerBuffer)");
                if (sys_process_is_stack(ptr<const void>(addr)))
                    checker_assert(0x1d9, "!sys_process_is_stack((void*)(mmAddressInQwords*16))");
                if (hints && (addr & 0x70) != 0) wws_printf("HINT: Buffer at 0x%08X could be 128-byte aligned\n", addr);
                if (b.gather) {
                    // the main-memory range is a DMA list of {size, ea} pairs
                    if (b.length_qwords > 0x4000) checker_assert(0x1e8, "mmLengthInQwords <= 16*1024");
                    u32 left = b.length_qwords << 4;   // list bytes still to walk
                    u32 total = 0;                     // lsDmaTotalSize
                    u32 required = 0;                  // lsBufferSizeRequiredToExecuteDma
                    for (u32 e = addr; left != 0; e += 8) {
                        const u32 size = *ptr<const be<u32>>(e);
                        const u32 element = *ptr<const be<u32>>(e + 4);
                        if (size > 0x4000) checker_assert(0x1f2, "mmElementSize <= 16*1024");
                        if (size != 0) {
                            const bool aligned16 = (size & 0xf) == 0 && (element & 0xf) == 0;
                            const bool pow2 = (size & (size - 1)) == 0 && (element & (size - 1)) == 0;
                            if (!aligned16 && !pow2)
                                checker_assert(0x1f6, "(mmElementSize == 0) || (WwsJob_IsAligned(mmElementSize, 16) "
                                                      "&& WwsJob_IsAligned(mmElementAddress, 16)) || "
                                                      "(WwsJob_IsPow2(mmElementSize) && "
                                                      "WwsJob_IsAligned(mmElementAddress, mmElementSize))");
                            if (sys_process_is_stack(ptr<const void>(element)))
                                checker_assert(0x1f9, "(mmElementSize == 0) || "
                                                      "!sys_process_is_stack((void*)mmElementAddress)");
                        }
                        left -= 8;
                        total += (size + 0xf) & ~0xfu;
                        // the list is read into the top of the buffer: what is left of it must still fit
                        // above the data already transferred
                        if (required < total + left) required = total + left;
                    }
                    if (set) {
                        const u32 bytes = pages_to_bytes(set_pages_per_buffer(*set));
                        if (bytes < total) checker_assert(0x204, "lsDmaTotalSize <= lsBufferSize");
                        if (b.pad_qwords * 16 + required > bytes)
                            checker_assert(0x205, "lsBufferSizeRequiredToExecuteDma + "
                                                  "numPadQwordsBelowListElements * 16 <= lsBufferSize");
                    }
                    if (hints) {
                        const u32 pad = (0u - b.length_qwords - b.address_qwords) & 7;
                        if (b.pad_qwords != pad)   // (prints the address in qwords)
                            wws_printf("HINT: Dma list at 0x%08X could have matching SPU alignment by setting "
                                       "numPadQwordsBelowListElements to %d\n",
                                       b.address_qwords, pad);
                    }
                    if (b.shareable_write_if_discarded) checker_assert(0x215, "shareableWriteIfDiscarded == 0");
                }
            }
            if (b.shareable && b.shareable_write_if_discarded && max_contention != 1)
                checker_assert(0x21c, "numSpus == 1");
            break;
        }

        case kUnreserveBufferSets: {
            const u32 mask = u32(w);
            if (print) wws_printf("      0x%016llX  UnreserveBufferSets( 0x%X )\n", u64(*cmd), mask);
            if (job && (unreserved_sets & ~reserved_sets) != 0)
                checker_assert(0x12b, "(unreservedBufferSets &~reservedBufferSets) == 0");
            if (warnings) {
                const u32 twice = unreserved_sets & mask;
                for (u32 k = 0; k < 16; ++k)
                    if (twice & (1u << k)) wws_printf("WARNING: logical buffer set %d is unreserved more than once\n", k);
            }
            unreserved_sets |= mask;
            break;
        }

        case kRequestDependencyDecrement: {
            const u32 addr = u32(w);
            if (print) {
                wws_printf("      0x%016llX  RequestDependencyDecrement( 0x%08X )\n", u64(*cmd), addr);
                const bool valid = spu_writable(addr) && spu_writable(addr + 3);
                if (!valid) checker_assert(0x22b, "validSpuWrite");
                print_counter(addr);
            }
            if (addr == 0) checker_assert(0x237, "mmDependencyAddress");
            if (addr & 3) checker_assert(0x238, "WwsJob_IsAligned( mmDependencyAddress, 4 )");
            if (++num_decrements > 4) checker_assert(0x23a, "numDependencyDecrementsRequested <= 4");
            break;
        }

        case kRunJob: {
            const u32 set_num = cmd_buffer_set(w);
            const u32 buffer = cmd_buffer(w);
            if (print) wws_printf("      0x%016llX  RunJob( %d, %d )\n", w, set_num, buffer);
            i += (i & 1) ^ 1;   // the parameters start at the next 16-byte boundary
            if (!job) checker_assert(0x24a, "options & kErrorCheckJob");
            // the code buffer: the last UseBuffer of that set and buffer
            const u64* code = nullptr;
            for (u32 k = 0; k < num_buffers; ++k)
                if (cmd_buffer_set(use_buffers[k]) == set_num && cmd_buffer(use_buffers[k]) == buffer)
                    code = &use_buffers[k];
            if (!code) checker_assert(0x258, "pUseBufferCommand");
            const u64* code_set = nullptr;
            for (u32 k = 0; k < num_sets; ++k) {
                if (cmd_buffer_set(buffer_sets[k]) == set_num) {
                    code_set = &buffer_sets[k];
                    break;
                }
            }
            if (!code_set) checker_assert(0x265, "pCodeBufferSet");
            if (hints) {
                if (((*code >> 45) & 1) == 0) wws_printf("HINT: Job code could be marked as shareable to next job\n");
                if ((*code >> 44) & 1)
                    checker_assert(0x26e, "pUseBufferCommand->m_flags.m_shareableWriteIfDiscarded == 0");
            }
            const u32 module = u32(*code) & 0xfffffff0;
            const auto* h = ptr<const ModuleHeader>(module);
            if (u32(h->code_marker) != 0xc0dec0de)
                checker_assert(0x276, "pCodeBuffer->m_codeMarker == kSpuModuleMarker");
            if (!is_module_guid(h->guid)) checker_assert(0x278, "IsModuleGuid(pCodeBuffer)");
            if (header_id(h->guid) == 0) checker_assert(0x27a, "GetUniquedIdFromMem(pCodeBuffer) != 0LL");
            const u32 bss_offset = h->bss_offset;
            const u32 bss_size = h->bss_size;
            if (bss_offset & 0xf) checker_assert(0x27c, "WwsJob_IsAligned( pCodeBuffer->m_bssOffset, 16 )");
            if (bss_size & 0xf) checker_assert(0x27d, "WwsJob_IsAligned( pCodeBuffer->m_bssSize, 16 )");
            if (bss_offset + bss_size > pages_to_bytes(set_pages_per_buffer(*code_set)))
                checker_assert(0x280, "(pCodeBuffer->m_bssOffset + pCodeBuffer->m_bssSize) <= "
                                      "NumPagesToNumBytes( pCodeBufferSet->m_bufferSet.m_numPagesPerBuffer )");
            if (u32(h->entry_offset) >= bss_offset)
                checker_assert(0x283, "pCodeBuffer->m_entryOffset < pCodeBuffer->m_bssOffset");
            if (u32(h->upload_addr) != 0) {
                // a module linked to a fixed address must sit alone at that page
                if (set_num_buffers(*code_set) != 1)
                    checker_assert(0x288, "pCodeBufferSet->m_bufferSet.m_numBuffers == 1");
                if (pages_to_bytes(set_first_page(*code_set)) != u32(h->upload_addr))
                    checker_assert(0x289, "NumPagesToNumBytes(pCodeBufferSet->m_bufferSet.m_firstPageNum) == "
                                          "pCodeBuffer->m_uploadAddr");
            }
            if (warnings) {
                if (u32(h->data_size) != 0)
                    wws_printf("WARNING: Module at 0x%08X has 0x%X bytes in its \".data\" section\n", module,
                               u32(h->data_size));
                if (u32(h->ctor_dtor_bytes) != 0)
                    wws_printf("WARNING: Module at 0x%08X has a total of %d global constructors or destructors to "
                               "call\n",
                               module, u32(h->ctor_dtor_bytes) >> 2);
            }
            if (hints && bss_size != 0)
                wws_printf("HINT: Module at 0x%08X has 0x%X bytes in its \".bss\" section\n", module, bss_size);
            commands = false;
            break;
        }

        case kEndCommand:
            if (print) wws_printf("      0x%016llX  AddEndCommand()\n", u64(*cmd));
            if (job) checker_assert(0x2b0, "! (options & kErrorCheckJob)");
            return;   // (no buffer-set hints after an end command)

        default:
            if (print) wws_printf("      0x%016llX  **INVALID JOB COMMAND(%d)**\n", w, kind);
            checker_assert(0x2b9, "false");
        }
    }

    if (hints) {
        for (u32 k = 0; k < num_sets; ++k) {
            const u32 set = cmd_buffer_set(buffer_sets[k]);
            if (buffers_used[k] == set_num_buffers(buffer_sets[k]) && (unreserved_sets & (1u << set)) == 0)
                wws_printf("HINT: Logical buffer set %d is fully used and could be unreserved, if no free and re-use "
                           "is planned for this buffer set.\n",
                           set);
        }
    }
}

// one job-array word checked (and printed with flags bit 0); the array it switches to, or -1
// @gow1 0023ed78 @gow2 002f9748
s32 command_disassemble(u64 word, u32 flags, s32 max_contention) {
    const bool print = (flags & 1) != 0;
    switch ((word >> 32) & 0xffff) {
    case kNoJobYet:
        if (print) wws_printf("  kNoJobYet:\n");
        return -1;
    case kJobExists: {
        const u32 ea = header_operand(word);
        const u32 size = header_load_size(word);
        if (ea & 0xf) checker_assert(0x95, "WwsJob_IsAligned( jobHeader.m_mmaLoadCommands, 16 )");
        if (size & 0xf) checker_assert(0x96, "WwsJob_IsAligned( jobHeader.m_loadCommandsSize, 16 )");
        if (size > 0x100) checker_assert(0x97, "jobHeader.m_loadCommandsSize <= MAX_LOAD_COMMANDS_SIZE");
        if (print) wws_printf("  kJobExists (ea = 0x%08X, size = 0x%X):\n", ea, size);
        command_list_check(ea, size >> 3, flags | 8, max_contention);
        return -1;
    }
    case kGeneralBarrier: {
        const u32 addr = header_operand(word);
        if (print) {
            wws_printf("  kGeneralBarrier:\n");
            print_dependency(addr);
        }
        if (addr == 0) checker_assert(0x87, "mmDependencyAddress");
        if (addr & 3) checker_assert(0x88, "WwsJob_IsAligned( mmDependencyAddress, 4 )");
        return -1;
    }
    case kNopJob:
        if (header_operand(word) != 0) checker_assert(0xa3, "jobHeader.m_mmaLoadCommands == 0");
        if (header_load_size(word) != 0) checker_assert(0xa4, "jobHeader.m_loadCommandsSize == 0");
        if (header_breakpoint(word) != 0) checker_assert(0xa5, "jobHeader.m_enableBreakpoint == 0");
        if (print) wws_printf("  kNopJob:\n");
        return -1;
    case kSetNextActiveArray: {
        if (header_load_size(word) != 0) checker_assert(0xae, "jobHeader.m_loadCommandsSize == 0");
        if (header_breakpoint(word) != 0) checker_assert(0xaf, "jobHeader.m_enableBreakpoint == 0");
        const u32 next = header_operand(word);
        if (next > 3) checker_assert(0xb1, "nextArrayId < kWwsJob_MaxNumJobHeaderArraysPerWorkload");
        if (print) wws_printf("  kSetNextActiveArray (next job array = %d)\n", next);
        return s32(next);
    }
    default:
        checker_assert(0xba, "false");
    }
}

}  // namespace gowc::wws
