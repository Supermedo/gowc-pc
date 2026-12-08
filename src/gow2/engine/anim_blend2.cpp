// SuperMedo God of War Collection PC - decompiled GOW2: an animation player's directional blends (0x20e824) and the
// class3 channel's blend tracks behind it (0x2147a8 and its seven track kinds). GOW1's counterparts are in
// src/gow1/foe/combat_anim.cpp (anim_player_blend 0x117318, anim_channel_blend 0x122bc0 and four track kinds); GOW2
// differs in its clip layout (+0x10 the distance a loop covers, +0x14 its length; GOW1 +0x14 / +0x1c), in its time
// step (the owning animation's obj_time_rate2 times its +0x2c, not +0x3c times the frame's global step), in the
// speed-smoothing mask (0x400e00, not 0xe00) and in three new track kinds (0x200000 a 2-axis aim, 0x800000 an
// 8-way walk/run, 0x1000000 a 10-way walk/run). The 2-axis blend and the 8 / 10-way blends find each eval by its
// clip's slot (+0x18), not by its place in the ring.
//
// A channel (the player's ring at +0x20, nodes linked at +4) holds tracks in a ring at +0x18 (sentinel +0x14). A
// track has its evals in a ring at +0xc, its flags at +0x14 and the eval count at +0x18. An eval keeps its time at
// +0xc, +0x10, its weight at +0x1c, +0x24 and its clip at +0x3c. The channel keeps a shared phase at +0x50 (0..1)
// and a smoothed speed at +0x54; its +0x14 is the owning animation (+0x2a its time-scale group, +0x2c its rate).
#include <cmath>

#include "gow2/engine/pc_frames2.h"   // PC: per-frame shares at an unlocked frame rate
#include "gow1/engine/object.h"

