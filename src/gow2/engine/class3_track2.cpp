// SuperMedo God of War Collection PC - decompiled GOW2: class 3's tracks and evaluators (GOW1 src/gow1/engine/world_class.cpp
// class3_track_make 0x373xxx / class3_track_make_eval 0x378c68.. / class3_eval_init 0x133eac / class3_eval_open 0x134024).
// GOW2's channel kinds index 17-pool arrays (+0x8c evaluators, +0xd0 tracks), its clip data keeps the start at +0x14
// and the length at +0x6c (GOW1 +0x1c / +0x70), and an evaluator's time step follows its owner's time-scale group.
#include <bit>
#include <cmath>
#include <cstring>

#include "gow2/engine/class3_level2.h"

#include "gow1/engine/model.h"
#include "gow1/engine/object.h"
#include "gow1/engine/world_level.h"
#include "gow1/mem/heap.h"
#include "gow1/render/video.h"
#include "sdk/cxxrt.h"

extern "C" {

// not decompiled yet (GOW2): track and evaluator slots (the vtables below)
#define C3P(a) void fn_##a();


C3P(00408744) C3P(00408ee8) C3P(0040abc0) C3P(0040bb08)

#undef C3P
extern gowc::be<gowc::f32> g_0056baf0;      // the frame step (60ths)
extern gowc::be<gowc::f32> g_0056bafc[];    // the time-scale groups' rates
extern gowc::be<gowc::u32> g_007f43f8;      // the scratch block's user (GOW1 0x6a2508)
}

