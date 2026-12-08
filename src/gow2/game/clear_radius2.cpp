// SuperMedo God of War Collection PC - decompiled GOW2: SCR_ClearRadius (0x103104), the move event that pushes
// everything near a creature's joint chain out of the way, and its helpers (0x102d2c, 0x102dd8, 0x102f28).
// GOW2-only: GOW1's scr_clear_radius (src/gow1/magic/berserk_blade.cpp) is a different thing.
//
// Like PlayFX the move event makes a class-4 object: +0x64 the creature's handle, +0x6c the event, +0x78 a handle
// to leave alone (the creature's hit volume set's +0x4c when the body or a volume is flagged 0x600000). The event:
//   +0x10 f32  the radius (x 16 world units)
//   +0x14 u8   flags: 1 no hit-volume clear, 2 pushed the rest of the way in one frame, 4 the push keeps its height,
//              0x10 squared falloff
//   +0x18 f32  the push at the centre, +0x1c the push at the rim (x 16)
//   +0x20 u32  low 12 bits the joint count, high 20 bits (>> 12) the offset from +0x20 to the joint hash list.
// With no joints the segment is the creature's place and one unit up; with one the joint and one unit up; with more,
// each pair of joints in turn. What touches the segment's bounds (each object once, at most 128) and is within the
// radius + its own size of the segment is pushed (its slot 11) away from it, plus its own speed (+0xf0).
#include <cmath>
#include <cstdlib>
#include <cstdio>

#include "gow1/engine/c4_object.h"
#include "gow1/engine/model.h"
#include "gow1/engine/object.h"
#include "gow1/render/video.h"
#include "gow2/engine/coll2.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577518;   // the object handle table (12-byte entries: +8 the handle, +0x10 the object)
extern gowc::be<gowc::u32> g_006b9ce8;   // the default level (GOW1 0x563984)
extern gowc::be<gowc::f32> g_0056baf0;   // the frame step (60ths)
extern gowc::be<gowc::f32> g_0056bafc[]; // the time-scale groups' rates
}

namespace gowc::game {
void move_events2(u8* m);         // 0xea0ec (move_events2.cpp)
void hit_volumes_clear2(u8* hv);  // 0xe56a0 (creature2.cpp)
s32 model_find_joint2(engine::Model* m, u32 hash);   // 0x256c6c (creature2.cpp)

// the objects one ClearRadius query touched (0x58cdb0)
struct ClearList2 {
    be<s32> count;
    be<u32> obj[0x80];
};
}  // namespace gowc::game

extern "C" gowc::game::ClearList2 g_0058cdb0;

namespace gowc::game {
namespace {
using engine::Vec4;

be<u32>& w(void* base, u32 off) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(base) + off); }
be<f32>& f(void* base, u32 off) { return *reinterpret_cast<be<f32>*>(static_cast<u8*>(base) + off); }
u8* p8(u32 a) { return ptr<u8>(a); }

// the object of handle h (null: a special or stale handle)
u8* handle_obj(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    u8* e = p8(u32(g_00577518) + (h & 0x1ff) * 12);
    return u32(w(e, 8)) == h ? p8(w(e, 0x10)) : nullptr;
}

// the first plain handle in a node's handle ring (+0xf4), 0 without one
u32 node_handle(u8* node) {
    u8* ring = p8(w(node, 0xf4));
    if (!ring) return 0;
    for (u8* l = p8(w(ring, 0)); l != ring; l = p8(w(l, 0)))
        if (!(u32(w(l, 8)) & 0xe0000000u)) return w(l, 8);
    return 0;
}

// slot 32: the object's aim point
Vec4 aim_point(u8* o) {
    Vec4 v;
    void* const* vt = reinterpret_cast<bep<void* const>*>(o)->get();
    reinterpret_cast<Vec4* (*)(Vec4*, void*, u32)>(vt[32])(&v, o, 0u);
    return v;
}

// the hit volume set's objects stamped with this frame (0xea0ec for each one not yet), unless its body says not to
void hv_stamp(u8* hv) {
    const u32 head = addr_of(hv + 0xa8);
    if (u32(w(p8(w(hv, 0x30)), 0x168)) & 0x2000) return;
    for (u32 n = w(hv, 0xa8); n != head; n = w(p8(n), 0)) {
        u8* o = p8(w(p8(n), 8));
        const u32 now = u32(gowc::render::g_video.frame);   // (0x822664: g_video + 4)
        if (u32(w(o, 0x50)) != now) {
            w(o, 0x50) = now;
            move_events2(o);
        }
    }
}

