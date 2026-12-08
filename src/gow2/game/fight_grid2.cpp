// SuperMedo God of War Collection PC - decompiled GOW2: the fight grid's cell test and its site cache (GOW1:
// src/gow1/foe/fight_grid.cpp grid_cell_blocked 0xda998). The grid's placement (0xf3478) is GOW1's code, shared in
// src/engine/game/fight_grid_place.cpp. What GOW2 changed: the site cache (0x576b08: +0 the count, +8 {site, uses}
// pairs, +0x104 the frame of its last change) keeps sites with a bounding sphere (+0 centre, +0xc radius) on their
// waypoint (+0x10; +0x14 the width field), and a cell is free when the sphere reaches the cell's middle and any
// point of the waypoint (not only the nearest) lies inside the cell.
#include <cmath>

#include "gow1/engine/frame_registry.h"
#include "gow1/engine/model.h"
#include "gow1/engine/object.h"
#include "gow1/foe/fight_grid.h"
#include "gow1/game/player.h"

extern "C" {
extern gowc::u8 g_00576b08[0x160];   // the patrol site cache (unit_inits.cpp makes its buffers)
}

namespace gowc::foe {

namespace {
u32 word(const u8* p, u32 off) { return u32(*reinterpret_cast<const be<u32>*>(p + off)); }
f32 flt(const u8* p, u32 off) { return *reinterpret_cast<const be<f32>*>(p + off); }
f32 row(const WatchedXform* w, u32 r, u32 c) { return w->m.m[r * 4 + c]; }
}  // namespace

// the site cache's change frame (GOW1: g_hero_statics +0x384)
u32 grid_sites_changed() { return word(g_00576b08, 0x104); }

// @gow2 000529b4  the first point of the site's waypoint inside the cell around `c` (frame `m`: the point's width x16
// across rows 0 / 2, 64 up / down row 1); 0xffff when none
u16 site_point_in_cell2(const u8* site, engine::Vec4 c, const be<f32>* m) {
    const u8* wp = ptr<u8>(word(site, 0x10));
    const u32 n = *reinterpret_cast<const be<u16>*>(ptr<u8>(word(wp, 0x20)) + 0x2e);
    for (u32 i = 0; i < n; i = u16(i + 1)) {
        engine::Vec4 p;
        engine::waypoint_point(&p, wp, u16(i));
        wp = ptr<u8>(word(site, 0x10));
        const f32 dy = f32(p.y) - c.y, dx = f32(p.x) - c.x, dz = f32(p.z) - c.z;
        const u32 at = word(wp, 0x30) + word(site, 0x14) + i * word(ptr<u8>(word(wp, 0x20)), 0x4c);
        const f32 half = f32(*ptr<be<f32>>(at)) * 16.0f;
        if (!(half > std::fabs(std::fmaf(dz, m[2], std::fmaf(dx, m[0], dy * f32(m[1])))))) continue;
        if (!(half > std::fabs(std::fmaf(dz, m[10], std::fmaf(dx, m[8], dy * f32(m[9])))))) continue;
        if (std::fabs(std::fmaf(dz, m[6], std::fmaf(dx, m[4], dy * f32(m[5])))) < 64.0f) return u16(i);
    }
    return 0xffff;
}

// @gow2 000f30dc  (GOW1 grid_cell_blocked 0xda998) cell `i` blocked: no cached site whose sphere (moved with its
// waypoint's instance when the waypoint moves) reaches the cell's middle has a waypoint point inside the cell;
// 0 when one does
u32 grid_cell_blocked(const WatchedXform* w, s32 i) {
    const f32 a = f32(s64(i / 11 - 5)) * 32.0f;
    const f32 b = f32(s64(i % 11 - 5)) * 32.0f;
    const f32 cw = std::fmaf(b, row(w, 2, 3), std::fmaf(a, row(w, 0, 3), row(w, 3, 3)));
    const f32 cx = std::fmaf(b, row(w, 2, 0), std::fmaf(a, row(w, 0, 0), row(w, 3, 0)));
    const f32 cy = std::fmaf(b, row(w, 2, 1), std::fmaf(a, row(w, 0, 1), row(w, 3, 1)));
    const f32 cz = std::fmaf(b, row(w, 2, 2), std::fmaf(a, row(w, 0, 2), row(w, 3, 2)));
    const s32 count = s32(word(g_00576b08, 0));
    for (s32 k = 0; k < count; ++k) {
        const u8* site = ptr<u8>(word(g_00576b08, 8 + 8 * u32(k)));
        if (!site) continue;
        f32 x = flt(site, 0), y = flt(site, 4), z = flt(site, 8);
        const u8* wp = ptr<u8>(word(site, 0x10));
        if (word(ptr<u8>(word(wp, 0x20)), 8) != 0) {
            auto* in = ptr<engine::Instance>(word(wp, 0x18));
            engine::Model* m = in ? in->model.get() : nullptr;
            if (m) {
                const be<f32>* r = m->root.m;
                if (s32(*reinterpret_cast<const be<s32>*>(m->skel.get() + 0x18)) < 0)
                    r = m->local_joints.get()[u16(m->root_joint)].m;
                const f32 aw = std::fmaf(z, r[11], std::fmaf(x, r[3], y * f32(r[7]))) + f32(r[15]);
                const f32 ax = std::fmaf(z, r[8], std::fmaf(x, r[0], y * f32(r[4]))) + f32(r[12]);
                const f32 ay = std::fmaf(z, r[9], std::fmaf(x, r[1], y * f32(r[5]))) + f32(r[13]);
                const f32 az = std::fmaf(z, r[10], std::fmaf(x, r[2], y * f32(r[6]))) + f32(r[14]);
                const be<f32>* n = in->local.m;
                if (s16(in->joint) != -1) {
                    if (u64(in->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(in, engine::g_xform_stamp);
                    n = in->world.m;
                }
                z = std::fmaf(aw, n[14], std::fmaf(az, n[10], std::fmaf(ax, n[2], ay * f32(n[6]))));
                x = std::fmaf(aw, n[12], std::fmaf(az, n[8], std::fmaf(ax, n[0], ay * f32(n[4]))));
                y = std::fmaf(aw, n[13], std::fmaf(az, n[9], std::fmaf(ax, n[1], ay * f32(n[5]))));
            }
        }
        const f32 dy = y - cy, dx = x - cx, dz = z - cz;
        const f32 d = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
        if (!(flt(site, 0xc) > d)) continue;
        if (site_point_in_cell2(site, engine::Vec4{cx, cy, cz, cw}, w->m.m) != 0xffff) return 0;
    }
    return 1;
}

}  // namespace gowc::foe
