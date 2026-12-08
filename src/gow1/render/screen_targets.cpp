// SuperMedo God of War Collection PC - decompiled GOW1: the screen-sized render targets the renderer keeps
// in its state block (R+0x30350 and R+0x30764..0x3077c): the main colour/depth pair (antialiased and
// not), two full-size buffers, a quarter-size one, and four levels of half-sized blur buffers.
#include <initializer_list>

#include "gow1/render/gfx.h"

extern "C" gowc::u8 g_00753180[];   // a renderer block (shader_hashes.cpp): the scene target first

namespace gowc::render {

extern u8 g_renderer_state[0x134980];

namespace {

template <class T>
bep<T>& slot(u32 off) { return *reinterpret_cast<bep<T>*>(g_renderer_state + off); }

// the blur chain: buffers per level and the size divisor of each level
const u32 kBlurCounts[4] = {2, 2, 2, 2};     // @gow1 00478180 @gow2 004be610
const u32 kBlurDivisors[4] = {2, 4, 8, 16};  // @gow1 00478190

// the size set the renderer draws at (Gfx::_034 picks render, title-safe or UI sizes)
s32 screen_width(const Gfx* g) { return s32((&g->layout.width)[u32(g->_034)]); }
s32 screen_height(const Gfx* g) { return s32((&g->layout.height)[u32(g->_034)]); }

}  // namespace

// @gow1 00200190 @gow2 00182a30
void set_current_target(Texture* t) { *reinterpret_cast<bep<Texture>*>(g_00753180) = t; }   // its first word

// @gow1 0014d910 @gow2 002400b0
void create_blur_targets() {
    Gfx* g = g_gfx.get();
    for (u32 level = 0; level < 4; ++level) {
        const s32 div = s32(kBlurDivisors[level]);
        const s32 w = screen_width(g) / div;
        const s32 h = screen_height(g) / div;
        for (u32 j = 0; j < kBlurCounts[level]; ++j)
            slot<Texture>(0x30350 + level * 8 + j * 4) = gfx_render_target(g_gfx.get(), w, h, 0, 0, 0);
    }
}

// @gow1 0014db1c @gow2 002402bc
void create_screen_targets() {
    Gfx* g = g_gfx.get();
    // PC: always the full-size set (see set_screen_aa)
    g_renderer_state[0x30760] = 1;
    g->_034 = 2;
    const s32 w = screen_width(g);
    const s32 h = screen_height(g);
    ZcullOptions zcull;
    zcull.enable = 1;
    zcull.cull_start = 0;
    slot<Texture>(0x30764) = gfx_render_target(g, w, h, 1, 0, 0);
    slot<Texture>(0x30770) = texture_create(w, h, 1, 0, 2, 1, 0, &zcull);
    slot<Texture>(0x30768) = gfx_render_target(g_gfx.get(), w, h, 0, 0, 0);
    slot<Texture>(0x3076c) = texture_create(w, h, 1, 0, 2, 0, 0, &zcull);
    set_current_target(slot<Texture>(0x30768).get());
    slot<Texture>(0x30774) = gfx_render_target(g_gfx.get(), w, h, 0, 0, 1);
    slot<Texture>(0x30778) = gfx_render_target(g_gfx.get(), w, h, 0, 0, 1);
    Texture* quarter = gfx_render_target(g_gfx.get(), w / 4, h / 4, 0, 0, 1);
    slot<Texture>(0x3077c) = quarter;

    // clear the quarter-size buffer to black
    RenderTargets t;
    t.color[0] = quarter;
    t.color[1] = nullptr;
    t.color[2] = nullptr;
    t.color[3] = nullptr;
    t.depth = nullptr;
    t.zmin = 0.0f;
    t.zmax = 1.0f;
    t.viewport_mode = 0;
    t.scissor_inset = 0;
    gfx_set_targets(g_gfx.get(), &t);
    gfx_clear(g_gfx.get(), 1, 0xff000000, 1.0f, 0, 0);
    create_blur_targets();
}

namespace {
// a target's deleting destructor (null: nothing)
void drop(u32 off) {
    if (Texture* t = slot<Texture>(off).get()) t->vt->destroy(t);
    slot<Texture>(off) = nullptr;
}
}  // namespace

// @gow1 0014d4e0 @gow2 0023fc80
void release_blur_targets() {
    for (u32 level = 0; level < 4; ++level)
        for (s32 j = 0; j < s32(kBlurCounts[level]); ++j) drop(0x30350 + level * 8 + u32(j) * 4);
}

// @gow1 0014d710 @gow2 0023feb0  (a pair that aliases the antialiased one is only forgotten)
void release_screen_targets() {
    if (slot<Texture>(0x30768).get() == slot<Texture>(0x30764).get()) slot<Texture>(0x30768) = nullptr;
    if (slot<Texture>(0x3076c).get() == slot<Texture>(0x30770).get()) slot<Texture>(0x3076c) = nullptr;
    for (u32 off : {0x30764u, 0x30770u, 0x30768u, 0x3076cu, 0x30774u, 0x30778u, 0x3077cu}) drop(off);
    release_blur_targets();
}

// @gow1 0014d6ec @gow2 0023fe8c  the antialiasing setting (R+0x30760); a change marks the targets for remaking (R+0x30761)
// PC: always 1. It is the games' "Full Screen" / "Full Frame" option (WideScreen): 0 draws the scene at the
// title-safe size (1216x684 for 720p) stretched to the screen, 1 at the screen's full size. The option's row is
// VSync on PC (src/engine/engine/pc_options.cpp).
void set_screen_aa(u8 mode) {
    mode = 1;
    if (g_renderer_state[0x30760] != mode) g_renderer_state[0x30761] = 1;
    g_renderer_state[0x30760] = mode;
}

// @gow1 0014dd64 @gow2 00240504  the screen targets dropped and made again (after the pending frees), the size set picked
// by the antialiasing setting (0: 1, else 2)
void recreate_screen_targets() {
    release_screen_targets();
    gfx_release_pending_frees(g_gfx.get());
    g_gfx->_034 = 2u - (u32(s32(g_renderer_state[0x30760]) - 1) >> 31);
    create_screen_targets();
}

}  // namespace gowc::render
