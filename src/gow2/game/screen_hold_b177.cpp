// SuperMedo God of War Collection PC - decompiled GOW2: the screen object's hold point for a held target and the
// "may the held target be thrown" test. Checked against the asm.
#include "gowc/types.h"
#include <cmath>
#include "gow1/engine/object.h"

namespace gowc::game {
u8* screen_obj2();                                   // 0x11f528 (camera_object2.cpp)
s32 screen_gate_near_c9(engine::Vec4 p);             // 0x1209c8 (pegasus_c9.cpp)
u8* record_24_point2(u8* out, const u8* o);          // 0x8855c (vslots_b173.cpp)
u32 flags24_bit1_b173(const u8* o);                  // 0x8858c
s32 flags24_bit2_b173(const u8* o);                  // 0x88844
s32 flags24_bit4_b173(const u8* o);                  // 0x88858

namespace {
f32 fl(const void* p, u32 off) { return *reinterpret_cast<const be<f32>*>(static_cast<const u8*>(p) + off); }
u32 word(const void* p, u32 off) { return *reinterpret_cast<const be<u32>*>(static_cast<const u8*>(p) + off); }
}  // namespace

// @gow2 00084be0  the point the screen object holds target `o` at: the screen node's world row 3 (its local row 3
// when it follows no joint) plus three axes, each scaled by a component of o's +0x568 record point (+0x24 -> +4..)
// times 16. Axis 1 = the screen's +0x478 (negated) crossed with +0x468, axis 2 = +0x468, axis 3 = -+0x478 (each
// xyzw). An axis whose record flag (bits 0 / 2 / 1) is clear: axis 1 its plain cross (w 0), axes 2 and 3 as they
// are. Set: the axis is flipped (by the point's sign: > 0 keeps +1, else -1) to point from o toward the screen,
// i.e. negated when it already faces away (dot with screen - o >= 0). Axis 1 then also tries the result through
// the screen gate (0x1209c8): the first sign whose point lies within the gate wins, else the +1-way one.
engine::Vec4* screen_hold_point_b177(engine::Vec4* out, u8* o) {
    const f32 ox = fl(o, 0xb8), oz = fl(o, 0xc0), oy = fl(o, 0xbc);
    auto* n = ptr<engine::WorldNode>(word(ptr<u8>(word(screen_obj2(), 4)), 4));
    const be<f32>* m = n->local.m;
    if (s16(n->joint) != -1) {
        if (u64(n->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(n, u64(engine::g_xform_stamp));
        m = n->world.m;
    }
    const f32 px = m[12], py = m[13], pz = m[14], pw = m[15];
    const f32 dy = py - oy;
    u8* s = screen_obj2();
    const f32 dx = px - ox, dz = pz - oz;
    const f32 nx = -fl(s, 0x478), ny = -fl(s, 0x47c), nz = -fl(s, 0x480), nw = -fl(s, 0x484);
    const f32 ax = fl(s, 0x468), az = fl(s, 0x470), ay = fl(s, 0x46c), aw = fl(s, 0x474);
    const f32 cx = std::fmaf(nz, ay, -(ny * az));
    const f32 cy = std::fmaf(nx, az, -(nz * ax));
    const f32 cz = std::fmaf(ny, ax, -(nx * ay));
    u8* rec = o + 0x568;
    be<f32> r[4];
    record_24_point2(reinterpret_cast<u8*>(r), rec);
    const f32 rx = r[0], ry = r[1], rz = r[2];
    f32 c1x, c1y, c1z, c1w;
    if (flags24_bit1_b173(rec) == 0) {
        c1x = cx; c1y = cy; c1z = cz; c1w = 0.0f;
    } else {
        const f32 sg = rx > 0.0f ? 1.0f : -1.0f;
        const f32 dot = std::fmaf(cz, dz, std::fmaf(cx, dx, cy * dy));
        auto at = [&](f32 k) {
            c1w = k * 0.0f; c1x = k * cx; c1y = k * cy; c1z = k * cz;
            screen_obj2();
            return screen_gate_near_c9(engine::Vec4{std::fmaf(c1x * rx, 16.0f, px), std::fmaf(c1y * rx, 16.0f, py),
                                                    std::fmaf(c1z * rx, 16.0f, pz), std::fmaf(c1w * rx, 16.0f, pw)});
        };
        if (!(dot < 0.0f && at(sg)) && !at(-sg)) {
            c1x = sg * cx; c1w = sg * 0.0f; c1y = sg * cy; c1z = sg * cz;
        }
    }
    f32 a2x = ax, a2y = ay, a2z = az, a2w = aw;
    if (flags24_bit4_b173(rec)) {
        f32 k = ry > 0.0f ? 1.0f : -1.0f;
        if (!(std::fmaf(dz, az, std::fmaf(dx, ax, dy * ay)) < 0.0f)) k = -k;
        a2x = k * ax; a2w = k * aw; a2z = k * az; a2y = k * ay;
    }
    f32 a3x = nx, a3y = ny, a3z = nz, a3w = nw;
    if (flags24_bit2_b173(rec)) {
        f32 k = rz > 0.0f ? 1.0f : -1.0f;
        if (!(std::fmaf(nz, dz, std::fmaf(nx, dx, ny * dy)) < 0.0f)) k = -k;
        a3x = k * nx; a3w = k * nw; a3z = k * nz; a3y = k * ny;
    }
    const f32 k1 = rx * 16.0f, k2 = ry * 16.0f, k3 = rz * 16.0f;
    out->w = std::fmaf(k3, a3w, std::fmaf(k2, a2w, std::fmaf(k1, c1w, pw)));
    out->x = std::fmaf(k3, a3x, std::fmaf(k2, a2x, std::fmaf(k1, c1x, px)));
    out->y = std::fmaf(k3, a3y, std::fmaf(k2, a2y, std::fmaf(k1, c1y, py)));
    out->z = std::fmaf(k3, a3z, std::fmaf(k2, a2z, std::fmaf(k1, c1z, pz)));
    return out;
}

// @gow2 00085308  1 while target `o` (its +0xb8 place) is within reach of its hold point (0x84be0): the reach is
// (+0x5e0 +0x10's relative record +0x18)^2 x 256 (no record: 0, never)
u32 held_target_in_reach_b177(u32 o) {
    u8* t = ptr<u8>(o);
    const f32 z = fl(t, 0xc0), y = fl(t, 0xbc), x = fl(t, 0xb8);
    engine::Vec4 p;
    screen_hold_point_b177(&p, t);
    const u32 rec = word(t, 0x5e0) + 0x10;
    const f32 dz = z - f32(p.z), dy = y - f32(p.y), dx = x - f32(p.x);
    f32 reach = 0.0f;
    const u32 off = word(ptr<u8>(rec), 0);
    const u32 at = off + rec;
    if (off != 0 && at != 0) {
        const f32 r = fl(ptr<u8>(at), 0x18);
        reach = (r * r) * 256.0f;
    }
    return reach > std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)) ? 1u : 0u;
}

f32 float_28_14_b173(const u8* p);                   // 0x88540 (vslots_b173.cpp)

// @gow2 0008886c  the hold record o (+0x20 the target) set to rec, or with rec 0 to the target's +0x5e0 +0xc
// relative record (none: 0); +0x2c its +0x14 (0x88540), +0x40 = +0x44 its word 0 x 16, +0x3c its word 1 x 16
void hold_record_set_b177(u8* o, u32 rec) {
    if (rec == 0) {
        const u32 at = word(ptr<u8>(word(o, 0x20)), 0x5e0) + 0xc;
        const u32 off = word(ptr<u8>(at), 0);
        rec = off ? off + at : 0u;
    }
    *reinterpret_cast<be<u32>*>(o + 0x28) = rec;
    *reinterpret_cast<be<f32>*>(o + 0x2c) = float_28_14_b173(o);
    const u8* r = ptr<u8>(word(o, 0x28));
    const f32 a = fl(r, 0) * 16.0f;
    *reinterpret_cast<be<f32>*>(o + 0x44) = a;
    *reinterpret_cast<be<f32>*>(o + 0x40) = a;
    *reinterpret_cast<be<f32>*>(o + 0x3c) = fl(r, 4) * 16.0f;
}

}  // namespace gowc::game
