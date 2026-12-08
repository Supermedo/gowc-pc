// SuperMedo God of War Collection PC - decompiled GOW1: the class 3 keyed evaluators that own their target
// words.
//
// A track's evaluator maker (slot 2 of the track vtables 0x4d3e30.., A's class3_track_make_eval*) has two
// ways to make an evaluator: mode 0 or mode bit 2 make one that writes into the track's shared targets
// (+0x5c = the track's +0x28 list); mode bit 1 alone makes one of a derived type that allocates its own
// targets: +0x5c a list of +0x68 buffers, buffer i sized by the track's sizes list (+0x2c, kept at +0x60)
// times the word size, all from the class 3 level's size-classed pools. The derived destructor gives them
// back, then runs the base one.
//
// Seven families (base vtable -> derived vtable, word size, slot 2):
//   0x4d3e48 -> 0x4d3e70  2  0x377df8 held 16-bit (make 0x379048)
//   0x4d3aa8 -> 0x4d3ad0  4  0x376f88 float (make 0x378e58)
//   0x4d3c78 -> 0x4d3ca0  4  0x3776c0 32-bit integers (make 0x379428)
//   0x4d3b90 -> 0x4d3bb8  4  0x378530 flag words (make 0x379238)
//   0x4d3d60 -> 0x4d3d88  4  0x3799f8 fixed point (make 0x379618)
//   0x4d3f70 -> 0x4d3f98  4  0x375fc8 held float (make 0x378c68)
//   0x4d4058 -> 0x4d4080  2  0x375890 16-bit integers (make 0x379808, which nothing calls)
// PS3 quirk kept: for the 2-byte families the list of buffer pointers is also sized count x 2 bytes (not
// count x 4), so it relies on the size class being large enough.
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"

