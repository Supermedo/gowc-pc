// SuperMedo God of War Collection PC - RSX: command FIFO processor, method state, semaphores/labels/reports,
// memory copies (NV0039), 2D engines, flips and the vertical blank. Rendering methods go to the active
// backend (d3d12.cpp, or the null backend below when GOWC_HEADLESS=1).
//
// The game (and its SPU programs, as C++) write RSX method words into command buffers in main memory and move
// CellGcmControl.put; this thread runs from get to put like the RSX front end did. Words are big-endian.
#ifdef _WIN32
#include <windows.h>
#else
#include <chrono>
#include <immintrin.h>
#include <sched.h>
#include <unistd.h>
#include "platform/linux_compat.h"
#endif

#include <algorithm>
#include <cmath>
#include <condition_variable>
#include <cstdlib>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>

#include "gowc/arena.h"
#include "platform/harness/harness.h"
#include "platform/rsx/gcm_state.h"
#include "platform/rsx/rsx.h"
#include "platform/settings.h"
#include "platform/window.h"
#include "platform/time.h"

#ifndef _WIN32
extern "C" void gowc_run_on_arena_stack(void (*fn)(void*), void* arg, gowc::u32 stack_bytes);
#endif

namespace gowc::rsx {

uint32_t regs[0x4000];
Backend* g_backend = nullptr;
Memory g_mem;
State g;
RsxTimes g_rsx_times;
#ifdef _WIN32
uint64_t rsx_ticks() { LARGE_INTEGER t; QueryPerformanceCounter(&t); return uint64_t(t.QuadPart); }
// PC harness: convert QPC tick delta to nanoseconds (no-op when harness is off)
static inline uint64_t rsx_ticks_to_ns(uint64_t dt) {
    static const uint64_t freq = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return uint64_t(f.QuadPart); }();
    return freq ? (dt * 1000000000ull / freq) : 0ull;
}
#else
uint64_t rsx_ticks() { return platform::timebase(); }
// PC harness: rsx_ticks() counts the timebase here (platform::timebase_freq() a second)
static inline uint64_t rsx_ticks_to_ns(uint64_t dt) {
    const uint64_t freq = platform::timebase_freq();
    return freq ? uint64_t((unsigned __int128)dt * 1000000000ull / freq) : 0ull;
}
#endif
u64 time_ns() { return platform::system_time_us() * 1000ull; }

bool headless() {
    static const bool h = [] {
        const char* vko = std::getenv("GOWC_VK_OFFSCREEN");
        if (vko && *vko && *vko != '0') return false;   // PC Linux: offscreen Vulkan GPU rendering
        const char* e = std::getenv("GOWC_HEADLESS");
        return e && *e && *e != '0';
    }();
    return h;
}

u32 dma_address(u32 handle, u32 off) {
    switch (handle) {
    case DMA_LOCAL: return g_mem.local + off;
    case DMA_MAIN: return io_to_ea(off);
    case DMA_SEMAPHORE_RW: case DMA_SEMAPHORE_R: return labels_addr() + off;
    case DMA_REPORT_LOCAL: return report_addr() + off;
    case DMA_REPORT_MAIN: return io_to_ea(MAIN_REPORT_IO + off);
    case DMA_NOTIFY_MAIN_0: return notify_addr() + off;
    }
    // logged once per distinct handle (surface setup hits handle 0 millions of times a run)
    {
        static std::mutex mx;
        static u32 seen[32];
        static u32 n_seen = 0;
        std::lock_guard<std::mutex> lk(mx);
        for (u32 i = 0; i < n_seen; ++i)
            if (seen[i] == handle) return 0;
        if (n_seen == 32) return 0;
        seen[n_seen++] = handle;
    }
    gowc::log("[rsx] unknown context DMA %08x (offset %x) (logged once per handle)\n", handle, off);
    return 0;
}

namespace {

// ---------------------------------------------------------------- game callbacks (flip / vblank / user handlers)
// On the PS3 these ran on an interrupt PPU thread, never on the RSX itself: one thread here, in order.
std::mutex g_cb_mx;
std::condition_variable g_cb_cv;
std::deque<std::pair<Handler, u32>> g_cb_q;

void queue_callback(Handler h, u32 arg) {
    if (!h) return;
    {
        std::lock_guard lk(g_cb_mx);
        g_cb_q.emplace_back(h, arg);
    }
    g_cb_cv.notify_one();
}

void callback_thread() {
#ifdef _WIN32
    SetThreadDescription(GetCurrentThread(), L"gcm callbacks");
#else
    gowc::linux_compat::set_thread_name("gcm callbacks");
#endif
    for (;;) {
        std::pair<Handler, u32> e;
        {
            std::unique_lock lk(g_cb_mx);
            g_cb_cv.wait(lk, [] { return !g_cb_q.empty(); });
            e = g_cb_q.front();
            g_cb_q.pop_front();
        }
        e.first(e.second);
    }
}

// ---------------------------------------------------------------- vblank (59.94 Hz)
#ifdef _WIN32
u32 g_vblank_seq = 0;   // WaitOnAddress target

void vblank_thread() {
    SetThreadDescription(GetCurrentThread(), L"rsx vblank");
    HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    const double period = 1001.0 / 60000.0;   // seconds
    LARGE_INTEGER f, t0;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t0);
    for (uint64_t n = 1;; n++) {
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        double due = double(n) * period - double(now.QuadPart - t0.QuadPart) / double(f.QuadPart);
        if (due > 0) {
            LARGE_INTEGER d;
            d.QuadPart = -LONGLONG(due * 1e7);
            if (timer && SetWaitableTimer(timer, &d, 0, nullptr, nullptr, FALSE)) WaitForSingleObject(timer, INFINITE);
            else Sleep(DWORD(due * 1000));
        }
        g.vblank_count++;
        __atomic_fetch_add(&g_vblank_seq, 1u, __ATOMIC_SEQ_CST);
        WakeByAddressAll(&g_vblank_seq);
        if (Handler h = g.vblank_handler.load()) queue_callback(h, 1);
    }
}

