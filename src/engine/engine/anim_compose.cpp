// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2 (moved from src/gow1/engine/anim_compose.cpp, with class3_pose_channel_changed and its tables from world_class.cpp): the class 3 pose channel's composers, which turn the
// sampled joint keys into the joints' output matrices (0x40 bytes each, rows 0..2 the axes, row 3 the
// position). class3_pose_channel_changed (world_class.cpp) picks one by the changed parts (ch+0x5c: 1
// rotation, 2 position, 4 scale) and the skeleton kind; it calls composer(out = ch+0x60, skel = ch+0x80, ch).
//
// Joints come in groups of four: ch+0x204 is the group count, and each group has one 16-bit mask word per
// part (ch+0x84 rotations, ch+0x104 positions, ch+0x184 scales; 4 bits per joint). Every per-joint buffer
// keeps 16 bytes per joint: the evaluator's rotations (+0x5c, 18.14 fixed point angles, or a quaternion
// when the joint's flag 0x8000 is set), positions (+0x60) and scales (+0x64), and the channel's bind
// rotations (+0x208), pivots (+0x20c), bind scales (+0x210) and offsets (+0x214). When no single evaluator
// plays (ch+0x7c is 0) the evaluators are blended into the first one's (ch+0x78) buffers first.
//
// The skeleton's joint records (skel+0x58, 16 bytes per joint): +0 flags (1: bind scale on rotation-only
// poses, 2: scale joints carry the bind rotation, 8: times a parent matrix, 0x10: float angles with a pivot,
// 0x40: undoes the parent's scale, 0x8000: quaternion rotation), +8 the parent's joint index (s16, its
// scale), +0xa a matrix index (s16) into the table at ch+0x70 (+4: the table's offset from it).
//
// By the skeleton kind word's bits 0x200 / 0x400 / 0x800: the "_parent" composers (also flags 8 and 0x40)
// serve the scaled parts of every kind with 0x200 and the rotation-only ones of 0x200 | 0x400; the
// "_bind_scale" rotation composers (flag 1) serve the kinds with 0x800.
//
// GOW2: the skeleton keeps its joint records at +0x5c (GOW1 +0x58); the angle constants are the nearer floats
// (2 pi / 16384 = 0x39c90fdb in the quaternion rows, 2^28 / 2 pi = 0x4c22f983); a flag 0x10 joint's rotation is its
// 18.14 rotation entry (GOW1 three float angles). GOW2's "all" composers differ more (fn_ placeholders below).
#include "gow1/engine/object.h"

#include <bit>
#include <cmath>

#include "gow1/core/trig.h"
#include "gowc/game.h"

// not decompiled yet
extern "C" {
extern gowc::u8 g_00563770[4];   // the sine table (4096 floats over a quarter turn)
}

