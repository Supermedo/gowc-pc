// SuperMedo God of War Collection PC - port debug aid (not PS3 code): a heap block-chain watch.
//
// GOWC_HEAPWATCH=n walks every boundary-tag heap (not the BP mspace) every n-th game frame and checks each
// block's header, pad copy and footer. The first bad block is printed once with the block below it and,
// for both, the native call stack that allocated them (recorded only while the watch is on), so a heap
// overwrite shows which allocation ran past its end. heap_watch_check() can also be called at suspect
// writers with a label.
#ifdef _WIN32
#include <windows.h>
#else
#include <execinfo.h>
#include <cstdint>
namespace {
inline uintptr_t hw_module_base() { return 0; }
inline void hw_capture_bt(int skip, int max_n, void** out) {
    void* tmp[32];
    int cap = max_n + skip;
    if (cap > 32) cap = 32;
    int got = ::backtrace(tmp, cap);
    int k = 0;
    for (int i = skip; i < got && k < max_n; ++i) out[k++] = tmp[i];
    for (; k < max_n; ++k) out[k] = nullptr;
}
}  // namespace
#endif

#include <cstdio>
#include <cstdlib>
#include <map>
#include <unordered_map>

#include "gow1/mem/heap.h"

namespace gowc::mem {

namespace {
using W = be<u32>;
struct AllocRec {
    void* pc[7];
    u32 size;
    u32 serial;
};
std::unordered_map<u32, AllocRec>* g_recs;
u32 g_serial;
bool g_reported;
u32 g_every = [] {
    const char* e = std::getenv("GOWC_HEAPWATCH");
    return e ? u32(std::atoi(e) > 0 ? std::atoi(e) : 1) : 0u;
}();

void print_rec(const char* what, u32 blk) {
    if (!g_recs) return;
    auto it = g_recs->find(blk);
    if (it == g_recs->end()) {
        std::fprintf(stderr, "heapwatch:   %s %08x: no alloc record\n", what, blk);
        return;
    }
#ifdef _WIN32
    const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleA(nullptr));
#else
    const auto base = hw_module_base();
#endif
    std::fprintf(stderr, "heapwatch:   %s %08x: size %x serial %u (now %u) stack", what, blk, it->second.size,
                 it->second.serial, g_serial);
    for (void* p : it->second.pc)
        if (p) std::fprintf(stderr, " +%llx", static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(p) - base));
    std::fprintf(stderr, "\n");
}
// watched ranges (texture data blocks): start -> {end, tag, the header word when tagged}
struct Watched {
    u32 end, tag, hdr;
};
std::map<u32, Watched>* g_watched;
std::map<u32, u32>* g_by_tag;   // tag (texture) -> watched data
u32 g_frame;
int g_hits;

void print_stack(const char* what) {
    void* pc[10] = {};
#ifdef _WIN32
    RtlCaptureStackBackTrace(2, 10, pc, nullptr);
    const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleA(nullptr));
#else
    hw_capture_bt(2, 10, pc);
    const auto base = hw_module_base();
#endif
    std::fprintf(stderr, "heapwatch:   %s stack", what);
    for (void* p : pc)
        if (p) std::fprintf(stderr, " %llx", static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(p) - base + 0x10000000));
    std::fprintf(stderr, "\n");
}

// a watched range overlapping [lo, hi), other than one starting at skip
const std::pair<const u32, Watched>* overlap(u32 lo, u32 hi, u32 skip) {
    if (!g_watched || g_watched->empty()) return nullptr;
    auto it = g_watched->upper_bound(lo);
    if (it != g_watched->begin()) {
        auto p = std::prev(it);
        if (p->second.end > lo && p->first != skip) return &*p;
    }
    for (; it != g_watched->end() && it->first < hi; ++it)
        if (it->first != skip) return &*it;
    return nullptr;
}
}  // namespace

// keyed history: the frame and native stack of the last mark of a key (texture dtors, data tags)
struct Mark {
    u32 frame, info;
    void* pc[10];
};
std::unordered_map<u64, Mark>* g_marks;

