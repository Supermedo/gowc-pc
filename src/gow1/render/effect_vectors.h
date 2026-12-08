// SuperMedo God of War Collection PC - decompiled GOW1: the effect file's std::vector instantiations
// (0x3b6298-0x3bf930 in the PS3 code: one copy of each vector member per element type). Each is a small
// typed function over the shared algorithm in dinkum_vector.h; the effect readers, copies and builders in
// effect_file.cpp call them where the PS3 code calls the out-of-line copies.
#pragma once
#include "gow1/render/dinkum_vector.h"
#include "gow1/render/effect_file.h"
#include "sdk/ps3std/string.h"

namespace gowc::render {

// a string's copy constructor (another instantiation of basic_string(const basic_string&))
void string_copy(game::StdString* s, const game::StdString* right);   // 0x3b6a38
// 0x3b5c98  std::string::assign(const char*): the out-of-line copy the TinyXML / XPath / shader path code calls
ps3std::string* string_assign(ps3std::string* s, const char* p);

// vector<EffectState>
[[noreturn]] void state_vec_xlen();                                                              // 0x3b7818
void state_vec_tidy(ps3std::vector<EffectState>* v);                                             // 0x3b6520
void state_vec_copy(ps3std::vector<EffectState>* d, const ps3std::vector<EffectState>* s);       // 0x3b7a50
ps3std::vector<EffectState>* state_vec_assign(ps3std::vector<EffectState>* d,
                                              const ps3std::vector<EffectState>* s);              // 0x3b8a98
void state_vec_insert_n(ps3std::vector<EffectState>* v, EffectState* where, u32 n, const EffectState* val);   // 0x3bed38

// vector<EffectParam>
[[noreturn]] void param_vec_xlen();                                                              // 0x3b7de0
void param_vec_tidy(ps3std::vector<EffectParam>* v);                                             // 0x3b65d8
void param_vec_copy(ps3std::vector<EffectParam>* d, const ps3std::vector<EffectParam>* s);       // 0x3b8018
ps3std::vector<EffectParam>* param_vec_assign(ps3std::vector<EffectParam>* d,
                                              const ps3std::vector<EffectParam>* s);              // 0x3b9350
void param_vec_insert_n(ps3std::vector<EffectParam>* v, EffectParam* where, u32 n, const EffectParam* val);   // 0x3bbd80

// vector<EffectPassBody>
[[noreturn]] void body_vec_xlen();                                                               // 0x3b6af8
bool body_vec_buy(ps3std::vector<EffectPassBody>* v, u32 n);                                     // 0x3b6e00
ps3std::vector<EffectPassBody>* body_vec_assign(ps3std::vector<EffectPassBody>* d,
                                                const ps3std::vector<EffectPassBody>* s);         // 0x3ba368
void body_vec_insert_n(ps3std::vector<EffectPassBody>* v, EffectPassBody* where, u32 n,
                       const EffectPassBody* val);                                               // 0x3ba7b8

// vector<EffectPass>, vector<EffectStateBlock>, vector<EffectParamBlock>, vector<EffectTechnique>
[[noreturn]] void pass_vec_xlen();                                                               // 0x3b75e0
void pass_vec_insert_n(ps3std::vector<EffectPass>* v, EffectPass* where, u32 n, const EffectPass* val);   // 0x3bc8b0
[[noreturn]] void state_block_vec_xlen();                                                        // 0x3b73a8
void state_block_vec_insert_n(ps3std::vector<EffectStateBlock>* v, EffectStateBlock* where, u32 n,
                              const EffectStateBlock* val);                                      // 0x3be2a8
[[noreturn]] void param_block_vec_xlen();                                                        // 0x3b6f38
void param_block_vec_insert_n(ps3std::vector<EffectParamBlock>* v, EffectParamBlock* where, u32 n,
                              const EffectParamBlock* val);                                      // 0x3b9c68
[[noreturn]] void technique_vec_xlen();                                                          // 0x3b7170
void technique_vec_insert_n(ps3std::vector<EffectTechnique>* v, EffectTechnique* where, u32 n,
                            const EffectTechnique* val);                                         // 0x3bd748

// the per-type pieces the generic copies / readers in effect_file.cpp need
template <class T> struct EffectVec;
#define GOWC_EFFECT_VEC(T, prefix)                                                     \
    template <> struct EffectVec<T> {                                                  \
        static constexpr dinkum::Xlen xlen = prefix##_vec_xlen;                        \
        static constexpr auto insert_n = prefix##_vec_insert_n;                        \
    };
GOWC_EFFECT_VEC(EffectState, state)
GOWC_EFFECT_VEC(EffectParam, param)
GOWC_EFFECT_VEC(EffectPassBody, body)
GOWC_EFFECT_VEC(EffectPass, pass)
GOWC_EFFECT_VEC(EffectStateBlock, state_block)
GOWC_EFFECT_VEC(EffectParamBlock, param_block)
GOWC_EFFECT_VEC(EffectTechnique, technique)
#undef GOWC_EFFECT_VEC

}  // namespace gowc::render