namespace gowc::engine {
void class3_track_destruct2(u8* t);   // the tracks' slots 0 and 1 (below)
void mat3_mul_in_place(be<f32>* a, const be<f32>* b);   // 0x2b806c (src/engine/engine/object.cpp)
u32 anim_play_clip2(f32 blend, Obj* anim, u32 clip, be<u32>* out, u32 max, s32 a, s32 b);   // model2.cpp 0x20f384

using C3ChFn2 = void (*)();
#define C3K2(f) reinterpret_cast<C3ChFn2>(f)
u32 c3ev_entries(void* e);                     // src/engine/engine/class3_track.cpp
u32 class3_pose_track_update2(u8* t, PoseClipSet2* set);   // below
u32 c3ch_ret0(void*);
void engine_empty_slot();                      // engine_slots_b.cpp
void class3_eval_destruct2(u8* e);             // below
void owned_step_destruct2(u8* e);   // below
void owned_float_destruct2(u8* e);   // below
void owned_flag_destruct2(u8* e);   // below
void owned_s32_destruct2(u8* e);   // below
void owned_fixed_destruct2(u8* e);   // below
void owned_s16_destruct2(u8* e);   // below
void owned_step16_destruct2(u8* e);   // below
void morph_eval_destruct2(u8* e);              // below
void flag_eval_advance2(u8* e, f32 t0, f32 t1);   // 0x407fa0 (anim_flags2.cpp)
void float_eval_advance2(u8* e, f32 t0, f32 t1);  // 0x40b364 (anim_flags2.cpp)
void step_eval_advance2(u8* e, f32 t0, f32 t1);   // 0x40abc0 (anim_flags2.cpp)
void fixed_eval_advance2(u8* e, f32 t0, f32 t1);  // 0x40a41c (anim_flags2.cpp)
void s16_eval_advance2(u8* e, f32 t0, f32 t1);    // 0x408744 (anim_flags2.cpp)
void s32_eval_advance2(u8* e, f32 t0, f32 t1);    // 0x408ee8 (anim_flags2.cpp)
void step16_eval_advance2(u8* e, f32 t0, f32 t1); // 0x40bb08 (anim_flags2.cpp)
void morph_eval_advance2(u8* e, f32 t0, f32 t1);  // 0x22a150 (anim_pose2.cpp)
void pose_eval_advance2(u8* e, f32 t0, f32 t1);   // 0x2218e4 (anim_pose2.cpp)
void class3_eval_mark_data(u8* e);             // GOW1 world_class.cpp (closed)
void class3_eval_release_binds(u8* e);         // GOW1 world_class.cpp 0x133b1c (closed)

namespace {
Class3Level2* class3_level_of2(void* obj) {
    ObjClass* s = class_by_type(3);
    return static_cast<Class3Level2*>(static_cast<PooledServer*>(s->vt->slot_50(s, static_cast<ObjHdr*>(obj))));
}
mem::Pool* level_pool2(Class3Level2* l, u32 off) {
    return reinterpret_cast<bep<mem::Pool>*>(reinterpret_cast<u8*>(l) + off)->get();
}
u32 word(const u8* p, u32 off) { return *reinterpret_cast<const be<u32>*>(p + off); }
void set_word(u8* p, u32 off, u32 v) { *reinterpret_cast<be<u32>*>(p + off) = v; }
f32 flt(const u8* p, u32 off) { return *reinterpret_cast<const be<f32>*>(p + off); }
void set_flt(u8* p, u32 off, f32 v) { *reinterpret_cast<be<f32>*>(p + off) = v; }
void set_vt2(u8* o, const C3ChFn2* vt) { *reinterpret_cast<bep<const C3ChFn2>*>(o) = vt; }
}  // namespace

// @gow2 0024be88  an object's time step factor: an instance's own (+0x108) times its parents' (+0x18) while its
// flags (+0xf0) have 0x10, then times the frame step and the rate of the last one's time-scale group (+0xf2); an
// object that is no instance asks its owner (none: factor 1 and group `group`)
f32 obj_time_rate2(ObjHdr* o, s32 group) {
    u8* p = reinterpret_cast<u8*>(o);
    f32 scale;
    if (u16(*reinterpret_cast<be<u16>*>(p + 2)) != 1) {
        p = ptr<u8>(word(p, 0x18));
        if (!p) {
            scale = 1.0f;
            return scale * (f32(g_0056bafc[group]) * f32(g_0056baf0));
        }
    }
    scale = flt(p, 0x108);
    group = s16(u16(*reinterpret_cast<be<u16>*>(p + 0xf2)));
    while (u16(*reinterpret_cast<be<u16>*>(p + 0xf0)) & 0x10) {
        p = ptr<u8>(word(p, 0x18));
        if (!p) break;
        group = s16(u16(*reinterpret_cast<be<u16>*>(p + 0xf2)));
        scale *= flt(p, 0x108);
    }
    return scale * (f32(g_0056bafc[group]) * f32(g_0056baf0));
}

// @gow2 00212ae0  GOW1 class3_alloc_kind 0x12180c: a track of the channel's kind from its level's pools (+0xd0)
u8* class3_alloc_kind2(u8* ch, u32 kind) {
    Class3Level2* l = class3_level_of2(ptr<u8>(word(ch, 0x14)));
    if (!l->sized) class3_ensure_pools2(l);
    return static_cast<u8*>(mem::pool_alloc(level_pool2(l, 0xd0 + kind * 4)));
}

// @gow2 00227398  GOW1 class3_track_alloc_eval 0x134a1c: an evaluator of the channel's kind (slot 7) from +0x8c
u8* class3_track_alloc_eval2(u8* track) {
    u8* ch = ptr<u8>(word(track, 0x24));
    Class3Level2* l = class3_level_of2(ptr<u8>(word(ch, 0x14)));
    const u32 kind = vcall<u32>(ptr<u8>(word(track, 0x24)), 7);
    if (!l->sized) class3_ensure_pools2(l);
    return static_cast<u8*>(mem::pool_alloc(level_pool2(l, 0x8c + kind * 4)));
}

// @gow2 002264c4  GOW1 class3_eval_after_init 0x133c60: for a pose channel's (kind 0) evaluator its old binds go, then
// each object the clip names (u32s at +0x44, +0x40 of them: low half the channel's linked definition, high half
// the clip to start) is made, given to the player's owner, started and activated, and kept on the evaluator's list
void class3_eval_after_init2(u8* e, u8* data) {
    if (vcall<u32>(ptr<u8>(word(e, 0x50)), 7) != 0) return;
    class3_eval_release_binds(e);
    for (u32 i = 0; i < word(data, 0x40); ++i) {
        const u32 id = word(data, 0x44 + i * 4);
        auto* def = ptr<ObjHdr>(word(ptr<u8>(word(e, 0x50)), 0x30 + (id & 0xffff) * 4));
        ObjClass* c = class_by_type(u16(*reinterpret_cast<be<u16>*>(reinterpret_cast<u8*>(def) + 2)));
        ObjHdr* o = c->vt->create(c, reinterpret_cast<const ObjDef*>(def));
        u8* anim = ptr<u8>(word(ptr<u8>(word(e, 0x50)), 0x14));
        if (const u32 owner = word(anim, 0x18)) instance_add_child(ptr<Instance>(owner), reinterpret_cast<Obj*>(o));
        u8* sub = ptr<u8>(word(reinterpret_cast<u8*>(o), 0x60));
        if (sub) {
            anim_play_clip2(-1.0f, reinterpret_cast<Obj*>(sub), id >> 16, nullptr, 0, 1, 0);
            set_word(sub, 0x2c, 0);
        }
        ObjClass* oc = class_by_type(u16(*reinterpret_cast<be<u16>*>(reinterpret_cast<u8*>(o) + 2)));
        oc->vt->activate(oc, o);
        auto* n = static_cast<u8*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
        u8* ring = e + 0x48;
        set_word(n, 8, addr_of(o));
        set_word(n, 0, 0);
        const u32 old = word(ring, 0);
        set_word(n, 4, addr_of(ring));
        set_word(ring, 0, addr_of(n));
        set_word(n, 0, old);
        set_word(ptr<u8>(old), 4, addr_of(n));
    }
}

// @gow2 00405f2c  evaluator slot 6 (GOW1 class3_eval_needs_sample 0x373a00, GOW2's checks): does the weight `w` need a
// new sample? Never at weight 0; a dead (negative flags) evaluator, or one whose weight is unchanged, only while busy or
// kept (0x108); else when its flags or its time changed since the last sample, or the weight did
u32 class3_eval_needs_sample2(u8* e, f32 w) {
    const u32 flags = word(e, 0x30);
    if (w == 0.0f) return 0;
    if (s32(flags) < 0) return (flags & 0x108) != 0;
    if (word(e, 0x34) != flags) return 1;
    if (flt(e, 0xc) != flt(e, 0x14)) return 1;
    if (flt(e, 0x2c) == w) return (flags & 0x108) != 0;
    return 1;
}

// the evaluators' base vtable (GOW2 0x514ef0, GOW1 0x4d41e8)
void class3_eval_open2(u8* e);
const C3ChFn2 g_c3ev_514ef0_2[] = {C3K2(class3_eval_destruct2), C3K2(class3_eval_destruct2), C3K2(engine_empty_slot),
                                   C3K2(class3_eval_open2), sdk::pure_virtual_called, sdk::pure_virtual_called,
                                   C3K2(class3_eval_needs_sample2), C3K2(class3_eval_mark_data)};

// Evaluator destructor (every evaluator vtable's slots 0 and 1; GOW1 class3_eval_destruct, world_class.cpp): derived
// copies store their own vtable, then the base 0x514ef0; its binds released, its bind ring's nodes freed
// @gow2 00410a84 @gow2 004109f8 @gow2 0040c51c @gow2 0040c5b8 @gow2 0040c2ac @gow2 0040c348 @gow2 0040c3e4
// @gow2 0040c480 @gow2 0040c654 @gow2 0040c6f0 @gow2 0040c8c4 @gow2 0040c960 @gow2 0040c78c @gow2 0040c828
// @gow2 0040c9fc @gow2 0040ca98
void class3_eval_destruct2(u8* e) {
    set_vt2(e, g_c3ev_514ef0_2);
    class3_eval_release_binds(e);
    auto* head = reinterpret_cast<ObjLink*>(e + 0x48);
    for (ObjLink* n = head->next.get(); n != head;) {
        ObjLink* next = n->next.get();
        mem::pool_free(mem::g_heaps.pool_12, n);
        n = next;
    }
    head->prev = head;
    head->next = head;
}

// @gow2 00226714 @gow2 00226828  GOW1 class3_eval_init 0x133eac: an evaluator of clip `data` for channel `owner`
void class3_eval_init2(u8* e, u8* data, u8* owner) {
    set_word(e, 4, 0);
    set_word(e, 8, 0);
    set_vt2(e, g_c3ev_514ef0_2);
    u8* ring = e + 0x48;
    set_word(ring, 4, addr_of(ring));
    set_word(ring, 0, addr_of(ring));
    set_word(e, 0x44, 0);
    set_word(e, 0x50, addr_of(owner));
    set_word(e, 0x58, 0);
    set_word(e, 0x54, 0);
    set_flt(e, 0x10, flt(data, 0xc));
    set_word(e, 0x40, 0xffff);
    set_word(e, 0xc, 0);
    set_word(e, 0x30, word(data, 0));
    set_flt(e, 0x2c, 1.0f);
    set_flt(e, 0x1c, 1.0f);
    set_flt(e, 0x20, 1.0f);
    set_flt(e, 0x28, 1.0f);
    set_word(e, 0x38, 0);
    set_word(e, 0x24, 0);
    set_word(e, 0x3c, addr_of(data));
    class3_eval_after_init2(e, data);
    set_flt(e, 0x14, -flt(ptr<u8>(word(e, 0x3c)), 0x6c));
}

// @gow2 002267d0  GOW1 class3_eval_dt 0x133a14: this frame's step of an evaluator: its rate (+0x10) times the player's
// speed (+0x2c) and time rate (its time-scale group +0x2a)
f32 class3_eval_dt2(u8* e) {
    u8* anim = ptr<u8>(word(ptr<u8>(word(e, 0x50)), 0x14));
    const f32 rate = flt(e, 0x10);
    const f32 speed = flt(anim, 0x2c);
    const f32 t = obj_time_rate2(reinterpret_cast<ObjHdr*>(anim), s16(u16(*reinterpret_cast<be<u16>*>(anim + 0x2a))));
    return rate * (speed * t);
}

// @gow2 00214e48  (GOW1 class3_channel_seek 0x1231b4) every evaluator's time (+0xc) moved to `time`, at most its
// clip length (GOW2 +0x14 of the clip) plus its step; tracks that are done (0x20) skipped unless flagged 0x40000
void class3_channel_seek2(u8* ch, f32 time) {
    u8* head = ch + 0x18;
    for (u32 tn = word(head, 0); tn != addr_of(head); tn = word(ptr<u8>(tn), 0)) {
        u8* t = ptr<u8>(tn - 4);
        const u32 flags = word(t, 0x14);
        if ((flags & 0x20) && !(flags & 0x40000)) continue;
        u8* eh = t + 0xc;
        for (u32 en = word(eh, 0); en != addr_of(eh); en = word(ptr<u8>(en), 0)) {
            u8* e = ptr<u8>(en - 4);
            f32 len = 0.0f;   // TOC 0x53e57c
            if (u32 data = word(e, 0x3c)) len = flt(ptr<u8>(data), 0x14);
            const f32 end = len + class3_eval_dt2(e);
            set_flt(e, 0xc, (time < end) ? time : end);
        }
    }
}

// @gow2 002124f0  (GOW1 class3_channel_length 0x12146c) the longest clip (GOW2 length +0x14 of the clip) of any evaluator
f32 class3_channel_length2(u8* ch) {
    f32 longest = 0.0f;
    u8* head = ch + 0x18;
    for (u32 tn = word(head, 0); tn != addr_of(head); tn = word(ptr<u8>(tn), 0)) {
        u8* eh = ptr<u8>(tn - 4) + 0xc;
        for (u32 en = word(eh, 0); en != addr_of(eh); en = word(ptr<u8>(en), 0)) {
            f32 len = 0.0f;
            if (u32 data = word(ptr<u8>(en - 4), 0x3c)) len = flt(ptr<u8>(data), 0x14);
            if (!(len <= longest)) longest = len;
        }
    }
    return longest;
}

// @gow2 0020ea10  (GOW1 anim_player_length 0x117504) the longest clip any channel plays
f32 anim_player_length2(void* anim) {
    f32 longest = 0.0f;
    u8* head = static_cast<u8*>(anim) + 0x20;
    for (u32 n = word(head, 0); n != addr_of(head); n = word(ptr<u8>(n), 0)) {
        const f32 len = class3_channel_length2(ptr<u8>(n - 4));
        if (longest < len) longest = len;
    }
    return longest;
}

// @gow2 00211668  (GOW1 class3_channel_time 0x120668) the latest time (+0xc) of any of the channel's evaluators
f32 class3_channel_time2(u8* ch) {
    f32 latest = 0.0f;
    u8* head = ch + 0x18;
    for (u32 tn = word(head, 0); tn != addr_of(head); tn = word(ptr<u8>(tn), 0)) {
        u8* eh = ptr<u8>(tn - 4) + 0xc;
        for (u32 en = word(eh, 0); en != addr_of(eh); en = word(ptr<u8>(en), 0)) {
            const f32 at = flt(ptr<u8>(en - 4), 0xc);
            if (!(at <= latest)) latest = at;
        }
    }
    return latest;
}

// @gow2 0020f250  (GOW1 anim_player_time 0x117d9c) the latest time any channel of the player is at
f32 anim_player_time2(void* anim) {
    f32 latest = 0.0f;
    u8* head = static_cast<u8*>(anim) + 0x20;
    for (u32 n = word(head, 0); n != addr_of(head); n = word(ptr<u8>(n), 0)) {
        const f32 t = class3_channel_time2(ptr<u8>(n - 4));
        if (latest < t) latest = t;
    }
    return latest;
}

// @gow2 0020e36c  (GOW1 anim_player_seek 0x117c8c) every channel of the player (list +0x20) seeks to `time`
void anim_player_seek2(void* anim, f32 time) {
    u8* head = static_cast<u8*>(anim) + 0x20;
    for (u32 n = word(head, 0); n != addr_of(head); n = word(ptr<u8>(n), 0)) class3_channel_seek2(ptr<u8>(n - 4), time);
}

// @gow2 002268e4  evaluator slot 3 (GOW1 class3_eval_open 0x134024): its time set from the clip's start (+0x14) plus
// this frame's step (clamped to 0), or, reopening the clip it holds (+0x58), the earlier of its kept time (+0x54) and
// that; its end (-length +0x6c) and the clip's flags, keeping its own 0x08000090
void class3_eval_open2(u8* e) {
    const u32 data = word(e, 0x3c);
    if (word(e, 0x58) != data) {
        const f32 base = data ? flt(ptr<u8>(data), 0x14) : 0.0f;
        f32 t = base + class3_eval_dt2(e);
        if (!(t <= 0.0f)) t = 0.0f;   // (NaN too)
        set_flt(e, 0xc, t);
    } else {
        f32 t = flt(e, 0x54);
        const f32 base = data ? flt(ptr<u8>(data), 0x14) : 0.0f;
        const f32 s = base + class3_eval_dt2(e);
        if (!(t < s)) t = s;
        set_flt(e, 0xc, t);
    }
    u8* d = ptr<u8>(word(e, 0x3c));
    const u32 keep = word(e, 0x30) & 0x08000090;
    set_flt(e, 0x14, -flt(d, 0x6c));
    set_word(e, 0x30, word(d, 0) | keep);
}

namespace {
// the evaluators' vtables of the tracks below: each kind's plain one, then the one that owns its targets
const C3ChFn2 g_c3ev_514cf0_2[] = {C3K2(class3_eval_destruct2), C3K2(class3_eval_destruct2), C3K2(step_eval_advance2), C3K2(class3_eval_open2), C3K2(c3ev_entries), C3K2(c3ch_ret0), C3K2(class3_eval_needs_sample2), C3K2(class3_eval_mark_data)};   // GOW2 0x514cf0
const C3ChFn2 g_c3ev_514d18_2[] = {C3K2(owned_step_destruct2), C3K2(owned_step_destruct2), C3K2(step_eval_advance2), C3K2(class3_eval_open2), C3K2(c3ev_entries), C3K2(c3ch_ret0), C3K2(class3_eval_needs_sample2), C3K2(class3_eval_mark_data)};   // GOW2 0x514d18
const C3ChFn2 g_c3ev_514828_2[] = {C3K2(class3_eval_destruct2), C3K2(class3_eval_destruct2), C3K2(float_eval_advance2), C3K2(class3_eval_open2), C3K2(c3ev_entries), C3K2(c3ch_ret0), C3K2(class3_eval_needs_sample2), C3K2(class3_eval_mark_data)};   // GOW2 0x514828
const C3ChFn2 g_c3ev_514850_2[] = {C3K2(owned_float_destruct2), C3K2(owned_float_destruct2), C3K2(float_eval_advance2), C3K2(class3_eval_open2), C3K2(c3ev_entries), C3K2(c3ch_ret0), C3K2(class3_eval_needs_sample2), C3K2(class3_eval_mark_data)};   // GOW2 0x514850
const C3ChFn2 g_c3ev_514910_2[] = {C3K2(class3_eval_destruct2), C3K2(class3_eval_destruct2), C3K2(flag_eval_advance2), C3K2(class3_eval_open2), C3K2(c3ev_entries), C3K2(c3ch_ret0), C3K2(class3_eval_needs_sample2), C3K2(class3_eval_mark_data)};   // GOW2 0x514910
const C3ChFn2 g_c3ev_514938_2[] = {C3K2(owned_flag_destruct2), C3K2(owned_flag_destruct2), C3K2(flag_eval_advance2), C3K2(class3_eval_open2), C3K2(c3ev_entries), C3K2(c3ch_ret0), C3K2(class3_eval_needs_sample2), C3K2(class3_eval_mark_data)};   // GOW2 0x514938
const C3ChFn2 g_c3ev_5149f8_2[] = {C3K2(class3_eval_destruct2), C3K2(class3_eval_destruct2), C3K2(s32_eval_advance2), C3K2(class3_eval_open2), C3K2(c3ev_entries), C3K2(c3ch_ret0), C3K2(class3_eval_needs_sample2), C3K2(class3_eval_mark_data)};   // GOW2 0x5149f8
const C3ChFn2 g_c3ev_514a20_2[] = {C3K2(owned_s32_destruct2), C3K2(owned_s32_destruct2), C3K2(s32_eval_advance2), C3K2(class3_eval_open2), C3K2(c3ev_entries), C3K2(c3ch_ret0), C3K2(class3_eval_needs_sample2), C3K2(class3_eval_mark_data)};   // GOW2 0x514a20
const C3ChFn2 g_c3ev_514ae0_2[] = {C3K2(class3_eval_destruct2), C3K2(class3_eval_destruct2), C3K2(fixed_eval_advance2), C3K2(class3_eval_open2), C3K2(c3ev_entries), C3K2(c3ch_ret0), C3K2(class3_eval_needs_sample2), C3K2(class3_eval_mark_data)};   // GOW2 0x514ae0
const C3ChFn2 g_c3ev_514b08_2[] = {C3K2(owned_fixed_destruct2), C3K2(owned_fixed_destruct2), C3K2(fixed_eval_advance2), C3K2(class3_eval_open2), C3K2(c3ev_entries), C3K2(c3ch_ret0), C3K2(class3_eval_needs_sample2), C3K2(class3_eval_mark_data)};   // GOW2 0x514b08
const C3ChFn2 g_c3ev_514dd8_2[] = {C3K2(class3_eval_destruct2), C3K2(class3_eval_destruct2), C3K2(s16_eval_advance2), C3K2(class3_eval_open2), C3K2(c3ev_entries), C3K2(c3ch_ret0), C3K2(class3_eval_needs_sample2), C3K2(class3_eval_mark_data)};   // GOW2 0x514dd8
const C3ChFn2 g_c3ev_514e00_2[] = {C3K2(owned_s16_destruct2), C3K2(owned_s16_destruct2), C3K2(s16_eval_advance2), C3K2(class3_eval_open2), C3K2(c3ev_entries), C3K2(c3ch_ret0), C3K2(class3_eval_needs_sample2), C3K2(class3_eval_mark_data)};   // GOW2 0x514e00
const C3ChFn2 g_c3ev_514bc8_2[] = {C3K2(class3_eval_destruct2), C3K2(class3_eval_destruct2), C3K2(step16_eval_advance2), C3K2(class3_eval_open2), C3K2(c3ev_entries), C3K2(c3ch_ret0), C3K2(class3_eval_needs_sample2), C3K2(class3_eval_mark_data)};   // GOW2 0x514bc8
const C3ChFn2 g_c3ev_514bf0_2[] = {C3K2(owned_step16_destruct2), C3K2(owned_step16_destruct2), C3K2(step16_eval_advance2), C3K2(class3_eval_open2), C3K2(c3ev_entries), C3K2(c3ch_ret0), C3K2(class3_eval_needs_sample2), C3K2(class3_eval_mark_data)};   // GOW2 0x514bf0

// The owning evaluators' destructors (GOW1 eval_owned_b.cpp owned_destruct): the derived table,
// each owned block then the block list back to the level's sized pools (the 2-byte families size the list count x 2
// too, as GOW1), then the base table and the base destructor (inlined on the PS3). Both slots of each derived table
// are copies. Checked against the asm (the copies differ only in the two tables and the word size).
void owned_destruct2(u8* e, u32 size, const C3ChFn2* derived, const C3ChFn2* base) {
    set_vt2(e, derived);
    const u32* info = class3_sized_info2(ptr<u8>(word(ptr<u8>(word(e, 0x50)), 0x14)));
    const u32 n = word(e, 0x68);
    const u32 sizes = word(e, 0x60);
    auto pool = [&](u32 bytes) {
        const auto* iw = reinterpret_cast<const be<u32>*>(info);
        return ptr<bep<mem::Pool>>(u32(iw[5]))[bytes / u32(iw[0])].get();
    };
    const u32 bufs = word(e, 0x5c);
    for (u32 i = 0; i < n; ++i) mem::pool_free(pool(word(ptr<u8>(sizes), i * 4) * size), ptr<u8>(word(ptr<u8>(bufs), i * 4)));
    mem::pool_free(pool(n * size), ptr<u8>(word(e, 0x5c)));
    set_vt2(e, base);
    class3_eval_destruct2(e);
}
}  // namespace
// @gow2 0040d004 @gow2 0040edac  0x514d18 -> 0x514cf0
void owned_step_destruct2(u8* e) { owned_destruct2(e, 4, g_c3ev_514d18_2, g_c3ev_514cf0_2); }
// @gow2 0040ce88 @gow2 0040e898  0x514850 -> 0x514828
void owned_float_destruct2(u8* e) { owned_destruct2(e, 4, g_c3ev_514850_2, g_c3ev_514828_2); }
// @gow2 0040e53c @gow2 0040e1e0  0x514938 -> 0x514910
void owned_flag_destruct2(u8* e) { owned_destruct2(e, 4, g_c3ev_514938_2, g_c3ev_514910_2); }
// @gow2 0040e064 @gow2 0040dee8  0x514a20 -> 0x5149f8
void owned_s32_destruct2(u8* e) { owned_destruct2(e, 4, g_c3ev_514a20_2, g_c3ev_5149f8_2); }
// @gow2 0040eab4 @gow2 0040dd6c  0x514b08 -> 0x514ae0
void owned_fixed_destruct2(u8* e) { owned_destruct2(e, 4, g_c3ev_514b08_2, g_c3ev_514ae0_2); }
// @gow2 0040ef28 @gow2 0040d180  0x514e00 -> 0x514dd8
void owned_s16_destruct2(u8* e) { owned_destruct2(e, 2, g_c3ev_514e00_2, g_c3ev_514dd8_2); }
// @gow2 0040cd0c @gow2 0040ec30  0x514bf0 -> 0x514bc8
void owned_step16_destruct2(u8* e) { owned_destruct2(e, 2, g_c3ev_514bf0_2, g_c3ev_514bc8_2); }
namespace {

// GOW1 class3_track_make_eval_vt: mode 0 or bit 1: a plain evaluator bound to the track's targets (+0x28 / +0x2c,
// +0x30 / +0x34); bit 0 alone: one that owns its targets, a block per target from the sized pools (the track's
// +0x2c: per target its count); otherwise none
u8* class3_track_make_eval_vt2(u8* track, u8* data, u32 mode, const C3ChFn2* vt, const C3ChFn2* owned_vt) {
    if (mode == 0 || (mode & 2)) {
        u8* e = class3_track_alloc_eval2(track);
        const u32 t30 = word(track, 0x30);
        const u32 t34 = word(track, 0x34);
        class3_eval_init2(e, data, ptr<u8>(word(track, 0x24)));
        set_word(e, 0x5c, 0);
        set_word(e, 0x60, 0);
        set_vt2(e, vt);
        set_word(e, 0x64, t30);
        set_word(e, 0x68, t34);
        set_word(e, 0x6c, 0);
        set_word(e, 0x5c, word(track, 0x28));
        set_word(e, 0x60, word(track, 0x2c));
        return e;
    }
    if (!(mode & 1)) return nullptr;
    u8* e = class3_track_alloc_eval2(track);
    const u32 t30 = word(track, 0x30);
    const u32 t34 = word(track, 0x34);
    const u32 counts = word(track, 0x2c);
    class3_eval_init2(e, data, ptr<u8>(word(track, 0x24)));
    u8* ch = ptr<u8>(word(e, 0x50));
    set_word(e, 0x64, t30);
    set_vt2(e, vt);
    set_word(e, 0x68, t34);
    set_vt2(e, owned_vt);
    set_word(e, 0x60, 0);
    set_word(e, 0x6c, 0);
    set_word(e, 0x5c, 0);
    set_word(e, 0x60, counts);
    const u32* info = class3_sized_info2(ptr<u8>(word(ch, 0x14)));
    const u32 n = word(e, 0x68);
    auto sized = [&](u32 bytes) {
        auto* pools = ptr<bep<mem::Pool>>(u32(*reinterpret_cast<const be<u32>*>(info + 5)));
        return pools[bytes / u32(*reinterpret_cast<const be<u32>*>(info))].get();
    };
    set_word(e, 0x5c, addr_of(mem::pool_alloc(sized(n * 4))));
    for (u32 i = 0; i < n; ++i) {
        const u32 cnt = word(ptr<u8>(counts), i * 4);
        void* block = mem::pool_alloc(sized(cnt * 4));
        set_word(ptr<u8>(word(e, 0x5c)), i * 4, addr_of(block));
    }
    return e;
}
}  // namespace

// @gow2 0040968c  track slot 2 (GOW1 class3_track_make_eval_11 0x378c68's place) for vtables 0x514cf0 / 0x514d18
void* class3_track_make_eval_cf02(void* t, u8* data, u32 mode) {
    return class3_track_make_eval_vt2(static_cast<u8*>(t), data, mode, g_c3ev_514cf0_2, g_c3ev_514d18_2);
}
// @gow2 0040987c  the same for 0x514828 / 0x514850
void* class3_track_make_eval_8282(void* t, u8* data, u32 mode) {
    return class3_track_make_eval_vt2(static_cast<u8*>(t), data, mode, g_c3ev_514828_2, g_c3ev_514850_2);
}
// @gow2 00409c5c  the same for 0x514910 / 0x514938
void* class3_track_make_eval_9102(void* t, u8* data, u32 mode) {
    return class3_track_make_eval_vt2(static_cast<u8*>(t), data, mode, g_c3ev_514910_2, g_c3ev_514938_2);
}
// @gow2 00409e4c  the same for 0x5149f8 / 0x514a20
void* class3_track_make_eval_9f82(void* t, u8* data, u32 mode) {
    return class3_track_make_eval_vt2(static_cast<u8*>(t), data, mode, g_c3ev_5149f8_2, g_c3ev_514a20_2);
}
// @gow2 0040a03c  the same for 0x514ae0 / 0x514b08
void* class3_track_make_eval_ae02(void* t, u8* data, u32 mode) {
    return class3_track_make_eval_vt2(static_cast<u8*>(t), data, mode, g_c3ev_514ae0_2, g_c3ev_514b08_2);
}
// @gow2 0040a22c  GOW1 class3_track_make_eval 0x379048's place, for 0x514dd8 / 0x514e00
void* class3_track_make_eval_dd82(void* t, u8* data, u32 mode) {
    return class3_track_make_eval_vt2(static_cast<u8*>(t), data, mode, g_c3ev_514dd8_2, g_c3ev_514e00_2);
}
// @gow2 00409a6c  the same for 0x514bc8 / 0x514bf0
void* class3_track_make_eval_bc82(void* t, u8* data, u32 mode) {
    return class3_track_make_eval_vt2(static_cast<u8*>(t), data, mode, g_c3ev_514bc8_2, g_c3ev_514bf0_2);
}

u32 class3_track_update2(u8* t);   // 0x227880 (below)
u32 morph_track_update2(u8* t);    // 0x228fb4 (below)
void morph_eval_open2(u8* e);      // 0x228bd0 (below)
u32 morph_eval_needs_sample2(u8* e, f32 w);   // 0x4113e4 (below)
void morph_eval_mark_data2(u8* e);   // 0x2292dc (below)

namespace {
// the tracks' vtables: the base one (GOW2 0x514f18, GOW1 0x4d4210), then one per channel kind
const C3ChFn2 g_c3tr_514f18_2[] = {C3K2(class3_track_destruct2), C3K2(class3_track_destruct2), sdk::pure_virtual_called, C3K2(class3_track_update2)};
const C3ChFn2 g_c3tr_5149e0_2[] = {C3K2(class3_track_destruct2), C3K2(class3_track_destruct2), C3K2(class3_track_make_eval_9f82), C3K2(class3_track_update2)};   // GOW2 0x5149e0
const C3ChFn2 g_c3tr_514dc0_2[] = {C3K2(class3_track_destruct2), C3K2(class3_track_destruct2), C3K2(class3_track_make_eval_dd82), C3K2(class3_track_update2)};   // GOW2 0x514dc0
const C3ChFn2 g_c3tr_5148f8_2[] = {C3K2(class3_track_destruct2), C3K2(class3_track_destruct2), C3K2(class3_track_make_eval_9102), C3K2(class3_track_update2)};   // GOW2 0x5148f8
const C3ChFn2 g_c3tr_514bb0_2[] = {C3K2(class3_track_destruct2), C3K2(class3_track_destruct2), C3K2(class3_track_make_eval_bc82), C3K2(class3_track_update2)};   // GOW2 0x514bb0
const C3ChFn2 g_c3tr_514810_2[] = {C3K2(class3_track_destruct2), C3K2(class3_track_destruct2), C3K2(class3_track_make_eval_8282), C3K2(class3_track_update2)};   // GOW2 0x514810
const C3ChFn2 g_c3tr_514cd8_2[] = {C3K2(class3_track_destruct2), C3K2(class3_track_destruct2), C3K2(class3_track_make_eval_cf02), C3K2(class3_track_update2)};   // GOW2 0x514cd8
const C3ChFn2 g_c3tr_514ac8_2[] = {C3K2(class3_track_destruct2), C3K2(class3_track_destruct2), C3K2(class3_track_make_eval_ae02), C3K2(class3_track_update2)};   // GOW2 0x514ac8

// GOW1 class3_track_make (not addressed): a track of the channel's kind with flags `flags`, bound to the channel's
// targets (+0x60 / +0x64) and slots (+0x20 / +0x24), vtable `vt`
u8* class3_track_make2(u8* ch, u32 flags, const C3ChFn2* vt) {
    const u32 first = word(ch, 0x20);
    u8* t = class3_alloc_kind2(ch, word(ch, 0x2c));
    set_word(t, 8, 0);
    set_word(t, 4, 0);
    set_vt2(t, g_c3tr_514f18_2);
    u8* ring = t + 0xc;
    set_word(ring, 4, addr_of(ring));
    set_word(ring, 0, addr_of(ring));
    set_word(t, 0x14, flags);
    set_word(t, 0x20, 0);
    set_word(t, 0x24, addr_of(ch));
    set_word(t, 0x1c, 0);
    set_word(t, 0x18, 0);
    set_vt2(t, vt);
    set_word(t, 0x34, word(ch, 0x24));
    set_word(t, 0x28, word(ch, 0x60));
    set_word(t, 0x2c, word(ch, 0x64));
    set_word(t, 0x30, first);
    return t;
}
}  // namespace

// @gow2 004059b4  channel slot 4 (GOW1 class3_track_make_4 0x373dec's place): a track with vtable 0x5149e0
void* class3_track_make_9e02(void* ch, u32 flags) { return class3_track_make2(static_cast<u8*>(ch), flags, g_c3tr_5149e0_2); }
// @gow2 00405a7c  the same, vtable 0x514dc0
void* class3_track_make_dc02(void* ch, u32 flags) { return class3_track_make2(static_cast<u8*>(ch), flags, g_c3tr_514dc0_2); }
// @gow2 00405b44  the same, vtable 0x5148f8
void* class3_track_make_8f82(void* ch, u32 flags) { return class3_track_make2(static_cast<u8*>(ch), flags, g_c3tr_5148f8_2); }
// @gow2 00405c0c  the same, vtable 0x514bb0
void* class3_track_make_bb02(void* ch, u32 flags) { return class3_track_make2(static_cast<u8*>(ch), flags, g_c3tr_514bb0_2); }
// @gow2 00405cd4  the same, vtable 0x514810
void* class3_track_make_8102(void* ch, u32 flags) { return class3_track_make2(static_cast<u8*>(ch), flags, g_c3tr_514810_2); }
// @gow2 00405d9c  the same, vtable 0x514cd8
void* class3_track_make_cd82(void* ch, u32 flags) { return class3_track_make2(static_cast<u8*>(ch), flags, g_c3tr_514cd8_2); }
// @gow2 00405e64  the same, vtable 0x514ac8
void* class3_track_make_ac82(void* ch, u32 flags) { return class3_track_make2(static_cast<u8*>(ch), flags, g_c3tr_514ac8_2); }

mem::Pool* class3_sized_pool2(u8* anim, u32 bytes);   // class3_player2.cpp

// the morph evaluator (GOW1 k_c3ev_4490)
const C3ChFn2 g_c3ev_515198_2[] = {C3K2(morph_eval_destruct2), C3K2(morph_eval_destruct2), C3K2(morph_eval_advance2), C3K2(morph_eval_open2),
                                   C3K2(c3ev_entries), C3K2(c3ch_ret0), C3K2(morph_eval_needs_sample2), C3K2(morph_eval_mark_data2)};   // GOW2 0x515198

// @gow2 00411870 @gow2 00411c7c  (GOW1 morph_eval_destruct 0x380228 / 0x380634) the morph evaluator's: its blocks back
// to the sized pools of its channel's (+0x50 +0x14) level: +0x74 (+0x78 halfwords), each target's (+0x5c[i], +0x60[i]
// words; +0x68 of them) and the +0x5c table itself; then the evaluator base
void morph_eval_destruct2(u8* e) {
    set_vt2(e, g_c3ev_515198_2);
    const u32* info = class3_sized_info2(ptr<u8>(word(ptr<u8>(word(e, 0x50)), 0x14)));
    const u32 stride = *reinterpret_cast<const be<u32>*>(info);
    auto pool = [info, stride](u32 bytes) {
        return ptr<mem::Pool>(*ptr<be<u32>>(u32(*reinterpret_cast<const be<u32>*>(info + 5)) + (bytes / stride) * 4));
    };
    mem::pool_free(pool(word(e, 0x78) * 2), ptr<u8>(word(e, 0x74)));
    const u32 n = word(e, 0x68);
    const u32 sizes = word(e, 0x60);
    const u32 blocks = word(e, 0x5c);
    for (u32 i = 0; i < n; ++i)
        mem::pool_free(pool(*ptr<be<u32>>(sizes + i * 4) * 4), ptr<u8>(*ptr<be<u32>>(blocks + i * 4)));
    mem::pool_free(pool(n * 4), ptr<u8>(word(e, 0x5c)));
    class3_eval_destruct2(e);
}


// @gow2 004116a4  GOW1 morph_track_make_eval 0x37ffbc (track slot 2): a morph evaluator for `data`: one delta buffer
// per list (+0x5c, sized by the track's value counts +0x60), the clip's first morph list (+0x64), the list count
// (+0x68), the first item (+0x6c, 1), the rest tables (+0x70) and a mask block (+0x74, +0x78 halfwords)
void* morph_track_make_eval2(void* tv, u8* data, u32) {
    u8* track = static_cast<u8*>(tv);
    u8* e = class3_track_alloc_eval2(track);
    u8* ch = ptr<u8>(word(track, 0x24));
    const u32 lists = word(track, 0x34);
    const u32 mask_halves = word(track, 0x3c);
    const u32 header = word(track, 0x30);
    class3_eval_init2(e, data, ch);
    set_word(e, 0x6c, 0);
    set_vt2(e, g_c3ev_5149f8_2);
    set_word(e, 0x5c, 0);
    set_word(e, 0x60, 0);
    set_word(e, 0x64, header);
    set_word(e, 0x68, lists);
    set_vt2(e, g_c3ev_515198_2);
    set_word(e, 0x78, mask_halves);
    set_word(e, 0x74, addr_of(mem::pool_alloc(class3_sized_pool2(ptr<u8>(word(ch, 0x14)), word(e, 0x78) * 2))));
    set_word(e, 0x6c, 1);
    const u32 sizes = word(track, 0x2c);
    set_word(e, 0x60, sizes);
    u8* anim = ptr<u8>(word(ptr<u8>(word(e, 0x50)), 0x14));
    const u32 n = word(e, 0x68);
    set_word(e, 0x5c, addr_of(mem::pool_alloc(class3_sized_pool2(anim, n * 4))));
    for (u32 i = 0; i != n; ++i)
        set_word(ptr<u8>(word(e, 0x5c) + i * 4), 0,
                 addr_of(mem::pool_alloc(class3_sized_pool2(anim, word(ptr<u8>(sizes + i * 4), 0) * 4))));
    set_word(e, 0x70, word(track, 0x38));
    return e;
}

// the morph track (kind 12) vtable (GOW1 k_c3tr_4478)
const C3ChFn2 g_c3tr_515180_2[] = {C3K2(class3_track_destruct2), C3K2(class3_track_destruct2), C3K2(morph_track_make_eval2), C3K2(morph_track_update2)};   // GOW2 0x515180

// @gow2 0041143c  GOW1 morph_track_make 0x37fd00 (channel slot 4 of the morph channel): a new morph track (0xc-byte
// kind) with the channel's tables; GOW2 also clears +0x20
void* morph_track_make2(void* chv, u32 flags) {
    u8* ch = static_cast<u8*>(chv);
    const u32 header = word(ch, 0x20);
    u8* t = class3_alloc_kind2(ch, 0xc);
    set_word(t, 8, 0);
    set_word(t, 4, 0);
    u8* ring = t + 0xc;
    set_word(ring, 4, addr_of(ring));
    set_word(ring, 0, addr_of(ring));
    set_vt2(t, g_c3tr_514dc0_2);   // (the base track table first, as the PS3 stores it)
    set_word(t, 0x14, flags);
    set_word(t, 0x20, 0);
    set_word(t, 0x24, addr_of(ch));
    set_word(t, 0x1c, 0);
    set_word(t, 0x28, word(ch, 0x70));
    set_word(t, 0x2c, word(ch, 0x64));
    set_word(t, 0x30, header);
    set_word(t, 0x34, word(ch, 0x24));
    set_word(t, 0x18, 0);
    set_vt2(t, g_c3tr_515180_2);
    set_word(t, 0x40, word(ch, 0x78));
    set_word(t, 0x38, word(ch, 0x6c));
    set_word(t, 0x3c, word(ch, 0x7c));
    return t;
}

// The pose evaluator (GOW1 PoseEval, world_class.cpp; 0x1f8 bytes): +0x50 the channel, +0x5c/+0x60/+0x64 the
// rotation / position / scale buffers, +0x68 joints, +0x6c the model's joints, +0x70 three u16[0x40] masks,
// +0x1f0 the mask count, +0x1f4 fresh.
u32 c3ch_kind_3(void*);
void class3_pose_eval_open2(u8* e);
void class3_pose_eval_destruct2(u8* e);
const C3ChFn2 g_c3ev_514ec8_2[] = {C3K2(class3_pose_eval_destruct2), C3K2(class3_pose_eval_destruct2), C3K2(pose_eval_advance2),
                                   C3K2(class3_pose_eval_open2), C3K2(c3ch_kind_3), C3K2(c3ch_ret0),
                                   C3K2(class3_eval_needs_sample2), C3K2(class3_eval_mark_data)};   // GOW2 0x514ec8

// @gow2 002214d8 @gow2 00221398 @gow2 00221618  GOW1 class3_pose_eval_destruct 0x12f060 (both slots): its joint block (the first of the
// rotation / position / scale buffers) back to the channel level's sized pool, then the base destructor
void class3_pose_eval_destruct2(u8* e) {
    set_vt2(e, g_c3ev_514ec8_2);
    u8* ch = ptr<u8>(word(e, 0x50));
    const u32 buffers = word(ch, 0x220);
    u32 block = word(e, 0x5c);
    if (!block) block = word(e, 0x60);
    if (!block) block = word(e, 0x64);
    if (block) {
        Class3Level2* l = class3_level_of2(ptr<u8>(word(ch, 0x14)));
        const u32 bytes = (buffers << 4) * word(e, 0x68);
        mem::pool_free(l->sized.get()[bytes / u32(l->stride)].get(), ptr<void>(block));
    }
    class3_eval_destruct2(e);
}

// GOW1 class3_pose_eval_open 0x12d7bc with GOW2's base open: the buffers start from the channel's bind pose
// (rotations << 14), or at zero for an additive clip (flags 8 without 0x100); the masks cleared
// @gow2 0021fe94
void class3_pose_eval_open2(u8* e) {
    const u32 n = word(e, 0x68);
    class3_eval_open2(e);
    const u32 flags = word(e, 0x30);
    auto* rot = ptr<be<u32>>(word(e, 0x5c));
    auto* pos = ptr<be<u32>>(word(e, 0x60));
    auto* scale = ptr<be<u32>>(word(e, 0x64));
    const auto zero = [n](be<u32>* b) {
        for (u32 i = 0; i < n * 4; ++i) b[i] = 0;
    };
    const auto copy = [n](be<u32>* d, const be<u32>* s, u32 shift) {
        for (u32 i = 0; i < n * 4; ++i) d[i] = u32(s[i]) << shift;
    };
    if ((flags & 8) && !(flags & 0x100)) {
        if (pos) zero(pos);
        if (rot) zero(rot);
        if (scale) zero(scale);
    } else {
        u8* ch = ptr<u8>(word(e, 0x50));
        const auto* bind_scale = ptr<be<u32>>(word(ch, 0x210));
        const auto* bind_pos = ptr<be<u32>>(word(ch, 0x20c));
        const auto* bind_rot = ptr<be<u32>>(word(ch, 0x208));
        if (pos) copy(pos, bind_pos, 0);
        if (rot) copy(rot, bind_rot, 14);
        if (scale) copy(scale, bind_scale, 0);
    }
    auto* masks = reinterpret_cast<be<u16>*>(e + 0x70);
    for (u32 i = 0; i < word(e, 0x1f0); ++i) {
        masks[0x80 + i] = 0;
        masks[0x40 + i] = 0;
        masks[i] = 0;
    }
    set_word(e, 0x1f4, (flags & 0x108) ? 0 : 1);
}

// GOW1 class3_pose_eval_construct 0x12e2dc: the model's joint count is its u16 +0x60, its joints +0x5c (GOW2 Model)
// @gow2 00220ccc @gow2 00220b98
void class3_pose_eval_construct2(u8* e, u8* data, u8* model, u8* ch, u8* block, u32 mask_count) {
    class3_eval_init2(e, data, ch);
    set_vt2(e, g_c3ev_514ec8_2);
    const u32 joints = *reinterpret_cast<be<u16>*>(model + 0x60);
    set_word(e, 0x1f0, mask_count);
    set_word(e, 0x68, joints);
    set_word(e, 0x6c, word(model, 0x5c));
    const u32 have = word(ptr<u8>(word(ptr<u8>(word(e, 0x50)), 0xc)), 8);   // which joint tracks the animation carries
    u8* at = block;
    const auto take = [&](u32 bit) -> u32 {
        if (!(have & bit)) return 0;
        u8* p = at;
        at += joints * 16;
        return addr_of(p);
    };
    set_word(e, 0x5c, take(0x1000));
    set_word(e, 0x60, take(0x2000));
    set_word(e, 0x64, take(0x4000));
    class3_pose_eval_open2(e);
}

// pose track slot 2 (GOW1 class3_pose_track_make_eval 0x12637c): a pose evaluator for frame data `data`, its joint
// buffers (channel +0x64 joints x +0x220 buffers x 16 bytes) from the level's sized pools
// @gow2 00217eb4
void* class3_pose_track_make_eval2(u8* track, u8* data, u32) {
    u8* ch = ptr<u8>(word(track, 0x24));
    const u32 buffers = word(ch, 0x220);
    u8* model = ptr<u8>(word(ch, 0x80));
    Class3Level2* l = class3_level_of2(ptr<u8>(word(ch, 0x14)));
    const u32 joints = word(ptr<u8>(word(track, 0x24)), 0x64);
    if (!l->sized) class3_ensure_pools2(l);
    const u32 bytes = joints * (buffers << 4);
    u8* block = static_cast<u8*>(mem::pool_alloc(l->sized.get()[bytes / u32(l->stride)].get()));
    u8* e = class3_track_alloc_eval2(track);
    class3_pose_eval_construct2(e, data, model, ch, block, word(track, 0x28));
    return e;
}

// the pose channel's track (vtable 0x514e68; GOW1 0x4d4160): +0x28 the channel's +0x204
const C3ChFn2 g_c3tr_514e68_2[] = {C3K2(class3_track_destruct2), C3K2(class3_track_destruct2), C3K2(class3_pose_track_make_eval2), C3K2(class3_track_update2),
                                   C3K2(class3_pose_track_update2)};

// pose channel slot 4 (GOW1 class3_pose_track_make 0x37dbd4, the constructor 0x2177d0 not inlined)
// @gow2 0040f254 @gow2 002177d0 @gow2 0021810c
void* class3_pose_track_make2(void* chv, u32 flags) {
    auto* ch = static_cast<u8*>(chv);
    u8* t = class3_alloc_kind2(ch, 0);
    set_word(t, 4, 0);
    set_word(t, 8, 0);
    set_vt2(t, g_c3tr_514f18_2);
    u8* ring = t + 0xc;
    set_word(t, 0x10, addr_of(ring));
    set_word(ring, 0, addr_of(ring));
    set_word(t, 0x1c, 0);
    set_word(t, 0x14, flags);
    set_word(t, 0x20, 0);
    set_word(t, 0x18, 0);
    set_word(t, 0x24, addr_of(ch));
    set_vt2(t, g_c3tr_514e68_2);
    set_word(t, 0x28, word(ch, 0x204));
    return t;
}

namespace {
// tracks hang off a channel's ring at +0x18 and evaluators off a track's ring at +0xc, linked at +4
u8* c3_obj_of(u32 link) { return link ? ptr<u8>(link - 4) : nullptr; }
u32 c3_link_of(u8* o) { return o ? addr_of(o) + 4 : 0; }
u8* c3_first(u8* head) { return c3_obj_of(word(head, 0)); }
u8* c3_next(u8* o) { return c3_obj_of(word(o, 4)); }
void c3_unlink(u8* o) {
    auto* link = reinterpret_cast<ObjLink*>(o + 4);
    ObjLink* prev = link->prev.get();
    prev->next = link->next;
    ObjLink* next = link->next.get();
    link->next = nullptr;
    next->prev = prev;
    link->prev = nullptr;
}
}  // namespace

// @gow2 00210798  GOW1 class3_channel_free_track 0x11f778: back to its level's pool of the channel's kind (+0xd0)
void class3_channel_free_track2(u8* ch, u8* track) {
    Class3Level2* l = class3_level_of2(ptr<u8>(word(ch, 0x14)));
    const u32 kind = word(ch, 0x2c);
    if (!l->sized) class3_ensure_pools2(l);
    mem::pool_free(level_pool2(l, 0xd0 + kind * 4), track);
}

// @gow2 00210840  GOW1 class3_channel_remove_track 0x11f820
void class3_channel_remove_track2(u8* ch, u8* track) {
    set_word(ch, 0x10, word(ch, 0x10) - 1);
    c3_unlink(track);
    vcall<void>(track, 0);
    class3_channel_free_track2(ch, track);
}

namespace {
// a list link (the object 4 bytes before it) as its object, null for none; an object's link (4 bytes in)
u8* c3_from_link(u32 link) { return link ? ptr<u8>(link - 4) : nullptr; }
u32 c3_link_of(const u8* o) { return o ? addr_of(o) + 4 : 0; }
}  // namespace

// @gow2 00228a84  GOW1 class3_morph_weights_apply 0x136318 (class3_follow_b.cpp, not built for gow2): the kind-12
// channel's weights (+0x80, one per evaluator) given to the evaluators of its first track marked 0x20 (+0x14): each
// evaluator's weight (+0x1c) set, its blend (+0x10) cleared and its time (+0xc) set to its owner's time (+0x3c; GOW2
// reads the owner's +0x14, GOW1 +0x1c; else 0) plus its step, at most 0. Checked against the asm.
void class3_morph_weights_apply2(u8* ch) {
    const u32 head = addr_of(ch) + 0x18;
    u8* t = c3_from_link(word(ch, 0x18));
    for (;; t = c3_from_link(word(t, 4))) {
        if (head == c3_link_of(t)) return;
        if (word(t, 0x14) & 0x20) break;
    }
    const u32 evals = addr_of(t) + 0xc;
    const be<f32>* weight = reinterpret_cast<const be<f32>*>(ch + 0x80);
    for (u8* e = c3_from_link(word(t, 0x10)); evals != c3_link_of(e); e = c3_from_link(word(e, 8))) {
        f32 base = 0.0f;
        const f32 w = *weight++;
        const u32 owner = word(e, 0x3c);
        *reinterpret_cast<be<f32>*>(e + 0x10) = 0.0f;
        *reinterpret_cast<be<f32>*>(e + 0x1c) = w;
        if (owner != 0) base = flt(ptr<u8>(owner), 0x14);
        f32 time = base + class3_eval_dt2(e);
        if (!(time <= 0.0f)) time = 0.0f;   // (NaN too)
        *reinterpret_cast<be<f32>*>(e + 0xc) = time;
    }
}

// @gow2 002291cc  GOW1 class3_follow_channel_update 0x136844: channel slot 5 of the kind-13 channel: tracks marked
// 0x10 (+0x14) removed, the others updated (their slot 3); then the followed channel (+0x6c) marked changed (+0x100)
// and given its weights. Checked against the asm.
void class3_follow_channel_update2(u8* ch) {
    const u32 head = addr_of(ch) + 0x18;
    u8* t = c3_from_link(word(ch, 0x18));
    while (head != c3_link_of(t)) {
        if (word(t, 0x14) & 0x10) {
            u8* next = c3_from_link(word(t, 4));
            class3_channel_remove_track2(ch, t);
            t = next;
        } else {
            vcall<void>(t, 3);
            t = c3_from_link(word(t, 4));
        }
    }
    u8* followed = ptr<u8>(word(ch, 0x6c));
    *reinterpret_cast<be<u32>*>(followed + 0x100) = 1;
    class3_morph_weights_apply2(followed);
}

// @gow2 0022629c  GOW1 class3_eval_blend_step 0x133a38: the blend weight (+0x20) moves at its rate (+0x24) times
// the anim's rate (+0x2c) and its time step (group +0x2a), stopping at 0 or 1
void class3_eval_blend_step2(u8* e) {
    const f32 rate = flt(e, 0x24);
    if (rate == 0.0f) return;   // TOC 0x53e664
    const f32 was = flt(e, 0x20);
    u8* anim = ptr<u8>(word(ptr<u8>(word(e, 0x50)), 0x14));
    const s32 group = s16(*reinterpret_cast<const be<u16>*>(anim + 0x2a));
    const f32 k = flt(anim, 0x2c) * obj_time_rate2(reinterpret_cast<ObjHdr*>(anim), group);
    const f32 w = std::fmaf(rate, k, was);
    set_flt(e, 0x20, w);
    if (w < 0.0f) {
        set_flt(e, 0x24, 0.0f);
        set_flt(e, 0x20, 0.0f);
    } else if (w > 1.0f) {   // TOC 0x53e660
        set_flt(e, 0x20, 1.0f);
        set_flt(e, 0x24, 0.0f);
    }
}

// @gow2 002125cc  GOW1 class3_channel_normalize 0x121544 (near): every evaluator's blend steps; the plain ones'
// (+0x30 without 0x108) +0x28 becomes 1 / the sum of +0x1c * +0x20 (GOW2 divides even when the sum is 0)
void class3_channel_normalize2(u8* ch) {
    u8* head = ch + 0x18;
    f32 sum = 0.0f;   // TOC 0x53e57c
    for (u8* t = c3_first(head); c3_link_of(t) != addr_of(head); t = c3_next(t)) {
        u8* eh = t + 0xc;
        for (u8* e = c3_first(eh); c3_link_of(e) != addr_of(eh); e = c3_next(e)) {
            class3_eval_blend_step2(e);
            if (!(word(e, 0x30) & 0x108)) sum = std::fmaf(flt(e, 0x1c), flt(e, 0x20), sum);
        }
    }
    const f32 inv = 1.0f / sum;   // TOC 0x53e570
    for (u8* t = c3_first(head); c3_link_of(t) != addr_of(head); t = c3_next(t)) {
        u8* eh = t + 0xc;
        for (u8* e = c3_first(eh); c3_link_of(e) != addr_of(eh); e = c3_next(e))
            if (!(word(e, 0x30) & 0x108)) set_flt(e, 0x28, inv);
    }
}

// @gow2 00211274  GOW1 class3_channel_update 0x12046c: channel slot 5 of the plain kinds: every track updates (slot 3,
// its "changed" bits) and a dead one (+0x14 & 0x10) goes; anything changed, or the anim's flag 4 (+0x28, u16; GOW1 read
// the owner's +0x2c word), runs the channel's slot 2.
void class3_channel_update2(u8* ch) {
    u32 changed = u16(*reinterpret_cast<const be<u16>*>(ptr<u8>(word(ch, 0x14)) + 0x28)) & 4;
    set_word(ch, 0x5c, 0);
    u8* head = ch + 0x18;
    u8* t = c3_first(head);
    while (c3_link_of(t) != addr_of(head)) {
        if (word(t, 0x14) & 0x10) {
            u8* next = c3_next(t);
            class3_channel_remove_track2(ch, t);
            t = next;
        } else {
            changed |= vcall<u32>(t, 3);
            t = c3_next(t);
        }
    }
    if (changed) vcall<void>(ch, 2);
}

// @gow2 0021fa9c  GOW1 class3_pose_joint_matrix 0x12df3c with GOW2's checks: joint j's local matrix from the pose
// evaluator's buffers (+0x5c rotation, +0x60 position, +0x64 scale; each may be absent) over the joint defs (+0x6c, 16
// bytes each: +0 flags, +0xa the bind rotation index). It starts as identity; the rotation is a quaternion (flags 0x8000,
// normalised) or three angles, 18.14 fixed point in units of 2 pi / 16384; flag 8 multiplies the channel's bind rotation
// (+0x50's +0x70 table) in; a scale buffer scales rows 0..2 (GOW1 asked the joint's flag 1); the position is row 3.
void class3_pose_joint_matrix2(Mat4* out, u8* e, s32 j) {
    const u32 jo = u32(j) * 16;
    const u32 defs = word(e, 0x6c) + jo;   // the PS3 tests the indexed address, not the table
    const u32 rot = word(e, 0x5c), pos = word(e, 0x60), scale = word(e, 0x64);
    be<f32>* m = out->m;
    for (int i = 0; i < 16; ++i) m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
    if (defs) {
        u8* jd = ptr<u8>(defs);
        if (rot) {
            const be<u32>* r = ptr<be<u32>>(rot + jo);
            const f32 unit = std::bit_cast<f32>(0x39c90fdbu);
            auto angle = [&](int i) { return f32(s32(u32(r[i])) >> 14) * unit; };
            if (word(jd, 0) & 0x8000) {
                f32 y = angle(1), x = angle(0), z = angle(2), w = angle(3);
                const f32 len = std::sqrt(std::fma(w, w, std::fma(z, z, std::fma(x, x, y * y))));
                if (len != 0.0f) {
                    y = y / len;
                    z = z / len;
                    w = w / len;
                    x = x / len;
                }
                const f32 z2 = z + z, y2 = y + y, x2 = x + x;
                const f32 zz = z2 * z, yy = y2 * y, xx = x2 * x;
                m[11] = 0.0f;
                m[3] = 0.0f;
                m[7] = 0.0f;
                m[8] = z2 * x + y2 * w;
                m[4] = y2 * x - z2 * w;
                m[9] = z2 * y - x2 * w;
                m[1] = z2 * w + y2 * x;
                m[2] = z2 * x - y2 * w;
                m[0] = 1.0f - (zz + yy);
                m[10] = 1.0f - (yy + xx);
                m[5] = 1.0f - (zz + xx);
                m[6] = z2 * y + x2 * w;
            } else {
                mat_rotation(angle(0), angle(1), angle(2), out);
            }
        }
        if (word(jd, 0) & 8) {
            u8* tab = ptr<u8>(word(ptr<u8>(word(e, 0x50)), 0x70));
            const u32 at = word(tab, 4) + u32(s32(*reinterpret_cast<const be<s16>*>(jd + 0xa)) * 64);
            mat3_mul_in_place(m, reinterpret_cast<const be<f32>*>(tab + at));
        }
    }
    if (scale) {
        const be<f32>* sc = ptr<be<f32>>(scale + jo);
        for (int row = 0; row < 3; ++row)
            for (int c = 0; c < 4; ++c) m[row * 4 + c] = f32(m[row * 4 + c]) * f32(sc[row]);
    }
    if (pos) {
        const be<f32>* p = ptr<be<f32>>(pos + jo);
        for (int c = 0; c < 4; ++c) m[12 + c] = f32(p[c]);
    }
}

// @gow2 00257798  slot 2 ("changed") of the channel kind at 0x515e68: a new transform stamp, and the node the anim's
// owner keeps at +0xfc (its 64-bit stamp at +0x40) is marked never computed, so it is rebuilt with the new pose.
void class3_node_channel_changed2(u8* ch) {
    u8* owner = ptr<u8>(word(ptr<u8>(word(ch, 0x14)), 0x18));
    u8* node = ptr<u8>(word(owner, 0xfc));
    g_xform_stamp = u64(g_xform_stamp) + 1;
    *reinterpret_cast<be<u64>*>(node + 0x40) = 0;
}

// @gow2 00218990  GOW1 class3_pose_channel_update 0x126e40 with GOW2's fields: the weights normalised, the joint
// masks cleared (the skeleton's root chain (+0x80's +0x5c) kept when the anim's flags (+0x28, u16) have 1), every
// track updates (slot 4) and a dead one (+0x14 & 0x10) goes; +0x7c the only evaluator when exactly one plays;
// anything changed (or the anim's flag 4): slot 2. When the clip set changed (its byte sum against +0x230), the
// model's (+0x224) bounding spheres flagged 0x20 (+0xe8[i]'s u16 +0xc) become the first clip's merged with the others'
void class3_pose_channel_update2(u8* ch) {
    class3_channel_normalize2(ch);
    u8* anim = ptr<u8>(word(ch, 0x14));
    const u32 aflags = u16(*reinterpret_cast<const be<u16>*>(anim + 0x28));
    u32 changed = aflags & 4;
    set_word(ch, 0x5c, 0);
    const u32 nmask = word(ch, 0x204);
    for (u32 i = 0; i < nmask; ++i)
        for (u32 m = 0; m < 3; ++m) *reinterpret_cast<be<u16>*>(ch + 0x84 + m * 0x80 + i * 2) = 0;
    if (aflags & 1) {
        u8* joints = ptr<u8>(word(ptr<u8>(word(ch, 0x80)), 0x5c));
        for (s32 j = s16(*reinterpret_cast<be<s16>*>(joints + 4)); j != -1;
             j = s16(*reinterpret_cast<be<s16>*>(joints + j * 16 + 6))) {
            const u16 bits = u16(0xf << ((j & 3) * 4));
            for (u32 m = 0; m < 2; ++m) {
                auto* dst = reinterpret_cast<be<u16>*>(ch + 0x84 + m * 0x80 + (j >> 2) * 2);
                *dst = u16(u16(*dst) | bits);
            }
        }
    }
    set_word(ch, 0x218, 0);
    PoseClipSet2 set{};
    set.hash = 0xd971;
    set.mul = 0xce6d;
    set.add = 0x58bf;
    u32 evals = 0;
    u8* only = nullptr;
    u8* head = ch + 0x18;
    u8* t = c3_first(head);
    while (c3_link_of(t) != addr_of(head)) {
        if (word(t, 0x14) & 0x10) {
            u8* next = c3_next(t);
            class3_channel_remove_track2(ch, t);
            t = next;
            continue;
        }
        const u32 r = vcall<u32>(t, 4, &set);
        if (r && word(t, 0x18)) {
            if (evals == 0) only = c3_obj_of(word(t, 0xc));
            evals += word(t, 0x18);
        }
        changed |= r;
        t = c3_next(t);
    }
    set_word(ch, 0x7c, evals == 1 ? addr_of(only) : 0);
    if (changed && evals) vcall<void>(ch, 2);

    u8* model = ptr<u8>(word(ch, 0x224));
    if (set.sum != word(ch, 0x230) && model) {
        const u32 n = word(model, 0xe4);
        for (u32 i = 0; i < n; ++i) {
            u8* o = ptr<u8>(word(ptr<u8>(word(model, 0xe8)), i * 4));
            if (!(u16(*reinterpret_cast<const be<u16>*>(o + 0xc)) & 0x20)) continue;
            u8* out = ptr<u8>(word(ch, 0x228 + i * 4));
            const u32 frames = u16(*reinterpret_cast<const be<u16>*>(o + 8));
            if (set.count == 0) {
                const u8* src = o + 4 + (frames + 5) * 4;
                for (u32 k = 4; k <= 0x10; k += 4) set_word(out, k, word(src, k));
                continue;
            }
            // a sphere: radius at +4, centre at +8 / +0xc / +0x10
            auto sphere = [&](u32 id) { return o + 0x18 + ((id + 1) * 5 + frames) * 4 - 0x14; };
            const u8* s0 = sphere(set.ids[0]);
            for (u32 k = 4; k <= 0x10; k += 4) set_word(out, k, word(s0, k));
            for (u32 j = 1; j < set.count; ++j) {
                const u8* s = sphere(set.ids[j]);
                const f32 r1 = flt(out, 4), x1 = flt(out, 8), y1 = flt(out, 0xc), z1 = flt(out, 0x10);
                const f32 r2 = flt(s, 4), x2 = flt(s, 8), y2 = flt(s, 0xc), z2 = flt(s, 0x10);
                const f32 dr = r2 - r1, dx = x2 - x1, dy = y2 - y1, dz = z2 - z1;
                const f32 d2 = std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy));
                if (dr * dr >= d2) {   // one holds the other
                    if (dr >= 0.0f) {   // TOC 0x53e5ec
                        set_flt(out, 4, r2);
                        set_flt(out, 8, x2);
                        set_flt(out, 0xc, y2);
                        set_flt(out, 0x10, z2);
                    }
                    continue;
                }
                const f32 d = std::sqrt(d2);
                const f32 far = r1 + d;
                if (d > std::bit_cast<f32>(0x358637bdu)) {   // TOC 0x53e5f0 (1e-6)
                    const f32 k = (dr + d) * 0.5f / d;          // TOC 0x53e5f4
                    set_flt(out, 0x10, std::fmaf(dz, k, z1));
                    set_flt(out, 8, std::fmaf(dx, k, x1));
                    set_flt(out, 0xc, std::fmaf(dy, k, y1));
                }
                set_flt(out, 4, (r2 + far) * 0.5f);
            }
        }
    }
    set_word(ch, 0x230, set.sum);
}

