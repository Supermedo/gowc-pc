// SuperMedo God of War Collection PC - decompiled GOW2: a creature's stance (its +0x3b0; GOW1 stance_speed.cpp
// stance_frame 0xbc474, reworked: GOW2's stance picks its states through the creature and plays them as hit volume
// set entries). The stance: +0x88 the creature, +0x8c its state table (8 bytes a state: +0 flags (4: run at once),
// +2 the state after it, +4 a key -> state remap list of byte pairs ending in 0xff), +0x90 the animation player, +0x94
// a ring of more players ({next, prev, player}; a player's +0x38 its clip, -1 none), +0x9c the current state's entry,
// +0xa0 the clip, +0xa4 the state's speed, +0xa8, +0xac the clip's eval (+0xcc nonzero: there is one; 1: the speed
// follows the wanted one), +0xce the state asked for last, +0xd0 the current state, +0xd2 the wanted one, +0xd4 the
// one asked for this frame, +0xd8 / +0xdc, +0xe2 the creature's answer buffer, +0xf4 / +0xf8 / +0xfc a pending blend
// (two values and its flags).
#include "gow1/engine/object.h"

namespace gowc::engine {
void anim_player_clip_rate2(f32 rate, Obj* anim, u32 idx);   // 0x20e3ec (anim_clip_evals2.cpp)
void anim_player_seek_clip2(u8* player, u32 idx, f32 t);     // 0x20f140 (anim_clip_evals2.cpp)
s32 anim_player_blend2(u8* player, f32 a, f32 b, f32 c, f32 d, f32 e, f32 f, f32 g, u32 flags);   // 0x20e824 (anim_blend2.cpp)
}

namespace gowc::game {
void hit_volumes_set2(f32 t, void* hv, u8* set, u32 now);   // 0xec2e0 (reactive2.cpp)

namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
be<f32>& f(void* base, u32 off) { return at<be<f32>>(base, off); }
be<u16>& h16(void* base, u32 off) { return at<be<u16>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }
// an eval's clip length (+0x3c its clip, +0x14 the length; none: 0)
f32 eval_len(u8* ev) {
    const u32 clip = w(ev, 0x3c);
    return clip ? f32(f(p8(clip), 0x14)) : 0.0f;
}
// every player of the stance (its own, then the ring's) blended
s32 blend_all(u8* s, f32 b, f32 c, f32 d, f32 e, f32 ff, f32 g, f32 h, u32 flags) {
    s32 r = engine::anim_player_blend2(p8(w(s, 0x90)), b, c, d, e, ff, g, h, flags);
    u8* head = s + 0x94;
    for (u8* n = p8(w(head, 0)); n != head; n = p8(w(n, 0))) engine::anim_player_blend2(p8(w(n, 8)), b, c, d, e, ff, g, h, flags);
    return r;
}
}  // namespace

// @gow2 000ce294  a state remapped by the list (byte pairs {key, state}, 0xff ends it): the key's state, else the key
s32 stance_remap2(u32 key, const u8* list) {
    key &= 0xff;
    for (; list[0] != 0xff; list += 2)
        if (list[0] == key) return list[1];
    return s32(key);
}

// @gow2 000ce364  the stance's clip (+0xa0) given the rate `rate` on its player and on the ring's players (those
// with a clip)
void stance_rate2(u8* s, f32 rate) {
    engine::anim_player_clip_rate2(rate, ptr<engine::Obj>(u32(w(s, 0x90))), w(s, 0xa0));
    u8* head = s + 0x94;
    for (u8* n = p8(w(head, 0)); n != head; n = p8(w(n, 0))) {
        u8* pl = p8(w(n, 8));
        const s32 clip = s32(u32(w(pl, 0x38)));
        if (clip != -1) engine::anim_player_clip_rate2(rate, ptr<engine::Obj>(addr_of(pl)), u32(clip));
    }
}

// @gow2 000cea68  (GOW1 stance_seek 0xbb878) the stance's clip seeked to `frac` of its length (with an eval) on its
// player and the ring's
void stance_seek2(u8* s, f32 frac) {
    if (!u16(h16(s, 0xcc))) return;
    const f32 t = eval_len(p8(w(s, 0xac))) * frac;
    engine::anim_player_seek_clip2(p8(w(s, 0x90)), w(s, 0xa0), t);
    u8* head = s + 0x94;
    for (u8* n = p8(w(head, 0)); n != head; n = p8(w(n, 0))) {
        u8* pl = p8(w(n, 8));
        const s32 clip = s32(u32(w(pl, 0x38)));
        if (clip != -1) engine::anim_player_seek_clip2(pl, u32(clip), t);
    }
}

