// SuperMedo God of War Collection PC - decompiled GOW1: std::sort of an evaluator slot's 0x18-byte knots by
// their time (component/knot_sort.cpp).
#pragma once
#include "gowc/types.h"

namespace gowc::component {

// _Sort(first, last, ideal); the callers pass the knot count as ideal
void knot_sort(void* first, void* last, s32 ideal);   // 0x439898
// the knot vector's "vector<T> too long" (ends the process)
[[noreturn]] void knot_vec_xlen(void* vec);   // 0x43a430

}  // namespace gowc::component
