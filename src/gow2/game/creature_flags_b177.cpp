// SuperMedo God of War Collection PC - decompiled GOW2: a creature's state flags reset to plain standing. Checked against the asm.
#include "gowc/types.h"

namespace gowc::game {
namespace {
be<u32>& wr(u8* p, u32 off) { return *reinterpret_cast<be<u32>*>(p + off); }
}  // namespace

// @gow2 00099a2c  creature c back to standing: +0x340 1, +0x364 bits 0x2279 cleared, +0x368 bits 0x209, 1 and 0x100004
// cleared (in the PS3's order), +0x16c bits 0x1000001 cleared, +0x2d8 0, the state +0x168 low half = 1 (high
// half kept), its animation control (+0x3b0) +0xd8 0 and +0xd2 10
void creature_stand_flags_b177(u8* c) {
    *reinterpret_cast<be<f32>*>(c + 0x340) = 1.0f;
    wr(c, 0x364) = u32(wr(c, 0x364)) & ~0x201u & ~0x2078u;
    wr(c, 0x368) = u32(wr(c, 0x368)) & ~0x8u & ~0x201u;
    wr(c, 0x16c) = u32(wr(c, 0x16c)) & ~0x01000000u;
    wr(c, 0x368) = u32(wr(c, 0x368)) & ~1u;
    wr(c, 0x16c) = u32(wr(c, 0x16c)) & ~1u;
    wr(c, 0x2d8) = 0u;
    wr(c, 0x368) = u32(wr(c, 0x368)) & 0xffeffffbu;
    wr(c, 0x168) = (u32(wr(c, 0x168)) & 0xffff0000u) | 1u;
    u8* a = ptr<u8>(u32(wr(c, 0x3b0)));
    wr(a, 0xd8) = 0u;
    *reinterpret_cast<be<s16>*>(a + 0xd2) = s16(10);
}

}  // namespace gowc::game
