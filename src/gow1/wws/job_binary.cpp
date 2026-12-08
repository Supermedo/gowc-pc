// SuperMedo God of War Collection PC - decompiled GOW1: the WWS job library's job binary registry. Each
// JobBinary handle counts a reference on its binary in a 32-entry table (header address, count, a name);
// the debug printers look a binary's name up by the 64-bit id its header encodes.
#include <cstring>

#include "gow1/wws/job_queue.h"

namespace gowc::wws {

struct BinaryEntry {
    bep<be<u32>> header;   // 0x00 the binary's header (0: free)
    be<u32> refs;          // 0x04 changed with lwarx/stwcx.
    char name[32];         // 0x08
};
GOWC_SIZE(BinaryEntry, 0x28);

BinaryEntry g_job_binaries[32];   // @gow1 007fd504 @gow2 00826d60

namespace {

// an atomic add on a big-endian word; the value before
u32 atomic_add(be<u32>* word, s32 n) {
    auto* raw = reinterpret_cast<u32*>(word);
    u32 old = __atomic_load_n(raw, __ATOMIC_SEQ_CST);
    while (!__atomic_compare_exchange_n(raw, &old, bswap(u32(bswap(old) + u32(n))), false, __ATOMIC_SEQ_CST,
                                        __ATOMIC_SEQ_CST)) {}
    return bswap(old);
}

}  // namespace

// @gow1 0023a990 @gow2 002f5360
BinaryEntry* binary_find(const be<u32>* header) {
    for (BinaryEntry& e : g_job_binaries)
        if (e.header.get() == header) return &e;
    return nullptr;
}

// @gow1 0023a9c0 @gow2 002f5390
BinaryEntry* binary_find_id(u64 id) {
    for (BinaryEntry& e : g_job_binaries)
        if (e.header && header_id(e.header.get()) == id) return &e;
    return nullptr;
}

// @gow1 0023aa30 @gow2 002f5400
BinaryEntry* binary_find_free() {
    for (BinaryEntry& e : g_job_binaries)
        if (!e.header) return &e;
    return nullptr;
}

// @gow1 0023ace8 @gow2 002f56b8
const be<u32>* binary_header_for_id(u64 id) {
    for (BinaryEntry& e : g_job_binaries)
        if (e.header && header_id(e.header.get()) == id) return e.header.get();
    return nullptr;
}

// @gow1 0023ad60 @gow2 002f5730
bool binary_name_for_id(u64 id, char* out, u32 n) {
    for (BinaryEntry& e : g_job_binaries) {
        if (e.header && header_id(e.header.get()) == id) {
            std::strncpy(out, e.name, n);
            return true;
        }
    }
    *out = 0;
    return false;
}

// a reference added (a new entry when the binary is not listed; none when the table is full)
// @gow1 0023aad8 @gow2 002f54a8
void binary_retain(be<u32>* header, const char* name) {
    if (BinaryEntry* e = binary_find(header)) {
        atomic_add(&e->refs, 1);
        return;
    }
    if (BinaryEntry* e = binary_find_free()) {
        e->header = header;
        e->refs = 1;
        std::strncpy(e->name, name ? name : "No name", 0x20);
    }
}

// @gow1 0023aa60 @gow2 002f5430
void binary_release(be<u32>* header) {
    if (!header) return;
    BinaryEntry* e = binary_find(header);
    if (!e) return;
    if (atomic_add(&e->refs, -1) == 1) e->header = nullptr;
}

// (no null check on the header: a null one counts on a free entry, as on the PS3)
// @gow1 0023ae30 @gow2 002f5800  @gow1 0023b2a0 @gow2 002f5c70
void binary_construct(JobBinary* b, be<u32>* header, u32 size, const char* name) {
    b->size = size;
    b->header = header;
    binary_retain(header, name);
}

// @gow1 0023b0c0 @gow2 002f5a90  @gow1 0023b1b0 @gow2 002f5b80
void binary_copy_construct(JobBinary* b, const JobBinary* other) {
    be<u32>* header = other->header.get();
    b->size = other->size;
    b->header = header;
    if (header) binary_retain(header, "No name");
}

// @gow1 0023abe8 @gow2 002f55b8  @gow1 0023ac68 @gow2 002f5638
void binary_destruct(JobBinary* b) { binary_release(b->header.get()); }

// @gow1 0023af40 @gow2 002f5910
JobBinary* binary_assign(JobBinary* b, const JobBinary* other) {
    binary_release(b->header.get());
    binary_copy_construct(b, other);
    return b;
}

// A real job binary: longer than its 0x30-byte header, the 0xc0dec0de magic at +0x20, the first four
// words `ila $2, (value << 2) | i` for i = 0..3 with a value not all zero, header word 11 (low 31 bits)
// 4 or 5, and the sizes at +0x14 / +0x18 multiples of 16.
// @gow1 0023a838 @gow2 002f5208
bool binary_valid(const JobBinary* b) {
    if (u32(b->size) <= 0x30) return false;
    const be<u32>* h = b->header.get();
    if (u32(h[8]) != 0xc0dec0de) return false;
    for (u32 i = 0; i < 4; ++i)
        if (ila_opcode(h[i]) != (0x42000002u | i << 7)) return false;
    if (((u32(h[0]) | u32(h[1]) | u32(h[2]) | u32(h[3])) & 0x1fffe00) == 0) return false;
    const u32 kind = u32(h[11]) & 0x7fffffff;
    if (kind <= 3 || kind >= 6) return false;
    if (u32(h[5]) & 0xf) return false;
    return (u32(h[6]) & 0xf) == 0;
}

}  // namespace gowc::wws
