// SuperMedo God of War Collection PC - decompiled GOW1: the compiled shader's std::vector instantiations
// (see shader_vectors.h). The _Xlen of these types is inlined in each (a length_error built and thrown).
#include "gow1/render/shader_vectors.h"

#include <cstring>

#include "sdk/ps3std/exception.h"

namespace gowc::render {

namespace {
[[noreturn]] void vector_too_long() { ps3std::throw_length_error("vector<T> too long"); }
}  // namespace

// @gow1 003c99a0 @gow2 003d3334  _Ucopy of 16-bit values: one memmove
be<u16>* u16_ucopy(const be<u16>* f, const be<u16>* l, be<u16>* d) {
    const u32 bytes = u32(reinterpret_cast<const u8*>(l) - reinterpret_cast<const u8*>(f)) & ~1u;
    std::memmove(d, f, bytes);
    return reinterpret_cast<be<u16>*>(reinterpret_cast<u8*>(d) + bytes);
}

// @gow1 003cc708 @gow2 003d6088
bool u16_vec_buy(ps3std::vector<be<u16>>* v, u32 n) { return dinkum::buy(v, n, vector_too_long); }

// @gow1 003cc370 @gow2 003d5cf0
void vertex_param_vec_insert_n(ps3std::vector<VertexParam>* v, VertexParam* where, u32 n, const VertexParam* val) {
    dinkum::insert_n(v, where, n, *val, vector_too_long);
}

// @gow1 003ccf10 @gow2 003d6890
void pass_ptr_vec_insert_n(ps3std::vector<bep<CompiledPass>>* v, bep<CompiledPass>* where, u32 n,
                           const bep<CompiledPass>* val) {
    dinkum::insert_n(v, where, n, *val, vector_too_long);
}

// @gow1 003cd918 @gow2 003d7298
void fragment_param_vec_insert_n(ps3std::vector<FragmentParam>* v, FragmentParam* where, u32 n,
                                 const FragmentParam* val) {
    dinkum::insert_n(v, where, n, *val, vector_too_long);
}

namespace {
struct VertexParamOps : dinkum::SortOps<VertexParamOps, VertexParam, dinkum::HashLess> {
    static dinkum::SortRange<VertexParam> partition(VertexParam* f, VertexParam* l) { return vertex_param_partition(f, l); }
    static void sort(VertexParam* f, VertexParam* l, s32 ideal) { vertex_param_sort(f, l, ideal); }
};
struct SamplerParamOps : dinkum::SortOps<SamplerParamOps, SamplerParam, dinkum::HashLess> {
    static dinkum::SortRange<SamplerParam> partition(SamplerParam* f, SamplerParam* l) { return sampler_param_partition(f, l); }
    static void sort(SamplerParam* f, SamplerParam* l, s32 ideal) { sampler_param_sort(f, l, ideal); }
};
struct FragmentParamOps : dinkum::SortOps<FragmentParamOps, FragmentParam, dinkum::HashLess> {
    static void swap(FragmentParam* a, FragmentParam* b) { fragment_param_swap(a, b); }
    static void rotate(FragmentParam* f, FragmentParam* m, FragmentParam* l) { fragment_param_rotate(f, m, l); }
    static void adjust_heap(FragmentParam* f, s32 hole, s32 bottom, FragmentParam val) {
        fragment_param_adjust_heap(f, hole, bottom, val);
    }
    static dinkum::SortRange<FragmentParam> partition(FragmentParam* f, FragmentParam* l) { return fragment_param_partition(f, l); }
    static void sort(FragmentParam* f, FragmentParam* l, s32 ideal) { fragment_param_sort(f, l, ideal); }
};
}  // namespace

// @gow1 003ca658 @gow2 003d3fd8
dinkum::SortRange<VertexParam> vertex_param_partition(VertexParam* first, VertexParam* last) {
    return dinkum::unguarded_partition<VertexParamOps>(first, last);
}

// @gow1 003cb020 @gow2 003d49a0
void vertex_param_sort(VertexParam* first, VertexParam* last, s32 ideal) {
    dinkum::sort<VertexParamOps>(first, last, ideal);
}

// @gow1 003c9b68 @gow2 003d34f8
dinkum::SortRange<SamplerParam> sampler_param_partition(SamplerParam* first, SamplerParam* last) {
    return dinkum::unguarded_partition<SamplerParamOps>(first, last);
}

// @gow1 003cb8f0 @gow2 003d5270
void sampler_param_sort(SamplerParam* first, SamplerParam* last, s32 ideal) {
    dinkum::sort<SamplerParamOps>(first, last, ideal);
}

// @gow1 003ce920 @gow2 003d82a0  iter_swap: a copy of *a, *a = *b, *b = the copy
void fragment_param_swap(FragmentParam* a, FragmentParam* b) { dinkum::swap_values(a, b); }

// @gow1 003cc850 @gow2 003d61d0
void fragment_param_rotate(FragmentParam* first, FragmentParam* mid, FragmentParam* last) {
    dinkum::rotate(first, mid, last);
}

// @gow1 003cf4f8 @gow2 003d8e78  (_Push_heap inlined, with its own copy of val)
void fragment_param_adjust_heap(FragmentParam* first, s32 hole, s32 bottom, FragmentParam val) {
    dinkum::adjust_heap<FragmentParamOps>(first, hole, bottom, val);
}

// @gow1 003cee88 @gow2 003d8808
dinkum::SortRange<FragmentParam> fragment_param_partition(FragmentParam* first, FragmentParam* last) {
    return dinkum::unguarded_partition<FragmentParamOps>(first, last);
}

// @gow1 003cff48 @gow2 003d98c8
void fragment_param_sort(FragmentParam* first, FragmentParam* last, s32 ideal) {
    dinkum::sort<FragmentParamOps>(first, last, ideal);
}

}  // namespace gowc::render
