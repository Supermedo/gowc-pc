// SuperMedo God of War Collection PC - PC feature (no PS3 counterpart): CPU drawing for the PC's own screens and
// icons (the controls screen, the button icons drawn over the games' PlayStation ones, the launcher's CONTROLS).
// Everything is generated: stone panels with gold trims, serif small-caps text with an outline and a warm gradient
// like the games' menu titles (pc_ui.cpp), and the button icons (pc_icons.cpp). No image files.
#pragma once
#include <cstdint>
#include <cstring>
#include <string>

namespace gowc::platform::ui {

// premultiplied BGRA pixels (0xAARRGGBB as a little-endian u32: B, G, R, A bytes)
struct Canvas {
    uint32_t* px = nullptr;
    int w = 0, h = 0, stride = 0;   // stride in pixels
    // (issue #28) a canvas with `sig` set draws nothing: each call below only mixes what it would draw into *sig, so
    // the overlay can tell a frame whose picture is the same as the last one and skip drawing it again
    // (pc_overlay.cpp compose)
    uint64_t* sig = nullptr;
};

// (issue #28) mixing values into a recording canvas's signature
inline void sig_mix(Canvas& c, uint64_t v) {
    uint64_t h = (*c.sig ^ v) * 0x9e3779b97f4a7c15ull;
    *c.sig = h ^ (h >> 29);
}
inline void sig_mix(Canvas& c, float v) {
    uint32_t u;
    std::memcpy(&u, &v, 4);
    sig_mix(c, uint64_t(uint64_t(u) | UINT64_C(0x100000000)));
}
inline void sig_mix(Canvas& c, const char* s) {
    uint64_t h = 0xcbf29ce484222325ull;
    for (; s && *s; ++s) h = (h ^ uint8_t(*s)) * 0x100000001b3ull;
    sig_mix(c, h);
}

struct Rgba { float r, g, b, a; };

void clear(Canvas& c);
// a filled rectangle (premultiplied "over")
void fill(Canvas& c, float x0, float y0, float x1, float y1, Rgba col);
// a stone panel: dark carved stone with a gold double trim (the games' boxes)
void panel(Canvas& c, float x0, float y0, float x1, float y1, float alpha = 1.0f);
// a horizontal gold rule with a small diamond in the middle
void rule(Canvas& c, float x0, float x1, float y, float alpha = 1.0f);

enum TextStyle {
    kTitle,      // warm cream-to-bronze, like "CHOOSE DIFFICULTY:"
    kItem,       // dark red-bronze, like the unselected menu rows
    kSelected,   // pale steel white, like the selected menu row
    kGold,       // gold (values, key names)
    kDim,        // grey (hints)
};
// (PC feature: trophies) a picture of premultiplied BGRA pixels (sw x sh, rows of sw) laid over the box x0..x1, y0..y1
// (whole pixels), each canvas pixel the average of the picture's pixels under it; `alpha` its strength, `grey` 0..1
// how far its colours go to grey (a locked trophy). `key` stands for the pixels in a recording canvas's signature:
// another key when they change
void image(Canvas& c, float x0, float y0, float x1, float y1, const uint32_t* src, int sw, int sh, float alpha,
           uint64_t key, float grey = 0.0f);

// text in the games' small caps (capitals larger); `px` is the capital height in pixels. align: 0 left,
// 1 centre, 2 right. Returns the width drawn.
float text(Canvas& c, float x, float y, const char* s, float px, TextStyle st, int align = 0, float alpha = 1.0f);
float text_width(const char* s, float px);

// the PC button icons (pc_icons.cpp: generated sprites, cached per size, with a soft shadow). `set`: 1 Xbox,
// 2 keyboard key caps. pad_icon: a bindings::PadInput (0xfe / 0xff: the left / right stick pressed in, L3 / R3);
// key_icon: a key name (bindings::key_name). Drawn centred on (cx, cy), `h` high; a key cap is as wide as its name
// needs (key_icon_width).
void pad_icon(Canvas& c, float cx, float cy, float h, uint8_t input, float alpha = 1.0f);
void key_icon(Canvas& c, float cx, float cy, float h, const char* label, float alpha = 1.0f);
float key_icon_width(const char* label, float h);
// an icon for a PS3 action under the current bindings and icon set (the games' sprites): set 1 the bound
// controller input, set 2 the bound key (both keys of a stick shown together, e.g. "WASD")
// `compact`: a key cap stays about one button wide (the games' prompts leave room for one PS button): Space, Enter,
// Shift, Backspace and Tab show their key-top sign, other long names get smaller letters. `tint` (null:
// none): r g b multipliers 0..1 (the game's colour transform of the art the icon stands for, e.g. a dimmed layer)
void action_icon(Canvas& c, float cx, float cy, float h, int action, int set, float alpha = 1.0f, bool compact = false,
                 const float* tint = nullptr);
float action_icon_width(int action, int set, float h, bool compact = false);

// the icon atlas (pc_icons.cpp): the icons the overlay draws over the games, made by two baker threads
// (the same pixels as action_icon's) and copied once into pages the GPU draws them from, so a prompt costs the
// frame nothing but a few quads. RSX thread only (d3d12.cpp draw_overlay, pc_overlay.cpp icon_quads).
namespace atlas {
constexpr int kPage = 2048;    // a page: kPage x kPage premultiplied BGRA texels
constexpr int kMaxPages = 6;
struct Sprite {
    int page = -1, x = 0, y = 0, w = 0, h = 0;   // its texels in the page
    float cx = 0, cy = 0;                        // the icon's centre (texels from x, y)
    float width = 0;                             // the icon's own width in pixels at hpx (no shadow margin)
    int hpx = 0;                                 // the height it was made for
};
// once a frame before drawing: the icons finished since the last call go into their pages through
// fn(ctx, page, x, y, w, h, px) (w x h texels, rows of w; the caller makes a page on its first use); they are
// drawable once it returns. The first call starts the bakers (every icon of the bindings at the ladder sizes).
using UploadFn = void (*)(void* ctx, int page, int x, int y, int w, int h, const uint32_t* px);
void take_uploads(UploadFn fn, void* ctx);
// the sprite for an action's icon `h` px high (action_icon's choice of art): the one made for that size, or the
// nearest size baked (`scale`: the size wanted / its size; the size is baked too once asked for in two frames);
// false when the icon has no size baked yet
bool find(int action, int set, float h, bool compact, Sprite& s, float& scale);
}  // namespace atlas

}  // namespace gowc::platform::ui
