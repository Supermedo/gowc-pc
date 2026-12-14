// SuperMedo God of War Collection PC - libgcm (cellGcmSys): the PS3 system side of the RSX library.
//
// RSX local memory (256 MB) and the io mapping of main memory, the default command buffer and its callback,
// display buffers, flips, labels, reports, tiles and zcull regions. The command writers the games linked
// into themselves are in gcm_inline.h; the RSX (FIFO thread, renderer) is src/platform/rsx/.
//
// PS3 addresses are host addresses, so "offsets" are what the RSX uses: local memory offsets from the local
// base, io offsets from the io page tables (1 MB pages), exactly like the PS3.
#ifdef _WIN32
#include <windows.h>
#else
#include <sched.h>
#include <unistd.h>
#endif

#include <atomic>
#include <chrono>
#include <map>
#include <mutex>

#include "gowc/arena.h"
#include "platform/harness/harness.h"
#include "platform/rsx/gcm_state.h"
#include "platform/rsx/rsx.h"
#include "platform/pc_overlay.h"
#include "platform/rsx/upscale.h"   // PC: ups::flip_written
#include "platform/time.h"
#include "sdk/gcm_inline.h"

namespace rsx = gowc::rsx;
using namespace gowc;
using namespace gowc::ps3;

// libgcm's current context pointer (cellGcmInit stores the default context here)
extern "C" {
bep<CellGcmContextData> gCellGcmCurrentContext;   // @gow1 007fd500 @gow2 00826d5c
CellGcmContextData g_gcm_user_context;   // @gow1 007fd4f0 @gow2 00826d4c (cellGcmSetCurrentBuffer)
}

namespace gowc::gcm {
void wait_briefly() {   // libgcm's wait loops sleep 30 us; Windows sleeps 1 ms at least, so yield first
    const bool track = gowc::harness::enabled();   // PC harness: exclude FIFO wait from game_ms
    const auto t0 = track ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
    static thread_local u32 n = 0;
#ifdef _WIN32
    if (++n & 31) SwitchToThread();
    else Sleep(1);
#else
    if (++n & 31) ::sched_yield();
    else ::usleep(1000);
#endif
    if (track) {
        const auto dt = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0).count();
        if (dt > 0) gowc::harness::on_game_wait_ns(uint64_t(dt));
    }
}
}  // namespace gowc::gcm

