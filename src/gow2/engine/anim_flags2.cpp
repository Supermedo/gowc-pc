// SuperMedo God of War Collection PC - decompiled GOW2: the keyed evaluators' advance (slot 2) and the flag (byte)
// keys (GOW1 src/gow1/engine/anim_flags.cpp keyed_eval_advance 0x378530 / flag_keys_apply). GOW2's data differs:
// an evaluator entry is 0x10 bytes (its item count at +2, its period at +0xc, its item list at +8; GOW1 0x14 with
// +6 / +0x10 / +0xc), and a range's tail word keeps 14 bits of length; its top two bits are bits 16-17 of the
// range's data offset.
#include <bit>
#include <cmath>

#include "gowc/types.h"

extern "C" gowc::u8 g_006b9acc[8];   // the empty key set (no groups; GOW1 0x563758)

namespace gowc::engine {

namespace {

constexpr f32 kEps = 0.000244140625f;   // 1/4096

struct FlagRange2 {
    be<u16> len;     // 0x00
    be<u16> start;   // 0x02
    be<u16> tail;    // 0x04 bits 0-13 more frames; 14-15 the data offset's bits 16-17
    be<u16> data;    // 0x06
};

u16 rd16(const u8* p) { return *reinterpret_cast<const be<u16>*>(p); }
f32 frames(f32 period, s32 n) { return period * f32(n); }
s32 range_end(const FlagRange2* r) { return s32(u32(r->start) + u32(r->len) + (u32(r->tail) & 0x3fff) - 1); }
u32 range_data(const FlagRange2* r) { return ((u32(r->tail) & 0xc000) << 2) | u32(r->data); }
s32 to_s32(f32 v) {
    if (std::isnan(v)) return INT32_MIN;
    if (v >= 2147483648.0f) return INT32_MAX;
    if (v <= -2147483648.0f) return INT32_MIN;
    return s32(v);
}
s64 to_s64(f32 v) {
    if (std::isnan(v)) return INT64_MIN;
    return s64(v);
}

using KeysApply2 = void (*)(f32, f32, const u8*, be<u32>*, const u8*, const u8*);

// an item's keys: its own (flag 2) or the empty set; a zero-length item's sub-list
const u8* item_sub(const u8* item) {
    return item + (u32(item[3]) << 16) + range_data(reinterpret_cast<const FlagRange2*>(item + 4));
}
const u8* item_keys(const u8* item, const u8* own) { return (item[2] & 2) ? own : g_006b9acc; }

void item_step(const u8* item, f32 prev, f32 cur, f32 period, be<u32>* target, KeysApply2 apply) {
    const auto* r = reinterpret_cast<const FlagRange2*>(item + 4);
    if (u16(r->len) != 0) {
        const u8* keys = item_keys(item, item_sub(item));
        if (u16(r->len) != 0xffff || u16(r->start) != 0xffff) apply(cur, period, item, target, item + 4, keys);
        return;
    }
    const u8* sub = item_sub(item);
    const u8* keys = item_keys(item, sub + 2 + u32(sub[1]) * 8);
    const u32 n = sub[1];
    if (!n) return;
    const bool forward = prev < cur;
    for (u32 j = 0; j < n; ++j) {
        const u8* rr = sub + 2 + j * 8;
        const auto* sr = reinterpret_cast<const FlagRange2*>(rr);
        bool hit;
        if (forward) {
            if (!(prev + kEps < frames(period, range_end(sr)))) continue;
            hit = cur + kEps >= frames(period, s32(u32(sr->start)));
        } else {
            if (prev - kEps <= frames(period, s32(u32(sr->start)))) continue;
            hit = cur - kEps <= frames(period, range_end(sr));
        }
        if (hit) apply(cur, period, item, target, rr, keys);
    }
}

// GOW1 keyed_eval_advance 0x378530 over GOW2's entries (each GOW2 kind has its own copy, with its own keys)
void keyed_eval_advance2(u8* e, f32 t0, f32 t1, KeysApply2 apply) {
    u8* data = *reinterpret_cast<bep<u8>*>(e + 0x3c);
    const u32 first = *reinterpret_cast<be<u32>*>(e + 0x64);
    const s32 count = *reinterpret_cast<be<s32>*>(e + 0x68);
    const u32 from = *reinterpret_cast<be<u32>*>(e + 0x6c);
    const u32 at = first * 16 + 0x60;
    const f32 period = *reinterpret_cast<be<f32>*>(data + at + 0xc);
    if (count == 0) return;
    const u8* entry = data + at;
    for (s32 i = 0; i != count; ++i, entry += 16) {
        const u32 items = rd16(entry + 2);
        if (from >= items) continue;
        const u8* list = data + u32(*reinterpret_cast<const be<u32>*>(entry + 8));
        for (u32 n = from; n < items; ++n) {
            const u8* item = list + n * 12;
            const auto* r = reinterpret_cast<const FlagRange2*>(item + 4);
            bool hit;
            if (t0 < t1) {
                if (!(t0 + kEps < frames(period, range_end(r)))) continue;
                hit = t1 + kEps >= frames(period, s32(u32(r->start)));
            } else {
                if (t0 - kEps <= frames(period, s32(u32(r->start)))) continue;
                hit = t1 - kEps <= frames(period, range_end(r));
            }
            if (!hit) continue;
            auto* target = (*reinterpret_cast<bep<bep<be<u32>>>*>(e + 0x5c)).get()[i].get();
            f32 prev = t0;
            if (period < std::fabs(t1 - t0)) {
                const f32 step = (t0 < t1) ? period : -period;
                f32 cur = t0;
                while (period < std::fabs(t1 - cur)) {
                    cur = cur + step;
                    item_step(item, prev, cur, period, target, apply);
                    prev = cur;
                }
            }
            item_step(item, prev, t1, period, target, apply);
        }
    }
}

}  // namespace

// @gow2 00407084  GOW1 flag_keys_apply: the byte keys at time t (no blending: between two keys nothing is written)
void flag_keys_apply2(f32 t, f32 period, const u8* item, be<u32>* target, const u8* range, const u8* keys) {
    const auto* r = reinterpret_cast<const FlagRange2*>(range);
    const f32 inv = 1.0f / period;
    const u32 start = r->start;
    const u32 len = r->len;
    f32 at = t;
    u32 k = u32(to_s32(inv * (t + kEps))) - start;
    if (k >= len) {
        k = len - 1;
        at = frames(period, s32(start + k));
    }
    if (s32(k) < 0) {
        k = 0;
        at = period * f32(start);
    }
    be<u32>* out = target + rd16(item);
    const f32 base = frames(period, s32(k + start));
    u32 left = 0;
    f32 scale = 0.0f;
    if (k >= len) {
        left = len - k;
        if (left > 1) scale = 1.0f / frames(period, s32(left - 1));
    }
    f32 frac = (at - base) * scale;
    if (frac < 0.0f) frac = 0.0f;
    const f32 frac_e = frac + kEps;
    if (left > 1 && frac - kEps > 0.0f && frac_e < 1.0f) return;   // (the PS3 code walks the masks, storing nothing)
    const u32 groups = keys[0];
    if (!groups) return;
    const u32 stride = keys[1];
    const u32 sub = u32(to_s64(frac_e));
    const u8* src = ptr<u8>(addr_of(item) + (u32(item[3]) << 16) + range_data(r) + rd16(keys + 2) + k * stride +
                            stride * sub);
    for (u32 g = 0; g < groups; ++g) {
        u32 mask = rd16(keys + 4 + g * 2);
        while (mask) {
            const u32 low = mask & (0u - mask);
            mask ^= low;
            out[std::countr_zero(low)] = *src++;
        }
        out += 16;
    }
}

// @gow2 00407fa0  slot 2 of the flag evaluators (0x514910 / 0x514938): the keyed walk with the byte keys
void flag_eval_advance2(u8* e, f32 t0, f32 t1) { keyed_eval_advance2(e, t0, t1, flag_keys_apply2); }

// @gow2 00405fb0  GOW1 float_keys_apply 0x374ad4 over GOW2's ranges (the data offset's top bits in the tail word): the
// float keys at time t; between two keys of a range with at least two frames the values are blended (frame k to k + 1
// by the fraction), at a key (or a one-frame range) the key's values copied
void float_keys_apply2(f32 t, f32 period, const u8* item, be<u32>* target, const u8* range, const u8* keys) {
    const auto* r = reinterpret_cast<const FlagRange2*>(range);
    const f32 inv = 1.0f / period;
    const u32 start = r->start;
    const u32 len = r->len;
    f32 at = t;
    u32 k = u32(to_s32(inv * (t + kEps))) - start;
    if (k >= len) {
        k = len - 1;
        at = frames(period, s32(start + k));
    }
    if (s32(k) < 0) {
        k = 0;
        at = period * f32(start);
    }
    const u32 stride = u32(keys[1]) * 4;
    auto* out = reinterpret_cast<be<f32>*>(target + rd16(item));
    const u8* src = ptr<u8>(addr_of(item) + (u32(item[3]) << 16) + range_data(r) + rd16(keys + 2) + k * stride);
    const u32 left = (k + 2 < len) ? 2 : len - k;
    const f32 base = frames(period, s32(k + start));
    const f32 scale = left > 1 ? 1.0f / (period * f32(s32(left - 1))) : 0.0f;
    f32 frac = scale * (at - base);
    f32 frac_e;
    if (frac < 0.0f) {
        frac = 0.0f;
        frac_e = kEps;
    } else {
        frac_e = frac + kEps;
    }
    const u32 groups = keys[0];
    if (left > 1 && frac - kEps > 0.0f && !(frac_e >= 1.0f)) {
        // between two keys: blend frame k and k + 1
        for (u32 g = 0; g < groups; ++g) {
            u32 mask = rd16(keys + 4 + g * 2);
            if (mask) {
                u32 adv = 0;
                while (mask) {
                    const u32 low = mask & (0u - mask);
                    mask ^= low;
                    const f32 a = *reinterpret_cast<const be<f32>*>(src + adv);
                    const f32 b = *reinterpret_cast<const be<f32>*>(src + stride + adv);
                    out[std::countr_zero(low)] = std::fmaf(frac, b - a, a);
                    adv += 4;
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
            out[std::countr_zero(low)] = f32(*reinterpret_cast<const be<f32>*>(src));
            src += 4;
        }
        out += 16;
    }
}

// @gow2 0040b364  slot 2 of the float evaluators (0x514828 / 0x514850; kinds 3, 6, 10, 13): the keyed walk with the
// float keys (GOW1 float_eval_advance)
void float_eval_advance2(u8* e, f32 t0, f32 t1) { keyed_eval_advance2(e, t0, t1, float_keys_apply2); }

// @gow2 00406300  GOW1 step_keys_apply 0x374e08 over GOW2's ranges: the held float keys (kind 11 channels): nothing is
// blended; between two keys frame k's values are copied, otherwise those of frame k + (the fraction + 1/4096,
// truncated). A range only counts as having a following key when k + 2 frames remain
void step_keys_apply2(f32 t, f32 period, const u8* item, be<u32>* target, const u8* range, const u8* keys) {
    const auto* r = reinterpret_cast<const FlagRange2*>(range);
    const f32 inv = 1.0f / period;
    const u32 start = r->start;
    const u32 len = r->len;
    f32 at = t;
    u32 k = u32(to_s32(inv * (t + kEps))) - start;
    if (k >= len) {
        k = len - 1;
        at = frames(period, s32(start + k));
    }
    if (s32(k) < 0) {
        k = 0;
        at = period * f32(start);
    }
    const u32 stride = u32(keys[1]) * 4;
    be<u32>* out = target + rd16(item);
    const u8* src = ptr<u8>(addr_of(item) + (u32(item[3]) << 16) + range_data(r) + rd16(keys + 2) + k * stride);
    u32 left = 1;
    f32 scale = 0.0f;
    if (!(k + 1 < len)) {
        left = len - k;
        if (left > 1) scale = 1.0f / (period * f32(s32(left - 1)));
    }
    const f32 base = frames(period, s32(k + start));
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
            out[std::countr_zero(low)] = *reinterpret_cast<const be<u32>*>(src);   // a float copied as is
            src += 4;
        }
        out += 16;
    }
}

// @gow2 0040abc0  slot 2 of the held float evaluators (0x514cf0 / 0x514d18; GOW1 step_eval_advance): the keyed walk
// with the held keys
void step_eval_advance2(u8* e, f32 t0, f32 t1) { keyed_eval_advance2(e, t0, t1, step_keys_apply2); }

// @gow2 00406d20  GOW1 fixed_keys_apply 0x3741c0 over GOW2's ranges: float_keys_apply2's keys stored as 20.12 fixed
// point (times 4096, truncated)
void fixed_keys_apply2(f32 t, f32 period, const u8* item, be<u32>* target, const u8* range, const u8* keys) {
    constexpr f32 kOne = 4096.0f;
    const auto* r = reinterpret_cast<const FlagRange2*>(range);
    const f32 inv = 1.0f / period;
    const u32 start = r->start;
    const u32 len = r->len;
    f32 at = t;
    u32 k = u32(to_s32(inv * (t + kEps))) - start;
    if (k >= len) {
        k = len - 1;
        at = frames(period, s32(start + k));
    }
    if (s32(k) < 0) {
        k = 0;
        at = period * f32(start);
    }
    const u32 stride = u32(keys[1]) * 4;
    auto* out = reinterpret_cast<be<s32>*>(target + rd16(item));
    const u8* src = ptr<u8>(addr_of(item) + (u32(item[3]) << 16) + range_data(r) + rd16(keys + 2) + k * stride);
    const u32 left = (k + 2 < len) ? 2 : len - k;
    const f32 base = frames(period, s32(k + start));
    const f32 scale = left > 1 ? 1.0f / (period * f32(s32(left - 1))) : 0.0f;
    f32 frac = scale * (at - base);
    f32 frac_e;
    if (frac < 0.0f) {
        frac = 0.0f;
        frac_e = kEps;
    } else {
        frac_e = frac + kEps;
    }
    const u32 groups = keys[0];
    if (left > 1 && frac - kEps > 0.0f && !(frac_e >= 1.0f)) {
        // between two keys: blend frame k and k + 1
        for (u32 g = 0; g < groups; ++g) {
            u32 mask = rd16(keys + 4 + g * 2);
            if (mask) {
                u32 adv = 0;
                while (mask) {
                    const u32 low = mask & (0u - mask);
                    mask ^= low;
                    const f32 a = *reinterpret_cast<const be<f32>*>(src + adv);
                    const f32 b = *reinterpret_cast<const be<f32>*>(src + stride + adv);
                    out[std::countr_zero(low)] = to_s32(std::fmaf(frac, b - a, a) * kOne);
                    adv += 4;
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
            out[std::countr_zero(low)] = to_s32(f32(*reinterpret_cast<const be<f32>*>(src)) * kOne);
            src += 4;
        }
        out += 16;
    }
}

// @gow2 0040a41c  slot 2 of the fixed-point evaluators (0x514ae0 / 0x514b08; GOW1 fixed_eval_advance 0x3799f8): the
// keyed walk with the fixed-point keys. (GOW2's copy picks the direction by !(t1 <= t0): it differs from t0 < t1 only
// for a NaN time; the walk is keyed_eval_advance2's.)
void fixed_eval_advance2(u8* e, f32 t0, f32 t1) { keyed_eval_advance2(e, t0, t1, fixed_keys_apply2); }

// ---------------------------------------------------------------------------------------------------------
// The 16-bit / integer keys (GOW1 src/gow1/engine/anim_b.cpp) over GOW2's ranges: the same code
// as GOW1's with the data offset's top bits from the tail word (range_data); each has its own copy of the walk.

namespace {

// the frame k of range r at time t (clamped to the range) and the time it is evaluated at
u32 key_frame2(f32 t, f32 period, const FlagRange2* r, f32* at) {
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
const u8* key_src2(const u8* item, const FlagRange2* r, const u8* keys, u32 k, u32 stride) {
    return ptr<u8>(addr_of(item) + (u32(item[3]) << 16) + range_data(r) + rd16(keys + 2) + k * stride);
}

// GOW1 int_keys_apply: blended integer keys (Key into Out: s16 into u16, or s32), the float version's frame and
// fraction; between two keys a + frac * (b - a), the difference taken as an integer
template <class Key, class Out>
void int_keys_apply2(f32 t, f32 period, const u8* item, be<u32>* target, const u8* range, const u8* keys) {
    const auto* r = reinterpret_cast<const FlagRange2*>(range);
    f32 at;
    const u32 k = key_frame2(t, period, r, &at);
    const u32 len = r->len;
    const u32 stride = u32(keys[1]) * u32(sizeof(Key));
    auto* out = reinterpret_cast<be<Out>*>(target) + rd16(item);
    const u8* src = key_src2(item, r, keys, k, stride);
    const u32 left = (k + 2 < len) ? 2 : len - k;
    const f32 base = frames(period, s32(k + u32(r->start)));
    const f32 scale = left > 1 ? 1.0f / (period * f32(s32(left - 1))) : 0.0f;
    f32 frac = scale * (at - base);
    if (frac < 0.0f) frac = 0.0f;
    const f32 frac_e = frac + kEps;
    const u32 groups = keys[0];
    if (left > 1 && frac - kEps > 0.0f && !(frac_e >= 1.0f)) {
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

// @gow2 00407354  GOW1 step16_keys_apply 0x3747cc over GOW2's ranges: the held 16-bit keys (step_keys_apply2's frame
// choice); each set mask bit takes the low half of the next 32-bit key word
void step16_keys_apply2(f32 t, f32 period, const u8* item, be<u32>* target, const u8* range, const u8* keys) {
    const auto* r = reinterpret_cast<const FlagRange2*>(range);
    f32 at;
    const u32 k = key_frame2(t, period, r, &at);
    const u32 len = r->len;
    const u32 stride = u32(keys[1]) * 4;
    auto* out = reinterpret_cast<be<u16>*>(target) + rd16(item);
    const u8* src = key_src2(item, r, keys, k, stride);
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

// @gow2 00406624  GOW1 s16_keys_apply 0x375110 over GOW2's ranges: blended 16-bit integers (s16 keys, u16 outputs)
void s16_keys_apply2(f32 t, f32 period, const u8* item, be<u32>* target, const u8* range, const u8* keys) {
    int_keys_apply2<s16, u16>(t, period, item, target, range, keys);
}

// @gow2 004069a8  GOW1 s32_keys_apply 0x375490 over GOW2's ranges: blended 32-bit integers
void s32_keys_apply2(f32 t, f32 period, const u8* item, be<u32>* target, const u8* range, const u8* keys) {
    int_keys_apply2<s32, s32>(t, period, item, target, range, keys);
}

// @gow2 00408744  slot 2 of the evaluators 0x514dd8 / 0x514e00: the keyed walk (a copy of 0x407fa0) with the blended
// 16-bit keys
void s16_eval_advance2(u8* e, f32 t0, f32 t1) { keyed_eval_advance2(e, t0, t1, s16_keys_apply2); }

// @gow2 00408ee8  slot 2 of the evaluators 0x5149f8 / 0x514a20: the keyed walk with the blended 32-bit keys
void s32_eval_advance2(u8* e, f32 t0, f32 t1) { keyed_eval_advance2(e, t0, t1, s32_keys_apply2); }

// @gow2 0040bb08  slot 2 of the evaluators 0x514bc8 / 0x514bf0: the keyed walk with the held 16-bit keys
void step16_eval_advance2(u8* e, f32 t0, f32 t1) { keyed_eval_advance2(e, t0, t1, step16_keys_apply2); }


}  // namespace gowc::engine
