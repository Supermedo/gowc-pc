// SuperMedo God of War Collection PC - the collision sheets' face cache, shared by GOW1 and GOW2 (moved from
// src/gow1/engine/coll_record.cpp).
#include "engine/engine/sheet_cache.h"

#include <cmath>

namespace gowc::engine {

SheetCacheBlock g_sheet_cache[128];   // @gow1 006a250c @gow2 007f43fc

// @gow1 001a66a4 @gow2 0029d108  (no callers) every block of the cache freed
void sheet_cache_clear() {
    for (auto& b : g_sheet_cache) b.owner = nullptr;
}

// @gow1 001a66c8 @gow2 0029d12c  the blocks of `owner` freed
void sheet_cache_forget(const void*, const void* owner) {
    for (auto& b : g_sheet_cache)
        if (b.owner.get() == owner) b.owner = nullptr;
}

// @gow1 001a6ea4 @gow2 0029d864  the segment from -> to through a cached face (from on its front, to behind it, by at least
// 0.0001 in plane distance): the hit's fraction, point and the face's normal
bool sheet_face_hit(const void*, Vec4 from, Vec4 to, const SheetFace* f, be<f32>* t_out, Vec4* normal, Vec4* point) {
    const u32 kind = u32(f->flags) & kFaceKindMask;
    if (kind == kFaceNone) return false;
    const f32 fx = from.x, fy = from.y, fz = from.z, fw = from.w;
    const f32 tx = to.x, ty = to.y, tz = to.z, tw = to.w;
    const f32 px = f->plane.x, py = f->plane.y, pz = f->plane.z, pw = f->plane.w;
    const f32 d0 = std::fmaf(fw, pw, std::fmaf(fz, pz, std::fmaf(px, fx, py * fy)));
    if (d0 < 0.0f) return false;
    const f32 d1 = std::fmaf(pw, tw, std::fmaf(pz, tz, std::fmaf(px, tx, py * ty)));
    if (!(d1 <= 0.0f)) return false;
    const f32 depth = d0 - d1;
    if (depth < 0.0001f) return false;
    const f32 dx = tx - fx, dy = ty - fy, dz = tz - fz;
    // the corners relative to `from`
    const f32 a0x = f32(f->v[0].x) - fx, a0y = f32(f->v[0].y) - fy, a0z = f32(f->v[0].z) - fz;
    const f32 a1x = f32(f->v[1].x) - fx, a1y = f32(f->v[1].y) - fy, a1z = f32(f->v[1].z) - fz;
    // which side of each edge the segment passes (the segment crossed with the corner directions)
    const f32 c0z = std::fmaf(dx, a0y, -(dy * a0x));
    const f32 c0y = std::fmaf(dz, a0x, -(dx * a0z));
    const f32 c0x = std::fmaf(dy, a0z, -(dz * a0y));
    if (std::fmaf(a1z, c0z, std::fmaf(a1x, c0x, a1y * c0y)) > 0.0f) return false;
    const f32 a2z = f32(f->v[2].z) - fz, a2y = f32(f->v[2].y) - fy, a2x = f32(f->v[2].x) - fx;
    const f32 c2y = std::fmaf(dz, a2x, -(dx * a2z));
    const f32 c2x = std::fmaf(dy, a2z, -(dz * a2y));
    const f32 c2z = std::fmaf(dx, a2y, -(dy * a2x));
    if (std::fmaf(a1z, c2z, std::fmaf(a1x, c2x, a1y * c2y)) < 0.0f) return false;
    if (kind == 0) {
        if (std::fmaf(a2z, c0z, std::fmaf(a2x, c0x, a2y * c0y)) < 0.0f) return false;
    } else {
        const f32 a3x = f32(f->v[3].x) - fx, a3y = f32(f->v[3].y) - fy, a3z = f32(f->v[3].z) - fz;
        if (std::fmaf(c0z, a3z, std::fmaf(c0x, a3x, c0y * a3y)) < 0.0f) return false;
        if (std::fmaf(c2z, a3z, std::fmaf(c2x, a3x, c2y * a3y)) > 0.0f) return false;
    }
    const f32 t = d0 / depth;
    *t_out = t;
    point->w = std::fmaf(tw - fw, t, fw);
    point->x = std::fmaf(dx, t, fx);
    point->y = std::fmaf(dy, t, fy);
    point->z = std::fmaf(dz, t, fz);
    normal->w = 0.0f;
    normal->x = px;
    normal->y = py;
    normal->z = pz;
    return true;
}

}  // namespace gowc::engine