namespace gowc::engine {

f32 class3_eval_dt2(u8* e);                  // 0x2267d0 (class3_track2.cpp)
f32 obj_time_rate2(ObjHdr* o, s32 group);   // 0x24be88 (class3_track2.cpp)

namespace {

template <typename T>
T& fld(u8* base, u32 off) { return *reinterpret_cast<T*>(base + off); }

u8* node(u32 link) { return link ? ptr<u8>(link - 4) : nullptr; }
u8* first_eval(u8* track) { return node(fld<be<u32>>(track, 0xc)); }
u8* next_eval(u8* e) { return node(fld<be<u32>>(e, 4)); }
f32 getf(u8* o, u32 off) { return fld<be<f32>>(o, off); }
void setf(u8* o, u32 off, f32 v) { fld<be<f32>>(o, off) = v; }
u8* clip_of(u8* e) { return ptr<u8>(u32(fld<be<u32>>(e, 0x3c))); }
f32 clip_len(u8* e) { u8* c = clip_of(e); return c ? getf(c, 0x14) : 0.0f; }
// the original reads the null clip's +0x10 here; a missing clip counts as covering nothing
f32 clip_dist(u8* e) { u8* c = clip_of(e); return c ? getf(c, 0x10) : 0.0f; }
// the clip's slot in its blend group (+0x18); a missing clip (the original reads null) counts as `i`
s32 clip_slot(u8* e, s32 i) { u8* c = clip_of(e); return c ? s32(s16(u16(fld<be<u16>>(c, 0x18)))) : i; }
// the channel's time step: its animation's time rate (group +0x2a) times its +0x2c
f32 anim_step(u8* ch) {
    u8* a = ptr<u8>(u32(fld<be<u32>>(ch, 0x14)));
    const f32 rate = getf(a, 0x2c);
    return rate * obj_time_rate2(reinterpret_cast<ObjHdr*>(a), s16(u16(fld<be<u16>>(a, 0x2a))));
}

// the phase past 1 wraps back by its whole part
void wrap_phase(u8* ch, f32 p) {
    if (p > 1.0f) setf(ch, 0x50, p - f32(s32(p)));
}

f32 clamp01(f32 w) {
    if (!(w > 0.0f)) return 0.0f;
    return w < 1.0f ? w : 1.0f;
}

// the eval's time: t, held under the clip's length plus a frame
void eval_time(u8* e, f32 t) {
    const f32 end = clip_len(e) + class3_eval_dt2(e);
    setf(e, 0xc, t < end ? t : end);
}

struct Slot {
    u8* e;
    f32 len;
    f32 speed;   // the clip's speed (distance * g / length); 0 for the fixed directions
};

}  // namespace

// @gow2 0021403c  (GOW1 anim_track_blend_xy 0x1224c0) a 2-axis blend: x (-1..1) sets every eval's time to that part
// of its length, y (-1..1) picks the two neighbouring evals (by clip slot) and splits the weight between them
void anim_track_blend_xy2(u8* ch, u8* track, f32 x, f32 y) {
    (void)ch;
    const f32 pos = std::fmaf(x, 0.5f, 0.5f);
    const s32 n = fld<be<s32>>(track, 0x18);
    u8* list[64] = {};
    u8* e = first_eval(track);
    for (s32 i = 0; i < n; ++i) {
        list[clip_slot(e, i) & 63] = e;
        setf(e, 0x1c, 0.0f);
        eval_time(e, pos * clip_len(e));
        e = next_eval(e);
    }
    if (n <= 0) return;   // the original goes on to weigh an unset list entry
    const f32 fpos = ((y + 1.0f) * 0.5f) * f32(u32(n - 1));
    const s32 idx = s32(s64(fpos));
    const f32 frac = fpos - f32(idx);
    if (list[idx & 63]) setf(list[idx & 63], 0x1c, 1.0f - frac);
    if (n - 1 > idx && list[(idx + 1) & 63]) setf(list[(idx + 1) & 63], 0x1c, 1.0f - (1.0f - frac));
}

// @gow2 00213e20  a 2-axis aim (track kind 0x200000; GOW2 only): x (-1..1) sets every eval's time to that part of
// its length; y splits the weight over the evals in ring order: y <= 0 between 2 (-y) and 3 (1 + y), 0 < y < 0.5
// between 2 (2y) and 1 (1 - 2y), y >= 0.5 between 0 (2y - 1) and 2 (2 - 2y)
void anim_track_blend_aim2(u8* ch, u8* track, f32 x, f32 y) {
    (void)ch;
    const s32 n = fld<be<s32>>(track, 0x18);
    u8* list[64] = {};
    u8* e = first_eval(track);
    for (s32 i = 0; i < n && i < 64; ++i) {
        list[i] = e;
        setf(e, 0x1c, 0.0f);
        eval_time(e, std::fmaf(x, 0.5f, 0.5f) * clip_len(e));
        e = next_eval(e);
    }
    auto put = [&](s32 i, f32 v) { if (list[i]) setf(list[i], 0x1c, v); };
    if (y <= 0.0f) {
        put(2, -y);
        put(3, y + 1.0f);
    } else if (y < 0.5f) {
        put(2, y + y);
        put(1, std::fmaf(y, -2.0f, 1.0f));
    } else {
        const f32 d = y - 0.5f;
        put(2, std::fmaf(d, -2.0f, 1.0f));
        put(0, d + d);
    }
}

// @gow2 00214510  (GOW1 anim_track_blend_line 0x122970) a speed blend: the first track of a frame advances the
// channel's phase by the first clip's speed (not when that clip covers no distance: then the evals keep their
// times); every eval is weighed by how near `a` (-1..1) is to its place on the evenly spaced line
s32 anim_track_blend_line2(u8* ch, u8* track, f32 a, f32 f, f32 g, s32 advanced) {
    u8* e = first_eval(track);
    const s32 n = fld<be<s32>>(track, 0x18);
    bool timed = true;
    if (!advanced) {
        const f32 step = anim_step(ch);
        const f32 len = clip_len(e);
        const f32 dist = clip_dist(e);
        if (dist == 0.0f) {
            timed = false;
        } else {
            const f32 speed = (dist * g) / len;
            const f32 p = (step * (f / speed)) / len + getf(ch, 0x50);
            setf(ch, 0x50, p);
            wrap_phase(ch, p);
            advanced = 1;
        }
    }
    const f32 spacing = 2.0f / f32(s32(n - 1));
    f32 pos = -1.0f;
    for (s32 i = 0; i < n; ++i) {
        setf(e, 0x1c, clamp01(1.0f - std::fabs(a - pos) / spacing));
        if (timed) {
            eval_time(e, clip_len(e) * getf(ch, 0x50));
            setf(e, 0x10, 0.0f);
        }
        e = next_eval(e);
        pos = pos + spacing;
    }
    return advanced;
}

// @gow2 002141e4  (GOW1 anim_track_blend_4way 0x122668) a 4-way blend: |a| goes to the side eval (2 when a > 0,
// else 0), |b| to the front/back one (3 when b > 0, else 1, or 0 when b <= -1); only when the stick is pushed
// (|a| + |b| > 0.99) and `on`
s32 anim_track_blend_4way2(u8* ch, u8* track, f32 a, f32 b, f32 f, f32 g, s32 advanced, s32 on) {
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
    if (!(m >= b)) ib = 3;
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

// @gow2 0021306c  (GOW1 anim_track_blend_speed 0x121eb4) a walk/run blend: the evals are clips ordered by speed;
// the channel's smoothed speed (+0x54) picks the pair it falls between and splits the weight; the phase advances by
// the blended speed. A track with 4 evals keeps the first two as turn clips (side by a), one with more keeps three
// (side by a, or c when set); *picked = the slower clip of the pair
s32 anim_track_blend_speed2(u8* ch, u8* track, f32 a, f32 c, f32 f, f32 g, s32 advanced, be<s32>* picked) {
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
            list[i] = {e, clip_len(e), 0.0f};
            setf(e, 0x1c, 0.0f);
            setf(e, 0x10, 0.0f);
            e = next_eval(e);
        }
        cur = fixed;
    }
    for (s32 i = fixed; i < n && i < 32; ++i) {
        const f32 len = clip_len(e);
        const f32 sp = (g * clip_dist(e)) / len;
        list[i] = {e, len, sp};
        if (getf(ch, 0x54) > sp) cur = i;
        setf(e, 0x1c, 0.0f);
        setf(e, 0x10, 0.0f);
        e = next_eval(e);
    }
    auto ev = [&](s32 i) { return list[i].e; };
    auto advance = [&](f32 speed, f32 len) { setf(ch, 0x50, getf(ch, 0x50) + (step * (f / speed)) / len); };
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
    if (n > 0) {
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
            const f32 t = (want - speed) / (nx.speed - speed);
            const f32 u = 1.0f - t;
            if (!advanced) {
                const f32 sp = std::fmaf(speed, u, nx.speed * t);
                const f32 len = std::fmaf(u, list[cur].len, t * nx.len);
                advance(sp, len);
            }
            setf(ev(cur), 0x1c, clamp01(u));
            if (fixed && cur == n - 2) split_fixed(cur + 1, clamp01(t));
            else setf(ev(cur + 1), 0x1c, clamp01(t));
        }
    }
    if (!advanced) {
        advanced = 1;
        wrap_phase(ch, getf(ch, 0x50));
    }
    for (s32 i = 0; i < n && i < 32; ++i) eval_time(list[i].e, list[i].len * getf(ch, 0x50));
    *picked = cur;
    return advanced;
}

