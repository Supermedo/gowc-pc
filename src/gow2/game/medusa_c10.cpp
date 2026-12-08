// SuperMedo God of War Collection PC - decompiled GOW2: the Medusa magic's gaze: a Medusa
// script's step (0x11ac18), its touch report (0x11941c), the line test (0x11882c) and that test's report (0x118900).
// Each checked against the asm.
//
// The script's state (the command's +0x50): +0 its record, +4 the gaze effect's handle, +0x14 the cone's cosine, +0x18
// the time it ran, +0x1c the creature's joint the gaze leaves from. The record: +0x14 flags (1: along the joint, 2: a
// held stun), +0x1c the reach (feet), +0x20 the near range (feet), +0x24 the effect's turn blend, +0x28 the time,
// +0x2c the stun rate, +0x30 the name of the stone body's object.
// The touch data (on the stack, the query's +0x1c): +0 the joint's place, +0x10 the gaze's direction, +0x20 the
// place again, +0x30 the reach squared, +0x34 the cosine, +0x38 the near range squared, +0x3c how many creatures
// were found (listed in the scratch block, mem::g_mem.scratch).
#include "gowc/types.h"
#include <cmath>
#include <cstring>
#include "gow1/engine/model.h"
#include "gow1/engine/model_obj.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"
#include "gow2/engine/coll2.h"
#include "sdk/libc.h"
#include "gow1/render/video.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577968;   // the player
extern gowc::be<gowc::u32> g_00577518;   // the object handle table
extern gowc::be<gowc::u32> g_006b9ce8;   // the default collision level
extern gowc::be<gowc::u32> g_007f43f8;   // the scratch block's user
extern gowc::be<gowc::u32> g_00576758;   // (nonzero: every creature counts as having flag 0x1000000)
extern gowc::be<gowc::f32> g_0056baf0;   // the frame step (60ths)
extern gowc::be<gowc::f32> g_0056bafc[3];   // the time-scale groups' rates
}

namespace gowc::game {
s32 record_mode_1_or_2_b173(const u8* o);               // 0x53c68 (vslots_b173.cpp)
void player_hint2(void* p, u32 n);                      // 0x8a91c (player_steps2.cpp)
u32 cone_test2(f32 cos, f32 len, engine::Vec4 origin, engine::Vec4 dir, engine::Vec4 p);   // 0x118310 (sonic_scream2.cpp)
void move_events2(u8* m);                               // 0xea0ec (move_events2.cpp)
void creature_stun2(f32 t, u8* c, u8* by, u32 unused, u32 hold);   // 0x633cc (combat_contact2.cpp)
u32 body_find_named2(u8* body, u32 hash);               // 0xe3bcc (reactive2.cpp)
u8* hv_target2(u8* hv);                                 // 0xe35a0 (hit_volume2.cpp)

namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
be<f32>& f(void* base, u32 off) { return at<be<f32>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }

// the handle table entry of h (its +8 the object)
u8* entry_of(u32 h) { return p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12); }
// the first handle in the owner's ring (+0xf4) whose top three bits are `tag` (0: none)
u32 ring_handle(u8* own, u32 tag) {
    const u32 ring = w(own, 0xf4);
    if (!ring) return 0;
    for (u32 n = w(p8(ring), 0); n != ring; n = w(p8(n), 0)) {
        const u32 h = w(p8(n), 8);
        if ((h & 0xe0000000u) == tag) return h;
    }
    return 0;
}
// the node's matrix: its local one (+0x20) without a joint (+0x60 -1), else its world one (+0x70), updated first
// when stale
const engine::Mat4* xform_of(u8* in) {
    if (s16(at<be<u16>>(in, 0x60)) == -1) return reinterpret_cast<const engine::Mat4*>(in + 0x20);
    if (u64(at<be<u64>>(in, 0x68)) != u64(engine::g_xform_stamp))
        engine::node_update_world(reinterpret_cast<engine::WorldNode*>(in), engine::g_xform_stamp);
    return reinterpret_cast<const engine::Mat4*>(in + 0x70);
}
engine::Vec4 v4(f32 x, f32 y, f32 z, f32 ww) { return engine::Vec4{x, y, z, ww}; }
engine::Vec4 vat(u8* p) { return v4(f(p, 0), f(p, 4), f(p, 8), f(p, 0xc)); }
}  // namespace

