// SuperMedo God of War Collection PC - GOW1 renderer: boost::shared_ptr / weak_ptr reference counts.
//
// The renderer keeps its effects and shaders in boost::shared_ptr / weak_ptr (PS3 layout: {px, pn}, 8 bytes).
// pn points at a boost::detail::sp_counted_base:
//   +0 vtable  (slot 2 dispose(): destroys the owned object; slot 3 destroy(): deletes the count block)
//   +4 use_count   (strong references)
//   +8 weak_count  (weak references, plus one for all strong references together)
// The PS3 code inlines every add_ref/release as a lwarx/stwcx. loop; these helpers are that code. The counts
// are big-endian words in game memory, so the atomic update is a compare-and-swap on the stored bytes.
#pragma once
#include "gowc/types.h"

namespace gowc::render {

struct SharedCount;
struct SharedCountVt {
    void (*destruct)(SharedCount* self);   // 0x00 ~sp_counted_base()
    void (*destroy_self)(SharedCount* self);   // 0x04 deleting destructor
    void (*dispose)(SharedCount* self);    // 0x08 releases the owned object (use_count reached 0)
    void (*destroy)(SharedCount* self);    // 0x0c deletes this count block (weak_count reached 0)
    void* (*get_deleter)(SharedCount* self);   // 0x10
};

struct SharedCount {
    bep<const SharedCountVt> vt;   // +0x00
    be<s32> use_count;             // +0x04
    be<s32> weak_count;            // +0x08
};
GOWC_OFFSET(SharedCount, use_count, 0x04);
GOWC_OFFSET(SharedCount, weak_count, 0x08);
GOWC_SIZE(SharedCount, 0x0c);

// sp_counted_impl_p<T> for a T with a virtual destructor: dispose deletes the object through its vtable
struct SharedCountPtr : SharedCount {
    bep<void> px;                  // +0x0c
};
GOWC_SIZE(SharedCountPtr, 0x10);

extern const SharedCountVt g_shared_count_base_vt;   // 0x4d7de0 sp_counted_base
extern const SharedCountVt g_shared_count_ptr_vt;    // 0x4d9910 sp_counted_impl_p<polymorphic T>
extern const SharedCountVt g_shared_count_ptr_vt2;   // 0x4d9958 the same for another T
extern const SharedCountVt g_shared_count_ptr_vt3;   // 0x4d81f8 the same for the font shader
extern const SharedCountVt g_shared_count_ptr_vt4;   // 0x4d7fa0 the same for effect values
extern const SharedCountVt g_shared_count_ptr_vt5;   // 0x4d81c8 the same for a model file's material block
extern const SharedCountVt g_shared_count_ptr_vt6;   // 0x4d8310 the same for materials
extern const SharedCountVt g_shared_count_ptr_vt7;   // 0x4d7dc0 the same for draw-context holds
extern const SharedCountVt g_shared_count_ptr_vt8;   // 0x4d82a0 the same for basic shaders
extern const SharedCountVt g_shared_count_ptr_vt9;   // 0x4d82f0 the same for effect render targets
extern const SharedCountVt g_shared_count_tag_vt;    // 0x4d85e8 the same for binder tags (type reader)
extern const SharedCountVt g_shared_count_type_vt;   // 0x4d8618 the same for component types
extern const SharedCountVt g_shared_count_eval_float_vt;    // 0x4d94b0 the same for fx float evaluators
extern const SharedCountVt g_shared_count_eval_bool_vt;     // 0x4d9490 the same for fx bool evaluators
extern const SharedCountVt g_shared_count_eval_vector_vt;   // 0x4d8380 the same for fx vector evaluators
extern const SharedCountVt g_shared_count_eval_color_vt;    // 0x4d8360 the same for fx color evaluators

// a count block for `px` (use 1, weak 1), as shared_ptr<T>(px) makes it (inlined everywhere)
SharedCountPtr* shared_count_new(void* px, const SharedCountVt* vt = &g_shared_count_ptr_vt);


// boost::throw_exception (0x10aa8c): does nothing in this build
void boost_throw_exception(const void* exception);

// boost::shared_ptr<T> / boost::weak_ptr<T> as stored in PS3 objects.
template <class T>
struct SharedPtr {
    bep<T> px;              // +0x00 the object
    bep<SharedCount> pn;    // +0x04 its count block (null for an empty pointer)
};
static_assert(sizeof(SharedPtr<int>) == 8);
template <class T>
using WeakPtr = SharedPtr<T>;

// Atomically adds `delta` to a big-endian counter; returns the new value (lwarx/addi/stwcx.).
inline s32 atomic_add(be<s32>* counter, s32 delta) {
    u32* raw = reinterpret_cast<u32*>(counter);
    u32 old_raw = __atomic_load_n(raw, __ATOMIC_SEQ_CST);
    for (;;) {
        s32 value = s32(bswap(old_raw)) + delta;
        u32 new_raw = bswap(u32(value));
        if (__atomic_compare_exchange_n(raw, &old_raw, new_raw, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST))
            return value;
    }
}

// sp_counted_base::add_ref_copy()
inline void shared_add_ref(SharedCount* pn) {
    atomic_add(&pn->use_count, 1);
}

// sp_counted_base::weak_release(): delete the count block when the last weak reference goes.
inline void weak_release(SharedCount* pn) {
    if (atomic_add(&pn->weak_count, -1) == 0) pn->vt->destroy(pn);
}

// sp_counted_base::release(): dispose of the object when the last strong reference goes, then drop the
// weak reference all strong references hold together.
inline void shared_release(SharedCount* pn) {
    if (atomic_add(&pn->use_count, -1) == 0) {
        pn->vt->dispose(pn);
        weak_release(pn);
    }
}

void shared_release_out(SharedCount* pn);   // 0x3b60c0 the same, out of line
void shared_count_destruct(bep<SharedCount>* pn);   // 0x408440 ~shared_count (the field's block, if any)

// sp_counted_base::add_ref_lock(): weak_ptr::lock(). Adds a strong reference unless the object is gone;
// returns false when use_count was already 0.
inline bool shared_add_ref_lock(SharedCount* pn) {
    u32* raw = reinterpret_cast<u32*>(&pn->use_count);
    u32 old_raw = __atomic_load_n(raw, __ATOMIC_SEQ_CST);
    for (;;) {
        s32 value = s32(bswap(old_raw));
        if (value == 0) return false;
        u32 new_raw = bswap(u32(value + 1));
        if (__atomic_compare_exchange_n(raw, &old_raw, new_raw, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST))
            return true;
    }
}

// shared_ptr::operator=: takes `pn` (already counted) and releases the old count
template <class T>
inline void shared_reset(SharedPtr<T>& p, T* px, SharedCount* pn) {
    SharedCount* old = p.pn.get();
    p.pn = pn;
    p.px = px;
    if (old) shared_release(old);
}

}  // namespace gowc::render
