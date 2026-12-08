// SuperMedo God of War Collection PC - decompiled GOW2: the AI actor's path holder set-up (+0x30c of
// ai_actor_construct_b180). Checked against the asm.
#include <cstring>
#include <initializer_list>

#include "gowc/types.h"

namespace gowc::game {

namespace {
be<f32>& f(u8* o, u32 off) { return *reinterpret_cast<be<f32>*>(o + off); }
be<u32>& w(u8* o, u32 off) { return *reinterpret_cast<be<u32>*>(o + off); }
void v4(u8* o, u32 off, f32 x, f32 y, f32 z, f32 ww) {
    f(o, off) = x;
    f(o, off + 4) = y;
    f(o, off + 8) = z;
    f(o, off + 0xc) = ww;
}
}  // namespace

// @gow2 003a1d18  the path holder: its vectors cleared ((0, 0, 1, 0) at +0x00 / +0x10 / +0x74 / +0x84 / +0xe8 / +0xf8,
// (0, 1, 0, 0) at +0x15c, (0, 0, -1, 0) at +0x16c, (0, 0, 0, 1) at +0x17c, (0, 0, 20, 1) at +0x18c..+0x1bc, the rest 0),
// the name copied to +0x23c (@lib gow2 00372ad8 strcpy), +0x1f4 / +0x1f8 -1, +0x1fc 1, the words +0x1f0 and
// +0x200..+0x238 0
void ai_path_init_c16(u8* o, const char* name) {
    v4(o, 0x10, 0.0f, 0.0f, 1.0f, 0.0f);
    v4(o, 0x00, 0.0f, 0.0f, 1.0f, 0.0f);
    for (u32 off : {0x50u, 0x40u, 0x30u, 0x20u}) v4(o, off, 0.0f, 0.0f, 0.0f, 0.0f);
    for (u32 off = 0x60; off <= 0x70; off += 4) f(o, off) = 0.0f;
    v4(o, 0x84, 0.0f, 0.0f, 1.0f, 0.0f);
    v4(o, 0x74, 0.0f, 0.0f, 1.0f, 0.0f);
    for (u32 off : {0xc4u, 0xb4u, 0xa4u, 0x94u}) v4(o, off, 0.0f, 0.0f, 0.0f, 0.0f);
    for (u32 off = 0xd4; off <= 0xe4; off += 4) f(o, off) = 0.0f;
    v4(o, 0xf8, 0.0f, 0.0f, 1.0f, 0.0f);
    v4(o, 0xe8, 0.0f, 0.0f, 1.0f, 0.0f);
    for (u32 off : {0x138u, 0x128u, 0x118u, 0x108u}) v4(o, off, 0.0f, 0.0f, 0.0f, 0.0f);
    for (u32 off = 0x148; off <= 0x158; off += 4) f(o, off) = 0.0f;
    v4(o, 0x15c, 0.0f, 1.0f, 0.0f, 0.0f);
    v4(o, 0x16c, 0.0f, 0.0f, -1.0f, 0.0f);
    v4(o, 0x17c, 0.0f, 0.0f, 0.0f, 1.0f);
    std::strcpy(reinterpret_cast<char*>(o + 0x23c), name);
    f(o, 0x1ec) = 0.0f;
    w(o, 0x1fc) = 1u;
    f(o, 0x1e8) = 0.0f;
    f(o, 0x1e4) = 0.0f;
    f(o, 0x1e0) = 0.0f;
    w(o, 0x200) = 0u;
    w(o, 0x1f8) = 0xffffffffu;
    w(o, 0x1f4) = 0xffffffffu;
    w(o, 0x1f0) = 0u;
    for (u32 off = 0x1cc; off <= 0x1dc; off += 4) f(o, off) = 0.0f;
    for (u32 off = 0x204; off <= 0x238; off += 4) w(o, off) = 0u;
    for (u32 off : {0x1bcu, 0x1acu, 0x19cu, 0x18cu}) v4(o, off, 0.0f, 0.0f, 20.0f, 1.0f);
}

}  // namespace gowc::game
