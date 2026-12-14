// SuperMedo God of War Collection PC - decompiled GOW1: the subsystems main() starts after the legal screen
// (0x1bdf78 calls these in order).
#include "gow1/engine/pc_frames.h"
#include "gow1/mem/heap.h"
#include "gow1/render/video.h"
#include "gow1/engine/rb_tree.h"
#include "gow1/engine/name_hash.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/core/ps2clock.h"
#include "gow1/core/trig.h"
#include "gow1/vfs/vfs.h"
#include "gowc/arena.h"
#include "platform/harness/harness.h"
#include "platform/settings.h"
#include "platform/time.h"

#include <cstdio>
#include <cstdlib>

extern "C" {
extern gowc::u8 g_006d0858[0xc];    // frame timing
extern gowc::u8 g_0052b73c[0x20];   // frame rate
}

namespace gowc::engine {
struct C4Obj;
}
namespace gowc::game {
void scr_mirror_first_run(engine::C4Obj* o);   // game_view.cpp 0x381dcc
void scr_cloth_first_run(engine::C4Obj* o);    // cloth.cpp 0x11d88c
}

namespace gowc::engine {

// the frame stack (frame_stack_init, top_frame, current_frame): src/engine/engine/frame_stack.cpp

// @gow1 001b7160  a 0x402bc-byte heap holding 0x4000 16-byte nodes
void rb_node_pool_init() {
    RbNodePool& r = rb_nodes();
    if (r.pool) return;
    mem::Heap* previous = mem::heap_current();
    void* block = mem::heap_alloc(mem::g_root_heap.get(), 0x402bc, 8);
    mem::Heap* h = mem::heap_create(block, 0x402bc, "RB NODE Heap", 0x40);
    mem::Pool* p = mem::pool_create(h, 0x10, 0x4000, 0, 0x10);
    r.pool = p;
    r.base = (u32(uintptr_t(p->heap->lo.get())) & ~0xfu) + 0x10;
    mem::heap_set_current(previous);
}

// the frame registries (frame_find .. frame_register): src/engine/engine/frame_registry.cpp

// sine_table_init (0x135cf4): src/engine/engine/sine_table.cpp

// @gow1 001ca48c
void tweak_templates_init() { vfs::make_dir("/TweakTemplates"); }

namespace {

struct FrameTiming {
    be<u32> delta;   // 0x00 PS2 cycles / 512 since the last frame
    be<u32> last;    // 0x04
    be<u32> skip;    // 0x08 set: the next frame takes the nominal step
};
struct FrameRate {
    be<s32> divisor;      // 0x00 of 60 Hz
    be<s32> rate;         // 0x04 60 / divisor
    be<f32> nominal;      // 0x08 rate / 60
    be<s32> adaptive;     // 0x0c
    be<f32> step;         // 0x10
    be<f32> scaled_step;  // 0x14 step * scale_a * scale_b
    be<f32> scale_a;      // 0x18
    be<f32> scale_b;      // 0x1c
};
static_assert(sizeof(FrameRate) == 0x20);

// inlined: the PS2 clock in 512-cycle units, carried past 32 bits (the carry is 0x10000)
u32 clock_ticks() {
    const u32 t = u32(ps2clock::cycles() >> 9);
    auto& c = ps2clock::g_clock;
    if (u32(c.counters.a) > t) c.total_a = u64(c.total_a) + 0x10000;
    c.counters.a = t;
    return t;
}

}  // namespace

void pc_frame_step(f32 step);   // src/engine/engine/pc_options.cpp (PC: the Flash movies' clock when unlocked)
f32 pc_even_frames(f32 frames, f32 percent, f32 least);   // pc_options.cpp (PC: the step kept with the clock)
f32 g_pc_frames = 1.0f;         // PC: this frame's length in 60 Hz frames when unlocked, else 1 (gow1/engine/pc_frames.h)

// @gow1 001c23d0  the step of the frame about to run
void frame_timing_update() {
    auto& tm = *reinterpret_cast<FrameTiming*>(g_006d0858);
    auto& fr = *reinterpret_cast<FrameRate*>(g_0052b73c);
    auto& c = ps2clock::g_clock;
    u32 t = clock_ticks();
    tm.delta = t + u32(u64(c.total_a)) - u32(tm.last);
    t = clock_ticks();
    tm.last = t + u32(u64(c.total_a));
    const s32 rate = 60 / s32(fr.divisor);
    fr.rate = rate;
    const f32 rate_f = f32(rate);
    f32 step = rate_f / 60.0f;
    fr.nominal = step;
    const bool skipped = u32(tm.skip) != 0;
    // (PC test aid GOWC_FIXED_STEP=1 / PC harness "fixed_step", as GOW2's: every frame steps 1/60 s whatever its
    // wall-clock length, so a recorded or stepped run replays the same way. Off by default)
    const bool fixed = gowc::harness::fixed_step();
    if (s32(fr.adaptive) == 0 || skipped || fixed) {
        tm.skip = 0;
        // (PC harness: a fixed step at a lower shown frame rate ("fps_limit") steps the frames each shown frame
        // stands for, as the adaptive step below does for a steadily late frame, so the game keeps its speed)
        if (fixed && s32(fr.adaptive) != 0 && !skipped) {
            const f32 frames = f32(gowc::harness::fixed_step_frames());
            if (!(rate_f > frames)) step = frames / 60.0f;
        }
    } else {
        // the frame's length against a 60 Hz frame (115.2 or 96.1 units per percent), clamped to 1..4
        const f32 per = s32(render::g_video._30) == 3 ? 115.2f : 96.1f;
        f32 percent = f32(u32(tm.delta)) / per;
        f32 frames;
        if (percent > 100.0f) frames = percent < 400.0f ? percent / 100.0f : 4.0f;
        else frames = 100.0f / 100.0f;
        if (!(rate_f > frames)) step = frames / 60.0f;
        step = pc_even_frames(step * 60.0f, percent, rate_f) / 60.0f;   // PC (issue #26): pc_options.cpp
    }
    // (PC test aid GOWC_FPS_FILE=<file>, as GOW2's: every 5 frames the file's first character, 0 or 1, sets the
    // unlocked frame rate setting, so a pad-scripted run reaches a place first and then goes on unlocked)
    if (static const char* ff = std::getenv("GOWC_FPS_FILE"); ff && *ff) {
        static u32 n = 0;
        if (n++ % 5 == 0) {
            if (std::FILE* fp = std::fopen(ff, "rb")) {
                const int ch = std::fgetc(fp);
                std::fclose(fp);
                if ((ch == '0' || ch == '1') && int(platform::settings::fps_unlocked()) != ch - '0') {
                    platform::settings::set(platform::settings::kUnlockedFps, ch - '0');
                    gowc::log("fpsfile: unlocked %c\n", ch);
                }
            }
        }
    }
    // PC: with an unlocked frame rate every frame steps by its real length (1/600 .. 4/60 s), so the game keeps its
    // speed above 60 FPS (the PS3 stepped 1/60 s a frame unless the adaptive step was on and the frame was late)
    g_pc_frames = 1.0f;
    if (platform::settings::fps_unlocked() && rate == 1 && !skipped && !fixed) {
        const f32 percent = f32(u32(tm.delta)) / (s32(render::g_video._30) == 3 ? 115.2f : 96.1f);
        step = (percent < 10.0f ? 10.0f : percent > 400.0f ? 400.0f : percent) / 6000.0f;
        // (PC test aid GOWC_STEP_JITTER=<percent>: each unlocked step scaled by a random 1 +- percent/100, the
        // uneven frame times of a real PC in a scripted run)
        if (static const char* j = std::getenv("GOWC_STEP_JITTER"); j && *j) {
            static u32 seed = 12345;
            seed = seed * 1103515245u + 12345u;
            const f32 r = f32((seed >> 8) & 0xffff) / 65535.0f * 2.0f - 1.0f;
            step *= 1.0f + r * f32(std::atof(j)) / 100.0f;
        }
        g_pc_frames = step * 60.0f;
    }
    fr.step = step;
    fr.scaled_step = step * f32(fr.scale_a) * f32(fr.scale_b);
    pc_frame_step(step);
    // (PC diagnostics GOWC_TICKLOG: every 300 game frames, their wall time and the step)
    static const bool ticklog = std::getenv("GOWC_TICKLOG") != nullptr;
    if (ticklog) {
        static u64 t0 = 0, n = 0;
        static double sum = 0.0, sum_scaled = 0.0;   // the game time those frames stepped
        sum += double(f32(fr.step));
        sum_scaled += double(f32(fr.scaled_step));
        if (++n % 300 == 0) {
            const u64 now = platform::system_time_us();
            if (t0) gowc::log("[tick] 300 frames in %.0f ms, game time %.0f ms (scaled %.0f), step %.4f scaled %.4f divisor %d\n",
                              double(now - t0) / 1000.0, sum * 1000.0, sum_scaled * 1000.0,
                              double(f32(fr.step)), double(f32(fr.scaled_step)), s32(fr.divisor));
            t0 = now;
            sum = sum_scaled = 0.0;
        }
    }
}

// @gow1 001d93d4  the script object types the levels find by name
void script_types_register() {
    // SCR_Mirror's value is read through the word at 0x4d4998 (OPD 0x4e4d70); SCR_cloth's is the OPD itself
    frame_register(current_frame(), "SCR_Mirror", bfn<void(C4Obj*)>::to_addr(game::scr_mirror_first_run));
    frame_register(current_frame(), "SCR_cloth", bfn<void(C4Obj*)>::to_addr(game::scr_cloth_first_run));
}

}  // namespace gowc::engine

// pad_init (0x1c0d8c): src/engine/engine/pad.cpp
