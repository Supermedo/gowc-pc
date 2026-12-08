// SuperMedo God of War Collection PC - decompiled GOW1: the class 3 keyed evaluators for 16-bit and integer
// words. Next to A's anim_flags.cpp (the flag / float / fixed / held float versions);
// the item and range layout is described there.
//
// Three more copies of the walk 0x378530 (A's keyed_eval_advance), each with its own key writer:
//   0x377df8 (vtable 0x4d3e48 slot 2) with 0x3747cc: held 16-bit words
//   0x3776c0 (vtable 0x4d3c78 slot 2) with 0x375490: blended 32-bit integers
//   0x375890 (no caller found)          with 0x375110: blended 16-bit integers
#include "gow1/engine/object.h"

#include <bit>
#include <climits>
#include <cmath>

namespace gowc::engine {

using KeysApply = void (*)(f32, f32, const u8*, be<u32>*, const u8*, const u8*);
void keyed_eval_advance(u8* e, f32 t0, f32 t1, KeysApply apply);   // 0x378530 anim_flags.cpp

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

f32 frames(f32 period, s32 n) { return period * f32(n); }
u16 rd16(const u8* p) { return *reinterpret_cast<const be<u16>*>(p); }

// The frame k of range r at time t (clamped to the range) and the time it is evaluated at.
u32 key_frame(f32 t, f32 period, const KeyRange* r, f32* at) {
    const f32 inv = 1.0f / period;
    const u32 start = r->start;
    const u32 len = r->len;
    *at = t;
    u32 k = u32(to_s32(inv * (t + kEps))) - start;
    if (k >= len) {
        k = len - 1;
        *at = frames(period, s32(start + k));
    }
    if (s32(k) < 0) {
        k = 0;
        *at = period * f32(start);
    }
    return k;
}

const u8* key_src(const u8* item, const KeyRange* r, const u8* keys, u32 k, u32 stride) {
    return ptr<u8>(addr_of(item) + (u32(item[3]) << 16) + u32(r->data) + rd16(keys + 2) + k * stride);
}

// The blending walk shared by 0x375110 and 0x375490 (the float 0x374ad4's frame and fraction): V the key /
// output word (s16 into u16, or s32).
template <class Key, class Out>
void int_keys_apply(f32 t, f32 period, const u8* item, be<u32>* target, const u8* range, const u8* keys) {
    const auto* r = reinterpret_cast<const KeyRange*>(range);
    f32 at;
    const u32 k = key_frame(t, period, r, &at);
    const u32 len = r->len;
    const u32 stride = u32(keys[1]) * u32(sizeof(Key));
    auto* out = reinterpret_cast<be<Out>*>(target) + rd16(item);
    const u8* src = key_src(item, r, keys, k, stride);
    const u32 left = (k + 2 < len) ? 2 : len - k;
    const f32 base = frames(period, s32(k + u32(r->start)));
    const f32 scale = left > 1 ? 1.0f / (period * f32(s32(left - 1))) : 0.0f;
    f32 frac = scale * (at - base);
    if (frac < 0.0f) frac = 0.0f;
    const f32 frac_e = frac + kEps;
    const u32 groups = keys[0];
    if (left > 1 && frac - kEps > 0.0f && !(frac_e >= 1.0f)) {
        // between two keys: a + frac * (b - a), the difference taken as an integer
        for (u32 g = 0; g < groups; ++g) {
            u32 mask = rd16(keys + 4 + g * 2);
            if (mask) {
                u32 adv = 0;
                while (mask) {
                    const u32 low = mask & (0u - mask);
                    mask ^= low;
                    const s32 a = Key(*reinterpret_cast<const be<Key>*>(src + adv));
                    const s32 b = Key(*reinterpret_cast<const be<Key>*>(src + stride + adv));
                    out[std::countr_zero(low)] = Out(to_s32(std::fmaf(frac, f32(s32(u32(b) - u32(a))), f32(a))));
                    adv += sizeof(Key);
                }
                src += adv;
            }
            out += 16;
        }
        return;
    }
    if (!groups) return;
    src += stride * u32(to_s64(frac_e));
    for (u32 g = 0; g < groups; ++g) {
        u32 mask = rd16(keys + 4 + g * 2);
        while (mask) {
            const u32 low = mask & (0u - mask);
            mask ^= low;
            out[std::countr_zero(low)] = Out(*reinterpret_cast<const be<Key>*>(src));   // copied as is
            src += sizeof(Key);
        }
        out += 16;
    }
}

}  // namespace