void wait_vblank() {
    u32 s = __atomic_load_n(&g_vblank_seq, __ATOMIC_SEQ_CST);
    while (__atomic_load_n(&g_vblank_seq, __ATOMIC_SEQ_CST) == s) WaitOnAddress(&g_vblank_seq, &s, sizeof s, 20);
}
#else
std::mutex g_vblank_mx;
std::condition_variable g_vblank_cv;
u32 g_vblank_seq = 0;

void vblank_thread() {
    gowc::linux_compat::set_thread_name("rsx vblank");
    using clock = std::chrono::steady_clock;
    const auto t0 = clock::now();
    constexpr double period_ns = 1001.0 / 60000.0 * 1e9;
    for (uint64_t n = 1;; n++) {
        auto due = t0 + std::chrono::nanoseconds(int64_t(double(n) * period_ns));
        std::this_thread::sleep_until(due);
        g.vblank_count++;
        {
            std::lock_guard lk(g_vblank_mx);
            g_vblank_seq++;
        }
        g_vblank_cv.notify_all();
        if (Handler h = g.vblank_handler.load()) queue_callback(h, 1);
    }
}

void wait_vblank() {
    std::unique_lock lk(g_vblank_mx);
    const u32 s = g_vblank_seq;
    g_vblank_cv.wait_for(lk, std::chrono::milliseconds(20), [&] { return g_vblank_seq != s; });
}
#endif

// ---------------------------------------------------------------- flips
// A VSYNC flip (cellGcmSetFlipMode(CELL_GCM_DISPLAY_VSYNC)) holds the RSX until the next vertical blank, so the
// command stream is never processed ahead of the display; HSYNC / immediate flips do not wait.
// GOWC_VSYNC_INTERVAL=n: a flip shows for at least n vblanks (default 1). GOWC_NO_VSYNC: never wait.
void do_flip(u32 id) {
    RsxTimer timer_(g_rsx_times.flip);
    static const bool no_vsync = std::getenv("GOWC_NO_VSYNC") != nullptr;
    static const uint64_t interval = [] {
        const char* e = std::getenv("GOWC_VSYNC_INTERVAL");
        return e ? std::max(1ull, std::strtoull(e, nullptr, 10)) : 1ull;
    }();
    static uint64_t last_flip_vblank = 0;
    // PC: GOW1's step is at least 1/60 s a frame, so HSYNC flips faster than 60 a second make the game run fast.
    // Cap them to 60 FPS: a flip waits only if no vblank passed since the last one (a late frame is not held a
    // further vblank). On by default; off for pad-script test runs; GOWC_FPS_CAP=0 off, =1 on.
    static const bool cap = [] {
        if (const char* e = std::getenv("GOWC_FPS_CAP")) return e[0] != '0';
        return !std::getenv("GOWC_PADSCRIPT") && !std::getenv("GOWC_PADFILE") && !std::getenv("GOWC_HEADLESS");
    }();
    // PC harness: track pacing wait time so rsx_ms measures render work rather than frame pacing
    const uint64_t pace_t0 = gowc::harness::enabled() ? rsx_ticks() : 0;
    // PC harness / test aid GOWC_FPS_LIMIT ("fps_limit"): no more than this many frames a second, on top of the
    // pacing below (0, the default: nothing changes)
    if (const int limit = gowc::harness::fps_limit(); limit && !gowc::harness::loading_now()) {
#ifdef _WIN32
        static LARGE_INTEGER lqf{}, lnext{};
        if (!lqf.QuadPart) QueryPerformanceFrequency(&lqf);
        const LONGLONG period = lqf.QuadPart / limit;
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        if (lnext.QuadPart - now.QuadPart > period) lnext = now;   // the limit changed or the clock jumped
        while (now.QuadPart < lnext.QuadPart) {
            if (lnext.QuadPart - now.QuadPart > lqf.QuadPart / 500) Sleep(1);
            else SwitchToThread();
            QueryPerformanceCounter(&now);
        }
        lnext.QuadPart = std::max(lnext.QuadPart + period, now.QuadPart - period);
#else
        static auto lnext = std::chrono::steady_clock::now();
        const auto period = std::chrono::nanoseconds(1000000000ll / limit);
        const auto now = std::chrono::steady_clock::now();
        if (lnext - now > period) lnext = now;
        if (now < lnext) std::this_thread::sleep_until(lnext);
        lnext = std::max(lnext + period, std::chrono::steady_clock::now() - period);
#endif
    }
    if (platform::settings::fps_unlocked()) {
#ifdef _WIN32
        // PC: unlocked frame rate (the games step by each frame's real time then; see frame_timing_update), held
        // to settings.ini's MaxFPS, by default the refresh rate of the monitor showing the window (more frames than
        // it shows only take time from the games' loading threads), twice it with VSync off
        static LARGE_INTEGER qf{}, next{};
        if (!qf.QuadPart) QueryPerformanceFrequency(&qf);
        int max = platform::settings::get(platform::settings::kMaxFps);
        if (max == 0) {
            static ULONGLONG checked = 0;
            static int refresh = 60;
            if (GetTickCount64() - checked > 2000) {   // the window may move to another monitor
                checked = GetTickCount64();
                MONITORINFOEXW mi{};
                mi.cbSize = sizeof mi;
                DEVMODEW dm{};
                dm.dmSize = sizeof dm;
                HWND w = static_cast<HWND>(platform::window::hwnd());
                if (w && GetMonitorInfoW(MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST), &mi) &&
                    EnumDisplaySettingsW(mi.szDevice, ENUM_CURRENT_SETTINGS, &dm) && dm.dmDisplayFrequency > 1)
                    refresh = int(dm.dmDisplayFrequency);
            }
            max = platform::settings::get(platform::settings::kVSync) ? refresh : refresh * 2;
        }
        if (max > 0) {
            const LONGLONG period = qf.QuadPart / max;
            LARGE_INTEGER now;
            QueryPerformanceCounter(&now);
            if (next.QuadPart - now.QuadPart > period) next = now;   // the limit changed or the clock jumped
            while (now.QuadPart < next.QuadPart) {
                if (next.QuadPart - now.QuadPart > qf.QuadPart / 500) Sleep(1);
                else SwitchToThread();
                QueryPerformanceCounter(&now);
            }
            next.QuadPart = std::max(next.QuadPart + period, now.QuadPart - period);
        }
#else
        int max = platform::settings::get(platform::settings::kMaxFps);
        if (max > 0) {
            static auto next = std::chrono::steady_clock::now();
            const auto period = std::chrono::nanoseconds(1000000000ll / max);
            const auto now = std::chrono::steady_clock::now();
            if (next - now > period) next = now;
            if (now < next) std::this_thread::sleep_until(next);
            const auto after = std::chrono::steady_clock::now();
            next = std::max(next + period, after - period);
        }
#endif
        last_flip_vblank = g.vblank_count.load();
    } else if (!no_vsync && g.flip_mode.load() == 1) {
        do wait_vblank();
        while (g.vblank_count.load() - last_flip_vblank < interval);
        last_flip_vblank = g.vblank_count.load();
    } else if (!no_vsync && cap) {
        while (g.vblank_count.load() == last_flip_vblank) wait_vblank();
        last_flip_vblank = g.vblank_count.load();
    }
    if (pace_t0) gowc::harness::on_rsx_wait_ns(rsx_ticks_to_ns(rsx_ticks() - pace_t0));
    if (g_backend) g_backend->flip(id & 7);
    g.current_display = id & 7;
    g.last_flip_time = platform::system_time_us();
    st32_rel(labels_addr() + 16 * FLIP_LABEL, 0);   // the flip is on screen (cellGcmSetWaitFlip)
    g.flip_status = 0;
    uint64_t n = ++g.flip_count;
    gowc::harness::on_flip(n);   // PC harness: track shown frames and wake wait/screenshot callers
    if (n <= 3 || (n & (n - 1)) == 0) gowc::log("[rsx] flip %llu -> buffer %u\n", (unsigned long long)n, id & 7);
    if (Handler h = g.flip_handler.load()) queue_callback(h, 1);   // head 1 (CELL_GCM_DISPLAY_HEAD_B), as the PS3 passed it
}