// @gow2 00118900  the line test's report: a contact whose owner (its shape's +0x18) is a creature (+0xec 0x100000)
// stops the line when the object of the owner's first 0x40000000-tagged handle is in mode 1 or 2 (0x53c68): 0xb, else
// 0 (goes on). NB with no such object the PS3 reads its mode through null; the PC goes on.
s32 medusa_line_report_c10() {
    const u32 shape = coll_hit2().shape;
    if (!shape) return 0;
    u8* own = p8(w(p8(shape), 0x18));
    if (!own || !(u32(w(own, 0xec)) & 0x100000)) return 0;
    const u32 h = ring_handle(own, 0x40000000u);
    u8* obj = nullptr;
    if ((h & 0xe0000000u) == 0x40000000u) {
        u8* e = entry_of(h);
        if (u32(w(e, 0)) == h) obj = p8(w(e, 8));
    }
    if (!obj) return 0;
    return record_mode_1_or_2_b173(obj) ? 0xb : 0;
}

// @gow2 0011882c  whether the line from -> to hits the world (category 0x80000000, mask 0x4d330040, flags 2) apart
// from instance `in`, a stone creature stopping it (the report above)
s32 medusa_line_hits_c10(engine::Vec4 from, engine::Vec4 to, u32 in) {
    CollQuery2& q = coll_query2();
    q._10[1] = in;
    q._00 = 0x80000000u;
    q._20 = 0u;
    q.mask = 0x4d330040u;
    q.flags = 2u;
    q.report = medusa_line_report_c10;
    q._10[0] = 0u;
    q._10[2] = 0u;
    q.data = 0u;
    return s32(level_hit_segment2(u32(g_006b9ce8), from, to));
}

// @gow2 0011941c  the gaze's touch report (always goes on: 0xb). A contact's owner (+0x18 of its shape) with
// +0xec 0x880000: the object of its first plain handle, when live, is listed (the scratch block taken, user 100) if
// it is in front of the joint (along the gaze), inside the reach, and inside the near range or the cone (its height
// slot 24 x 16 up from its place). Without that object: touching the player's hero's own instance (the query's
// skip word), a "gome..." owner shows hint 0x15. NB a contact without a shape: the PS3 reads through null; the PC
// goes on.
s32 medusa_touch_report_c10() {
    const u32 shape = coll_hit2().shape;
    u8* own = shape ? p8(w(p8(shape), 0x18)) : nullptr;
    if (!own) return 0xb;
    if (!(u32(w(own, 0xec)) & 0x880000u)) return 0xb;
    const u32 h = ring_handle(own, 0);
    u8* obj = nullptr;
    if (!(h & 0xe0000000u)) {
        u8* e = entry_of(h);
        if (u32(w(e, 0)) == h) obj = p8(w(e, 8));
    }
    if (!obj) {
        u8* pl = p8(u32(g_00577968));
        if (!pl) return 0xb;
        if (u32(coll_query2()._10[1]) == u32(w(p8(w(pl, 4)), 4)) &&
            sdk::strnicmp(ptr<const char>(u32(w(own, 0x1c)) + 8), "gome", 4) == 0)
            player_hint2(pl, 0x15);
        return 0xb;
    }
    u8* d = p8(coll_query2().data);
    const engine::Mat4& m = *xform_of(own);
    const f32 dy = f32(m.m[13]) - f32(f(d, 0x24));
    const f32 dx = f32(m.m[12]) - f32(f(d, 0x20));
    const f32 dz = f32(m.m[14]) - f32(f(d, 0x28));
    const f32 dot = std::fmaf(dz, f(d, 0x18), std::fmaf(dx, f(d, 0x10), dy * f32(f(d, 0x14))));
    if (dot <= 0.0f) return 0xb;
    const f32 d2 = std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy));
    if (f32(f(d, 0x30)) <= d2) return 0xb;
    bool take = !(f32(f(d, 0x38)) <= d2);
    if (!take) {
        const f32 cosv = f(d, 0x34);
        const f32 len = engine::vcall<f32>(obj, 24) * 16.0f;
        take = cone_test2(cosv, len, vat(d + 0x20), vat(d + 0x10), v4(m.m[12], m.m[13], m.m[14], m.m[15])) != 0;
    }
    if (take) {
        g_007f43f8 = 100u;
        u8* list = static_cast<u8*>(mem::g_mem.scratch.get());
        w(list, u32(s32(s16(u16(at<be<u16>>(d, 0x3c)))) * 4)) = addr_of(obj);
        at<be<u16>>(d, 0x3c) = u16(u16(at<be<u16>>(d, 0x3c)) + 1);
    }
    return 0xb;
}

