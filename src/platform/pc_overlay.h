// SuperMedo God of War Collection PC - PC feature (no PS3 counterpart): a picture drawn over each shown frame
// (platform/rsx/d3d12.cpp composites it after the game's frame, over the letterboxed game image). It holds the PC
// button icons the games ask for in place of their PlayStation icons (pc_button_icons.cpp), the launcher's, and
// the controls screen (pc_menu.h).
#pragma once
#include <cstdint>

namespace gowc::platform::overlay {

// an icon for a PS3 action (bindings::Action; -1 the whole left stick, -2 the right) in a box of the game image,
// in 0..1 coordinates (x right, y down); `alpha` 0..1 (the game's fade of the icon it replaces). `solid`: a dark
// backing is drawn first (to cover art that cannot be left out, the launcher's). `r` `g` `b`: the game's
// colour multipliers 0..1 of the art the icon stands for (a dimmed layer dims the icon too)
void add_icon(int action, float x0, float y0, float x1, float y1, float alpha, bool solid = false, float r = 1.0f,
              float g = 1.0f, float b = 1.0f);
// a line of text in the games' look (pc_ui.h text, the pale menu style) starting at (x, y) (0..1, y the middle of the
// capitals), capitals `cap` high (0..1 of the image height) (the launcher's CONTROLS hint)
void add_text(const char* s, float x, float y, float cap, float alpha);
// text with a mapped action icon between its two parts, laid out on the game image
void add_action_text(const char* before, int action, const char* after, float x, float y, float cap, float alpha,
                    bool centered = false);
// the game's frame is complete (its flip was queued): the icons added since the last call are the ones shown
void frame_done();
// the number of frame_done calls so far (an icon added once per shown frame)
unsigned frame_serial();
// the game drew a dark veil over the whole picture (a menu dims the screen behind its pop-up): the icons
// added so far for this frame are under it, their colour times `k`
void darken_added(float k);

// the icon atlas's pages (pc_ui.h ui::atlas): kAtlasPage x kAtlasPage premultiplied BGRA texels, at most
// kAtlasPages. (The RSX thread, once a frame before icon_quads) atlas_uploads: the icons baked since the last call,
// fn copies each into its page (the caller makes a page on its first use); see ui::atlas::take_uploads
constexpr int kAtlasPage = 2048, kAtlasPages = 6;
using UploadFn = void (*)(void* ctx, int page, int x, int y, int w, int h, const uint32_t* px);
void atlas_uploads(UploadFn fn, void* ctx);
// one icon to draw from the icon atlas (pc_ui.h ui::atlas), in pixels of the game image on the window
struct Quad {
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;   // where (pixels of the image, y down)
    float u0 = 0, v0 = 0, u1 = 0, v1 = 0;   // its texels in the atlas page
    float r = 1, g = 1, b = 1, a = 1;       // colour multipliers and alpha (premultiplied: all four times alpha)
    float texels = 1;                       // atlas texels per image pixel (1: drawn 1:1)
    int page = 0;
    bool solid = false;                     // a box of colour r g b and alpha `a` (no texture)
};
// (the RSX thread, at a flip, first) the icons of the frame shown as quads, in drawing order, for an image w x h
// pixels; returns how many (none while the controls screen is open). No allocation, no drawing on the CPU.
int icon_quads(int w, int h, Quad* out, int max);
// (the RSX thread, at a flip, after icon_quads) what the overlay draws on the CPU: the controls screen and the
// launcher's texts, into premultiplied BGRA pixels (the game image's size, at most 4K: issue #36); 0: nothing to draw
// (the pixels were not touched; the case in game while the controls screen is shut), 1: drawn, 2 (issue #28): the
// same picture as the last call's, not drawn again (the caller keeps showing it). `redraw`: draw it anyway (the caller
// lost the last picture)
int compose(uint32_t* px, int w, int h, int stride, bool redraw);
// (test aid, the RSX thread once per flip) GOWC_FRAMETIME=<file>: the frame-time log line of this flip
// (`overlay_ms`: the time the overlay took in it)
void frame_timing(double overlay_ms);

}  // namespace gowc::platform::overlay
