// SuperMedo God of War Collection PC - decompiled GOW2: the blood pools (GOW2 only). Where a drop of blood lands
// (blood_spots2.cpp) a pool is registered in a list of the 0x5701b0 block; a drop landing inside a pool of the same
// key grows that pool instead. A pool touches (its flags as the query's category) the creatures standing in it: their
// template's footprint list (+0x3c0, creature2.cpp) takes the pool's key and kind, and the footsteps that follow
// (move event 29) put a footprint decal (the list entry's particle system) on the ground until the list runs dry.
// The block: +0 the live footprint lists (linked by +8), +4 the 8 pools (0x2c each), +0x164 / +0x168 the active /
// free pools, +0x174 the touch phase (0..3: a pool touches on its phase only), +0x178 the level's own footprint list
// (GBL +0x3e8), +0x17c bits 1 / 2 / 4: that list, the frame handle, the pools made.
#include <cmath>
#include "gow1/engine/model.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"
#include "gow1/particle/particle_writer.h"
#include "gow2/engine/coll2.h"
#include "gow2/game/c4_handle2.h"

extern "C" {
// GOW2 globals (not named yet)
extern gowc::u8 g_005701b0[0x180];   // the blood pools' block (BloodPools2 at +0x164)
extern gowc::be<gowc::u32> g_00576790;   // the "GBL_Global" block (+0x3e8 the level's footprint list)
extern gowc::be<gowc::u32> g_006b9ce8;   // the default level
extern gowc::be<gowc::u32> g_0057683c;   // a material's ground flags word's offset
extern gowc::bep<void> g_00577518;       // the object handle table
extern gowc::be<gowc::f32> g_0056baf0;   // the frame step (60ths)
extern gowc::be<gowc::f32> g_0056bafc[]; // the time-scale groups' rates
extern gowc::be<gowc::f32> g_0056bcb8;   // FLT_MAX
}