// @gow2 00227668  GOW1 class3_track_free_eval 0x134cfc: back to the level's pool of the channel's kind (+0x8c)
void class3_track_free_eval2(u8* track, u8* e) {
    u8* ch = ptr<u8>(word(track, 0x24));
    Class3Level2* l = class3_level_of2(ptr<u8>(word(ch, 0x14)));
    const u32 kind = word(ch, 0x2c);
    if (!l->sized) class3_ensure_pools2(l);
    mem::pool_free(level_pool2(l, 0x8c + kind * 4), e);
}

// @gow2 0022771c  GOW1 class3_track_remove_eval 0x134db0
void class3_track_remove_eval2(u8* track, u8* e) {
    c3_unlink(e);
    vcall<void>(e, 0);
    class3_track_free_eval2(track, e);
    set_word(track, 0x18, word(track, 0x18) - 1);
}

// GOW1 class3_track_idle 0x134ae8: 1 when no evaluator still runs; GOW2 tests 0x108 (busy or kept) where GOW1 tests 8
// @gow2 00227464
s32 class3_track_idle2(u8* track) {
    const u32 flags = word(track, 0x14);
    if (flags & 0x108) return 0;
    if (flags & 0x20) return 1;
    u8* head = track + 0xc;
    for (u8* e = c3_first(head); c3_link_of(e) != addr_of(head); e = c3_next(e))
        if (word(e, 0x30) & 0x108) return 0;
    return 1;
}