void heap_watch_mark(u64 key, u32 info) {
    if (!g_every) return;
    if (!g_marks) g_marks = new std::unordered_map<u64, Mark>();
    Mark m{};
    m.frame = g_frame;
    m.info = info;
#ifdef _WIN32
    RtlCaptureStackBackTrace(1, 10, m.pc, nullptr);
#else
    hw_capture_bt(1, 10, m.pc);
#endif
    (*g_marks)[key] = m;
}
void heap_watch_unmark(u64 key) {
    if (g_marks) g_marks->erase(key);
}
bool heap_watch_marked(u64 key, const char* what) {
    if (!g_marks) return false;
    auto it = g_marks->find(key);
    if (it == g_marks->end()) return false;
#ifdef _WIN32
    const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleA(nullptr));
#else
    const auto base = hw_module_base();
#endif
    std::fprintf(stderr, "heapwatch:   %s: frame %u (now %u) info %08x stack", what, it->second.frame, g_frame, it->second.info);
    for (void* p : it->second.pc)
        if (p) std::fprintf(stderr, " %llx", static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(p) - base + 0x10000000));
    std::fprintf(stderr, "\n");
    return true;
}
void heap_watch_stack(const char* what) { print_stack(what); }

void heap_watch_tag(void* user, u32 size, u32 tag) {
    if (!g_every || !user) return;
    if (!g_watched) g_watched = new std::map<u32, Watched>(), g_by_tag = new std::map<u32, u32>();
    const u32 a = addr_of(user);
    if (auto bt = g_by_tag->find(tag); bt != g_by_tag->end() && bt->second != a) {   // constructed again, no dtor
        static int told = 0;
        if (told++ < 6)
            std::fprintf(stderr, "heapwatch: texture %08x constructed again (old data %08x still owned, new %08x) frame %u\n", tag,
                         bt->second, a, g_frame);
        g_watched->erase(bt->second);
    }
    (*g_by_tag)[tag] = a;
    (*g_watched)[a] = Watched{a + size, tag, u32(static_cast<const be<u32>*>(user)[-1])};
    heap_watch_mark((u64(2) << 32) | a, tag);   // data a tagged for texture tag
}

void heap_watch_untag(void* user) {
    if (!g_watched || !user) return;
    auto it = g_watched->find(addr_of(user));
    if (it == g_watched->end()) return;
    auto bt = g_by_tag->find(it->second.tag);
    if (bt != g_by_tag->end() && bt->second == it->first) g_by_tag->erase(bt);
    g_watched->erase(it);
}

// a new block / heap over [lo, hi): report a watched range inside it
void heap_watch_claim(u32 lo, u32 hi, const char* what) {
    if (!g_every || g_hits > 8) return;
    if (auto* w = overlap(lo, hi, 0)) {
        ++g_hits;
        std::fprintf(stderr, "heapwatch: %s %08x..%08x overlaps live watched data %08x..%08x tag %08x (frame %u)\n", what, lo,
                     hi, w->first, w->second.end, w->second.tag, g_frame);
        print_stack(what);
    }
}

bool heap_watch_on() { return g_every != 0; }

// the block's start (its first header word): user pointer - 4 - pad words
void heap_watch_alloc(void* user, u32 size) {
    if (!g_every || !user) return;
    if (!g_recs) g_recs = new std::unordered_map<u32, AllocRec>();
    const W* up = static_cast<const W*>(user);
    const u32 blk = addr_of(up - 1 - ((u32(up[-1]) >> 25) & 0x1f));
    {
        const u32 nw = u32(up[-1]) & kSizeMask;
        heap_watch_claim(blk, blk + nw * 4, "alloc");
    }
    AllocRec r{};
#ifdef _WIN32
    RtlCaptureStackBackTrace(1, 7, r.pc, nullptr);
#else
    hw_capture_bt(1, 7, r.pc);
#endif
    r.size = size;
    r.serial = ++g_serial;
    (*g_recs)[blk] = r;
}

