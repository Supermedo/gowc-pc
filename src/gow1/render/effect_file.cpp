// SuperMedo God of War Collection PC - decompiled GOW1: effect files (see effect_file.h).
#include "sdk/cxxrt.h"
#include "gow1//render/effect_file.h"
#include "gow1/render/effect_vectors.h"

#include <cstring>

#include "gow1/core/reader.h"
#include "gow1/core/stream.h"
#include "gow1/mem/heap.h"
#include "gow1/render/font.h"
#include "sdk/libc.h"
#include "sdk/ps3std/exception.h"

// not decompiled yet
extern "C" {
}

namespace gowc::render {

namespace {

// the values' destructors (each resets to the base vtable 0x4d7f88; 'destroy' also frees)
void value_dtor(EffectValue* v);
void value_destroy(EffectValue* v);
void value_write(EffectValue* v, core::Stream* s);
void number_dtor(EffectValue* v);
void number_destroy(EffectValue* v);
void number_write(EffectValue* v, core::Stream* s);
void struct_dtor(EffectValue* v);
void struct_destroy(EffectValue* v);
void struct_write(EffectValue* v, core::Stream* s);
void string_dtor(EffectValue* v);
void string_destroy(EffectValue* v);
void string_write(EffectValue* v, core::Stream* s);

const EffectValueVt g_effect_value_vt = {value_dtor, value_destroy, value_write};     // @gow1 004d7f88 @gow2 00512f98
const EffectValueVt g_effect_number_vt = {number_dtor, number_destroy, number_write};   // @gow1 004d7f70 @gow2 00512f80
const EffectValueVt g_effect_struct_vt = {struct_dtor, struct_destroy, struct_write};   // @gow1 004d7f58 @gow2 00512f68
const EffectValueVt g_effect_string_vt = {string_dtor, string_destroy, string_write};   // @gow1 004d7f40 @gow2 00512f50
void effect_file_dtor(EffectFile* f);
void effect_file_destroy(EffectFile* f);
const EffectFileVt g_effect_file_vt = {effect_file_dtor, effect_file_destroy};                   // @gow1 004d7f30 @gow2 00512f40

// the render states an effect can set, by name (the entry after the last gives the unknown id)
struct StateName {
    const char* name;
    u32 id;
};
const StateName kStateNames[] = {   // @gow1 00531828 @gow2 0056c580
    {"AlphaBlendEnable", 0x00}, {"AlphaTestEnable", 0x01}, {"AlphaRef", 0x02}, {"AlphaFunc", 0x03},
    {"BlendFunc", 0x04}, {"BlendFuncSeparate", 0x05}, {"ZEnable", 0x06}, {"ZWriteEnable", 0x07},
    {"ColorMask", 0x08}, {"VertexShader", 0x09}, {"PixelShader", 0x0a}, {"CullFaceEnable", 0x0b},
    {"CullFace", 0x0c}, {"Texture", 0x0d}, {"MinFilter", 0x0e}, {"MagFilter", 0x0f},
    {"MipFilter", 0x10}, {"AddressU", 0x11}, {"AddressV", 0x12}, {"AddressW", 0x13},
    {"Convolution", 0x14}, {nullptr, 0xffffffff},
};

void string_empty(game::StdString* s) {
    s->size = 0;
    s->res = game::StdString::kBufSize - 1;
    s->bx.buf[0] = 0;
}

template <class T>
void copy_shared(SharedPtr<T>* d, const SharedPtr<T>& s) {
    d->px = s.px;
    d->pn = s.pn;
    if (SharedCount* pn = s.pn) shared_add_ref(pn);
}
template <class T>
void release_shared(SharedPtr<T>* p) {
    if (SharedCount* pn = p->pn) shared_release(pn);
}

// vector(const vector&) of the effect types (inlined copies of dinkum::copy_construct; effect_vectors.cpp
// has the out-of-line ones)
template <class T>
void copy_vector(ps3std::vector<T>* d, const ps3std::vector<T>& s) {
    dinkum::copy_construct(d, &s, EffectVec<T>::xlen);
}
// ~vector(): _Tidy()
template <class T>
void destroy_vector(ps3std::vector<T>* v) {
    dinkum::tidy(v);
}

}  // namespace

// @gow1 003b6298 @gow2 003c05b0  shared_ptr<EffectValue>(px): its count block has vtable 0x4d7fa0
void make_shared_value(SharedPtr<EffectValue>* out, EffectValue* px) {
    out->px = px;
    out->pn = nullptr;
    out->pn = shared_count_new(px, &g_shared_count_ptr_vt4);
}

namespace {

// count, then each element read into a temporary and copied in (the readers below)
template <class T, class F>
void read_vector(ps3std::vector<T>* v, core::Reader* r, F read_one) {
    v->construct();
    const u32 count = core::read_be<be<u32>>(r);
    v->reserve(count);
    for (u32 i = 0; i < count; ++i) {
        alignas(4) u8 raw[sizeof(T)];
        T* t = reinterpret_cast<T*>(raw);
        read_one(t, r);
        dinkum::push_back(v, *t, EffectVec<T>::insert_n);
        t->~T();
    }
}

// @gow1 0020856c @gow2 0015e3e4  @gow1 00208520 @gow2 0015e398
void read_names(EffectNames* n, core::Reader* r) {
    string_empty(&n->name);
    string_empty(&n->semantic);
    read_string_into(&n->name, r);
    read_string_into(&n->semantic, r);
}

// the state id for a name (case-insensitive; the end entry's id for an unknown name)
u32 state_id(const char* name) {
    const StateName* n = kStateNames;
    while (n->name && sdk::stricmp(name, n->name) != 0) ++n;
    return n->id;
}

// @gow1 0020b12c @gow2 00160fa4  @gow1 0020b1c4 @gow2 0016103c  the out-of-line copies read straight into the name, which is not
// constructed first (read_param below, as the vector readers inline it, constructs it empty)
void param_read(EffectParam* p, core::Reader* r) {
    read_string_into(&p->name, r);
    make_shared_value(&p->value, read_effect_value(r));
}
void read_param(EffectParam* p, core::Reader* r) {
    string_empty(&p->name);
    param_read(p, r);
}

// @gow1 002085b8 @gow2 0015e430  @gow1 00208668 @gow2 0015e4e0  the names and the state id (the value is left to the caller)
void state_read_head(EffectState* s, core::Reader* r) {
    read_names(&s->names, r);
    s->state = state_id(s->names.name.myptr());
}

// @gow1 0020b25c @gow2 001610d4  @gow1 0020b378 @gow2 001611f0
void read_state(EffectState* s, core::Reader* r) {
    state_read_head(s, r);
    make_shared_value(&s->value, read_effect_value(r));
}

// @gow1 003bdd90 @gow2 003c80a8
void read_params(ps3std::vector<EffectParam>* v, core::Reader* r) { read_vector(v, r, read_param); }
// @gow1 003bff18 @gow2 003ca230  @gow1 0020bc84 @gow2 00161afc  @gow1 0020bca8 @gow2 00161b20  (the two are out-of-line thunks to it)
void read_states(ps3std::vector<EffectState>* v, core::Reader* r) { read_vector(v, r, read_state); }

// @gow1 0020bbd0 @gow2 00161a48  @gow1 0020bccc @gow2 00161b44
void read_pass_body(EffectPassBody* b, core::Reader* r) {
    read_names(&b->names, r);
    read_states(&b->states, r);
    read_params(&b->params, r);
}

// @gow1 003c0ac8 @gow2 003cade0
void read_pass_bodies(ps3std::vector<EffectPassBody>* v, core::Reader* r) { read_vector(v, r, read_pass_body); }

// @gow1 0020bfd0 @gow2 00161e48 @gow2 00162120  @gow1 0020c2a8
// @gow1-inline 0020c380  (0x20c2a8 inlines read_pass_bodies; its loop continues in this split-off block)
void read_pass(EffectPass* p, core::Reader* r) {
    read_names(&p->names, r);
    read_pass_bodies(&p->bodies, r);
}

// @gow1 003c0d68 @gow2 003cb080
void read_passes(ps3std::vector<EffectPass>* v, core::Reader* r) { read_vector(v, r, read_pass); }

// @gow1 0020bc34 @gow2 00161aac  @gow1 0020bd30 @gow2 00161ba8
void read_state_block(EffectStateBlock* b, core::Reader* r) {
    read_names(&b->names, r);
    read_states(&b->states, r);
}
// @gow1 003c04b8 @gow2 003ca7d0
void read_state_blocks(ps3std::vector<EffectStateBlock>* v, core::Reader* r) { read_vector(v, r, read_state_block); }

// @gow1 0020ab4c @gow2 001609c4  @gow1 0020ab9c @gow2 00160a14
void read_param_block(EffectParamBlock* b, core::Reader* r) {
    read_names(&b->names, r);
    read_params(&b->params, r);
}
// @gow1 003bf930 @gow2 003c9c48
void read_param_blocks(ps3std::vector<EffectParamBlock>* v, core::Reader* r) { read_vector(v, r, read_param_block); }

// @gow1 0020bd80 @gow2 00161bf8  @gow1 0020be14 @gow2 00161c8c
void read_technique(EffectTechnique* t, core::Reader* r) {
    t->id = core::read_be<be<u32>>(r);
    read_passes(&t->passes, r);
    read_state_blocks(&t->state_blocks, r);
    read_param_blocks(&t->param_blocks, r);
}

// @gow1 003c13d8 @gow2 003cb6f0
void read_techniques(ps3std::vector<EffectTechnique>* v, core::Reader* r) { read_vector(v, r, read_technique); }

// @gow1 0010f560 @gow2 00187cd8  an unsigned LEB128 number (7 bits a byte from the low end)
void write_uleb(core::Stream* s, u32 n) {
    while (n > 0x7f) {
        core::stream_put(s, u8(n | 0x80));
        n >>= 7;
    }
    core::stream_put(s, u8(n));
}

void write_string(core::Stream* s, const game::StdString* str) {
    write_uleb(s, str->size);
    core::stream_write(s, str->myptr(), str->size);
}

// @gow1 00207110 @gow2 0015cf88  @gow1 00209f24 @gow2 0015fd9c
void write_names(const EffectNames* n, core::Stream* s) {
    write_string(s, &n->name);
    write_string(s, &n->semantic);
}

void write_value(EffectValue* v, core::Stream* s) { v->vt->write(v, s); }

// @gow1 002071d0 @gow2 0015d048
void write_param(const EffectParam* p, core::Stream* s) {
    write_string(s, &p->name);
    write_value(p->value.px.get(), s);
}

// @gow1 0020a194 @gow2 0016000c  (write_names inlined)
void write_state(const EffectState* st, core::Stream* s) {
    write_names(&st->names, s);
    write_value(st->value.px.get(), s);
}

template <class T, class F>
void write_vector(const ps3std::vector<T>* v, core::Stream* s, F write_one) {
    core::stream_write_be(s, v->size());
    for (T* e = v->begin_ptr(); e != v->end_ptr(); ++e) write_one(e, s);
}

// @gow1 00207eb4 @gow2 0015dd2c  @gow1 003b6438 @gow2 003c0750 (a byte-identical copy, the one write_pass calls)
void write_states(const ps3std::vector<EffectState>* v, core::Stream* s) { write_vector(v, s, write_state); }

// @gow1 003b6310 @gow2 003c0628
void write_params(const ps3std::vector<EffectParam>* v, core::Stream* s) { write_vector(v, s, write_param); }

// @gow1 00209b58 @gow2 0015f9d0
void write_pass_body(const EffectPassBody* b, core::Stream* s) {
    write_names(&b->names, s);
    write_states(&b->states, s);
    write_params(&b->params, s);
}

// @gow1 0020987c @gow2 0015f6f4  (the body writer inlined)
void write_pass(const EffectPass* p, core::Stream* s) {
    write_names(&p->names, s);
    write_vector(&p->bodies, s, write_pass_body);
}

// @gow1 00209dac @gow2 0015fc24
void write_state_block(const EffectStateBlock* b, core::Stream* s) {
    write_names(&b->names, s);
    write_states(&b->states, s);
}

// @gow1 00209fec @gow2 0015fe64  (GOW2 inlines write_names, write_vector and write_param)
void write_param_block(const EffectParamBlock* b, core::Stream* s) {
    write_names(&b->names, s);
    write_vector(&b->params, s, write_param);
}

}  // namespace

// ---- copies and destruction (the vectors' element copy constructors and destructors)
// @gow1 003b6a98 @gow2 003c0db0
EffectNames::EffectNames(const EffectNames& o) {
    game::copy_construct(&name, &o.name);
    game::copy_construct(&semantic, &o.semantic);
}
// @gow1 003b6244 @gow2 003c055c  @gow1 00206e54 @gow2 0015cccc  @gow1 00206e78 @gow2 0015ccf0  (the two are out-of-line thunks to it)
EffectNames::~EffectNames() {
    game::destruct(&semantic);
    game::destruct(&name);
}

EffectParam::EffectParam(const EffectParam& o) {
    game::copy_construct(&name, &o.name);
    copy_shared(&value, o.value);
}
// @gow1 00206d5c @gow2 0015cbd4  @gow1 00207c38 @gow2 0015dab0
EffectParam::~EffectParam() {
    release_shared(&value);
    game::destruct(&name);
}

EffectState::EffectState(const EffectState& o) : names(o.names), state(o.state) { copy_shared(&value, o.value); }
// @gow1 00207fa0 @gow2 0015de18  @gow1 00208090 @gow2 0015df08
EffectState::~EffectState() { release_shared(&value); }

// @gow1 003b8358 @gow2 003c2670
EffectPassBody::EffectPassBody(const EffectPassBody& o) : names(o.names) {
    copy_vector(&states, o.states);
    copy_vector(&params, o.params);
}
// @gow1 0020768c @gow2 0015d504  @gow1 00208180 @gow2 0015dff8  (0x208180 inlines the element destructors)
EffectPassBody::~EffectPassBody() {
    destroy_vector(&params);
    destroy_vector(&states);
}

// @gow1 002077e0 @gow2 0015d658  @gow1 00207880 @gow2 0015d6f8
EffectPass::~EffectPass() { destroy_vector(&bodies); }

// @gow1 002074fc @gow2 0015d374  @gow1 002075c4 @gow2 0015d43c
EffectStateBlock::~EffectStateBlock() { destroy_vector(&states); }

// @gow1 00207428 @gow2 0015d2a0  @gow1 0020aa78 @gow2 001608f0
EffectParamBlock::~EffectParamBlock() { destroy_vector(&params); }

// @gow1 003b8768 @gow2 003c2a80
EffectTechnique::EffectTechnique(const EffectTechnique& o) : id(o.id) {
    copy_vector(&passes, o.passes);
    copy_vector(&state_blocks, o.state_blocks);
    copy_vector(&param_blocks, o.param_blocks);
}

// @gow1 0020b494 @gow2 0016130c  the same three vector copies, from separate sources (overflow: "vector<T> too long")
// @gow1 002091b4 @gow2 0015f02c  unused clone
void effect_technique_construct(EffectTechnique* t, u32 id, const ps3std::vector<EffectPass>* passes,
                                const ps3std::vector<EffectStateBlock>* state_blocks,
                                const ps3std::vector<EffectParamBlock>* param_blocks) {
    t->id = id;
    copy_vector(&t->passes, *passes);
    copy_vector(&t->state_blocks, *state_blocks);
    copy_vector(&t->param_blocks, *param_blocks);
}
// ---- building effects in code (no callers in GOW1; each copies its arguments)
// @gow1 002087a8 @gow2 0015e620  @gow1 002087fc @gow2 0015e674
void effect_names_construct(EffectNames* n, const game::StdString* name, const game::StdString* semantic) {
    game::copy_construct(&n->name, name);
    game::copy_construct(&n->semantic, semantic);
}
// @gow1 00209764 @gow2 0015f5dc  @gow1 002097f0 @gow2 0015f668  (the parameter takes ownership of the value)
void effect_param_construct(EffectParam* p, const game::StdString* name, EffectValue* value) {
    game::copy_construct(&p->name, name);
    make_shared_value(&p->value, value);
}
// @gow1 00208850 @gow2 0015e6c8  @gow1 00208904 @gow2 0015e77c  the names and the state id (the value is left to the caller)
void effect_state_construct_head(EffectState* s, const game::StdString* name, const game::StdString* semantic) {
    effect_names_construct(&s->names, name, semantic);
    s->state = state_id(name->myptr());
}
// @gow1 002099e0 @gow2 0015f858  @gow1 00209a9c @gow2 0015f914  names and state id from a head, plus the value
void effect_state_construct(EffectState* s, const EffectState* head, EffectValue* value) {
    game::copy_construct(&s->names.name, &head->names.name);
    game::copy_construct(&s->names.semantic, &head->names.semantic);
    s->state = head->state;
    make_shared_value(&s->value, value);
}
// @gow1 00208d34 @gow2 0015ebac  @gow1 00208da4 @gow2 0015ec1c
void effect_pass_body_construct(EffectPassBody* b, const game::StdString* name, const game::StdString* semantic,
                                const ps3std::vector<EffectState>* states,
                                const ps3std::vector<EffectParam>* params) {
    effect_names_construct(&b->names, name, semantic);
    copy_vector(&b->states, *states);
    copy_vector(&b->params, *params);
}
// @gow1 00208e64 @gow2 0015ecdc  @gow1 00208fa4 @gow2 0015ee1c
void effect_pass_construct(EffectPass* p, const game::StdString* name, const game::StdString* semantic,
                           const ps3std::vector<EffectPassBody>* bodies) {
    effect_names_construct(&p->names, name, semantic);
    copy_vector(&p->bodies, *bodies);
}
// @gow1 002089cc @gow2 0015e844  @gow1 00208a1c @gow2 0015e894
void effect_state_block_construct(EffectStateBlock* b, const game::StdString* name,
                                  const game::StdString* semantic, const ps3std::vector<EffectState>* states) {
    effect_names_construct(&b->names, name, semantic);
    copy_vector(&b->states, *states);
}
// @gow1 00208e14 @gow2 0015ec8c  @gow1 002095d8 @gow2 0015f450
void effect_param_block_construct(EffectParamBlock* b, const game::StdString* name,
                                  const game::StdString* semantic, const ps3std::vector<EffectParam>* params) {
    effect_names_construct(&b->names, name, semantic);
    copy_vector(&b->params, *params);
}
// @gow1 00209078 @gow2 0015eef0
void effect_file_construct(EffectFile* f, const ps3std::vector<EffectTechnique>* techniques) {
    f->vt = &g_effect_file_vt;
    copy_vector(&f->techniques, *techniques);
}
// @gow1 0020bea8 @gow2 00161d20  @gow1 0020bee0 @gow2 00161d58
void effect_file_construct_read(EffectFile* f, core::Reader* r) {
    f->vt = &g_effect_file_vt;
    read_techniques(&f->techniques, r);
}
// @gow1 002089b8 @gow2 0015e830  @gow1 0020bbbc @gow2 00161a34  an empty vector (first/last/end; the allocator word is left)
void effect_vector_construct(ps3std::vector<u8>* v) { v->construct(); }

// @gow1 00205f38 @gow2 0015bdb0  @gow1 00205f48 @gow2 0015bdc0
void effect_value_construct(EffectValue* v, u32 type) {
    v->type = type;
    v->vt = &g_effect_value_vt;
}
// @gow1 002064fc @gow2 0015c374  @gow1 00206574 @gow2 0015c3ec  all flags and values zero
void effect_number_construct(EffectNumber* n, u32 type) {
    n->vt = &g_effect_value_vt;
    n->vt = &g_effect_number_vt;
    for (u8& f : n->flags) f = 0;
    n->type = type;
    for (auto& x : n->value) x = 0.0f;
}
// @gow1 00208718 @gow2 0015e590  @gow1 00208760 @gow2 0015e5d8
void effect_string_construct(EffectString* v, const game::StdString* text) {
    v->vt = &g_effect_value_vt;
    v->type = 15;
    v->vt = &g_effect_string_vt;
    game::copy_construct(&v->text, text);
}
// @gow1 00208490 @gow2 0015e308  @gow1 002084d8 @gow2 0015e350  the out-of-line copies read into the text without constructing it
// first (read_effect_value's inlined copy constructs it empty)
void effect_string_construct_read(EffectString* v, core::Reader* r) {
    v->vt = &g_effect_value_vt;
    v->type = 15;
    v->vt = &g_effect_string_vt;
    read_string_into(&v->text, r);
}
// @gow1 00208bd4 @gow2 0015ea4c  @gow1 00208c84 @gow2 0015eafc  the members copied, the blob copied into a new allocation
void effect_struct_construct(EffectStruct* v, u32 size, const void* data, const ps3std::vector<EffectParam>* members) {
    v->type = 16;
    v->vt = &g_effect_value_vt;
    v->vt = &g_effect_struct_vt;
    copy_vector(&v->members, *members);
    v->size = size;
    v->data = static_cast<u8*>(mem::alloc(size));
    std::memcpy(v->data.get(), data, size);
}
// @gow1 0020abec @gow2 00160a64  @gow1 0020ac98 @gow2 00160b10
void effect_struct_read(EffectStruct* v, core::Reader* r) {
    v->type = 16;
    v->vt = &g_effect_value_vt;
    v->vt = &g_effect_struct_vt;
    read_params(&v->members, r);
    v->size = core::read_be<be<u32>>(r);
    v->data = static_cast<u8*>(mem::alloc(v->size));
    core::reader_read(r, v->data.get(), v->size);
}

// @gow1 002062a4 @gow2 0015c11c  the first state whose name equals 'name' (byte compare, case-sensitive), or null
EffectState* effect_find_state(const ps3std::vector<EffectState>* states, const game::StdString* name) {
    for (EffectState* e = states->begin_ptr(); e != states->end_ptr(); ++e) {
        const game::StdString& n = e->names.name;
        const u32 len = u32(n.size) < u32(name->size) ? u32(n.size) : u32(name->size);
        if (std::memcmp(n.myptr(), name->myptr(), len) == 0 && n.size == name->size) return e;
    }
    return nullptr;
}

namespace {
void value_write(EffectValue*, core::Stream*) { gowc::sdk::pure_virtual_called(); }
// @gow1 00206018 @gow2 0015be90  @gow1 00206024 @gow2 0015be9c
void value_dtor(EffectValue* v) { v->vt = &g_effect_value_vt; }
// @gow1 00205fe8 @gow2 0015be60
void value_destroy(EffectValue* v) {
    value_dtor(v);
    mem::free_checked(v);
}
// @gow1 0020681c @gow2 0015c694  @gow1 00206abc @gow2 0015c934
void number_read(EffectNumber* n, u32 type, core::Reader* r) {
    n->vt = &g_effect_value_vt;
    n->vt = &g_effect_number_vt;
    n->type = type;
    for (u8& f : n->flags) f = core::read_be<u8>(r) != 0;
    for (auto& x : n->value) x = core::read_be<be<f32>>(r);
}
// @gow1 00206030 @gow2 0015bea8  type as u16, four flags, then the 16 floats
void number_write(EffectValue* v, core::Stream* s) {
    auto* n = static_cast<EffectNumber*>(v);
    core::stream_write_be<u16>(s, u16(u32(n->type)));
    for (u8 f : n->flags) core::stream_put(s, f);
    core::stream_write(s, n->value, sizeof(n->value));
}
// @gow1 00206fe0 @gow2 0015ce58  @gow1 00206fa4 @gow2 0015ce1c
void number_dtor(EffectValue* v) { value_dtor(v); }
// @gow1 00206fb0 @gow2 0015ce28
void number_destroy(EffectValue* v) { value_destroy(v); }
// @gow1 00207d30 @gow2 0015dba8
void struct_write(EffectValue* v, core::Stream* s) {
    auto* st = static_cast<EffectStruct*>(v);
    core::stream_write_be<u16>(s, u16(u32(st->type)));
    write_vector(&st->members, s, write_param);
    core::stream_write(s, &st->size, 4);
    core::stream_write(s, st->data.get(), st->size);
}
// @gow1 00207344 @gow2 0015d1bc  @gow1 002072e8 @gow2 0015d160  the blob freed, then the members
void struct_dtor(EffectValue* v) {
    auto* s = static_cast<EffectStruct*>(v);
    s->vt = &g_effect_struct_vt;
    mem::free_checked(s->data.get());
    param_vec_tidy(&s->members);
    value_dtor(v);
}
// @gow1 00207274 @gow2 0015d0ec
void struct_destroy(EffectValue* v) {
    struct_dtor(v);
    mem::free_checked(v);
}
// @gow1 0020707c @gow2 0015cef4
void string_write(EffectValue* v, core::Stream* s) {
    auto* str = static_cast<EffectString*>(v);
    core::stream_write_be<u16>(s, u16(u32(str->type)));
    write_string(s, &str->text);
}
// @gow1 00206f54 @gow2 0015cdcc  @gow1 00206f04 @gow2 0015cd7c
void string_dtor(EffectValue* v) {
    auto* s = static_cast<EffectString*>(v);
    s->vt = &g_effect_string_vt;
    game::destruct(&s->text);
    value_dtor(v);
}
// @gow1 00206e9c @gow2 0015cd14
void string_destroy(EffectValue* v) {
    string_dtor(v);
    mem::free_checked(v);
}
// the techniques destroyed and freed
void effect_file_clear(EffectFile* f) {
    f->vt = &g_effect_file_vt;
    if (EffectTechnique* t = f->techniques.first.get()) {
        for (EffectTechnique* e = f->techniques.last.get(); t != e; ++t) t->~EffectTechnique();
        mem::free_checked(f->techniques.first.get());
    }
    f->techniques.construct();
}
// @gow1 00207a70 @gow2 0015d8e8  @gow1 00207b00 @gow2 0015d978
void effect_file_dtor(EffectFile* f) { effect_file_clear(f); }
// @gow1 00207b90 @gow2 0015da08
void effect_file_destroy(EffectFile* f) {
    effect_file_clear(f);
    mem::free_checked(f);
}
}  // namespace

// @gow1 00207920 @gow2 0015d798  @gow1 002082d0 @gow2 0015e148  (0x2082d0 inlines the pass destructor)
EffectTechnique::~EffectTechnique() {
    destroy_vector(&param_blocks);
    destroy_vector(&state_blocks);
    destroy_vector(&passes);
}

// a string returned by value: built in s (its old buffer is not freed) from a 7-bit length, sized with
// spaces, then its characters read one by one
// @gow1 003b6698 @gow2 003c09b0
void read_string_into(game::StdString* s, core::Reader* r) {
    u32 length = 0;
    u32 shift = 0;
    for (;;) {
        const u8 b = core::read_be<u8>(r);
        length |= u32(b & 0x7f) << (shift & 31);
        shift += 7;
        if (!(b & 0x80)) break;
    }
    game::tidy(s, false);
    if (length == 0xffffffffu) ps3std::xlen();
    if (game::grow(s, length)) {
        std::memset(s->myptr(), ' ', length);
        game::eos(s, length);
    }
    char* text = s->myptr();
    for (u32 i = 0; i < length; ++i) text[i] = char(core::read_be<u8>(r));
}

// @gow1 0020ad44 @gow2 00160bbc
EffectValue* read_effect_value(core::Reader* r) {
    const u16 type = core::read_be<be<u16>>(r);
    if (type <= 14) {
        auto* v = static_cast<EffectNumber*>(mem::alloc(sizeof(EffectNumber)));
        number_read(v, type, r);
        return v;
    }
    if (type == 16) {
        auto* v = static_cast<EffectStruct*>(mem::alloc(sizeof(EffectStruct)));
        effect_struct_read(v, r);
        return v;
    }
    if (type == 15 || type == 17) {
        auto* v = static_cast<EffectString*>(mem::alloc(sizeof(EffectString)));
        v->vt = &g_effect_value_vt;
        v->type = 15;
        v->vt = &g_effect_string_vt;
        string_empty(&v->text);
        read_string_into(&v->text, r);
        return v;
    }
    return nullptr;
}

// @gow1 0020bf18 @gow2 00161d90
void effect_factory(const assets::AssetFactoryParams* p, bep<assets::AssetObject>* result) {
    core::Reader r;
    core::mem_reader_construct(&r, p->data.get(), p->size, 0);
    core::read_be<be<u32>>(&r);   // the header (not checked)
    auto* f = static_cast<EffectFile*>(mem::alloc(sizeof(EffectFile)));
    f->vt = &g_effect_file_vt;
    read_techniques(&f->techniques, &r);
    *result = reinterpret_cast<assets::AssetObject*>(f);
    core::mem_reader_destruct(&r);
}

// @gow1 0020a288 @gow2 00160100  id, then each pass / state block / param block
void effect_technique_write(const EffectTechnique* t, core::Stream* s) {
    core::stream_write(s, &t->id, 4);
    write_vector(&t->passes, s, write_pass);
    write_vector(&t->state_blocks, s, write_state_block);
    write_vector(&t->param_blocks, s, write_param_block);
}

// @gow1 0020a688 @gow2 00160500  "EFCT", then each technique
void effect_file_write(const EffectFile* f, core::Stream* s) {
    core::stream_write_be<u32>(s, 0x45464354);
    write_vector(&f->techniques, s, effect_technique_write);
}

// @gow1 0020a75c @gow2 001605d4
void effect_file_copy(EffectFile* d, const EffectFile* s) {
    d->vt = &g_effect_file_vt;
    copy_vector(&d->techniques, s->techniques);
}

// @gow1 00103cd0 @gow2 001dea08  the same string write with the arguments the other way round (the asset unit's copy; not
// called): the length as LEB128, then the characters
void string_write_to(const game::StdString* str, core::Stream* s) {
    write_uleb(s, str->size);
    core::stream_write(s, str->myptr(), str->size);
}

}  // namespace gowc::render
