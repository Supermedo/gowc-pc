// SuperMedo God of War Collection PC - decompiled GOW2: an animation player's live evals of one clip, per channel
// (GOW1 anim_clip_evals.cpp / stance_speed.cpp, with GOW2's record: a group's clip offsets at +0x34, not +0x30,
// and a clip's length at +0x14, not +0x1c). Listed (0x212b7c, the layer's channel 0x20f01c), given a rate
// (0x212e20, every channel 0x20e3ec) and restarted at a time (0x215234, every channel 0x20f0b0). GOW1's tags put
// 0x20e3ec on its restart and 0x20f0b0 on its rate; in GOW2 the two are the other way round.
#include "gow1/engine/object.h"

namespace gowc::engine {

f32 class3_eval_dt2(u8* e);   // 0x2267d0 (class3_track2.cpp)

namespace {

template <typename T>
T& fld(u8* base, u32 off) { return *reinterpret_cast<T*>(base + off); }

u8* node(u32 link) { return link ? ptr<u8>(link - 4) : nullptr; }
u8* link_of(u8* n) { return n ? n + 4 : nullptr; }

// the clip `idx` names in the channel's record (+0xc; null when past the end or in a group with flag 0x20000);
// *group the blend group it is in (flag 0x20), else null
u8* channel_clip2(u8* ch, u32 idx, u8** group) {
    u8* rec = ptr<u8>(u32(fld<be<u32>>(ch, 0xc)));
    *group = nullptr;
    const u32 n = fld<be<u16>>(rec, 0x12);
    for (u32 k = 0; k < n; ++k) {
        u8* g = ptr<u8>(addr_of(rec) + u32(fld<be<u32>>(rec, 0x18 + k * 4)));
        const u32 cnt = fld<be<u32>>(g, 0xc);
        if (idx < cnt) {
            const u32 f = fld<be<u32>>(g, 8);
            if (f & 0x20000) return nullptr;
            if (f & 0x20) *group = g;
            return ptr<u8>(addr_of(g) + u32(fld<be<u32>>(g, 0x34 + idx * 4)));
        }
        idx -= cnt;
    }
    return nullptr;
}

bool eval_live(u8* e) { return (u32(fld<be<u32>>(e, 0x30)) & 0x90) == 0; }

// each live eval of the clip on the channel's tracks (+0x18; not those with flags 0x90): on a plain track the
// evals of that clip; on a blend track (0x20) of the clip's group all of them, when `blend_flag` is 0 or the
// track has it
template <class F>
void for_clip_evals(u8* ch, u32 idx, u32 blend_flag, F fn) {
    u8* group;
    u8* clip = channel_clip2(ch, idx, &group);
    for (u8* t = node(fld<be<u32>>(ch, 0x18)); link_of(t) != ch + 0x18; t = node(fld<be<u32>>(t, 4))) {
        const u32 tf = fld<be<u32>>(t, 0x14);
        if (tf & 0x90) continue;
        const bool blend = (tf & 0x20) != 0;
        if (blend && ((blend_flag && !(tf & blend_flag)) || ptr<u8>(u32(fld<be<u32>>(t, 0x20))) != group)) continue;
        for (u8* e = node(fld<be<u32>>(t, 0xc)); link_of(e) != t + 0xc; e = node(fld<be<u32>>(e, 4))) {
            if (!blend && ptr<u8>(u32(fld<be<u32>>(e, 0x3c))) != clip) continue;
            if (!eval_live(e)) continue;
            if (!fn(e)) return;
        }
    }
}

template <class F>
void each_channel(Obj* anim, F fn) {
    u8* head = reinterpret_cast<u8*>(anim) + 0x20;
    for (u32 l = fld<be<u32>>(head, 0); ptr<u8>(l) != head;) {
        u8* ch = node(l);
        l = fld<be<u32>>(ptr<u8>(l), 0);
        fn(ch);
    }
}

}  // namespace

// @gow2 00212b7c  (GOW1 anim_channel_clip_evals 0x1218a8) the channel's live evals of clip `idx` (on a blend track
// of its group: all of them) into out, at most max; their count
s32 anim_channel_clip_evals2(u8* ch, u32 idx, u32, bep<u8>* out, s32 max) {
    s32 n = 0;
    for_clip_evals(ch, idx, 0, [&](u8* e) {
        out[n++] = e;
        return n < max;
    });
    return n;
}

// @gow2 00212e20  the channel's live evals of clip `idx` (blend tracks: those of its group with flag 0x40000) given
// the rate `rate` (+0x10)
void anim_channel_clip_rate2(f32 rate, u8* ch, u32 idx) {
    for_clip_evals(ch, idx, 0x40000, [&](u8* e) {
        fld<be<f32>>(e, 0x10) = rate;
        return true;
    });
}

// @gow2 00215234  (GOW1 anim_channel_clip_start_at 0x1235a0) the channel's live evals of clip `idx` (blend tracks:
// those of its group with flag 0x40000) restarted at `t`: +0x54 the start time, +0x58 the clip, the time +0xc (held
// under the clip's length plus a frame)
void anim_channel_clip_start_at2(f32 t, u8* ch, u32 idx) {
    for_clip_evals(ch, idx, 0x40000, [&](u8* e) {
        u8* c = ptr<u8>(u32(fld<be<u32>>(e, 0x3c)));
        fld<be<f32>>(e, 0x54) = t;
        fld<be<u32>>(e, 0x58) = addr_of(c);
        const f32 len = c ? f32(fld<be<f32>>(c, 0x14)) : 0.0f;
        const f32 end = len + class3_eval_dt2(e);
        fld<be<f32>>(e, 0xc) = t < end ? t : end;
        return true;
    });
}

// @gow2 00214b18  (GOW1 anim_channel_seek_clip) the channel's live evals of clip `idx` (blend tracks: those of its
// group with flag 0x40000) seeked to `t` (held under the clip's length plus a frame)
void anim_channel_seek_clip2(u8* ch, u32 idx, f32 t) {
    for_clip_evals(ch, idx, 0x40000, [&](u8* e) {
        u8* c = ptr<u8>(u32(fld<be<u32>>(e, 0x3c)));
        const f32 len = c ? f32(fld<be<f32>>(c, 0x14)) : 0.0f;
        const f32 end = len + class3_eval_dt2(e);
        fld<be<f32>>(e, 0xc) = t < end ? t : end;
        return true;
    });
}

// @gow2 0020f01c  (GOW1 anim_player_clip_evals 0x117a58) the live evals of clip `idx` on the player's channel of
// `layer` (+0x2c; 0 when it has none)
s32 anim_player_clip_evals2(Obj* anim, u32 idx, u32 layer, bep<u8>* out, s32 max) {
    u8* head = reinterpret_cast<u8*>(anim) + 0x20;
    for (u32 l = fld<be<u32>>(head, 0); ptr<u8>(l) != head; l = fld<be<u32>>(ptr<u8>(l), 0)) {
        u8* ch = node(l);
        if (u32(fld<be<u32>>(ch, 0x2c)) == layer) return anim_channel_clip_evals2(ch, idx, layer, out, max);
    }
    return 0;
}

// @gow2 0020e3ec  every channel of the player: clip `idx` given the rate `rate`
void anim_player_clip_rate2(f32 rate, Obj* anim, u32 idx) {
    each_channel(anim, [&](u8* ch) { anim_channel_clip_rate2(rate, ch, idx); });
}

// @gow2 0020f0b0  every channel of the player: clip `idx` restarted at `t`
void anim_player_clip_start_at2(f32 t, Obj* anim, u32 idx) {
    each_channel(anim, [&](u8* ch) { anim_channel_clip_start_at2(t, ch, idx); });
}

// @gow2 0020f140  (GOW1 anim_player_seek_clip 0x117b7c) every channel of the player: clip `idx` seeked to `t`
void anim_player_seek_clip2(u8* player, u32 idx, f32 t) {
    each_channel(reinterpret_cast<Obj*>(player), [&](u8* ch) { anim_channel_seek_clip2(ch, idx, t); });
}

}  // namespace gowc::engine