namespace gowc::game {

namespace {

struct BloodPool2 {
    engine::Vec4 pos;          // 0x00
    bep<BloodPool2> next;      // 0x10
    be<f32> radius;            // 0x14
    be<f32> life;              // 0x18 the pool with the least is reused when none is free
    be<f32> fade;              // 0x1c
    be<u32> flags;             // 0x20
    be<u16> kind;              // 0x24
    be<u16> cls;               // 0x26 the counter it counts in
    be<u16> key;               // 0x28 pools only grow into pools of their own key
    u8 _2a[2];
};
GOWC_SIZE(BloodPool2, 0x2c);

struct BloodPools2 {
    bep<BloodPool2> active;    // 0x164
    bep<BloodPool2> free;      // 0x168
    be<u16> counts[3];         // 0x16c per cls
    u8 _172[0xa];
    be<u32> flags;             // 0x17c bit 4: pools are kept
};
GOWC_SIZE(BloodPools2, 0x1c);

BloodPools2& pools() { return *reinterpret_cast<BloodPools2*>(g_005701b0 + 0x164); }

}  // namespace

// @gow2 00011628  a pool at pos: inside an existing pool of the same key (within reach + both radii) the two merge
// into one around both; else a free entry, else the one with the least life. 1 when kept, 0 when pools are off.
s32 blood_pool_add2(engine::Vec4 pos, f32 radius, f32 life, f32 reach, f32 fade, u32 flags, u16 kind, u16 key) {
    BloodPools2& g = pools();
    if (!(u32(g.flags) & 4)) return 0;
    f32 x = pos.x, y = pos.y, z = pos.z, w = pos.w;
    reach = reach + radius;
    BloodPool2* e = nullptr;
    for (BloodPool2* it = g.active.get(); it; it = it->next.get()) {
        if (u16(it->key) != key) continue;
        const f32 dy = f32(it->pos.y) - y, dx = f32(it->pos.x) - x, dz = f32(it->pos.z) - z;
        const f32 dw = f32(it->pos.w) - w;
        const f32 lim = reach + f32(it->radius);
        const f32 dist = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
        if (!(lim >= dist)) continue;
        const f32 grown = (dist + (f32(it->radius) + radius)) * 0.5f;
        if (dist > 0.001f) {   // the centre moves so that both pools fit
            const f32 k = (grown - radius) / dist;
            w = std::fmaf(dw, k, w);
            x = std::fmaf(dx, k, x);
            y = std::fmaf(dy, k, y);
            z = std::fmaf(dz, k, z);
        }
        radius = grown;
        e = it;
        break;
    }
    if (e) {
        g.counts[u16(e->cls)] = u16(g.counts[u16(e->cls)] - 1);
    } else if (BloodPool2* f = g.free.get()) {
        g.free = f->next;
        f->next = g.active;
        g.active = f;
        e = f;
    } else {
        e = g.active.get();
        f32 least = e->life;
        for (BloodPool2* it = e->next.get(); it; it = it->next.get()) {
            if (f32(it->life) < least) {
                least = it->life;
                e = it;
            }
        }
        g.counts[u16(e->cls)] = u16(g.counts[u16(e->cls)] - 1);
    }
    e->pos.x = x;
    e->pos.y = y;
    e->pos.z = z;
    e->pos.w = w;
    e->radius = radius;
    e->life = life;
    e->flags = flags;
    e->fade = fade;
    e->kind = kind;
    e->key = key;
    e->cls = 0;
    // (the PS3 compares the counters with the counter index, not with the counter: cls stays 0)
    for (u16 i = 1; i != 3; ++i)
        if (u16(g.counts[i]) < u16(e->cls)) e->cls = i;
    g.counts[u16(e->cls)] = u16(g.counts[u16(e->cls)] + 1);
    return 1;
}


// ---- the footprints (GOW2 0x10700..0x113b4, 0x1183c)

u8* inst_list_build2(const u8* src, s32 n);   // 0x10eb0 (creature2.cpp)

namespace {
u8* blk() { return g_005701b0; }
be<u32>& bw(u32 off) { return *reinterpret_cast<be<u32>*>(g_005701b0 + off); }
be<u32>& lw(u8* b, u32 off) { return *reinterpret_cast<be<u32>*>(b + off); }
be<u16>& lh(u8* b, u32 off) { return *reinterpret_cast<be<u16>*>(b + off); }
be<f32>& lf(u8* b, u32 off) { return *reinterpret_cast<be<f32>*>(b + off); }
u8* p8(u32 a) { return ptr<u8>(a); }
u8* handle_obj(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    u8* ent = p8(addr_of(g_00577518.get()) + 8 + (h & 0x1ff) * 12);
    return u32(lw(ent, 0)) == h ? p8(lw(ent, 8)) : nullptr;
}
}  // namespace

// @gow2 00010700  a footprint list stepped into pool `pool`: put on the live list when it was dry (+6 = its key), the
// pool's kind (+0x24 & 3) making it wet for the pool's fade (+0xc / +0x10), and the key it takes (+0x28)
void footprints_soak2(u8* l, u8* pool) {
    if (!(u32(lh(l, 2)) & 3)) {
        lw(l, 8) = bw(0);
        bw(0) = addr_of(l);
        lh(l, 6) = lh(l, 4);
    }
    if (u32(lh(pool, 0x24)) & 3) {
        lf(l, 0xc) = lf(pool, 0x1c);
        lf(l, 0x10) = lf(pool, 0x1c);
        lh(l, 2) = u16((u32(lh(pool, 0x24)) & 3) | u32(lh(l, 2)));
    }
    lh(l, 4) = lh(pool, 0x28);
}

// @gow2 00010770  the live footprint lists aged by dt (kind bit 1: the time +0xc runs down); run dry (below 0) one
// loses its kind, takes back its own key (+6) and leaves the live list. (As on the PS3 the walk's previous entry is
// the one just looked at, even when that one was taken off.)
s32 footprints_age2(f32 dt) {
    u32 prev = 0;
    for (u32 cur = bw(0); cur != 0;) {
        u8* l = p8(cur);
        const u16 fl = lh(l, 2);
        if (u32(fl) & 3) {
            if (u32(fl) & 1) lf(l, 0xc) = f32(lf(l, 0xc)) - dt;
            if (f32(lf(l, 0xc)) < 0.0f) {
                lh(l, 2) = u16(u32(fl) & 0xfffcu);
                lh(l, 4) = lh(l, 6);
                if (prev)
                    lw(p8(prev), 8) = lw(l, 8);
                else
                    bw(0) = lw(l, 8);
            }
        }
        prev = cur;
        cur = lw(l, 8);
    }
    return 1;
}

// @gow2 00010828  the pools made: the 8 entries (+4, 0x2c each) chained as the free list, none active, counters 0
s32 blood_pools_make2() {
    for (u32 i = 0; i < 7; ++i) bw(0x14 + i * 0x2c) = addr_of(blk()) + 0x30 + i * 0x2c;
    bw(0x168) = addr_of(blk()) + 4;
    lh(blk(), 0x174) = 0;
    bw(0x148) = 0u;
    bw(0x164) = 0u;
    for (u32 i = 0; i < 4; ++i) lh(blk(), 0x16c + i * 2) = 0;
    return 1;
}

// @gow2 000108bc  a footprint: list entry `e` ({+0 the particle system, +4 / +8 the side / up sizes}) at `at`; a
// segment along `dir` (* 16 * size) through it finds the ground (not ground flag 4), whose point and normal are used
// (else at / dir as given); the print faces the normal, turned by `up` (the side axis the other way with `flip` 0),
// written as one particle: its time (a * the system definition's +0x44 after the batch's birth), the point 0.1 off
// the ground, no velocity, its side and up axes
void footprint_put2(u8* e, u8* /*list*/, engine::Vec4 at, engine::Vec4 dir, f32 a, engine::Vec4 up, s32 flip, f32 size) {
    const f32 k = size * 16.0f;
    const f32 dx = k * f32(dir.x), dy = k * f32(dir.y), dz = k * f32(dir.z), dw = k * f32(dir.w);
    f32 px = at.x, py = at.y, pz = at.z;
    f32 nx = dir.x, ny = dir.y, nz = dir.z;
    const f32 ux = up.x, uy = up.y, uz = up.z;
    CollQuery2& q = coll_query2();
    q._00 = 0x80000000u;
    q._20 = 0u;
    q.mask = 0x4d330042u;
    q.flags = 2u;
    q.report = nullptr;
    q._10[0] = 0u;
    q._10[1] = 0u;
    q._10[2] = 0u;
    q.data = 0u;
    const engine::Vec4 from{f32(at.x) - dx, f32(at.y) - dy, f32(at.z) - dz, f32(at.w) - dw};
    const engine::Vec4 to{dx + f32(at.x), dy + f32(at.y), dz + f32(at.z), dw + f32(at.w)};
    if (level_hit_segment2(u32(g_006b9ce8), from, to) != 0) {
        const CollHit2& h = coll_hit2();
        if (u32(*ptr<be<u32>>(u32(h.material) + u32(g_0057683c))) & 4) return;
        nx = h.normal.x, ny = h.normal.y, nz = h.normal.z;
        px = h.point.x, py = h.point.y, pz = h.point.z;
    }
    // s = n x up, unit (when not 0)
    f32 sy = std::fmaf(nz, ux, -(nx * uz)), sx = std::fmaf(ny, uz, -(nz * uy)), sz = std::fmaf(nx, uy, -(ny * ux));
    const f32 len = std::sqrt(std::fmaf(sz, sz, std::fmaf(sx, sx, sy * sy)));
    if (len != 0.0f) {
        const f32 r = 1.0f / len;
        sz *= r, sx *= r, sy *= r;
    }
    // t = s x n (the print's up)
    const f32 tx = std::fmaf(nz, sy, -(ny * sz)), ty = std::fmaf(nx, sz, -(nz * sx)), tz = std::fmaf(ny, sx, -(nx * sy));
    f32 bx, by, bz;   // its side: t x n, or n x t
    if (flip != 0) {
        bx = std::fmaf(ty, nz, -(tz * ny));
        by = std::fmaf(tz, nx, -(tx * nz));
        bz = std::fmaf(tx, ny, -(ty * nx));
    } else {
        bx = std::fmaf(tz, ny, -(ty * nz));
        by = std::fmaf(tx, nz, -(tz * nx));
        bz = std::fmaf(ty, nx, -(tx * ny));
    }
    particle::ParticleWriter wr;
    auto* sys = ptr<engine::C13Part>(u32(lw(e, 0)));
    const f32 side = lf(e, 4), upsz = lf(e, 8);
    particle::writer_begin(&wr, sys, 1);
    if (s32(wr.count) == 0) return;
    const u8* fmt = wr.format.get();
    const u32 def = *ptr<be<u32>>(addr_of(sys) + 0x1c);
    *particle::writer_field(wr, fmt[0], 0xfc) = std::fmaf(a, f32(*ptr<be<f32>>(def + 0x44)), f32(wr.birth));
    be<f32>* f1 = particle::writer_field(wr, fmt[1], 0xf0);
    f1[2] = std::fmaf(nz, 0.1f, pz);
    f1[0] = std::fmaf(nx, 0.1f, px);
    f1[1] = std::fmaf(ny, 0.1f, py);
    be<f32>* f2 = particle::writer_field(wr, fmt[2], 0xf0);
    f2[2] = 0.0f;
    f2[0] = 0.0f;
    f2[1] = 0.0f;
    be<f32>* f4 = particle::writer_field(wr, fmt[4], 0xf0);
    f4[2] = side * bz;
    f4[0] = side * bx;
    f4[1] = side * by;
    be<f32>* f5 = particle::writer_field(wr, fmt[5], 0xf0);
    f5[2] = tz * upsz;
    f5[0] = tx * upsz;
    f5[1] = ty * upsz;
}

s32 blood_pool_touch_report2();

// @gow2 00010cdc  the active pools aged by dt: a pool out of life goes back to the free list; one whose phase (+0x26)
// is this frame's touches what stands in it (level_touch_bounds2, its flags as the category, report 0x1183c). Then
// the phase steps (0..3)
s32 blood_pools_age2(f32 dt) {
    u32 prev = 0;
    for (u32 cur = bw(0x164); cur != 0;) {
        u8* pl = p8(cur);
        lf(pl, 0x18) = f32(lf(pl, 0x18)) - dt;
        if (f32(lf(pl, 0x18)) < 0.0f) {
            const u32 next = lw(pl, 0x10);
            if (prev)
                lw(p8(prev), 0x10) = next;
            else
                bw(0x164) = next;
            lw(pl, 0x10) = bw(0x168);
            bw(0x168) = cur;
            cur = next;
            continue;
        }
        if (u16(lh(pl, 0x26)) == u16(lh(blk(), 0x174))) {
            CollQuery2& q = coll_query2();
            q.data = cur;
            q.mask = 0u;
            q._00 = lw(pl, 0x20);
            q.report = blood_pool_touch_report2;
            q.flags = 2u;
            q._10[0] = 0u;
            q._10[1] = 0u;
            q._10[2] = 0u;
            q._20 = 0u;
            level_touch_bounds2(lf(pl, 0x14), u32(g_006b9ce8),
                                engine::Vec4{lf(pl, 0), lf(pl, 4), lf(pl, 8), lf(pl, 0xc)});
        }
        prev = cur;
        cur = lw(pl, 0x10);
    }
    lh(blk(), 0x174) = u16((u32(lh(blk(), 0x174)) + 1) & 3);
    return 1;
}

// @gow2 0001183c  a pool's touch: the shape's owner instance (+0x18) of kind 0x80000 whose first object (handle) has a
// footprint list (+0x3c0), within 0.75 of the pool's radius of the pool's place: the list soaks (0x10700)
s32 blood_pool_touch_report2() {
    const u32 shape = u32(coll_hit2().shape);
    u8* in = p8(*ptr<be<u32>>(shape + 0x18));
    u32 h = 0;
    if (const u32 ring = lw(in, 0xf4)) {
        for (u32 n = *ptr<be<u32>>(ring); n != ring; n = *ptr<be<u32>>(n))
            if ((u32(*ptr<be<u32>>(n + 8)) & 0xe0000000u) == 0) {
                h = *ptr<be<u32>>(n + 8);
                break;
            }
    }
    u8* obj = handle_obj(h);
    if (!(u32(lw(in, 0xec)) & 0x80000u)) return 0xb;
    if (!obj || !u32(lw(obj, 0x3c0))) return 0xb;   // (the PS3 reads near address 0 without an object)
    u8* oi = p8(lw(obj, 4));
    u8* m = oi + 0x20;
    if (s16(u16(lh(oi, 0x60))) != -1) {
        if (u64(*reinterpret_cast<be<u64>*>(oi + 0x68)) != u64(engine::g_xform_stamp))
            engine::node_update_world(reinterpret_cast<engine::WorldNode*>(oi), engine::g_xform_stamp);
        m = oi + 0x70;
    }
    u8* pool = p8(u32(coll_query2().data));
    const f32 dy = f32(lf(pool, 4)) - f32(lf(m, 0x34)), dx = f32(lf(pool, 0)) - f32(lf(m, 0x30)),
              dz = f32(lf(pool, 8)) - f32(lf(m, 0x38));
    const f32 d = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
    if (!(f32(lf(pool, 0x14)) * 0.75f > d)) return 0xb;
    footprints_soak2(p8(lw(obj, 0x3c0)), pool);
    return 0xb;
}

// @gow2 00010e64  the frame handle's run: the pools, then the footprints, aged by the frame step (time group 0)
s32 blood_pools_frame2() {
    const f32 dt = f32(g_0056bafc[0]) * f32(g_0056baf0);
    blood_pools_age2(dt);
    return footprints_age2(dt);
}

// @gow2 00011124  a footprint list let go: a wet one is dried first (+0xc -1, an aging pass), then freed
void footprints_free2(u8* l) {
    if (!l) return;
    if (u32(lh(l, 2)) & 3) {
        lf(l, 0xc) = -1.0f;
        footprints_age2(0.0f);
    }
    mem::free(l);
}

// @gow2 00011184  the frame handle's release: every footprint list dried, the level's list freed, the flags 0
void blood_pools_release2(u8* /*o*/) {
    footprints_age2(f32(g_0056bcb8));
    footprints_free2(p8(bw(0x178)));
    bw(0x17c) = 0u;
    bw(0x178) = 0u;
}

// @gow2 000111cc  made on first use: the level's footprint list (GBL +0x3e8: count in the low 12 bits, the entries
// self-relative in the top 20), the frame handle (params +0x1e 0x1000, released by 0x11184), the pools
s32 blood_pools_start2() {
    if (u32(bw(0x17c)) == 7) return 1;
    const u32 g = u32(g_00576790);
    const u32 word = *ptr<be<u32>>(g + 0x3e8);
    if (const s32 n = s32(word & 0xfff); n > 0) {
        const s32 o = s32(word);
        const u32 src = o ? u32((g + 0x3e8) + u32(o >> 12)) : 0u;
        bw(0x178) = addr_of(inst_list_build2(p8(src), n));
        bw(0x17c) = u32(bw(0x17c)) | 1u;
    }
    if (!(u32(bw(0x17c)) & 2)) {
        engine::ObjHdr* h = c4_handle_create2(0x1000, reinterpret_cast<void*>(blood_pools_frame2));   // (name 0x4c00b0 empty)
        *reinterpret_cast<bfn<void(u8*)>*>(reinterpret_cast<u8*>(h) + 0x48) = blood_pools_release2;
        engine::ObjClass* m = engine::obj_class_of(h);
        m->vt->activate(m, h);
        bw(0x17c) = u32(bw(0x17c)) | 2u;
    }
    if (u32(bw(0x17c)) & 4) return 1;
    blood_pools_make2();
    bw(0x17c) = u32(bw(0x17c)) | 4u;
    return 1;
}

// @gow2 000113b4  (move event 29) a footprint of kind `kind` at `at` for creature `cr`: its own footprint list
// (+0x3c0), then the level's, is searched for an entry of the kind and the list's current key; found, a wet list
// (kind bit 2) loses 1 from its time and the print is put (0x108bc, size `size`, `flip`)
void footprint_step2(s32 kind, engine::Vec4 at, engine::Vec4 dir, f32 size, engine::Vec4 up, s32 flip, u8* cr) {
    if (u32(bw(0x17c)) != 7) blood_pools_start2();
    u32 l = cr ? u32(lw(cr, 0x3c0)) : 0u;
    if (!l) l = bw(0x178);
    while (l) {
        u8* hd = p8(l);
        const s32 n = s16(u16(lh(hd, 0)));
        const u16 key = lh(hd, 4);
        for (s32 i = 0; i < n; ++i) {
            u8* e = hd + 0x14 + i * 0x10;
            if (u16(lh(e, 0xc)) != u16(kind) || u16(lh(e, 0xe)) != key) continue;
            const u16 fl = lh(hd, 2);
            if ((u32(fl) & 3) && (u32(fl) & 2)) lf(hd, 0xc) = f32(lf(hd, 0xc)) - 1.0f;
            footprint_put2(e, hd, at, dir, 0.0f, up, flip, size);
            return;
        }
        if (l == u32(bw(0x178))) return;
        l = bw(0x178);
    }
}

// @gow2 0001087c  the pools made again and the block's first word (0x5701b0) cleared
void blood_pools_reset2() {
    blood_pools_make2();
    bw(0) = 0u;
}

}  // namespace gowc::game