// @gow2 002136ac  an 8-way walk/run blend (track kind 0x800000; GOW2 only), its evals by clip slot: 0..3 walk
// (0 back, 1 right, 2 front, 3 left), 4..7 the same at a run (only 0..3 with 4 evals). Nothing while the stick
// (a, b) is inside 0.99. The wanted speed f, held between the walk's and the run's speed (distance * g; 4 evals: the
// walk's), splits walk (u) and run (t); a and b weigh the directions. Each weight moves to its target by at most
// 4 * step; the clips are timed from the first one's time advanced at the blended speed (wrapped below 1), once the
// weights add up to 0.01. The channel's phase is not used.
void anim_track_blend_8way2(u8* ch, u8* track, f32 a, f32 b, f32 f, f32 g) {
    if (!(std::fmaf(a, a, b * b) > 0.99f)) return;
    const s32 n = fld<be<s32>>(track, 0x18);
    u8* list[8] = {};
    f32 old[8] = {};
    u8* e = first_eval(track);
    for (s32 i = 0; i < n; ++i) {
        const s32 k = clip_slot(e, i) & 7;
        list[k] = e;
        old[k] = getf(e, 0x1c);
        e = next_eval(e);
    }
    u8* e0 = list[0];
    if (!e0) return;
    const f32 len0 = clip_len(e0);
    const f32 sp0 = (g * clip_dist(e0)) / len0;
    f32 speed, t, u, len1;
    if (n == 4) {
        speed = sp0;
        len1 = 0.0f;
        t = 0.0f;
        u = 1.0f;
    } else {
        u8* e4 = list[4];
        len1 = e4 ? clip_len(e4) : 0.0f;
        const f32 sp1 = e4 ? (g * clip_dist(e4)) / clip_len(e4) : 0.0f;
        f32 s = sp0 < f ? f : sp0;
        speed = s < sp1 ? s : sp1;
        t = (speed - sp0) / (sp1 - sp0);
        u = 1.0f - t;
    }
    f32 want[8] = {};
    if (a >= 0.0f) {
        want[5] = t * a;
        want[1] = u * a;
    } else {
        want[7] = t * -a;
        want[3] = u * -a;
    }
    if (b >= 0.0f) {
        want[6] = t * b;
        want[2] = u * b;
    } else {
        want[4] = t * -b;
        want[0] = u * -b;
    }
    const f32 step = anim_step(ch);
    f32 sum = 0.0f;
    const f32 most = step * 4.0f;
    for (s32 i = 0; i < n && i < 8; ++i) {
        f32 d = want[i] - old[i];
        if (!(d > -most)) d = -most;
        if (!(d < most)) d = most;
        want[i] = d + old[i];
        sum = sum + want[i];
    }
    f32 rate = 1.0f;
    if (!(speed <= 0.001f)) rate = f / (speed * std::fmaf(u, len0, len1 * t));
    f32 phase = std::fmaf(rate, step, getf(e0, 0xc) / len0);
    if (phase >= 1.0f) phase = phase - 1.0f;
    if (!(sum >= 0.01f)) return;
    for (s32 i = 0; i < n && i < 8; ++i) {
        u8* x = list[i];
        if (!x) continue;
        setf(x, 0x1c, want[i]);
        setf(x, 0x10, 0.0f);
        eval_time(x, phase * clip_len(x));
    }
}