// @gow2 000ce9fc  a pending blend (+0xfc its flags) run once on the player: (+0xf4, +0xf8, 0, +0xf4, +0xf8, 1, 1)
void stance_pending_blend2(u8* s) {
    const u32 flags = w(s, 0xfc);
    if (!flags) return;
    const f32 a = f(s, 0xf4), b = f(s, 0xf8);
    engine::anim_player_blend2(p8(w(s, 0x90)), a, b, 0.0f, a, b, 1.0f, 1.0f, flags);
    w(s, 0xfc) = 0u;
}

// @gow2 000cedd0  (GOW1 stance_frame 0xbc474) the stance's frame. Without `on`: no state. Otherwise the clip's point
// (its eval's time over its length); seeked by `seek` (0..1; then rate 0), or (a speed-following clip) played at the
// rate the wanted speed `g` asks for (the clip's +0x10 distance over its length; none: 1). Once the state's speed
// (+0xa4) is at most the point, a wanted state (+0xd2) is taken: asked for again this frame (+0xd4) it restarts; the
// current one moves on to its next (entry +2) when the clip played to its end; another (remapped by the current entry's
// list) is asked for. The creature (slot 35) answers with a hit volume set entry, started at once on its set (at the
// point when it was asked for again, else 0) with the state's speed 1 for flag 4. Then every player's blends (b..h,
// flags 0x1e80e00) and a pending one. Returns the state's distance this frame (the clip's length times its speed;
// 0 with +0xa8, no eval or not `on`)
f32 stance_frame2(u8* s, f32 seek, f32 b, f32 c, f32 d, f32 e, f32 ff, f32 g, f32 h, s32 on) {
    if (!on) {
        w(s, 0x9c) = 0u;
        h16(s, 0xd2) = 0xffff;
        w(s, 0xa4) = 0u;
        h16(s, 0xd0) = 0xffff;
    } else {
        f32 point = 0.0f;
        const s16 has = s16(u16(h16(s, 0xcc)));
        if (has != 0 && u32(w(s, 0xac))) {
            u8* ev = p8(w(s, 0xac));
            point = f32(f(ev, 0xc)) / eval_len(ev);
        }
        if (seek >= 0.0f) {
            stance_seek2(s, seek);
            stance_rate2(s, 0.0f);
        } else if (has == 1) {
            u8* clip = p8(w(p8(w(s, 0xac)), 0x3c));
            const f32 dist = f(clip, 0x10);
            if (dist > 0.0f) stance_rate2(s, g / (dist / f32(f(clip, 0x14))));
            else stance_rate2(s, 1.0f);
        }
        const u16 want = h16(s, 0xd2);
        if (f32(f(s, 0xa4)) <= point && want != 0xffff) {
            const bool again = want == u16(h16(s, 0xd4));
            if (again) h16(s, 0xd0) = 0xffff;
            u8* got = nullptr;
            bool asked = false;
            f32 start = point;
            if (u16(h16(s, 0xd0)) == want) {
                u8* cur = p8(w(s, 0x9c));
                if (cur && u16(h16(cur, 2)) != 0xffff && point >= 1.0f) {
                    h16(s, 0xce) = want;
                    start = 0.0f;
                    got = engine::vcall<u8*>(p8(w(s, 0x88)), 35, s + 0xe2, u32(u16(h16(cur, 2))));
                    h16(s, 0xd0) = h16(p8(w(s, 0x9c)), 2);
                    asked = true;
                }
            } else if (u16(h16(s, 0xce)) != want) {
                u32 st = want;
                if (u8* cur = p8(w(s, 0x9c)))
                    if (const u32 list = w(cur, 4)) {
                        st = u32(stance_remap2(want, p8(list)));
                        h16(s, 0xd2) = u16(st);
                    }
                got = engine::vcall<u8*>(p8(w(s, 0x88)), 35, s + 0xe2, st & 0xffff);
                h16(s, 0xd0) = h16(s, 0xd2);
                f(s, 0xdc) = f(s, 0xd8);
                h16(s, 0xce) = 0xffff;
                asked = true;
            }
            if (asked && got) {
                u8* entry = p8(w(s, 0x8c) + u32(u16(h16(s, 0xd0))) * 8);
                w(s, 0x9c) = addr_of(entry);
                f(s, 0xa4) = (u16(h16(entry, 0)) & 4) ? 1.0f : 0.0f;
                hit_volumes_set2(again ? start : 0.0f, p8(w(p8(w(s, 0x88)), 0x1c0)), got, 1);
            }
        }
    }
    blend_all(s, b, c, d, e, ff, g, h, 0x1e80e00u);
    stance_pending_blend2(s);
    h16(s, 0xd4) = 0xffff;
    if (u32(w(s, 0xa8)) || !u32(w(s, 0xac)) || !on) return 0.0f;
    return eval_len(p8(w(s, 0xac))) * f32(f(s, 0xa4));
}

}  // namespace gowc::game
