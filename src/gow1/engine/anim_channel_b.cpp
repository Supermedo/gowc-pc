// SuperMedo God of War Collection PC - decompiled GOW1: class 3 channel helpers that A's world_class.cpp
// and object.cpp call: the fade-in start of a toggled (additive) clip, the "source
// level" stamp of every evaluator, and the check that an animation player still plays clips out of a
// level's heap (the level queue waits before it frees that level).
//
// Layout (as in world_class.cpp): a channel keeps its tracks on a ring at +0x18 and a track its evaluators
// on a ring at +0xc; both link at +4, so an object is 4 bytes behind its link. An animation player keeps
// its channels on a ring at +0x20 (link at +4 of the channel). Evaluator: +0x20 weight, +0x24 weight speed,
// +0x30 flags (0x80 fading out, 0x10 ...), +0x3c the clip data it plays, +0x44 the level it came from.
// Track: +0x10 / +0x1c weights, +0x14 flags (0x20 shared, 0x40000 own copy), +0x20 / +0x24 weight / speed.
#include "gow1/engine/world_level.h"
#include "gow1/mem/heap.h"
#include "gow1/engine/object.h"

extern "C" gowc::be<gowc::f32> g_0052b750;   // the frame step (60ths)

namespace gowc::engine {

namespace {

u8* link_obj(u32 link) { return link ? reinterpret_cast<u8*>(uintptr_t(link - 4)) : nullptr; }
u32 obj_link(u8* o) { return o ? addr_of(o) + 4 : 0; }
u32 rd32(const u8* p) { return *reinterpret_cast<const be<u32>*>(p); }
f32 rdf(const u8* p) { return *reinterpret_cast<const be<f32>*>(p); }
void wrf(u8* p, f32 v) { *reinterpret_cast<be<f32>*>(p) = v; }

}  // namespace

// A clip of a toggled set starts again on a channel. data: the clip (+4 its blend time). If an evaluator
// already plays it:
//  - and it is not fading (flags 0x90 clear): it fades out over blend time x its weight and its weight
//    speed becomes -1/blend; the result is null;
//  - and it is fading: with keep == 0 the fade stops, its weight speed becomes +1/blend and it is the
//    result; with keep != 0 the search goes on.
// Nobody plays it: a new track opens (mode 0) with full weights (+0x10 / +0x1c = 1); with a blend time its
// evaluator starts at weight 0 rising at 1/blend.
// @gow1 0011ff60
u8* class3_channel_toggle_in(u8* ch, u8* data, s32 keep, u32 /*unused*/) {
    const f32 blend = rdf(data + 4);
    f32 speed = 0.0f;                       // -1/blend: the fade-out speed
    if (blend != 0.0f) speed = -1.0f / blend;
    const f32 rise = -speed;
    u8* head = ch + 0x18;
    for (u8* t = link_obj(rd32(head)); obj_link(t) != addr_of(head); t = link_obj(rd32(t + 4))) {
        u8* eh = t + 0xc;
        for (u8* e = link_obj(rd32(eh)); obj_link(e) != addr_of(eh); e = link_obj(rd32(e + 4))) {
            if (rd32(e + 0x3c) != addr_of(data)) continue;
            if (!(rd32(e + 0x30) & 0x90)) {
                class3_eval_fade_out(e, blend * rdf(e + 0x20));
                if (blend != 0.0f) wrf(e + 0x24, speed);
                return nullptr;
            }
            if (keep == 0) {
                class3_eval_fade_stop(e);
                if (blend != 0.0f) wrf(e + 0x24, rise);
                return e;
            }
        }
    }
    u8* e = static_cast<u8*>(class3_channel_open_track(ch, data, 0));
    if (blend != 0.0f) {
        wrf(e + 0x20, 0.0f);
        wrf(e + 0x24, -speed);
    }
    wrf(e + 0x10, 1.0f);
    wrf(e + 0x1c, 1.0f);
    return e;
}

// Every evaluator of the channel's tracks gets the level it came from (+0x44), except on tracks that are
// shared (flag 0x20) without an own copy (0x40000).
// @gow1 00120afc @gow2 00211c48
void class3_channel_set_source(u8* ch, u32 level) {
    u8* head = ch + 0x18;
    for (u8* t = link_obj(rd32(head)); obj_link(t) != addr_of(head); t = link_obj(rd32(t + 4))) {
        const u32 flags = rd32(t + 0x14);
        if ((flags & 0x20) && !(flags & 0x40000)) continue;
        u8* eh = t + 0xc;
        for (u8* e = link_obj(rd32(eh)); obj_link(e) != addr_of(eh); e = link_obj(rd32(e + 4)))
            *reinterpret_cast<be<u32>*>(e + 0x44) = level;
    }
}

// 1 when an evaluator of the channel plays clip data that lives in the level's heap (level +0x74).
// @gow1 00120bcc
u32 class3_channel_uses_heap(u8* ch, const u8* level) {
    u32 r = 0;
    u8* head = ch + 0x18;
    for (u8* t = link_obj(rd32(head)); obj_link(t) != addr_of(head); t = link_obj(rd32(t + 4))) {
        u8* eh = t + 0xc;
        for (u8* e = link_obj(rd32(eh)); obj_link(e) != addr_of(eh); e = link_obj(rd32(e + 4))) {
            const u32 clip = rd32(e + 0x3c);
            if (clip == 0) continue;
            const u32 heap = rd32(level + 0x74);
            if (heap == addr_of(mem::heap_of(clip))) r |= 1;
        }
    }
    return r;
}

// Every channel of an animation player: class3_channel_set_source.
// @gow1 00117740 @gow2 0020ec4c
void anim_player_set_source(u8* anim, u32 level) {
    u8* head = anim + 0x20;
    for (u8* n = (*reinterpret_cast<bep<u8>*>(head)).get(); n != head; n = (*reinterpret_cast<bep<u8>*>(n)).get())
        class3_channel_set_source(n ? n - 4 : nullptr, level);
}

// Nonzero when any channel of the animation player still plays clips out of the level's heap (the level
// queue then keeps the area loaded a frame longer).
// @gow1 001179c4 @gow2-open 0020ef88
u32 anim_player_uses_heap(u8* anim, const u8* level) {
    u32 r = 0;
    u8* head = anim + 0x20;
    for (u8* n = (*reinterpret_cast<bep<u8>*>(head)).get(); n != head; n = (*reinterpret_cast<bep<u8>*>(n)).get())
        r |= class3_channel_uses_heap(n ? n - 4 : nullptr, level);
    return r;
}

// ---- more class 3 channel / track / evaluator helpers and the animation player's loops over its
// channels (nothing in GOW1 calls these)

void* class3_channel_add_track(u8* ch, u32 flags);                   // 0x11f5a0 world_class.cpp
u8* class3_track_add_eval(u8* t, u8* clip, u32 mode, s32 key);       // 0x134800 world_class.cpp
u32 class3_channel_eval_count(u8* ch);                               // 0x11f6cc world_class.cpp

namespace {
template <class F>
void each_track(u8* ch, F f) {
    u8* head = ch + 0x18;
    for (u8* t = link_obj(rd32(head)); obj_link(t) != addr_of(head); t = link_obj(rd32(t + 4))) f(t);
}
template <class F>
void each_eval(u8* t, F f) {
    u8* head = t + 0xc;
    for (u8* e = link_obj(rd32(head)); obj_link(e) != addr_of(head); e = link_obj(rd32(e + 4))) f(e);
}
template <class F>
void each_channel(u8* anim, F f) {
    u8* head = anim + 0x20;
    for (u8* n = ptr<u8>(rd32(head)); n != head; n = ptr<u8>(rd32(n))) f(n ? n - 4 : nullptr);
}
}  // namespace

// @gow1 00120384 @gow2 002114cc  an evaluator for `clip` on the channel's first live track (flags 0x90 clear) sharing a
// bit with the clip's first word; none: a new track (flags 0x40)
u8* class3_channel_add_eval(u8* ch, u8* clip, u32 mode, s32 key) {
    u8* track = nullptr;
    u8* head = ch + 0x18;
    for (u8* t = link_obj(rd32(head)); obj_link(t) != addr_of(head); t = link_obj(rd32(t + 4))) {
        const u32 flags = rd32(t + 0x14);
        if ((flags & 0x90) == 0 && (flags & rd32(clip)) != 0) {
            track = t;
            break;
        }
    }
    if (track == nullptr) track = static_cast<u8*>(class3_channel_add_track(ch, 0x40));
    return class3_track_add_eval(track, clip, mode, key);
}

// @gow1 001205b4 @gow2 002115b4  every evaluator's weight factor +0x1c
void class3_channel_set_eval_factor(u8* ch, f32 v) {
    each_track(ch, [&](u8* t) { each_eval(t, [&](u8* e) { wrf(e + 0x1c, v); }); });
}

// @gow1 00120968 @gow2 0021196c  every evaluator's direction +0x10, except on shared tracks (flag 0x20) without their own
// copy (0x40000)
void class3_channel_set_direction(u8* ch, f32 dir) {
    each_track(ch, [&](u8* t) {
        const u32 flags = rd32(t + 0x14);
        if ((flags & 0x20) && !(flags & 0x40000)) return;
        each_eval(t, [&](u8* e) { wrf(e + 0x10, dir); });
    });
}

// @gow1 00120dfc @gow2 00212464  1: a shared track (flag 0x20) with a set bound (+0x18)
s32 class3_channel_has_shared_set(u8* ch) {
    u8* head = ch + 0x18;
    for (u8* t = link_obj(rd32(head)); obj_link(t) != addr_of(head); t = link_obj(rd32(t + 4)))
        if ((rd32(t + 0x14) & 0x20) && rd32(t + 0x18) != 0) return 1;
    return 0;
}

// @gow1 00133aac @gow2 0022623c  an evaluator fades out over `time`, its weight speed -1/time
void class3_eval_fade_out_over(u8* e, f32 time) {
    class3_eval_fade_out(e, time);
    wrf(e + 0x24, -1.0f / time);
}

// @gow1 00133b0c @gow2 00226370  an evaluator's weight speed 1/time
void class3_eval_fade_in_over(u8* e, f32 time) { wrf(e + 0x24, 1.0f / time); }

// @gow1 00134978 @gow2 002272f4  every evaluator of a track starts fading out over `time`
void class3_track_fade_out_evals(u8* t, f32 time) {
    each_eval(t, [&](u8* e) { class3_eval_fade_out(e, time); });
}

// @gow1 00134ce0  the track's bound clip's rate (+0x24 -> +0x14 -> +0x3c) per frame step
f32 class3_track_rate_per_step(u8* t) {
    const u32 bind = rd32(t + 0x24);
    const u32 clip = rd32(ptr<u8>(bind + 0x14));
    return rdf(ptr<u8>(clip + 0x3c)) * f32(g_0052b750);
}

// @gow1 001170d8  every channel's slot 2 (re-evaluate); the player's +0x2c bits cleared
void anim_player_reevaluate(u8* anim) {
    each_channel(anim, [&](u8* ch) { vcall<void>(ch, 2); });
    *reinterpret_cast<be<u32>*>(anim + 0x2c) = 0u;
}

// @gow1 00117274 @gow2 0020e780  1: some channel has a shared track with a set bound
s32 anim_player_has_shared_set(u8* anim) {
    u8* head = anim + 0x20;
    for (u8* n = ptr<u8>(rd32(head)); n != head; n = ptr<u8>(rd32(n)))
        if (class3_channel_has_shared_set(n ? n - 4 : nullptr)) return 1;
    return 0;
}

// @gow1 001176bc @gow2 0020ebc8  the evaluators of all channels
s32 anim_player_eval_count(u8* anim) {
    s32 n = 0;
    each_channel(anim, [&](u8* ch) { n += s32(class3_channel_eval_count(ch)); });
    return n;
}

// @gow1 00117844 @gow2-open 0020e36c @gow2 0020ed50  every channel's direction (0x120968)
void anim_player_set_direction(f32 dir, u8* anim) {
    each_channel(anim, [&](u8* ch) { class3_channel_set_direction(ch, dir); });
}

// @gow1 00117944 @gow2 0020ee50  every channel's evaluator weight factor (0x1205b4)
void anim_player_set_eval_factor(f32 v, u8* anim) {
    each_channel(anim, [&](u8* ch) { class3_channel_set_eval_factor(ch, v); });
}

}  // namespace gowc::engine