// @gow2 00213ac4  a 10-way walk/run blend (track kind 0x1000000; GOW2 only), its evals by clip slot: 0 the walk's
// centre, 1..4 its directions (1 front, 2 right, 3 back, 4 left), 5..9 the same at a run (only 0..4 with 5 evals).
// The stick (a, b) is held inside 1. The wanted speed f, held between the walk's and the run's distance * g, splits
// walk (u) and run (t); the centres keep 1 - |stick| * u (walk) and 1 - |stick| * t (run). The clips are timed from
// the first one's time advanced by f * length / (16 * distance * g) a step (wrapped below 1).
void anim_track_blend_10way2(u8* ch, u8* track, f32 a, f32 b, f32 f, f32 g) {
    const s32 n = fld<be<s32>>(track, 0x18);
    u8* list[10] = {};
    u8* e = first_eval(track);
    for (s32 i = 0; i < n; ++i) {
        const s32 k = clip_slot(e, i);
        if (k >= 0 && k < 10) list[k] = e;
        e = next_eval(e);
    }
    u8* e0 = list[0];
    if (!e0) return;
    const f32 step = anim_step(ch);
    const f32 len0 = clip_len(e0);
    const f32 dist0 = clip_dist(e0);
    f32 phase = std::fmaf((f * len0) / ((dist0 * 16.0f) * g), step, getf(e0, 0xc)) / len0;
    f32 mag = std::sqrt(std::fmaf(a, a, b * b));
    if (mag > 1.0f) {
        b = b / mag;
        a = a / mag;
        mag = 1.0f;
    }
    f32 u = 1.0f, t = 0.0f;
    if (n != 5) {
        const f32 sp0 = g * dist0;
        const f32 sp1 = list[5] ? g * clip_dist(list[5]) : 0.0f;
        f32 s = f;
        if (f <= sp0) s = sp0;
        if (!(s < sp1)) s = sp1;
        t = (s - sp0) / (sp1 - sp0);
        u = 1.0f - t;
    }
    f32 w[10] = {};
    w[5] = 1.0f - mag * t;
    w[0] = 1.0f - mag * u;
    if (a >= 0.0f) {
        w[7] = a * t;
        w[2] = a * u;
    } else {
        w[9] = -a * t;
        w[4] = -a * u;
    }
    if (b >= 0.0f) {
        w[6] = b * t;
        w[1] = b * u;
    } else {
        w[8] = -b * t;
        w[3] = -b * u;
    }
    while (phase >= 1.0f) phase = phase - 1.0f;
    for (s32 i = 0; i < n && i < 10; ++i) {
        u8* x = list[i];
        if (!x) continue;
        setf(x, 0x1c, w[i]);
        setf(x, 0x10, 0.0f);
        eval_time(x, clip_len(x) * phase);
    }
}