// Track destructor (every track vtable's slots 0 and 1; GOW1 class3_track_destruct 0x37dc34, world_class.cpp): the
// derived copies store their own vtable, then the base 0x514f18; every evaluator removed
// @gow2 00410bac @gow2 00410b10 @gow2 00407d00 @gow2 00407c58 @gow2 00407718 @gow2 00407ef8 @gow2 00407bb0
// @gow2 00407b08 @gow2 00407a60 @gow2 004079b8 @gow2 00407910 @gow2 00407868 @gow2 004077c0 @gow2 0040590c
// @gow2 00407e50 @gow2 00407da8 @gow2 0040f2b4 @gow2 0040f35c
// (@gow2 004115f0 @gow2 0041153c the morph track's two slots are the same code after storing 0x515180 and 0x514dc0)
void class3_track_destruct2(u8* t) {
    set_vt2(t, g_c3tr_514f18_2);
    u8* head = t + 0xc;
    u8* e = c3_first(head);
    while (c3_link_of(e) != addr_of(head)) {
        u8* next = c3_next(e);
        class3_track_remove_eval2(t, e);
        e = next;
    }
}

// GOW1 class3_track_drop_evals 0x134e64 (GOW2 keeps evaluators flagged 0x108, GOW1 those flagged 8)
// @gow2 002277d0
void class3_track_drop_evals2(u8* track) {
    u8* head = track + 0xc;
    u8* e = c3_first(head);
    while (c3_link_of(e) != addr_of(head)) {
        u8* next = c3_next(e);
        if (!(word(e, 0x30) & 0x108)) class3_track_remove_eval2(track, e);
        e = next;
    }
}

