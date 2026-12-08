// SuperMedo God of War Collection PC - decompiled GOW2: small leaf functions. Checked against
// the asm.
#include "gowc/types.h"
#include "gow1/engine/c4_object.h"
#include "gow2/game/c4_handle2.h"

#include <bit>
#include <cmath>

namespace gowc::game {
void scr_sky_state_first_run_c13(engine::C4Obj* obj);   // 0x3a6b9c (scripts_c13.cpp)

// @gow2 000e1514  the Ares sky state's handle (0xffff, first run 0x3a6b9c), made and activated (no callers: reached
// through a table). Checked against the asm.
void sky_state_handle_spawn2() { c4_handle_spawn2(0xffff, reinterpret_cast<void*>(scr_sky_state_first_run_c13)); }

// @gow2 000998c0  the flags byte at +0x3e8: on, bit 1 set; off, bits 0 and 1 cleared; then the top nibble = n
// (no callers: reached through a table). Checked against the asm.
void flags_3e8_set2(u8* o, s32 on, s32 n) {
    u8 b = o[0x3e8];
    b = on ? u8(b | 2) : u8(b & ~3u);
    o[0x3e8] = u8((b & 0xf) | (u32(n) << 4));
}

// @gow2 000de62c  an RGB byte triple's saturation scaled by t: the perceived brightness l = sqrt(0.241 r^2 + 0.691 g^2
// + 0.068 b^2), each channel l + (c - l) t, truncated (fctiwz) to its byte. Checked against the asm.
void color_saturation_scale2(f32 t, u8* r, u8* g, u8* b) {
    const f32 fr = f32(*r), fg = f32(*g), fb = f32(*b);
    const f32 l = std::sqrt(fb * fb * std::bit_cast<f32>(0x3d8b4396u) +
                            (fr * fr * std::bit_cast<f32>(0x3e76c8b4u) + fg * fg * std::bit_cast<f32>(0x3f30e560u)));
    *r = u8(s32((fr - l) * t + l));
    *g = u8(s32((fg - l) * t + l));
    *b = u8(s32((fb - l) * t + l));
}

}  // namespace gowc::game
