// SuperMedo God of War Collection PC - decompiled GOW1: the legal screen's texture, found and locked at
// start-up (before the subsystems) so it can be shown while the rest loads, and the frame that shows it
// (drawn between level file pumps while the boot loads).
#include "gow1/assets/asset_handle.h"
#include "gow1/assets/asset_manager.h"
#include "gow1/core/ps2clock.h"
#include "gow1/game/std_string.h"
#include "gow1/mem/heap.h"
#include "gow1/render/debug_text.h"
#include "gow1/render/draw_context.h"
#include "gow1/render/draw_list.h"
#include "gow1/render/font.h"
#include "gow1/render/gfx.h"
#include "gow1/render/video.h"
#include "gow1/render/view.h"
#include "platform/rsx/gcm_state.h"

extern "C" {
extern gowc::be<gowc::u32> g_006d0864;   // the frame's length so far
extern gowc::u8 g_00562688[];             // the 3x4 identity
}

namespace gowc::boot {

be<u32> g_loading_no_overlay;                  // @gow1 0053b050 set: the loading frame draws only the screen
be<u32> g_loading_hidden;                      // @gow1 0053b054 set: no loading frames
be<u32> g_loading_frames;                      // @gow1 0053b058
bep<assets::AssetHandle> g_legal_screen;   // @gow1 0053b05c

namespace {

// what the legal screen is drawn with: a 2D transform and a font shader on its texture
struct ScreenQuad {
    be<f32> matrix[16];           // 0x00 identity
    be<u32> _40;
    render::FontShader shader;    // 0x44
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(ScreenQuad, shader, 0x44);
#pragma clang diagnostic pop

}  // namespace

// @gow1 000a2298  @gow1 000a2524  one loading frame: the legal screen, full screen on magenta-cleared targets
void loading_frame() {
    g_loading_frames = u32(g_loading_frames) + 1;
    if (u32(g_loading_hidden)) return;
    render::draw_context_begin_frame(render::g_draw_context);
    // the frame's length so far, on the 512-cycle clock (the clock_ticks of system_class.cpp, inlined)
    const u32 t = u32(ps2clock::cycles() >> 9);
    auto& clock = ps2clock::g_clock;
    if (u32(clock.counters.a) > t) clock.total_a = u64(clock.total_a) + 0x10000;
    clock.counters.a = t;
    g_006d0864 = t + u32(u64(clock.total_a)) - u32(gowc::render::g_video.frame_start_clock);

    render::RenderTargets targets{};
    targets.zmax = 1.0f;
    targets.viewport_mode = 1;
    render::gfx_set_targets(render::g_gfx, &targets);
    // (PC: clear black instead of PS3 magenta 0xffff00ff so pillarbox/letterbox bars around the 16:9 legal screen are black)
    render::gfx_clear(render::g_gfx, 1, 0xff000000, 1.0f, 0, 0);

    ScreenQuad q;
    render::font_shader_construct(&q.shader);
    q.shader._94 = 0;
    assets::AssetHandle* h = g_legal_screen;
    if (!h->locked) {
        assets::entry_lock(h->entry.get());
        h->locked = 1;
    }
    q.shader.texture = assets::entry_get(h->entry.get());
    for (int i = 0; i < 16; ++i) q.matrix[i] = (i % 5 == 0) ? 1.0f : 0.0f;
    const f32 aspect = render::gfx_aspect(render::g_gfx);
    if (rsx::is_ultrawide(aspect)) q.matrix[0] = rsx::kAspect16x9 / aspect;
    else if (aspect > 0.0f && aspect < rsx::kAspect16x9 - 1e-3f) q.matrix[5] = aspect / rsx::kAspect16x9;
    q.shader._98 = 0;
    q.shader._99 = 0;
    render::gfx_set_matrix(render::g_gfx, q.matrix);
    render::gfx_set_camera(render::g_gfx, reinterpret_cast<const be<f32>*>(g_00562688));
    render::draw_with_shader(render::g_draw_context, &q.shader);
    if (!u32(g_loading_no_overlay)) render::debug_text_flush();
    render::draw_context_end_frame(render::g_draw_context);
    render::draw_context_flip(render::g_draw_context);
    render::font_shader_destruct(&q.shader);
}

u32 loading_frames_off();   // main.cpp

// @gow1 000a2528  the shell is in: the legal screen kept up 360 frames (6 s) in all, then released; the loading
// frames draw only the screen from now on
void legal_screen_end() {
    if (loading_frames_off()) return;
    g_loading_no_overlay = 1;
    loading_frame();
    // PS3: `while (frames <= 359);` on a value read once (a hang if it were short; the boot's loading frames
    // have always passed 360 by now). Here the remaining frames are drawn.
    while (u32(g_loading_frames) <= 0x167) loading_frame();
    if (assets::AssetHandle* h = g_legal_screen.get()) h->vt->destroy(h);
    g_legal_screen = nullptr;
}

// @gow1 000a25c4 @gow1 000a268c (0xa268c: a tail-call thunk)
void legal_screen_load() {
    game::StdString name;
    game::construct(&name, "$/CP2/Legal_Screen/****/legalscreen720.ctxr");
    auto* h = static_cast<assets::AssetHandle*>(mem::alloc(sizeof(assets::AssetHandle)));
    assets::PackageLoader* loader = assets::g_package_loader.get();
    loader->vt->find(h, loader, &name);
    g_legal_screen = h;
    game::destruct(&name);
    if (!h->locked) {
        assets::entry_lock(h->entry.get());
        h->locked = 1;
    }
}

}  // namespace gowc::boot