// channel slot 10 (GOW1 class3_channel_reset 0x120148): every track dropped (keep_busy 0), or only the idle ones and
// the idle evaluators of the others (tracks flagged 0x108 keep theirs)
// @gow2 00211144
void class3_channel_reset2(u8* ch, u32 keep_busy, u32) {
    u8* head = ch + 0x18;
    u8* t = c3_first(head);
    while (c3_link_of(t) != addr_of(head)) {
        u8* cur = t;
        t = c3_next(cur);
        if (!keep_busy || class3_track_idle2(cur)) {
            class3_channel_remove_track2(ch, cur);
        } else if (!(word(cur, 0x14) & 0x108)) {
            class3_track_drop_evals2(cur);
        }
    }
}

// shared (src/engine/engine/class3_track.cpp)
u32 class3_channel_eval_count(u8* ch);
u8* class3_track_add_eval(u8* t, u8* clip, u32 mode, s32 key);
void class3_track_fade_out(u8* t, f32 time);
void class3_track_fade_stop(u8* t);
void class3_track_set_rate(u8* t, f32 rate);
void class3_eval_fade_out(u8* e, f32 time);
void class3_eval_fade_stop(u8* e);
void* class3_channel_add_track(u8* ch, u32 flags);
void* class3_channel_open_track(u8* ch, u8* data, u32 mode);
void class3_eval_after_init2(u8* e, u8* data);

