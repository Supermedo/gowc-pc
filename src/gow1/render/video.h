// SuperMedo God of War Collection PC - decompiled GOW1 (P23): the video state (0x6d09a8): the display mode
// chosen at boot (render and display sizes, buffer formats, clear colour, aspect), where the colour/depth
// buffers go in video memory, the frame counter, and the two frame arenas of the renderer.
#pragma once
#include "gowc/game.h"
#include "gowc/types.h"

namespace gowc::mem { struct DoubleArena; struct DoubleArenaStats; }

namespace gowc::render {

// a display-mode record (two at 0x6d0434 / 0x6d0468, built by a static initializer)
struct DisplayMode {
    be<u32> mode;                 // 0x00
    be<u32> display_w, display_h; // 0x04
    be<u32> render_w, render_h;   // 0x0c
    be<u32> fmt_14, fmt_18;       // 0x14 buffer formats (bytes per pixel: video_bytes_per_pixel)
    be<u32> color_fmt;            // 0x1c
    be<u32> _20;                  // 0x20
    be<u32> _24;                  // 0x24
    u8 clear_color[4];            // 0x28
    u8 color_2c[4];               // 0x2c
    be<f32> aspect;               // 0x30
};
GOWC_SIZE(DisplayMode, 0x34);

struct Video {
    be<u32> _00;                  // 0x00
    be<s32> frame;                // 0x04 frame counter
    u8 clear_color[4];            // 0x08
    be<u32> color_fmt;            // 0x0c
    be<u32> render_w, render_h;   // 0x10
    be<u32> display_w, display_h; // 0x18
    be<u32> fmt_14, fmt_18;       // 0x20 (the record's 0x14 / 0x18)
    be<u32> _28;                  // 0x28
    be<u32> mode;                 // 0x2c
    be<u32> _30;                  // 0x30
    u8 color_34[4];               // 0x34
#if GOWC_GAME == 2   // GOW2 (0x822660, 0x60 bytes): no aspect and no _4c/_50 (mode bits 0x30), the tail reordered
    be<u32> offsets[4];           // 0x38 buffer offsets in video memory, 8 KB units, from 8
    be<u32> _54, _58;             // 0x48 0x800, 0x800
    be<u32> frame_start_clock;    // 0x50
    be<u32> _68;                  // 0x54
    bep<mem::DoubleArenaStats> arena;   // 0x58
    bep<mem::DoubleArena> small_arena;  // 0x5c
#else
    be<f32> aspect;               // 0x38
    be<u32> offsets[4];           // 0x3c buffer offsets in video memory, 8 KB units
    be<u32> _4c, _50;             // 0x4c 1, 1
    be<u32> _54, _58;             // 0x54 0x800, 0x800
    bep<mem::DoubleArenaStats> arena;   // 0x5c 1.5 MB, swapped every frame
    bep<mem::DoubleArena> small_arena;  // 0x60
    be<u32> frame_start_clock;    // 0x64 the clock at the frame's start (512-cycle units; was stub g_006d0a0c)
    be<u32> _68;                  // 0x68
#endif
};
GOWC_SIZE(Video, GOWC_PICK(0x6c, 0x60));

extern Video g_video;   // 0x6d09a8

u32 video_bytes_per_pixel(u32 fmt);              // 0x1caffc
void video_set_display_mode(const DisplayMode* m);   // 0x1cb0e8
void video_init(const DisplayMode* m);           // 0x1cb258
#if GOWC_GAME == 2
void video_arenas_init2();                          // @gow2 0x2b7100 (game_init2)
#endif

}  // namespace gowc::render
