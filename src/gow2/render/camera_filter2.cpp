// SuperMedo God of War Collection PC - decompiled GOW2: the CameraFilter effect's draw (render command apply,
// g_camera_filter_vt slot 2). It clears the colour target's alpha-free channels first (gfx_clear flags 2), runs the
// effect gate (keys give the tint, filter_tint_from_keys2 0x42d3d0; with no keys an enabled filter's tint is reset), then draws the
// tint as the fog-only resolve strip over the target: layered when its three colours differ.
#include "gow1/render/gfx.h"
#include "gow1/render/video.h"
#include "gow2/render/effects.h"

extern "C" {
extern gowc::be<gowc::u32> g_008223e4;   // the "everything paused" flag (GOW1 0x6d03ec)
}

namespace gowc::render {

struct FilterTint;
u32 filter_tint_from_keys2(FilterTint* out, EffectKey* keys);   // 0x42d3d0 (fog_packets2.cpp)
void fog_resolve_draw(u8 layered, s32 mode, void* split_arg, const be<f32>* colors);   // draw_system_b.cpp 0x24463c

namespace {
bool same4(const be<f32>* a, const be<f32>* b) {
    return f32(b[0]) == f32(a[0]) && f32(b[1]) == f32(a[1]) && f32(b[2]) == f32(a[2]) && f32(a[3]) == f32(b[3]);
}
}  // namespace

// @gow2 002c766c  the CameraFilter command's apply. Unpaused, the second list's ramps run; on a later call in the
// same frame (+0x30 = the video frame) the keys set the tint and enable it; otherwise an enabled filter gets its
// tint zeroed (blend 0, 0.5, 1, mode 0) and is disabled; with neither, the keys are dropped, the pending bits
// cleared and the vtable's slot 3 called (all three other paths drop the keys and clear the bits instead).
void camera_filter_apply2(RenderCmd* cmd, View* view) {
    auto* f = static_cast<CameraFilter*>(cmd);
    gfx_clear(g_gfx.get(), 2, 0xff000000u, 1.0f, 0, 0);
    bool dropped = false;
    if (u32(g_008223e4) == 0) {
        render_effect_ramps2(f);
        bool done = false;
        if (u32(f->_30) == u32(g_video.frame)) {
            if (EffectKey* k = f->keys.get()) {
                filter_tint_from_keys2(reinterpret_cast<FilterTint*>(reinterpret_cast<u8*>(f) + 0x40), k);   // (+0x40: the block's head, then the tint)
                f->enabled = 1;
                done = true;
            }
        } else {
            f->_30 = u32(g_video.frame);
        }
        if (!done && f->enabled) {
            for (auto& row : f->tint.color)
                for (auto& c : row) c = 0.0f;
            f->tint._80 = 0.0f;
            f->tint._84 = 0.5f;
            f->tint._88 = 1.0f;
            f->tint._8c = 0;
            f->enabled = 0;
            done = true;
        }
        if (!done) {
            render_effect_keys_clear(f);
            f->flags = u32(f->flags) & ~6u;
            f->vt->pending(f);   // (view in r4 too)
            dropped = true;
        }
    }
    if (!dropped) {
        render_effect_keys_clear(f);
        f->flags = u32(f->flags) & ~6u;
    }
    (void)view;
    const be<f32>* c = f->tint.color[0];
    const bool flat = same4(c, f->tint.color[1]) && same4(c, f->tint.color[2]);
    fog_resolve_draw(flat ? 0 : 1, s32(u32(f->tint._8c)), &f->tint._80, c);
}

}  // namespace gowc::render
