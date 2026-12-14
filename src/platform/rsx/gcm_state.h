// SuperMedo God of War Collection PC - GCM/RSX internals shared by the cellGcm functions (src/sdk/gcm.cpp),
// the FIFO processor (fifo.cpp) and the renderer backends (d3d12.cpp, the null backend in fifo.cpp).
//
// PS3 addresses are host addresses (the arena and the exe image live below 4 GB at identity addresses), so
// "PS3 memory" here is plain process memory holding big-endian data. RSX local memory (256 MB) and a small
// system area (control registers, io tables, labels, reports) are blocks from gowc::arena.
#pragma once
#include <atomic>
#include <cstdint>
#include <cstring>
#include <mutex>

#include "gowc/types.h"

namespace gowc::rsx {

// ---------------------------------------------------------------- PS3 memory access (big-endian)
inline u8* mem(u32 a) { return reinterpret_cast<u8*>(static_cast<std::uintptr_t>(a)); }
inline u8 rd8(u32 a) { return *mem(a); }
inline u16 rd16(u32 a) { u16 v; std::memcpy(&v, mem(a), 2); return __builtin_bswap16(v); }
inline u32 rd32(u32 a) { u32 v; std::memcpy(&v, mem(a), 4); return __builtin_bswap32(v); }
inline u64 rd64(u32 a) { u64 v; std::memcpy(&v, mem(a), 8); return __builtin_bswap64(v); }
inline void wr8(u32 a, u8 v) { *mem(a) = v; }
inline void wr16(u32 a, u16 v) { v = __builtin_bswap16(v); std::memcpy(mem(a), &v, 2); }
inline void wr32(u32 a, u32 v) { v = __builtin_bswap32(v); std::memcpy(mem(a), &v, 4); }
inline void wr64(u32 a, u64 v) { v = __builtin_bswap64(v); std::memcpy(mem(a), &v, 8); }
// 32-bit words other processors poll (control registers, labels): acquire/release ordering
inline u32 ld32_acq(u32 a) { return __builtin_bswap32(__atomic_load_n(reinterpret_cast<u32*>(mem(a)), __ATOMIC_ACQUIRE)); }
inline void st32_rel(u32 a, u32 v) { __atomic_store_n(reinterpret_cast<u32*>(mem(a)), __builtin_bswap32(v), __ATOMIC_RELEASE); }

// ---------------------------------------------------------------- memory map
constexpr u32 LOCAL_SIZE = 0x10000000;       // RSX local memory (256 MB)
constexpr u32 LOCAL_REPORTED = 0x0F900000;   // what cellGcmGetConfiguration reports (249 MB, like the PS3)
constexpr u32 IO_SPACE = 0x20000000;         // io offsets 0 .. 512 MB map main memory in 1 MB pages
constexpr u32 SYS_SIZE = 0x200000;           // our RSX system area

// offsets inside the system area
constexpr u32 SYS_CTRL = 0x40;               // CellGcmControl { put, get, ref }
constexpr u32 SYS_CONTEXT = 0x1000;          // the default CellGcmContextData
constexpr u32 SYS_OFFSET_TABLE = 0x2000;     // CellGcmOffsetTable { ioAddress*, eaAddress* }
constexpr u32 SYS_IO_OF_EA = 0x3000;         // u16[4096] big-endian: ea >> 20 -> io >> 20 (0xFFFF = unmapped)
constexpr u32 SYS_EA_OF_IO = 0x5000;         // u16[512]  big-endian: io >> 20 -> ea >> 20
constexpr u32 SYS_DISPLAY_INFO = 0x6000;     // CellGcmDisplayInfo[8] { offset, pitch, width, height }
constexpr u32 SYS_TILE_INFO = 0x7000;        // tile regions [15] x 32 bytes (location, offset, size, pitch, comp, base, bank, bound)
constexpr u32 SYS_ZCULL_INFO = 0x8000;       // zcull regions [8] x 64 bytes
constexpr u32 SYS_REPORTS = 0x100000;        // labels [1024] x16, notify [64] x16, reports [2048] x16
constexpr u32 REPORTS_LABELS = 0, REPORTS_NOTIFY = 0x4000, REPORTS_REPORT = 0x4400, REPORTS_SIZE = 0x4400 + 2048 * 16;
constexpr u32 MAIN_REPORT_IO = 0x0E000000;   // main-memory reports live at this io offset (when the game maps it)

struct Memory {
    u32 local = 0;   // RSX local memory base (cellGcmGetConfiguration localAddress)
    u32 sys = 0;     // system area base
};
extern Memory g_mem;

inline u32 ctrl_addr() { return g_mem.sys + SYS_CTRL; }
inline u32 labels_addr() { return g_mem.sys + SYS_REPORTS + REPORTS_LABELS; }
inline u32 notify_addr() { return g_mem.sys + SYS_REPORTS + REPORTS_NOTIFY; }
inline u32 report_addr() { return g_mem.sys + SYS_REPORTS + REPORTS_REPORT; }
inline bool is_local(u32 a) { return g_mem.local && a - g_mem.local < LOCAL_SIZE; }

// context DMA handles (the values libgcm writes into the SET_CONTEXT_DMA_* methods)
constexpr u32 DMA_LOCAL = 0xFEED0000, DMA_MAIN = 0xFEED0001;
constexpr u32 DMA_SEMAPHORE_RW = 0x66606660, DMA_SEMAPHORE_R = 0x66616661;
constexpr u32 DMA_REPORT_LOCAL = 0x66626660, DMA_REPORT_MAIN = 0xBAD68000;
constexpr u32 DMA_NOTIFY_MAIN_0 = 0x6660420F;

// GCM driver methods (subchannel 7 range of the PS3 driver)
constexpr u32 GCM_FLIP_COMMAND = 0xFEAC;
constexpr u32 GCM_SET_USER_COMMAND = 0xEB00;
constexpr u32 GCM_FLIP_HEAD = 0xE920;
constexpr u32 GCM_DRIVER_QUEUE = 0xE944;
constexpr u32 GCM_SET_DRIVER_OBJECT = 0xE000;

// label the flip commands use for "flip pending" (1 = queued, 0 = shown; cellGcmSetWaitFlip waits for 0).
// Labels 0-63 belong to the system; games use 64-255.
constexpr u32 FLIP_LABEL = 1;

struct DisplayBuffer { u32 offset, pitch, width, height; };
using Handler = void (*)(u32 arg);

struct State {
    u32 io_address = 0, io_size = 0;      // default io mapping from cellGcmInit
    u32 cmd_size = 0;                     // default command buffer size
    u32 segment = 0x8000;                 // default command buffer segment (32 KB, like libgcm)
    u32 default_command_words = 0x400, default_segment_words = 0x100;   // cellGcmGet/SetDefault* values
    DisplayBuffer display[8]{};
    std::atomic<u32> flip_mode{2};        // 1 vsync, 2 hsync
    std::atomic<Handler> flip_handler{nullptr}, vblank_handler{nullptr}, user_handler{nullptr}, queue_handler{nullptr};
    std::atomic<u32> flip_status{0};      // 0 = flip done, 1 = waiting (cellGcmGetFlipStatus)
    std::atomic<u64> vblank_count{0}, last_flip_time{0}, flip_count{0};   // last_flip_time: system time (us)
    std::atomic<u32> current_display{0};
    std::atomic<bool> started{false};
    std::atomic<bool> video_configured{false};         // cellVideoOutConfigure was called (false in gamesel.exe: stays 16:9)
    std::atomic<float> base_aspect{16.0f / 9.0f};      // the video output's native aspect (cellVideoOutConfigure: 16:9 or 4:3)
    std::atomic<float> display_aspect{16.0f / 9.0f};   // the effective display aspect (4:3, 16:10, base_aspect, or ultrawide): what flips are scaled to
    std::atomic<float> game_aspect{16.0f / 9.0f};      // frame-latched display_aspect for game-thread projections/UI/crops
    std::atomic<float> game_hud_scale_x{1.0f};         // frame-latched horizontal scale for centered HUD/menu box (<= 1.0)
    std::atomic<bool> game_hud_anchor{false};          // frame-latched: anchor gameplay HUD widgets to outer screen edges
    std::mutex io_mx;
};
extern State g;

inline constexpr float kAspect4x3 = 4.0f / 3.0f;
inline constexpr float kAspect16x10 = 16.0f / 10.0f;
inline constexpr float kAspect16x9 = 16.0f / 9.0f;
// Single shared threshold for ultrawide mode (Auto snaps within 1% of 16:9 to base_aspect).
inline bool is_ultrawide(float aspect) { return aspect > kAspect16x9 + 1e-3f; }
inline float game_aspect() { return g.game_aspect.load(std::memory_order_relaxed); }
inline float game_hud_scale_x() { return g.game_hud_scale_x.load(std::memory_order_relaxed); }
inline bool hud_is_cropped() { return game_hud_scale_x() < 1.0f - 1e-3f; }
inline bool hud_anchor_enabled() { return g.game_hud_anchor.load(std::memory_order_relaxed) && hud_is_cropped(); }
float compute_display_aspect(uint32_t win_w, uint32_t win_h);   // effective gameplay/display aspect
float compute_hud_scale_x(float aspect);                        // horizontal scale for HUD/menu box inside `aspect`
bool compute_hud_anchor(float aspect);                          // true when Wide HUD corner-anchoring is active
void latch_game_aspect();                                       // latch display_aspect + hud_scale_x + hud_anchor for the next game frame

// io offset -> PS3 address (0 if unmapped)
inline u32 io_to_ea(u32 io) {
    u16 e = rd16(g_mem.sys + SYS_EA_OF_IO + 2 * ((io >> 20) & 511));
    return e == 0xFFFF ? 0 : (u32(e) << 20) | (io & 0xFFFFF);
}
// RSX offset -> PS3 address; location 0 = local, 1 = main (io)
inline u32 offset_to_ea(u32 off, u32 location) { return location == 0 ? g_mem.local + (off & (LOCAL_SIZE - 1)) : io_to_ea(off); }
u32 dma_address(u32 handle, u32 offset);   // context DMA handle + offset -> PS3 address (0 if unknown)

u64 time_ns();                    // RSX timestamp clock (reports, flip time)
void start();                     // starts the FIFO, vblank and callback threads (cellGcmInit)
bool headless();                  // GOWC_HEADLESS: no window, null backend

}  // namespace gowc::rsx
