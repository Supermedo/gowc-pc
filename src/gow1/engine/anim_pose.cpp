// SuperMedo God of War Collection PC - decompiled GOW1: the class 3 pose (skeleton) evaluator's slot 2
// (vtable 0x4d41c0), which advances the evaluator from t0 to t1 and samples the clip's joint keys into the
// evaluator's three per-joint buffers (+0x5c rotations in 18.14 fixed point, +0x60 positions, +0x64 scales).
//
// The clip (+0x3c) has four key lists, each a 20-byte header like the flag tracks' entries (+6 item count,
// +0xc item offset from the clip): 0x60 rotations, 0x74 positions, 0x88 scales, 0x9c cubic positions (only
// sampled when the channel's +0x24 is above 3). The step (+0x70, the 0x60 header's period) is shared. Items
// are 12 bytes as in anim_flags.cpp: +0 the first output word (its high 12 bits pick the joint mask word),
// +2 flags (1: delta keys, 2: has keys, high nibble: the shift of a one-value delta set), +3 key-data high
// byte, +4 the frame range (length, first frame, tail, data offset), +0xa the key set / sub-list offset. An
// item whose length is 0 has a sub-list: +0 the number of delta ranges, +1 the number of ranges (delta ones
// first), 8-byte ranges at +2, the key set after them. Keys: +0 group count, +1 values per frame, +2 data
// offset, +4 one 16-bit mask per group of 16 words; delta key sets carry one signed shift byte per value
// after the masks.
//
// Absolute keys write the value at a time; delta keys (rotations and positions only) add the change over
// a step. Every item sampled marks its joints in the list's mask words (+0x70 / +0xf0 / +0x170).
#include "gow1/engine/object.h"

#include <bit>
#include <cmath>

extern "C" gowc::u8 g_00563758[8];   // the empty key set (no groups)

