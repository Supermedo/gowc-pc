// SuperMedo God of War Collection PC - decompiled GOW2: the hero state's (0x5775b8) one-step level
// raises and the "every upgrade at its top" test. Checked against the asm.
#include <initializer_list>

#include "gowc/types.h"

extern "C" {
extern gowc::u8 g_005775b8[0x3b4];   // the hero state (hero_stats2.cpp HeroState2)
}

namespace gowc::game {
void hero_health_level_set2(u8* p, u32 level);   // 0x8a7b0 (hero_stats2.cpp)
void hero_magic_level_set2(u8* p, u32 level);    // 0x89b34
void hero_bar3_level_set2(u8* p, u32 level);     // 0x89c74

// @gow2 0008a8d4  the health level (+0x86) raised by one while it is below 4: 1, else 0
s32 hero_health_level_up_c18(u8* p) {
    const u8 lv = g_005775b8[0x86];
    if (lv > 3) return 0;
    hero_health_level_set2(p, u32(lv) + 1);
    return 1;
}

// @gow2 00089c2c  the magic level (+0x87) raised by one while it is below 5: 1, else 0
s32 hero_magic_level_up_c18(u8* p) {
    const u8 lv = g_005775b8[0x87];
    if (lv > 4) return 0;
    hero_magic_level_set2(p, u32(lv) + 1);
    return 1;
}

// @gow2 00089ca4  the third bar's level (+0x88) raised by one while it is below 5: 1, else 0
s32 hero_bar3_level_up_c18(u8* p) {
    const u8 lv = g_005775b8[0x88];
    if (lv > 4) return 0;
    hero_bar3_level_set2(p, u32(lv) + 1);
    return 1;
}

// @gow2 00089cec  1 when every weapon and magic level is at its top: +0x89 above 3, and +0x8b, +0x8c, +0x8d, +0x91,
// +0x8e, +0x8f, +0x90, +0x92 (tested in that order) each above 1
s32 hero_levels_all_top_c18() {
    const u8* h = g_005775b8;
    if (h[0x89] <= 3) return 0;
    for (u32 off : {0x8bu, 0x8cu, 0x8du, 0x91u, 0x8eu, 0x8fu, 0x90u, 0x92u})
        if (h[off] <= 1) return 0;
    return 1;
}

}  // namespace gowc::game