void heap_watch_free(void* user) {
    if (!g_every || !user) return;
    const W* up = static_cast<const W*>(user);
    if (g_watched && g_hits <= 8) {
        const u32 blk = addr_of(up - 1 - ((u32(up[-1]) >> 25) & 0x1f));
        const u32 nw = u32(up[-1]) & kSizeMask;
        if (auto* w = overlap(blk, blk + nw * 4, addr_of(user))) {
            ++g_hits;
            std::fprintf(stderr, "heapwatch: free %08x (blk %08x size %x words) holds watched data %08x tag %08x (frame %u)\n",
                         addr_of(user), blk, nw, w->first, w->second.tag, g_frame);
            print_stack("free");
        }
        if (g_watched->count(addr_of(user)) && g_hits <= 8) {
            ++g_hits;
            std::fprintf(stderr, "heapwatch: free of watched data %08x tag %08x itself (frame %u)\n", addr_of(user),
                         (*g_watched)[addr_of(user)].tag, g_frame);
            print_stack("free-watched");
        }
    }
    if (g_by_tag && !g_by_tag->empty()) {   // a texture struct freed while its data is still watched: drop it
        const u32 blk = addr_of(up - 1 - ((u32(up[-1]) >> 25) & 0x1f));
        const u32 hi = blk + (u32(up[-1]) & kSizeMask) * 4;
        static int told = 0;
        for (auto it = g_by_tag->lower_bound(blk); it != g_by_tag->end() && it->first < hi;) {
            if (told++ < 6)
                std::fprintf(stderr, "heapwatch: texture struct %08x freed (block %08x) with data %08x still watched (frame %u)\n",
                             it->first, blk, it->second, g_frame);
            g_watched->erase(it->second);
            it = g_by_tag->erase(it);
        }
    }
    if (!g_recs) return;
    g_recs->erase(addr_of(up - 1 - ((u32(up[-1]) >> 25) & 0x1f)));
}

bool heap_watch_check(const char* where) {
    if (!g_every || g_reported) return true;
    static u32 checks = 0;
    u32 heaps = 0, blocks = 0;
    for (Heap* h = g_mem.heaps; h; h = h->next) {
        if (u32(h->magic) != kHeapMagic || is_bp_heap(h)) continue;
        ++heaps;
        W* w = h->first.get() + 1;
        W* end = h->last.get();
        W* prev = nullptr;
        while (w < end && u32(*w) != kMarker) {
            const u32 hdr = *w;
            const u32 size = hdr & kSizeMask;
            const u32 pad = (hdr & 0xc0000000) ? (hdr >> 25) & 0x1f : 0;
            const bool bad = size < 3 || w + size > end || u32(w[size - 1]) != hdr || u32(w[pad]) != hdr ||
                             (hdr & 0x80000000) != 0;
            if (bad) {
                g_reported = true;
                std::fprintf(stderr,
                             "heapwatch: BAD block at %s: heap '%s' blk %08x hdr %08x (pad word %08x) prev %08x prevhdr %08x\n",
                             where, h->name, addr_of(w), hdr, u32(w[pad]), addr_of(prev),
                             prev ? u32(*prev) : 0u);
                if (prev) {
                    const u32 ps = u32(*prev) & kSizeMask;
                    std::fprintf(stderr, "heapwatch:   prev footer %08x, words around the bad header:", u32(prev[ps - 1]));
                    for (int i = -4; i < 4; ++i) std::fprintf(stderr, " %08x", u32(w[i]));
                    std::fprintf(stderr, "\n");
                    print_rec("prev", addr_of(prev));
                }
                print_rec("bad ", addr_of(w));
                return false;
            }
            prev = w;
            w += size;
            ++blocks;
        }
    }
    if ((checks++ & 0x3fff) == 0)
        std::fprintf(stderr, "heapwatch: check %u at %s: %u heaps %u blocks ok\n", checks, where, heaps, blocks);
    return true;
}