namespace gowc::engine {

void float_keys_apply(f32 t, f32 period, const u8* item, be<u32>* target, const u8* range, const u8* keys);  // 0x374ad4

namespace {

constexpr f32 kEps = 0.000244140625f;   // 1/4096

struct KeyRange {
    be<u16> len;     // 0x00
    be<u16> start;   // 0x02
    be<u16> tail;    // 0x04
    be<u16> data;    // 0x06
};

// fctiwz / fctidz: truncation toward 0, saturating (NaN gives the minimum)
s32 to_s32(f32 v) {
    if (std::isnan(v)) return INT32_MIN;
    if (v >= 2147483648.0f) return INT32_MAX;
    if (v < -2147483648.0f) return INT32_MIN;
    return s32(v);
}
s64 to_s64(f32 v) {
    if (std::isnan(v)) return INT64_MIN;
    if (v >= 9223372036854775808.0f) return INT64_MAX;
    if (v < -9223372036854775808.0f) return INT64_MIN;
    return s64(v);
}

// slw / sraw: the shift count is the low 6 bits; 32..63 shift everything out
u32 slw(u32 x, u32 n) { return (n & 0x20) ? 0 : x << (n & 0x1f); }
s32 sraw(s32 x, u32 n) { return (n & 0x20) ? (x >> 31) : (x >> (n & 0x1f)); }

u16 rd16(const u8* p) { return *reinterpret_cast<const be<u16>*>(p); }
s16 rds16(const u8* p) { return s16(rd16(p)); }
f32 rdf(const u8* p) { return *reinterpret_cast<const be<f32>*>(p); }
u32 rd32(const u8* p) { return *reinterpret_cast<const be<u32>*>(p); }
be<u32>& word(u8* p) { return *reinterpret_cast<be<u32>*>(p); }

f32 frames(f32 period, s32 n) { return period * f32(n); }
s32 range_end(const KeyRange* r) { return s32(u32(r->start) + u32(r->len) + u32(r->tail) - 1); }

// the first key value of `range` (the item's data plus the range's and the key set's offsets)
u32 key_data(const u8* item, const KeyRange* r, const u8* keys) {
    return addr_of(item) + (u32(item[3]) << 16) + u32(r->data) + rd16(keys + 2);
}

// the shift bytes of a delta key set (one per value, after the group masks)
const u8* key_shifts(const u8* keys) { return keys + 4 + ((u32(keys[0]) << 1) & 0x1fe); }

// index of a group's lowest set mask bit
u32 bit_index(u32 low) { return u32(std::countr_zero(low)); }

// Where an absolute-key sample at t falls in `r`: frame k (clamped to the range), the frames left from k
// (2 when k + 2 is still inside), and the fraction toward frame k + 1 (0 below the range). Every copy of
// this in the PS3 code differs only in signed vs unsigned int->float conversions of values below 2^17,
// which give the same floats.
struct KeyPos {
    u32 k;
    u32 left;
    f32 frac;
    f32 frac_e;   // frac + 1/4096 (1/4096 when frac was clamped)
};
KeyPos key_pos(f32 t, f32 period, const KeyRange* r) {
    const f32 inv = 1.0f / period;
    const u32 start = r->start;
    const u32 len = r->len;
    f32 at = t;
    u32 k = u32(to_s32(inv * (t + kEps))) - start;
    if (k >= len) {
        k = len - 1;
        at = period * f32(s32(start + k));
    }
    if (s32(k) < 0) {
        k = 0;
        at = period * f32(start);
    }
    KeyPos p;
    p.k = k;
    f32 scale;
    const f32 base = period * f32(s32(k + start));
    if (k + 2 < len) {
        p.left = 2;
        scale = 1.0f / (period * 1.0f);
    } else {
        p.left = len - k;
        scale = 0.0f;
        if (p.left > 1) scale = 1.0f / (period * f32(s32(p.left - 1)));
    }
    p.frac = scale * (at - base);
    if (p.frac < 0.0f) {
        p.frac = 0.0f;
        p.frac_e = kEps;
    } else {
        p.frac_e = p.frac + kEps;
    }
    return p;
}

// Between two keys? The helpers test "left > 1 && frac - eps > 0 && !(frac_e >= 1)"; the copies inlined
// into 0x12f420 test the inverse "left <= 1 || frac - eps <= 0 || frac_e >= 1", so a NaN fraction (a zero
// step) blends there and copies in the helpers.
template <bool kInline>
bool between_keys(const KeyPos& p) {
    if (kInline) return !(p.left <= 1 || p.frac - kEps <= 0.0f || p.frac_e >= 1.0f);
    return p.left > 1 && p.frac - kEps > 0.0f && !(p.frac_e >= 1.0f);
}

// The frames a delta sample from t0 to t1 covers in `r`: k0 / k1 and the times clamped below the range.
struct DeltaPos {
    s32 k0, k1;
    f32 a0, a1;
};
DeltaPos delta_pos(f32 t0, f32 t1, f32 period, f32 inv, const KeyRange* r) {
    const s32 start = s32(u32(r->start));
    const s32 len = s32(u32(r->len));
    DeltaPos d;
    d.a0 = t0;
    d.a1 = t1;
    d.k0 = s32(u32(to_s32(inv * (t0 + kEps))) - u32(start));
    d.k1 = s32(u32(to_s32(inv * (t1 + kEps))) - u32(start));
    if (d.k0 < 0) {
        d.k0 = 0;
        d.a0 = period * f32(start);
    }
    if (d.k1 < 0) {
        d.k1 = 0;
        d.a1 = period * f32(start);
    }
    if (d.k0 >= len) d.k0 = len - 1;
    if (d.k1 >= len) d.k1 = len - 1;
    return d;
}

}  // namespace

// Rotation delta keys (signed bytes): adds the change from t0 to t1 into the 18.14 rotation words. Inside one
// frame the step's share (w * frames * 16384) is added; across a frame boundary frame k0's remaining share
// and frame k1's entered share are added (frames in between are skipped). Each value is scaled by 2^-shift
// (a one-value set takes the shift from the item's flag nibble).
// @gow1 0037dd94
static void pose_rot_delta_add(f32 t0, f32 t1, f32 period, f32 w, const u8* item, be<u32>* target,
                               const u8* range, const u8* keys) {
    const auto* r = reinterpret_cast<const KeyRange*>(range);
    const f32 inv = 1.0f / period;
    const DeltaPos d = delta_pos(t0, t1, period, inv, r);
    const s32 start = s32(u32(r->start));
    const u32 stride = keys[1];
    // the PS3 keeps the one-value shift in a stack byte (later values of such a set read past it)
    u8 own[256] = {};
    own[0] = u8(s8(item[2]) >> 4);
    const u8* shifts = stride == 1 ? own : key_shifts(keys);
    be<u32>* out = target + rd16(item);
    const u32 groups = keys[0];
    const u32 data = key_data(item, r, keys);
    if (d.k1 - d.k0 == 0) {
        const s32 delta = to_s32(w * (inv * (d.a1 - d.a0)) * 16384.0f);
        const u8* src = ptr<u8>(data + stride * u32(d.k0));
        u32 n = 0;
        for (u32 g = 0; g < groups; ++g, out += 16) {
            u32 mask = rd16(keys + 4 + g * 2);
            while (mask) {
                const u32 low = mask & (0u - mask);
                mask ^= low;
                const s32 s = s8(shifts[n]);
                const s32 v = s8(src[n]);
                const u32 m = s >= 0 ? u32(sraw(delta, u32(s))) : slw(u32(delta), u32(-s));
                out[bit_index(low)] = u32(out[bit_index(low)]) + m * u32(v);
                ++n;
            }
        }
        return;
    }
    const u8* src1 = ptr<u8>(data + u32(d.k1) * stride);
    const u8* src0 = ptr<u8>(data + u32(d.k0) * stride);
    const f32 x0 = f32(s32(d.k0 + start));
    const f32 x1 = f32(s32(d.k1 + start));
    f32 wa, wb;
    if (d.k1 - d.k0 >= 0) {
        const f32 p0 = 1.0f - std::fmaf(d.a0, inv, -x0);
        const f32 p1 = std::fmaf(d.a1, inv, -x1);
        wb = w * p1;
        wa = p0 * w;
    } else {
        const f32 q = -(1.0f - std::fmaf(d.a1, inv, -x1));
        const f32 p = -std::fmaf(d.a0, inv, -x0);
        wa = w * p;
        wb = w * q;
    }
    const s32 a = to_s32(wa * 16384.0f);
    const s32 b = to_s32(wb * 16384.0f);
    if (!groups) return;
    u32 n = 0;
    for (u32 g = 0; g < groups; ++g, out += 16) {
        u32 mask = rd16(keys + 4 + g * 2);
        while (mask) {
            const u32 low = mask & (0u - mask);
            mask ^= low;
            const s32 s = s8(shifts[n]);
            const u32 v0 = u32(s32(s8(src0[n])));
            const u32 v1 = u32(s32(s8(src1[n])));
            u32 add;
            if (s >= 0) add = v0 * u32(sraw(a, u32(s))) + v1 * u32(sraw(b, u32(s)));
            else add = v0 * slw(u32(a), u32(-s)) + v1 * slw(u32(b), u32(-s));
            out[bit_index(low)] = u32(out[bit_index(low)]) + add;
            ++n;
        }
    }
}

// Rotation keys (signed 16-bit): writes the value at t as 18.14 fixed point; between two keys frame k and
// k + 1 are blended with a 14-bit weight.
// @gow1 0037e25c
template <bool kInline> static void pose_rot_keys_apply(f32 t, f32 period, const u8* item, be<u32>* target, const u8* range,
                                const u8* keys) {
    const auto* r = reinterpret_cast<const KeyRange*>(range);
    const KeyPos p = key_pos(t, period, r);
    be<u32>* out = target + rd16(item);
    const u32 stride = u32(keys[1]) * 2;
    const u32 groups = keys[0];
    if (between_keys<kInline>(p)) {
        const s32 wgt = to_s32(p.frac * 16384.0f);
        const u8* src0 = ptr<u8>(key_data(item, r, keys) + p.k * stride);
        const u8* src1 = src0 + stride;
        u32 n = 0;
        for (u32 g = 0; g < groups; ++g, out += 16) {
            u32 mask = rd16(keys + 4 + g * 2);
            while (mask) {
                const u32 low = mask & (0u - mask);
                mask ^= low;
                const s32 a = rds16(src0 + n * 2);
                const s32 b = rds16(src1 + n * 2);
                out[bit_index(low)] = (u32(a) << 14) + u32(wgt) * u32(b - a);
                ++n;
            }
        }
        return;
    }
    const u8* src = ptr<u8>(key_data(item, r, keys) + p.k * stride + stride * u32(to_s64(p.frac_e)));
    for (u32 g = 0; g < groups; ++g, out += 16) {
        u32 mask = rd16(keys + 4 + g * 2);
        while (mask) {
            const u32 low = mask & (0u - mask);
            mask ^= low;
            out[bit_index(low)] = u32(s32(rds16(src))) << 14;
            src += 2;
        }
    }
}

// Position delta keys (signed 16-bit): adds the change from t0 to t1 into the float words, like
// 0x37dd94; each value is scaled by 2^-shift as a float.
// @gow1 0037e624
static void pose_pos_delta_add(f32 t0, f32 t1, f32 period, f32 w, const u8* item, be<u32>* target,
                               const u8* range, const u8* keys) {
    const auto* r = reinterpret_cast<const KeyRange*>(range);
    const f32 inv = 1.0f / period;
    const DeltaPos d = delta_pos(t0, t1, period, inv, r);
    const s32 start = s32(u32(r->start));
    const u32 stride = keys[1];
    auto* out = reinterpret_cast<be<f32>*>(target + rd16(item));
    // per value scale (a 0x1000-byte stack table on the PS3; a one-value set fills only the first)
    f32 scale[1024] = {};
    auto shift_scale = [](s32 s) {
        return s >= 0 ? 1.0f / f32(s32(slw(1, u32(s)))) : f32(s32(slw(1, u32(-s))));
    };
    if (stride == 1) {
        scale[0] = shift_scale(s32(s8(item[2]) >> 4));
    } else {
        const u8* shifts = key_shifts(keys);
        for (u32 j = 0; j < stride; ++j) scale[j] = shift_scale(s8(shifts[j]));
    }
    const u32 groups = keys[0];
    const u32 data = key_data(item, r, keys);
    if (d.k1 - d.k0 == 0) {
        const f32 f = w * (inv * (d.a1 - d.a0));
        const u8* src = ptr<u8>(data + ((u32(d.k0) * stride) << 1));
        u32 n = 0;
        for (u32 g = 0; g < groups; ++g, out += 16) {
            u32 mask = rd16(keys + 4 + g * 2);
            while (mask) {
                const u32 low = mask & (0u - mask);
                mask ^= low;
                const f32 v = f32(rds16(src + n * 2));
                be<f32>& o = out[bit_index(low)];
                o = std::fmaf(f * v, scale[n], f32(o));
                ++n;
            }
        }
        return;
    }
    const u8* src1 = ptr<u8>(data + ((u32(d.k1) * stride) << 1));
    const u8* src0 = ptr<u8>(data + ((u32(d.k0) * stride) << 1));
    const f32 x0 = f32(s32(d.k0 + start));
    const f32 x1 = f32(s32(d.k1 + start));
    f32 wa, wb;
    if (d.k1 - d.k0 >= 0) {
        const f32 p0 = 1.0f - std::fmaf(d.a0, inv, -x0);
        const f32 p1 = std::fmaf(d.a1, inv, -x1);
        wb = w * p1;
        wa = p0 * w;
    } else {
        const f32 nw = -w;
        const f32 q = 1.0f - std::fmaf(d.a1, inv, -x1);
        const f32 p = std::fmaf(d.a0, inv, -x0);
        wb = nw * q;
        wa = nw * p;
    }
    u32 n = 0;
    for (u32 g = 0; g < groups; ++g, out += 16) {
        u32 mask = rd16(keys + 4 + g * 2);
        while (mask) {
            const u32 low = mask & (0u - mask);
            mask ^= low;
            const f32 a = f32(rds16(src0 + n * 2));
            const f32 b = f32(rds16(src1 + n * 2));
            be<f32>& o = out[bit_index(low)];
            const f32 o1 = std::fmaf(wa * a, scale[n], f32(o));
            o = std::fmaf(scale[n], wb * b, o1);
            ++n;
        }
    }
}

// the scale keys' unit (0x4ff31c, 0.000383495 = pi / 8192)
constexpr f32 kScaleKeyUnit = std::bit_cast<f32>(0x39c90fd8u);

// Scale keys (signed 16-bit): writes the value at t times kScaleKeyUnit as a float, blending linearly
// between keys.
// @gow1 0037eb5c
static void pose_scale_keys_apply(f32 t, f32 period, const u8* item, be<u32>* target, const u8* range,
                                  const u8* keys) {
    const auto* r = reinterpret_cast<const KeyRange*>(range);
    const KeyPos p = key_pos(t, period, r);
    auto* out = reinterpret_cast<be<f32>*>(target + rd16(item));
    const u32 stride = u32(keys[1]) * 2;
    const u32 groups = keys[0];
    const u8* src = ptr<u8>(key_data(item, r, keys) + p.k * stride);
    if (between_keys<false>(p)) {
        for (u32 g = 0; g < groups; ++g, out += 16) {
            u32 mask = rd16(keys + 4 + g * 2);
            while (mask) {
                const u32 low = mask & (0u - mask);
                mask ^= low;
                const f32 b = f32(rds16(src + stride));
                const f32 a = f32(rds16(src));
                out[bit_index(low)] = std::fmaf(p.frac, b - a, a) * kScaleKeyUnit;
                src += 2;
            }
        }
        return;
    }
    if (!groups) return;
    src += stride * u32(to_s64(p.frac_e));
    for (u32 g = 0; g < groups; ++g, out += 16) {
        u32 mask = rd16(keys + 4 + g * 2);
        while (mask) {
            const u32 low = mask & (0u - mask);
            mask ^= low;
            out[bit_index(low)] = f32(rds16(src)) * kScaleKeyUnit;
            src += 2;
        }
    }
}

// Cubic position keys (floats): between two keys a Bezier through frame k and k + 1 whose inner control
// points come from the neighbouring frames (k - 1 and k + 2, clamped to the range) at a fifth of the
// difference; at a key the key's values are copied.
// @gow1 0037eee4
template <bool kInline> static void pose_cubic_keys_apply(f32 t, f32 period, const u8* item, be<u32>* target, const u8* range,
                                  const u8* keys) {
    const auto* r = reinterpret_cast<const KeyRange*>(range);
    const KeyPos p = key_pos(t, period, r);
    const s32 len = s32(u32(r->len));
    be<u32>* out = target + rd16(item);
    const u32 stride = u32(keys[1]) * 4;
    const u32 groups = keys[0];
    u32 src = key_data(item, r, keys) + p.k * stride;
    if (between_keys<kInline>(p)) {
        if (!groups) return;
        const s32 k = s32(p.k);
        const s32 km1 = (k - 1) & ~((k - 1) >> 31);   // max(k - 1, 0)
        const s32 kp1 = (k + 1 <= len - 1) ? k + 1 : len - 1;
        const s32 kp2 = (k + 2 <= len - 1) ? k + 2 : len - 1;
        const u32 off0 = u32(km1 - k) * stride;
        const u32 off2 = u32(kp1 - k) * stride;
        const u32 off3 = u32(kp2 - k) * stride;
        const f32 u = p.frac;
        const f32 v = 1.0f - u;
        const f32 vv = v * v;
        const f32 uu = u * u;
        const f32 b3 = u * uu;
        const f32 b2 = (v * 3.0f) * uu;
        const f32 b0 = vv * v;
        const f32 b1 = u * (vv * 3.0f);
        for (u32 g = 0; g < groups; ++g, out += 16) {
            u32 mask = rd16(keys + 4 + g * 2);
            if (!mask) continue;
            u32 n = 0;
            while (mask) {
                const u32 low = mask & (0u - mask);
                mask ^= low;
                const f32 p0 = rdf(ptr<u8>(src + off0 + n));
                const f32 p1 = rdf(ptr<u8>(src + n));
                const f32 p2 = rdf(ptr<u8>(src + off2 + n));
                const f32 p3 = rdf(ptr<u8>(src + off3 + n));
                const f32 c1 = std::fmaf(p2 - p0, 0.2f, p1);
                const f32 c2 = std::fmaf(p3 - p1, -0.2f, p2);
                f32 x = b1 * c1;
                x = std::fmaf(b0, p1, x);
                x = std::fmaf(c2, b2, x);
                reinterpret_cast<be<f32>*>(out)[bit_index(low)] = std::fmaf(p2, b3, x);
                n += 4;
            }
            src += n;
        }
        return;
    }
    if (!groups) return;
    src += stride * u32(to_s64(p.frac_e));
    for (u32 g = 0; g < groups; ++g, out += 16) {
        u32 mask = rd16(keys + 4 + g * 2);
        while (mask) {
            const u32 low = mask & (0u - mask);
            mask ^= low;
            out[bit_index(low)] = u32(*ptr<be<u32>>(src));   // a float copied as is
            src += 4;
        }
    }
}

namespace {

using KeysApply = void (*)(f32 t, f32 period, const u8* item, be<u32>* target, const u8* range, const u8* keys);
using DeltaApply = void (*)(f32 t0, f32 t1, f32 period, f32 w, const u8* item, be<u32>* target,
                            const u8* range, const u8* keys);

// One of the clip's four key lists.
struct PoseList {
    u32 header;          // clip offset of the list header (+6 item count, +0xc item offset)
    u32 target;          // evaluator field holding the output buffer
    u32 mask;            // evaluator offset of the list's joint mask words
    KeysApply step;      // absolute keys on the whole-frame steps
    KeysApply last;      // absolute keys on the last step (an inlined copy in the PS3 code for two lists)
    DeltaApply delta;    // delta keys (flag 1 / a sub-list's first ranges), or none
    f32 weight;          // the delta weight
    bool step_if_less;   // the step sign is tested as t0 < t1 (else as t0 >= t1; differs only for NaN)
};

const u8* item_sub(const u8* item) { return ptr<u8>(addr_of(item) + (u32(item[3]) << 16) + rd16(item + 0xa)); }

// An item's keys: its own (flag 2) or the empty set.
const u8* item_keys(const u8* item) {
    if (!(item[2] & 2)) return g_00563758;
    if (rd16(item + 4) != 0) return item_sub(item);
    const u8* sub = item_sub(item);
    return sub + 2 + u32(sub[1]) * 8;
}

// Does a step prev -> cur enter range `r`? (the absolute-key test; the delta test differs going forward)
bool step_hits(const KeyRange* r, f32 prev, f32 cur, f32 period, bool forward, bool delta) {
    if (forward) {
        if (prev + kEps >= frames(period, range_end(r))) return false;
        if (delta) return !(cur - kEps <= frames(period, s32(u32(r->start))));
        return cur + kEps >= frames(period, s32(u32(r->start)));
    }
    if (prev - kEps <= frames(period, s32(u32(r->start)))) return false;
    return cur - kEps <= frames(period, range_end(r));
}

// One step prev -> cur of an item. A plain item is applied at cur (or as a delta over the step) unless its
// range is the -1/-1 empty one; a sub-list item applies each range the step enters, its delta ranges first.
// The direction is tested as !(prev >= cur) for each loop's first range and prev < cur after (the same
// except for a NaN time, which only happens while the step loop never ends).
void pose_item_step(const PoseList& L, const u8* item, f32 prev, f32 cur, f32 period, be<u32>* target,
                    KeysApply apply) {
    const u8* keys = item_keys(item);
    const auto* r = reinterpret_cast<const KeyRange*>(item + 4);
    if (u16(r->len) != 0) {
        if (u16(r->len) == 0xffff && u16(r->start) == 0xffff) return;
        if (L.delta && (item[2] & 1)) L.delta(prev, cur, period, L.weight, item, target, item + 4, keys);
        else apply(cur, period, item, target, item + 4, keys);
        return;
    }
    const u8* sub = item_sub(item);
    u32 j = 0;
    if (L.delta) {
        const u32 nd = sub[0];
        for (; j != nd; ++j) {
            const u8* rr = sub + 2 + j * 8;
            const bool forward = j == 0 ? !(prev >= cur) : prev < cur;
            if (step_hits(reinterpret_cast<const KeyRange*>(rr), prev, cur, period, forward, true))
                L.delta(prev, cur, period, L.weight, item, target, rr, keys);
        }
    }
    const u32 n = sub[1];
    for (const u32 first = j; j < n; ++j) {
        const u8* rr = sub + 2 + j * 8;
        const bool forward = j == first ? !(prev >= cur) : prev < cur;
        if (step_hits(reinterpret_cast<const KeyRange*>(rr), prev, cur, period, forward, false))
            apply(cur, period, item, target, rr, keys);
    }
}

// Walks items [first, count) of one key list (`items`, 12 bytes each): each item whose frame range the step
// t0 -> t1 touches is stepped through in whole frames, then to t1, and its words are marked in `masks`.
void key_items_advance(const u8* items, u32 first, u32 count, f32 t0, f32 t1, f32 period, be<u32>* target,
                       be<u16>* masks, const PoseList& L) {
    for (u32 i = first; i < count; ++i) {
        const u8* item = items + i * 12;
        const auto* r = reinterpret_cast<const KeyRange*>(item + 4);
        if (!(t0 >= t1)) {
            if (t0 + kEps >= frames(period, range_end(r))) continue;
            if (!(t1 + kEps >= frames(period, s32(u32(r->start))))) continue;
        } else {
            if (t0 - kEps <= frames(period, s32(u32(r->start)))) continue;
            if (!(t1 - kEps <= frames(period, range_end(r)))) continue;
        }
        f32 prev = t0;
        const f32 step = L.step_if_less ? (t0 < t1 ? period : -period) : (t0 >= t1 ? -period : period);
        f32 cur = t0;
        while (!(period >= std::fabs(t1 - cur))) {
            cur = cur + step;
            pose_item_step(L, item, prev, cur, period, target, L.step);
            prev = cur;
        }
        pose_item_step(L, item, prev, t1, period, target, L.last);

        const u32 word0 = rd16(item);
        const u32 at = word0 >> 4;
        if (item[2] & 2) {
            const u8* keys = item_keys(item);
            for (u32 g = 0; g < keys[0]; ++g) masks[at + g] |= rd16(keys + 4 + g * 2);
        } else {
            masks[at] |= u16(1u << (word0 & 0xf));
        }
    }
}

// One of the pose clip's lists.
void pose_list_advance(u8* e, const u8* clip, f32 t0, f32 t1, f32 period, const PoseList& L) {
    const u32 count = rd16(clip + L.header + 6);
    be<u32>* target = *reinterpret_cast<bep<be<u32>>*>(e + L.target);
    key_items_advance(clip + rd32(clip + L.header + 0xc), 0, count, t0, t1, period, target,
                      reinterpret_cast<be<u16>*>(e + L.mask), L);
}

const PoseList k_rot = {0x60, 0x5c, 0x70, pose_rot_keys_apply<false>, pose_rot_keys_apply<true>,
                        pose_rot_delta_add, 1.0f, false};
const PoseList k_scale = {0x88, 0x64, 0x170, pose_scale_keys_apply, pose_scale_keys_apply, nullptr, 0.0f, false};
const PoseList k_pos = {0x74, 0x60, 0xf0, float_keys_apply, float_keys_apply, pose_pos_delta_add, 0.00390625f,
                        false};
// the morph lists: signed 16-bit absolute keys and signed byte delta keys, like the rotations (every helper
// inlined into 0x1379a0)
const PoseList k_morph = {0, 0, 0, pose_rot_keys_apply<true>, pose_rot_keys_apply<true>, pose_rot_delta_add, 1.0f,
                          false};
const PoseList k_cubic = {0x9c, 0x60, 0xf0, pose_cubic_keys_apply<false>, pose_cubic_keys_apply<true>, nullptr,
                          0.0f, true};

}  // namespace

// Slot 2: advances the pose evaluator from t0 to t1 (t0 is pulled back to the clip's end when both lie
// past it). A fresh evaluator at full weight (+0x1c * +0x20 * +0x28 == 1) first tells the channel
// (+0x218 = 1) and clears +0x1f4. Each key list that has items is walked and sets the channel's flags
// (+0x5c: the clip's format bits & 5 for rotations and scales, 2 for positions).
// @gow1 0012f420
void pose_eval_advance(u8* e, f32 t0, f32 t1) {
    if (rd32(e + 0x1f4) != 0) {
        const f32 w = rdf(e + 0x1c) * rdf(e + 0x20) * rdf(e + 0x28);
        if (w == 1.0f) {
            word(*reinterpret_cast<bep<u8>*>(e + 0x50) + 0x218) = 1;
            word(e + 0x1f4) = 0;
        }
    }
    const u8* clip = *reinterpret_cast<bep<u8>*>(e + 0x3c);
    const u32 format = (rd32(clip) >> 12) & 0xf;
    const f32 length = rdf(clip + 0x1c);
    const f32 period = rdf(clip + 0x70);
    if (!(length >= t0) && length < t1) t0 = length;
    auto channel = [e]() -> u8* { return *reinterpret_cast<bep<u8>*>(e + 0x50); };

    if (rd16(clip + 0x66)) {
        pose_list_advance(e, clip, t0, t1, period, k_rot);
        word(channel() + 0x5c) |= format & 5;
    }
    if (rd16(clip + 0x8e)) {
        pose_list_advance(e, clip, t0, t1, period, k_scale);
        word(channel() + 0x5c) |= format & 5;
    }
    if (rd16(clip + 0x7a)) {
        pose_list_advance(e, clip, t0, t1, period, k_pos);
        word(channel() + 0x5c) |= 2;
    }
    if (rd32(channel() + 0x24) > 3 && rd16(clip + 0xa2)) {
        pose_list_advance(e, clip, t0, t1, period, k_cubic);
        word(channel() + 0x5c) |= 2;
    }
}

// The vertex morph evaluator's slot 2 (vtable 0x4d4490, channel type 12): advances from t0 to t1 through
// the clip's morph lists. The evaluator walks +0x68 lists from the clip's list header +0x64 (the headers
// follow the pose ones at clip +0x60, 20 bytes each), from item +0x6c on, adding into the list's 18.14
// words (+0x5c[i]) and marking them in the list's 0x3e mask halfwords (+0x74 block).
// @gow1 001379a0
void morph_eval_advance(u8* e, f32 t0, f32 t1) {
    const u8* clip = *reinterpret_cast<bep<u8>*>(e + 0x3c);
    const u32 lists = rd32(e + 0x68);
    const f32 period = rdf(clip + 0x70);
    be<u16>* masks = *reinterpret_cast<bep<be<u16>>*>(e + 0x74);
    for (u32 i = 0; i < lists; ++i) {
        const u8* header = clip + 0x60 + (i + rd32(e + 0x64)) * 0x14;
        be<u32>* target = ptr<be<u32>>(rd32(ptr<u8>(rd32(e + 0x5c)) + i * 4));
        key_items_advance(clip + rd32(header + 0xc), rd32(e + 0x6c), rd16(header + 6), t0, t1, period, target,
                          masks + i * 0x3e, k_morph);
    }
}

}  // namespace gowc::engine