// ---------------------------------------------------------------- methods
enum : u32 {
    NV406E_SET_REFERENCE = 0x0050, NV406E_SET_CONTEXT_DMA_SEMAPHORE = 0x0060, NV406E_SEMAPHORE_OFFSET = 0x0064,
    NV406E_SEMAPHORE_ACQUIRE = 0x0068, NV406E_SEMAPHORE_RELEASE = 0x006C,
    NV4097_SET_CONTEXT_DMA_SEMAPHORE = 0x01A4, NV4097_SET_CONTEXT_DMA_REPORT = 0x01A8,
    NV4097_CLEAR_REPORT_VALUE = 0x17C8, NV4097_GET_REPORT = 0x1800,
    NV4097_SET_SEMAPHORE_OFFSET = 0x1D6C, NV4097_BACK_END_WRITE_SEMAPHORE_RELEASE = 0x1D70,
    NV4097_TEXTURE_READ_SEMAPHORE_RELEASE = 0x1D74,
    NV0039_SET_CONTEXT_DMA_BUFFER_IN = 0x2184, NV0039_SET_CONTEXT_DMA_BUFFER_OUT = 0x2188,
    NV0039_OFFSET_IN = 0x230C, NV0039_OFFSET_OUT = 0x2310, NV0039_PITCH_IN = 0x2314, NV0039_PITCH_OUT = 0x2318,
    NV0039_LINE_LENGTH_IN = 0x231C, NV0039_LINE_COUNT = 0x2320, NV0039_FORMAT = 0x2324, NV0039_BUFFER_NOTIFY = 0x2328,
};
#define R(m) regs[(m) >> 2]

std::atomic<u32> g_rsx_state{0}, g_rsx_wait_addr{0}, g_rsx_wait_value{0};   // diagnostics: 1 = semaphore wait
const bool g_semlog = std::getenv("GOWC_SEMLOG") != nullptr;                  // diagnostics

void sem_write(u32 a, u32 v, u32 get, const char* what) {
    if (g_semlog) gowc::log("[sem] %08x: %s %08x = %08x\n", get, what, a, v);
    st32_rel(a, v);
}

// Backend writes (GET_REPORT, BACK_END_WRITE / TEXTURE_READ semaphore releases) happen on the RSX when its
// back end has finished the preceding work, which is later than the front end (FIFO fetch) executes the
// commands after them: a host semaphore release (NV406E) that follows a report in the stream becomes visible
// first. So back-end writes are queued in order and land when the RSX would have drained: before it waits
// (semaphore acquire, jump-to-self hole), at a flip, and when the FIFO is empty. (God of War: Ascension's job
// manager depended on exactly this order; keep it.)
struct BackendWrite { u32 a, v, get; uint64_t time; bool report; const char* what; };
std::vector<BackendWrite> g_backend_writes;

