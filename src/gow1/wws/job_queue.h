// SuperMedo God of War Collection PC - decompiled GOW1: the PPU side of the WWS job library linked into
// the renderer package (P29, ~0x2375xx..0x23fae0). Its SPU side is a policy module embedded at 0x4ba600
// (0x2cf8 bytes); in the port that becomes native code and the PPU structures below stay as on the PS3.
//
// Sony's names (assert strings): the queue is a JobArrayContainer, its lists are "job arrays"; a JobList is
// the container with one array (3) whose buffer follows the shared block.
// A queue object (in PPU memory) points at a 128-byte-aligned shared block that the SPU side reads:
//   +0x00 policy module address   +0x04 its size (rounded to 128)   +0x08 / +0x0c state words
//   +0x10.. four u32 per-list words, +0x20 four list "last index", +0x30 four list buffer addresses
//   +0x40 four 16-byte list locks (u16 x8: two counters, then six owner slots = 0xffff)
#pragma once
#include "gowc/types.h"

namespace gowc::ps3 {
struct CellSpurs;
struct CellSpursExceptionInfo;
}

namespace gowc::wws {

struct ListLock {
    be<u16> head, tail;     // 0x00, 0x02
    be<u16> owner[6];       // 0x04..0x0e (0xffff: free)
};
GOWC_SIZE(ListLock, 16);

struct alignas(128) SharedBlock {
    be<u32> policy_module;  // 0x00
    be<u32> policy_size;    // 0x04
    be<u32> state;          // 0x08
    be<u32> count;          // 0x0c
    be<u32> list_word[4];   // 0x10
    be<u32> list_last[4];   // 0x20
    be<u32> list_buffer[4]; // 0x30
    ListLock lock[4];       // 0x40
};
GOWC_SIZE(SharedBlock, 0x80);

struct JobQueue;
// a ring buffer of 8-byte entries in a cache-line-aligned area
struct JobBuffer {
    be<u32> base;           // 0x00 buffer address
    be<u32> entries;        // 0x04 size in 8-byte entries
    be<u32> read;           // 0x08
    bep<JobQueue> queue;    // 0x0c the queue it is attached to
    be<s32> list;           // 0x10 the list index in that queue (-1: none)
};
GOWC_SIZE(JobBuffer, 0x14);

struct JobQueue {
    bep<SharedBlock> shared;   // 0x00
    bep<ps3::CellSpurs> spurs; // 0x04 the SPURS instance running the workload
    be<u32> workload;          // 0x08 its workload id
    be<s32> max_contention;    // 0x0c the workload's maximum contention (-1 once destroyed)
    char name[16];             // 0x10
    JobBuffer buffer;          // 0x20
};

// a buffer without a count: writers claim empty words
struct ConcurrentBuffer {
    be<u32> base;           // 0x00
    be<u32> entries;        // 0x04 size in 8-byte words
    bep<JobQueue> queue;    // 0x08
    be<s32> list;           // 0x0c (-1: none)
};
GOWC_SIZE(ConcurrentBuffer, 0x10);

// where a command went: its index in the list and the queue
struct ListMarker {
    be<u16> index;          // 0x00
    u8 _02[2];
    bep<JobQueue> queue;    // 0x04
};
GOWC_SIZE(ListMarker, 8);

// a job binary as the library sees it: its header (SPU code that encodes values in `ila` immediates)
struct JobBinary {
    bep<be<u32>> header;    // 0x00
    be<u32> size;           // 0x04 bytes
};
GOWC_SIZE(JobBinary, 8);

// the 64-bit id in the first four `ila` instructions of a job binary header (as binary_header_u64)
inline u64 header_id(const be<u32>* h) {
    const u64 hi = (u64(u32(h[0]) & 0x1fffe00) << 7) | ((u32(h[1]) >> 9) & 0xffff);
    const u64 lo = (u64(u32(h[2]) & 0x1fffe00) << 7) | ((u32(h[3]) >> 9) & 0xffff);
    return hi << 32 | lo;
}

// a word with the 16-bit immediate of `ila` masked out
inline u32 ila_opcode(u32 insn) { return insn & 0xfe0001ff; }

// the four header words are `ila $2..$5`-style id carriers (IsModuleGuid)
inline bool is_module_guid(const be<u32>* h) {
    for (u32 i = 0; i < 4; ++i)
        if (ila_opcode(h[i]) != (0x42000002u | i << 7)) return false;
    return true;
}

// a 256-byte text line with its cursor at +0x100 (the debug printers build lines with it)
struct TextLine {
    char text[0x100];   // 0x000
    bep<char> cursor;   // 0x100
};

struct AuditManager;

void line_put(TextLine* l, char c);                // 0x23b7b0 (room permitting)
void line_spaces(TextLine* l, u32 n);              // 0x23b7d8
void line_print(TextLine* l);                      // 0x23bd40 newline, NUL, printed
u32 line_printf(TextLine* l, const char* fmt, ...);   // 0x23bdf8 the vsnprintf count

void queue_construct(JobQueue* q, SharedBlock* shared, const char* name);              // 0x2381c0
void queue_init_with_buffer(JobQueue* q, SharedBlock* shared, u32 bytes, const char* name);  // 0x23a6d8
void buffer_construct(JobBuffer* b, void* base, u32 bytes);                            // 0x239268
void buffer_clear(JobBuffer* b);                                                       // 0x238df0
void attach_buffer(JobQueue* q, u32 list, JobBuffer* b);                               // 0x238068
void reset_lock(JobQueue* q, u32 list);                                                // 0x237588
u16 list_raise_head(JobQueue* q, u32 list, u32 n);                                     // 0x237880
u32 list_end(JobQueue* q, u32 list);                                                   // 0x2377a0
u16 list_completed(JobQueue* q, u32 list);                                             // 0x237670
bool list_reached(JobQueue* q, u32 list, u32 index);                                   // 0x237700
void list_skip_pending(JobQueue* q, u32 list);                                         // 0x238118
bool list_done(JobQueue* q, u32 list);                                                 // 0x238460
void list_wait_done(JobQueue* q, u32 list);                                            // 0x238660
bool queue_idle(JobQueue* q);                                                          // 0x237b88
void queue_wait_idle(JobQueue* q);                                                     // 0x2383d0
void cbuffer_bind(ConcurrentBuffer* b, JobQueue* q, s32 list);                         // 0x238f68
void cbuffer_detach(ConcurrentBuffer* b);                                              // 0x238f78
void buffer_detach(JobBuffer* b);                                                      // 0x238eb8
u32 buffer_push_end(JobBuffer* b);                                                     // 0x2391d0
void cbuffer_construct(ConcurrentBuffer* b, u32 base, u32 bytes);                      // 0x239220
void cbuffer_clear(ConcurrentBuffer* b);                                               // 0x238ee0
void wws_printf(const char* fmt, ...);                                                 // 0x23a7b0
bool binary_name_for_id(u64 id, char* out, u32 n);                                     // 0x23ad60
void exception_handler(ps3::CellSpurs* spurs, const ps3::CellSpursExceptionInfo* info, u32 id,
                       void* arg);                                                     // 0x23f220
u32 audit_buffer_address(const AuditManager* m);                                       // AuditManager +0
void job_list_disassemble(JobQueue* q, u32 flags);                                     // 0x239a08
void job_list_wait(JobQueue* q);                                                       // 0x23a478
u32 job_list_reserve(JobQueue* q, u32 n);                                              // 0x23a578
void cqueue_init_with_buffer(JobQueue* q, SharedBlock* shared, u32 bytes, const char* name);  // 0x23a600
void audit_register_queue(AuditManager* m, JobQueue* q);                               // 0x23b9e8

}  // namespace gowc::wws
