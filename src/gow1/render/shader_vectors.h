// SuperMedo God of War Collection PC - decompiled GOW1: the compiled shader's std::vector instantiations
// (0x3c99a0-0x3cd918; typed functions over dinkum_vector.h, see effect_vectors.h for the scheme).
#pragma once
#include "gow1/render/compiled_shader.h"
#include "gow1/render/dinkum_sort.h"
#include "gow1/render/dinkum_vector.h"
#include "gow1/render/rsx_program.h"

namespace gowc::render {

// vector<be<u16>> (a fragment parameter's microcode offsets)
be<u16>* u16_ucopy(const be<u16>* f, const be<u16>* l, be<u16>* d);                 // 0x3c99a0 (memmove)
bool u16_vec_buy(ps3std::vector<be<u16>>* v, u32 n);                                  // 0x3cc708

void vertex_param_vec_insert_n(ps3std::vector<VertexParam>* v, VertexParam* where, u32 n,
                               const VertexParam* val);                                // 0x3cc370
void pass_ptr_vec_insert_n(ps3std::vector<bep<CompiledPass>>* v, bep<CompiledPass>* where, u32 n,
                           const bep<CompiledPass>* val);                              // 0x3ccf10
void fragment_param_vec_insert_n(ps3std::vector<FragmentParam>* v, FragmentParam* where, u32 n,
                                 const FragmentParam* val);                            // 0x3cd918

// std::sort of the parameter tables by name hash (render_convert_pass 0x229de8; dinkum_sort.h). _Sort is
// called with ideal = the element count.
// vector<VertexParam> (16 bytes; everything but the partition inline)
dinkum::SortRange<VertexParam> vertex_param_partition(VertexParam* first, VertexParam* last);   // 0x3ca658
void vertex_param_sort(VertexParam* first, VertexParam* last, s32 ideal);                      // 0x3cb020
// vector<SamplerParam> (12 bytes)
dinkum::SortRange<SamplerParam> sampler_param_partition(SamplerParam* first, SamplerParam* last);   // 0x3c9b68
void sampler_param_sort(SamplerParam* first, SamplerParam* last, s32 ideal);                       // 0x3cb8f0
// vector<FragmentParam> (24 bytes, a vector inside: swap, rotate and _Adjust_heap are out of line too)
void fragment_param_swap(FragmentParam* a, FragmentParam* b);                                   // 0x3ce920
void fragment_param_rotate(FragmentParam* first, FragmentParam* mid, FragmentParam* last);      // 0x3cc850
void fragment_param_adjust_heap(FragmentParam* first, s32 hole, s32 bottom, FragmentParam val); // 0x3cf4f8
dinkum::SortRange<FragmentParam> fragment_param_partition(FragmentParam* first, FragmentParam* last);   // 0x3cee88
void fragment_param_sort(FragmentParam* first, FragmentParam* last, s32 ideal);                // 0x3cff48

}  // namespace gowc::render
