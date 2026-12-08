// SuperMedo God of War Collection PC - decompiled GOW1: the small parts of the WWS job library's PPU side
// (see job_queue.h): queue accessors on its SPURS workload, the command buffers jobs are pushed into,
// list markers, job binary header queries and the library's printf.
//
// A command is one 64-bit word: the low 32 bits an address, bits 32..35 a command code (1: a job of
// (bits 48..59) quadwords, 2 / 4: an address only, 3: the end of the list), bit 60 a flag.
// There are two buffer kinds: JobBuffer appends at its count; ConcurrentBuffer has no count, writers
// claim the first empty word with ldarx/stdcx. and raise the list head in the shared block.
#include <cstdarg>
#include <cstdio>
#include <atomic>
#include <cstring>

#include "gow1/wws/job_queue.h"
#include "sdk/spurs.h"


namespace gowc::wws {

namespace {

inline void lwsync() { std::atomic_thread_fence(std::memory_order_release); }

void zero_lines(u32 addr, u32 lines) {
    for (u32 i = 0; i < lines; ++i) std::memset(ptr<u8>(addr + i * 0x80), 0, 0x80);   // dcbz
}

constexpr u64 kCmdJob = 1ull << 32;
constexpr u64 kCmdAddr2 = 2ull << 32;
constexpr u64 kCmdEnd = 3ull << 32;
constexpr u64 kCmdAddr4 = 4ull << 32;
constexpr u64 kCmdFlag = 1ull << 60;

u64 job_word(u32 addr, u32 qwords) { return u64(qwords & 0xfff) << 48 | addr | kCmdJob; }

}  // namespace

// ---- the queue and its workload

// @gow1 00237480 @gow2 002f1e50
void queue_destruct(JobQueue* q) {
    q->max_contention = -1;
    q->shared = nullptr;
}

// @gow1 002399e0 @gow2 002f43b0  the one-list queue's destructor: the base one only
void single_queue_destruct(JobQueue* q) { queue_destruct(q); }

// @gow1 00238de0 @gow2 002f37b0  @gow1 00238ed0 @gow2 002f38a0
void buffer_destruct(JobBuffer* b) { b->base = 0; }

// @gow1 0023a4e8 @gow2 002f4eb8  @gow1 0023a530 @gow2 002f4f00  (two copies, each with its own buffer destructor copy)
void queue_with_buffer_destruct(JobQueue* q) {
    buffer_destruct(&q->buffer);
    queue_destruct(q);
}

// the head of a list lock raised to n (never lowered); the head before
// @gow1 00237880 @gow2 002f2250
u16 list_raise_head(JobQueue* q, u32 list, u32 n) {
    ListLock& l = q->shared->lock[list];
    auto* word = reinterpret_cast<u32*>(&l.head);   // head:tail, one big-endian word
    u32 raw = __atomic_load_n(word, __ATOMIC_SEQ_CST);
    for (;;) {
        const u32 v = bswap(raw);
        const u32 head = v >> 16;
        if (head >= n) return u16(head);
        const u32 next = bswap(n << 16 | (v & 0xffff));
        if (__atomic_compare_exchange_n(word, &raw, next, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST))
            return u16(head);
    }
}

// @gow1 00237b58 @gow2 002f2528
void queue_set_priorities(JobQueue* q, const u8* priorities) {
    ps3::cellSpursSetPriorities(q->spurs.get(), q->workload, priorities);
}

// @gow1 00237c40 @gow2 002f2610
u8 queue_contention(JobQueue* q) {
    ps3::CellSpursWorkloadInfo info;
    ps3::cellSpursGetWorkloadInfo(q->spurs.get(), q->workload, &info);
    return info.contention;
}

// @gow1 00237c78 @gow2 002f2648
u8 queue_ready_count(JobQueue* q) {
    ps3::CellSpursWorkloadInfo info;
    ps3::cellSpursGetWorkloadInfo(q->spurs.get(), q->workload, &info);
    return info.ready_count;
}

// @gow1 00237cb0 @gow2 002f2680
void queue_set_ready_count(JobQueue* q, u32 n) {
    ps3::cellSpursReadyCountStore(q->spurs.get(), q->workload, n);
}

// @gow1 00237ce0 @gow2 002f26b0
void queue_set_name(JobQueue* q, const char* name) { std::strncpy(q->name, name, 16); }

// list 3's buffer emptied and its lock reset
// @gow1 00239998 @gow2 002f4368
void queue_clear(JobQueue* q) {
    buffer_clear(&q->buffer);
    reset_lock(q, 3);
}

// list 3 wrappers
// @gow1 00239848 @gow2 002f4218  @gow1 00239870 @gow2 002f4240
void queue_list3_skip_pending(JobQueue* q) { list_skip_pending(q, 3); }
// @gow1 00239898 @gow2 002f4268
void queue_list3_wait_done(JobQueue* q) { list_wait_done(q, 3); }
// @gow1 002398c0 @gow2 002f4290
u32 queue_list3_done(JobQueue* q) { return list_done(q, 3); }

// @gow1 00239f40 @gow2 002f4910  (the low half of the buffer count is the index tested)
u8 queue_poll(JobQueue* q) {
    const u16 index = u16(u32(q->buffer.read));
    if (!list_reached(q, 3, index)) return 0;
    return queue_idle(q);
}

// ---- JobBuffer commands (the index after the command is returned)

// @gow1 00238e38 @gow2 002f3808  @gow1 00238e70 @gow2 002f3840
u32 buffer_push(JobBuffer* b, u64 word) {
    lwsync();
    const u32 i = b->read;
    b->read = i + 1;
    ptr<be<u64>>(b->base)[i] = word;
    lwsync();
    return i + 1;
}

// @gow1 00238eb8 @gow2 002f3888
void buffer_detach(JobBuffer* b) {
    b->list = -1;
    b->queue = nullptr;
}

// @gow1 00239048 @gow2 002f3a18
u32 buffer_push_job(JobBuffer* b, u32 addr, u32 qwords) { return buffer_push(b, job_word(addr, qwords)); }
// @gow1 002390a0 @gow2 002f3a70
u32 buffer_push_addr2(JobBuffer* b, u32 addr) { return buffer_push(b, u64(addr) | kCmdAddr2); }
// @gow1 002390f0 @gow2 002f3ac0
u32 buffer_push_job_flagged(JobBuffer* b, u32 addr, u32 qwords) {
    return buffer_push(b, job_word(addr, qwords) | kCmdFlag);
}
// @gow1 00239140 @gow2 002f3b10
u32 buffer_push_flagged(JobBuffer* b, u64 word) { return buffer_push(b, (word & 0x0fffffffffffffffull) | kCmdFlag); }
// @gow1 00239180 @gow2 002f3b50
u32 buffer_push_addr4(JobBuffer* b, u32 addr) { return buffer_push(b, u64(addr) | kCmdAddr4); }
// @gow1 002391d0 @gow2 002f3ba0
u32 buffer_push_end(JobBuffer* b) { return buffer_push(b, kCmdEnd); }

// ---- ConcurrentBuffer

// @gow1 00239220 @gow2 002f3bf0
void cbuffer_construct(ConcurrentBuffer* b, u32 base, u32 bytes) {
    b->list = -1;
    b->queue = nullptr;
    b->base = base;
    b->entries = bytes >> 3;
    zero_lines(base, bytes >> 7);
}

// @gow1 00238ee0 @gow2 002f38b0
void cbuffer_clear(ConcurrentBuffer* b) { zero_lines(b->base, (u32(b->entries) >> 4) & 0x1ffffff); }

// @gow1 00238f68 @gow2 002f3938
void cbuffer_bind(ConcurrentBuffer* b, JobQueue* q, s32 list) {
    b->list = list;
    b->queue = q;
}

// @gow1 00238f78 @gow2 002f3948
void cbuffer_detach(ConcurrentBuffer* b) {
    b->list = -1;
    b->queue = nullptr;
}

// the first word at or after `start` whose bits 32..47 are clear
// @gow1 00238f20 @gow2 002f38f0
u32 cbuffer_skip_used(ConcurrentBuffer* b, u32 start) {
    const be<u16>* half = ptr<be<u16>>(b->base + start * 8 + 2);
    while (u16(*half) != 0) {
        ++start;
        half += 4;
    }
    return start;
}

// list 3's concurrent buffer emptied and its lock reset
// @gow1 0023a430 @gow2 002f4e00
void cqueue_clear(JobQueue* q) {
    cbuffer_clear(reinterpret_cast<ConcurrentBuffer*>(&q->buffer));
    reset_lock(q, 3);
}

// ---- markers

namespace {
ListMarker* mark(ListMarker* out, JobQueue* q, u32 index) {
    out->index = u16(index);
    out->queue = q;
    return out;
}
}  // namespace

// @gow1 00239830 @gow2 002f4200
ListMarker* marker_current(ListMarker* out, JobQueue* q) { return mark(out, q, q->buffer.read); }
// @gow1 002398f0 @gow2 002f42c0
ListMarker* marker_push_end(ListMarker* out, JobQueue* q) { return mark(out, q, buffer_push_end(&q->buffer)); }
// @gow1 00239940 @gow2 002f4310
ListMarker* marker_push_job_flagged(ListMarker* out, JobQueue* q, u32 addr, u32 qwords) {
    return mark(out, q, buffer_push_job_flagged(&q->buffer, addr, qwords));
}
// @gow1 00239ad0 @gow2 002f44a0
ListMarker* marker_push_job(ListMarker* out, JobQueue* q, u32 addr, u32 qwords) {
    return mark(out, q, buffer_push_job(&q->buffer, addr, qwords));
}
// @gow1 00239be0 @gow2 002f45b0
ListMarker* marker_push_addr2(ListMarker* out, JobQueue* q, u32 addr) {
    return mark(out, q, buffer_push_addr2(&q->buffer, addr));
}
// @gow1 00239cb8 @gow2 002f4688
ListMarker* marker_push_flagged(ListMarker* out, JobQueue* q, u64 word) {
    return mark(out, q, buffer_push_flagged(&q->buffer, word));
}
// @gow1 00239d10 @gow2 002f46e0
ListMarker* marker_push(ListMarker* out, JobQueue* q, u64 word) { return mark(out, q, buffer_push(&q->buffer, word)); }
// the first free word of list 3's concurrent buffer from the list head
// @gow1 00239b28 @gow2 002f44f8
ListMarker* marker_next_free(ListMarker* out, JobQueue* q) {
    auto* b = reinterpret_cast<ConcurrentBuffer*>(&q->buffer);
    return mark(out, q, cbuffer_skip_used(b, q->shared->lock[3].head));
}

// ---- misc

// the library's printf (vprintf 0x324a1c)
// @gow1 0023a7b0 @gow2 002f5180
void wws_printf(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    std::vprintf(fmt, args);
    va_end(args);
}

// two words cleared (two identical constructors)
// @gow1 0023a800 @gow2 002f51d0  @gow1 0023a810 @gow2 002f51e0
void pair_construct(be<u32>* p) {
    p[1] = 0;
    p[0] = 0;
}

// @gow1 0023a948 @gow2 002f5318
void wws_nop() {}

// the local-store bytes a job binary needs (header +0x14 code/data, +0x18 bss)
// @gow1 0023a820 @gow2 002f51f0
u32 binary_ls_size(const JobBinary* j) { return u32(j->header.get()[5]) + u32(j->header.get()[6]); }

// the same in KB, rounded up
// @gow1 0023abc8 @gow2 002f5598
u32 binary_ls_kb(const JobBinary* j) {
    return ((u64(u32(j->header.get()[5])) + 0x3ff + u32(j->header.get()[6])) >> 10) & 0x3fffff;
}

// a 64-bit value spread over four `ila` immediates (16 bits each, bits 7..22 of the instruction)
// @gow1 0023a950 @gow2 002f5320
u64 binary_header_u64(const JobBinary* j) {
    const be<u32>* h = j->header.get();
    const u64 hi = (u64(u32(h[0]) & 0x1fffe00) << 7) | ((u32(h[1]) >> 9) & 0xffff);
    const u64 lo = (u64(u32(h[2]) & 0x1fffe00) << 7) | ((u32(h[3]) >> 9) & 0xffff);
    return hi << 32 | lo;
}

// a second embedded SPU module (0x220 bytes at 0x4bd300), its size rounded to 128
constexpr u32 kModule4bd300 = 0x004bd300;   // TOC 0x502678
constexpr u32 kModule4bd300Bytes = 0x220;   // TOC 0x50267c
// @gow1 0023f208 @gow2 002f9bd8
u32 module_4bd300_address() { return kModule4bd300; }
// @gow1 0023f210 @gow2 002f9be0
u32 module_4bd300_size() { return (kModule4bd300Bytes + 0x7f) & ~0x7fu; }

// ---- TextLine (job_queue.h)

// @gow1 0023b7b0 @gow2 002f6180
void line_put(TextLine* l, char c) {
    if (u32(addr_of(l->cursor.get()) - addr_of(l)) > 0xff) return;
    *l->cursor.get() = c;
    l->cursor = l->cursor.get() + 1;
}

// @gow1 0023b7d8 @gow2 002f61a8
void line_spaces(TextLine* l, u32 n) {
    for (u32 i = 0; i < n; ++i) {
        if (u32(addr_of(l->cursor.get()) - addr_of(l)) < 0x100) {
            *l->cursor.get() = ' ';
            l->cursor = l->cursor.get() + 1;
        }
    }
}

// spaces up to column 56 (a used width past it wraps the count, as on the PS3)
// @gow1 0023b828 @gow2 002f61f8
void line_pad_56(TextLine* l, u32 used) { line_spaces(l, 0x38 - used); }

// ---- ConcurrentBuffer commands: the first empty word from `start` claimed (ldarx/stdcx.), the list head
// raised past it when the buffer is attached; the index after the command is returned

namespace {
u64 command(u32 flag, u32 qwords, u32 code, u32 addr) {
    return u64(flag & 0xf) << 60 | u64(qwords & 0xfff) << 48 | u64(code & 0xffff) << 32 | addr;
}
}  // namespace

// @gow1 00239458 @gow2 002f3e28  @gow1 00238f90 @gow2 002f3960
u32 cbuffer_push(ConcurrentBuffer* b, u64 word, u32 start) {
    lwsync();
    u32 next = start;
    const u64 stored = bswap(word);
    for (;;) {
        auto* slot = ptr<u64>(b->base + next * 8);
        ++next;
        u64 expected = __atomic_load_n(slot, __ATOMIC_SEQ_CST);
        bool claimed = false;
        while (expected == 0) {
            if (__atomic_compare_exchange_n(slot, &expected, stored, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)) {
                claimed = true;
                break;
            }
        }
        if (claimed) break;
    }
    if (JobQueue* q = b->queue.get()) list_raise_head(q, u32(s32(b->list)), next);
    return next;
}
// @gow1 002392b8 @gow2 002f3c88
u32 cbuffer_push_end(ConcurrentBuffer* b, u32 start) { return cbuffer_push(b, command(0, 0, 3, 0), start); }
// @gow1 00239388 @gow2 002f3d58
u32 cbuffer_push_addr4(ConcurrentBuffer* b, u32 addr, u32 start) { return cbuffer_push(b, command(0, 0, 4, addr), start); }
// @gow1 00239508 @gow2 002f3ed8
u32 cbuffer_push_addr2(ConcurrentBuffer* b, u32 addr, u32 start) { return cbuffer_push(b, command(0, 0, 2, addr), start); }
// @gow1 002395d8 @gow2 002f3fa8
u32 cbuffer_push_job_flagged(ConcurrentBuffer* b, u32 addr, u32 qwords, u32 start) {
    return cbuffer_push(b, command(1, qwords, 1, addr), start);
}
// @gow1 002396a8 @gow2 002f4078
u32 cbuffer_push_flagged(ConcurrentBuffer* b, u64 word, u32 start) {
    return cbuffer_push(b, (word & 0x0fffffffffffffffull) | kCmdFlag, start);
}
// @gow1 00239760 @gow2 002f4130
u32 cbuffer_push_job(ConcurrentBuffer* b, u32 addr, u32 qwords, u32 start) {
    return cbuffer_push(b, command(0, qwords, 1, addr), start);
}

// ---- markers on list 3's concurrent buffer, from the list head

namespace {
ConcurrentBuffer* cbuf(JobQueue* q) { return reinterpret_cast<ConcurrentBuffer*>(&q->buffer); }
u32 head3(JobQueue* q) { return q->shared->lock[3].head; }
}  // namespace

// @gow1 00239b80 @gow2 002f4550
ListMarker* cmarker_push_job(ListMarker* out, JobQueue* q, u32 addr, u32 qwords) {
    return mark(out, q, cbuffer_push_job(cbuf(q), addr, qwords, head3(q)));
}
// @gow1 00239d68 @gow2 002f4738
ListMarker* cmarker_push_end(ListMarker* out, JobQueue* q) { return mark(out, q, cbuffer_push_end(cbuf(q), head3(q))); }
// @gow1 00239dc0 @gow2 002f4790
ListMarker* cmarker_push_addr2(ListMarker* out, JobQueue* q, u32 addr) {
    return mark(out, q, cbuffer_push_addr2(cbuf(q), addr, head3(q)));
}
// @gow1 00239e20 @gow2 002f47f0
ListMarker* cmarker_push_flagged(ListMarker* out, JobQueue* q, u64 word) {
    return mark(out, q, cbuffer_push_flagged(cbuf(q), word, head3(q)));
}
// @gow1 00239e80 @gow2 002f4850
ListMarker* cmarker_push(ListMarker* out, JobQueue* q, u64 word) { return mark(out, q, cbuffer_push(cbuf(q), word, head3(q))); }
// @gow1 00239ee0 @gow2 002f48b0
ListMarker* cmarker_push_job_flagged(ListMarker* out, JobQueue* q, u32 addr, u32 qwords) {
    return mark(out, q, cbuffer_push_job_flagged(cbuf(q), addr, qwords, head3(q)));
}

// ---- the same, then the workload's ready count stored (wakes the SPUs)

// @gow1 00239fa0 @gow2 002f4970
ListMarker* cmarker_push_flagged_ready(ListMarker* out, JobQueue* q, u64 word, u32 ready) {
    cmarker_push_flagged(out, q, word);
    queue_set_ready_count(q, ready);
    return out;
}
// @gow1 0023a028 @gow2 002f49f8
ListMarker* cmarker_push_ready(ListMarker* out, JobQueue* q, u64 word, u32 ready) {
    cmarker_push(out, q, word);
    queue_set_ready_count(q, ready);
    return out;
}
// @gow1 0023a0b0 @gow2 002f4a80
ListMarker* cmarker_push_job_flagged_ready(ListMarker* out, JobQueue* q, u32 addr, u32 qwords, u32 ready) {
    cmarker_push_job_flagged(out, q, addr, qwords);
    queue_set_ready_count(q, ready);
    return out;
}
// @gow1 0023a138 @gow2 002f4b08
ListMarker* cmarker_push_job_ready(ListMarker* out, JobQueue* q, u32 addr, u32 qwords, u32 ready) {
    cmarker_push_job(out, q, addr, qwords);
    queue_set_ready_count(q, ready);
    return out;
}
// @gow1 0023a1c0 @gow2 002f4b90
ListMarker* cmarker_push_addr2_ready(ListMarker* out, JobQueue* q, u32 addr, u32 ready) {
    cmarker_push_addr2(out, q, addr);
    queue_set_ready_count(q, ready);
    return out;
}
// @gow1 0023a248 @gow2 002f4c18
ListMarker* marker_push_job_ready(ListMarker* out, JobQueue* q, u32 addr, u32 qwords, u32 ready) {
    marker_push_job(out, q, addr, qwords);
    queue_set_ready_count(q, ready);
    return out;
}
// @gow1 00239c38 @gow2 002f4608
ListMarker* marker_push_job_flagged_ready(ListMarker* out, JobQueue* q, u32 addr, u32 qwords, u32 ready) {
    marker_push_job_flagged(out, q, addr, qwords);
    queue_set_ready_count(q, ready);
    return out;
}
// @gow1 0023a2c8 @gow2 002f4c98
ListMarker* marker_push_addr2_ready(ListMarker* out, JobQueue* q, u32 addr, u32 ready) {
    marker_push_addr2(out, q, addr);
    queue_set_ready_count(q, ready);
    return out;
}
// @gow1 0023a340 @gow2 002f4d10
ListMarker* marker_push_flagged_ready(ListMarker* out, JobQueue* q, u64 word, u32 ready) {
    marker_push_flagged(out, q, word);
    queue_set_ready_count(q, ready);
    return out;
}
// @gow1 0023a3b8 @gow2 002f4d88
ListMarker* marker_push_ready(ListMarker* out, JobQueue* q, u64 word, u32 ready) {
    marker_push(out, q, word);
    queue_set_ready_count(q, ready);
    return out;
}

}  // namespace gowc::wws