// GOW1 class3_channel_drop_done 0x11f8c8 with GOW2's track removal: the finished tracks (0x20) not flagged 0x108 go
// @gow2 002108e8
void class3_channel_drop_done2(u8* ch) {
    u8* head = ch + 0x18;
    u8* t = c3_first(head);
    while (c3_link_of(t) != addr_of(head)) {
        u8* cur = t;
        t = c3_next(cur);
        const u32 flags = word(cur, 0x14);
        if ((flags & 0x20) && !(flags & 0x108)) class3_channel_remove_track2(ch, cur);
    }
}

// GOW1 class3_track_blend_at 0x135060; a clip's length is at +0x14 (GOW1 +0x1c)
// @gow2 002279f4
void class3_track_blend_at2(u8* t, f32 start, f32 at) {
    u8* evals[100];   // the PS3's stack buffer, unchecked
    const u32 n = word(t, 0x18);
    u8* e = c3_first(t + 0xc);
    for (u32 i = 0; i < n; ++i) {
        evals[i] = e;
        set_word(e, 0x1c, 0);
        e = c3_next(e);
    }
    const f32 pos = f32(u32(n - 1)) * at;
    const s64 idx = s64(pos);
    const f32 w = 1.0f - (pos - f32(s32(idx)));
    auto place = [start](u8* ev) {
        const u32 clip = word(ev, 0x3c);
        const f32 len = clip ? flt(ptr<u8>(clip), 0x14) : 0.0f;
        f32 t0 = start * len;
        const f32 cap = len + class3_eval_dt2(ev);
        if (cap <= t0) t0 = cap;
        set_flt(ev, 0xc, t0);
    };
    u8* a = evals[s32(idx)];
    set_flt(a, 0x1c, w);
    place(a);
    if (u32(n - 1) <= u32(idx)) return;
    u8* b = evals[s32(idx) + 1];
    set_flt(b, 0x1c, 1.0f - w);
    place(b);
}

// GOW1 class3_channel_play_set 0x11f9a0: a new track (set flags & 0x1ec0f68) playing every clip of the set (clip
// offsets at +0x34, keyed by the s16 at +0x18), each fading in at rate -1/blend; the track remembers the set (+0x20)
// @gow2 002109c0
u8* class3_channel_play_set2(f32 blend, u8* ch, u8* set) {
    u8* t = static_cast<u8*>(class3_channel_add_track(ch, word(set, 8) & 0x1ec0f68));
    const u32 n = word(set, 0xc);
    const f32 rate = 1.0f / blend;   // (the game: -(-1 / blend))
    for (u32 i = 0; i < n; ++i) {
        u8* clip = ptr<u8>(addr_of(set) + word(set, 0x34 + i * 4));
        u8* e = class3_track_add_eval(t, clip, 0, s16(*reinterpret_cast<be<u16>*>(clip + 0x18)));
        set_flt(e, 0x24, rate);
        set_word(e, 0x20, 0);
    }
    set_word(t, 0x20, addr_of(set));
    class3_track_blend_at2(t, 0.0f, 0.5f);
    return t;
}

// @gow2 00210bbc  (GOW1 class3_channel_crossfade 0x11fb6c, over a given blend time) cross-fade to clip `data`: a
// live track already playing `set` is kept; otherwise every other evaluator / busy set track fades out (rate
// -1/blend) while the one playing `data` (or `set`), unless `keep`, fades back in; nothing playing it: a new track
// (set 0) or the set's track (channel_play_set2) starts. Returns the evaluator playing it, or 0. GOW2 leaves set
// tracks that class3_track_idle2 calls idle (0) alone.
u8* class3_channel_crossfade2(f32 blend, u8* ch, u8* data, u8* set, s32 keep, u32) {
    const f32 out = -1.0f / blend;   // the fade-out rate (negative)
    u8* head = ch + 0x18;
    for (u8* t = c3_first(head); c3_link_of(t) != addr_of(head); t = c3_next(t)) {
        const u32 flags = word(t, 0x14);
        if ((flags & 0x20) && word(t, 0x20) == addr_of(set) && !(flags & 0x90)) return c3_first(t + 0xc);
    }
    bool found = false;
    u8* result = nullptr;
    for (u8* t = c3_first(head); c3_link_of(t) != addr_of(head); t = c3_next(t)) {
        if (word(t, 0x14) & 0x20) {   // a set's track
            if (!class3_track_idle2(t)) continue;
            if (word(t, 0x20) == addr_of(set) && !(found || keep)) {
                result = c3_first(t + 0xc);
                class3_track_fade_stop(t);
                found = true;
                class3_track_set_rate(t, -out);
            } else {
                class3_track_fade_out(t, blend * flt(c3_first(t + 0xc), 0x20));
                class3_track_set_rate(t, out);
            }
            continue;
        }
        u8* eh = t + 0xc;
        for (u8* e = c3_first(eh); c3_link_of(e) != addr_of(eh); e = c3_next(e)) {
            if (word(e, 0x30) & 0x108) continue;
            if (word(e, 0x3c) == addr_of(data) && !(found || keep)) {
                result = e;
                class3_eval_fade_stop(e);
                found = true;
                set_flt(e, 0x24, -out);
            } else {
                class3_eval_fade_out(e, blend * flt(e, 0x20));
                set_flt(e, 0x24, out);
            }
        }
    }
    if (found) return result;
    if (!set) {
        u8* n = static_cast<u8*>(class3_channel_open_track(ch, data, 0));
        set_flt(n, 0x10, 1.0f);
        set_word(n, 0x20, 0);
        set_flt(n, 0x1c, 1.0f);
        set_flt(n, 0x24, -out);
        return n;
    }
    return c3_first(class3_channel_play_set2(blend, ch, set) + 0xc);
}

// @gow2 00210f5c  (GOW1 class3_channel_toggle_in 0x11ff60; GOW2 takes the blend time as an argument, not from
// data+4) the additive toggle: an evaluator of the channel already playing `data` and not fading (flags 0x90) fades
// out over blend x its weight (weight speed -1/blend; result 0); a fading one (keep == 0) stops fading, rises at
// 1/blend and is the result (keep != 0: the search goes on). Nobody: a new track (mode 0) with full weights
// (+0x10 / +0x1c), from weight 0 rising at 1/blend when there is a blend time
u8* class3_channel_toggle_in2(f32 blend, u8* ch, u8* data, s32 keep, u32 /*unused*/) {
    f32 speed = 0.0f;   // TOC 0x53e57c
    if (blend != 0.0f) speed = -1.0f / blend;
    const f32 rise = -speed;
    u8* head = ch + 0x18;
    for (u8* t = c3_first(head); c3_link_of(t) != addr_of(head); t = c3_next(t)) {
        u8* eh = t + 0xc;
        for (u8* e = c3_first(eh); c3_link_of(e) != addr_of(eh); e = c3_next(e)) {
            if (word(e, 0x3c) != addr_of(data)) continue;
            if (!(word(e, 0x30) & 0x90)) {
                class3_eval_fade_out(e, blend * flt(e, 0x20));
                if (blend != 0.0f) set_flt(e, 0x24, speed);
                return nullptr;
            }
            if (keep == 0) {
                class3_eval_fade_stop(e);
                if (blend != 0.0f) set_flt(e, 0x24, rise);
                return e;
            }
        }
    }
    u8* e = static_cast<u8*>(class3_channel_open_track(ch, data, 0));
    if (blend != 0.0f) {
        set_flt(e, 0x20, 0.0f);
        set_flt(e, 0x24, -speed);
    }
    set_flt(e, 0x10, 1.0f);
    set_flt(e, 0x1c, 1.0f);
    return e;
}

// channel slot 11 (GOW1 class3_channel_play 0x120e88) with a blend time (< 0: the clip's own, data+4): start clip
// `data` (of `set` when the set plays as a whole). Returns the evaluator playing it, or 0. Unlike GOW1 the key test
// (u16 counts at data+0x62, 0x10 apart, from the channel's first slot) runs for sets too, and the cross-fade is
// taken when the blend time is not 0.
// @gow2 00211e04
u8* class3_channel_play2(u8* ch, u8* set, u8* data, s32 a, s32 b, u32 c, f32 blend) {
    if (blend < 0.0f) blend = flt(data, 4);
    const u32 dflags = word(data, 0);
    bool keyed = false;
    const u32 first = word(ch, 0x20);
    for (u32 k = 0, n = word(ch, 0x24); k < n; ++k) {
        if (*reinterpret_cast<be<u16>*>(data + 0x62 + (first + k) * 0x10) != 0) {
            keyed = true;
            break;
        }
    }
    if (!keyed) {
        if (dflags & 0x108) return nullptr;
        vcall<void>(ch, 10, 1u, 1u);
        return nullptr;
    }
    const bool whole = set && a;
    if (whole && (word(set, 8) & 0x108)) {
        // an additive set toggles: a second start fades its live track out
        if (!vcall<u32>(ch, 8)) return nullptr;
        u8* head = ch + 0x18;
        for (u8* t = c3_first(head); c3_link_of(t) != addr_of(head); t = c3_next(t)) {
            if (word(t, 0x20) == addr_of(set) && !(word(t, 0x14) & 0x90)) {
                class3_track_fade_out(t, blend * flt(c3_first(t + 0xc), 0x20));
                class3_track_set_rate(t, -1.0f / blend);
                return nullptr;
            }
        }
        return c3_first(class3_channel_play_set2(blend, ch, set) + 0xc);
    }
    bool try_cross = a != 0;
    if ((dflags & 0x108) && class3_channel_eval_count(ch)) {
        if (!whole) return class3_channel_toggle_in2(blend, ch, data, b, c);
        try_cross = true;
    }
    if (try_cross && blend != 0.0f && vcall<u32>(ch, 9) && class3_channel_eval_count(ch))
        return class3_channel_crossfade2(blend, ch, data, set, b, c);
    if (whole) {
        vcall<void>(ch, 10, 1u, 1u);
        return c3_first(class3_channel_play_set2(0.0f, ch, set) + 0xc);
    }

    // restart: the first free evaluator of a looping track (0x40) takes the clip, the others go
    class3_channel_drop_done2(ch);
    u8* found = nullptr;
    u8* head = ch + 0x18;
    for (u8* t = c3_first(head); c3_link_of(t) != addr_of(head); t = c3_next(t)) {
        if (!(word(t, 0x14) & 0x40) || word(t, 0x18) == 0) continue;
        u8* eh = t + 0xc;
        u8* e = c3_first(eh);
        while (c3_link_of(e) != addr_of(eh)) {
            u8* next = c3_next(e);
            if (!(word(e, 0x30) & 0x108)) {
                if (!found) {
                    set_word(e, 0x10, word(data, 0xc));
                    set_word(e, 0xc, 0);
                    set_word(e, 0x40, 0xffff);
                    found = e;
                    set_flt(e, 0x1c, 1.0f);
                    set_word(e, 0x30, dflags);
                    set_flt(e, 0x20, 1.0f);
                    set_flt(e, 0x28, 1.0f);
                    set_flt(e, 0x2c, 1.0f);
                    set_word(e, 0x24, 0);
                    set_word(e, 0x38, 0);
                    set_word(e, 0x3c, addr_of(data));
                    class3_eval_after_init2(e, data);
                    set_flt(e, 0x14, -flt(ptr<u8>(word(e, 0x3c)), 0x6c));
                } else {
                    class3_track_remove_eval2(t, e);
                }
            }
            e = next;
        }
    }
    if (found) return found;
    return static_cast<u8*>(class3_channel_open_track(ch, data, c));
}

// slot 10 of the pose channel (GOW1 class3_channel_reset_kind0 0x1264a4): the base reset; a full one (b == 0) also
// destroys the channel's own track (+0x74, when +0x78 is set)
// @gow2 00217fdc
void class3_channel_reset_kind0_2(u8* ch, u32 a, u32 b) {
    class3_channel_reset2(ch, a, b);
    if (b != 0) return;
    if (word(ch, 0x78) == 0) return;
    set_word(ch, 0x78, 0);
    u8* track = ptr<u8>(word(ch, 0x74));
    vcall<void>(track, 0);
    class3_channel_free_track2(ch, ptr<u8>(word(ch, 0x74)));
    set_word(ch, 0x74, 0);
}