// The held 16-bit version: the held float 0x374e08's frame choice (A's step_keys_apply) with 16-bit
// outputs; each set mask bit takes the low half of the next 32-bit key word.
// @gow1 003747cc
void step16_keys_apply(f32 t, f32 period, const u8* item, be<u32>* target, const u8* range, const u8* keys) {
    const auto* r = reinterpret_cast<const KeyRange*>(range);
    f32 at;
    const u32 k = key_frame(t, period, r, &at);
    const u32 len = r->len;
    const u32 stride = u32(keys[1]) * 4;
    auto* out = reinterpret_cast<be<u16>*>(target) + rd16(item);
    const u8* src = key_src(item, r, keys, k, stride);
    u32 left = 1;
    f32 scale = 0.0f;
    if (!(k + 1 < len)) {
        left = len - k;
        if (left > 1) scale = 1.0f / (period * f32(s32(left - 1)));
    }
    const f32 base = frames(period, s32(k + u32(r->start)));
    f32 frac = scale * (at - base);
    f32 frac_e;
    if (frac < 0.0f) {
        frac = 0.0f;
        frac_e = kEps;
    } else {
        frac_e = frac + kEps;
    }
    const bool between = left > 1 && frac - kEps > 0.0f && !(frac_e >= 1.0f);
    const u32 groups = keys[0];
    if (!groups) return;
    if (!between) src += stride * u32(to_s64(frac_e));
    for (u32 g = 0; g < groups; ++g) {
        u32 mask = rd16(keys + 4 + g * 2);
        while (mask) {
            const u32 low = mask & (0u - mask);
            mask ^= low;
            out[std::countr_zero(low)] = u16(u32(*reinterpret_cast<const be<u32>*>(src)));
            src += 4;
        }
        out += 16;
    }
}

// Blended 16-bit integers: s16 keys (stride bytes per frame x 2), u16 outputs.
// @gow1 00375110
void s16_keys_apply(f32 t, f32 period, const u8* item, be<u32>* target, const u8* range, const u8* keys) {
    int_keys_apply<s16, u16>(t, period, item, target, range, keys);
}

// Blended 32-bit integers: s32 keys, s32 outputs.
// @gow1 00375490
void s32_keys_apply(f32 t, f32 period, const u8* item, be<u32>* target, const u8* range, const u8* keys) {
    int_keys_apply<s32, s32>(t, period, item, target, range, keys);
}

// Slot 2 of the evaluators 0x4d3e48: the walk with the held 16-bit keys.
// @gow1 00377df8
void step16_eval_advance(u8* e, f32 t0, f32 t1) { keyed_eval_advance(e, t0, t1, step16_keys_apply); }

// Slot 2 of the evaluators 0x4d3c78: the walk with the blended 32-bit integer keys.
// @gow1 003776c0
void s32_eval_advance(u8* e, f32 t0, f32 t1) { keyed_eval_advance(e, t0, t1, s32_keys_apply); }

// The walk with the blended 16-bit keys (no vtable or caller found).
// @gow1 00375890
void s16_eval_advance(u8* e, f32 t0, f32 t1) { keyed_eval_advance(e, t0, t1, s16_keys_apply); }

}  // namespace gowc::engine

// not yet relinked: world_class.cpp's vtables 0x4d3e48 / 0x4d3c78 name them by address
