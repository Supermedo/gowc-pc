// SuperMedo God of War Collection PC - decompiled GOW2: a site path followed ahead of the screen
// object (camera_object2.cpp's screen_obj2): the point of the site's waypoint path nearest the screen's position
// (+0x488), stepped back one when the screen's heading (+0x478.. negated in y and z) points past it, and the point a
// given distance further on along the path. Checked against the asm.
#include <cmath>

#include "gow1/engine/object.h"

namespace gowc::engine {
u32 site_nearest2(u8* s, Vec4 p, f32 width, const Mat4* m);   // 0x52c4c (enemy1_2.cpp)
Vec4* waypoint_point(Vec4* out, const u8* wp, u16 i);         // 0x2bd934 (src/engine/engine/waypoint_point.cpp)
}
namespace gowc::game {
u8* screen_obj2();   // 0x11f528 (camera_object2.cpp)
}

namespace gowc::game {

using engine::Mat4;
using engine::Vec4;

namespace {
f32 fl(const u8* p, u32 off) { return f32(*reinterpret_cast<const be<f32>*>(p + off)); }
u32 word(const u8* p, u32 off) { return *reinterpret_cast<const be<u32>*>(p + off); }
const u8* site_path(const u8* site) { return ptr<u8>(word(site, 0x10)); }
u32 path_count(const u8* wp) { return *ptr<be<u16>>(word(wp, 0x20) + 0x2e); }
}  // namespace

// @gow2 0012533c  the site point nearest the screen object's position (any width, the identity frame); one back
// when the screen's heading (x, -y, -z of +0x478) points away from it (heading . (screen - point) > 0)
u32 site_nearest_screen_c15(u8* site) {
    const u8* s = screen_obj2();
    const f32 hx = fl(s, 0x478), hy = -fl(s, 0x47c), hz = -fl(s, 0x480);
    const f32 px = fl(s, 0x488), py = fl(s, 0x48c), pz = fl(s, 0x490), pw = fl(s, 0x494);
    Mat4 id;
    for (u32 i = 0; i < 16; ++i) id.m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
    const u32 r = engine::site_nearest2(site, Vec4{px, py, pz, pw}, 0.0f, &id);
    const u32 idx = r & 0xffff;
    Vec4 q;
    engine::waypoint_point(&q, site_path(site), u16(idx));
    if (idx == 0) return idx;
    const f32 dx = hx * (px - f32(q.x));
    const f32 d = std::fmaf(hy, py - f32(q.y), -dx);
    const f32 dot = std::fmaf(hz, pz - f32(q.z), d);
    return dot > 0.0f ? (r - 1) & 0xffff : idx;
}

// @gow2 001254ac  out = the point `ahead` (scaled by the screen's +0x4e8) further on along the site's path than the
// screen's projection onto the segment from the nearest point (site_nearest_screen_c15): whole segments are
// stepped over while the distance left is longer, the last segment extended past its end
Vec4* site_point_ahead_c15(Vec4* out, u8* site, f32 ahead) {
    f32 t = fl(screen_obj2(), 0x4e8);
    u32 start = site_nearest_screen_c15(site);
    Vec4 a;
    engine::waypoint_point(&a, site_path(site), u16(start));
    u32 next = u16(start + 1);
    if (next >= path_count(site_path(site))) {
        *out = a;
        return out;
    }
    Vec4 b;
    engine::waypoint_point(&b, site_path(site), u16(next));
    f32 x = a.x, y = a.y, z = a.z, w = a.w;
    f32 dy = f32(b.y) - y, dx = f32(b.x) - x, dz = f32(b.z) - z, dw = f32(b.w) - w;
    f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
    {
        const u8* s = screen_obj2();
        const f32 ux = dx / len, uz = dz / len, uy = dy / len;
        const f32 proj = std::fmaf(uz, fl(s, 0x490) - z, std::fmaf(ux, fl(s, 0x488) - x, uy * (fl(s, 0x48c) - y)));
        t = std::fmaf(t, ahead, proj);
    }
    if (!(len >= t) && s32(path_count(site_path(site))) - 1 > s32(next)) {
        do {
            t -= len;
            ++start;
            next = u16(start + 1);
            engine::waypoint_point(&a, site_path(site), u16(start));
            x = a.x, y = a.y, z = a.z, w = a.w;
            engine::waypoint_point(&b, site_path(site), u16(next));
            dy = f32(b.y) - y, dx = f32(b.x) - x, dz = f32(b.z) - z, dw = f32(b.w) - w;
            len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
        } while (t > len && s32(path_count(site_path(site))) - 1 > s32(next));
    }
    const f32 ux = dx / len, uy = dy / len, uz = dz / len;
    out->x = std::fmaf(ux, t, x);
    out->y = std::fmaf(uy, t, y);
    out->z = std::fmaf(t, uz, z);
    out->w = std::fmaf(dw / len, t, w);
    return out;
}

}  // namespace gowc::game