void backend_flush() {
    for (auto& w : g_backend_writes) {
        if (w.report) {
            wr64(w.a, w.time);
            wr32(w.a + 8, w.v);
            st32_rel(w.a + 12, 0);
        } else {
            sem_write(w.a, w.v, w.get, w.what);
        }
    }
    g_backend_writes.clear();
}

void backend_write(const BackendWrite& w) {
    g_backend_writes.push_back(w);
    if (g_backend_writes.size() >= 256) backend_flush();
}

void sem_wait(u32 addr, u32 value, u32 get) {
    backend_flush();
    if (g_semlog) gowc::log("[sem] %08x: acquire %08x == %08x (now %08x)\n", get, addr, value, ld32_acq(addr));
    st32_rel(ctrl_addr() + 4, get);   // let the game see where we are while blocked
    g_rsx_wait_addr = addr;
    g_rsx_wait_value = value;
    g_rsx_state = 1;
    struct Done { ~Done() { g_rsx_state = 0; } } done_;
    RsxTimer timer_(g_rsx_times.sem);
    const uint64_t h_sem_t0 = gowc::harness::enabled() ? rsx_ticks() : 0;   // PC harness
    for (u32 spin = 0; ld32_acq(addr) != value; spin++) {
        if (spin < 2000) _mm_pause();
#ifdef _WIN32
        else if (spin < 2100) SwitchToThread();
        else Sleep(0);
#else
        else ::sched_yield();
#endif
    }
    if (h_sem_t0) gowc::harness::on_rsx_wait_ns(rsx_ticks_to_ns(rsx_ticks() - h_sem_t0));
}

void write_report(u32 type, u32 off) {
    u32 a = dma_address(R(NV4097_SET_CONTEXT_DMA_REPORT), off);
    if (!a) return;
    u32 value = g_backend ? g_backend->report_value(type) : 0xFFFFFFFF;
    if (g_semlog) gowc::log("[sem] report type %u -> %08x value %08x\n", type, a, value);
    backend_write({a, value, 0, time_ns(), true, "report"});
}

void m2mf_copy() {   // NV0039: linear memory to memory copy
    u32 src = dma_address(R(NV0039_SET_CONTEXT_DMA_BUFFER_IN), R(NV0039_OFFSET_IN));
    u32 dst = dma_address(R(NV0039_SET_CONTEXT_DMA_BUFFER_OUT), R(NV0039_OFFSET_OUT));
    int32_t pin = int32_t(R(NV0039_PITCH_IN)), pout = int32_t(R(NV0039_PITCH_OUT));
    u32 len = R(NV0039_LINE_LENGTH_IN), lines = R(NV0039_LINE_COUNT), fmt = R(NV0039_FORMAT);
    u32 in_inc = fmt & 0xff, out_inc = (fmt >> 8) & 0xff;
    if (!src || !dst) { gowc::log("[rsx] m2mf: bad address\n"); return; }
    if (g_backend) g_backend->before_cpu_copy(src, dst, len, lines, pin, pout);
    for (u32 l = 0; l < lines; l++) {
        u8* s = mem(u32(int64_t(src) + int64_t(pin) * l));
        u8* d = mem(u32(int64_t(dst) + int64_t(pout) * l));
        if (in_inc <= 1 && out_inc <= 1) std::memmove(d, s, len);
        else for (u32 k = 0; k < len; k++) d[k * (out_inc ? out_inc : 1)] = s[k * (in_inc ? in_inc : 1)];
    }
    if (g_backend) g_backend->after_cpu_copy(dst, len, lines, pout);
}

// ---------------------------------------------------------------- 2D engines: NV3062 surface, NV309E swizzled
// surface, NV308A image from the FIFO, NV3089 scaled image
enum : u32 {
    NV3062_SET_CONTEXT_DMA_IMAGE_DESTIN = 0x6188, NV3062_SET_COLOR_FORMAT = 0x6300, NV3062_SET_PITCH = 0x6304,
    NV3062_SET_OFFSET_DESTIN = 0x630C,
    NV309E_SET_CONTEXT_DMA_IMAGE = 0x8184, NV309E_SET_FORMAT = 0x8300, NV309E_SET_OFFSET = 0x8304,
    NV308A_SET_CONTEXT_SURFACE = 0xA19C, NV308A_SET_COLOR_FORMAT = 0xA300, NV308A_POINT = 0xA304, NV308A_SIZE_OUT = 0xA308,
    NV308A_SIZE_IN = 0xA30C, NV308A_COLOR = 0xA400, NV308A_COLOR_END = 0xA400 + 0x700 * 4,
    NV3089_SET_CONTEXT_DMA_IMAGE = 0xC184, NV3089_SET_CONTEXT_SURFACE = 0xC198, NV3089_SET_COLOR_FORMAT = 0xC300,
    NV3089_CLIP_POINT = 0xC308, NV3089_CLIP_SIZE = 0xC30C, NV3089_IMAGE_OUT_POINT = 0xC310, NV3089_IMAGE_OUT_SIZE = 0xC314,
    NV3089_DS_DX = 0xC318, NV3089_DT_DY = 0xC31C, NV3089_IMAGE_IN_SIZE = 0xC400, NV3089_IMAGE_IN_FORMAT = 0xC404,
    NV3089_IMAGE_IN_OFFSET = 0xC408, NV3089_IMAGE_IN = 0xC40C,
    CONTEXT_SURFACE2D = 0x313371C3, CONTEXT_SWIZZLE2D = 0x31337A73,
};

struct Dest2D { u32 base, pitch, bpp, lw, lh; bool swz; };

