// SuperMedo God of War Collection PC - decompiled GOW1: out-of-line vector members of the render unit's
// small element types, written over the library algorithms (render/dinkum_vector.h).
// push_back is the library's inline one (in place while there is room, else _Insert_n(end(), 1, val), here
// with _Insert_n inlined into the copy); the _Xlen they raise is assets::vector_xlen.
#include "gow1/assets/std_error.h"
#include "gow1/render/debug_labels.h"
#include "gow1/render/dinkum_vector.h"
#include "sdk/ps3std/string.h"

namespace gowc::render {

namespace {

template <class T>
void insert_n(ps3std::vector<T>* v, T* where, u32 count, const T* val) {
    dinkum::insert_n(v, where, count, *val, assets::vector_xlen);
}

}  // namespace

// @gow1 003c6b30 @gow2 003d01a0  @gow1 003c66ac @gow2 003cfd1c  vector<u16>::push_back (the font tables, the fragment parameters)
void u16_vec_push_back(ps3std::vector<be<u16>>* v, const be<u16>* val) {
    dinkum::push_back(v, *val, insert_n<be<u16>>);
}

// @gow1 003c7378 @gow2 003d09e8  vector<f32>::push_back (the font tables)
void f32_vec_push_back(ps3std::vector<be<f32>>* v, const be<f32>* val) {
    dinkum::push_back(v, *val, insert_n<be<f32>>);
}

// @gow1 003aed28 @gow2 003b9ed8  vector<u32>::push_back (the handle pool)
void u32_vec_push_back(ps3std::vector<be<u32>>* v, const be<u32>* val) {
    dinkum::push_back(v, *val, insert_n<be<u32>>);
}

// @gow1 003af64c @gow2 003ba7fc  vector<u32>::_Buy(n): empty, then storage for n (false for 0)
bool u32_vec_buy(ps3std::vector<be<u32>>* v, u32 n) { return dinkum::buy(v, n, assets::vector_xlen); }

// @gow1 003c8318 @gow2 003d1880  vector<DebugLabel>::_Insert_n(where, count, val) (the element is the debug
// drawer's label, a string and seven words, not a pair of strings as an earlier version had it: its copies move the
// words at +0x1c..+0x34 one by one)
void label_vec_insert_n(ps3std::vector<DebugLabel>* v, DebugLabel* where, u32 count, const DebugLabel* val) {
    dinkum::insert_n(v, where, count, *val, assets::vector_xlen);
}

}  // namespace gowc::render
