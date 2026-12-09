// SuperMedo God of War Collection PC - decompiled GOW1: an animation player's directional blends (0x117318) and
// the class3 channel's blend tracks behind it (0x122bc0 and its four track kinds).
//
// A channel (the player's ring at +0x20, nodes linked at +4) holds tracks in a ring at +0x18 (sentinel +0x14).
// A track has its evals in a ring at +0xc, its flags at +0x14 and the eval count at +0x18. An eval keeps its
// time at +0xc, +0x10, its weight at +0x1c, +0x24 and its clip at +0x3c (clip +0x14 the distance a loop covers,
// +0x1c its length). The channel keeps a shared phase at +0x50 (0..1) and a smoothed speed at +0x54; its +0x14
// is the owning animation (+0x3c its rate).
#include <cmath>

#include "gow1/engine/pc_frames.h"
#include "gow1/foe/combat_ctl.h"
#include "gow1/engine/object.h"

extern "C" {
extern gowc::be<gowc::f32> g_0052b750;   // the frame's scaled step
}

namespace gowc::foe {

namespace {

template <typename T>
T& fld(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }

u8* node(u32 link) { return link ? ptr<u8>(link - 4) : nullptr; }
u8* first_eval(u8* track) { return node(fld<be<u32>>(track, 0xc)); }
u8* next_eval(u8* e) { return node(fld<be<u32>>(e, 4)); }
f32 getf(u8* o, u32 off) { return fld<be<f32>>(o, off); }
void setf(u8* o, u32 off, f32 v) { fld<be<f32>>(o, off) = v; }
u8* clip_of(u8* e) { return ptr<u8>(u32(fld<be<u32>>(e, 0x3c))); }
f32 clip_len(u8* e) { u8* c = clip_of(e); return c ? getf(c, 0x1c) : 0.0f; }
// the original reads the null clip's +0x14 here; a missing clip counts as covering nothing
f32 clip_dist(u8* e) { u8* c = clip_of(e); return c ? getf(c, 0x14) : 0.0f; }
f32 anim_step(u8* ch) { return getf(ptr<u8>(u32(fld<be<u32>>(ch, 0x14))), 0x3c) * f32(g_0052b750); }

// the phase past 1 wraps back by its whole part
void wrap_phase(u8* ch, f32 p) {
    if (p > 1.0f) setf(ch, 0x50, p - f32(s32(p)));
}

f32 clamp01(f32 w) {
    if (!(w > 0.0f)) return 0.0f;
    return w < 1.0f ? w : 1.0f;
}

// the eval's time: the phase of its length, held under the length plus a frame
void eval_time(u8* e, f32 t) {
    const f32 len = clip_len(e);
    const f32 end = len + engine::class3_eval_dt(e);
    setf(e, 0xc, end > t ? t : end);
}

struct Slot {
    be<u32> e;
    be<f32> len;
    be<f32> speed;   // the clip's speed (distance * g / length); 0 for the fixed directions
};

}  // namespace

// @gow1 001224c0  a 2-axis blend: x (-1..1) sets every eval's time to that part of its length, y (-1..1)
// picks the two neighbouring evals and splits the weight between them
void anim_track_blend_xy(u8* ch, u8* track, f32 x, f32 y) {
    (void)ch;
    const f32 pos = std::fmaf(x, 0.5f, 0.5f);
    const s32 n = fld<be<s32>>(track, 0x18);
    u8* list[64];
    u8* e = first_eval(track);
    for (s32 i = 0; i < n; ++i) {
        list[i] = e;
        setf(e, 0x1c, 0.0f);
        const f32 len = clip_len(e);
        const f32 t = pos * len;
        const f32 end = len + engine::class3_eval_dt(e);
        setf(e, 0xc, t < end ? t : end);
        e = next_eval(e);
    }
    if (n <= 0) return;   // the original goes on to weigh an unset list entry
    f32 f = ((y + 1.0f) * 0.5f) * f32(u32(n - 1));
    const s32 idx = s32(s64(f));
    const f32 frac = f - f32(idx);
    setf(list[idx], 0x1c, 1.0f - frac);
    if (n - 1 > idx) setf(list[idx + 1], 0x1c, 1.0f - (1.0f - frac));
}

// @gow1 00122970  a speed blend: the first track of a frame advances the channel's phase by the first clip's
// speed; every eval is weighed by how near `a` (-1..1) is to its place on the evenly spaced line
s32 anim_track_blend_line(u8* ch, u8* track, f32 a, f32 f, f32 g, s32 advanced) {
    u8* e = first_eval(track);
    const s32 n = fld<be<s32>>(track, 0x18);
    if (!advanced) {
        const f32 len = clip_len(e);
        const f32 step = anim_step(ch);
        const f32 speed = (g * clip_dist(e)) / len;
        const f32 p = (step * (f / speed)) / len + getf(ch, 0x50);
        setf(ch, 0x50, p);
        wrap_phase(ch, p);
        advanced = 1;
    }
    const f32 spacing = 2.0f / f32(s32(n - 1));
    f32 pos = -1.0f;
    for (s32 i = 0; i < n; ++i) {
        eval_time(e, clip_len(e) * getf(ch, 0x50));
        setf(e, 0x1c, clamp01(1.0f - std::fabs(a - pos) / spacing));
        setf(e, 0x10, 0.0f);
        e = next_eval(e);
        pos = pos + spacing;
    }
    return advanced;
}

// @gow1 00122668  a 4-way blend: |a| goes to the side eval (2 when a > 0, else 0), |b| to the front/back one
// (3 when b > 0, else 1, or 0 when b <= -1); only when the stick is pushed (|a| + |b| > 0.99) and `on`
s32 anim_track_blend_4way(u8* ch, u8* track, f32 a, f32 b, f32 f, f32 g, s32 advanced, s32 on) {
    if (!on) return advanced;
    const f32 wa = std::fabs(a), wb = std::fabs(b);
    if (!(wa + wb > 0.99f)) return advanced;
    u8* first = first_eval(track);
    const s32 n = fld<be<s32>>(track, 0x18);
    f32 m = -a;
    if (!(m > -1.0f)) m = -1.0f;
    const s32 ia = m < a ? 2 : 0;
    s32 ib = 1;
    m = -b;
    if (!(m > -1.0f)) {
        m = -1.0f;
        ib = 0;
    }
    if (m < b) ib = 3;
    if (!advanced) {
        f32 len_sum = 0.0f, dist_sum = 0.0f;
        u8* e = first;
        for (s32 i = 0; i < n; ++i) {
            if (i == ia) {
                len_sum = std::fmaf(clip_len(e), wa, len_sum);
                dist_sum = std::fmaf(wa, g * clip_dist(e), dist_sum);
            }
            if (i == ib) {
                len_sum = std::fmaf(clip_len(e), wb, len_sum);
                dist_sum = std::fmaf(wb, g * clip_dist(e), dist_sum);
            }
            e = next_eval(e);
        }
        const f32 speed = dist_sum / len_sum;
        const f32 p = ((anim_step(ch) * (f / speed)) / len_sum) + getf(ch, 0x50);
        setf(ch, 0x50, p);
        wrap_phase(ch, p);
        advanced = 1;
    }
    u8* e = first;
    for (s32 i = 0; i < n; ++i) {
        setf(e, 0x1c, i == ia ? wa : i == ib ? wb : 0.0f);
        eval_time(e, clip_len(e) * getf(ch, 0x50));
        setf(e, 0x10, 0.0f);
        e = next_eval(e);
    }
    return advanced;
}

// @gow1 00121eb4  a walk/run blend: the evals are clips ordered by speed; the channel's smoothed speed (+0x54)
// picks the pair it falls between and splits the weight; the phase advances by the blended speed. A track with
// 4 evals keeps the first two as turn clips (side by a), one with more keeps three (side by a, or c when set);
// *picked = the slower clip of the pair
s32 anim_track_blend_speed(u8* ch, u8* track, f32 a, f32 c, f32 f, f32 g, s32 advanced, be<s32>* picked) {
    const f32 step = anim_step(ch);
    u8* e = first_eval(track);
    const s32 n = fld<be<s32>>(track, 0x18);
    Slot list[32];
    s32 fixed = 0, cur = 0;
    bool four = false;
    if (n > 3) {
        four = n == 4;
        fixed = four ? 2 : 3;
        for (s32 i = 0; i < fixed; ++i) {
            list[i].e = addr_of(e);
            list[i].len = clip_len(e);
            list[i].speed = 0.0f;
            setf(e, 0x1c, 0.0f);
            setf(e, 0x10, 0.0f);
            e = next_eval(e);
        }
        cur = fixed;
    }
    for (s32 i = fixed; i < n; ++i) {
        const f32 len = clip_len(e);
        list[i].e = addr_of(e);
        list[i].len = len;
        const f32 sp = (g * clip_dist(e)) / len;
        list[i].speed = sp;
        if (getf(ch, 0x54) > sp) cur = i;
        setf(e, 0x1c, 0.0f);
        setf(e, 0x10, 0.0f);
        e = next_eval(e);
    }
    auto ev = [&](s32 i) { return ptr<u8>(u32(list[i].e)); };
    auto advance = [&](f32 speed, f32 len) {
        const f32 p = getf(ch, 0x50) + (step * (f / speed)) / len;
        setf(ch, 0x50, p);
        return p;
    };
    // the weight `w` left for the fixed turn clips: split by |a| (or c) between `x` and the side clip
    auto split_fixed = [&](s32 x, f32 w) {
        if (four) {
            const f32 s = clamp01(w * std::fabs(a));
            setf(ev(a < 0.0f ? 1 : 0), 0x1c, s);
            setf(ev(x), 0x1c, w - s);
        } else if (!(c == 0.0f)) {
            const f32 s = w * c;
            setf(ev(0), 0x1c, s);
            setf(ev(x), 0x1c, w - s);
        } else {
            const f32 s = clamp01(w * std::fabs(a));
            setf(ev(a < 0.0f ? 2 : 1), 0x1c, s);
            setf(ev(x), 0x1c, w - s);
        }
    };
    const f32 speed = list[cur].speed;
    const f32 want = getf(ch, 0x54);
    if (want < speed || (!fixed && cur == n - 1)) {
        // slower than the slowest clip (or past the fastest): that clip alone
        setf(ev(cur), 0x1c, 1.0f);
        if (!advanced) advance(speed, list[cur].len);
    } else if (cur == n - 1) {
        // the fastest walk clip with the turn clips after it
        if (!advanced) advance(speed, list[cur].len);
        split_fixed(cur, 1.0f);
    } else {
        const Slot& nx = list[cur + 1];
        const f32 t = (want - speed) / (f32(nx.speed) - speed);
        const f32 u = 1.0f - t;
        if (!advanced) {
            const f32 sp = std::fmaf(speed, u, f32(nx.speed) * t);
            const f32 len = std::fmaf(u, f32(list[cur].len), t * f32(nx.len));
            advance(sp, len);
        }
        setf(ev(cur), 0x1c, clamp01(u));
        if (fixed && cur == n - 2) split_fixed(cur + 1, clamp01(t));
        else setf(ev(cur + 1), 0x1c, clamp01(t));
    }
    if (!advanced) {
        advanced = 1;
        wrap_phase(ch, getf(ch, 0x50));
    }
    for (s32 i = 0; i < n; ++i) {
        u8* x = ev(i);
        const f32 t = f32(list[i].len) * getf(ch, 0x50);
        const f32 end = clip_len(x) + engine::class3_eval_dt(x);
        setf(x, 0xc, t < end ? t : end);
    }
    *picked = cur;
    return advanced;
}

// @gow1 00122bc0  a channel's blend tracks: smooth the wanted speed f into +0x54 (flags 0xe00), then run every
// enabled track (+0x14 bit 0x20, not 0x10) whose kind the flags ask for. Returns the speed blend's pick or -1
s32 anim_channel_blend(u8* ch, f32 a, f32 b, f32 c, f32 d, f32 e, f32 f, f32 g, u32 flags) {
    be<s32> result = -1;
    const bool speeds = (flags & 0xe00) != 0;
    if (speeds) {
        const f32 s = getf(ch, 0x54);
        setf(ch, 0x54, std::fmaf(f - s, engine::pc_ease(0.075f), s));   // (PC: 0.075 a 60 Hz frame)
    }
    s32 any = 0;
    u8* end = ch + 0x14;
    for (u8* t = node(fld<be<u32>>(ch, 0x18)); t != end; t = node(fld<be<u32>>(t, 4))) {
        const u32 tf = fld<be<u32>>(t, 0x14);
        if (!(tf & 0x20)) continue;
        const u32 k = tf & 0xc0e10;
        if (!(flags & k) || (tf & 0x10)) continue;
        switch (k) {
        case 0x800: any = anim_track_blend_line(ch, t, a, f, g, any); break;
        case 0x200: any = anim_track_blend_speed(ch, t, a, c, f, g, any, &result); break;
        case 0x400: {
            u8* e0 = first_eval(t);
            const f32 w = e0 ? getf(e0, 0x24) : 0.0f;
            any = anim_track_blend_4way(ch, t, a, b, f, g, any, w >= 0.0f ? 1 : 0);
            break;
        }
        case 0x40000:
        case 0x80000:
            if (tf & 8) anim_track_blend_xy(ch, t, d, e);
            else anim_track_blend_xy(ch, t, a, b);
            break;
        default: break;
        }
    }
    if (speeds && !any) setf(ch, 0x50, 0.0f);
    return result;
}

// @gow1 00117318  blend every channel of an animation player that takes blends (channel slot 9); returns the
// last speed pick that was not -1
s32 anim_player_blend(u8* player, f32 a, f32 b, f32 c, f32 d, f32 e, f32 f, f32 g, u32 flags) {
    s32 result = -1;
    u8* head = player + 0x20;
    for (u32 link = fld<be<u32>>(head, 0); ptr<u8>(link) != head; link = fld<be<u32>>(ptr<u8>(link), 0)) {
        u8* ch = node(link);
        if (!engine::vcall<s32>(ch, 9)) continue;
        const s32 r = anim_channel_blend(ch, a, b, c, d, e, f, g, flags);
        if (r != -1) result = r;
    }
    return result;
}

}  // namespace gowc::foe