// destination of NV308A / NV3089 writes, from the bound surface object
Dest2D dest_2d(u32 surface_obj) {
    Dest2D d{};
    if (surface_obj == CONTEXT_SWIZZLE2D) {
        u32 f = R(NV309E_SET_FORMAT);
        d.base = dma_address(R(NV309E_SET_CONTEXT_DMA_IMAGE), R(NV309E_SET_OFFSET));
        d.bpp = (f & 0xffff) == 4 ? 2 : 4;   // R5G6B5 / A8R8G8B8, Y32
        d.lw = (f >> 16) & 0xff;
        d.lh = (f >> 24) & 0xff;
        d.pitch = (1u << d.lw) * d.bpp;
        d.swz = true;
    } else {
        d.base = dma_address(R(NV3062_SET_CONTEXT_DMA_IMAGE_DESTIN), R(NV3062_SET_OFFSET_DESTIN));
        d.bpp = R(NV3062_SET_COLOR_FORMAT) == 4 ? 2 : 4;   // R5G6B5 / A8R8G8B8, Y32
        d.pitch = R(NV3062_SET_PITCH) >> 16;
    }
    return d;
}

u32 morton(u32 x, u32 y, u32 lw, u32 lh) {
    u32 off = 0, bit = 0;
    for (u32 i = 0; i < std::max(lw, lh); i++) {
        if (i < lw) off |= ((x >> i) & 1) << bit++;
        if (i < lh) off |= ((y >> i) & 1) << bit++;
    }
    return off;
}

// pixel value conversions between 16-bit R5G6B5 and 32-bit A8R8G8B8
u32 to32(u32 v) {
    u32 r = (v >> 11) & 31, gg = (v >> 5) & 63, b = v & 31;
    return 0xFF000000u | ((r << 3 | r >> 2) << 16) | ((gg << 2 | gg >> 4) << 8) | (b << 3 | b >> 2);
}
u32 to16(u32 v) { return ((v >> 8) & 0xF800) | ((v >> 5) & 0x07E0) | ((v >> 3) & 0x001F); }

void put_pixel(const Dest2D& d, u32 x, u32 y, u32 v, u32 in_bpp) {
    u32 a = d.base + (d.swz ? morton(x, y, d.lw, d.lh) * d.bpp : y * d.pitch + x * d.bpp);
    if (d.bpp == 4) wr32(a, in_bpp == 4 ? v : to32(v));
    else wr16(a, u16(in_bpp == 2 ? v : to16(v)));
}

// NV308A: one FIFO word of image data (one 32-bit pixel or two 16-bit pixels, row-major over SIZE_IN)
void image_from_cpu(u32 index, u32 word) {
    Dest2D d = dest_2d(R(NV308A_SET_CONTEXT_SURFACE));
    if (!d.base) return;
    u32 fmt = R(NV308A_SET_COLOR_FORMAT);
    u32 in_bpp = (fmt == 7 || fmt == 1 || fmt == 2) ? 2 : 4;
    u32 pt = R(NV308A_POINT), out = R(NV308A_SIZE_OUT), in = R(NV308A_SIZE_IN);
    u32 px = pt & 0xffff, py = pt >> 16, ow = out & 0xffff, oh = out >> 16, iw = std::max(1u, in & 0xffff);
    u32 n = in_bpp == 2 ? 2 : 1;
    for (u32 k = 0; k < n; k++) {
        u32 p = index * n + k, x = p % iw, y = p / iw;
        if (x >= ow || y >= oh) continue;
        put_pixel(d, px + x, py + y, in_bpp == 2 ? (k ? word >> 16 : word & 0xffff) : word, in_bpp);
    }
}