namespace gowc::engine {

using C3ChFn = void (*)();
#define C3K(f) reinterpret_cast<C3ChFn>(f)

// world_class.cpp (A)
u32* class3_sized_info(void* obj);
u8* class3_track_alloc_eval(u8* track);
void class3_eval_init(u8* e, u8* data, u8* owner);
void class3_eval_destruct(u8* e);
void class3_eval_open(u8* e);
u32 c3ev_entries(void* e);
u32 c3ch_ret0(void*);
u32 class3_eval_needs_sample(u8* e, f32 w);
void class3_eval_mark_data(u8* e);
u32 class3_eval_lists(u8* e);
// anim_flags.cpp (A) / anim_b.cpp
void flag_eval_advance(u8* e, f32 t0, f32 t1);
void fixed_eval_advance(u8* e, f32 t0, f32 t1);
void step_eval_advance(u8* e, f32 t0, f32 t1);
void step16_eval_advance(u8* e, f32 t0, f32 t1);
void s32_eval_advance(u8* e, f32 t0, f32 t1);
void s16_eval_advance(u8* e, f32 t0, f32 t1);

namespace {

template <class T>
T& at(u8* base, u32 off) { return *reinterpret_cast<T*>(base + off); }

// The size-classed pool for n bytes (info: the level's stride at +0, its pool list at +0x14).
mem::Pool* sized_pool(const u32* info, u32 bytes) {
    const auto* w = reinterpret_cast<const be<u32>*>(info);
    const u32 idx = bytes / u32(w[0]);
    return ptr<bep<mem::Pool>>(u32(w[5]))[idx].get();
}

const u32* eval_sized_info(u8* e) {
    u8* ch = at<bep<u8>>(e, 0x50).get();
    return class3_sized_info(at<bep<u8>>(ch, 0x14).get());
}

// The derived destructor: each owned buffer, then the list, back to its pool; then the base destructor.
void owned_destruct(u8* e, u32 word) {
    const u32* info = eval_sized_info(e);
    const u32 n = at<be<u32>>(e, 0x68);
    const be<u32>* sizes = at<bep<be<u32>>>(e, 0x60).get();
    const be<u32>* bufs = at<bep<be<u32>>>(e, 0x5c).get();
    for (u32 i = 0; i < n; ++i) mem::pool_free(sized_pool(info, u32(sizes[i]) * word), ptr<u8>(u32(bufs[i])));
    mem::pool_free(sized_pool(info, n * word), at<bep<u8>>(e, 0x5c).get());
    class3_eval_destruct(e);
}

}  // namespace

// The derived destructors of the 4-byte families (both slots of each derived vtable).
// @gow1 0037b6dc @gow2-open 0040ce88 @gow1 0037cab4 @gow2-open 0040e1e0 @gow1 0037b858 @gow1 0037c3c0 @gow1 0037bb50 @gow1 0037b9d4 @gow2-open 0040d004
// @gow1 0037be48 @gow1 0037cdac @gow2-open 0040e898 @gow2-open 0040edac @gow2-open 0040e53c @gow1 0037c71c @gow2-open 0040dd6c @gow2-open 0040dee8 @gow2-open 0040e064 @gow2-open 0040eab4 @gow1 0037bfc4
void class3_eval_owned_destruct(u8* e) { owned_destruct(e, 4); }

// The same for the 2-byte families (0x4d3e70, 0x4d4080).
// @gow1 0037c938 @gow2-open 0040ec30 @gow1 0037bccc @gow2-open 0040d180 @gow2-open 0040cd0c @gow1 0037aea0 @gow1 0037cc30 @gow2-open 0040ef28
void class3_eval_owned16_destruct(u8* e) { owned_destruct(e, 2); }

// The 16-bit integer evaluators' base destructor: the common one (copies with their own vtable).
// @gow1 0037a748 @gow1 0037a6ac
void class3_eval_s16_destruct(u8* e) { class3_eval_destruct(e); }

namespace {

#define OWNED_VT(name, dtor, advance, slot4)                                                                  \
    const C3ChFn name[] = {C3K(dtor),       C3K(dtor),          C3K(advance),                 C3K(class3_eval_open), \
                           C3K(slot4),      C3K(c3ch_ret0),     C3K(class3_eval_needs_sample), C3K(class3_eval_mark_data)}
OWNED_VT(k_c3ev_3e70, class3_eval_owned16_destruct, step16_eval_advance, c3ev_entries);   // @gow1 004d3e70
OWNED_VT(k_c3ev_3ad0, class3_eval_owned_destruct, float_eval_advance, c3ev_entries);      // @gow1 004d3ad0
OWNED_VT(k_c3ev_3ca0, class3_eval_owned_destruct, s32_eval_advance, class3_eval_lists);   // @gow1 004d3ca0
OWNED_VT(k_c3ev_3bb8, class3_eval_owned_destruct, flag_eval_advance, c3ev_entries);       // @gow1 004d3bb8
OWNED_VT(k_c3ev_3d88, class3_eval_owned_destruct, fixed_eval_advance, c3ev_entries);      // @gow1 004d3d88
OWNED_VT(k_c3ev_3f98, class3_eval_owned_destruct, step_eval_advance, c3ev_entries);       // @gow1 004d3f98
OWNED_VT(k_c3ev_4080, class3_eval_owned16_destruct, s16_eval_advance, class3_eval_lists); // @gow1 004d4080
OWNED_VT(k_c3ev_4058, class3_eval_s16_destruct, s16_eval_advance, class3_eval_lists);     // @gow1 004d4058
#undef OWNED_VT

// The mode-1 evaluator: the base init, the derived vtable, then its own target buffers.
u8* make_owned(u8* track, u8* data, const C3ChFn* vt, u32 word) {
    u8* e = class3_track_alloc_eval(track);
    const u32 first = at<be<u32>>(track, 0x30);
    const u32 count = at<be<u32>>(track, 0x34);
    const u32 sizes = at<be<u32>>(track, 0x2c);
    class3_eval_init(e, data, at<bep<u8>>(track, 0x24).get());
    at<bep<const C3ChFn>>(e, 0) = vt;
    at<be<u32>>(e, 0x64) = first;
    at<be<u32>>(e, 0x68) = count;
    at<be<u32>>(e, 0x6c) = 0u;
    at<be<u32>>(e, 0x5c) = 0u;
    at<be<u32>>(e, 0x60) = sizes;
    const u32* info = eval_sized_info(e);
    const u32 n = at<be<u32>>(e, 0x68);
    at<bep<u8>>(e, 0x5c) = static_cast<u8*>(mem::pool_alloc(sized_pool(info, n * word)));
    for (u32 i = 0; i < n; ++i) {
        const u32 sz = ptr<be<u32>>(sizes)[i];
        void* buf = mem::pool_alloc(sized_pool(eval_sized_info(e), sz * word));
        at<bep<be<u32>>>(e, 0x5c).get()[i] = addr_of(buf);
    }
    return e;
}

}  // namespace

// The owning evaluator for the family whose base vtable is `base` (its PS3 address, 0x4d3e48 ..; see the
// table above). For A's class3_track_make_eval*: mode != 0 without bit 2 but with bit 1 makes this one.
void* class3_track_make_eval_owned(void* track, u8* data, u32 base) {
    u8* t = static_cast<u8*>(track);
    switch (base) {
        case 0x4d3e48: return make_owned(t, data, k_c3ev_3e70, 2);
        case 0x4d3aa8: return make_owned(t, data, k_c3ev_3ad0, 4);
        case 0x4d3c78: return make_owned(t, data, k_c3ev_3ca0, 4);
        case 0x4d3b90: return make_owned(t, data, k_c3ev_3bb8, 4);
        case 0x4d3d60: return make_owned(t, data, k_c3ev_3d88, 4);
        case 0x4d3f70: return make_owned(t, data, k_c3ev_3f98, 4);
        case 0x4d4058: return make_owned(t, data, k_c3ev_4080, 2);
        default: return nullptr;
    }
}

// The 16-bit integer track's evaluator maker (no track vtable names it): mode 0 or bit 2 an evaluator over
// the track's targets, bit 1 alone one with its own.
// @gow1 00379808
void* class3_track_make_eval_s16(void* track, u8* data, u32 mode) {
    u8* t = static_cast<u8*>(track);
    if (mode != 0 && !(mode & 2)) return (mode & 1) ? make_owned(t, data, k_c3ev_4080, 2) : nullptr;
    u8* e = class3_track_alloc_eval(t);
    const u32 first = at<be<u32>>(t, 0x30);
    const u32 count = at<be<u32>>(t, 0x34);
    class3_eval_init(e, data, at<bep<u8>>(t, 0x24).get());
    at<be<u32>>(e, 0x5c) = 0u;
    at<be<u32>>(e, 0x60) = 0u;
    at<bep<const C3ChFn>>(e, 0) = k_c3ev_4058;
    at<be<u32>>(e, 0x64) = first;
    at<be<u32>>(e, 0x68) = count;
    at<be<u32>>(e, 0x6c) = 0u;
    at<be<u32>>(e, 0x5c) = u32(at<be<u32>>(t, 0x28));
    at<be<u32>>(e, 0x60) = u32(at<be<u32>>(t, 0x2c));
    return e;
}

}  // namespace gowc::engine
