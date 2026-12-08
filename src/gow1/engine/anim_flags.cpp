// SuperMedo God of War Collection PC - decompiled GOW1: the class 3 flag-track evaluator (kind 6 channels,
// the model's per-joint flag words): slot 2 0x378530 walks the keyed items whose frame range a time step
// crosses; 0x374514 writes one item's key bytes into the flag words.
//
// Frame data (+0x3c): entries of 20 bytes at +0x60 (+6 item count, +0xc item offset from the data, +0x10
// the frame period). An item (12 bytes): +0 the first flag word, +2 flags (2: has keys), +3 key-data
// high byte, +4 its frame range. A range (8 bytes): length, first frame, tail, data offset. An item whose
// length is 0 has a sub-list of ranges instead (+1 count, 8-byte ranges at +2, keys after them).
// Keys: +0 group count, +1 bytes per frame, +2 data offset, +4 one 16-bit mask per group of 16 words.
#include "gow1/engine/object.h"

#include <bit>
#include <cmath>

extern "C" gowc::u8 g_00563758[8];   // the empty key set (no groups)

namespace gowc::engine {

namespace {

constexpr f32 kEps = 0.000244140625f;   // 1/4096

struct FlagRange {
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
s32 range_end(const FlagRange* r) { return s32(u32(r->start) + u32(r->len) + u32(r->tail) - 1); }
u16 rd16(const u8* p) { return *reinterpret_cast<const be<u16>*>(p); }

}  // namespace

// Writes the key bytes of `item`'s range `r` at time t into the flag words (from target + the item's first
// word): every set bit of a group's mask takes the next byte. Between two keys nothing is written.
// @gow1 00374514
void flag_keys_apply(f32 t, f32 period, const u8* item, be<u32>* target, const u8* range, const u8* keys) {
    const auto* r = reinterpret_cast<const FlagRange*>(range);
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
    // (the PS3 code still walks the masks here, without storing)
    if (left > 1 && frac - kEps > 0.0f && frac_e < 1.0f) return;

    const u32 groups = keys[0];
    if (!groups) return;
    const u32 stride = keys[1];
    const u32 sub = u32(to_s64(frac_e));
    const u8* src = ptr<u8>(addr_of(item) + ((u32(item[3]) << 16) & 0xff0000u) + u32(r->data) + rd16(keys + 2) +
                            k * stride + stride * sub);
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

// The float version (kind 3 channels: per-joint float words): `item`'s range `r` at time t writes floats,
// each set bit of a group's mask the next value. Between two keys of a range with at least two frames the
// values are blended (frame k to k + 1 by the fraction); at a key (or a one-frame range) the key's values
// are copied. A group whose mask is empty reads nothing (the source stays).
// @gow1 00374ad4
void float_keys_apply(f32 t, f32 period, const u8* item, be<u32>* target, const u8* range, const u8* keys) {
    const auto* r = reinterpret_cast<const FlagRange*>(range);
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
    const u8* src = ptr<u8>(addr_of(item) + (u32(item[3]) << 16) + u32(r->data) + rd16(keys + 2) + k * stride);
    const u32 left = (k + 2 < len) ? 2 : len - k;
    const f32 base = frames(period, s32(k + start));
    const f32 scale = left > 1 ? 1.0f / (period * f32(s32(left - 1))) : 0.0f;
    f32 frac = scale * (at - base);
    if (frac < 0.0f) frac = 0.0f;
    const f32 frac_e = frac + kEps;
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

// The fixed-point version (the kind 8 evaluators, vtable 0x4d3d60): like the float one, but each value is
// written as a s32 with 12 fraction bits (value * 4096, truncated). Between two keys the blend source only
// moves on for a group whose mask has bits (unlike 0x374ad4, no count is carried over).
// The held float version (kind 11 channels): like 0x374ad4, but nothing is blended: between two keys frame
// k's values are copied, otherwise those of frame k + (the fraction + 1/4096, truncated). A range is only
// taken as having a following key when k + 2 frames remain (k + 1 < len gives no step here), so in practice
// frame k is always written.
// @gow1 00374e08
void step_keys_apply(f32 t, f32 period, const u8* item, be<u32>* target, const u8* range, const u8* keys) {
    const auto* r = reinterpret_cast<const FlagRange*>(range);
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
    const u8* src = ptr<u8>(addr_of(item) + (u32(item[3]) << 16) + u32(r->data) + rd16(keys + 2) + k * stride);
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

// @gow1 003741c0
void fixed_keys_apply(f32 t, f32 period, const u8* item, be<u32>* target, const u8* range, const u8* keys) {
    constexpr f32 kOne = 4096.0f;   // TOC 0x4ff120
    const auto* r = reinterpret_cast<const FlagRange*>(range);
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
    const u8* src = ptr<u8>(addr_of(item) + (u32(item[3]) << 16) + u32(r->data) + rd16(keys + 2) + k * stride);
    const u32 left = (k + 2 < len) ? 2 : len - k;
    const f32 base = frames(period, s32(k + start));
    const f32 scale = left > 1 ? 1.0f / (period * f32(s32(left - 1))) : 0.0f;
    f32 frac = scale * (at - base);
    if (frac < 0.0f) frac = 0.0f;
    const f32 frac_e = frac + kEps;
    const u32 groups = keys[0];
    if (left > 1 && frac - kEps > 0.0f && !(frac_e >= 1.0f)) {
        // between two keys: blend frame k and k + 1
        for (u32 g = 0; g < groups; ++g) {
            u32 mask = rd16(keys + 4 + g * 2);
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

namespace {

// The keys of an item: its own (flag 2) or the empty set.
const u8* item_keys(const u8* item, const u8* own) { return (item[2] & 2) ? own : g_00563758; }
// The sub-list of a zero-length item.
const u8* item_sub(const u8* item) { return item + (u32(item[3]) << 16) + rd16(item + 0xa); }

// One step prev -> cur of an item: a plain item is applied at cur (unless its range is the -1/-1 empty one);
// a sub-list item applies each range the step enters.
using KeysApply = void (*)(f32, f32, const u8*, be<u32>*, const u8*, const u8*);

void flag_item_step(const u8* item, f32 prev, f32 cur, f32 period, be<u32>* target, KeysApply apply) {
    const auto* r = reinterpret_cast<const FlagRange*>(item + 4);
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
        const auto* sr = reinterpret_cast<const FlagRange*>(rr);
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

}  // namespace

// Slot 2: advances the evaluator from t0 to t1 in steps of at most one frame. Each entry (from +0x64, +0x68 of
// them) writes into its target (+0x5c[i]); its items from +0x6c on whose frame range the whole step touches
// are stepped through.
// @gow1 00378530
void keyed_eval_advance(u8* e, f32 t0, f32 t1, KeysApply apply) {
    u8* data = *reinterpret_cast<bep<u8>*>(e + 0x3c);
    const u32 first = *reinterpret_cast<be<u32>*>(e + 0x64);
    const s32 count = *reinterpret_cast<be<s32>*>(e + 0x68);
    const u32 from = *reinterpret_cast<be<u32>*>(e + 0x6c);
    const u32 at = first * 20 + 0x60;
    const f32 period = *reinterpret_cast<be<f32>*>(data + at + 0x10);
    if (count == 0) return;
    const u8* entry = data + at;
    for (s32 i = 0; i != count; ++i, entry += 20) {
        const u32 items = rd16(entry + 6);
        if (from >= items) continue;
        const u8* list = data + u32(*reinterpret_cast<const be<u32>*>(entry + 0xc));
        for (u32 n = from; n < items; ++n) {
            const u8* item = list + n * 12;
            const auto* r = reinterpret_cast<const FlagRange*>(item + 4);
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
                    flag_item_step(item, prev, cur, period, target, apply);
                    prev = cur;
                }
            }
            flag_item_step(item, prev, t1, period, target, apply);
        }
    }
}

void flag_eval_advance(u8* e, f32 t0, f32 t1) { keyed_eval_advance(e, t0, t1, flag_keys_apply); }

// Slot 2 of the kind 3 (float) evaluators: the same walk (the PS3 code is a copy of 0x378530) with the float
// keys.
// @gow1 00376f88
void float_eval_advance(u8* e, f32 t0, f32 t1) { keyed_eval_advance(e, t0, t1, float_keys_apply); }

// Slot 2 of the kind 8 (fixed-point) evaluators: the same walk again, with 0x3741c0.
// @gow1 003799f8
void fixed_eval_advance(u8* e, f32 t0, f32 t1) { keyed_eval_advance(e, t0, t1, fixed_keys_apply); }

// Slot 2 of the kind 11 (held float) evaluators: the same walk (a copy of 0x378530 whose direction test is
// !(t0 >= t1) instead of t0 < t1, which differs only for a NaN time) with 0x374e08.
// @gow1 00375fc8
void step_eval_advance(u8* e, f32 t0, f32 t1) { keyed_eval_advance(e, t0, t1, step_keys_apply); }

}  // namespace gowc::engine
