// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: a GIF tag (moved from
// src/gow1/render/gs_texture.cpp).
#include "gow1/render/gs_texture.h"

namespace gowc::render {

// @gow1 001df830 @gow2 002d86a4
void gif_tag(be<u32>* p, u32 regs_hi, u32 regs_lo, u32 nreg, u32 flg, u32 prim, u32 pre, u32 eop, u32 nloop) {
    p[3] = regs_hi;
    p[0] = (eop << 15) | nloop;
    p[1] = (nreg << 28) | (flg << 26) | (prim << 15) | (pre << 14);
    p[2] = regs_lo;
}

}  // namespace gowc::render