// the body's (+0x44 +0x5c) and the volumes' (+0x2b0) flags under mask, or'd
u32 hv_flags(u8* hv, u32 mask) {
    const u32 head = addr_of(hv + 0xa8);
    u32 r = u32(w(p8(w(hv, 0x44)), 0x5c)) & mask;
    for (u32 n = w(hv, 0xa8); n != head; n = w(p8(n), 0)) r |= u32(w(p8(w(p8(n), 8)), 0x2b0)) & mask;
    return r;
}

bool clr_log() {
    static const int on = std::getenv("GOWC_CRLOG") ? 1 : 0;
    return on != 0;
}
}  // namespace

// @gow2 00102d2c  the world place of a model's joint (by name hash), w 1; the joints brought up to date first
Vec4* model_joint_place2(Vec4* out, engine::Model* m, u32 hash) {
    const s32 j = model_find_joint2(m, hash);
    if (u64(m->stamp) != u64(engine::g_xform_stamp)) engine::model_update(m, engine::g_xform_stamp);
    const engine::Mat4& x = m->world_joints.get()[j];
    out->x = x.m[12];
    out->y = x.m[13];
    out->z = x.m[14];
    out->w = 1.0f;
    return out;
}

// @gow2 00102dd8  ClearRadius's report (OPD 0x51ffc0): the touched shape's owner (+0x18) listed once by its object,
// unless the list is full (stop), the object is gone, or it is flagged out (its node's +0xec 0x800000 with +0x2e8
// bit 1 / 0x80000 with +0x364 0x20000)
s32 clear_radius_report2() {
    ClearList2& l = g_0058cdb0;
    const s32 n = l.count;
    if (n > 0x7f) return engine::kCollStop;
    const u32 shape = coll_hit2().shape;
    u8* owner = p8(shape ? u32(w(p8(shape), 0x18)) : 0u);
    if (!owner) return engine::kCollContinue;   // (the PS3 reads its ring at address 0xf4)
    const u32 h = node_handle(owner);
    if (h & 0xe0000000u) return engine::kCollContinue;
    u8* o = handle_obj(h);
    if (!o) return engine::kCollContinue;
    const u32 kind = w(p8(w(o, 4)), 0xec);
    if ((kind & 0x00800000u) && (u32(w(o, 0x2e8)) & 2)) return engine::kCollContinue;
    if ((kind & 0x00080000u) && (u32(w(o, 0x364)) & 0x20000u)) return engine::kCollContinue;
    l.count = n + 1;
    l.obj[n] = addr_of(o);
    return 0;
}

// @gow2 00102f28  the distance from p to the line through seg[0]..seg[1]; *n the unit way from the line to p (w 0;
// p - seg[0] when p is on the line), *end bit 0 when p is before seg[0], bit 1 past seg[1]
f32 seg_line_dist2(Vec4 p, const Vec4* seg, Vec4* n, s32* end) {
    const Vec4& a = seg[0];
    const Vec4& b = seg[1];
    const f32 dx = f32(b.x) - f32(a.x), dy = f32(b.y) - f32(a.y), dz = f32(b.z) - f32(a.z);
    constexpr f32 kEps = 0.0001f;   // TOC 0x53bff8
    f32 vx = f32(p.x) - f32(b.x), vy = f32(p.y) - f32(b.y), vz = f32(p.z) - f32(b.z);
    *n = Vec4{vx, vy, vz, f32(p.w) - f32(b.w)};
    s32 e = std::fmaf(dz, vz, std::fmaf(dx, vx, dy * vy)) > kEps ? 2 : 0;
    vx = f32(p.x) - f32(a.x), vy = f32(p.y) - f32(a.y), vz = f32(p.z) - f32(a.z);
    *n = Vec4{vx, vy, vz, f32(p.w) - f32(a.w)};
    if (std::fmaf(dz, vz, std::fmaf(dx, vx, dy * vy)) < kEps) e |= 1;
    *end = e;
    // c = v x d, then the way to p = d x c
    const f32 cy = std::fmaf(dx, vz, -(dz * vx));
    const f32 cx = std::fmaf(dz, vy, -(dy * vz));
    const f32 cz = std::fmaf(dy, vx, -(dx * vy));
    f32 nx = vx, ny = vy, nz = vz;
    const f32 cl = std::sqrt(std::fmaf(cz, cz, std::fmaf(cx, cx, cy * cy)));
    if (cl >= kEps) {
        f32 ty = std::fmaf(dz, cx, -(dx * cz));
        f32 tx = std::fmaf(dy, cz, -(dz * cy));
        f32 tz = std::fmaf(dx, cy, -(dy * cx));
        const f32 tl = std::sqrt(std::fmaf(tz, tz, std::fmaf(tx, tx, ty * ty)));
        if (tl != 0.0f) {
            const f32 inv = 1.0f / tl;
            tz *= inv;
            tx *= inv;
            ty *= inv;
        }
        nx = tx, ny = ty, nz = tz;
        *n = Vec4{tx, ty, tz, 0.0f};
    }
    const f32 dp = std::fmaf(nz, f32(p.z), std::fmaf(nx, f32(p.x), ny * f32(p.y)));
    const f32 da = std::fmaf(nz, f32(a.z), std::fmaf(nx, f32(a.x), ny * f32(a.y)));
    return std::fabs(dp - da);
}