// @gow2 0011ac18  a Medusa script's step on its creature `c`; nonzero: done. The gaze leaves the creature's joint
// (+0x1c) along it (record flag 1), else toward its target (the hit volumes' +0x48 while it is not +0x4c: its place,
// its height slot 24 x 12 up) or, with none, along the creature's own facing; the effect (+4) turns toward that by
// the record's blend. Every creature the gaze touches (0x11941c) runs its moves' events once this frame; one that
// is not stone-proof (volume data +0x5c / its moves' +0x2b0 flag 0x1000000, or g_00576758) and in sight (0x11882c,
// to its height x 14.4) is stunned by the stun rate x the time step (held with record flag 2), and a creature with
// +0x16c 0x200000 has its stone body object found for the player (+0x34). The effect's matrix faces along the gaze
// at the joint. Done when the record's time ran out, else when its target answers slot 28 nonzero.
u32 medusa_step_c10(u8* st, u8* c) {
    u8* in = p8(w(c, 4));
    auto* model = ptr<engine::Model>(u32(w(in, 0xfc)));
    const s32 jn = s16(u16(at<be<u16>>(st, 0x1c)));
    if (u64(model->stamp) != u64(engine::g_xform_stamp)) engine::model_update(model, engine::g_xform_stamp);
    u8* hv = p8(w(c, 0x1c0));
    engine::Mat4 mat;
    std::memcpy(&mat, reinterpret_cast<u8*>(model->world_joints.get()) + jn * 64, sizeof mat);
    const f32 px = mat.m[12], py = mat.m[13], pz = mat.m[14], pw = mat.m[15];
    u8* tgt = nullptr;
    {
        const u32 th = w(hv, 0x48);
        if (u32(w(hv, 0x4c)) != th && !(th & 0xe0000000u)) {
            u8* e = entry_of(th);
            if (u32(w(e, 0)) == th) tgt = p8(w(e, 8));
        }
    }
    f32 x, y, z, ww;
    if (p8(w(st, 0))[0x14] & 1) {
        z = -f32(mat.m[10]);
        ww = -f32(mat.m[11]);
        y = -f32(mat.m[9]);
        x = -f32(mat.m[8]);
    } else if (!tgt) {
        const engine::Mat4& m = *xform_of(p8(w(c, 4)));
        ww = -f32(m.m[11]);
        x = -f32(m.m[8]);
        y = -f32(m.m[9]);
        z = -f32(m.m[10]);
    } else {
        const f32 h = engine::vcall<f32>(tgt, 24);
        const engine::Mat4& m = *xform_of(p8(w(tgt, 4)));
        const f32 tw = f32(m.m[15]) + 0.0f;
        const f32 tx = f32(m.m[12]) + 0.0f;
        const f32 ty = std::fmaf(h, 12.0f, f32(m.m[13]));
        const f32 tz = f32(m.m[14]) + 0.0f;
        ww = tw - pw;
        x = tx - px;
        y = ty - py;
        z = tz - pz;
    }
    {
        const f32 len = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y)));
        if (len != 0.0f) {
            const f32 inv = 1.0f / len;
            z = z * inv;
            x = x * inv;
            y = inv * y;
        }
    }
    // the effect turns toward the gaze
    u8* fx = nullptr;
    {
        const u32 fh = w(st, 4);
        u8* e = entry_of(fh);
        if (u32(w(e, 0)) == fh) fx = p8(w(e, 8));
    }
    f32 dx = x, dy = y, dz = z, dw = ww;
    if (fx) {
        const engine::Mat4& m = *xform_of(p8(w(fx, 0x10)));
        const f32 bl = f(p8(w(st, 0)), 0x24);
        const f32 my = -f32(m.m[9]), mx = -f32(m.m[8]), mw = -f32(m.m[11]), mz = -f32(m.m[10]);
        f32 ny = std::fmaf(y - my, bl, my);
        f32 nx = std::fmaf(x - mx, bl, mx);
        f32 nz = std::fmaf(z - mz, bl, mz);
        const f32 len = std::sqrt(std::fmaf(nz, nz, std::fmaf(nx, nx, ny * ny)));
        if (len != 0.0f) {
            const f32 inv = 1.0f / len;
            nz = nz * inv;
            nx = nx * inv;
            ny = ny * inv;
        }
        dw = std::fmaf(ww - mw, bl, mw);
        dz = nz;
        dy = ny;
        dx = nx;
    }

    // the creatures the gaze touches
    alignas(16) u8 d[0x40] = {};
    u8* rec = p8(w(st, 0));
    const f32 reach = f32(f(rec, 0x1c)) * 8.0f;
    f(d, 0x34) = f(st, 0x14);
    f(d, 0) = px;
    f(d, 4) = py;
    f(d, 8) = pz;
    f(d, 0xc) = pw;
    f(d, 0x20) = px;
    f(d, 0x24) = py;
    f(d, 0x28) = pz;
    f(d, 0x2c) = pw;
    f(d, 0x10) = dx;
    f(d, 0x14) = dy;
    f(d, 0x18) = dz;
    f(d, 0x1c) = dw;
    const engine::Vec4 center{std::fmaf(reach, dx, px), std::fmaf(reach, dy, py), std::fmaf(dz, reach, pz),
                              std::fmaf(dw, reach, pw)};
    const f32 r1c = f(rec, 0x1c);
    f(d, 0x30) = (r1c * r1c) * 256.0f;
    const f32 near = f32(f(rec, 0x20)) * 16.0f;
    at<be<u16>>(d, 0x3c) = u16(0);
    CollQuery2& q = coll_query2();
    q.report = medusa_touch_report_c10;
    q._00 = 0x880000u;
    q.mask = 0u;
    q.flags = 2u;
    q._10[0] = 0u;
    q.data = addr_of(d);
    f(d, 0x38) = near * near;
    q._10[2] = 0u;
    q._10[1] = addr_of(in);
    q._20 = 0u;
    level_touch_bounds2(f32(f(p8(w(st, 0)), 0x1c)) * 8.0f, u32(g_006b9ce8), center);
    for (s32 i = 0; s32(s16(u16(at<be<u16>>(d, 0x3c)))) > i; ++i) {
        u8* list = static_cast<u8*>(mem::g_mem.scratch.get());
        u8* c2 = p8(w(list, u32(i) * 4));
        u8* hv2 = p8(w(c2, 0x1c0));
        u8* head = hv2 + 0xa8;
        if (!(u32(w(p8(w(hv2, 0x30)), 0x168)) & 0x2000)) {
            for (u8* n = p8(w(head, 0)); n != head; n = p8(w(n, 0))) {
                u8* mv = p8(w(n, 8));
                const u32 frame = ::gowc::render::g_video.frame;
                if (u32(w(mv, 0x50)) != frame) {
                    w(mv, 0x50) = frame;
                    move_events2(mv);
                }
            }
        }
        u32 proof = u32(w(p8(w(hv2, 0x44)), 0x5c)) & 0x01000000u;
        for (u8* n = p8(w(head, 0)); n != head; n = p8(w(n, 0))) proof |= u32(w(p8(w(n, 8)), 0x2b0)) & 0x01000000u;
        if (proof || u32(g_00576758)) continue;
        const engine::Vec4 from = vat(d);
        const engine::Mat4& m = *xform_of(p8(w(c2, 4)));
        const f32 h = engine::vcall<f32>(c2, 24);
        const engine::Vec4 to{f32(m.m[12]) + 0.0f, std::fmaf(h, 14.4f, f32(m.m[13])), f32(m.m[14]) + 0.0f,
                              f32(m.m[15]) + 0.0f};
        if (medusa_line_hits_c10(from, to, addr_of(in))) continue;
        const f32 rate = f32(g_0056bafc[0]) * f32(g_0056baf0);
        u8* r = p8(w(st, 0));
        creature_stun2(rate * f32(f(r, 0x2c)), c2, p8(w(c, 4)), 0, r[0x14] & 2);
        if (u32(w(c2, 0x16c)) & 0x200000u) {
            const u32 b = body_find_named2(p8(w(c2, 0x1c0)), w(p8(w(st, 0)), 0x30));
            w(p8(u32(g_00577968)), 0x34) = b;
        }
    }

    // the effect faces along the gaze at the joint
    const f32 fx_ = -dx, fy = -dy, fz = -dz, fw = -dw;
    const f32 r0x = fz - fy * 0.0f;
    const f32 r0y = std::fmaf(fx_, 0.0f, -(fz * 0.0f));
    const f32 r0z = fy * 0.0f - fx_;
    mat.m[0] = r0x;
    mat.m[1] = r0y;
    mat.m[2] = r0z;
    mat.m[3] = 0.0f;
    mat.m[4] = std::fmaf(r0z, fy, -(r0y * fz));
    mat.m[5] = std::fmaf(fz, r0x, -(r0z * fx_));
    mat.m[6] = std::fmaf(r0y, fx_, -(fy * r0x));
    mat.m[7] = 0.0f;
    mat.m[8] = fx_;
    mat.m[9] = fy;
    mat.m[10] = fz;
    mat.m[11] = fw;
    engine::Mat4 ortho;
    engine::mat4_orthonormalize(&ortho, &mat);   // (its result is not used)
    if (fx) {
        u8* fin = p8(w(fx, 0x10));
        std::memcpy(fin + 0x20, &mat, sizeof mat);
        engine::g_xform_stamp = u64(engine::g_xform_stamp) + 1;
        const bool own = s16(at<be<u16>>(fin, 0x60)) == -1;
        at<be<u64>>(fin, 0x68) = own ? u64(engine::g_xform_stamp) : u64(0);
    }
    const f32 t = std::fmaf(g_0056bafc[0], g_0056baf0, f(st, 0x18));
    f(st, 0x18) = t;
    if (f32(f(p8(w(st, 0)), 0x28)) <= t) return 1;
    if (!hv_target2(hv)) return 0;
    u8* ht = hv_target2(hv);
    return engine::vcall<s32>(ht, 28) != 0 ? 1u : 0u;
}

}  // namespace gowc::game