void heap_watch_frame() {
    static u32 n = 0;
    ++g_frame;
    if (g_watched && g_hits <= 8) {
        for (auto& [a, w] : *g_watched) {
            const u32 now = static_cast<const be<u32>*>(ptr(a))[-1];
            if (now != w.hdr) {
                ++g_hits;
                std::fprintf(stderr, "heapwatch: watched data %08x tag %08x header %08x -> %08x (frame %u)\n", a, w.tag, w.hdr,
                             now, g_frame);
                w.hdr = now;
            }
            // the tag is the texture (GsTexture +0x38 = data): report when it stops pointing here
            const u32 tex_data = *ptr<be<u32>>(w.tag + 0x38);
            // (a material cache copy, gpu_duplicate, takes the pixels over and drops the owns-data flag 0x04)
            const bool owns = (*ptr<u8>(w.tag + 0x30) & 0x04) != 0;
            if (tex_data != a && w.end > a && !owns) w.end = a;   // handed over: stop watching quietly
            if (tex_data != a && w.end > a) {
                ++g_hits;
                const auto* tw = reinterpret_cast<const be<u32>*>(ptr(w.tag));
                std::fprintf(stderr,
                             "heapwatch: texture %08x data %08x -> %08x (frame %u) id %08x flags %02x; old hdr %08x, new data %s tag %08x\n",
                             w.tag, a, tex_data, g_frame, u32(tw[0]), unsigned(reinterpret_cast<const u8*>(tw)[0x30]),
                             u32(static_cast<const be<u32>*>(ptr(a))[-1]),
                             g_watched->count(tex_data) ? "watched" : "not watched",
                             g_watched->count(tex_data) ? g_watched->at(tex_data).tag : 0u);
                if (g_watched->count(tex_data)) {   // its id: the same texture copied?
                    const auto* ow = reinterpret_cast<const be<u32>*>(ptr(g_watched->at(tex_data).tag));
                    std::fprintf(stderr, "heapwatch:   that texture: id %08x data %08x\n", u32(ow[0]), u32(ow[0x38 / 4]));
                }
                w.end = a;   // report once (empty range from now on)
            }
        }
    }
    if (!g_every || g_reported) return;
    if ((n++ % g_every) != 0) return;
    char where[32];
    std::snprintf(where, sizeof where, "frame %u", n);
    heap_watch_check(where);
}

}  // namespace gowc::mem

// ---- a hardware data watchpoint on the calling thread (DR0, 4-byte writes); the vectored handler prints the
// writer's native stack for the first few hits. Port debug aid only.
namespace gowc::mem {
#ifdef _WIN32
namespace {
int g_dr_hits;
LONG CALLBACK dr_handler(EXCEPTION_POINTERS* e) {
    if (e->ExceptionRecord->ExceptionCode != EXCEPTION_SINGLE_STEP) return EXCEPTION_CONTINUE_SEARCH;
    if (!(e->ContextRecord->Dr6 & 0xf)) return EXCEPTION_CONTINUE_SEARCH;
    const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleA(nullptr));
    if (g_dr_hits++ < 6) {
        std::fprintf(stderr, "heapwatch: DR hit (dr6 %llx) rip %llx stack", static_cast<unsigned long long>(e->ContextRecord->Dr6),
                     static_cast<unsigned long long>(e->ContextRecord->Rip - base + 0x10000000));
        void* pc[12] = {};
        RtlCaptureStackBackTrace(0, 12, pc, nullptr);
        for (void* p : pc)
            if (p) std::fprintf(stderr, " %llx", static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(p) - base + 0x10000000));
        std::fprintf(stderr, "\n");
    }
    e->ContextRecord->Dr6 = 0;
    return EXCEPTION_CONTINUE_EXECUTION;
}
}  // namespace

void heap_watch_hw(u32 ps3_addr) {
    static bool installed = false;
    if (!installed) {
        AddVectoredExceptionHandler(1, dr_handler);
        installed = true;
    }
    CONTEXT c{};
    c.ContextFlags = CONTEXT_DEBUG_REGISTERS;
    HANDLE th = GetCurrentThread();
    GetThreadContext(th, &c);
    c.Dr0 = reinterpret_cast<DWORD64>(ptr(ps3_addr));
    c.Dr7 = (c.Dr7 & ~0xf0003ull) | 1ull | (1ull << 16) | (3ull << 18);   // L0, write, 4 bytes
    const BOOL ok = SetThreadContext(th, &c);
    std::fprintf(stderr, "heapwatch: DR0 on %08x (%s)\n", ps3_addr, ok ? "set" : "failed");
}
#else
void heap_watch_hw(u32 ps3_addr) {
    std::fprintf(stderr, "heapwatch: hardware watchpoint on %08x not supported on Linux\n", ps3_addr);
}
#endif
}  // namespace gowc::mem

