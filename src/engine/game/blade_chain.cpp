// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: the Blades' chain (see blade_chain.h). Moved
// here from src/gow1/game/blade_trail.cpp; the GOW2 pieces are in src/gow2/game/blades_frame2.cpp.
// The two games' code is the same but for the effect's field offsets, the flags and where the tweaks come from (GOW1
// the rope tweaks 0x50e84c, GOW2 the GBL block +0x9c), which the callers pass in.
#include "engine/game/blade_chain.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <initializer_list>

#include "gow1/engine/object.h"
#include "gow1/render/vu_batch.h"

namespace gowc::engine {

using V4 = ChainV4;
using Chain = BladeCurve;

const f32 kChainT020[4] = {0.512000024f, 0.384000033f, 0.0960000083f, 0.00800000038f};
const f32 kChainT033[4] = {0.307546914f, 0.444234371f, 0.213890612f, 0.0343281217f};
const f32 kChainT045[4] = {0.166375011f, 0.408375025f, 0.334124982f, 0.0911249891f};
const f32 kChainT058[4] = {0.0767656267f, 0.311578155f, 0.421546876f, 0.190109372f};
const f32 kChainT070[4] = {0.0270000026f, 0.18900001f, 0.440999985f, 0.342999995f};
const f32 kChainT078[4] = {0.0113906283f, 0.117703147f, 0.405421913f, 0.465484351f};
const f32 kChainT085[4] = {0.00337499846f, 0.057374984f, 0.325124979f, 0.614125013f};
const f32 kChainT093[4] = {0.000421874807f, 0.0156093705f, 0.192515597f, 0.791453183f};
const f32 kChainT100[4] = {0.0f, 0.0f, 0.0f, 1.0f};

f32 chain_len3(f32 x, f32 y, f32 z) { return std::sqrt(std::fma(z, z, std::fma(x, x, y * y))); }

namespace {
f32 len3(f32 x, f32 y, f32 z) { return chain_len3(x, y, z); }

// x <= 0: 0, x < 1: x, else (NaN too) 1
f32 clamp01(f32 x) { return x <= 0.0f ? 0.0f : (x < 1.0f ? x : 1.0f); }

// fctiwz: toward zero, saturating (NaN the most negative)
s32 to_int(f32 v) {
    if (!(v == v)) return s32(0x80000000u);
    if (v >= 2147483648.0f) return 0x7fffffff;
    if (v <= -2147483648.0f) return s32(0x80000000u);
    return s32(v);
}

f32 bez(f32 a0, f32 a1, f32 a2, f32 a3, const f32* w) {
    return std::fma(a3, w[3], std::fma(a2, w[2], std::fma(a0, w[0], a1 * w[1])));
}

ObjHdr* hdr(render::VuBatch* b) { return reinterpret_cast<ObjHdr*>(b); }

void obj_activate(ObjHdr* h) {
    ObjClass* c = obj_class_of(h);
    c->vt->activate(c, h);
}

constexpr const f32* kT020 = kChainT020;
constexpr const f32* kT033 = kChainT033;
constexpr const f32* kT045 = kChainT045;
constexpr const f32* kT058 = kChainT058;
constexpr const f32* kT070 = kChainT070;
constexpr const f32* kT078 = kChainT078;
constexpr const f32* kT085 = kChainT085;
constexpr const f32* kT093 = kChainT093;
constexpr const f32* kT100 = kChainT100;

void batch_set_count(render::VuBatch* b, s32 rec, u32 word) {
    const u8 slot = b->single == 0 ? 1 : 0;
    b->slot = slot;
    render::VuRecord& r = b->record.get()[rec];
    r.start[slot].get()[s32(r.head_words)] = word;
}

be<u32>* batch_data(render::VuBatch* b, s32 kind, s32 rec) {
    return render::vu_batch_data(b, kind, 0, rec, b->single == 0 ? 1 : 0);
}

// a record not used this frame: its first vertex breaks the strip and it counts one vertex
void batch_blank(render::VuBatch* b, s32 rec) {
    batch_data(b, 0, rec)[3] = 0x8000;
    batch_set_count(b, rec, 0x8001);
}

// a x b, each part as a*b - c in one rounding (w 0)
V4 cross(const V4& a, const V4& b) {
    return {std::fma(a.y, b.z, -(a.z * b.y)), std::fma(a.z, b.x, -(a.x * b.z)), std::fma(a.x, b.y, -(a.y * b.x)),
            0.0f};
}

// scaled to length 1 unless its length is 0
V4 normalized(V4 v) {
    if (const f32 l = len3(v.x, v.y, v.z); l != 0.0f) {
        const f32 k = 1.0f / l;
        v.x *= k;
        v.y *= k;
        v.z *= k;
    }
    return v;
}

struct I4 {
    u32 v[4];
};
I4 fixed(f32 x, f32 y, f32 z, f32 w) { return {{u32(to_int(x)), u32(to_int(y)), u32(to_int(z)), u32(to_int(w))}}; }
void put4(be<u32>* p, const I4& v) {
    for (int i = 0; i < 4; ++i) p[i] = v.v[i];
}
void put3f(be<u32>* p, f32 x, f32 y, f32 z, u32 w) {
    auto* f = reinterpret_cast<be<f32>*>(p);
    f[0] = x;
    f[1] = y;
    f[2] = z;
    p[3] = w;
}

// the shadow point of x on the ground plane, cast from `from` (w: 1 - (1 - from.w) * t)
V4 shadow_point(const V4& x, const V4& n, f32 d, const V4& from) {
    const V4 dx{x.x - from.x, x.y - from.y, x.z - from.z, 0.0f};
    const f32 t = (d + std::fma(n.z, x.z, std::fma(n.x, x.x, n.y * x.y))) /
                  std::fma(n.z, dx.z, std::fma(n.x, dx.x, n.y * dx.y));
    return {x.x - dx.x * t, x.y - dx.y * t, x.z - dx.z * t, 1.0f - (1.0f - from.w) * t};
}

// (PC, issue #42) a cast that lands too far from its chain point: more than 6 times the point's height over the
// plane (the light within ~10 degrees of the plane, or a steep plane such as a pillar's side the ray found), at least
// 8 units, or not a number. The game casts with no such check (PS3 0xc4f24 / 0xc69f8), so for a frame the chain's
// shadow became a long dark band across the floor and walls (seen at the Desert of Lost Souls horn).
bool cast_far(const V4& x, const V4& sp, const V4& n, f32 d) {
    const f32 h = std::fabs(d + std::fma(n.z, x.z, std::fma(n.x, x.x, n.y * x.y)));
    const f32 dx = sp.x - x.x, dy = sp.y - x.y, dz = sp.z - x.z;
    const f32 limit = std::max(h * 6.0f, 8.0f * 16.0f);
    return !(dx * dx + dy * dy + dz * dz <= limit * limit);
}

}  // namespace

ChainV4 chain_at(const BladeCurve& c, const f32* w) {
    return {bez(c.p0.x, c.c0.x, c.c1.x, c.p1.x, w), bez(c.p0.y, c.c0.y, c.c1.y, c.p1.y, w),
            bez(c.p0.z, c.c0.z, c.c1.z, c.p1.z, w), bez(c.p0.w, c.c0.w, c.c1.w, c.p1.w, w)};
}

void chain_shape_point(be<f32>* out, const Mat4* m, const ChainV4& v) {
    for (int i = 0; i < 4; ++i)
        out[i] = std::fma(f32(m->m[12 + i]), v.w,
                          std::fma(f32(m->m[8 + i]), v.z, std::fma(f32(m->m[i]), v.x, f32(m->m[4 + i]) * v.y))) *
                 16.0f;
}

// @gow1 000c6bf8 @gow2 000db234  (see blade_chain.h)
void blade_chain_build(render::VuBatch* strip, bool ended, bool emitting, f32 reach, const BladeCurve& c,
                       const ChainV4& tip) {
    if (ended) return;
    render::VuBatch* b = strip;
    if (emitting && !(u16(hdr(b)->state) & kObjStateActive)) obj_activate(hdr(b));
    be<u32>* uv = render::vu_batch_data(b, 3, 0, 0, b->single == 0 ? 1 : 0);
    render::VuBatch* b2 = strip;
    be<u32>* pos = render::vu_batch_data(b2, 0, 0, 0, b2->single == 0 ? 1 : 0);
    static constexpr u32 kU[7] = {0, 0x200, 0x400, 0, 0x600, 0, 0x800};
    for (int i = 0; i < 7; ++i) {
        uv[i * 4] = kU[i];
        uv[i * 4 + 1] = 0x1000;
        uv[i * 4 + 2] = 0;
        uv[i * 4 + 3] = 0;
    }
    auto put = [&](int i, const V4& p) {
        pos[i * 4] = u32(to_int(p.x * 16.0f));
        pos[i * 4 + 1] = u32(to_int(p.y * 16.0f));
        pos[i * 4 + 2] = u32(to_int(p.z * 16.0f));
        pos[i * 4 + 3] = u32(to_int(p.w * 16.0f));
    };
    const V4 a = chain_at(c, kT020);
    const V4 hub = chain_at(c, kT070);
    const V4 end = chain_at(c, kT100);
    put(0, a);
    put(1, chain_at(c, kT033));
    put(2, chain_at(c, kT045));
    put(3, a);
    put(4, chain_at(c, kT058));
    put(5, a);
    put(6, hub);
    pos[7] = 0x8000;
    pos[3] = 0x8000;
    const f32 L = len3(end.x * 16.0f - hub.x * 16.0f, end.y * 16.0f - hub.y * 16.0f, end.z * 16.0f - hub.z * 16.0f);
    const f32 r = L / std::fma(reach * 16.0f, 16.0f, L);
    static constexpr f32 kV[8] = {0.0f, 0.125f, 0.25f, 0.0f, 0.375f, 0.0f, 0.5f, 0.0f};
    for (int i = 0; i < 8; ++i) {
        uv[(7 + i) * 4] = u32(to_int(std::fma(r, kV[i], 0.5f) * 4096.0f));
        uv[(7 + i) * 4 + 1] = 0x1000;
        uv[(7 + i) * 4 + 2] = 0;
        uv[(7 + i) * 4 + 3] = 0;
    }
    uv[60] = 0x1000;
    uv[61] = 0x1000;
    uv[62] = 0;
    uv[63] = 0;
    put(7, hub);
    put(8, chain_at(c, kT078));
    put(9, chain_at(c, kT085));
    put(10, hub);
    put(11, chain_at(c, kT093));
    put(12, hub);
    put(13, end);
    put(14, hub);
    put(15, tip);
    pos[0x23] = 0x8000;
    pos[0x1f] = 0x8000;
}


// @gow1 000c4f24 @gow2 000d953c  the chain from the wrist (p0, leaving along d0) to the blade (p1, along d1) as a cubic
// curve (controls a third of the way out), walked from the blade back to the wrist in steps of the "Segment
// Length" (x16, fixed point): the links' strip (half "Link Diameter" x 8 to each side, across the view) and
// the glow's (half "Glow Diameter" x 8, moved one unit along the camera's row 2), their u running with the
// links' count and 0..1; on the ground (+0xa8 bit 1) also its shadow volume: the curve cast onto the ground
// plane from shadow_from, each step a 10-vertex box 4.8 down the plane's normal, capped at both ends. The
// glow fades in over the first 16 links; a chain of one link or less stops the effect's pieces.
void blade_chain_draw(const BladeChainDraw& fx, const V4& p0, const V4& d0, const V4& p1, const V4& d1) {
    const f32 k = len3(p1.x - p0.x, p1.y - p0.y, p1.z - p0.z) * 0.330000013f;
    const V4 c0{std::fma(k, d0.x, p0.x), std::fma(k, d0.y, p0.y), std::fma(k, d0.z, p0.z), std::fma(d0.w, k, p0.w)};
    const V4 c1{std::fma(d1.x, k, p1.x), std::fma(d1.y, k, p1.y), std::fma(d1.z, k, p1.z), std::fma(d1.w, k, p1.w)};

    // the camera's world matrix (no camera: the PS3 reads through address 0)
    WorldNode* cam = fx.cam;
    const engine::Mat4* cw = &cam->local;
    if (s16(cam->joint) != engine::kJointNone) {
        if (u64(cam->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(cam, engine::g_xform_stamp);
        cw = &cam->world;
    }
    const f32 link_d = fx.link_d, glow_d = fx.glow_d, shadow_d = fx.shadow_d, seg_len = fx.seg_len;

    // how many links: the mean of the straight line and the control polygon over the segment length
    const f32 len = len3(p1.x - p0.x, p1.y - p0.y, p1.z - p0.z);
    const f32 seg1 = len3(c0.x - p0.x, c0.y - p0.y, c0.z - p0.z);
    const f32 seg2 = len3(c1.x - c0.x, c1.y - c0.y, c1.z - c0.z);
    const f32 seg3 = len3(p1.x - c1.x, p1.y - c1.y, p1.z - c1.z);
    const f32 count = (len + ((seg1 + seg2) + seg3)) * 0.5f / (seg_len * 16.0f);
    const f32 alpha = clamp01(count * 0.0625f);
    auto* gc = reinterpret_cast<be<f32>*>(reinterpret_cast<u8*>(fx.glow) + 0xb0);
    gc[2] = alpha;
    gc[3] = f32(gc[3]);
    gc[0] = alpha;
    gc[1] = alpha;
    if (count <= 1.0f) {
        fx.halt(fx.fx);
        return;
    }

    // everything from here in the x16 units
    const auto x16 = [](const V4& v) { return V4{v.x * 16.0f, v.y * 16.0f, v.z * 16.0f, v.w * 16.0f}; };
    const V4 P0 = x16(p0), C0 = x16(c0), C1 = x16(c1), P1 = x16(p1);
    const V4 eye{f32(cw->m[12]) * 16.0f, f32(cw->m[13]) * 16.0f, f32(cw->m[14]) * 16.0f, 0.0f};
    const V4 back{f32(cw->m[8]) * 16.0f, f32(cw->m[9]) * 16.0f, f32(cw->m[10]) * 16.0f, f32(cw->m[11]) * 16.0f};
    be<u32>* luv = batch_data(fx.links, 3, 0);
    be<u32>* lpos = batch_data(fx.links, 0, 0);
    be<u32>* guv = batch_data(fx.glow, 3, 0);
    be<u32>* gpos = batch_data(fx.glow, 0, 0);

    const f32 L = link_d * 16.0f * 8.0f, G = glow_d * 16.0f * 8.0f;
    const f32 L0 = L * 0.0f, G0 = G * 0.0f;   // the side vector's w (0) scaled
    // the strips' two vertices at a point of the curve, across the view: links, then glow
    struct Pair {
        I4 a_hi, a_lo, b_hi, b_lo;
    };
    const auto pair_at = [&](const V4& x, const V4& side) {
        const f32 bx = back.x + x.x, by = back.y + x.y, bz = back.z + x.z, bw = back.w + x.w;
        return Pair{fixed(x.x + side.x * L, x.y + side.y * L, x.z + side.z * L, L0 + x.w),
                    fixed(x.x - side.x * L, x.y - side.y * L, x.z - side.z * L, x.w - L0),
                    fixed(side.x * G + bx, side.y * G + by, side.z * G + bz, G0 + bw),
                    fixed(bx - side.x * G, by - side.y * G, bz - side.z * G, bw - G0)};
    };
    const V4 side1 = normalized(cross(V4{P1.x - eye.x, P1.y - eye.y, P1.z - eye.z, 0.0f}, d1));
    Pair last = pair_at(P1, side1);
    I4 luv_a{{0, 0, 0, 0}}, luv_b{{0, 0x1000, 0, 0}}, guv_a{{0, 0, 0, 0}}, guv_b{{0, 0x1000, 0, 0}};
    // the record's first two vertices (the strip starts: w 0x8000)
    const auto first_pair = [&]() {
        put4(luv, luv_a);
        put4(luv + 4, luv_b);
        put4(lpos, last.a_hi);
        put4(lpos + 4, last.a_lo);
        lpos[3] = 0x8000;
        lpos[7] = 0x8000;
        put4(guv, guv_a);
        put4(guv + 4, guv_b);
        put4(gpos, last.b_hi);
        put4(gpos + 4, last.b_lo);
        gpos[3] = 0x8000;
        gpos[7] = 0x8000;
    };
    first_pair();

    // the shadow: the ground plane's normal (4.8 of it: the box's depth), the plane moved by 1.6
    const V4 n{fx.ground[0], fx.ground[1], fx.ground[2], 0.0f};
    const V4 down{f32(fx.ground[0]) * 4.80000019f * 16.0f, f32(fx.ground[1]) * 4.80000019f * 16.0f,
                  f32(fx.ground[2]) * 4.80000019f * 16.0f, 0.0f};
    const f32 plane_d = (f32(fx.ground[3]) - 1.60000002f) * 16.0f;
    const V4 from{f32(fx.shadow_from[0]) * 16.0f, f32(fx.shadow_from[1]) * 16.0f, f32(fx.shadow_from[2]) * 16.0f,
                  f32(fx.shadow_from[3]) * 16.0f};
    const f32 u_scale = count * 4096.0f * 0.0625f;
    be<u32>* st = batch_data(fx.stencil, 0, 0);
    const f32 S8 = shadow_d * 16.0f * 8.0f;
    V4 prev_s{}, prev_p{};   // the last shadow point and its side (x S8)
    // (PC, issue #42) a cast too far from the chain anywhere: no shadow this frame (all its records blanked at the
    // end, as with no ground). GOWC_CHAIN_SHADOW_GUARD=0: off (the PS3's long band)
    static const bool guard = [] { const char* e = std::getenv("GOWC_CHAIN_SHADOW_GUARD"); return !(e && *e == '0'); }();
    bool shadow_far = false;
    if (fx.shadow) {
        // P1 cast with w 1 (its own w is not used)
        prev_s = shadow_point(V4{P1.x, P1.y, P1.z, 1.0f}, n, plane_d, from);
        if (guard && cast_far(P1, prev_s, n, plane_d)) shadow_far = true;
        const V4 perp = normalized(cross(n, d1));
        prev_p = {perp.x * S8, perp.y * S8, perp.z * S8, 0.0f};
    }

    const f32 step = 1.0f / count;
    f32 t = 1.0f;
    V4 prev{P1.x, P1.y, P1.z, 0.0f};
    s32 rec = 0, n_verts = 2;        // the links' and glow's record and its vertices so far
    s32 st_rec = 0, st_verts = 0;    // the stencil's
    be<u32>* luv_at = luv + 8;
    be<u32>* lpos_at = lpos + 8;
    be<u32>* guv_at = guv + 8;
    be<u32>* gpos_at = gpos + 8;
    bool links_full = false;

    // the stencil record full: counted, the next one started (none left: false, the whole walk ends)
    const auto stencil_next = [&](s32 need) {
        batch_set_count(fx.stencil, st_rec, u32(st_verts) | 0x8000);
        ++st_rec;
        if (fx.st_records <= st_rec) return false;
        st_verts = need;
        st = batch_data(fx.stencil, 0, st_rec);
        return true;
    };
    for (;;) {
        t -= step;
        if (t < 0.0f) t = 0.0f;
        if (fx.verts - n_verts <= 1) {
            // the record full: counted, the next one starts with the last two vertices again
            batch_set_count(fx.links, rec, u32(n_verts) | 0x8000);
            batch_set_count(fx.glow, rec, u32(n_verts) | 0x8000);
            ++rec;
            if (fx.records <= rec) {
                links_full = true;
                break;
            }
            n_verts = 4;
            luv = batch_data(fx.links, 3, rec);
            lpos = batch_data(fx.links, 0, rec);
            guv = batch_data(fx.glow, 3, rec);
            gpos = batch_data(fx.glow, 0, rec);
            first_pair();
            // (a PS3 quirk: the links' u go on at the record's first vertex, not its third, so in a later
            // record they lag the positions by a vertex pair)
            luv_at = luv;
            lpos_at = lpos + 8;
            guv_at = guv + 8;
            gpos_at = gpos + 8;
        } else {
            n_verts += 2;
        }

        // the curve at t
        const f32 s = 1.0f - t;
        const f32 w[4] = {s * (s * s), t * (s * (s * 3.0f)), t * (t * (s * 3.0f)), t * (t * t)};
        const V4 x{bez(P0.x, C0.x, C1.x, P1.x, w), bez(P0.y, C0.y, C1.y, P1.y, w), bez(P0.z, C0.z, C1.z, P1.z, w),
                   bez(P0.w, C0.w, C1.w, P1.w, w)};
        const V4 dir{x.x - prev.x, x.y - prev.y, x.z - prev.z, 0.0f};
        const V4 side = normalized(cross(V4{x.x - eye.x, x.y - eye.y, x.z - eye.z, 0.0f}, dir));
        last = pair_at(x, side);
        const u32 ul = u32(to_int(u_scale * s)), ug = u32(to_int(s * 4096.0f));
        luv_a = {{ul, 0, 0, 0}};
        luv_b = {{ul, 0x1000, 0, 0}};
        guv_a = {{ug, 0, 0, 0}};
        guv_b = {{ug, 0x1000, 0, 0}};
        put4(luv_at, luv_a);
        put4(luv_at + 4, luv_b);
        put4(lpos_at, last.a_hi);
        put4(lpos_at + 4, last.a_lo);
        lpos_at[3] = 0;
        lpos_at[7] = 0;
        put4(guv_at, guv_a);
        put4(guv_at + 4, guv_b);
        put4(gpos_at, last.b_hi);
        put4(gpos_at + 4, last.b_lo);
        gpos_at[3] = 0;
        gpos_at[7] = 0;

        if (fx.shadow) {
            // the shadow volume's step: a box from the last shadow point to this one (the w words are the
            // strip flags; the PS3 computes float w's first and overwrites them)
            if (fx.st_verts - st_verts > 9) {
                st_verts += 10;
            } else if (!stencil_next(10)) {
                st_verts = 0;
                break;
            }
            const V4 sp = shadow_point(x, n, plane_d, from);
            if (guard && cast_far(x, sp, n, plane_d)) shadow_far = true;
            const V4 perp = normalized(cross(n, dir));
            const V4 p{perp.x * S8, perp.y * S8, perp.z * S8, 0.0f};
            const V4 a_lo{prev_s.x - prev_p.x, prev_s.y - prev_p.y, prev_s.z - prev_p.z, 0.0f};
            const V4 a_hi{prev_s.x + prev_p.x, prev_s.y + prev_p.y, prev_s.z + prev_p.z, 0.0f};
            const V4 b_lo{sp.x - p.x, sp.y - p.y, sp.z - p.z, 0.0f};
            const V4 b_hi{sp.x + p.x, sp.y + p.y, sp.z + p.z, 0.0f};
            const auto sunk = [&](const V4& v) { return V4{v.x - down.x, v.y - down.y, v.z - down.z, 0.0f}; };
            const auto put = [&](int i, const V4& v, u32 flag) { put3f(st + i * 4, v.x, v.y, v.z, flag); };
            put(0, a_lo, 0x8000);
            put(1, b_lo, 0x8000);
            put(2, a_hi, 0);
            put(3, b_hi, 1);
            put(4, sunk(a_hi), 0);
            put(5, sunk(b_hi), 1);
            put(6, sunk(a_lo), 0);
            put(7, sunk(b_lo), 1);
            put(8, a_lo, 0);
            put(9, b_lo, 1);
            st += 40;
            bool ok = true;
            if (!(t + step <= 0.999000013f)) {
                // the blade's end capped
                if (fx.st_verts - st_verts > 3) st_verts += 4;
                else ok = stencil_next(4);
                if (ok) {
                    put(0, a_lo, 0x8000);
                    put(1, a_hi, 0x8000);
                    put(2, sunk(a_lo), 0);
                    put(3, sunk(a_hi), 1);
                    st += 16;
                }
            }
            if (ok && t == 0.0f) {
                // the wrist's end capped
                if (fx.st_verts - st_verts > 3) st_verts += 4;
                else ok = stencil_next(4);
                if (ok) {
                    put(0, b_lo, 0x8000);
                    put(1, b_hi, 0x8000);
                    put(2, sunk(b_lo), 1);
                    put(3, sunk(b_hi), 0);
                    st += 16;
                }
            }
            if (!ok) {
                st_verts = 0;
                break;
            }
            prev_s = sp;
            prev_p = p;
        }
        if (t <= 0.0f) break;
        prev = {x.x, x.y, x.z, 0.0f};
        luv_at += 8;
        lpos_at += 8;
        guv_at += 8;
        gpos_at += 8;
    }

    // the records left: the current one counted, the rest blank
    if (!links_full && fx.records > rec) {
        s32 r = rec;
        if (n_verts != 0) {
            batch_set_count(fx.links, r, u32(n_verts) | 0x8000);
            batch_set_count(fx.glow, r, u32(n_verts) | 0x8000);
            ++r;
        }
        for (; fx.records > r; ++r) {
            batch_blank(fx.links, r);
            batch_blank(fx.glow, r);
        }
    }
    if (shadow_far) {
        for (s32 r = 0; fx.st_records > r; ++r) batch_blank(fx.stencil, r);
    } else if (fx.st_records > st_rec) {
        s32 r = st_rec;
        if (st_verts != 0) {
            batch_set_count(fx.stencil, r, u32(st_verts) | 0x8000);
            ++r;
        }
        for (; fx.st_records > r; ++r) batch_blank(fx.stencil, r);
    }
}


}  // namespace gowc::engine