namespace gowc::engine {

void mat3_mul_in_place(be<f32>* a, const be<f32>* b);   // 0x1cc170

namespace {

u16 rd16(const u8* p) { return *reinterpret_cast<const be<u16>*>(p); }
u32 rd32(const u8* p) { return *reinterpret_cast<const be<u32>*>(p); }
f32 rdf(const u8* p) { return *reinterpret_cast<const be<f32>*>(p); }
u8* rdp(const u8* p) { return ptr<u8>(rd32(p)); }
be<f32>* floats(u8* p) { return reinterpret_cast<be<f32>*>(p); }
const be<f32>* floats(const u8* p) { return reinterpret_cast<const be<f32>*>(p); }
// a float moved with lfs/stfs (bit exact)
void copy_word(be<f32>& dst, const u8* src) { reinterpret_cast<be<u32>&>(dst) = rd32(src); }

enum : u32 { kRot = 1, kPos = 2, kScale = 4 };

// ---- blending the channel's evaluators into the first one's buffers ----
//
// An evaluator's weight is the product of its +0x1c, +0x20 and +0x28; one at or below 1/4096 is left out.
// The rotation buffers hold 18.14 fixed point: angles in units of 2 pi / 16384 (wrapped to +-2^27 around the
// value they blend with), or, for the joints with flag 0x8000, a quaternion whose parts are blended by slerp.
// Joint masks: one 16-bit word per group of four joints, 4 bits per joint.

namespace {

constexpr f32 kAngleUnit = std::bit_cast<f32>(0x39c90fd8u);     // 2 pi / 16384 (0x4ff31c)
constexpr f32 kAngleScale = std::bit_cast<f32>(GOWC_PICK(0x4c22f986u, 0x4c22f983u));   // 2^28 / (2 pi) (GOW1 0x4ff328)
constexpr f32 kMinWeight = std::bit_cast<f32>(0x39800000u);     // 1 / 4096 (0x4ff2dc)
constexpr u32 kAngleMask = 0x0fffc000u;                          // an angle's 14 integer bits

s32 fctiwz(f32 x) {
    if (!(x == x)) return s32(0x80000000u);
    if (x >= 2147483648.0f) return 0x7fffffff;
    if (x <= -2147483648.0f) return s32(0x80000000u);
    return s32(x);
}
f32 fixed_angle(u32 v) { return f32(s32(v) >> 14); }

be<s32>* buf_at(u8* e, u32 off) { return ptr<be<s32>>(rd32(e + off)); }
f32 eval_weight(const u8* e) { return rdf(e + 0x1c) * rdf(e + 0x20) * rdf(e + 0x28); }
bool joint_quat(const u8* e, u32 j) { return (rd32(rdp(e + 0x6c) + j * 16) & 0x8000) != 0; }

// every joint whose bits are set in the group words, by its index
template <class F>
void each_masked_joint(const u8* e, const be<u16>* masks, F f) {
    const u32 groups = rd32(e + 0x1f0);
    for (u32 g = 0; g != groups; ++g) {
        const u32 m = u16(masks[g]);
        for (u32 k = 0; k < 4; ++k)
            if ((m >> (k * 4)) & 0xf) f(g * 4 + k);
    }
}

// an angle moved by whole turns to within half a turn of `near`
u32 angle_near(u32 v, u32 near) {
    u32 a = v & kAngleMask;
    const s32 d = s32(a - near);
    if (d > 0x08000000) a -= 0x10000000u;
    if (d < -0x08000000) a += 0x10000000u;
    return a;
}

struct Quat {
    f32 x, y, z, w;
};

// @gow1 001273a8 @gow2 00218efc  the blend from a to b at t: a below 0.008, b above 0.992; else both normalised (unless
// zero), b flipped to a's side, a straight blend when they are within cos 0.966, else the arc
Quat quat_blend(Quat a, Quat b, f32 t) {
    if (t < 0.008f) return a;
    if (t > 0.992f) return b;
    const f32 na = std::sqrt(std::fmaf(a.w, a.w, std::fmaf(a.z, a.z, std::fmaf(a.x, a.x, a.y * a.y))));
    if (na != 0.0f) a = {a.x / na, a.y / na, a.z / na, a.w / na};
    const f32 nb = std::sqrt(std::fmaf(b.w, b.w, std::fmaf(b.z, b.z, std::fmaf(b.x, b.x, b.y * b.y))));
    if (nb != 0.0f) b = {b.x / nb, b.y / nb, b.z / nb, b.w / nb};
    f32 dot = std::fmaf(b.w, a.w, std::fmaf(b.z, a.z, std::fmaf(b.x, a.x, b.y * a.y)));
    if (dot < 0.0f) {
        dot = -dot;
        b = {-b.x, -b.y, -b.z, -b.w};
    }
    if (dot > 0.966f)
        return {std::fmaf(t, b.x - a.x, a.x), std::fmaf(t, b.y - a.y, a.y), std::fmaf(t, b.z - a.z, a.z),
                std::fmaf(t, b.w - a.w, a.w)};
    const f32 theta = math::acos_poly(dot);
    const f32 inv = 1.0f / math::sin_cos(theta, 0);
    const f32 sa = math::sin_cos(theta * (1.0f - t), 0);
    const f32 kb = inv * math::sin_cos(t * theta, 0);
    const f32 ka = inv * sa;
    return {std::fmaf(ka, a.x, kb * b.x), std::fmaf(ka, a.y, kb * b.y), std::fmaf(ka, a.z, kb * b.z),
            std::fmaf(ka, a.w, kb * b.w)};
}

Quat quat_of(const be<s32>* v) {
    return {fixed_angle(u32(v[0])) * kAngleUnit, fixed_angle(u32(v[1])) * kAngleUnit,
            fixed_angle(u32(v[2])) * kAngleUnit, fixed_angle(u32(v[3])) * kAngleUnit};
}
void quat_store(be<s32>* v, Quat q) {
    v[0] = fctiwz(q.x * kAngleScale);
    v[1] = fctiwz(q.y * kAngleScale);
    v[2] = fctiwz(q.z * kAngleScale);
    v[3] = fctiwz(q.w * kAngleScale);
}

// @gow1 0012dab4 @gow2 0022018c  the first evaluator into `dst` (part 0 rotations, 1 positions, 2 scales) for the masked
// joints: rotations scaled by the weight (quaternions copied), which also starts the channel's weight sum
// (+0x21c); positions / scales scaled in x, y, z with w copied
void blend_first(u8* e, u32 part, be<s32>* dst, const be<u16>* masks) {
    const f32 w = eval_weight(e);
    if (part != 0) {
        const auto* src = reinterpret_cast<const be<f32>*>(buf_at(e, 0x5c + part * 4));
        auto* d = reinterpret_cast<be<f32>*>(dst);
        each_masked_joint(e, masks, [&](u32 j) {
            for (int c = 0; c < 3; ++c) d[j * 4 + c] = w * f32(src[j * 4 + c]);
            d[j * 4 + 3] = src[j * 4 + 3];
        });
        return;
    }
    *reinterpret_cast<be<f32>*>(rdp(e + 0x50) + 0x21c) = w;
    const s32 wi = fctiwz(w * 16384.0f);
    const be<s32>* src = buf_at(e, 0x5c);
    each_masked_joint(e, masks, [&](u32 j) {
        if (joint_quat(e, j)) {
            for (int c = 0; c < 4; ++c) dst[j * 4 + c] = s32(src[j * 4 + c]);
        } else {
            for (int c = 0; c < 4; ++c) dst[j * 4 + c] = s32(u32((s32(src[j * 4 + c]) >> 14) * wi) & kAngleMask);
        }
    });
}

// @gow1 0012dde4 @gow2 002204bc  positions / scales: x, y, z plus the weight times the evaluator's, w set to 1
void blend_add(u8* e, u32 part, be<s32>* dst, const be<u16>* masks) {
    const f32 w = eval_weight(e);
    const auto* src = reinterpret_cast<const be<f32>*>(buf_at(e, 0x5c + part * 4));
    auto* d = reinterpret_cast<be<f32>*>(dst);
    each_masked_joint(e, masks, [&](u32 j) {
        for (int c = 0; c < 3; ++c) d[j * 4 + c] = std::fmaf(w, f32(src[j * 4 + c]), f32(d[j * 4 + c]));
        d[j * 4 + 3] = 1.0f;
    });
}

// @gow1 0012e544 @gow2 00220e00  rotations: the weight added to the channel's sum; angles (wrapped near the first
// evaluator's, `base`) added times the weight; quaternions blended toward the evaluator's by its share of
// the sum (an additive evaluator, flag 8, applies its rotation on top first)
void blend_rot(u8* e, be<s32>* dst, const be<s32>* base, const be<u16>* masks) {
    const f32 w = eval_weight(e);
    auto& sum = *reinterpret_cast<be<f32>*>(rdp(e + 0x50) + 0x21c);
    const s32 wi = fctiwz(w * 16384.0f);
    const f32 total = w + f32(sum);
    sum = total;
    const f32 share = w / total;
    const be<s32>* src = buf_at(e, 0x5c);
    const bool additive = (rd32(e + 0x30) & 8) != 0;
    each_masked_joint(e, masks, [&](u32 j) {
        be<s32>* d = dst + j * 4;
        const be<s32>* s = src + j * 4;
        if (joint_quat(e, j)) {
            const Quat a = quat_of(d);
            Quat b = quat_of(s);
            if (additive) {
                const f32 dot = std::fmaf(a.z, b.z, std::fmaf(a.x, b.x, a.y * b.y));
                b = {std::fmaf(a.w, b.x, a.x * b.w) + std::fmaf(a.y, b.z, -(a.z * b.y)),
                     std::fmaf(a.w, b.y, a.y * b.w) + std::fmaf(a.z, b.x, -(a.x * b.z)),
                     std::fmaf(a.w, b.z, a.z * b.w) + std::fmaf(a.x, b.y, -(a.y * b.x)), std::fmaf(a.w, b.w, -dot)};
            }
            quat_store(d, quat_blend(a, b, share));
            return;
        }
        const be<s32>* bs = base + j * 4;
        for (int c = 0; c < 3; ++c) {
            const u32 v = angle_near(u32(s[c]), u32(bs[c]));
            d[c] = s32(u32((s32(v) >> 14) * wi) + u32(s32(d[c])));
        }
    });
}

// @gow1 0012eadc @gow2 00220614  an overriding evaluator (flag 0x100) laid over `dst` by its weight, on its own joint masks
// (+0x70 + part * 0x80): angles (wrapped near dst's) mixed in 1/16384ths (w reduced to its integer part),
// quaternions blended; positions / scales mixed in x, y, z with w set to 1
void blend_over(u8* e, u32 part, be<s32>* dst) {
    const auto* masks = reinterpret_cast<const be<u16>*>(e + 0x70 + part * 0x80);
    if (part != 0) {
        const f32 w = rdf(e + 0x1c) * rdf(e + 0x20) * rdf(e + 0x28);
        const f32 keep = 1.0f - w;
        const auto* src = reinterpret_cast<const be<f32>*>(buf_at(e, 0x5c + part * 4));
        auto* d = reinterpret_cast<be<f32>*>(dst);
        each_masked_joint(e, masks, [&](u32 j) {
            for (int c = 0; c < 3; ++c)
                d[j * 4 + c] = std::fmaf(keep, f32(d[j * 4 + c]), w * f32(src[j * 4 + c]));
            d[j * 4 + 3] = 1.0f;
        });
        return;
    }
    const f32 w = eval_weight(e);
    const s32 wi = fctiwz(w * 16384.0f);
    const s32 keep = 0x4000 - wi;
    const be<s32>* src = buf_at(e, 0x5c);
    each_masked_joint(e, masks, [&](u32 j) {
        be<s32>* d = dst + j * 4;
        const be<s32>* s = src + j * 4;
        if (joint_quat(e, j)) {
            quat_store(d, quat_blend(quat_of(d), quat_of(s), w));
            return;
        }
        for (int c = 0; c < 3; ++c) {
            const u32 v = angle_near(u32(s[c]), u32(d[c]));
            d[c] = s32(u32((s32(d[c]) >> 14) * keep) + u32((s32(v) >> 14) * wi));
        }
        d[3] = s32(d[3]) >> 14;
    });
}

// the channel's tracks (+0x18) and each track's evaluators (+0xc), both rings linked at +4
template <class F>
void each_eval(u8* ch, F f) {
    auto* tracks = reinterpret_cast<ObjLink*>(ch + 0x18);
    for (ObjLink* t = tracks->next.get(); t && t != tracks; t = t->next.get()) {
        u8* track = reinterpret_cast<u8*>(t) - 4;
        auto* evals = reinterpret_cast<ObjLink*>(track + 0xc);
        for (ObjLink* n = evals->next.get(); n && n != evals; n = n->next.get()) f(reinterpret_cast<u8*>(n) - 4);
    }
}

}  // namespace

// @gow1 00125f08 @gow2 00217a3c  the channel's evaluators blended into the buffers given (each may be null), on the
// channel's joint masks: first the plain ones (the first sets, the rest add), then, when there are any, the
// additive / overriding ones (flags 0x108) on top
void pose_blend(u8* ch, be<s32>* rot, be<s32>* pos, be<s32>* scale) {
    const auto* rot_masks = reinterpret_cast<const be<u16>*>(ch + 0x84);
    const auto* pos_masks = reinterpret_cast<const be<u16>*>(ch + 0x104);
    const auto* scale_masks = reinterpret_cast<const be<u16>*>(ch + 0x184);
    const be<s32>* base = nullptr;   // the first evaluator's rotations
    bool first = true;
    bool layered = false;
    each_eval(ch, [&](u8* e) {
        if (!(eval_weight(e) > kMinWeight)) return;
        if (rd32(e + 0x30) & 0x108) {
            layered = true;
            return;
        }
        if (first) {
            if (rot) {
                blend_first(e, 0, rot, rot_masks);
                base = buf_at(e, 0x5c);
            }
            if (pos) blend_first(e, 1, pos, pos_masks);
            if (scale) blend_first(e, 2, scale, scale_masks);
            first = false;
            return;
        }
        if (rot) blend_rot(e, rot, base, rot_masks);
        if (pos) blend_add(e, 1, pos, pos_masks);
        if (scale) blend_add(e, 2, scale, scale_masks);
    });
    if (!layered) return;
    each_eval(ch, [&](u8* e) {
        if (!(eval_weight(e) > kMinWeight)) return;
        const u32 flags = rd32(e + 0x30);
        if (!(flags & 0x108)) return;
        if (!base) {   // nothing plain played: this one starts the rotations (the PS3 does not check rot here)
            blend_first(e, 0, rot, rot_masks);
            base = buf_at(e, 0x5c);
            return;
        }
        if (flags & 0x100) {
            if (rot) blend_over(e, 0, rot);
            if (pos) blend_over(e, 1, pos);
            if (scale) blend_over(e, 2, scale);
            return;
        }
        if (rot) blend_rot(e, rot, base, rot_masks);
        if (scale) blend_add(e, 2, scale, scale_masks);   // (additive positions are not applied)
    });
}

// The evaluator buffers a composer reads: the single evaluator's (ch+0x7c), or the first one's (ch+0x78)
// after blending all of them into it (only the buffers asked for).
struct PoseBufs {
    u8* rot = nullptr;
    u8* pos = nullptr;
    u8* scale = nullptr;
};
PoseBufs pose_bufs(u8* ch, u32 parts) {
    PoseBufs b;
    const bool blend = rd32(ch + 0x7c) == 0;
    u8* e = rdp(ch + (blend ? 0x78 : 0x7c));
    if (parts & kRot) b.rot = rdp(e + 0x5c);
    if (parts & kPos) b.pos = rdp(e + 0x60);
    if (parts & kScale) b.scale = rdp(e + 0x64);
    // (PC guard, not PS3 code: an evaluator made for clips without scale tracks (+0x64 0, the
    // construct's take(0x4000)) still composed with the scale part; the PS3 reads the scales from address 0 there
    // (GOW2 rhod16, Kratos climbing out of the water). Unit scales are read instead.)
    if ((parts & kScale) && !b.scale) {
        static u8 ones[0x8000];
        static const bool filled = [] {
            for (u32 i = 0; i < sizeof(ones); i += 4) *reinterpret_cast<be<f32>*>(ones + i) = 1.0f;
            return true;
        }();
        (void)filled;
        b.scale = ones;
    }
    if (blend)
        pose_blend(ch, reinterpret_cast<be<s32>*>(b.rot), reinterpret_cast<be<s32>*>(b.pos),
                   reinterpret_cast<be<s32>*>(b.scale));
    return b;
}

struct Joint {
    be<f32>* m;      // the output matrix
    u32 off;         // the joint's byte offset in the 16-byte-per-joint buffers
    const u8* rec;   // the skeleton's joint record
    bool rot, pos, scale;   // which changed-part masks hold the joint
    u32 flags() const { return rd32(rec); }
};

// Walks the joints of the masks `parts` selects (or'ed per group) and composes each, then bumps the
// transform stamp and marks the skeleton's world matrices stale (skel+0x40).
template <class F>
void pose_compose_joints(u8* out, u8* skel, u8* ch, u32 parts, F&& compose) {
    const u32 groups = rd32(ch + 0x204);
    const u8* recs = rdp(skel + GOWC_PICK(0x58, 0x5c));   // the joint records
    for (u32 g = 0; g != groups; ++g) {
        const u32 mr = rd16(ch + 0x84 + g * 2);
        const u32 mp = rd16(ch + 0x104 + g * 2);
        const u32 ms = rd16(ch + 0x184 + g * 2);
        u32 mask = ((parts & kRot) ? mr : 0) | ((parts & kPos) ? mp : 0) | ((parts & kScale) ? ms : 0);
        if (!mask) continue;
        for (u32 j = 0;; ++j) {
            const u32 bits = 0xfu << (j * 4);
            if (mask & bits) {
                const u32 off = g * 0x40 + j * 0x10;
                compose(Joint{floats(out + g * 0x100 + j * 0x40), off, recs + off, (mr & bits) != 0,
                              (mp & bits) != 0, (ms & bits) != 0});
            }
            mask &= ~bits;
            if (!(mask & 0xffff)) break;
        }
    }
    g_xform_stamp = u64(g_xform_stamp) + 1;
    *reinterpret_cast<be<u64>*>(skel + 0x40) = 0;
}

// sine of a 14-bit angle (0x4000 = a full turn) from the quarter-turn table
f32 sine14(u32 a) {
    const be<f32>* table = ptr<be<f32>>(rd32(g_00563770));
    f32 s = 1.0f;
    if (a > 0x1fff) {
        a -= 0x2000;
        s = -1.0f;
    }
    if (a > 0xfff) {
        a = 0x2000 - a;
        if (a > 0xfff) return s;   // a quarter turn exactly
    }
    return s * f32(table[a]);
}

// Rows 0..2 from the three 18.14 angles (x, y, z): R = Rz * Ry * Rx with the rows as the axes.
void pose_rot_euler(be<f32>* m, const u8* w) {
    const u32 ax = (rd32(w) >> 14) & 0x3fff;
    const u32 ay = (rd32(w + 4) >> 14) & 0x3fff;
    const u32 az = (rd32(w + 8) >> 14) & 0x3fff;
    const f32 sx = sine14(ax), cx = sine14((ax + 0x1000) & 0x3fff);
    const f32 sy = sine14(ay), cy = sine14((ay + 0x1000) & 0x3fff);
    const f32 sz = sine14(az), cz = sine14((az + 0x1000) & 0x3fff);
    const f32 sxsy = sx * sy;
    const f32 cxsy = cx * sy;
    m[0] = cz * cy;
    m[1] = cy * sz;
    m[2] = -sy;
    m[3] = 0.0f;
    m[4] = std::fmaf(cz, sxsy, -(cx * sz));
    m[5] = std::fmaf(sz, sxsy, cz * cx);
    m[6] = sx * cy;
    m[7] = 0.0f;
    m[8] = std::fmaf(cz, cxsy, sx * sz);
    m[9] = std::fmaf(sz, cxsy, -(cz * sx));
    m[10] = cx * cy;
    m[11] = 0.0f;
}

}  // namespace

// Rows 0..2 from a quaternion (x, y, z, w) kept as four 18.14 words; it is normalized first (unless its
// length is 0).
// @gow1 00125b38 @gow2 002191e4
static void pose_rot_quat(const u8* w, be<f32>* m) {
    constexpr f32 k = std::bit_cast<f32>(GOWC_PICK(0x39c90fd8u, 0x39c90fdbu));   // 2 pi / 16384
    f32 x = f32(s32(rd32(w)) >> 14) * k;
    f32 y = f32(s32(rd32(w + 4)) >> 14) * k;
    f32 z = f32(s32(rd32(w + 8)) >> 14) * k;
    f32 q = f32(s32(rd32(w + 0xc)) >> 14) * k;
    const f32 n = std::sqrt(std::fmaf(q, q, std::fmaf(z, z, std::fmaf(x, x, y * y))));
    if (!(n == 0.0f)) {
        y = y / n;
        z = z / n;
        q = q / n;
        x = x / n;
    }
    const f32 z2 = z + z, y2 = y + y, x2 = x + x;
    const f32 zz = z2 * z, yy = y2 * y, xx = x2 * x;
    const f32 xy = y2 * x, xz = z2 * x, yz = z2 * y;
    const f32 zw = z2 * q, xw = x2 * q, yw = y2 * q;
    m[3] = 0.0f;
    m[0] = 1.0f - (zz + yy);
    m[1] = zw + xy;
    m[2] = xz - yw;
    m[4] = xy - zw;
    m[5] = 1.0f - (zz + xx);
    m[6] = yz + xw;
    m[7] = 0.0f;
    m[8] = xz + yw;
    m[9] = yz - xw;
    m[10] = 1.0f - (yy + xx);
    m[11] = 0.0f;
}

// mat3_mul_in_place (0x1cc170, GOW2 0x2b806c) moved to src/engine/engine/object.cpp (GOW2's pose
// joint matrix uses it)

namespace {

// the joint's rotation rows from its 16-byte rotation entry
void pose_rot(be<f32>* m, const u8* w, u32 flags) {
    if (flags & 0x8000) pose_rot_quat(w, m);
    else pose_rot_euler(m, w);
}

// rows 0..2 (all four words) times x, y, z
void scale_rows(be<f32>* m, f32 x, f32 y, f32 z) {
    for (u32 i = 0; i < 4; ++i) {
        m[i] = x * f32(m[i]);
        m[4 + i] = y * f32(m[4 + i]);
        m[8 + i] = z * f32(m[8 + i]);
    }
}
void scale_rows(be<f32>* m, const u8* v) { scale_rows(m, rdf(v), rdf(v + 4), rdf(v + 8)); }

// rows 0..2 = the scale's diagonal
void diag_scale(be<f32>* m, const u8* v) {
    copy_word(m[0], v);
    m[1] = 0.0f;
    m[2] = 0.0f;
    m[3] = 0.0f;
    m[4] = 0.0f;
    copy_word(m[5], v + 4);
    m[6] = 0.0f;
    m[7] = 0.0f;
    m[8] = 0.0f;
    m[9] = 0.0f;
    copy_word(m[10], v + 8);
    m[11] = 0.0f;
}

// row 3 = the position (four words)
void copy_pos(be<f32>* m, const u8* v) {
    for (u32 i = 0; i < 4; ++i) copy_word(m[12 + i], v + i * 4);
}

// flag 8: times the joint's matrix from the table at ch+0x70
void parent_mul(be<f32>* m, const u8* rec, u32 table) {
    const u32 b = table + u32(s32(s16(rd16(rec + 0xa)))) * 0x40;
    mat3_mul_in_place(m, floats(ptr<u8>(b)));
}
u32 matrix_table(u8* ch) {
    const u32 base = rd32(ch + 0x70);
    return base + rd32(ptr<u8>(base) + 4);
}

// flag 0x40: divides the rows by the parent joint's scale
void inv_parent_scale(be<f32>* m, const u8* rec, u8* scale) {
    const u8* p = ptr<u8>(addr_of(scale) + u32(s32(s16(rd16(rec + 8)))) * 0x10);
    const f32 ix = 1.0f / rdf(p);
    const f32 iz = 1.0f / rdf(p + 8);
    const f32 iy = 1.0f / rdf(p + 4);
    scale_rows(m, ix, iy, iz);
}

// component j of the row vector v times m
f32 vec_mul(const u8* v, const Mat4& m, u32 j) {
    const f32 x = rdf(v), y = rdf(v + 4), z = rdf(v + 8), w = rdf(v + 0xc);
    return std::fmaf(w, m.m[12 + j], std::fmaf(z, m.m[8 + j], std::fmaf(x, m.m[j], y * f32(m.m[4 + j]))));
}

// a scale joint: the bind rotation scaled (flag 2), else the scale alone
void scale_joint(const Joint& J, u8* bind_rot, u8* scale) {
    if (J.flags() & 2) {
        pose_rot(J.m, bind_rot + J.off, J.flags());
        scale_rows(J.m, scale + J.off);
    } else {
        diag_scale(J.m, scale + J.off);
    }
}

// a flag 0x10 joint's rotation rows: GOW1 three float angles (mat_rotation), GOW2 its 18.14 rotation entry
void flag10_rotation(Mat4& r, const u8* a, u32 flags) {
#if GOWC_GAME == 1
    (void)flags;
    mat_rotation(rdf(a), rdf(a + 4), rdf(a + 8), &r);
#else
    pose_rot(r.m, a, flags);
#endif
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------
// every skeleton kind

// Positions only: row 3 of each changed joint.
// @gow1 001265d4 @gow2 0021815c
void pose_compose_pos(u8* out, u8* skel, u8* ch) {
    const PoseBufs b = pose_bufs(ch, kPos);
    pose_compose_joints(out, skel, ch, kPos, [&](const Joint& J) { copy_pos(J.m, b.pos + J.off); });
}

// ---------------------------------------------------------------------------------------------------------
// skeleton kinds without 0x200 (and the rotation-only composers of 0x200 without 0x400)

// Rotations only.
// @gow1 00127dd8 @gow2 0021f6a4
void pose_compose_rot(u8* out, u8* skel, u8* ch) {
    const PoseBufs b = pose_bufs(ch, kRot);
    pose_compose_joints(out, skel, ch, kRot, [&](const Joint& J) { pose_rot(J.m, b.rot + J.off, J.flags()); });
}

// Rotations only, with the bind scale on flag 1.
// @gow1 00127690 @gow2 0021f194
void pose_compose_rot_bind_scale(u8* out, u8* skel, u8* ch) {
    const PoseBufs b = pose_bufs(ch, kRot);
    u8* bind_scale = rdp(ch + 0x210);
    pose_compose_joints(out, skel, ch, kRot, [&](const Joint& J) {
        pose_rot(J.m, b.rot + J.off, J.flags());
        if (J.flags() & 1) scale_rows(J.m, bind_scale + J.off);
    });
}

// Rotations and positions: every joint of either mask gets both.
// @gow1 0012cc34 @gow2 0021c9e0
void pose_compose_rot_pos(u8* out, u8* skel, u8* ch) {
    const PoseBufs b = pose_bufs(ch, kRot | kPos);
    pose_compose_joints(out, skel, ch, kRot | kPos, [&](const Joint& J) {
        pose_rot(J.m, b.rot + J.off, J.flags());
        copy_pos(J.m, b.pos + J.off);
    });
}

// Rotations and positions (a position only where it changed), with the bind scale on flag 1.
// @gow1 0012c674 @gow2 0021c420
void pose_compose_rot_pos_bind_scale(u8* out, u8* skel, u8* ch) {
    const PoseBufs b = pose_bufs(ch, kRot | kPos);
    u8* bind_scale = rdp(ch + 0x210);
    pose_compose_joints(out, skel, ch, kRot | kPos, [&](const Joint& J) {
        pose_rot(J.m, b.rot + J.off, J.flags());
        if (J.pos) copy_pos(J.m, b.pos + J.off);
        if (J.flags() & 1) scale_rows(J.m, bind_scale + J.off);
    });
}

// Scales only: the bind rotation (flag 2) scaled, or the scale alone.
// @gow1 001281d0 @gow2 00219584
void pose_compose_scale(u8* out, u8* skel, u8* ch) {
    const PoseBufs b = pose_bufs(ch, kScale);
    u8* bind_rot = rdp(ch + 0x208);
    pose_compose_joints(out, skel, ch, kScale, [&](const Joint& J) { scale_joint(J, bind_rot, b.scale); });
}

// Rotations and scales. A flag 0x10 joint's rotation words are float angles: rows 0..2 = scale times that
// rotation, whose row 3 is the pivot (+0x20c), and row 3 = the offset (+0x214) times it.
// @gow1 0012d0a0 @gow2 0021e7ec
void pose_compose_rot_scale(u8* out, u8* skel, u8* ch) {
    const PoseBufs b = pose_bufs(ch, kRot | kScale);
    u8* pivot = rdp(ch + 0x20c);
    u8* offset = rdp(ch + 0x214);
    Mat4 r{};
    pose_compose_joints(out, skel, ch, kRot | kScale, [&](const Joint& J) {
        if (!(J.flags() & 0x10)) {
            pose_rot(J.m, b.rot + J.off, J.flags());
            scale_rows(J.m, b.scale + J.off);
            return;
        }
        diag_scale(J.m, b.scale + J.off);
        flag10_rotation(r, b.rot + J.off, J.flags());
        for (u32 i = 0; i < 4; ++i) copy_word(r.m[12 + i], pivot + J.off + i * 4);
        for (u32 i = 0; i < 4; ++i) J.m[12 + i] = vec_mul(offset + J.off, r, i);
        mat3_mul_in_place(J.m, r.m);
    });
}

// Positions and scales: scale joints as in pose_compose_scale, then the changed positions.
// @gow1 0012c04c @gow2 0021bdf8
void pose_compose_pos_scale(u8* out, u8* skel, u8* ch) {
    const PoseBufs b = pose_bufs(ch, kPos | kScale);
    u8* bind_rot = rdp(ch + 0x208);
    pose_compose_joints(out, skel, ch, kPos | kScale, [&](const Joint& J) {
        if (J.scale) scale_joint(J, bind_rot, b.scale);
        if (J.pos) copy_pos(J.m, b.pos + J.off);
    });
}

// Everything. A flag 0x10 joint (any mask): scale times its rotation (GOW1 float angles, GOW2 its 18.14 rotation
// entry: flag10_rotation), and row 3 = the offset (+0x214) times that rotation plus the position. The rotation
// function leaves the rotation's row 3 alone, so the PS3 used whatever its stack held there; here it is the
// previous such joint's (0 at first). (GOW2's 0x21b37c checked against the asm.)
// @gow1 0012b874 @gow2 0021b37c
void pose_compose_all(u8* out, u8* skel, u8* ch) {
    const PoseBufs b = pose_bufs(ch, kRot | kPos | kScale);
    u8* offset = rdp(ch + 0x214);
    Mat4 r{};
    pose_compose_joints(out, skel, ch, kRot | kPos | kScale, [&](const Joint& J) {
        if (!(J.flags() & 0x10)) {
            if (J.rot || J.scale) {
                pose_rot(J.m, b.rot + J.off, J.flags());
                scale_rows(J.m, b.scale + J.off);
            }
            if (J.pos) copy_pos(J.m, b.pos + J.off);
            return;
        }
        diag_scale(J.m, b.scale + J.off);
        flag10_rotation(r, b.rot + J.off, J.flags());
        mat3_mul_in_place(J.m, r.m);
        for (u32 i = 0; i < 4; ++i) J.m[12 + i] = vec_mul(offset + J.off, r, i) + rdf(b.pos + J.off + i * 4);
    });
}

// ---------------------------------------------------------------------------------------------------------
// skeleton kinds with 0x200 (parent matrices on flag 8, the parent's scale undone on flag 0x40); the
// rotation-only composers only with 0x200 | 0x400

// Rotations only, times the joint's matrix on flag 8.
// @gow1 0012b414 @gow2 0021af1c
void pose_compose_rot_parent(u8* out, u8* skel, u8* ch) {
    const PoseBufs b = pose_bufs(ch, kRot);
    const u32 table = matrix_table(ch);
    pose_compose_joints(out, skel, ch, kRot, [&](const Joint& J) {
        pose_rot(J.m, b.rot + J.off, J.flags());
        if (J.flags() & 8) parent_mul(J.m, J.rec, table);
    });
}

// Rotations only, times the joint's matrix on flag 8, with the bind scale on flag 1.
// @gow1 0012ae9c @gow2 0021a9a4
void pose_compose_rot_bind_scale_parent(u8* out, u8* skel, u8* ch) {
    const PoseBufs b = pose_bufs(ch, kRot);
    const u32 table = matrix_table(ch);
    u8* bind_scale = rdp(ch + 0x210);
    pose_compose_joints(out, skel, ch, kRot, [&](const Joint& J) {
        pose_rot(J.m, b.rot + J.off, J.flags());
        if (J.flags() & 8) parent_mul(J.m, J.rec, table);
        if (J.flags() & 1) scale_rows(J.m, bind_scale + J.off);
    });
}

// Rotations (times the joint's matrix on flag 8) and positions, each where it changed.
// @gow1 001294fc @gow2 0021ce4c
void pose_compose_rot_pos_parent(u8* out, u8* skel, u8* ch) {
    const PoseBufs b = pose_bufs(ch, kRot | kPos);
    const u32 table = matrix_table(ch);
    pose_compose_joints(out, skel, ch, kRot | kPos, [&](const Joint& J) {
        if (J.rot) {
            pose_rot(J.m, b.rot + J.off, J.flags());
            if (J.flags() & 8) parent_mul(J.m, J.rec, table);
        }
        if (J.pos) copy_pos(J.m, b.pos + J.off);
    });
}

// As pose_compose_rot_pos_parent, with the bind scale on flag 1.
// @gow1 00128eb0 @gow2 0021a358
void pose_compose_rot_pos_bind_scale_parent(u8* out, u8* skel, u8* ch) {
    const PoseBufs b = pose_bufs(ch, kRot | kPos);
    const u32 table = matrix_table(ch);
    u8* bind_scale = rdp(ch + 0x210);
    pose_compose_joints(out, skel, ch, kRot | kPos, [&](const Joint& J) {
        if (J.rot) {
            pose_rot(J.m, b.rot + J.off, J.flags());
            if (J.flags() & 8) parent_mul(J.m, J.rec, table);
            if (J.flags() & 1) scale_rows(J.m, bind_scale + J.off);
        }
        if (J.pos) copy_pos(J.m, b.pos + J.off);
    });
}

// Scales only, as pose_compose_scale, then the parent's scale undone on flag 0x40.
// @gow1 0012a824 @gow2 0021e174
void pose_compose_scale_parent(u8* out, u8* skel, u8* ch) {
    const PoseBufs b = pose_bufs(ch, kScale);
    u8* bind_rot = rdp(ch + 0x208);
    pose_compose_joints(out, skel, ch, kScale, [&](const Joint& J) {
        scale_joint(J, bind_rot, b.scale);
        if (J.flags() & 0x40) inv_parent_scale(J.m, J.rec, b.scale);
    });
}

// Rotations and scales: rotation times scale, times the joint's matrix on flag 8, the parent's scale
// undone on flag 0x40.
// @gow1 0012a194 @gow2 0021dae4
void pose_compose_rot_scale_parent(u8* out, u8* skel, u8* ch) {
    const PoseBufs b = pose_bufs(ch, kRot | kScale);
    const u32 table = matrix_table(ch);
    pose_compose_joints(out, skel, ch, kRot | kScale, [&](const Joint& J) {
        pose_rot(J.m, b.rot + J.off, J.flags());
        scale_rows(J.m, b.scale + J.off);
        if (J.flags() & 8) parent_mul(J.m, J.rec, table);
        if (J.flags() & 0x40) inv_parent_scale(J.m, J.rec, b.scale);
    });
}

// Positions and scales: scale joints as in pose_compose_scale_parent, then the changed positions.
// @gow1 00129a44 @gow2 0021d394
void pose_compose_pos_scale_parent(u8* out, u8* skel, u8* ch) {
    const PoseBufs b = pose_bufs(ch, kPos | kScale);
    u8* bind_rot = rdp(ch + 0x208);
    pose_compose_joints(out, skel, ch, kPos | kScale, [&](const Joint& J) {
        if (J.scale) {
            scale_joint(J, bind_rot, b.scale);
            if (J.flags() & 0x40) inv_parent_scale(J.m, J.rec, b.scale);
        }
        if (J.pos) copy_pos(J.m, b.pos + J.off);
    });
}

#if GOWC_GAME == 1   // GOW2 has its own (below)
// Everything: rotation and scale joints as in pose_compose_rot_scale_parent, then the changed positions.
// @gow1 00128750
void pose_compose_all_parent(u8* out, u8* skel, u8* ch) {
    const PoseBufs b = pose_bufs(ch, kRot | kPos | kScale);
    const u32 table = matrix_table(ch);
    pose_compose_joints(out, skel, ch, kRot | kPos | kScale, [&](const Joint& J) {
        if (J.rot || J.scale) {
            pose_rot(J.m, b.rot + J.off, J.flags());
            scale_rows(J.m, b.scale + J.off);
            if (J.flags() & 8) parent_mul(J.m, J.rec, table);
            if (J.flags() & 0x40) inv_parent_scale(J.m, J.rec, b.scale);
        }
        if (J.pos) copy_pos(J.m, b.pos + J.off);
    });
}
#else
// GOW2's: as GOW1's 0x128750, but a joint whose scale is exactly (0, 0, 0) first gets each part raised to 1e-5
// (0x53e614), so its rows and the inverse parent scale below stay finite.
// @gow2 00219b04
void pose_compose_all_parent(u8* out, u8* skel, u8* ch) {
    const PoseBufs b = pose_bufs(ch, kRot | kPos | kScale);
    const u32 table = matrix_table(ch);
    constexpr f32 k_min_scale = 1e-5f;
    pose_compose_joints(out, skel, ch, kRot | kPos | kScale, [&](const Joint& J) {
        auto* sc = reinterpret_cast<be<f32>*>(b.scale + J.off);
        if (f32(sc[0]) == 0.0f && f32(sc[1]) == 0.0f && f32(sc[2]) == 0.0f) {
            for (int i = 0; i < 3; ++i) sc[i] = f32(sc[i]) > k_min_scale ? f32(sc[i]) : k_min_scale;
        }
        if (J.rot || J.scale) {
            pose_rot(J.m, b.rot + J.off, J.flags());
            scale_rows(J.m, b.scale + J.off);
            if (J.flags() & 8) parent_mul(J.m, J.rec, table);
            if (J.flags() & 0x40) inv_parent_scale(J.m, J.rec, b.scale);
        }
        if (J.pos) copy_pos(J.m, b.pos + J.off);
    });
}
#endif


// ---------------------------------------------------------------------------------------------------------
// the pose channel's slot 2 (moved from src/gow1/engine/world_class.cpp)

namespace {
u32 rd32p(u8* o, u32 off) { return rd32(o + off); }
}  // namespace

// Joints no clip drives this frame take the bind pose: per group of 4 joints (+0x204 groups, masks at
// +0x84 rotation, +0x104 position, +0x184 scale), a joint missing from both the rotation and scale masks
// gets the bind pose's three axis rows, one missing from the position mask its fourth row (the bind pose
// at +0x70's +0x30, the output at +0x60, 0x40 bytes a joint, +0x64 joints).
// @gow1 00125cec @gow2 00217820
void class3_pose_fill_bind(u8* ch) {
    const u32 groups = rd32p(ch, 0x204);
    u8* bind = ptr<u8>(rd32p(ch, 0x70)) + 0x30;
    u8* out = ptr<u8>(rd32p(ch, 0x60));
    const u32 joints = rd32p(ch, 0x64);
    auto copy16 = [](u8* d, const u8* s) {
        for (u32 k = 0; k < 16; k += 4) *reinterpret_cast<be<u32>*>(d + k) = *reinterpret_cast<const be<u32>*>(s + k);
    };
    for (u32 g = 0; g < groups; ++g) {
        const u16 axes = u16(~(u16(*reinterpret_cast<be<u16>*>(ch + 0x84 + g * 2)) |
                               u16(*reinterpret_cast<be<u16>*>(ch + 0x184 + g * 2))));
        const u16 pos = u16(~u16(*reinterpret_cast<be<u16>*>(ch + 0x104 + g * 2)));
        u16 left = u16(axes | pos);
        if (!left || joints <= g * 4) continue;
        const u8* src = bind + g * 0x100;
        u8* dst = out + g * 0x100;
        u32 bit = 0xf;
        for (u32 n = joints - g * 4; n; --n) {
            const u16 b = u16(bit);
            left = u16(left & ~bit);
            if (axes & b) {
                copy16(dst, src);
                copy16(dst + 0x10, src + 0x10);
                copy16(dst + 0x20, src + 0x20);
            }
            if (pos & b) copy16(dst + 0x30, src + 0x30);
            if (!left) break;
            src += 0x40;
            dst += 0x40;
            bit <<= 4;
        }
    }
}

// the pose composers (anim_compose.cpp): (output joints, skeleton, channel)
using PoseCompose = void (*)(u8*, u8*, u8*);
// @gow1 0052cf58 .. 0052d014: by the skeleton's kind, the composer for each set of changed parts
// (+0x5c: 1 rotation, 2 position, 4 scale)
static const PoseCompose k_pose_compose_0[8] = {nullptr, pose_compose_rot, pose_compose_pos, pose_compose_rot_pos, pose_compose_scale, pose_compose_rot_scale, pose_compose_pos_scale, pose_compose_all};
static const PoseCompose k_pose_compose_1[8] = {nullptr, pose_compose_rot_bind_scale, pose_compose_pos, pose_compose_rot_pos_bind_scale, pose_compose_scale, pose_compose_rot_scale, pose_compose_pos_scale, pose_compose_all};
static const PoseCompose k_pose_compose_2[8] = {nullptr, pose_compose_rot_parent, pose_compose_pos, pose_compose_rot_pos_parent, pose_compose_scale_parent, pose_compose_rot_scale_parent, pose_compose_pos_scale_parent, pose_compose_all_parent};
static const PoseCompose k_pose_compose_3[8] = {nullptr, pose_compose_rot_bind_scale_parent, pose_compose_pos, pose_compose_rot_pos_bind_scale_parent, pose_compose_scale_parent, pose_compose_rot_scale_parent, pose_compose_pos_scale_parent, pose_compose_all_parent};
static const PoseCompose k_pose_compose_4[8] = {nullptr, pose_compose_rot, pose_compose_pos, pose_compose_rot_pos, pose_compose_scale_parent, pose_compose_rot_scale_parent, pose_compose_pos_scale_parent, pose_compose_all_parent};
static const PoseCompose k_pose_compose_5[8] = {nullptr, pose_compose_rot_bind_scale, pose_compose_pos, pose_compose_rot_pos_bind_scale, pose_compose_scale_parent, pose_compose_rot_scale_parent, pose_compose_pos_scale_parent, pose_compose_all_parent};
// @gow1 0052d018 @gow2 0056c97c  by bits 0x200 / 0x400 / 0x800 of the skeleton kind word (+0x68's +0); 2 and 6 are none
static const PoseCompose* const k_pose_compose[8] = {k_pose_compose_0, k_pose_compose_4, nullptr, k_pose_compose_2,
                                                     k_pose_compose_1, k_pose_compose_5, nullptr, k_pose_compose_3};

// Pose channel slot 2: once a pose is due (+0x218) the undriven joints take the bind pose; then, when one
// evaluator plays alone (+0x7c) or +0x78 is set, the composer for the changed parts (+0x5c) builds the
// joints (+0x60) over the skeleton (+0x80).
// @gow1 00126764 @gow2 002182a0
void class3_pose_channel_changed(u8* ch) {
    const u32 parts = rd32p(ch, 0x5c);
    if (!parts) return;
    if (rd32p(ch, 0x218)) class3_pose_fill_bind(ch);
    if (!rd32p(ch, 0x7c) && !rd32p(ch, 0x78)) return;
    const u32 kind = rd32p(ptr<u8>(rd32p(ch, 0x68)), 0);
    const u32 sel = ((kind & 0x400) | (kind & 0x800) | (kind & 0x200)) >> 9;
    k_pose_compose[sel][parts](ptr<u8>(rd32p(ch, 0x60)), ptr<u8>(rd32p(ch, 0x80)), ch);
}

#if GOWC_GAME == 2
#undef pose_compose_all
#endif

}  // namespace gowc::engine