// ---- a call through a null function pointer (rip 0) leaves no frame for the crash trace: print the return
// address the call pushed and a few more stack words that look like code addresses
namespace gowc::mem {
#ifdef _WIN32
namespace {
LONG CALLBACK null_call_handler(EXCEPTION_POINTERS* e) {
    if (e->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION || e->ContextRecord->Rip != 0)
        return EXCEPTION_CONTINUE_SEARCH;
    const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleA(nullptr));
    const auto* sp = reinterpret_cast<const uintptr_t*>(e->ContextRecord->Rsp);
    std::fprintf(stderr, "heapwatch: call to null from");
    int shown = 0;
    for (int i = 0; i < 256 && shown < 12; ++i) {
        const uintptr_t v = sp[i];
        if (v > base && v < base + 0x400000) {
            std::fprintf(stderr, " %llx", static_cast<unsigned long long>(v - base + 0x10000000));
            ++shown;
        }
    }
    std::fprintf(stderr, "\n");
    std::fflush(stderr);
    return EXCEPTION_CONTINUE_SEARCH;
}
const bool g_null_installed = [] {
    if (std::getenv("GOWC_HEAPWATCH")) AddVectoredExceptionHandler(1, null_call_handler);
    return true;
}();
}  // namespace
#endif
}  // namespace gowc::mem

// ---- GOWC_BPLOG=1: the BP heap (our mspace stand-in for the PS3's dlmalloc space). Records the native stack,
// size and frame of every live BP allocation; bp_watch_dump() prints the space's totals and every live block
// (address, size, frame, first bytes, stack). Port debug aid only.
#include "sdk/mspace.h"
namespace gowc::mem {
namespace {
struct BpRec {
    void* pc[8];
    u32 size, frame;
};
std::unordered_map<u32, BpRec>* g_bp;
const bool g_bp_on = std::getenv("GOWC_BPLOG") != nullptr;
}  // namespace

bool bp_watch_on() { return g_bp_on; }

void bp_watch_alloc(void* user, u32 size) {
    if (!g_bp_on || !user) return;
    if (!g_bp) g_bp = new std::unordered_map<u32, BpRec>();
    BpRec r{};
#ifdef _WIN32
    RtlCaptureStackBackTrace(2, 8, r.pc, nullptr);
#else
    hw_capture_bt(2, 8, r.pc);
#endif
    r.size = size;
    r.frame = g_frame;
    (*g_bp)[addr_of(user)] = r;
}

void bp_watch_free(void* user) {
    if (g_bp && user) g_bp->erase(addr_of(user));
}

void bp_watch_dump(const char* why) {
    sdk::MspaceStats st;
    sdk::mspace_stats(g_bp_mspace, &st);
    std::fprintf(stderr, "bpheap: %s (frame %u): total %u used %u in %u, free %u in %u, largest free %u\n", why, g_frame,
                 st.total, st.used_bytes, st.used_chunks, st.free_bytes, st.free_chunks, st.largest_free);
    struct Ctx {
        uintptr_t base;
#ifdef _WIN32
    } ctx{reinterpret_cast<uintptr_t>(GetModuleHandleA(nullptr))};
#else
    } ctx{hw_module_base()};
#endif
    sdk::mspace_walk(
        g_bp_mspace,
        [](void* c, u32 user, u32 size, bool used) {
            if (!used) {
                if (size >= 0x10000) std::fprintf(stderr, "bpheap:   %08x free %u\n", user, size);
                return;
            }
            char txt[17];
            const u8* b = ptr<u8>(user);
            for (int i = 0; i < 16; ++i) txt[i] = (b[i] >= 0x20 && b[i] < 0x7f) ? char(b[i]) : '.';
            txt[16] = 0;
            std::fprintf(stderr, "bpheap:   %08x used %u", user, size);
            if (g_bp) {
                auto it = g_bp->find(user);
                if (it != g_bp->end()) {
                    std::fprintf(stderr, " req %u frame %u [%s] stack", it->second.size, it->second.frame, txt);
                    for (void* p : it->second.pc)
                        if (p)
                            std::fprintf(stderr, " %llx",
                                         static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(p) -
                                                                         static_cast<Ctx*>(c)->base + 0x10000000));
                } else {
                    std::fprintf(stderr, " [%s] (no record)", txt);
                }
            }
            std::fprintf(stderr, "\n");
        },
        &ctx);
}
}  // namespace gowc::mem