// NV3089: scaled copy from an image in memory into the bound destination surface (render targets on the GPU)
void scaled_image() {
    u32 fmt = R(NV3089_SET_COLOR_FORMAT);
    u32 src_bpp = (fmt == 1 || fmt == 2 || fmt == 7) ? 2 : (fmt == 8 || fmt == 9) ? 1 : 4;
    u32 in_size = R(NV3089_IMAGE_IN_SIZE), in_fmt = R(NV3089_IMAGE_IN_FORMAT), in_pt = R(NV3089_IMAGE_IN);
    Blit b{};
    b.src = dma_address(R(NV3089_SET_CONTEXT_DMA_IMAGE), R(NV3089_IMAGE_IN_OFFSET));
    b.src_pitch = in_fmt & 0xffff;
    b.src_bpp = src_bpp;
    b.src_w = in_size & 0xffff;
    b.src_h = in_size >> 16;
    bool center = ((in_fmt >> 16) & 0xff) == 1;
    b.linear = ((in_fmt >> 24) & 0xff) == 1;
    b.du = double(int32_t(R(NV3089_DS_DX))) / (1 << 20);
    b.dv = double(int32_t(R(NV3089_DT_DY))) / (1 << 20);
    int32_t cx = int16_t(R(NV3089_CLIP_POINT) & 0xffff), cy = int16_t(R(NV3089_CLIP_POINT) >> 16);
    int32_t cw = int32_t(R(NV3089_CLIP_SIZE) & 0xffff), ch = int32_t(R(NV3089_CLIP_SIZE) >> 16);
    int32_t ox = int16_t(R(NV3089_IMAGE_OUT_POINT) & 0xffff), oy = int16_t(R(NV3089_IMAGE_OUT_POINT) >> 16);
    int32_t ow = int32_t(R(NV3089_IMAGE_OUT_SIZE) & 0xffff), oh = int32_t(R(NV3089_IMAGE_OUT_SIZE) >> 16);
    int32_t x0 = std::max({cx, ox, 0}), y0 = std::max({cy, oy, 0});
    int32_t x1 = std::min(cx + cw, ox + ow), y1 = std::min(cy + ch, oy + oh);
    if (x1 <= x0 || y1 <= y0 || !b.src || !b.src_w || !b.src_h) return;
    Dest2D d = dest_2d(R(NV3089_SET_CONTEXT_SURFACE));
    if (!d.base) return;
    b.dst = d.base;
    b.dst_pitch = d.pitch;
    b.dst_bpp = d.bpp;
    b.swizzled = d.swz;
    b.x = x0;
    b.y = y0;
    b.w = u32(x1 - x0);
    b.h = u32(y1 - y0);
    // source texel coordinate of the first output pixel; the IMAGE_IN point is 12.4 fixed
    double half = center ? 0.5 : 0.0;
    b.u0 = (in_pt & 0xffff) / 16.0 + (x0 - ox + half) * b.du - half;
    b.v0 = (in_pt >> 16) / 16.0 + (y0 - oy + half) * b.dv - half;
    if (g_semlog)
        gowc::log("[sem] scaled image %08x (%ux%u pitch %u bpp %u) -> %08x at %d,%d %ux%u\n", b.src, b.src_w, b.src_h, b.src_pitch,
                  b.src_bpp, b.dst, b.x, b.y, b.w, b.h);
    if (g_backend && g_backend->gpu_blit(b)) return;
    if (g_backend) g_backend->before_cpu_copy(b.src, b.dst, b.w * d.bpp, b.h, int32_t(b.src_pitch), int32_t(d.pitch));
    // unscaled copy between linear surfaces of one pixel size: rows move as bytes
    if (b.du == 1.0 && b.dv == 1.0 && !d.swz && src_bpp == d.bpp && b.u0 == std::floor(b.u0) && b.v0 == std::floor(b.v0) &&
        b.u0 >= 0 && b.v0 >= 0 && b.u0 + b.w <= b.src_w && b.v0 + b.h <= b.src_h) {
        for (u32 y = 0; y < b.h; y++)
            std::memmove(mem(d.base + (u32(b.y) + y) * d.pitch + u32(b.x) * d.bpp),
                         mem(b.src + (u32(b.v0) + y) * b.src_pitch + u32(b.u0) * src_bpp), size_t(b.w) * src_bpp);
    } else {
        static int cpu_logged = 0;
        if (cpu_logged < 40 && b.w * b.h >= 4096) {
            cpu_logged++;
            gowc::log("[rsx] 2D copy on the CPU: %08x (%ux%u pitch %u) -> %08x pitch %u at %d,%d %ux%u scale %g,%g\n", b.src, b.src_w,
                      b.src_h, b.src_pitch, b.dst, b.dst_pitch, b.x, b.y, b.w, b.h, b.du, b.dv);
        }
        for (u32 y = 0; y < b.h; y++)
            for (u32 x = 0; x < b.w; x++) {
                int64_t sx = std::clamp<int64_t>(int64_t(std::floor(b.u0 + x * b.du + 1e-6)), 0, b.src_w - 1);
                int64_t sy = std::clamp<int64_t>(int64_t(std::floor(b.v0 + y * b.dv + 1e-6)), 0, b.src_h - 1);
                u32 sa = b.src + u32(sy) * b.src_pitch + u32(sx) * src_bpp;
                u32 v = src_bpp == 4 ? rd32(sa) : src_bpp == 2 ? rd16(sa) : rd8(sa) * 0x01010101u;
                put_pixel(d, u32(b.x) + x, u32(b.y) + y, v, src_bpp == 1 ? 4 : src_bpp);
            }
    }
    if (g_backend) g_backend->after_cpu_copy(b.dst + u32(b.y) * d.pitch, d.pitch, b.h, int32_t(d.pitch));
}

const uint64_t g_dump_frame = [] { const char* s = std::getenv("GOWC_DUMPFRAME"); return s ? std::strtoull(s, nullptr, 10) : 0ull; }();

std::atomic<u32> g_last_m{0}, g_last_arg{0}, g_last_get{0};
std::atomic<uint64_t> g_methods{0};

void method(u32 m, u32 arg, u32 get) {
    g_last_m.store(m, std::memory_order_relaxed);
    g_last_arg.store(arg, std::memory_order_relaxed);
    g_last_get.store(get, std::memory_order_relaxed);
    g_methods.fetch_add(1, std::memory_order_relaxed);
    if (g_dump_frame && g.flip_count.load() + 1 - g_dump_frame < 2) gowc::log("[fifo] %08x: %04x = %08x\n", get, m, arg);
    u32 old = regs[m >> 2];
    regs[m >> 2] = arg;
    if (m >= NV308A_COLOR && m < NV308A_COLOR_END) {
        image_from_cpu((m - NV308A_COLOR) >> 2, arg);
        return;
    }
    switch (m) {
    case NV406E_SET_REFERENCE: st32_rel(ctrl_addr() + 8, arg); return;
    case NV406E_SEMAPHORE_ACQUIRE: {
        u32 a = dma_address(R(NV406E_SET_CONTEXT_DMA_SEMAPHORE), R(NV406E_SEMAPHORE_OFFSET));
        if (a) sem_wait(a, arg, get);
        return;
    }
    case NV406E_SEMAPHORE_RELEASE: {
        u32 a = dma_address(R(NV406E_SET_CONTEXT_DMA_SEMAPHORE), R(NV406E_SEMAPHORE_OFFSET));
        if (g_backend) g_backend->sync();
        if (a) sem_write(a, arg, get, "release");
        return;
    }
    case NV4097_BACK_END_WRITE_SEMAPHORE_RELEASE: {   // libgcm swaps bytes 0 and 2 of the value; the back end swaps them back
        u32 a = dma_address(R(NV4097_SET_CONTEXT_DMA_SEMAPHORE), R(NV4097_SET_SEMAPHORE_OFFSET));
        if (g_backend) g_backend->sync();
        if (a) backend_write({a, (arg & 0xff00ff00) | ((arg & 0xff) << 16) | ((arg >> 16) & 0xff), get, 0, false, "backend release"});
        return;
    }
    case NV4097_TEXTURE_READ_SEMAPHORE_RELEASE: {
        u32 a = dma_address(R(NV4097_SET_CONTEXT_DMA_SEMAPHORE), R(NV4097_SET_SEMAPHORE_OFFSET));
        if (g_backend) g_backend->sync();
        if (a) backend_write({a, arg, get, 0, false, "texture release"});
        return;
    }
    case NV4097_GET_REPORT: write_report(arg >> 24, arg & 0xffffff); return;
    case NV4097_CLEAR_REPORT_VALUE: if (g_backend) g_backend->clear_report(arg); return;
    case NV0039_BUFFER_NOTIFY: m2mf_copy(); return;
    case NV3089_IMAGE_IN: scaled_image(); return;
    case GCM_FLIP_COMMAND: backend_flush(); do_flip(arg); return;
    case GCM_SET_USER_COMMAND: queue_callback(g.user_handler.load(), arg); return;
    case GCM_DRIVER_QUEUE: case GCM_FLIP_HEAD: case GCM_SET_DRIVER_OBJECT: return;
    }
    if (g_backend) g_backend->method(m, arg, old);
}

