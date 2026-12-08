// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: a view packet's projection terms
// (see src/gow1/engine/view_packet.h). Moved from src/gow1/engine/view_packet.cpp.
#include <cmath>

#include "gow1/engine/view_packet.h"

namespace gowc::engine {

namespace {
void put(Vec4& d, f32 x, f32 y, f32 z, f32 w) {
    d.x = x;
    d.y = y;
    d.z = z;
    d.w = w;
}
}  // namespace

// @gow1 001a1ecc @gow2 00298c40
void view_packet_set_offset(ViewPacket* p, Vec4 offset) { p->screen_offset = offset; }
// @gow1 001a1efc @gow2 00298c70
void view_packet_set_scale(ViewPacket* p, Vec4 scale) { p->screen_scale = scale; }
// @gow1 001a1f2c @gow2 00298ca0  (the matrix comes by value)
void view_packet_set_proj(ViewPacket* p, Mat4 proj) {
    put(p->proj, proj.m[0], proj.m[5], proj.m[10], proj.m[14]);
}
// @gow1 001a1f6c @gow2 00298ce0  tans: the view's tan_x, tan_y, near, far
void view_packet_set_cull(ViewPacket* p, const be<f32>* tans, Vec4 scale) {
    const f32 tx = tans[0], ty = tans[1];
    const f32 cx = std::sqrt(1.0f / (tx * tx) + 1.0f);
    const f32 cy = std::sqrt(1.0f / (ty * ty) + 1.0f);
    put(p->cull, cx, cy, tans[2], tans[3]);
    const f32 gx = f32(scale.x) / (f32(tans[0]) * 2047.5f);
    const f32 gy = f32(scale.y) / (f32(tans[1]) * 2047.5f);
    put(p->gs_cull, std::sqrt(std::fmaf(gx, gx, 1.0f)), std::sqrt(std::fmaf(gy, gy, 1.0f)), tans[2], tans[3]);
}

}  // namespace gowc::engine
