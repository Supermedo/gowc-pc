// SuperMedo God of War Collection PC - decompiled GOW2: the Pegasus flight's steps, the screen
// object's (camera_object2.cpp) flight state. Each checked against the asm.
#include <cmath>

#include "gowc/types.h"

namespace gowc::game {

namespace {
be<u32>& w(void* base, u32 off) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(base) + off); }
be<f32>& f(void* base, u32 off) { return *reinterpret_cast<be<f32>*>(static_cast<u8*>(base) + off); }
u8* p8(u32 a) { return ptr<u8>(a); }
}  // namespace

// @gow2 0012392c  the flight's edge push (not while the screen's +0x68c bit 4 is up): the place (the state's +0 plus
// its +0x30) past the edge zone (its distance from the centre over +0x50 less 16 x the record's (+0x40) +8) has the
// part of the velocity (+0x10) and of the steer (+0x20) going outward taken off, scaled by how deep it is in the zone
// (k = 1 - (+0x50 - distance) / the zone; the steer by k squared), their w then 0; with the velocity also the
// screen's +0x664 / +0x668 moved by k x the outward part of -0.05 x the state's +0x4c / +0x48
void peg_flight_edge_push_c11(u8* so, u8* st) {
    const f32 y = f32(f(st, 4)) + f32(f(st, 0x34));
    const f32 z = f32(f(st, 8)) + f32(f(st, 0x38));
    const f32 x = f32(f(st, 0)) + f32(f(st, 0x30));
    const f32 r = f(p8(w(st, 0x40)), 8);
    const f32 len = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y)));
    if (u32(w(so, 0x68c)) & 4) return;
    const f32 zone = r * 16.0f;
    const f32 edge = f(st, 0x50);
    if (edge - zone >= len) return;
    const f32 nx = x / len, nz = z / len, ny = y / len;
    const f32 nw = (f32(f(st, 0xc)) + f32(f(st, 0x3c))) / len;
    const f32 d1 = std::fmaf(nz, f32(f(st, 0x18)), std::fmaf(nx, f32(f(st, 0x10)), ny * f32(f(st, 0x14))));
    if (d1 > 0.0f) {
        const f32 k = 1.0f - (edge - len) / zone;
        const f32 c4c = f32(f(st, 0x4c)) * -0.05f, c48 = f32(f(st, 0x48)) * -0.05f;
        const f32 d2 = std::fmaf(nz, 0.0f, std::fmaf(nx, c48, ny * c4c));
        f(st, 0x18) = f32(f(st, 0x18)) - k * (nz * d1);
        f(st, 0x14) = f32(f(st, 0x14)) - k * (ny * d1);
        f(st, 0x1c) = f32(f(st, 0x1c)) - k * (nw * d1);
        f(st, 0x10) = f32(f(st, 0x10)) - k * (nx * d1);
        f(so, 0x668) = f32(f(so, 0x668)) - k * (nx * d2);
        f(so, 0x664) = f32(f(so, 0x664)) - k * (ny * d2);
        f(st, 0x1c) = 0.0f;
    }
    const f32 d3 = std::fmaf(nz, f32(f(st, 0x28)), std::fmaf(nx, f32(f(st, 0x20)), ny * f32(f(st, 0x24))));
    if (d3 > 0.0f) {
        const f32 k = 1.0f - (f32(f(st, 0x50)) - len) / zone;
        f(st, 0x2c) = 0.0f;
        f(st, 0x24) = f32(f(st, 0x24)) - k * (k * (ny * d3));
        f(st, 0x28) = f32(f(st, 0x28)) - k * (k * (nz * d3));
        f(st, 0x20) = f32(f(st, 0x20)) - k * (k * (nx * d3));
    }
}

}  // namespace gowc::game