// ---------------------------------------------------------------- FIFO
// diagnostics: the last 64 commands (and jumps / calls / returns) the FIFO took; dumped with the words around
// the first bad command of a run (the intermittent "bad FIFO command" of)
// the return address of the outermost CALL while the FIFO is in a called block (kNoCall: not in one); see ring_get
constexpr u32 kNoCall = 0xffffffffu;
std::atomic<u32> g_ring_get{kNoCall};

struct HistEntry { u32 get, cmd; };
HistEntry g_hist[64];
u32 g_hist_n = 0;
void dump_history(u32 get) {
    static int dumped = 0;   // the first bad command and the halt
    if (dumped == 2) return;
    dumped++;
    for (u32 i = g_hist_n >= 64 ? g_hist_n - 64 : 0; i < g_hist_n; i++)
        gowc::log("[rsx] history %08x: %08x\n", g_hist[i & 63].get, g_hist[i & 63].cmd);
    for (u32 o = get >= 0x80 ? get - 0x80 : 0; o < get + 0x40; o += 16) {
        const u32 ea = io_to_ea(o);
        if (!ea) continue;
        gowc::log("[rsx] words %08x: %08x %08x %08x %08x\n", o, rd32(ea), rd32(ea + 4), rd32(ea + 8), rd32(ea + 12));
    }
}

[[noreturn]] void halt(const char* why, u32 get, u32 cmd) {
    gowc::log("[rsx] FIFO stopped: %s (get %08x, command %08x)\n", why, get, cmd);
#ifdef _WIN32
    for (;;) Sleep(1000);
#else
    for (;;) ::sleep(1);
#endif
}

void fifo_thread() {
#ifdef _WIN32
    SetThreadDescription(GetCurrentThread(), L"rsx fifo");
#else
    gowc::linux_compat::set_thread_name("rsx fifo");
#endif
    u32 call_stack[8];
    int sp = 0;
    u32 jts_spin = 0;
    const u32 ctrl = ctrl_addr();
    uint64_t h_idle_t0 = 0;   // PC harness: FIFO idle wait start
    for (u32 idle = 0;;) {
        u32 put = ld32_acq(ctrl), get = ld32_acq(ctrl + 4);
        if (get == put) {
            if (idle == 0) {
                backend_flush();
                if (g_backend) g_backend->idle();
                if (gowc::harness::enabled()) h_idle_t0 = rsx_ticks();
            }
            if (idle < 1000) _mm_pause();
#ifdef _WIN32
            else if (idle < 1100) SwitchToThread();
            else Sleep(idle < 5000 ? 0 : 1);
#else
            else if (idle < 5000) ::sched_yield();
            else ::usleep(1000);
#endif
            idle++;
            continue;
        }
        if (h_idle_t0) {
            gowc::harness::on_rsx_wait_ns(rsx_ticks_to_ns(rsx_ticks() - h_idle_t0));
            h_idle_t0 = 0;
        }
        idle = 0;
        while (get != put) {
            u32 ea = io_to_ea(get);
            if (!ea) { dump_history(get); halt("get is not a mapped io offset", get, 0); }
            u32 cmd = ld32_acq(ea);   // pairs with the stores that fill jump-to-self holes
            if (g_dump_frame && g.flip_count.load() + 1 - g_dump_frame < 2 && ((cmd & 3) || (cmd & 0xE0000003) == 0x20000000 || (cmd >> 18 & 0x7ff) > 32))
                gowc::log("[fifo] %08x: cmd %08x\n", get, cmd);
            if ((cmd & 0xE0000003) == 0x20000000) {   // old-style jump (a jump to itself is a hole the CPU/SPU will patch)
                u32 tgt = cmd & 0x1FFFFFFC;
                if (tgt != get) g_hist[g_hist_n++ & 63] = {get, cmd};
                if (tgt == get) {
                    backend_flush();
                    uint64_t t0 = rsx_ticks();
                    st32_rel(ctrl + 4, get);
#ifdef _WIN32
                    if (++jts_spin > 2000) Sleep(0);
#else
                    if (++jts_spin > 2000) ::sched_yield();
#endif
                    const uint64_t jts_dt = rsx_ticks() - t0;
                    g_rsx_times.jts += jts_dt;
                    if (gowc::harness::enabled()) gowc::harness::on_rsx_wait_ns(rsx_ticks_to_ns(jts_dt));   // PC harness
                } else {
                    jts_spin = 0;
                }
                get = tgt;
                continue;
            }
            if ((cmd & 3) == 1) { g_hist[g_hist_n++ & 63] = {get, cmd}; get = cmd & 0xFFFFFFFC; continue; }   // jump
            if ((cmd & 3) == 2) {                                      // call
                g_hist[g_hist_n++ & 63] = {get, cmd};
                if (sp == 8) halt("call stack overflow", get, cmd);
                if (sp == 0) g_ring_get.store(get + 4, std::memory_order_release);   // published before get leaves the ring
                call_stack[sp++] = get + 4;
                get = cmd & 0xFFFFFFFC;
                continue;
            }
            if ((cmd & 0xFFFF0003) == 0x00020000) {   // return
                g_hist[g_hist_n++ & 63] = {get, cmd};
                if (!sp) halt("return without call", get, cmd);
                get = call_stack[--sp];
                if (sp == 0) {   // get back in the ring first, then the call forgotten
                    st32_rel(ctrl + 4, get);
                    g_ring_get.store(kNoCall, std::memory_order_release);
                }
                continue;
            }
            g_hist[g_hist_n++ & 63] = {get, cmd};
            u32 count = (cmd >> 18) & 0x7ff, m = cmd & 0xfffc;
            bool ni = (cmd & 0x40000000) != 0;   // non-incrementing: every argument goes to the same method
            if (cmd & 0xA0030003) {
                gowc::log("[rsx] bad FIFO command %08x at %08x\n", cmd, get);
                dump_history(get);
                get += 4;
                continue;
            }
            for (u32 i = 0; i < count; i++) {
                u32 arg = rd32(ea + 4 + 4 * i);
                method(ni ? m : (m + 4 * i) & 0xfffc, arg, get);
            }
            get += 4 + 4 * count;
            st32_rel(ctrl + 4, get);
            put = ld32_acq(ctrl);
        }
        st32_rel(ctrl + 4, get);
    }
}

