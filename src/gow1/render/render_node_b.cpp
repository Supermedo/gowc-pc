// SuperMedo God of War Collection PC - decompiled GOW1: the light descriptions the
// state blocks of render_node.cpp hold (render_state_defaults 0x267ef4 sets the same 0x68-byte block), their
// initializers per light type, a packed-normal unpacker and a column copy; a light's sample point,
// its intensity at a point, and its stream write / read. Nothing in GOW1 calls these.
#include <cmath>

#include "gow1/component/quat_lib.h"
#include "gow1/core/reader.h"
#include "gow1/core/stream.h"
#include "gow1/core/trig.h"
#include "gow1/libm/libm.h"

extern "C" gowc::u8 g_00562688[];   // the 3x4 identity (render_node.cpp)

namespace gowc::render {

namespace {
struct LightState {
    be<f32> xf[12];      // 0x00 3x4 transform
    be<u32> type;        // 0x30 0..4
    be<f32> pos[3];      // 0x34
    be<f32> _40, _44;    // 0x40
    u8 flag;             // 0x48
    u8 _49[3];
    be<f32> _4c;         // 0x4c
    u8 _50;              // 0x50
    u8 _51[3];
    be<f32> _54, _58, _5c;   // 0x54
    be<u32> _60, _64;    // 0x60 (left alone here)
};
static_assert(sizeof(LightState) == 0x68);

void copy_xf(LightState* l, const be<u32>* src) {
    auto* d = reinterpret_cast<be<u32>*>(l->xf);
    for (int i = 0; i < 12; ++i) d[i] = u32(src[i]);
}
void set_pos(LightState* l, const be<f32>* p) {
    l->pos[0] = f32(p[0]);
    l->pos[1] = f32(p[1]);
    l->pos[2] = f32(p[2]);
}
}  // namespace

// type 0 at `pos`: identity, 1.0 and 1.0
// @gow1 0026804c @gow2 00189064
void light_init_type0(void* state, const be<f32>* pos) {
    auto* l = static_cast<LightState*>(state);
    copy_xf(l, reinterpret_cast<const be<u32>*>(g_00562688));
    set_pos(l, pos);
    l->type = 0;
    l->_40 = 1.0f;
    l->_44 = 1.0f;
    l->_50 = 0;
    l->_5c = 0.0f;
    l->flag = 0;
    l->_4c = 0.0f;
    l->_54 = 0.0f;
    l->_58 = 0.0f;
}

// type 1 at `pos`: identity, 0 and 1.0
// @gow1 00268318 @gow2 00189330
void light_init_type1(void* state, const be<f32>* pos) {
    auto* l = static_cast<LightState*>(state);
    copy_xf(l, reinterpret_cast<const be<u32>*>(g_00562688));
    set_pos(l, pos);
    l->type = 1;
    l->_40 = 0.0f;
    l->_44 = 1.0f;
    l->_50 = 0;
    l->_5c = 0.0f;
    l->flag = 0;
    l->_4c = 0.0f;
    l->_54 = 0.0f;
    l->_58 = 0.0f;
}

namespace {
void init_typed(LightState* l, u32 type, const be<u32>* xf, const be<f32>* pos, f32 a40, f32 a44, u8 flag,
                f32 a4c) {
    copy_xf(l, xf);
    set_pos(l, pos);
    l->type = type;
    l->_40 = a40;
    l->_44 = a44;
    l->flag = flag;
    l->_4c = a4c;
    l->_50 = 0;
    l->_5c = 0.0f;
    l->_54 = 0.0f;
    l->_58 = 0.0f;
}
}  // namespace

// type 3 with its transform
// @gow1 002681b8 @gow2 001891d0
void light_init_type3(void* state, const be<u32>* xf, const be<f32>* pos, f32 a40, f32 a44, u8 flag, f32 a4c) {
    init_typed(static_cast<LightState*>(state), 3, xf, pos, a40, a44, flag, a4c);
}
// type 2 with its transform
// @gow1 00268268 @gow2 00189280
void light_init_type2(void* state, const be<u32>* xf, const be<f32>* pos, f32 a40, f32 a44, u8 flag, f32 a4c) {
    init_typed(static_cast<LightState*>(state), 2, xf, pos, a40, a44, flag, a4c);
}

// type 4 (two more values by pointer and one more float)
// @gow1 00268100 @gow2 00189118
void light_init_type4(void* state, const be<u32>* xf, const be<f32>* pos, f32 a40, f32 a44, const be<f32>* a54,
                      const be<f32>* a58, f32 a5c, u8 flag, f32 a4c) {
    auto* l = static_cast<LightState*>(state);
    copy_xf(l, xf);
    set_pos(l, pos);
    l->type = 4;
    l->_40 = a40;
    l->_44 = a44;
    l->_4c = a4c;
    l->_54 = f32(*a54);
    l->_58 = f32(*a58);
    l->_50 = 0;
    l->flag = flag;
    l->_5c = a5c;
}

// n packed normals (11:10:11 bits, signed; x and z over 1023, y over 511) into float triples
// @gow1 00269150 @gow2 0018a168
void normals_unpack(const be<u32>* in, be<f32>* out, s32 n) {
    for (s32 i = 0; i < n; ++i) {
        const u32 w = in[i];
        const s32 a = s32(w << 11) >> 21;            // bits 10..20
        const s32 b = s32(s16(u16(w << 6))) >> 6;    // bits 0..9
        const s32 c = s32(w) >> 21;                  // bits 21..31
        out[i * 3 + 1] = f32(a) / 1023.0f;
        out[i * 3 + 2] = f32(b) / 511.0f;
        out[i * 3 + 0] = f32(c) / 1023.0f;
    }
}

namespace {
struct Vec4Vector {   // a Dinkumware vector of 16-byte elements
    be<u32> _alloc;
    bep<be<f32>> first, last, end;
};
}  // namespace

// each element's x of `src` into the w of the same element of `dst`
// @gow1 002691f0 @gow2 0018a208
void vec4_copy_x_to_w(const void* src, void* dst) {
    const auto* s = static_cast<const Vec4Vector*>(src);
    const auto* d = static_cast<const Vec4Vector*>(dst);
    if (!s->first) return;
    const u32 n = (addr_of(s->last.get()) - addr_of(s->first.get())) >> 4;
    for (u32 i = 0; i < n; ++i) d->first.get()[i * 4 + 3] = f32(s->first.get()[i * 4]);
}

// ---- light math and light records in streams

namespace {
constexpr f32 kFltEpsilon = 1.1920929e-07f;   // 0x34000000 (0x479738)

// the inlined one-byte read: a bool (byte != 0)
u8 read_flag(core::Reader* r) {
    u8 b;
    if (u32(r->end) == u32(r->pos)) {
        b = 0;
        core::reader_read(r, &b, 1);
    } else {
        r->total = u32(r->total) + 1;
        b = r->buf.get()[u32(r->pos)];
        r->pos = u32(r->pos) + 1;
    }
    return b != 0 ? 1 : 0;
}
f32 read_f32(core::Reader* r) { return f32(core::read_be<be<f32>>(r)); }
u32 read_u32v(core::Reader* r) { return u32(core::read_be<be<u32>>(r)); }
}  // namespace

// @gow1 002683d0 @gow2 001893e8  where a light acts on `point`: the light's origin (its translation; type 3 (directional):
// 4000 units back from the point along the light's row 2) turned toward the point (quat_turn_tilt from +z),
// `offset` scaled by +0x4c (and 4000 for type 3) rotated by that turn and added. out[0..2] that position,
// out[3..5] the unit direction from it to the point, *dist the distance.
void light_sample_point(be<f32>* out, const void* state, const be<f32>* point, be<f32>* dist,
                        const be<f32>* offset) {
    const auto* l = static_cast<const LightState*>(state);
    f32 k, ox, oy, oz;
    const f32 px = point[0], py = point[1], pz = point[2];
    if (u32(l->type) == 3) {
        k = 4000.0f;
        const f32 dx = f32(l->xf[6]) * k, dy = f32(l->xf[7]) * k, dz = f32(l->xf[8]) * k;
        oz = pz - dz;
        ox = px - dx;
        oy = py - dy;
    } else {
        k = 1.0f;
        oz = l->xf[11];
        ox = l->xf[9];
        oy = l->xf[10];
    }
    f32 d[3] = {px - ox, py - oy, pz - oz};
    const f32 z_axis[3] = {0.0f, 0.0f, 1.0f};
    const f32 inv = 1.0f / std::sqrt(std::fmaf(d[2], d[2], std::fmaf(d[0], d[0], d[1] * d[1])));
    d[2] *= inv;
    d[0] *= inv;
    d[1] *= inv;
    f32 q[4];
    component::quat_turn_tilt(q, z_axis, d);
    const f32 s = l->_4c;
    const f32 sx = s * f32(offset[0]), sy = s * f32(offset[1]), sz = s * f32(offset[2]);
    const f32 qx = q[0], qy = q[1], qz = q[2], qw = q[3];
    // t = q * (s, 0)
    const f32 tx = std::fmaf(sx, qw, sz * qy) - sy * qz;
    const f32 ty = std::fmaf(sy, qw, sx * qz) - sz * qx;
    const f32 tz = std::fmaf(sz, qw, sy * qx) - sx * qy;
    const f32 tw = std::fmaf(sz, -qz, std::fmaf(sy, -qy, -(sx * qx)));
    // r = t * conj(q)
    const f32 ry = std::fmaf(qz, tx, std::fmaf(qw, ty, -(tw * qy)) - qx * tz);
    const f32 rx = std::fmaf(qy, tz, std::fmaf(qw, tx, -(tw * qx)) - qz * ty);
    const f32 rz = std::fmaf(qx, ty, std::fmaf(qw, tz, -(tw * qz)) - qy * tx);
    const f32 wy = std::fmaf(k, ry, oy);
    const f32 wx = std::fmaf(k, rx, ox);
    const f32 wz = std::fmaf(k, rz, oz);
    const f32 ey = py - wy, ex = px - wx, ez = pz - wz;
    const f32 len = std::sqrt(std::fmaf(ez, ez, std::fmaf(ex, ex, ey * ey)));
    *dist = len;
    const f32 il = 1.0f / len;
    out[2] = wz;
    out[1] = wy;
    out[0] = wx;
    out[3] = ex * il;
    out[5] = ez * il;
    out[4] = ey * il;
}

// @gow1 00268664 @gow2 0018967c  a light's intensity at `point` with surface normal `normal` (never below 0; `two_sided`:
// the cosine terms taken as absolute values). The distance falloff is (1 - d / +0x40)^+0x44 (clamped at 0),
// not used by types 0 / 1 (ambient: 1) and 3 (directional: -row2 . n). Type 2 (point): n . l. Type 4
// (spot, cone +0x54 radians, soft edge +0x58 more): a cone of pi acts as 1; outside the outer cone 0, else
// max(n . l, 0) (times the cosine to the +0x5c power when that is not 0) times the edge ramp.
f32 light_intensity(const void* state, const be<f32>* point, const be<f32>* normal, s32 two_sided) {
    const auto* l = static_cast<const LightState*>(state);
    const f32 dy = f32(l->xf[10]) - f32(point[1]);
    const f32 dx = f32(l->xf[9]) - f32(point[0]);
    const f32 dz = f32(l->xf[11]) - f32(point[2]);
    f32 dist = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
    if (!(dist >= kFltEpsilon)) dist = kFltEpsilon;
    const f32 inv = 1.0f / dist;
    const f32 lz = dz * inv, lx = dx * inv, ly = dy * inv;
    f32 att = 1.0f - dist / f32(l->_40);
    if (!(att > 0.0f)) att = 0.0f;
    f32 falloff = libm::powf(att, l->_44);
    f32 v;
    switch (u32(l->type)) {
    case 0:
    case 1:
        falloff = 1.0f;
        v = 1.0f;
        break;
    case 2:
        v = std::fmaf(lz, normal[2], std::fmaf(lx, normal[0], ly * f32(normal[1])));
        break;
    case 3:
        falloff = 1.0f;
        v = std::fmaf(-f32(l->xf[8]), normal[2],
                      std::fmaf(-f32(l->xf[7]), normal[1], -(f32(l->xf[6]) * f32(normal[0]))));
        break;
    case 4: {
        const f32 cone = l->_54;
        if (std::fabs(3.14159274f - cone) < kFltEpsilon) {
            v = 1.0f;
            break;
        }
        f32 c = std::fmaf(lz, -f32(l->xf[8]), std::fmaf(ly, -f32(l->xf[7]), -(f32(l->xf[6]) * lx)));
        if (c < 0.0f) c = 0.0f;
        const f32 inner = math::sin_cos(cone, 1);
        const f32 outer = math::sin_cos(cone + f32(l->_58), 1);
        f32 width = inner - outer;
        if (width < kFltEpsilon) width = kFltEpsilon;
        if (!(c >= outer)) {
            v = 0.0f;
            break;
        }
        f32 nl = std::fmaf(lz, normal[2], std::fmaf(lx, normal[0], ly * f32(normal[1])));
        if (nl < 0.0f) nl = 0.0f;
        f32 m = nl;
        if (f32(l->_5c) != 0.0f) m = nl * libm::powf(c, l->_5c);
        f32 t = (c - outer) / width;
        if (!(t < 1.0f)) t = 1.0f;
        if (!(t > 0.0f)) t = 0.0f;
        v = m * t;
        break;
    }
    default:
        v = 1.0f;
        break;
    }
    if (two_sided != 0) v = std::fabs(v);
    v *= falloff;
    return v < 0.0f ? 0.0f : v;
}

// @gow1 00268a04 @gow2 00189a1c  a light record into the stream: transform, type, position, +0x40 +0x44, the flag byte,
// +0x4c, the +0x50 byte, +0x54 +0x58 +0x5c, the words +0x60 +0x64
void light_write(const void* state, core::Stream* s) {
    const auto* l = static_cast<const LightState*>(state);
    component::mat34_write(l->xf, s);
    core::stream_write_be<u32>(s, l->type);
    component::vec3_write(l->pos, s);
    core::stream_write_be<f32>(s, l->_40);
    core::stream_write_be<f32>(s, l->_44);
    core::stream_put(s, l->flag);
    core::stream_write_be<f32>(s, l->_4c);
    core::stream_put(s, l->_50);
    core::stream_write_be<f32>(s, l->_54);
    core::stream_write_be<f32>(s, l->_58);
    core::stream_write_be<f32>(s, l->_5c);
    core::stream_write_be<u32>(s, l->_60);
    core::stream_write_be<u32>(s, l->_64);
}

// @gow1 00268c1c @gow2 00189c34 @gow1 00268eb4 @gow2 00189ecc  a light record from the reader (the order light_write writes; the two bytes
// become 0 / 1). Two identical copies.
void light_read(void* state, core::Reader* r) {
    auto* l = static_cast<LightState*>(state);
    component::mat34_read(l->xf, r);
    l->type = read_u32v(r);
    core::read_vec3(l->pos, r);
    l->_40 = read_f32(r);
    l->_44 = read_f32(r);
    l->flag = read_flag(r);
    l->_4c = read_f32(r);
    l->_50 = read_flag(r);
    l->_54 = read_f32(r);
    l->_58 = read_f32(r);
    l->_5c = read_f32(r);
    l->_60 = read_u32v(r);
    l->_64 = read_u32v(r);
}

}  // namespace gowc::render