// @gow2 00103104  SCR_ClearRadius (see the top of the file)
void scr_clear_radius2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    u8* ev = p8(w(o, 0x6c));
    const u32 jw = w(ev, 0x20);
    const s32 count = s32(jw & 0xfff);
    const f32 reach0 = f32(f(ev, 0x10)) * 16.0f;
    u8* cr = handle_obj(w(o, 0x64));
    if (!cr) return;   // (the PS3 goes on through address 0)
    u32 skip = w(o, 0x78);
    u8* hv = p8(w(cr, 0x1c0));
    u8* node = p8(w(cr, 4));
    auto* model = ptr<engine::Model>(u32(w(node, 0xfc)));
    hv_stamp(hv);
    if (hv_flags(hv, 0x00600000u)) {
        skip = w(hv, 0x4c);
        w(o, 0x78) = skip;
    }
    if (clr_log()) {
        static int n = 0;
        if (n++ < 40)
            std::fprintf(stderr, "[clr] cr %08x node %08x joints %d r %.2f flags %02x far %.2f near %.2f skip %08x\n",
                         addr_of(cr), addr_of(node), count, reach0, ev[0x14], f32(f(ev, 0x18)), f32(f(ev, 0x1c)), skip);
    }
    const f32 near = f(ev, 0x1c);
    const f32 span = f32(f(ev, 0x18)) - near;
    u8* jl = ev + 0x20;
    f32 seglen = 0.0f;
    s32 i = 0;
    Vec4 seg[2];
    do {
        if (count == 0) {
            const engine::Mat4* m = &reinterpret_cast<engine::Node*>(node)->local;
            if (s16(reinterpret_cast<engine::Node*>(node)->joint) != -1) {
                auto* wn = reinterpret_cast<engine::WorldNode*>(node);
                if (u64(wn->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(wn, engine::g_xform_stamp);
                m = &wn->world;
            }
            seg[0] = Vec4{m->m[12], m->m[13], m->m[14], m->m[15]};
        } else {
            const u32 off = u32(w(jl, 0)) ? u32(s32(u32(w(jl, 0))) >> 12) : 0u;
            const be<u32>* hashes = reinterpret_cast<const be<u32>*>(jl + off);
            Vec4 t;
            model_joint_place2(&t, model, hashes[i]);
            seg[0] = t;
            if (count > 1) {
                i++;
                model_joint_place2(&t, model, hashes[i]);
                seg[1] = t;
                const f32 ex = f32(t.x) - f32(seg[0].x), ey = f32(t.y) - f32(seg[0].y), ez = f32(t.z) - f32(seg[0].z);
                seglen = std::sqrt(std::fmaf(ez, ez, std::fmaf(ex, ex, ey * ey)));
            }
        }
        if (count <= 1) {
            i++;
            seg[1] = Vec4{f32(seg[0].x) + 0.0f, f32(seg[0].y) + 1.0f, f32(seg[0].z) + 0.0f, f32(seg[0].w) + 0.0f};
        }
        const f32 cx = (f32(seg[0].x) + f32(seg[1].x)) * 0.5f, cy = (f32(seg[0].y) + f32(seg[1].y)) * 0.5f;
        const f32 cz = (f32(seg[0].z) + f32(seg[1].z)) * 0.5f, cw = (f32(seg[0].w) + f32(seg[1].w)) * 0.5f;
        ClearList2& l = g_0058cdb0;
        l.count = 0;
        CollQuery2& q = coll_query2();
        q._00 = 3u;
        q._10[1] = addr_of(node);
        q.mask = 0;
        q.report = clear_radius_report2;   // (OPD 0x51ffc0 = 0x102dd8)
        q.flags = 0;
        q._10[0] = 0;
        q._10[2] = 0;
        q.data = 0;
        q._20 = 0;
        level_touch_bounds2(seglen + reach0, u32(g_006b9ce8), Vec4{cx, cy, cz, cw});
        for (s32 k = 0; k < s32(l.count); k++) {
            u8* t = p8(l.obj[k]);
            if (node_handle(p8(w(t, 4))) == skip) continue;
            Vec4 nrm;
            s32 end;
            f32 dist = seg_line_dist2(aim_point(t), seg, &nrm, &end);
            if (end) {
                // past an end: the way and the distance from that end
                const Vec4 at = aim_point(t);
                const Vec4& e = seg[end == 1 ? 0 : 1];   // (both bits cannot be set)
                nrm = Vec4{f32(at.x) - f32(e.x), f32(at.y) - f32(e.y), f32(at.z) - f32(e.z), f32(at.w) - f32(e.w)};
                dist = std::sqrt(std::fmaf(f32(nrm.z), f32(nrm.z), std::fmaf(f32(nrm.x), f32(nrm.x), f32(nrm.y) * f32(nrm.y))));
            }
            // its size along the way: the height (slot 24) when the way is mostly up or down, else the radius (25)
            const f32 horiz = std::sqrt(std::fmaf(f32(nrm.x), f32(nrm.x), f32(nrm.z) * f32(nrm.z)));
            const f32 size = engine::vcall<f32>(t, std::fabs(f32(nrm.y)) >= horiz ? 24u : 25u);
            const f32 reach = std::fmaf(size, 16.0f, reach0);
            if (!(dist <= reach)) continue;
            const u8 fl = ev[0x14];
            f32 push;
            if (fl & 2) {
                const u32 grp = (u32(w(t, 0x16c)) & 0x00200000u) ? 2u : 1u;
                push = (reach - dist) * 0.0625f / (f32(g_0056bafc[grp]) * f32(g_0056baf0));
            } else {
                const f32 r = dist / reach;
                const f32 k2 = (fl & 0x10) ? 1.0f - r * r : 1.0f - r;
                push = std::fmaf(k2, span, near) * 16.0f;
            }
            const Vec4 at = aim_point(t);
            const f32 ox = f32(at.x) - cx, oz = f32(at.z) - cz;
            f32 oy = 0.0f;
            if (fl & 4) {
                oy = f32(at.y) - cy;
            } else {
                nrm.y = 0.0f;
            }
            {   // the way from the line, made unit
                f32 x = nrm.x, y = nrm.y, z = nrm.z;
                const f32 ln = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y)));
                if (ln != 0.0f) {
                    const f32 inv = 1.0f / ln;
                    x *= inv, y *= inv, z *= inv;
                }
                nrm.x = x, nrm.y = y, nrm.z = z;
            }
            f32 ux = ox, uy = oy, uz = oz;   // the way from the centre, made unit
            {
                const f32 ln = std::sqrt(std::fmaf(oz, oz, std::fmaf(ox, ox, oy * oy)));
                if (ln != 0.0f) {
                    const f32 inv = 1.0f / ln;
                    ux = ox * inv, uy = oy * inv, uz = oz * inv;
                }
            }
            // a tenth of the centre's way added in, made unit again, times the push
            f32 mx = std::fmaf(ux, 0.1f, f32(nrm.x)), my = std::fmaf(uy, 0.1f, f32(nrm.y));
            f32 mz = std::fmaf(uz, 0.1f, f32(nrm.z)), mw = std::fmaf(f32(at.w) - cw, 0.1f, f32(nrm.w));
            {
                const f32 ln = std::sqrt(std::fmaf(mz, mz, std::fmaf(mx, mx, my * my)));
                if (ln != 0.0f) {
                    const f32 inv = 1.0f / ln;
                    mx *= inv, my *= inv, mz *= inv;
                }
            }
            const Vec4 vel{mx * push + f32(f(t, 0xf0)), my * push + f32(f(t, 0xf4)),
                           mz * push + f32(f(t, 0xf8)), mw * push + f32(f(t, 0xfc))};
            if (clr_log()) {
                static int n = 0;
                if (n++ < 40)
                    std::fprintf(stderr, "[clr]  push %08x dist %.2f reach %.2f push %.2f -> %.2f %.2f %.2f\n",
                                 addr_of(t), dist, reach, push, f32(vel.x), f32(vel.y), f32(vel.z));
            }
            engine::vcall<void>(t, 11, vel, 0u);
            if (fl & 1) continue;
            u8* thv = p8(w(t, 0x1c0));
            if (!thv) continue;
            {   // only when some animation layer does not allow it (+0x6c byte 4 bit 3)
                const u32 head = addr_of(thv + 0xa8);
                u32 n = w(thv, 0xa8);
                if (n == head) continue;
                u32 bits = 8;
                for (; n != head; n = w(p8(n), 0)) bits &= p8(w(p8(w(p8(n), 8)), 0x6c))[4];
                if (bits) continue;
            }
            hv_stamp(thv);
            if (hv_flags(thv, 0x20000000u)) hit_volumes_clear2(thv);
        }
    } while (count - 1 > i);
}

}  // namespace gowc::game