namespace {

constexpr u32 PAGE = 0x100000;   // io page: 1 MB

struct IoMapping { u32 io, size; };
std::map<u32, IoMapping> g_io_maps;   // ea -> mapping (under rsx::g.io_mx)

struct TileInfo { u8 location, comp, bank, bound; u32 offset, size, pitch; u16 base; };
struct ZcullInfo { u32 offset, width, height, cull_start, z_format, aa_format, dir, format, sfunc, sref, smask; bool bound; };
TileInfo g_tiles[15];
ZcullInfo g_zculls[8];

bool initialized() { return rsx::g_mem.sys != 0; }
CellGcmContextData* default_ctx() { return ptr<CellGcmContextData>(rsx::g_mem.sys + rsx::SYS_CONTEXT); }
CellGcmControl* control() { return ptr<CellGcmControl>(rsx::ctrl_addr()); }
u32 io_of_ea_slot(u32 ea) { return rsx::g_mem.sys + rsx::SYS_IO_OF_EA + 2 * (ea >> 20); }
u32 ea_of_io_slot(u32 io) { return rsx::g_mem.sys + rsx::SYS_EA_OF_IO + 2 * ((io >> 20) & 511); }

void map_pages(u32 ea, u32 io, u32 size) {
    for (u32 k = 0; k < size / PAGE; k++) {
        rsx::wr16(io_of_ea_slot(ea + k * PAGE), u16((io >> 20) + k));
        rsx::wr16(ea_of_io_slot(io + k * PAGE), u16((ea >> 20) + k));
    }
}
void unmap_pages(u32 ea, u32 io, u32 size) {
    for (u32 k = 0; k < size / PAGE; k++) {
        rsx::wr16(io_of_ea_slot(ea + k * PAGE), 0xFFFF);
        rsx::wr16(ea_of_io_slot(io + k * PAGE), 0xFFFF);
    }
}
bool io_pages_free(u32 io, u32 size) {
    if (io + size > rsx::IO_SPACE || io + size < io) return false;
    for (u32 k = 0; k < size / PAGE; k++)
        if (rsx::rd16(ea_of_io_slot(io + k * PAGE)) != 0xFFFF) return false;
    return true;
}

u32 offset_of(u32 ea, bool* ok) {
    *ok = true;
    if (rsx::is_local(ea)) return ea - rsx::g_mem.local;
    u16 io = rsx::rd16(io_of_ea_slot(ea));
    if (io == 0xFFFF) {
        *ok = false;
        return 0;
    }
    return (u32(io) << 20) | (ea & (PAGE - 1));
}

// The default command buffer is a ring of 32 KB segments over [ioAddress, ioAddress + cmdSize); the first
// 4 KB belong to libgcm. When a segment is full: jump to the next one, let the RSX run up to here, and wait
// until the RSX is out of the next segment before the game writes into it.
s32 default_callback(CellGcmContextData* ctx, u32 count) {
    const u32 seg = rsx::g.segment, base = rsx::g.io_address, nseg = std::max(1u, rsx::g.cmd_size / seg);
    u32 cur = addr_of(ctx->current.get());
    if (cur < base || cur >= base + nseg * seg) {
        gowc::log("[gcm] default command buffer callback on another buffer (current %08x)\n", cur);
        return s32(CELL_GCM_ERROR_FAILURE);
    }
    if (count * 4 + 4 > seg - 0x1000) {
        gowc::log("[gcm] %u command words do not fit a segment\n", count);
        return s32(CELL_GCM_ERROR_FAILURE);
    }
    u32 k = (cur - base) / seg, next = k + 1 < nseg ? k + 1 : 0;
    u32 begin = base + next * seg + (next == 0 ? 0x1000 : 0), end = base + (next + 1) * seg - 4;
    bool ok;
    u32 begin_off = offset_of(begin, &ok), begin_off_end = offset_of(end, &ok), cur_off = offset_of(cur, &ok);
    rsx::wr32(cur, CELL_GCM_JUMP(begin_off));                    // runs once put moves past it (the next flush)
    rsx::st32_rel(rsx::ctrl_addr(), cur_off);                    // the RSX may run up to the jump
    ctx->begin = ptr<be<u32>>(begin);
    ctx->current = ptr<be<u32>>(begin);
    ctx->end = ptr<be<u32>>(end);
    for (;;) {
        u32 get = rsx::ring_get();   // (not the bare get: it may be in a CALLed block, see rsx::ring_get)
        if (get < begin_off || get > begin_off_end) break;
        gowc::gcm::wait_briefly();
    }
    return 0;
}

void write_flip(CellGcmContextData* ctx, u32 id) {
    cellGcmReserveMethodSize(ctx, 6);
    be<u32>* p = ctx->current.get();
    p[0] = CELL_GCM_METHOD(CELL_GCM_NV406E_SEMAPHORE_OFFSET, 1);   // label 1 = 1: a flip is queued
    p[1] = rsx::FLIP_LABEL << 4;
    p[2] = CELL_GCM_METHOD(CELL_GCM_NV406E_SEMAPHORE_RELEASE, 1);
    p[3] = 1u;
    p[4] = CELL_GCM_METHOD(CELL_GCM_FLIP_COMMAND, 1);              // the RSX shows it and sets label 1 = 0
    p[5] = id;
    ctx->current = p + 6;
    gowc::platform::overlay::frame_done();   // PC: the button icons the frame asked for are the ones shown
    gowc::rsx::ups::flip_written();          // PC: the cameras reported from now on are the next frame's
}

const u32 kTiledPitches[] = {0x0000, 0x0200, 0x0300, 0x0400, 0x0500, 0x0600, 0x0700, 0x0800, 0x0a00, 0x0c00, 0x0d00,
                             0x0e00, 0x1000, 0x1400, 0x1800, 0x1a00, 0x1c00, 0x2000, 0x2800, 0x3000, 0x3400, 0x3800,
                             0x4000, 0x5000, 0x6000, 0x6800, 0x7000, 0x8000, 0xa000, 0xc000, 0xd000, 0xe000, 0x10000};

}  // namespace