// @gow2 002147a8  (GOW1 anim_channel_blend 0x122bc0) a channel's blend tracks: smooth the wanted speed f into +0x54
// (flags 0x400e00), then run every enabled track (+0x14 bit 0x20, not 0x10 / 0x80) whose kind the flags ask for.
// Returns the speed blend's pick or -1
s32 anim_channel_blend2(u8* ch, f32 a, f32 b, f32 c, f32 d, f32 e, f32 f, f32 g, u32 flags) {
    be<s32> result = -1;
    const bool speeds = (flags & 0x400e00u) != 0;
    if (speeds) {
        const f32 s = getf(ch, 0x54);
        setf(ch, 0x54, std::fmaf(f - s, pc_ease2(0.075f), s));
    }
    s32 any = 0;
    u8* end = ch + 0x14;
    for (u8* t = node(fld<be<u32>>(ch, 0x18)); t != end; t = node(fld<be<u32>>(t, 4))) {
        const u32 tf = fld<be<u32>>(t, 0x14);
        if (!(tf & 0x20)) continue;
        const u32 k = tf & 0x1ec0e90u;
        if (!(flags & k) || (tf & 0x90)) continue;
        switch (k) {
        case 0x800:
        case 0x400000: any = anim_track_blend_line2(ch, t, a, f, g, any); break;
        case 0x200: any = anim_track_blend_speed2(ch, t, a, c, f, g, any, &result); break;
        case 0x400: {
            u8* e0 = first_eval(t);
            const f32 w = e0 ? getf(e0, 0x24) : 0.0f;
            any = anim_track_blend_4way2(ch, t, a, b, f, g, any, w >= 0.0f ? 1 : 0);
            break;
        }
        case 0x40000:
        case 0x80000:
            if (tf & 8) anim_track_blend_xy2(ch, t, d, e);
            else anim_track_blend_xy2(ch, t, a, b);
            break;
        case 0x200000: anim_track_blend_aim2(ch, t, a, b); break;
        case 0x800000: anim_track_blend_8way2(ch, t, a, b, f, g); break;
        case 0x1000000: anim_track_blend_10way2(ch, t, a, b, f, g); break;
        default: break;
        }
    }
    if (speeds && !any) setf(ch, 0x50, 0.0f);
    return result;
}

// @gow2 0020e824  (GOW1 anim_player_blend 0x117318) blend every channel of an animation player that takes blends
// (channel slot 9); returns the last speed pick that was not -1
s32 anim_player_blend2(u8* player, f32 a, f32 b, f32 c, f32 d, f32 e, f32 f, f32 g, u32 flags) {
    s32 result = -1;
    u8* head = player + 0x20;
    for (u32 link = fld<be<u32>>(head, 0); ptr<u8>(link) != head; link = fld<be<u32>>(ptr<u8>(link), 0)) {
        u8* ch = node(link);
        if (!vcall<s32>(ch, 9)) continue;
        const s32 r = anim_channel_blend2(ch, a, b, c, d, e, f, g, flags);
        if (r != -1) result = r;
    }
    return result;
}

}  // namespace gowc::engine
