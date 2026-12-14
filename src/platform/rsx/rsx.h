// SuperMedo God of War Collection PC - RSX: method register file and the renderer backend interface.
// fifo.cpp consumes the command buffer (FIFO) the game writes, handles the host-side methods (semaphores,
// labels, reports, flips, memory copies, 2D) and forwards everything else to the active backend.
#pragma once
#include <cstdint>

namespace gowc::rsx {

extern uint32_t regs[0x4000];   // method registers, indexed by (method & 0xfffc) >> 2

// RSX thread time per category (QueryPerformanceCounter ticks), reported with the frame rate (diagnostics)
struct RsxTimes { uint64_t sem = 0, jts = 0, flip = 0, draw = 0, phase[9] = {}, idx_hit = 0, idx_miss = 0; };   // phase: draw() steps (d3d12.cpp)
extern RsxTimes g_rsx_times;
uint64_t rsx_ticks();
struct RsxTimer {
    uint64_t& acc;
    uint64_t t0;
    explicit RsxTimer(uint64_t& a) : acc(a), t0(rsx_ticks()) {}
    ~RsxTimer() { acc += rsx_ticks() - t0; }
};

// one NV3089 scaled-image transfer, resolved to addresses (rectangles in pixels)
struct Blit {
    uint32_t src, src_pitch, src_bpp, src_w, src_h;   // image in: base address (texel 0,0), size
    double u0, v0, du, dv;                            // source texel coordinate at the first output pixel, step per pixel
    uint32_t dst, dst_pitch, dst_bpp;                 // destination surface base (pixel 0,0)
    int32_t x, y; uint32_t w, h;                      // output rectangle (already clipped)
    bool swizzled;                                    // destination is an NV309E swizzled surface
    bool linear;                                      // bilinear filtering requested
};

struct Backend {
    virtual ~Backend() = default;
    virtual const char* name() = 0;
    virtual void reset() {}
    virtual void method(uint32_t m, uint32_t arg, uint32_t old) = 0;   // every method not handled by the FIFO core
    virtual void flip(uint32_t display_id) = 0;
    virtual void sync() {}                                             // before a semaphore release: finish pending GPU writes
    virtual void idle() {}                                             // FIFO ran dry
    virtual uint32_t report_value(uint32_t type) { (void)type; return 0xFFFFFFFF; }
    virtual void clear_report(uint32_t type) { (void)type; }
    // NV0039 copies and CPU-side 2D writes: the backend writes back / invalidates what overlaps
    virtual void before_cpu_copy(uint32_t src, uint32_t dst, uint32_t len, uint32_t lines, int32_t pin, int32_t pout) {
        (void)src; (void)dst; (void)len; (void)lines; (void)pin; (void)pout; }
    virtual void after_cpu_copy(uint32_t dst, uint32_t len, uint32_t lines, int32_t pout) { (void)dst; (void)len; (void)lines; (void)pout; }
    virtual bool gpu_blit(const Blit& b) { (void)b; return false; }   // true: done on the GPU (the source is a render target)
};

extern Backend* g_backend;
Backend* create_d3d12_backend();   // d3d12.cpp (needs the window)
Backend* create_vulkan_backend();  // vulkan.cpp (optional Vulkan 1.3 backend; returns null if unavailable)
bool vulkan_available();           // true when vulkan-1.dll and shaderc_shared.dll / libshaderc_shared.dll load
Backend* create_null_backend();    // fifo.cpp: methods are recorded, nothing is drawn

// The FIFO thread's progress, for tests and diagnostics.
uint64_t methods_processed();
void where();   // logs the FIFO position and what the RSX is waiting for
// Where the FIFO is in the command stream the game writes: its get, or while it runs a CALLed block (a main-memory
// buffer outside the ring) the return address of the outermost call: the ring words from there on are not done yet.
uint32_t ring_get();

}  // namespace gowc::rsx
