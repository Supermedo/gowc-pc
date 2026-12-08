// SuperMedo God of War Collection PC - decompiled GOW1: small shared_ptr+flag helpers used by the
// assets TU (copies / swaps / less / equal). Layout: {px, pn, flag0, flag1}.
#include "gow1/assets/shared_handle.h"

#include <cstdint>

namespace gowc::assets {

// @gow1 002c8318 @gow2 0032bc28 @gow1 002c8354 @gow2 0032bc64
void shared_handle_copy(SharedHandle* dst, const SharedHandle* src) {
    dst->px = src->px.get();
    render::SharedCount* pn = src->pn.get();
    dst->pn = pn;
    if (pn) render::shared_add_ref(pn);
    dst->flag0 = src->flag0;
}

// @gow1 002c8390 @gow2 0032bca0 @gow1 002c8540 @gow2 0032be50
void shared_handle_swap(SharedHandle* a, SharedHandle* b) {
    SharedHandle tmp = *a;
    *a = *b;
    *b = tmp;
}

// @gow1 002c83e4 @gow2 0032bcf4 @gow1 002c85e8 @gow2 0032bef8
void shared_handle_copy_clear_flag1(SharedHandle* dst, const SharedHandle* src) {
    shared_handle_copy(dst, src);
    dst->flag1 = 0;
}

// @gow1 002c8430 @gow2 0032bd40 @gow1 002c8594 @gow2 0032bea4
void shared_handle_copy_flags(SharedHandle* dst, const SharedHandle* src) {
    shared_handle_copy(dst, src);
    dst->flag1 = src->flag1;
}

// @gow1 002c8634 @gow2 0032bf44
SharedHandle* shared_handle_copy_set_flag1(SharedHandle* dst, SharedHandle* src) {
    src->flag1 = 1;
    shared_handle_copy(dst, src);
    return dst;
}

// @gow1 002c8484 @gow2 0032bd94
void shared_handle_swap_flags(SharedHandle* a, SharedHandle* b) {
    u8 f0 = a->flag0;
    a->flag0 = b->flag0;
    b->flag0 = f0;
    void* px = a->px.get();
    render::SharedCount* pn = a->pn.get();
    u8 f1a = a->flag1;
    u8 f1b = b->flag1;
    a->px = b->px.get();
    a->pn = b->pn.get();
    b->px = px;
    b->pn = pn;
    a->flag1 = f1b;
    b->flag1 = f1a;
}

// @gow1 002c84f8 @gow2 0032be08
u8 shared_handle_px_less(const SharedHandle* a, const SharedHandle* b) {
    return uintptr_t(a->px.get()) < uintptr_t(b->px.get());
}

// @gow1 002c8518 @gow2 0032be28 @gow1 0041e244 @gow2 0046d17c @gow1 00426c58 @gow2 00475b90
u8 shared_handle_px_equal(const SharedHandle* a, const SharedHandle* b) {
    return a->px.get() == b->px.get();
}

}  // namespace gowc::assets