// pose channel slot 13 (GOW1 class3_pose_channel_bind 0x126c18, called directly there): the model's joints bound;
// GOW2's model objects flag their draw entries in a half word (+0xc, 0x20) and keep them from +0x128
// @gow2 002184a0
void class3_pose_channel_bind2(u8* ch, Model* m) {
    set_word(ch, 0x80, addr_of(m));
    set_word(ch, 0x60, addr_of(m->local_joints.get()));
    const u32 n = u16(m->num_joints);
    set_word(ch, 0x64, n);
    set_word(ch, 0x68, addr_of(m->joints.get()));
    set_word(ch, 0x70, addr_of(m->skel.get()));
    set_word(ch, 0x230, 0);
    set_word(ch, 0x204, (n * 4 >> 4) + ((n * 4 & 0xc) ? 1 : 0));
    const u32 link = addr_of(m->owner->children[child_slot(15)].get());
    set_word(ch, 0x224, link ? link - 0x14 : 0);
    if (link && link != 0x14) {
        u8* mo = ptr<u8>(link - 0x14);
        const u32 count = word(mo, 0xe4);
        for (u32 i = 0; i < count; ++i) {
            u8* e = ptr<u8>(word(ptr<u8>(word(mo, 0xe8)), i * 4));
            if (u16(*reinterpret_cast<be<u16>*>(e + 0xc)) & 0x20) set_word(ch, 0x228 + i * 4, addr_of(mo + 0x128 + i * 0x14));
        }
    }
    const u32 words = word(ch, 0x204);
    for (u32 k = 0; k < 3; ++k)
        for (u32 j = 0; j < words; ++j) *reinterpret_cast<be<u16>*>(ch + 0x84 + k * 0x80 + j * 2) = 0;
    set_word(ch, 0x208, addr_of(m->angles.get()));
    set_word(ch, 0x20c, addr_of(m->pos.get()));
    set_word(ch, 0x210, addr_of(m->scale.get()));
    set_word(ch, 0x214, addr_of(m->_9c.get()));
    const u32 f = word(ptr<u8>(word(ch, 0xc)), 8);
    set_word(ch, 0x220, ((f >> 12) & 1) + ((f & 0x2000) ? 1 : 0) + ((f >> 14) & 1));
    vcall<void>(ch, 3);
    if (word(ptr<u8>(word(ch, 0xc)), 8) & 1) vcall<void>(ch, 12, 1u);
}

// @gow2 0020e67c  (GOW1 anim_player_update 0x117178) a frame of an animation player: every channel evaluates
// (slot 5), the player's flag 4 (+0x28) is cleared (GOW1 cleared the word +0x2c), then its listener (+0x30;
// GOW1 +0x38, slot 0) hears of it
void anim_player_update2(Obj* anim) {
    if (u32(g_007f43f8) != 1) g_007f43f8 = 1;
    auto* raw = reinterpret_cast<u8*>(anim);
    auto* head = raw + 0x20;
    for (u8* n = (*reinterpret_cast<bep<u8>*>(head)).get(); n != head; n = (*reinterpret_cast<bep<u8>*>(n)).get())
        vcall<void>(n ? n - 4 : nullptr, 5);
    auto& flags = *reinterpret_cast<be<u16>*>(raw + 0x28);
    flags = u16(u16(flags) & ~4u);
    if (u8* listener = reinterpret_cast<bep<u8>*>(raw + 0x30)->get()) vcall<void>(listener, 0, anim);
}

// @gow2 00227d60  (GOW1 class3_late_update 0x135388) the listed players not yet run this frame (GOW2: their +0x34
// holds the frame of their last run; GOW1 +0x40)
void class3_late_update2(ObjClass* c) {
    auto* s = reinterpret_cast<Class3Set*>(c);
    g_007f43f8 = 1;
    const u32 n = s->late_count;
    const u32 stamp = render::g_video.frame;
    for (u32 i = 0; i != n; ++i) {
        Obj* a = s->late[i].get();
        auto& last = *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(a) + 0x34);
        if (u32(last) == stamp) continue;
        anim_player_update2(a);
        last = stamp;
    }
}

// @gow2 002269c4  (GOW1 class3_eval_update 0x134108 over GOW2's evaluator: the clip's length is +0x14, its sampling
// step +0x6c; the listener (+0x44, slot 0) is told only while the step moves toward the end it passed; a held clip is
// not ended by a stopped channel when flagged 0x08000000; the fade runs on the anim's rate and time step) the
// evaluator's frame: a new clip opened (slot 3); the time moves on by the step (clamped to one step past the clip),
// wrapping (loop 1), holding (2) or bouncing at either end; the blend weight steps (unless `no_blend`) and a fade-out
// runs down. When a sample is needed (slot 6) the clip is played (slot 2) from the last sampled time to the new one in
// at most one sampling step at a time, and the following anims (+0x48 ring, their +0x60) seek to it and update.
// Returns whether anything changed.
u32 class3_eval_update2(u8* e, u32 no_blend) {
    if (word(e, 0x3c) != word(e, 0x40)) {
        vcall<void>(e, 3);
        set_word(e, 0x40, word(e, 0x3c));
    }
    auto data = [e] { return ptr<u8>(word(e, 0x3c)); };
    auto len_or0 = [&] { return data() ? flt(data(), 0x14) : 0.0f; };
    auto channel_live = [e] { return vcall<u32>(ptr<u8>(word(e, 0x50)), 9) != 0; };
    auto tell = [e] {
        if (u8* l = ptr<u8>(word(e, 0x44))) vcall<void>(l, 0, e);
    };
    {
        f32 t = class3_eval_dt2(e) + flt(e, 0xc);
        const f32 len = len_or0();
        const f32 lim = len + class3_eval_dt2(e);
        if (!(t < lim)) t = lim;
        set_flt(e, 0xc, t);
        if (!(t - flt(data(), 0x14) <= 0.0f)) {   // past the end
            if (word(e, 0x44) && class3_eval_dt2(e) > 0.0f) tell();
            const u32 flags = word(e, 0x30);
            if (flags & 1) {
                const f32 l = flt(data(), 0x14);
                f32 nt = flt(e, 0xc) - l;
                const f32 lm = l + class3_eval_dt2(e);
                if (nt >= lm) nt = lm;
                set_flt(e, 0xc, nt);
                if (!channel_live() && (word(e, 0x30) & 0x10000)) set_word(e, 0x30, word(e, 0x30) | 0x10);
                set_word(e, 0x14, 0);
            } else if (flags & 2) {
                f32 l = flt(data(), 0x14);
                const f32 lm = l + class3_eval_dt2(e);
                if (l >= lm) l = lm;
                set_flt(e, 0xc, l);
                if (!channel_live() && !(word(e, 0x30) & 0x08000000u)) set_word(e, 0x30, word(e, 0x30) | 0x10);
            } else {
                const f32 l = flt(data(), 0x14);
                f32 nt = l - (flt(e, 0xc) - l);
                const f32 lm = l + class3_eval_dt2(e);
                if (nt >= lm) nt = lm;
                set_flt(e, 0xc, nt);
                set_flt(e, 0x10, -flt(e, 0x10));
                set_flt(e, 0x14, flt(data(), 0x14) + class3_eval_dt2(e));
            }
        } else if (!(t >= 0.0f)) {   // before the start
            if (word(e, 0x44) && class3_eval_dt2(e) < 0.0f) tell();
            const u32 flags = word(e, 0x30);
            if (flags & 1) {
                const f32 l = flt(data(), 0x14);
                f32 nt = l + flt(e, 0xc);
                const f32 lm = l + class3_eval_dt2(e);
                if (!(nt < lm)) nt = lm;
                set_flt(e, 0xc, nt);
            } else if (flags & 2) {
                f32 v = len_or0() + class3_eval_dt2(e);
                if (!(v <= 0.0f)) v = 0.0f;
                set_flt(e, 0xc, v);
            } else {
                f32 nt = -flt(e, 0xc);
                const f32 lm = len_or0() + class3_eval_dt2(e);
                if (!(nt < lm)) nt = lm;
                set_flt(e, 0xc, nt);
                set_flt(e, 0x10, -flt(e, 0x10));
                set_flt(e, 0x14, -class3_eval_dt2(e));
            }
        }
    }
    if (!no_blend) class3_eval_blend_step2(e);
    if (word(e, 0x30) & 0x80) {
        u8* anim = ptr<u8>(word(ptr<u8>(word(e, 0x50)), 0x14));
        const f32 was = flt(e, 0x38);
        const f32 speed = flt(anim, 0x2c);
        const f32 f = was - speed * obj_time_rate2(reinterpret_cast<ObjHdr*>(anim), s16(u16(*reinterpret_cast<be<u16>*>(anim + 0x2a))));
        set_flt(e, 0x38, f);
        if (f <= 0.0f) set_word(e, 0x30, (word(e, 0x30) & ~0x80u) | 0x10);
    }
    const f32 w = flt(e, 0x1c) * flt(e, 0x20) * flt(e, 0x28);
    if (!vcall<u32>(e, 6, w)) return w != flt(e, 0x2c) ? 1 : 0;

    f32 from = flt(e, 0x14);
    const f32 cur = flt(e, 0xc);
    const f32 step = flt(data(), 0x6c);
    const f32 q = (from + 1.0f / 4096.0f) / step;   // fctiwz: toward 0, saturating (NaN: the minimum)
    const s32 k = std::isnan(q) ? INT32_MIN : q >= 2147483648.0f ? INT32_MAX : q < -2147483648.0f ? INT32_MIN : s32(q);
    f32 dir;
    if (!(from >= cur)) {
        dir = step;
        const f32 edge = step * f32(s32(u32(k) + 1));
        if (cur > edge) {
            vcall<void>(e, 2, from, edge);
            from = edge;
        }
    } else {
        dir = -step;
        const f32 edge = step * f32(s32(u32(k) - 1));
        if (!(cur >= edge)) {
            vcall<void>(e, 2, from, edge);
            from = edge;
        }
    }
    if (!(step >= std::fabs(cur - from))) {
        do {
            const f32 to = from + dir;
            vcall<void>(e, 2, from, to);
            from = to;
        } while (step < std::fabs(cur - from));
    }
    vcall<void>(e, 2, from, cur);
    set_flt(e, 0xc, cur);
    set_flt(e, 0x2c, w);
    set_word(e, 0x34, word(e, 0x30));
    set_flt(e, 0x14, cur);
    u8* head = e + 0x48;
    for (u8* n = ptr<u8>(word(e, 0x48)); n != head; n = ptr<u8>(word(n, 0))) {
        u8* a = ptr<u8>(word(ptr<u8>(word(n, 8)), 0x60));
        anim_player_seek2(a, flt(e, 0xc));
        anim_player_update2(reinterpret_cast<Obj*>(a));
    }
    return 1;
}

// @gow2 00227880  every track's slot 3 (GOW1 class3_track_update 0x134f10; the fade runs on the anim's rate and time
// step): a fading track runs its fade down (then is dead), each live evaluator updates and a dead one is removed.
// Returns whether anything changed.
u32 class3_track_update2(u8* t) {
    if (word(t, 0x14) & 0x80) {
        u8* anim = ptr<u8>(word(ptr<u8>(word(t, 0x24)), 0x14));
        const f32 was = flt(t, 0x1c);
        const f32 speed = flt(anim, 0x2c);
        const f32 f = was - speed * obj_time_rate2(reinterpret_cast<ObjHdr*>(anim), s16(u16(*reinterpret_cast<be<u16>*>(anim + 0x2a))));
        set_flt(t, 0x1c, f);
        if (f <= 0.0f) set_word(t, 0x14, (word(t, 0x14) & ~0x80u) | 0x10);
    }
    u32 changed = 0;
    u8* head = t + 0xc;
    u8* e = c3_first(head);
    while (c3_link_of(e) != addr_of(head)) {
        if (word(e, 0x30) & 0x10) {
            u8* next = c3_next(e);
            class3_track_remove_eval2(t, e);
            e = next;
        } else {
            changed |= class3_eval_update2(e, 0);
            e = c3_next(e);
        }
    }
    return changed;
}

// @gow2 002186c8  the pose track's slot 4 (GOW1 class3_pose_track_update 0x126964; the fade on the anim's rate and
// time step, the clip id a 16-bit word at +0x1e): like slot 3, but each live evaluator first adds its clip's id to the
// set (both bytes hashed, high first), updates without stepping its blend (the channel did that), and when it changed
// ORs its three joint masks (+0x70 / +0xf0 / +0x170) into the channel's (+0x84 / +0x104 / +0x184, +0x28 halfwords).
// +0x2c becomes the number that changed.
u32 class3_pose_track_update2(u8* t, PoseClipSet2* set) {
    if (word(t, 0x14) & 0x80) {
        u8* anim = ptr<u8>(word(ptr<u8>(word(t, 0x24)), 0x14));
        const f32 was = flt(t, 0x1c);
        const f32 speed = flt(anim, 0x2c);
        const f32 f = was - speed * obj_time_rate2(reinterpret_cast<ObjHdr*>(anim), s16(u16(*reinterpret_cast<be<u16>*>(anim + 0x2a))));
        set_flt(t, 0x1c, f);
        if (f <= 0.0f) set_word(t, 0x14, (word(t, 0x14) & ~0x80u) | 0x10);
    }
    auto hash_byte = [set](u32 b) {
        const u32 x = ((u32(set->hash) >> 8) ^ b) & 0xff;
        set->sum += x;
        set->hash = u16((x + set->hash) * set->mul + set->add);
    };
    u32 changed = 0, n_changed = 0;
    u8* head = t + 0xc;
    u8* e = c3_first(head);
    while (c3_link_of(e) != addr_of(head)) {
        if (word(e, 0x30) & 0x10) {
            u8* next = c3_next(e);
            class3_track_remove_eval2(t, e);
            e = next;
            continue;
        }
        const u32 id = u16(*reinterpret_cast<const be<u16>*>(ptr<u8>(word(e, 0x3c)) + 0x1e));
        const u32 count = set->count;
        hash_byte(id >> 8);
        hash_byte(id & 0xff);
        if (count < 100) {
            set->count = count + 1;
            set->ids[count] = id;
        }
        const u32 r = class3_eval_update2(e, 1);
        if (r) {
            ++n_changed;
            u8* ch = ptr<u8>(word(t, 0x24));
            for (u32 i = 0; i < word(t, 0x28); ++i)
                for (u32 m = 0; m < 3; ++m) {
                    auto* dst = reinterpret_cast<be<u16>*>(ch + 0x84 + m * 0x80 + i * 2);
                    *dst = u16(u16(*dst) | u16(*reinterpret_cast<const be<u16>*>(e + 0x70 + m * 0x80 + i * 2)));
                }
        }
        changed |= r;
        e = c3_next(e);
    }
    set_word(t, 0x2c, n_changed);
    return changed;
}

