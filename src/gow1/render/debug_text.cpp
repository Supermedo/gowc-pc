// SuperMedo God of War Collection PC - decompiled GOW1: the renderer's debug text queue (see debug_text.h).
#include "gow1/render/debug_text.h"
#include "gow1/render/video.h"
#include "gowc/game.h"

#include "gow1/render/gfx.h"

extern "C" {
}

namespace gowc::render {

extern u8 g_renderer_state[];

DebugTextQueue& debug_text_queue() {
    return *reinterpret_cast<DebugTextQueue*>(g_renderer_state + GOWC_PICK(0x30d04, 0x30d3c));
}

// @gow1 0014eeac @gow2 00241de0  everything queued, scaled to the screen layout: text at (x, y); boxes flipped to y-up
// (height - y + 4) and clamped to the debug space. A queue that is empty is not reset.
void debug_text_flush() {
    DebugTextQueue& q = debug_text_queue();
    if (s32(q.count) == 0) return;
    const s32 width = s32(u32(g_video.render_w));
    const s32 height = s32(u32(g_video.render_h));
    const f32 sx = f32(s32(u32(g_gfx->layout.width))) / f32(u32(g_video.render_w));
    const f32 sy = f32(s32(u32(g_gfx->layout.height))) / f32(u32(g_video.render_h));
    for (s32 i = 0; i < s32(q.count); ++i) {
        const DebugTextEntry& e = q.entries[i];
        if (s32(e.text) >= 0) {
            gfx_draw_text(g_gfx, q.strings + s32(e.text), sx * f32(s32(e.x)), sy * f32(s32(e.y)), 0, &e.color, 0);
            continue;
        }
        const s32 x0 = s32(e.x) < 0 ? 0 : s32(e.x);
        s32 top = height - s32(e.y) + 4;
        if (top > height - 1) top = height - 1;
        s32 bottom = height - s32(e.y) - s32(e.h) + 4;
        if (bottom < 0) bottom = 0;
        s32 x1 = s32(e.x) + s32(e.w);
        if (x1 > width - 1) x1 = width - 1;
        be<f32> c0[2], c1[2];
        c0[0] = sx * f32(x0);
        c0[1] = sy * f32(top);
        c1[0] = sx * f32(x1);
        c1[1] = sy * f32(bottom);
        gfx_fill_rect(g_gfx, c0, c1, &e.color, 0, &e.color, 0);
    }
    q.count = 0;
    q.strings_used = 0;
}

}  // namespace gowc::render
