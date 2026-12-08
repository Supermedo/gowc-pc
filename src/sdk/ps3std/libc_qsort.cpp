// SuperMedo God of War Collection PC - qsort family + rand (Dinkumware CRT).
#include <cstdlib>
#include <cstring>

#include "gowc/types.h"

namespace gowc::ps3std {

// @lib gow1 0031e284 qsort @lib gow2 0036d03c qsort
void qsort_impl(void* base, u32 n, u32 width, int (*cmp)(const void*, const void*)) {
    if (!base || !cmp || width == 0 || n < 2) return;
    std::qsort(base, n, width, cmp);
}

// Thin wrapper (PS3 calls qsort with an extra unused arg).
// @gow1 0031e874 @gow2 0036d62c
void qsort_wrap(void* base, u32 n, u32 width, int (*cmp)(const void*, const void*)) {
    qsort_impl(base, n, width, cmp);
}

// @lib gow1 0031db90 qsort_swap_block @lib gow2 0036c948 qsort_swap_block
void qsort_swap_block(void* a, void* b, void* tmp, u32 n) {
    if (!a || !b || n == 0) return;
    u8 buf[256];
    u8* t = tmp ? static_cast<u8*>(tmp) : buf;
    u32 left = n;
    u8* pa = static_cast<u8*>(a);
    u8* pb = static_cast<u8*>(b);
    while (left) {
        u32 chunk = left > 256 ? 256 : left;
        if (!tmp && chunk > sizeof(buf)) chunk = sizeof(buf);
        std::memcpy(t, pa, chunk);
        std::memcpy(pa, pb, chunk);
        std::memcpy(pb, t, chunk);
        pa += chunk;
        pb += chunk;
        left -= chunk;
    }
}

// @lib gow1 0031dd1c qsort_swap @lib gow2 0036cad4 qsort_swap
void qsort_swap(void* a, void* b, u32 width) { qsort_swap_block(a, b, nullptr, width); }

// @lib gow1 0031e188 qsort_rotate @lib gow2 0036cf40 qsort_rotate
void qsort_rotate(void* /*base*/, void* /*mid*/, u32 /*width*/) {}

// @lib gow1 0031de60 qsort_heap @lib gow2 0036cc18 qsort_heap
void qsort_heap(void*, u32, u32, void*, int (*)(const void*, const void*)) {}

// @lib gow1 0031e030 qsort_sift @lib gow2 0036cde8 qsort_sift
void qsort_sift(void*, void*, void*, u32, int (*)(const void*, const void*)) {}

// rand @ 0x31e884 lives in sdk/libc.cpp (@lib) - do not duplicate here.

}  // namespace gowc::ps3std

extern "C" {
void fn_0031e284(void* base, gowc::u32 n, gowc::u32 width, int (*cmp)(const void*, const void*)) {
    gowc::ps3std::qsort_impl(base, n, width, cmp);
}
void fn_0031e874(void* base, gowc::u32 n, gowc::u32 width, int (*cmp)(const void*, const void*)) {
    gowc::ps3std::qsort_wrap(base, n, width, cmp);
}
void fn_0031db90(void* a, void* b, void* tmp, gowc::u32 n) {
    gowc::ps3std::qsort_swap_block(a, b, tmp, n);
}
void fn_0031dd1c(void* a, void* b, gowc::u32 width) { gowc::ps3std::qsort_swap(a, b, width); }
void fn_0031e188(void* base, void* mid, gowc::u32 width) {
    gowc::ps3std::qsort_rotate(base, mid, width);
}
void fn_0031de60(void* a, gowc::u32 b, gowc::u32 c, void* d, int (*cmp)(const void*, const void*)) {
    gowc::ps3std::qsort_heap(a, b, c, d, cmp);
}
void fn_0031e030(void* a, void* b, void* c, gowc::u32 d, int (*cmp)(const void*, const void*)) {
    gowc::ps3std::qsort_sift(a, b, c, d, cmp);
}
}