namespace {
u32 morph_groups2(u32 values) { return (values >> 4) + 1; }   // mask halfwords of a list
u32 at_word2(u32 table, u32 i) { return *ptr<be<u32>>(table + i * 4); }
}  // namespace

// @gow2 00228fb4  the morph track's slot 3 (GOW1 morph_track_update 0x136954; the fade on the anim's rate and time
// step; the next evaluator read after the update): the evaluators update without blending, and the masks of each one
// that changed (+0x74) are ORed into the track's (+0x40)
u32 morph_track_update2(u8* t) {
    if (word(t, 0x14) & 0x80) {
        u8* anim = ptr<u8>(word(ptr<u8>(word(t, 0x24)), 0x14));
        const f32 was = flt(t, 0x1c);
        const f32 speed = flt(anim, 0x2c);
        const f32 f = was - speed * obj_time_rate2(reinterpret_cast<ObjHdr*>(anim), s16(u16(*reinterpret_cast<be<u16>*>(anim + 0x2a))));
        set_flt(t, 0x1c, f);
        if (f <= 0.0f) set_word(t, 0x14, (word(t, 0x14) & ~0x80u) | 0x10);
    }
    u32 changed = 0;
    u8* head = t + 0xc;
    u8* e = c3_first(head);
    while (c3_link_of(e) != addr_of(head)) {
        if (word(e, 0x30) & 0x10) {
            u8* next = c3_next(e);
            class3_track_remove_eval2(t, e);
            e = next;
            continue;
        }
        const u32 r = class3_eval_update2(e, 1);
        if (r) {
            auto* dst = ptr<be<u16>>(word(t, 0x40));
            const auto* src = ptr<be<u16>>(word(e, 0x74));
            for (u32 i = 0; i < word(t, 0x34); ++i, dst += 0x3e, src += 0x3e)
                for (u32 g = 0; g < morph_groups2(at_word2(word(t, 0x2c), i)); ++g) dst[g] = u16(u16(dst[g]) | u16(src[g]));
        }
        changed |= r;
        e = c3_next(e);
    }
    return changed;
}

// @gow2 00228d0c  the morph channel's slot 5 (GOW1 morph_channel_update 0x1365a0; the anim's flag 4 (+0x28) in place
// of GOW1's +0x2c word): the weights normalised, the channel's masks (+0x78) cleared, every live track updated (a dead
// one removed); anything changed runs the output pass (slot 2). On the first two idle frames after that the outputs
// (+0x70) are refreshed from the idle copies (+0x74).
void morph_channel_update2(u8* ch) {
    class3_channel_normalize2(ch);
    {
        auto* masks = ptr<be<u16>>(word(ch, 0x78));
        for (u32 i = 0; i < word(ch, 0x24); ++i, masks += 0x3e)
            for (u32 g = 0; g < morph_groups2(at_word2(word(ch, 0x64), i)); ++g) masks[g] = 0;
    }
    u32 changed = u16(*reinterpret_cast<const be<u16>*>(ptr<u8>(word(ch, 0x14)) + 0x28)) & 4;
    set_word(ch, 0x5c, 0);
    u8* head = ch + 0x18;
    u8* t = c3_first(head);
    while (c3_link_of(t) != addr_of(head)) {
        if (word(t, 0x14) & 0x10) {
            u8* next = c3_next(t);
            class3_channel_remove_track2(ch, t);
            t = next;
        } else {
            changed |= vcall<u32>(t, 3);
            t = c3_next(t);
        }
    }
    if (changed) {
        vcall<void>(ch, 2);
        set_word(ch, 0x124, 0);
        return;
    }
    const u32 idle = word(ch, 0x124);
    if (idle > 1) return;
    set_word(ch, 0x124, idle + 1);
    for (u32 i = 0; i < word(ch, 0x24); ++i)
        std::memcpy(ptr<u8>(at_word2(word(ch, 0x70), i)), ptr<u8>(at_word2(word(ch, 0x74), i)), at_word2(word(ch, 0x64), i) << 1);   // @lib gow2 0036ade0 memcpy
}

// @gow2 00228bd0  the morph evaluator's slot 3 (GOW1 morph_eval_open 0x136464): opened like any evaluator, then each
// list's masks (+0x74, 0x7c bytes apart) and delta buffer (+0x5c, its value count +0x60 words) cleared, and the clip
// played (slot 2) from the start (+0x14) to the time (+0xc)
void morph_eval_open2(u8* e) {
    class3_eval_open2(e);
    auto* masks = ptr<be<u16>>(word(e, 0x74));
    for (u32 i = 0; i < word(e, 0x68); ++i, masks += 0x3e) {
        for (u32 g = 0; g < morph_groups2(at_word2(word(e, 0x60), i)); ++g) masks[g] = 0;
        std::memset(ptr<u8>(at_word2(word(e, 0x5c), i)), 0, at_word2(word(e, 0x60), i) << 2);   // @lib gow2 00376e44 memset
    }
    vcall<void>(e, 2, flt(e, 0x14), flt(e, 0xc));
}

// @gow2 004113e4  the morph evaluator's slot 6 (GOW1 morph_eval_needs_sample 0x37fdfc): a live evaluator at a non-zero
// weight needs a sample when its flags or its time changed
u32 morph_eval_needs_sample2(u8* e, f32 w) {
    if (s32(word(e, 0x30)) < 0 || w == 0.0f) return 0;
    if (word(e, 0x34) != word(e, 0x30)) return 1;
    return flt(e, 0xc) != flt(e, 0x14) ? 1 : 0;
}

// @gow2 002292dc  the morph evaluator's slot 7 (GOW1 morph_eval_mark_data 0x136b50): the clip is now the opened one;
// the masks are cleared
void morph_eval_mark_data2(u8* e) {
    set_word(e, 0x40, word(e, 0x3c));
    auto* masks = ptr<be<u16>>(word(e, 0x74));
    for (u32 i = 0; i < word(e, 0x68); ++i, masks += 0x3e)
        for (u32 g = 0; g < morph_groups2(at_word2(word(e, 0x60), i)); ++g) masks[g] = 0;
}

}  // namespace gowc::engine

namespace gowc::engine {

namespace {
u8* link_obj2(u32 link) { return link ? ptr<u8>(link - 4) : nullptr; }
u32 obj_link2(u8* o) { return o ? addr_of(o) + 4 : 0; }
u32 rd32_2(const u8* p) { return *reinterpret_cast<const be<u32>*>(p); }
}  // namespace

// @gow2 00211a3c  (GOW1 class3_channel_uses_heap 0x120bcc; the level's heap is at +0x9c in GOW2, +0x74 in GOW1) 1 when an
// evaluator of the channel plays clip data that lives in the level's heap
u32 class3_channel_uses_heap2(u8* ch, const u8* level) {
    u32 r = 0;
    u8* head = ch + 0x18;
    for (u8* t = link_obj2(rd32_2(head)); obj_link2(t) != addr_of(head); t = link_obj2(rd32_2(t + 4))) {
        u8* eh = t + 0xc;
        for (u8* e = link_obj2(rd32_2(eh)); obj_link2(e) != addr_of(eh); e = link_obj2(rd32_2(e + 4))) {
            const u32 clip = rd32_2(e + 0x3c);
            if (clip == 0) continue;
            const u32 heap = rd32_2(level + 0x9c);
            if (heap == addr_of(mem::heap_of(clip))) r |= 1;
        }
    }
    return r;
}

// @gow2 0020ef88  (GOW1 anim_player_uses_heap 0x1179c4, the same code) nonzero when any channel of the animation player
// still plays clips out of the level's heap
u32 anim_player_uses_heap2(u8* anim, const u8* level) {
    u32 r = 0;
    u8* head = anim + 0x20;
    for (u8* n = (*reinterpret_cast<bep<u8>*>(head)).get(); n != head; n = (*reinterpret_cast<bep<u8>*>(n)).get())
        r |= class3_channel_uses_heap2(n ? n - 4 : nullptr, level);
    return r;
}

// @gow2 00224efc  a pointer into a clip bank moved to another loaded copy: the copies of entry `key`'s kind (offsets from
// the bank at +0x18 + kind * 4, chained by +0x30, flag 0x20000 at +8 a copy going away) are searched for the one `old`
// lies in (the nearest at or below it); the first other live copy gets `old`'s offset from `key`. 0 when there is none
u32 clip_bank_relocate2(u8* bank, u8* key, u32 old) {
    const u32 first = rd32_2(bank + 0x18 + rd32_2(key) * 4);
    if (first == 0) return 0;
    s32 best = 0x7fffffff;
    u32 in = 0;
    for (u32 off = first; off != 0;) {
        const u32 e = addr_of(bank) + off;
        const s32 d = s32(old - e);
        if (!(rd32_2(ptr<u8>(e) + 8) & 0x20000) && d >= 0 && best > d) best = d, in = e;
        off = rd32_2(ptr<u8>(e) + 0x30);
    }
    for (u32 off = first; off != 0;) {
        const u32 e = addr_of(bank) + off;
        if (!(rd32_2(ptr<u8>(e) + 8) & 0x20000) && in != e) return e + old - addr_of(key);
        off = rd32_2(ptr<u8>(e) + 0x30);
    }
    return 0;
}

// @gow2 00212888  a channel's clips that live in the level's heap moved to another loaded copy: each track's clip (+0x20)
// and each evaluator's clip (+0x3c; its bank entry found by the clip's index +0x1e over the bank's entries' counts,
// +0x12 of them from +0x18, each count at +0xc), the evaluator restarted on the new one. 0 when a clip has no copy
u32 class3_channel_relink2(u8* ch, const u8* level) {
    u8* head = ch + 0x18;
    for (u8* t = link_obj2(rd32_2(head)); obj_link2(t) != addr_of(head); t = link_obj2(rd32_2(t + 4))) {
        if (const u32 clip = rd32_2(t + 0x20); clip != 0 && rd32_2(level + 0x9c) == addr_of(mem::heap_of(clip))) {
            const u32 n = clip_bank_relocate2(ptr<u8>(rd32_2(ch + 0xc)), ptr<u8>(clip), clip);
            if (n == 0) return 0;
            *reinterpret_cast<be<u32>*>(t + 0x20) = n;
        }
        u8* eh = t + 0xc;
        for (u8* e = link_obj2(rd32_2(eh)); obj_link2(e) != addr_of(eh); e = link_obj2(rd32_2(e + 4))) {
            const u32 clip = rd32_2(e + 0x3c);
            if (clip == 0 || rd32_2(level + 0x9c) != addr_of(mem::heap_of(clip))) continue;
            const u32 b = rd32_2(ch + 0xc);
            u8* bank = ptr<u8>(b);
            u32 idx = u16(*reinterpret_cast<const be<u16>*>(ptr<u8>(clip) + 0x1e));
            const u32 cnt = u16(*reinterpret_cast<const be<u16>*>(bank + 0x12));
            u8* key = nullptr;
            for (u32 i = 0; i < cnt; ++i) {
                u8* ent = ptr<u8>(b + rd32_2(bank + 0x18 + i * 4));
                const u32 c = rd32_2(ent + 0xc);
                if (c > idx) { key = ent; break; }
                idx -= c;
            }
            const u32 n = clip_bank_relocate2(bank, key, clip);
            if (n == 0) return 0;
            *reinterpret_cast<be<u32>*>(e + 0x3c) = n;
            class3_eval_after_init2(e, ptr<u8>(n));
        }
    }
    return 1;
}

// @gow2 0020eed0  the animation player's channels' level-heap clips moved to other loaded copies: 0 as soon as one
// channel cannot be
u32 anim_player_relink2(u8* anim, const u8* level) {
    u8* head = anim + 0x20;
    for (u8* n = (*reinterpret_cast<bep<u8>*>(head)).get(); n != head; n = (*reinterpret_cast<bep<u8>*>(n)).get())
        if (class3_channel_relink2(n ? n - 4 : nullptr, level) == 0) return 0;
    return 1;
}

}  // namespace gowc::engine

namespace gowc::engine {

// @gow2 0020f768  (GOW1 class3_free_type 0x1181e8) a channel back to its size class's pool (+0x48 + type * 4) of the
// object's class 3 level (its pools made first when they are not yet)
void class3_free_type2(void* obj, s32 type, void* ch) {
    Class3Level2* l = class3_level_of2(obj);
    if (!l->sized) class3_ensure_pools2(l);
    mem::pool_free(level_pool2(l, 0x48 + u32(type) * 4), ch);
}

// @gow2 0020f810  (GOW1 anim_player_free_channels 0x118290) every channel of the player's ring (+0x20) unlinked,
// destructed (slot 0) and freed (its size class at +0x2c)
void anim_player_free_channels2(Obj* anim) {
    auto* head = reinterpret_cast<u8*>(anim) + 0x20;
    for (u8* n = (*reinterpret_cast<bep<u8>*>(head)).get(); n != head;) {
        u8* ch = n ? n - 4 : nullptr;
        n = (*reinterpret_cast<bep<u8>*>(n)).get();
        const s32 type = s32(*reinterpret_cast<be<s32>*>(ch + 0x2c));
        auto& next = *reinterpret_cast<bep<u8>*>(ch + 4);
        auto& prev = *reinterpret_cast<bep<u8>*>(ch + 8);
        u8* p = prev.get();
        *reinterpret_cast<bep<u8>*>(p) = next.get();
        u8* nx = next.get();
        next = nullptr;
        *reinterpret_cast<bep<u8>*>(nx + 4) = p;
        prev = nullptr;
        vcall<void>(ch, 0);
        class3_free_type2(anim, type, ch);
    }
}

// @gow2 0020f8f8 @gow2 0020f930  (GOW1 anim_player_release 0x1183b0) the animation player's channels freed, it is detached
void anim_player_release2(Obj* anim) {
    anim_player_free_channels2(anim);
    obj_detach(anim);
}

}  // namespace gowc::engine
