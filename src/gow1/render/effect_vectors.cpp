// SuperMedo God of War Collection PC - decompiled GOW1: the effect file's std::vector instantiations (see
// effect_vectors.h). Every function here is one out-of-line copy in the PS3 code; the algorithm is the
// shared one in dinkum_vector.h. The element assignments the PS3 inlines into them are the member
// operator= below (untagged where the PS3 has no out-of-line copy).
#include "gow1/render/effect_vectors.h"

#include "sdk/ps3std/exception.h"

namespace gowc::render {

namespace {

// shared_ptr::operator= (inlined everywhere): the object pointer, then the count block when it differs
template <class T>
void assign_shared(SharedPtr<T>* d, const SharedPtr<T>& s) {
    d->px = s.px;
    SharedCount* np = s.pn.get();
    SharedCount* op = d->pn.get();
    if (np == op) return;
    if (np) shared_add_ref(np);
    if (op) shared_release(op);
    d->pn = np;
}

[[noreturn]] void vector_too_long() { ps3std::throw_length_error("vector<T> too long"); }

}  // namespace

// @gow1 003b5c98 @gow2 003d2ef8  (assign(p, strlen(p)), the substring case through assign(*this, off, n))
ps3std::string* string_assign(ps3std::string* s, const char* p) { return &s->assign(p); }

// @gow1 003b6a38 @gow2 003c0d50  (_Tidy(false), then assign(right, 0, npos))
void string_copy(game::StdString* s, const game::StdString* right) { game::copy_construct(s, right); }

// ---- element assignments

// @gow1 003b6eb4 @gow2 003c11cc
EffectNames& EffectNames::operator=(const EffectNames& o) {
    game::assign(&name, &o.name);
    game::assign(&semantic, &o.semantic);
    return *this;
}
EffectParam& EffectParam::operator=(const EffectParam& o) {
    game::assign(&name, &o.name);
    assign_shared(&value, o.value);
    return *this;
}
EffectState& EffectState::operator=(const EffectState& o) {
    game::assign(&names.name, &o.names.name);
    game::assign(&names.semantic, &o.names.semantic);
    state = o.state;
    assign_shared(&value, o.value);
    return *this;
}
// @gow1 003b9bb0 @gow2 003c3ec8
EffectPassBody& EffectPassBody::operator=(const EffectPassBody& o) {
    game::assign(&names.name, &o.names.name);
    game::assign(&names.semantic, &o.names.semantic);
    state_vec_assign(&states, &o.states);
    param_vec_assign(&params, &o.params);
    return *this;
}
EffectPass& EffectPass::operator=(const EffectPass& o) {
    game::assign(&names.name, &o.names.name);
    game::assign(&names.semantic, &o.names.semantic);
    body_vec_assign(&bodies, &o.bodies);
    return *this;
}
EffectStateBlock& EffectStateBlock::operator=(const EffectStateBlock& o) {
    names = o.names;
    state_vec_assign(&states, &o.states);
    return *this;
}
EffectParamBlock& EffectParamBlock::operator=(const EffectParamBlock& o) {
    names = o.names;
    param_vec_assign(&params, &o.params);
    return *this;
}
// @gow1 003bad40 @gow2 003c5058  (the three vector assignments inlined)
EffectTechnique& EffectTechnique::operator=(const EffectTechnique& o) {
    id = o.id;
    dinkum::assign(&passes, &o.passes, pass_vec_xlen);
    dinkum::assign(&state_blocks, &o.state_blocks, state_block_vec_xlen);
    dinkum::assign(&param_blocks, &o.param_blocks, param_block_vec_xlen);
    return *this;
}

// ---- element copies (the vector copies inlined)

// @gow1 003b7c00 @gow2 003c1f18
EffectStateBlock::EffectStateBlock(const EffectStateBlock& o) : names(o.names) { state_vec_copy(&states, &o.states); }
// @gow1 003b81a0 @gow2 003c24b8
EffectParamBlock::EffectParamBlock(const EffectParamBlock& o) : names(o.names) { param_vec_copy(&params, &o.params); }
// @gow1 003b8670 @gow2 003c2988
EffectPass::EffectPass(const EffectPass& o) : names(o.names) {
    if (body_vec_buy(&bodies, o.bodies.size()))
        bodies.last = dinkum::ucopy(o.bodies.begin_ptr(), o.bodies.end_ptr(), bodies.first.get());
}

// ---- vector<EffectState>

// @gow1 003b7818 @gow2 003c1b30
void state_vec_xlen() { vector_too_long(); }
// @gow1 003b6520 @gow2 003c0838
void state_vec_tidy(ps3std::vector<EffectState>* v) { dinkum::tidy(v); }
// @gow1 003b7a50 @gow2 003c1d68
void state_vec_copy(ps3std::vector<EffectState>* d, const ps3std::vector<EffectState>* s) {
    dinkum::copy_construct(d, s, state_vec_xlen);
}
// @gow1 003b8a98 @gow2 003c2db0
ps3std::vector<EffectState>* state_vec_assign(ps3std::vector<EffectState>* d, const ps3std::vector<EffectState>* s) {
    return dinkum::assign(d, s, state_vec_xlen);
}
// @gow1 003bed38 @gow2 003c9050
void state_vec_insert_n(ps3std::vector<EffectState>* v, EffectState* where, u32 n, const EffectState* val) {
    dinkum::insert_n(v, where, n, *val, state_vec_xlen);
}

// ---- vector<EffectParam>

// @gow1 003b7de0 @gow2 003c20f8
void param_vec_xlen() { vector_too_long(); }
// @gow1 003b65d8 @gow2 003c08f0
void param_vec_tidy(ps3std::vector<EffectParam>* v) { dinkum::tidy(v); }
// @gow1 003b8018 @gow2 003c2330
void param_vec_copy(ps3std::vector<EffectParam>* d, const ps3std::vector<EffectParam>* s) {
    dinkum::copy_construct(d, s, param_vec_xlen);
}
// @gow1 003b9350 @gow2 003c3668
ps3std::vector<EffectParam>* param_vec_assign(ps3std::vector<EffectParam>* d, const ps3std::vector<EffectParam>* s) {
    return dinkum::assign(d, s, param_vec_xlen);
}
// @gow1 003bbd80 @gow2 003c6098
void param_vec_insert_n(ps3std::vector<EffectParam>* v, EffectParam* where, u32 n, const EffectParam* val) {
    dinkum::insert_n(v, where, n, *val, param_vec_xlen);
}

// ---- vector<EffectPassBody>

// @gow1 003b6af8 @gow2 003c0e10
void body_vec_xlen() { vector_too_long(); }
// @gow1 003b6e00 @gow2 003c1118
bool body_vec_buy(ps3std::vector<EffectPassBody>* v, u32 n) { return dinkum::buy(v, n, body_vec_xlen); }
// @gow1 003ba368 @gow2 003c4680
ps3std::vector<EffectPassBody>* body_vec_assign(ps3std::vector<EffectPassBody>* d,
                                                const ps3std::vector<EffectPassBody>* s) {
    return dinkum::assign(d, s, body_vec_xlen);
}
// @gow1 003ba7b8 @gow2 003c4ad0
void body_vec_insert_n(ps3std::vector<EffectPassBody>* v, EffectPassBody* where, u32 n, const EffectPassBody* val) {
    dinkum::insert_n(v, where, n, *val, body_vec_xlen);
}

// ---- vector<EffectPass>

// @gow1 003b75e0 @gow2 003c18f8
void pass_vec_xlen() { vector_too_long(); }
// @gow1 003bc8b0 @gow2 003c6bc8
void pass_vec_insert_n(ps3std::vector<EffectPass>* v, EffectPass* where, u32 n, const EffectPass* val) {
    dinkum::insert_n(v, where, n, *val, pass_vec_xlen);
}

// ---- vector<EffectStateBlock>

// @gow1 003b73a8 @gow2 003c16c0
void state_block_vec_xlen() { vector_too_long(); }
// @gow1 003be2a8 @gow2 003c85c0
void state_block_vec_insert_n(ps3std::vector<EffectStateBlock>* v, EffectStateBlock* where, u32 n,
                              const EffectStateBlock* val) {
    dinkum::insert_n(v, where, n, *val, state_block_vec_xlen);
}

// ---- vector<EffectParamBlock>

// @gow1 003b6f38 @gow2 003c1250
void param_block_vec_xlen() { vector_too_long(); }
// @gow1 003b9c68 @gow2 003c3f80
void param_block_vec_insert_n(ps3std::vector<EffectParamBlock>* v, EffectParamBlock* where, u32 n,
                              const EffectParamBlock* val) {
    dinkum::insert_n(v, where, n, *val, param_block_vec_xlen);
}

// ---- vector<EffectTechnique>

// @gow1 003b7170 @gow2 003c1488
void technique_vec_xlen() { vector_too_long(); }
// @gow1 003bd748 @gow2 003c7a60
void technique_vec_insert_n(ps3std::vector<EffectTechnique>* v, EffectTechnique* where, u32 n,
                            const EffectTechnique* val) {
    dinkum::insert_n(v, where, n, *val, technique_vec_xlen);
}

}  // namespace gowc::render
