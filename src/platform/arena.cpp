// SuperMedo God of War Collection PC: game memory arena and fatal/log helpers.
//
// At startup the arena reserves every large free address range below 4 GB (Windows places its own heaps
// and some DLLs there, so the free space is fragmented). Blocks are committed on demand.
#include "gowc/arena.h"
#include "platform/crash_report.h"
#include "platform/data_dir.h"
#include "platform/exit_trace.h"
#include "platform/harness/harness.h"
#include "platform/window.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <algorithm>
#include <cerrno>
#include <cstring>
#include <sys/mman.h>
#include <unistd.h>
#endif

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <mutex>
#include <vector>

namespace gowc {

static FILE* g_log;

void log(const char* fmt, ...) {
    if (!g_log) {
        const std::filesystem::path& data = data_dir::launcher_data();   // (empty: the working directory, as always)
#ifdef _WIN32
        g_log = _wfopen((data / L"gowc.log").c_str(), L"w");
#else
        g_log = std::fopen((data / "gowc.log").c_str(), "w");
#endif
    }
    va_list ap;
    va_start(ap, fmt);
    // PC harness: also feed log lines to the in-memory rings for log_tail and the crash report
    if (harness::enabled() || platform::crash_report::wanted()) {
        char buf[2048];
        va_list ap2;
        va_copy(ap2, ap);
        const int n = std::vsnprintf(buf, sizeof buf, fmt, ap);
        if (n >= 0 && size_t(n) < sizeof buf) {
            if (g_log) {
                std::fwrite(buf, 1, size_t(n), g_log);
                std::fflush(g_log);
            }
            harness::on_log(buf);
            platform::crash_report::on_log(buf);
        } else if (n >= 0) {
            std::vector<char> big(size_t(n) + 1);
            std::vsnprintf(big.data(), big.size(), fmt, ap2);
            if (g_log) {
                std::fwrite(big.data(), 1, size_t(n), g_log);
                std::fflush(g_log);
            }
            harness::on_log(big.data());
            platform::crash_report::on_log(big.data());
        }
        va_end(ap2);
    } else if (g_log) {
        std::vfprintf(g_log, fmt, ap);
        std::fflush(g_log);
    }
    va_end(ap);
}

void fatal(const char* fmt, ...) {
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    log("FATAL: %s\n", buf);
    std::fprintf(stderr, "FATAL: %s\n", buf);
    platform::exit_trace::note(buf);
#ifdef _WIN32
    // (no box headless, nor in an off-screen harness run: PC harness GOWC_OFFSCREEN, see window::offscreen())
    if (!std::getenv("GOWC_HEADLESS") && !platform::window::offscreen())
        MessageBoxA(nullptr, buf, "God of War Collection - fatal error", MB_ICONERROR);
    ExitProcess(1);
#else
    std::_Exit(1);
#endif
}

void not_decompiled(u32 ps3_addr) {
    fatal("function %08x is not decompiled yet", ps3_addr);
}

void not_implemented(const char* ps3_function) {
    fatal("PS3 system function %s is not implemented yet", ps3_function);
}

void fatal_pointer_above_4g(const void* p) {
    fatal("pointer %p does not fit a 32-bit game address (allocate it from the arena)", p);
}

namespace arena {

static std::mutex g_lock;
static std::map<std::uintptr_t, std::uintptr_t> g_free;   // start -> size (coalesced within a region)
static std::map<std::uintptr_t, std::uintptr_t> g_used;   // start -> size
static std::vector<std::pair<std::uintptr_t, std::uintptr_t>> g_regions;   // reserved ranges
static std::uintptr_t g_total;

void init() {
    platform::exit_trace::install();
    // keep the first 64 MB and the last 16 MB below 4 GB for the system
    constexpr std::uintptr_t hi = 0xff000000, kMin = 64u << 20;
#ifdef _WIN32
    constexpr std::uintptr_t lo = 0x04000000;
    std::uintptr_t a = lo;
    while (a < hi) {
        MEMORY_BASIC_INFORMATION mi;
        if (!VirtualQuery(reinterpret_cast<void*>(a), &mi, sizeof mi)) break;
        std::uintptr_t s = reinterpret_cast<std::uintptr_t>(mi.BaseAddress);
        std::uintptr_t e = s + mi.RegionSize;
        if (e > hi) e = hi;
        if (mi.State == MEM_FREE) {
            std::uintptr_t rs = (std::max(s, a) + 0xffff) & ~std::uintptr_t(0xffff);
            std::uintptr_t re = e & ~std::uintptr_t(0xffff);
            if (re > rs && re - rs >= kMin &&
                VirtualAlloc(reinterpret_cast<void*>(rs), re - rs, MEM_RESERVE, PAGE_READWRITE)) {
                g_regions.emplace_back(rs, re - rs);
                g_free[rs] = re - rs;
                g_total += re - rs;
            }
        }
        a = e;
    }
#else
    // Leave 64 MB above current brk so glibc malloc has headroom while reserving low-4GB virtual space.
    const std::uintptr_t brk_end = reinterpret_cast<std::uintptr_t>(::sbrk(0));
    const std::uintptr_t lo = std::max<std::uintptr_t>(0x08000000u, (brk_end + (64u << 20) + 0xffffu) & ~std::uintptr_t(0xffff));
    std::vector<std::pair<std::uintptr_t, std::uintptr_t>> mapped;
    if (FILE* f = std::fopen("/proc/self/maps", "r")) {
        char line[512];
        while (std::fgets(line, sizeof line, f)) {
            unsigned long long s = 0, e = 0;
            if (std::sscanf(line, "%llx-%llx", &s, &e) == 2 && e > lo && s < hi)
                mapped.emplace_back(std::uintptr_t(s), std::uintptr_t(e));
        }
        std::fclose(f);
    }
    std::sort(mapped.begin(), mapped.end());
    auto try_reserve = [&](std::uintptr_t s, std::uintptr_t e) {
        std::uintptr_t rs = (s + 0xffffu) & ~std::uintptr_t(0xffff);
        std::uintptr_t re = e & ~std::uintptr_t(0xffff);
        if (re <= rs || re - rs < kMin) return;
        // Reserve in chunks if a single gap is huge so a partial conflict doesn't lose everything
        void* p = ::mmap(reinterpret_cast<void*>(rs), re - rs, PROT_NONE,
                         MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE | MAP_FIXED_NOREPLACE, -1, 0);
        if (p != MAP_FAILED) {
            g_regions.emplace_back(rs, re - rs);
            g_free[rs] = re - rs;
            g_total += re - rs;
        }
    };
    std::uintptr_t cur = lo;
    for (auto& m : mapped) {
        if (m.first > cur) try_reserve(cur, std::min(m.first, hi));
        if (m.second > cur) cur = m.second;
        if (cur >= hi) break;
    }
    if (cur < hi) try_reserve(cur, hi);
#endif
    if (g_total < (1024u << 20)) fatal("only %llu MB of address space free below 4 GB", (unsigned long long)(g_total >> 20));
    for (auto& r : g_regions) log("[arena] %08llx-%08llx\n", (unsigned long long)r.first, (unsigned long long)(r.first + r.second));
}

void* alloc_block(u32 size, u32 align) {
    std::lock_guard lk(g_lock);
    std::uintptr_t need = (std::uintptr_t(size) + 0xffff) & ~std::uintptr_t(0xffff);
    if (align < 0x10000) align = 0x10000;
    for (auto it = g_free.begin(); it != g_free.end(); ++it) {
        std::uintptr_t s = (it->first + align - 1) & ~std::uintptr_t(align - 1);
        if (s + need > it->first + it->second) continue;
        std::uintptr_t fs = it->first, fz = it->second;
        g_free.erase(it);
        if (s > fs) g_free[fs] = s - fs;
        if (s + need < fs + fz) g_free[s + need] = fs + fz - (s + need);
#ifdef _WIN32
        if (!VirtualAlloc(reinterpret_cast<void*>(s), need, MEM_COMMIT, PAGE_READWRITE))
            fatal("arena commit of %u bytes failed (error %lu)", size, GetLastError());
#else
        if (::mprotect(reinterpret_cast<void*>(s), need, PROT_READ | PROT_WRITE) != 0)
            fatal("arena commit of %u bytes failed (errno %d: %s)", size, errno, std::strerror(errno));
#endif
        g_used[s] = need;
        // the game keeps flags in bit 31 of some pointers (the rb-tree nodes' red bit, ...): the PS3 never had
        // a game address at or above 2 GB. Log the first blocks that land there.
        static int high_logged = 0;
        if (s + need > 0x80000000u && high_logged < 4) {
            ++high_logged;
            std::uintptr_t used = 0;
            for (auto& u : g_used) used += u.second;
            log("[arena] block %08llx (%u bytes) above 2 GB; %llu MB in use\n", (unsigned long long)s, size,
                (unsigned long long)(used >> 20));
        }
        return reinterpret_cast<void*>(s);
    }
    fatal("game arena exhausted (request %u bytes)", size);
}

static bool same_region(std::uintptr_t a, std::uintptr_t b) {
    for (auto& r : g_regions)
        if (a >= r.first && a < r.first + r.second) return b >= r.first && b < r.first + r.second;
    return false;
}

void free_block(void* p) {
    if (!p) return;
    std::lock_guard lk(g_lock);
    auto it = g_used.find(reinterpret_cast<std::uintptr_t>(p));
    if (it == g_used.end()) fatal("free_block: %p is not an arena block", p);
    std::uintptr_t s = it->first, z = it->second;
    g_used.erase(it);
#ifdef _WIN32
    VirtualFree(p, z, MEM_DECOMMIT);
#else
    ::madvise(p, z, MADV_DONTNEED);
    ::mprotect(p, z, PROT_NONE);
#endif
    auto n = g_free.emplace(s, z).first;
    auto next = std::next(n);
    if (next != g_free.end() && n->first + n->second == next->first && same_region(n->first, next->first)) {
        n->second += next->second;
        g_free.erase(next);
    }
    if (n != g_free.begin()) {
        auto prev = std::prev(n);
        if (prev->first + prev->second == n->first && same_region(prev->first, n->first)) {
            prev->second += n->second;
            g_free.erase(n);
        }
    }
}

bool contains(const void* p) {
    auto v = reinterpret_cast<std::uintptr_t>(p);
    for (auto& r : g_regions)
        if (v >= r.first && v < r.first + r.second) return true;
    return false;
}

}  // namespace arena
}  // namespace gowc