extern "C" {

// @sdk _cellGcmInitBody
s32 _cellGcmInitBody(bep<CellGcmContextData>* context, u32 cmdSize, u32 ioSize, void* ioAddress) {
    u32 io = addr_of(ioAddress);
    if ((io & (PAGE - 1)) || (ioSize & (PAGE - 1)) || !ioSize || ioSize > rsx::IO_SPACE) {
        gowc::log("[gcm] cellGcmInit: io %08x size %x not in 1 MB pages\n", io, ioSize);
        return s32(CELL_GCM_ERROR_FAILURE);
    }
    if (cmdSize < 0x8000 || cmdSize > ioSize) {
        gowc::log("[gcm] cellGcmInit: command buffer size %x\n", cmdSize);
        return s32(CELL_GCM_ERROR_FAILURE);
    }
    {
        std::lock_guard lk(rsx::g.io_mx);
        if (initialized()) {
            gowc::log("[gcm] cellGcmInit called again\n");
        } else {
            rsx::g_mem.local = addr_of(arena::alloc_block(rsx::LOCAL_SIZE, PAGE));
            rsx::g_mem.sys = addr_of(arena::alloc_block(rsx::SYS_SIZE, 0x10000));
            std::memset(rsx::mem(rsx::g_mem.sys + rsx::SYS_IO_OF_EA), 0xFF, 2 * 4096);
            std::memset(rsx::mem(rsx::g_mem.sys + rsx::SYS_EA_OF_IO), 0xFF, 2 * 512);
            auto* table = ptr<CellGcmOffsetTable>(rsx::g_mem.sys + rsx::SYS_OFFSET_TABLE);
            table->ioAddress = ptr<be<u16>>(rsx::g_mem.sys + rsx::SYS_IO_OF_EA);
            table->eaAddress = ptr<be<u16>>(rsx::g_mem.sys + rsx::SYS_EA_OF_IO);
        }
        map_pages(io, 0, ioSize);
        g_io_maps[io] = {0, ioSize};
        rsx::g.io_address = io;
        rsx::g.io_size = ioSize;
        rsx::g.cmd_size = cmdSize & ~(rsx::g.segment - 1);
    }
    CellGcmContextData* ctx = default_ctx();
    ctx->begin = ptr<be<u32>>(io + 0x1000);
    ctx->current = ptr<be<u32>>(io + 0x1000);
    ctx->end = ptr<be<u32>>(io + rsx::g.segment - 4);
    ctx->callback = default_callback;
    rsx::wr32(io, CELL_GCM_JUMP(0x1000));   // the RSX starts at io offset 0x1000; this is for a restart at 0
    CellGcmControl* c = control();
    c->ref = 0xFFFFFFFFu;
    rsx::st32_rel(rsx::ctrl_addr() + 4, 0x1000);   // get
    rsx::st32_rel(rsx::ctrl_addr(), 0x1000);       // put
    *context = ctx;
    gowc::log("[gcm] init: local memory %08x (%u MB), io %08x size %x at offset 0, command buffer %x, system area %08x\n",
              rsx::g_mem.local, rsx::LOCAL_REPORTED >> 20, io, ioSize, cmdSize, rsx::g_mem.sys);
    rsx::start();
    return 0;
}

// cellGcmSetDefaultCommandBuffer
// @sdk _cellGcmFunc15
void _cellGcmFunc15(bep<CellGcmContextData>* context) { *context = default_ctx(); }

// @sdk _cellGcmSetFlipCommand
void _cellGcmSetFlipCommand(CellGcmContextData* context, u32 id) { write_flip(context, id); }

// @sdk _cellGcmSetFlipCommandWithWaitLabel
void _cellGcmSetFlipCommandWithWaitLabel(CellGcmContextData* context, u32 id, u32 labelIndex, u32 labelValue) {
    cellGcmSetWaitLabel(context, u8(labelIndex), labelValue);
    write_flip(context, id);
}

// @sdk cellGcmAddressToOffset
s32 cellGcmAddressToOffset(const void* address, be<u32>* offset) {
    if (!initialized()) return s32(CELL_GCM_ERROR_FAILURE);
    bool ok;
    u32 off = offset_of(addr_of(address), &ok);
    if (!ok) return s32(CELL_GCM_ERROR_FAILURE);
    *offset = off;
    return 0;
}

// @sdk cellGcmIoOffsetToAddress
s32 cellGcmIoOffsetToAddress(u32 ioOffset, bep<void>* address) {
    if (!initialized()) return s32(CELL_GCM_ERROR_FAILURE);
    u32 ea = rsx::io_to_ea(ioOffset);
    if (!ea) return s32(CELL_GCM_ERROR_FAILURE);
    *address = ptr(ea);
    return 0;
}

// @sdk cellGcmMapEaIoAddress
s32 cellGcmMapEaIoAddress(const void* ea, u32 io, u32 size) {
    u32 a = addr_of(ea);
    if (!initialized()) return s32(CELL_GCM_ERROR_FAILURE);
    if ((a | io | size) & (PAGE - 1) || !size) return s32(CELL_GCM_ERROR_INVALID_ALIGNMENT);
    std::lock_guard lk(rsx::g.io_mx);
    if (!io_pages_free(io, size)) return s32(CELL_GCM_ERROR_FAILURE);
    map_pages(a, io, size);
    g_io_maps[a] = {io, size};
    return 0;
}

// @sdk cellGcmMapMainMemory
s32 cellGcmMapMainMemory(const void* address, u32 size, be<u32>* offset) {
    u32 a = addr_of(address);
    if (!initialized()) return s32(CELL_GCM_ERROR_FAILURE);
    if ((a | size) & (PAGE - 1) || !size) return s32(CELL_GCM_ERROR_INVALID_ALIGNMENT);
    std::lock_guard lk(rsx::g.io_mx);
    for (u32 io = 0; io + size <= rsx::MAIN_REPORT_IO; io += PAGE) {
        if (!io_pages_free(io, size)) continue;
        map_pages(a, io, size);
        g_io_maps[a] = {io, size};
        *offset = io;
        return 0;
    }
    return s32(CELL_GCM_ERROR_NO_IO_PAGE_TABLE);
}

// @sdk cellGcmUnmapEaIoAddress
s32 cellGcmUnmapEaIoAddress(const void* ea) {
    std::lock_guard lk(rsx::g.io_mx);
    auto it = g_io_maps.find(addr_of(ea));
    if (it == g_io_maps.end()) return s32(CELL_GCM_ERROR_FAILURE);
    unmap_pages(it->first, it->second.io, it->second.size);
    g_io_maps.erase(it);
    return 0;
}

// @sdk cellGcmUnmapIoAddress
s32 cellGcmUnmapIoAddress(u32 io) {
    std::lock_guard lk(rsx::g.io_mx);
    for (auto it = g_io_maps.begin(); it != g_io_maps.end(); ++it) {
        if (it->second.io != io) continue;
        unmap_pages(it->first, it->second.io, it->second.size);
        g_io_maps.erase(it);
        return 0;
    }
    return s32(CELL_GCM_ERROR_FAILURE);
}

// @sdk cellGcmGetMaxIoMapSize
u32 cellGcmGetMaxIoMapSize() {
    std::lock_guard lk(rsx::g.io_mx);
    u32 used = 0;
    for (auto& [ea, m] : g_io_maps) used += m.size;
    return used < rsx::MAIN_REPORT_IO ? rsx::MAIN_REPORT_IO - used : 0;
}

// @sdk cellGcmGetOffsetTable
void cellGcmGetOffsetTable(CellGcmOffsetTable* table) {
    if (initialized()) *table = *ptr<CellGcmOffsetTable>(rsx::g_mem.sys + rsx::SYS_OFFSET_TABLE);
}

// @sdk cellGcmGetConfiguration
void cellGcmGetConfiguration(CellGcmConfig* config) {
    config->localAddress = ptr(rsx::g_mem.local);
    config->ioAddress = ptr(rsx::g.io_address);
    config->localSize = rsx::LOCAL_REPORTED;
    config->ioSize = rsx::g.io_size;
    config->memoryFrequency = 650000000u;
    config->coreFrequency = 500000000u;
}

// @sdk cellGcmGetControlRegister
CellGcmControl* cellGcmGetControlRegister() { return initialized() ? control() : nullptr; }

// @sdk cellGcmGetLabelAddress
be<u32>* cellGcmGetLabelAddress(u8 index) { return initialized() ? ptr<be<u32>>(rsx::labels_addr() + 16u * index) : nullptr; }

// @sdk cellGcmGetReportDataAddressLocation
CellGcmReportData* cellGcmGetReportDataAddressLocation(u32 index, u32 location) {
    if (!initialized()) return nullptr;
    if (location == CELL_GCM_LOCATION_LOCAL) return index < 2048 ? ptr<CellGcmReportData>(rsx::report_addr() + 16 * index) : nullptr;
    u32 ea = rsx::io_to_ea(rsx::MAIN_REPORT_IO + 16 * index);
    return ea ? ptr<CellGcmReportData>(ea) : nullptr;
}

// @sdk cellGcmGetTimeStamp
u64 cellGcmGetTimeStamp(u32 index) { return initialized() && index < 2048 ? rsx::rd64(rsx::report_addr() + 16 * index) : 0; }

// @sdk cellGcmGetDefaultCommandWordSize
u32 cellGcmGetDefaultCommandWordSize() { return rsx::g.default_command_words; }

// @sdk cellGcmGetDefaultSegmentWordSize
u32 cellGcmGetDefaultSegmentWordSize() { return rsx::g.default_segment_words; }

// (only recorded: the default command buffer here always uses 32 KB segments)
// @sdk cellGcmSetDefaultFifoSize
s32 cellGcmSetDefaultFifoSize(u32 bufferSize, u32 segmentSize) {
    rsx::g.default_command_words = bufferSize;
    rsx::g.default_segment_words = segmentSize;
    return 0;
}

// @sdk cellGcmGetTiledPitchSize
u32 cellGcmGetTiledPitchSize(u32 size) {
    for (size_t i = 0; i + 1 < sizeof kTiledPitches / sizeof kTiledPitches[0]; i++)
        if (kTiledPitches[i] < size && size <= kTiledPitches[i + 1]) return kTiledPitches[i + 1];
    return 0;
}

// @sdk cellGcmSetDisplayBuffer
s32 cellGcmSetDisplayBuffer(u8 id, u32 offset, u32 pitch, u32 width, u32 height) {
    if (id > 7 || !initialized()) return s32(CELL_GCM_ERROR_FAILURE);
    rsx::g.display[id] = {offset, pitch, width, height};
    auto* info = ptr<CellGcmDisplayInfo>(rsx::g_mem.sys + rsx::SYS_DISPLAY_INFO) + id;
    info->offset = offset;
    info->pitch = pitch;
    info->width = width;
    info->height = height;
    gowc::log("[gcm] display buffer %u: offset %08x pitch %u %ux%u\n", id, offset, pitch, width, height);
    return 0;
}

// @sdk cellGcmGetDisplayInfo
CellGcmDisplayInfo* cellGcmGetDisplayInfo() {
    return initialized() ? ptr<CellGcmDisplayInfo>(rsx::g_mem.sys + rsx::SYS_DISPLAY_INFO) : nullptr;
}

// @sdk cellGcmGetCurrentDisplayBufferId
s32 cellGcmGetCurrentDisplayBufferId(u8* id) {
    *id = u8(rsx::g.current_display.load());
    return 0;
}

// @sdk cellGcmSetFlipMode
void cellGcmSetFlipMode(u32 mode) {
    rsx::g.flip_mode = mode;
    gowc::log("[gcm] flip mode %u (%s)\n", mode, mode == CELL_GCM_DISPLAY_VSYNC ? "vsync" : "hsync");
}

// The handlers run on the gcm callback thread (the PS3 ran them on an interrupt thread), one at a time
// @sdk cellGcmSetFlipHandler
void cellGcmSetFlipHandler(void (*handler)(u32 head)) { rsx::g.flip_handler = handler; }

// @sdk cellGcmSetVBlankHandler
void cellGcmSetVBlankHandler(void (*handler)(u32 head)) { rsx::g.vblank_handler = handler; }

// @sdk cellGcmSetUserHandler
void cellGcmSetUserHandler(void (*handler)(u32 cause)) { rsx::g.user_handler = handler; }

// @sdk cellGcmGetFlipStatus
u32 cellGcmGetFlipStatus() { return rsx::g.flip_status.load(); }

// @sdk cellGcmResetFlipStatus
void cellGcmResetFlipStatus() { rsx::g.flip_status = 1; }   // CELL_GCM_DISPLAY_FLIP_STATUS_WAITING; the next flip sets 0

// @sdk cellGcmGetVBlankCount
u64 cellGcmGetVBlankCount() { return rsx::g.vblank_count.load(); }

// @sdk cellGcmGetLastFlipTime
u64 cellGcmGetLastFlipTime() { return rsx::g.last_flip_time.load(); }

// Tiles and zcull: the RSX's memory compression / early depth reject. Rendering here does not depend on
// them; the regions are recorded (and checked like libgcm checks them).
// @sdk cellGcmSetTileInfo
s32 cellGcmSetTileInfo(u8 index, u8 location, u32 offset, u32 size, u32 pitch, u8 comp, u16 base, u8 bank) {
    if (index >= 15) return s32(CELL_GCM_ERROR_INVALID_VALUE);
    if ((offset | size) & 0xffff) return s32(CELL_GCM_ERROR_INVALID_ALIGNMENT);
    TileInfo& t = g_tiles[index];
    t = {location, comp, bank, t.bound, offset, size, pitch, base};
    gowc::log("[gcm] tile %u: location %u offset %08x size %x pitch %x comp %u\n", index, location, offset, size, pitch, comp);
    return 0;
}

// @sdk cellGcmBindTile
s32 cellGcmBindTile(u8 index) {
    if (index >= 15) return s32(CELL_GCM_ERROR_INVALID_VALUE);
    g_tiles[index].bound = 1;
    return 0;
}

// @sdk cellGcmUnbindTile
s32 cellGcmUnbindTile(u8 index) {
    if (index >= 15) return s32(CELL_GCM_ERROR_INVALID_VALUE);
    g_tiles[index].bound = 0;
    return 0;
}

// @sdk cellGcmBindZcull
s32 cellGcmBindZcull(u8 index, u32 offset, u32 width, u32 height, u32 cullStart, u32 zFormat, u32 aaFormat, u32 zCullDir,
                     u32 zCullFormat, u32 sFunc, u32 sRef, u32 sMask) {
    if (index >= 8) return s32(CELL_GCM_ERROR_INVALID_VALUE);
    if ((offset & 0xfff) || (width & 0x3f) || (height & 0x3f)) return s32(CELL_GCM_ERROR_INVALID_ALIGNMENT);
    g_zculls[index] = {offset, width, height, cullStart, zFormat, aaFormat, zCullDir, zCullFormat, sFunc, sRef, sMask, true};
    gowc::log("[gcm] zcull %u: offset %08x %ux%u\n", index, offset, width, height);
    return 0;
}

// GOW1 unbinds indices 0-14 at start: 8 and up are not zcull regions (an error, as on the PS3)
// @sdk cellGcmUnbindZcull
s32 cellGcmUnbindZcull(u8 index) {
    if (index >= 8) return s32(CELL_GCM_ERROR_INVALID_VALUE);
    g_zculls[index].bound = false;
    return 0;
}

}  // extern "C"
