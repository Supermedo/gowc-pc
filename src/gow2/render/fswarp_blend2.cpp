// SuperMedo God of War Collection PC - decompiled GOW2: the FSWarp effect's buffer sets mixed (WarpBuffers, effects.h).
// A set is a state block (buffer 0: a mode per family in bytes 1 and 2) and nine parameter blocks. The effect's keys
// each name a set (the key's owner word) and a weight; warp_from_keys2 mixes the keys of each key number by their
// weights, then the key numbers in turn, and fades the result by the total weight when it is below 0.9999.
// Mixing two sets whose states differ does not blend: the result is the nearer one, faded towards the midpoint.
#include <cmath>
#include <climits>
#include <cstring>

#include "gowc/types.h"
#include "gow2/render/effects.h"

namespace gowc::render {

void warp_buffers_construct(WarpBuffers* w);   // 0x2cc8a4 (effects.cpp)
void warp_buffers_destruct(WarpBuffers* w);    // 0x2ca8ec (effects.cpp)

namespace {

f32 getf(const u8* b, u32 off) { return *reinterpret_cast<const be<f32>*>(b + off); }
void setf(u8* b, u32 off, f32 v) { *reinterpret_cast<be<f32>*>(b + off) = v; }
s16 geth(const u8* b, u32 off) { return s16(u16(*reinterpret_cast<const be<u16>*>(b + off))); }
void seth(u8* b, u32 off, u32 v) { *reinterpret_cast<be<u16>*>(b + off) = u16(v); }

// fctiwz: truncation toward 0, saturating (NaN gives the minimum)
s32 trunc_s32(f32 v) {
    if (std::isnan(v)) return INT32_MIN;
    if (v >= 2147483648.0f) return INT32_MAX;
    if (v < -2147483648.0f) return INT32_MIN;
    return s32(v);
}

// one float of `out`: a + t * (b - a) (fsubs, then a fused fmadds)
void lerp_f(u8* out, const u8* a, const u8* b, u32 off, f32 t) {
    const f32 av = getf(a, off);
    setf(out, off, std::fmaf(t, getf(b, off) - av, av));
}
void lerp_fs(u8* out, const u8* a, const u8* b, u32 off, u32 n, f32 t) {
    for (u32 i = 0; i < n; ++i) lerp_f(out, a, b, off + i * 4, t);
}
// one signed half: a + trunc(t * (b - a))
void lerp_h(u8* out, const u8* a, const u8* b, u32 off, f32 t) {
    const s32 d = s32(geth(b, off)) - s32(geth(a, off));
    seth(out, off, u32(trunc_s32(t * f32(d))) + u16(geth(a, off)));
}

}  // namespace

// @gow2 002c8074  1 when two states (buffer 0) have the same modes (bytes 1..6)
u32 warp_state_same2(const u8* a, const u8* b) {
    for (u32 i = 1; i < 6; ++i)
        if (a[i] != b[i]) return 0;
    return a[6] == b[6] ? 1 : 0;
}

// @gow2 002c7924  buffer 1 (family 1, mode 1): the two flag bytes from a, six floats mixed
void warp_lerp1_2(u8* out, const u8* a, const u8* b, f32 t) {
    out[0] = a[0];
    out[1] = a[1];
    lerp_fs(out, a, b, 4, 6, t);
}
// @gow2 002c79bc  buffer 2 (family 1, mode 2): two floats
void warp_lerp2_2(u8* out, const u8* a, const u8* b, f32 t) { lerp_fs(out, a, b, 0, 2, t); }
// @gow2 002c7a08  buffer 3 (family 1, mode 3): two halves, five floats
void warp_lerp3_2(u8* out, const u8* a, const u8* b, f32 t) {
    lerp_h(out, a, b, 0, t);
    lerp_h(out, a, b, 2, t);
    lerp_fs(out, a, b, 4, 5, t);
}
// @gow2 002c7b24  buffer 4 (family 1, mode 4): eight floats
void warp_lerp4_2(u8* out, const u8* a, const u8* b, f32 t) { lerp_fs(out, a, b, 0, 8, t); }
// @gow2 002cbd40  buffer 5 (family 2, mode 1): two vectors
void warp_lerp5_2(u8* out, const u8* a, const u8* b, f32 t) { lerp_fs(out, a, b, 0, 8, t); }
// @gow2 002cbf34  buffer 6 (family 2, mode 2): every float but the one at 0x4c
void warp_lerp6_2(u8* out, const u8* a, const u8* b, f32 t) {
    lerp_fs(out, a, b, 0x30, 3, t);
    lerp_fs(out, a, b, 0x40, 3, t);
    lerp_fs(out, a, b, 0, 12, t);
    lerp_f(out, a, b, 0x3c, t);
}
// @gow2 002cbdec  buffer 7 (family 2, mode 3): three vectors and the floats at 0x30..0x38 (0x3c kept)
void warp_lerp7_2(u8* out, const u8* a, const u8* b, f32 t) {
    lerp_fs(out, a, b, 0, 12, t);
    lerp_fs(out, a, b, 0x30, 3, t);
}
// @gow2 002c7e38  buffer 8 (always): four halves
void warp_lerp8_2(u8* out, const u8* a, const u8* b, f32 t) {
    for (u32 i = 0; i < 4; ++i) lerp_h(out, a, b, i * 2, t);
}
// @gow2 002c7f80  buffer 9 (always): eight floats
void warp_lerp9_2(u8* out, const u8* a, const u8* b, f32 t) { lerp_fs(out, a, b, 0, 8, t); }

// @gow2 002caaa4  set `src` copied into `dst`: the header, the state, buffers 8 and 9, then each of buffers 1..7
// that src has (dst's is assumed); returns dst
WarpBuffers* warp_buffers_copy2(WarpBuffers* dst, WarpBuffers* src) {
    std::memcpy(dst->_00, src->_00, 0x10);
    std::memcpy(dst->buf(0), src->buf(0), 10);
    std::memcpy(dst->buf(8), src->buf(8), 8);
    std::memcpy(dst->buf(9), src->buf(9), 0x20);
    static const u32 sizes[8] = {0, 0x1c, 8, 0x18, 0x20, 0x20, 0x50, 0x3c};
    static const int order[7] = {1, 2, 3, 5, 4, 6, 7};
    for (int i : order)
        if (const u8* s = src->buf(i)) std::memcpy(dst->buf(i), s, sizes[i]);
    dst->ready = src->ready;
    return dst;
}

// @gow2 002caf04  `src` copied into `dst`, its ready level scaled by f
void warp_copy_faded2(WarpBuffers* src, WarpBuffers* dst, f32 f) {
    warp_buffers_copy2(dst, src);
    dst->ready = u8(trunc_s32(f32(src->ready) * f));
}

// @gow2 002cc10c  out = a mixed towards b by t; 0 when the states differ (then out is a faded by 1 - 2t below
// t 0.5, else b faded by 2t - 1), 1 when the buffers were mixed (each family by out's own mode)
s32 warp_blend2(WarpBuffers* a, WarpBuffers* b, WarpBuffers* out, f32 t) {
    if (!warp_state_same2(a->buf(0), b->buf(0))) {
        if (t < 0.5f)
            warp_copy_faded2(a, out, std::fmaf(t, -2.0f, 1.0f));
        else
            warp_copy_faded2(b, out, (t + t) - 1.0f);
        return 0;
    }
    std::memcpy(out->buf(0), a->buf(0), 10);
    warp_lerp8_2(out->buf(8), a->buf(8), b->buf(8), t);
    warp_lerp9_2(out->buf(9), a->buf(9), b->buf(9), t);
    switch (out->buf(0)[1]) {
    case 1: warp_lerp1_2(out->buf(1), a->buf(1), b->buf(1), t); break;
    case 2: warp_lerp2_2(out->buf(2), a->buf(2), b->buf(2), t); break;
    case 3: warp_lerp3_2(out->buf(3), a->buf(3), b->buf(3), t); break;
    case 4: warp_lerp4_2(out->buf(4), a->buf(4), b->buf(4), t); break;
    default: break;
    }
    switch (out->buf(0)[2]) {
    case 1: warp_lerp5_2(out->buf(5), a->buf(5), b->buf(5), t); break;
    case 2: warp_lerp6_2(out->buf(6), a->buf(6), b->buf(6), t); break;
    case 3: warp_lerp7_2(out->buf(7), a->buf(7), b->buf(7), t); break;
    default: break;
    }
    const u32 ar = a->ready;
    out->ready = u8(u32(trunc_s32(t * f32(s32(u32(b->ready) - ar)))) + ar);
    return 1;
}

namespace {
// the two working sets (stack objects on the PS3; static here so their self-relative words reach the heap)
WarpBuffers g_mix_group2, g_mix_total2;
WarpBuffers* key_set(const EffectKey* k) { return ptr<WarpBuffers>(u32(k->owner)); }
}  // namespace

// @gow2 0042d7a4  the warp of the effect's keys into `out`: within a key number the sets are mixed by their weights
// (each new one by its weight over the sum so far), the key numbers' results mixed in turn by min(sum, 1); with a
// total weight up to 0.9999 the result is faded by it. Returns 1 when any mixing was done. (No keys: a faded copy of
// a null set, as on the PS3; the caller never asks.)
s32 warp_from_keys2(WarpBuffers* out, EffectKey* k) {
    WarpBuffers* group_set = &g_mix_group2;
    WarpBuffers* total_set = &g_mix_total2;
    warp_buffers_construct(group_set);
    warp_buffers_construct(total_set);
    f32 total = 0.0f;
    s32 mixed = 0;
    WarpBuffers* cur = nullptr;
    if (k) {
        WarpBuffers* acc = nullptr;
        for (;;) {
            const s32 number = k->key;
            cur = nullptr;
            f32 sum = 0.0f;
            do {
                sum += f32(k->value);
                if (cur) {
                    warp_blend2(cur, key_set(k), group_set, f32(k->value) / sum);
                    mixed = 1;
                    cur = group_set;
                } else {
                    cur = key_set(k);
                }
                k = k->next.get();
            } while (k && s32(k->key) == number);
            total += sum;
            const f32 w = sum <= 1.0f ? sum : 1.0f;
            if (acc) {
                warp_blend2(acc, cur, total_set, w);
                mixed = 1;
                acc = total_set;
                if (!k) {
                    cur = total_set;
                    break;
                }
            } else {
                if (!k) break;
                warp_buffers_copy2(total_set, cur);
                acc = total_set;
            }
        }
        if (!(total <= 0.9999f)) {
            warp_buffers_copy2(out, cur);
            warp_buffers_destruct(total_set);
            warp_buffers_destruct(group_set);
            return mixed;
        }
    }
    warp_copy_faded2(cur, out, total);
    warp_buffers_destruct(total_set);
    warp_buffers_destruct(group_set);
    return mixed;
}

}  // namespace gowc::render
