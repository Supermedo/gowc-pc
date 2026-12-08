// SuperMedo God of War Collection PC - decompiled GOW1 (P23): the video state (see video.h).
#include "gowc/game.h"
#include "gow1/render/video.h"

#include "gow1/mem/frame_arena.h"

namespace gowc::engine { void small_arena_end(); }   // level_sets.cpp: the small arena's per-frame callback

namespace gowc::render {

Video g_video;   // @gow1 006d09a8 @gow2 00822660

// 2 bytes for formats 2, 10, 34 and 42, 4 for the others
// @gow1 001caffc @gow2 002b6e1c
u32 video_bytes_per_pixel(u32 fmt) {
    const u64 two_byte = (u64(0x404) << 32) | 0x404;
    if (fmt <= 0x3a && ((u64(1) << fmt) & two_byte)) return 2;
    return 4;
}

// @gow1 001cb078 @gow2 002b6e98
static void video_set_clear_color(const u8* c) {
    for (int i = 0; i < 4; ++i) g_video.clear_color[i] = c[i];
}
// @gow1 001cb0a0 @gow2 002b6ec0
static void video_set_color_fmt(u32 f) { g_video.color_fmt = f; }
// @gow1 001cb0ac @gow2 002b6ecc
static void video_set_render_size(u32 w, u32 h) {
    g_video.render_h = h;
    g_video.render_w = w;
}
// @gow1 001cb0bc @gow2 002b6edc
static void video_set_display_size(u32 w, u32 h) {
    g_video.display_h = h;
    g_video.display_w = w;
}
// @gow1 001cb0cc @gow2 002b6eec
static void video_set_formats(u32 a, u32 b) {
    g_video.fmt_18 = b;
    g_video.fmt_14 = a;
}
// @gow1 001cb0dc @gow2 002b6efc
static void video_set_28(u32 v) { g_video._28 = v; }

// takes the mode and lays out the buffers: colour at 0, then the depth buffer, then the display buffer
// @gow1 001cb0e8 @gow2 002b6f08 @gow1 001cb220 (0x1cb220: a thunk branching here)
void video_set_display_mode(const DisplayMode* m) {
    Video& v = g_video;
    v.mode = u32(m->mode);
    video_set_render_size(m->render_w, m->render_h);
    video_set_display_size(m->display_w, m->display_h);
    video_set_formats(m->fmt_14, m->fmt_18);
    v._30 = u32(m->_20);
    video_set_color_fmt(m->color_fmt);
    video_set_28(m->_24);
    u8 clear[4];
    for (int i = 0; i < 4; ++i) clear[i] = m->clear_color[i];
    video_set_clear_color(clear);
    for (int i = 0; i < 4; ++i) v.color_34[i] = m->color_2c[i];
#if GOWC_GAME == 1
    v.aspect = f32(m->aspect);
#endif
    const u32 render_px = u32(v.render_w) * u32(v.render_h);
    const u32 color = (render_px * video_bytes_per_pixel(m->color_fmt)) >> 13;
    const u32 depth = (render_px * video_bytes_per_pixel(m->fmt_18)) >> 13;
    const u32 display = (u32(v.display_w) * u32(v.display_h) * video_bytes_per_pixel(m->fmt_14)) >> 13;
    const u32 base = GOWC_PICK(0, 8);   // GOW2 keeps the first 64 KB of video memory free
    v.offsets[0] = base;
    v.offsets[1] = depth + base;
    v.offsets[2] = color + depth + base;
    v.offsets[3] = display + color + depth + base;
}

// bit 0 of the display mode set or cleared
// @gow1 001cb224 @gow2 002b7174
void video_set_mode_bit0(s32 on) {
    if (on) g_video.mode = u32(g_video.mode) | 1u;
    else g_video.mode = u32(g_video.mode) & ~1u;
}

// @gow1 001cb258 @gow2 002b7080
void video_init(const DisplayMode* m) {
    video_set_display_mode(m);
    Video& v = g_video;
#if GOWC_GAME == 2   // GOW2: the two flags are mode bits 0x30; the frame arenas are made elsewhere
    v._68 = 0;
    v._58 = 0x800;
    v.mode = u32(v.mode) | 0x30;
    v.frame = 0;
    v._00 = 0;
    v._54 = 0x800;
    v.frame_start_clock = 0;
#else
    v._50 = 1;
    v._4c = 1;
    v._58 = 0x800;
    v._54 = 0x800;
    v.frame = 0;
    v._00 = 0;
    v.arena = mem::frame_arena_create_stats(0x180000, 1, nullptr, 0);
    v.small_arena = mem::frame_arena_create(0x200, 1, engine::small_arena_end, 4);
    v._68 = 0;
    v.frame_start_clock = 0;
    mem::frame_arenas_init();
#endif
}

#if GOWC_GAME == 2
// @gow2 002b7100  GOW2 makes the two frame arenas after the servers (game_init2), not in video_init
void video_arenas_init2() {
    Video& v = g_video;
    v.arena = mem::frame_arena_create_stats(0x180000, 1, nullptr, 0);
    v.small_arena = mem::frame_arena_create(0x200, 1, engine::small_arena_end, 4);
    mem::frame_arenas_init();
}
#endif

}  // namespace gowc::render
