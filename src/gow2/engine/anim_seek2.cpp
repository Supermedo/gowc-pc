// SuperMedo God of War Collection PC - decompiled GOW2: an animation player's channels seeked, stepped and told their
// finished tracks. GOW1's code (foe/stance_speed.cpp anim_channel_seek_all 0x123304 / anim_channel_advance_all
// 0x12345c, engine/object.cpp anim_player_seek 0x117c8c, engine/world_class.cpp class3_channel_tell_done 0x120a38 /
// morph_channel_tell_done 0x37fccc, stance_speed.cpp anim_player_tell_done 0x117474) with GOW2's clip layout (the
// clip's length at +0x14, GOW1 +0x1c) and GOW2's class3 callees.
// Layout (see anim_blend2.cpp): the player's channel ring at +0x20 (nodes linked at +4); a channel's tracks in a ring at
// +0x18 (sentinel +0x14), a track's evals in a ring at +0xc (sentinel +8), its flags at +0x14; an eval's time at +0xc
// and its clip at +0x3c.
#include "gow1/engine/object.h"

namespace gowc::engine {

f32 class3_eval_dt2(u8* e);                               // 0x2267d0 (class3_track2.cpp)
void class3_track_blend_at2(u8* t, f32 start, f32 at);   // 0x2279f4 (class3_track2.cpp)

namespace {
template <typename T>
T& fld(u8* base, u32 off) { return *reinterpret_cast<T*>(base + off); }
u8* node(u32 link) { return link ? ptr<u8>(link - 4) : nullptr; }
u32 link_of(u8* n) { return n ? addr_of(n) + 4 : 0u; }
f32 getf(u8* o, u32 off) { return fld<be<f32>>(o, off); }
void setf(u8* o, u32 off, f32 v) { fld<be<f32>>(o, off) = v; }
f32 clip_len(u8* e) { u8* c = ptr<u8>(u32(fld<be<u32>>(e, 0x3c))); return c ? getf(c, 0x14) : 0.0f; }
}  // namespace

// @gow2 00214f98  (GOW1 anim_channel_seek_all 0x123304) every eval of the channel's tracks (blend tracks only when bit
// 0x40000 is set) seeked to `t` (held under its clip's length plus a frame), with `t` and the clip noted at +0x54 / +0x58
void anim_channel_seek_all2(u8* ch, f32 t) {
    u8* end = ch + 0x14;
    for (u8* tr = node(fld<be<u32>>(ch, 0x18)); tr != end; tr = node(fld<be<u32>>(tr, 4))) {
        const u32 tf = fld<be<u32>>(tr, 0x14);
        if ((tf & 0x20) && !(tf & 0x40000)) continue;
        u8* eend = tr + 8;
        for (u8* e = node(fld<be<u32>>(tr, 0xc)); e != eend; e = node(fld<be<u32>>(e, 4))) {
            setf(e, 0x54, t);
            fld<be<u32>>(e, 0x58) = u32(fld<be<u32>>(e, 0x3c));
            const f32 stop = clip_len(e) + class3_eval_dt2(e);
            setf(e, 0xc, t >= stop ? stop : t);
        }
    }
}

// @gow2 002150f0  (GOW1 anim_channel_advance_all 0x12345c) every eval of every track of the channel moved on by `dt`
// (held under its clip's length plus a frame)
void anim_channel_advance_all2(f32 dt, u8* ch) {
    u8* end = ch + 0x14;
    for (u8* tr = node(fld<be<u32>>(ch, 0x18)); tr != end; tr = node(fld<be<u32>>(tr, 4))) {
        u8* eend = tr + 8;
        for (u8* e = node(fld<be<u32>>(tr, 0xc)); e != eend; e = node(fld<be<u32>>(e, 4))) {
            f32 t = dt + getf(e, 0xc);
            const f32 stop = clip_len(e) + class3_eval_dt2(e);
            if (!(t < stop)) t = stop;
            setf(e, 0xc, t);
        }
    }
}

// @gow2 0020f1d0  (GOW1 anim_player_seek 0x117c8c) every channel of the animation player seeked to `t`
void anim_player_seek2(Obj* anim, f32 t) {
    u8* head = reinterpret_cast<u8*>(anim) + 0x20;
    for (u8* n = ptr<u8>(u32(fld<be<u32>>(head, 0))); n != head; n = ptr<u8>(u32(fld<be<u32>>(n, 0))))
        anim_channel_seek_all2(n ? n - 4 : nullptr, t);
}

// @gow2 00211b84  (GOW1 class3_channel_tell_done 0x120a38) the channel's blend tracks (flag 0x20) told (a, b)
void class3_channel_tell_done2(u8* ch, f32 a, f32 b) {
    u8* head = ch + 0x18;
    for (u8* t = node(fld<be<u32>>(ch, 0x18)); link_of(t) != addr_of(head); t = node(fld<be<u32>>(t, 4)))
        if (u32(fld<be<u32>>(t, 0x14)) & 0x20) class3_track_blend_at2(t, a, b);
}

// @gow2 0020e980  (GOW1 anim_player_tell_done 0x117474) every channel of the animation player told (a, b)
void anim_player_tell_done2(Obj* anim, f32 a, f32 b) {
    u8* head = reinterpret_cast<u8*>(anim) + 0x20;
    for (u8* n = ptr<u8>(u32(fld<be<u32>>(head, 0))); n != head; n = ptr<u8>(u32(fld<be<u32>>(n, 0))))
        class3_channel_tell_done2(n ? n - 4 : nullptr, a, b);
}

// @gow2 004113b0  (GOW1 morph_channel_tell_done 0x37fccc) channel slot 13: class3_channel_tell_done2 unless held (+0x100)
void morph_channel_tell_done2(u8* ch, f32 a, f32 b) {
    if (u32(fld<be<u32>>(ch, 0x100)) == 0) class3_channel_tell_done2(ch, a, b);
}

}  // namespace gowc::engine