void init_regs() {
    std::memset(regs, 0, sizeof regs);
    R(NV406E_SET_CONTEXT_DMA_SEMAPHORE) = DMA_SEMAPHORE_RW;
    R(NV4097_SET_CONTEXT_DMA_SEMAPHORE) = DMA_SEMAPHORE_RW;
    R(NV4097_SET_CONTEXT_DMA_REPORT) = DMA_REPORT_LOCAL;
    R(NV0039_SET_CONTEXT_DMA_BUFFER_IN) = DMA_MAIN;
    R(NV0039_SET_CONTEXT_DMA_BUFFER_OUT) = DMA_LOCAL;
    if (g_backend) g_backend->reset();
}

// The headless backend: no drawing; report values as the RSX would produce for "everything visible".
struct NullBackend final : Backend {
    const char* name() override { return "null"; }
    void method(uint32_t, uint32_t, uint32_t) override {}
    void flip(uint32_t) override {}
    uint32_t report_value(uint32_t type) override { return type == 1 ? 0x00100000 : 0; }
};

}  // namespace

Backend* create_null_backend() { return new NullBackend; }

uint64_t methods_processed() { return g_methods.load(); }

// the GCM ring callback used the bare get to decide that the FIFO had left the next segment. While the
// FIFO waits in a CALLed block (a particle job's scratch commands, a jump-to-self hole until the SPU job fills it),
// get is outside the ring but the FIFO still has to come back to the return address, so the game could write over
// unread ring words: the intermittent "bad FIFO command" (work/a_s42_fifo_gowc.log: garbage at 000c1aec, then a CALL
// into a stale block holding vertex floats). The order matters: the return address is published before get moves
// into the block, and get is read after it here.
uint32_t ring_get() {
    const u32 r = g_ring_get.load(std::memory_order_acquire);
    const u32 get = ld32_acq(ctrl_addr() + 4);
    const u32 r2 = g_ring_get.load(std::memory_order_acquire);
    if (r2 != kNoCall) return r2;
    return r != kNoCall ? r : get;
}

void where() {
    u32 put = ld32_acq(ctrl_addr()), get = ld32_acq(ctrl_addr() + 4);
    u32 ea = io_to_ea(get);
    gowc::log("[where] rsx put=%08x get=%08x cmd=%08x state=%u wait %08x==%08x (now %08x) flips=%llu\n", put, get, ea ? rd32(ea) : 0,
              g_rsx_state.load(), g_rsx_wait_addr.load(), g_rsx_wait_value.load(),
              g_rsx_wait_addr.load() ? rd32(g_rsx_wait_addr.load()) : 0, (unsigned long long)g.flip_count.load());
    gowc::log("[where] rsx last method %04x = %08x at %08x, %llu methods\n", g_last_m.load(), g_last_arg.load(), g_last_get.load(),
              (unsigned long long)g_methods.load());
}

void start() {
    bool expected = false;
    if (!g.started.compare_exchange_strong(expected, true)) return;
    if (headless() || std::getenv("GOWC_NULL_GPU")) g_backend = create_null_backend();
    else g_backend = create_d3d12_backend();   // falls back to the null backend when there is no window / device
    init_regs();
#ifdef _WIN32
    std::thread(callback_thread).detach();
#else
    // Linux: run GCM callbacks (flip/vblank/user handlers) on a low-4GB arena stack
    std::thread([] {
        gowc_run_on_arena_stack([](void*) { callback_thread(); }, nullptr, 1u << 20);
    }).detach();
#endif
    std::thread(vblank_thread).detach();
    std::thread(fifo_thread).detach();
    gowc::log("[rsx] started (backend: %s)\n", g_backend ? g_backend->name() : "none");
}

}  // namespace gowc::rsx
