// SuperMedo God of War Collection PC - decompiled GOW2: small flash instance calls: the movie's
// font table (a font's size set / read by name) and the root clip's playhead (its frame, goto by frame or label).
// A flash instance keeps its player at +0xdc; the player's movie at +0xc50 and its root clip at +0xc54.
#include <cstring>

#include "gowc/types.h"

namespace gowc::engine {
s32 flash_label_frame2(const char* label, u32 clip);   // label_frame2 0x26964c (flash_actions2.cpp)

namespace {
u32 w32(u32 a) { return *ptr<be<u32>>(a); }
u16 h16(u32 a) { return *ptr<be<u16>>(a); }
be<f32>& f32_at(u32 a) { return *ptr<be<f32>>(a); }

// the movie's font entry named `name` (0x24 bytes each from +0xc, the count at +0x40, the names at +0x2c +
// the entry's +0x18), 0 when none
u32 font_named(u32 player, const char* name) {
    const u32 movie = w32(player + 0xc50);
    const s32 count = s32(w32(movie + 0x40));
    u32 e = w32(movie + 0xc);
    const u32 names = w32(movie + 0x2c);
    for (s32 i = 0; i < count; ++i, e += 0x24)
        if (std::strcmp(name, ptr<const char>(names + h16(e + 0x18))) == 0) return e;
    return 0;
}
}  // namespace

// @gow2 0026c638  a font's size: scale squared over 0x20000 (TOC 0x53f1ec), at the entry's +0x14
void flash_font_set_scale2(u32 player, const char* name, f32 scale) {
    if (const u32 e = font_named(player, name)) f32_at(e + 0x14) = scale * scale * 7.62939453125e-06f;
}
// @gow2 0026c700  the value at the font's +0x14 (0 when there is no such font)
f32 flash_font_scale2(u32 player, const char* name) {
    const u32 e = font_named(player, name);
    return e ? f32(f32_at(e + 0x14)) : 0.0f;
}

// @gow2 002767a8  (the instance's "set font scale")
void flash_inst_set_font_scale2(const u8* inst, const char* name, f32 scale) {
    flash_font_set_scale2(*reinterpret_cast<const be<u32>*>(inst + 0xdc), name, scale);
}
// @gow2 002767d0  (its font size)
f32 flash_inst_font_scale2(const u8* inst, const char* name) {
    return flash_font_scale2(*reinterpret_cast<const be<u32>*>(inst + 0xdc), name);
}

// @gow2 002708c4  the root clip's current frame (+0x10), -1 without a clip
s32 flash_inst_frame2(const u8* inst) {
    const u32 clip = w32(*reinterpret_cast<const be<u32>*>(inst + 0xdc) + 0xc54);
    return clip ? s32(w32(clip + 0x10)) : -1;
}

// @gow2 002708e8  the root clip sent to `frame` (+0x14; a negative frame does nothing), then played (flags +0x18
// 0x81) or, with `play` 0, stopped there (0x82)
void flash_inst_goto2(const u8* inst, s32 frame, s32 play) {
    const u32 clip = w32(*reinterpret_cast<const be<u32>*>(inst + 0xdc) + 0xc54);
    if (!clip || frame < 0) return;
    *ptr<be<u32>>(clip + 0x14) = u32(frame);
    *ptr<be<u16>>(w32(*reinterpret_cast<const be<u32>*>(inst + 0xdc) + 0xc54) + 0x18) = play == 0 ? 0x82 : 0x81;
}

// @gow2 00276820  the same to the frame with this label (called from 0x31e04)
void flash_inst_goto_label2(const u8* inst, const char* label, s32 play) {
    const u32 clip = w32(*reinterpret_cast<const be<u32>*>(inst + 0xdc) + 0xc54);
    if (!clip) return;
    flash_inst_goto2(inst, flash_label_frame2(label, clip), play);
}

}  // namespace gowc::engine
