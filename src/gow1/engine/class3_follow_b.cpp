// SuperMedo God of War Collection PC - decompiled GOW1: the class 3 kind-13 channel's update:
// a channel that follows a kind-12 morph channel (model_record.cpp's class3_mesh_follow_channel) hands that
// channel's weights to the evaluators of its marked track.
#include "gow1/engine/object.h"

namespace gowc::engine {

void class3_channel_remove_track(u8* ch, u8* track);   // world_class.cpp 0x11f820
u8* class3_alloc_kind(u8* ch, u32 kind);                // world_class.cpp 0x12180c
void class3_track_destruct(u8* t);                      // world_class.cpp
u32 class3_track_update(u8* t);                         // world_class.cpp 0x134f10
void* class3_track_make_eval_s16(void* track, u8* data, u32 mode);   // eval_owned_b.cpp 0x379808

using C3ChFn = void (*)();
#define C3K(f) reinterpret_cast<C3ChFn>(f)

namespace {

u32 word(const u8* p, u32 off) { return *reinterpret_cast<const be<u32>*>(p + off); }
f32 fword(const u8* p, u32 off) { return *reinterpret_cast<const be<f32>*>(p + off); }
void set_f(u8* p, u32 off, f32 v) { *reinterpret_cast<be<f32>*>(p + off) = v; }
// a list link (the object 4 bytes before it) as its object, null for none
u8* from_link(u32 link) { return link ? ptr<u8>(link - 4) : nullptr; }
// the link of an object (4 bytes in), as compared against a list head
u32 link_of(const u8* o) { return o ? addr_of(o) + 4 : 0; }

}  // namespace

// The kind-12 channel's weights (+0x80, one per evaluator) given to the evaluators of its first track marked
// 0x20 (+0x14): each evaluator's weight (+0x1c) set, its blend (+0x10) cleared and its time (+0xc) set to its
// owner's time (+0x3c -> +0x1c, else 0) plus its step, at most 0.
// @gow1 00136318
void class3_morph_weights_apply(u8* ch) {
    const u32 head = addr_of(ch) + 0x18;
    u8* t = from_link(word(ch, 0x18));
    for (;; t = from_link(word(t, 4))) {
        if (head == link_of(t)) return;
        if (word(t, 0x14) & 0x20) break;
    }
    const u32 evals = addr_of(t) + 0xc;
    const be<f32>* weight = reinterpret_cast<const be<f32>*>(ch + 0x80);
    for (u8* e = from_link(word(t, 0x10)); evals != link_of(e); e = from_link(word(e, 8))) {
        f32 base = 0.0f;
        const f32 w = *weight++;
        const u32 owner = word(e, 0x3c);
        set_f(e, 0x10, 0.0f);
        set_f(e, 0x1c, w);
        if (owner != 0) base = fword(ptr<u8>(owner), 0x1c);
        f32 time = base + class3_eval_dt(e);
        if (time > 0.0f) time = 0.0f;
        set_f(e, 0xc, time);
    }
}

// Channel slot 5 (update) of the kind-13 channel (table 0x4d43f8): tracks marked 0x10 (+0x14) removed, the
// others updated (their slot 3); then the followed channel (+0x6c) marked changed (+0x100) and given its
// weights.
// @gow1 00136844 @gow2-open 002291cc
void class3_follow_channel_update(u8* ch) {
    const u32 head = addr_of(ch) + 0x18;
    u8* t = from_link(word(ch, 0x18));
    while (head != link_of(t)) {
        if (word(t, 0x14) & 0x10) {
            u8* next = from_link(word(t, 4));
            class3_channel_remove_track(ch, t);
            t = next;
        } else {
            vcall<void>(t, 3);
            t = from_link(word(t, 4));
        }
    }
    u8* followed = ptr<u8>(word(ch, 0x6c));
    *reinterpret_cast<be<u32>*>(followed + 0x100) = 1;
    class3_morph_weights_apply(followed);
}

// The 16-bit integer track (vtable 0x4d4040: the base track's slots, 0x379808 its evaluator maker).
static const C3ChFn k_c3tr_4040[] = {C3K(class3_track_destruct), C3K(class3_track_destruct),
                                     C3K(class3_track_make_eval_s16), C3K(class3_track_update)};   // @gow1 004d4040
static const C3ChFn k_c3tr_4210_b[] = {C3K(class3_track_destruct), C3K(class3_track_destruct), nullptr,
                                       C3K(class3_track_update)};   // (the base 0x4d4210, set first)

// Channel slot 4 of the 0x4d4000 channels: a track of the channel's kind (+0x2c) over its value lists
// (+0x60, +0x64, +0x20, +0x24 copied to +0x28..+0x34), flags `flags`, vtable 0x4d4040.
// @gow1 00373eb0
void* class3_track_make_s16(void* chv, u32 flags) {
    auto* ch = static_cast<u8*>(chv);
    const u32 lists = word(ch, 0x20);
    u8* t = class3_alloc_kind(ch, word(ch, 0x2c));
    auto put = [t](u32 off, u32 v) { *reinterpret_cast<be<u32>*>(t + off) = v; };
    put(8, 0);
    put(4, 0);
    *reinterpret_cast<bep<const C3ChFn>*>(t) = k_c3tr_4210_b;
    put(0x10, addr_of(t) + 0xc);
    put(0xc, addr_of(t) + 0xc);
    put(0x18, 0);
    put(0x14, flags);
    put(0x24, addr_of(ch));
    put(0x1c, 0);
    *reinterpret_cast<bep<const C3ChFn>*>(t) = k_c3tr_4040;
    put(0x34, word(ch, 0x24));
    put(0x28, word(ch, 0x60));
    put(0x2c, word(ch, 0x64));
    put(0x30, lists);
    return t;
}

}  // namespace gowc::engine

