// SuperMedo God of War Collection PC - decompiled GOW1: compiled shaders (see compiled_shader.h).
#include "gow1/render/compiled_shader.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <string>

#include "gow1/core/log.h"
#include "gow1/core/stream.h"
#include "gow1/mem/heap.h"
#include "gow1/render/gfx.h"
#include "gow1/render/shader_vectors.h"
#include "gowc/arena.h"
#include "sdk/gcm_inline.h"
#include "sdk/libc.h"

namespace gowc::render {

namespace {

// @gow1 0010b720 @gow2 001f2908  two strings equal ignoring case (stricmp == 0). In core's address range; only the effect
// compiler calls it.
bool string_ieq(const game::StdString* a, const game::StdString* b) {
    return sdk::stricmp(a->myptr(), b->myptr()) == 0;
}

void compiled_pass_base_destruct(CompiledPass* p);
void compiled_pass_base_destroy(CompiledPass* p);
void compiled_pass_destruct(CompiledPass* p);
void compiled_pass_destroy(CompiledPass* p);

const CompiledPassVt g_compiled_pass_base_vt = {compiled_pass_base_destruct,
                                                compiled_pass_base_destroy};   // @gow1 004d7f20 @gow2 00512f30
const CompiledPassVt g_compiled_pass_vt = {compiled_pass_destruct, compiled_pass_destroy};   // @gow1 004d82e0 @gow2 00513108

// @gow1 00202998 @gow2 0015a9a8  @gow1 00202a1c @gow2 0015aa2c  the base class: the name
void compiled_pass_base_destruct(CompiledPass* p) {
    p->vt = &g_compiled_pass_base_vt;
    game::destruct(&p->name);
}

// @gow1 002028ec @gow2 0015a8fc
void compiled_pass_base_destroy(CompiledPass* p) {
    compiled_pass_base_destruct(p);
    mem::free_checked(p);
}

// @gow1 00226414 @gow2 001782ec  @gow1 0022645c @gow2 00178334  the data block (C heap), then the base
void compiled_pass_destruct(CompiledPass* p) {
    p->vt = &g_compiled_pass_vt;
    sdk::free(p->data.get());   // PS3: 0x32ced8
    compiled_pass_base_destruct(p);
}

// @gow1 002263c0 @gow2 00178298
void compiled_pass_destroy(CompiledPass* p) {
    compiled_pass_destruct(p);
    mem::free_checked(p);
}

using ps3::CellGcmContextData;

// @gow1 00234bc0 @gow2 002ef590  a context over a local buffer
void context_init(CellGcmContextData* c, be<u32>* buffer, u32 size) {
    size &= ~3u;
    c->callback = nullptr;
    c->begin = buffer;
    c->current = buffer;
    c->end = reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(buffer) + size - 4);
}

u32 bytes_used(const CellGcmContextData* c) {
    return u32(reinterpret_cast<const u8*>(c->current.get()) - reinterpret_cast<const u8*>(c->begin.get()));
}

bool str_equals(const game::StdString& s, const char* lit) {   // basic_string::compare(lit) == 0
    const u32 n = u32(std::strlen(lit));
    return u32(s.size) == n && std::memcmp(s.myptr(), lit, n) == 0;
}

// std::sort(begin, end) by the name hash: the type's _Sort with ideal = the count (shader_vectors.cpp)
template <class T>
void sort_by_hash(ps3std::vector<T>* v, void (*sort)(T*, T*, s32)) {
    sort(v->first.get(), v->last.get(), s32(v->last.get() - v->first.get()));
}

void free_vector(void* first) {
    if (first) mem::free_checked(first);
}

const EffectNumber* number(const EffectState& s) { return static_cast<const EffectNumber*>(s.value.px.get()); }
u32 word(const EffectNumber* n, u32 i) { return *reinterpret_cast<const be<u32>*>(&n->value[i]); }
u16 half(const EffectNumber* n, u32 i) { return u16(word(n, i)); }

// @gow1 00226908 @gow2 001787e0  a shader's named default constants (the members of its VertexShader/PixelShader value)
void struct_constants(const EffectStruct* s, ConstWriter* w) {
    const u32 count = s->members.size();
    for (u32 i = 0; i < count; ++i) {
        const EffectParam& m = s->members.begin_ptr()[i];
        auto* v = static_cast<const EffectNumber*>(m.value.px.get());
        const u32 hash = param_hash(m.name.myptr());
        f32 d[4];
        switch (u32(v->type)) {
        case 8:   // float
            d[0] = v->value[0]; d[1] = 0; d[2] = 0; d[3] = 0;
            {   // (the game zeroes the words, then stores the float)
                be<f32> b[4] = {d[0], 0, 0, 0};
                const_writer_put16(w, hash, b);
            }
            break;
        case 9: {   // float2
            be<f32> b[4] = {v->value[0], v->value[1], 0, 0};
            const_writer_put16(w, hash, b);
            break;
        }
        case 10: {   // float3
            be<f32> b[4] = {v->value[0], v->value[1], v->value[2], 1.0f};   // w from 0x501910
            const_writer_put16(w, hash, b);
            break;
        }
        case 11: const_writer_put16(w, hash, v->value); break;   // float4
        case 13: const_writer_put48(w, hash, v->value); break;   // float3x4
        case 14: const_writer_put64(w, hash, v->value); break;   // float4x4
        default: break;
        }
    }
}

// @gow1 00226524 @gow2 001783fc  a sampler's states from its state block
void sampler_states(const EffectStateBlock* b, SamplerParam* out) {
    out->wrap_w = 1;
    out->mag_filter = 2;
    out->min_filter = 2;
    out->convolution = 1;
    out->wrap_u = 1;
    out->wrap_v = 1;
    auto filter = [](u32 v) -> u8 { return v == 0x2600 ? 1 : v == 0x2601 ? 2 : u8(v); };   // GL_NEAREST / GL_LINEAR
    auto wrap = [](u32 v) -> u8 {
        if (v == 0x812d) return 4;      // GL_CLAMP_TO_BORDER
        if (v > 0x812d) {
            if (v == 0x812f) return 3;  // GL_CLAMP_TO_EDGE
            if (v == 0x8370) return 2;  // GL_MIRRORED_REPEAT
            return 1;
        }
        if (v == 0x2900) return 5;      // GL_CLAMP
        return 1;                       // GL_REPEAT
    };
    for (const EffectState* s = b->states.begin_ptr(); s != b->states.end_ptr(); ++s) {
        const s32 state = s32(u32(s->state));
        const EffectNumber* n = number(*s);
        switch (state) {
        case -1: core::game_log("Invalid Sampler State: %s\n", s->names.name.myptr()); break;
        case 14: out->min_filter = filter(word(n, 0)); break;   // MinFilter
        case 15: out->mag_filter = filter(word(n, 0)); break;   // MagFilter
        case 17: out->wrap_u = wrap(word(n, 0)); break;         // AddressU
        case 18: out->wrap_v = wrap(word(n, 0)); break;         // AddressV
        case 19: out->wrap_w = wrap(word(n, 0)); break;         // AddressW
        case 20: out->convolution = u8(word(n, 0)); break;      // Convolution
        default: break;
        }
    }
}

// @gow1 00234510 @gow2 002eeee0  where a fragment parameter's constant sits in the microcode (u16 offsets)
void fragment_offsets(const Program* p, u32 i, be<u16>* out, be<u32>* count) {
    if (p->binary->kind != 1) {
        *count = 0;
        return;
    }
    const u16 r = *reinterpret_cast<const be<u16>*>(p->params.get() + i * 8 + 6);
    if (u16(r - 0x400) > 0xfbfe) {   // no constant (below 0x400, or 0xffff)
        *count = 0;
        return;
    }
    auto* regs = reinterpret_cast<const be<u16>*>(p->param_regs.get());
    const u32 base = u32(r) - 0x400;
    const u16 n = regs[base + 1];
    if (!out) {
        *count = n;
        return;
    }
    const s32 cap = s32(u32(*count));
    if (u32(n) > u32(cap)) {
        for (s32 k = 0; k < cap; ++k) out[k] = 0xffff;
        *count = n;
        return;
    }
    for (u32 k = 0; k < n; ++k) out[k] = regs[base + 2 + k];
    for (s32 k = n; k < cap; ++k) out[k] = 0xffff;
    *count = n;
}

// @gow1 00229204 @gow2 0017b0e8  a fragment program's uniform parameter
void fragment_param(const Program* p, u32 i, ps3std::vector<FragmentParam>* out) {
    char name[0x100];
    be<u32> size = 0x100;
    program_param_name(p, i, name, &size);
    be<u16> offsets[0x40];
    be<u32> count = 0x40;
    fragment_offsets(p, i, offsets, &count);
    if (u32(count) == 0) return;
    program_param_type(p, i);
    const u16 elements = program_param_array_size(p, i);
    FragmentParam f;
    f.offsets.construct();
    f.hash = param_hash(name);
    f.index = 0;
    // an array element ("name[3]"): the array's hash, the element's offset in 'index'
    const std::string s(name);
    const size_t open = s.rfind('[');
    if (open != std::string::npos) {
        const size_t close = s.find(']', open);
        if (close != std::string::npos) {
            const std::string base = s.substr(0, open);
            const std::string number = s.substr(open + 1, close - open - 1);
            const s32 n = s32(std::strtol(number.c_str(), nullptr, 10));
            f.hash = param_hash(base.c_str());
            f.index = u16(n * 4 * elements);
        }
    }
    for (u32 k = 0; k < u32(count); ++k) f.offsets.push_back(offsets[k]);
    dinkum::push_back(out, f, fragment_param_vec_insert_n);
}

// A sampler on a texture whose semantic is RenderColorTarget: for each "ViewportRatio" annotation of the
// texture's parameter block, the render target of that name from the state cache (created at the bound
// surface's size times the ratio on first use and kept there), a sampler entry hashed by the texture's name
// and a texture record for the target. (Part of 0x227c44.)
void fragment_target_sampler(EffectTechnique* t, const Program* p, u32 i, const EffectStateBlock* states,
                             const EffectParamBlock* texture, const char* param_name,
                             ps3std::vector<SamplerParam>* out, ConstWriter* w) {
    const game::StdString& name = texture->names.name;
    const EffectParamBlock* block = technique_find_param_block(t, name.myptr());
    if (!block) return;
    for (const EffectParam* a = block->params.begin_ptr(); a != block->params.end_ptr(); ++a) {
        const u32 len = a->name.size;
        if (len == 0 || std::memcmp(a->name.myptr(), "ViewportRatio", len > 12 ? 13 : len) != 0 || len != 13)
            continue;
        SharedPtr<Texture> target{};
        Gfx* g = g_gfx.get();
        Deletable* cache = g->_0bc.get();
        if (!gfx_named_target_share(cache, &name, &target)) {
            const auto* ratio = static_cast<const EffectNumber*>(a->value.px.get());
            const s32 width = s32(f32(s32(g->surface_width)) * f32(ratio->value[0]));
            const s32 height = s32(f32(s32(g->surface_height)) * f32(ratio->value[1]));
            // the PS3 prints the address of its local shared_ptr
            core::game_log("Creating new render target for texture '%s' (w:%d h:%d, addr:0x%8.8x)\n", param_name,
                           width, height, u32(reinterpret_cast<uintptr_t>(&target)));
            Texture* tex = gfx_render_target(g_gfx.get(), width, height, 0, 0, 0);
            shared_reset(target, tex, shared_count_new(tex, &g_shared_count_ptr_vt9));
            gfx_named_target_add(g_gfx->_0bc.get(), &name, &target);
        }
        SamplerParam s;
        s.hash = param_hash(name.myptr());
        s.unit = program_param_unit(p, i);
        sampler_states(states, &s);
        out->push_back(s);
        const_writer_put_texture(w, s.hash, target.px.get(), 1, 1, 0);
        if (SharedCount* pn = target.pn.get()) shared_release(pn);
    }
}

// @gow1 00227c44 @gow2 00179b1c  a fragment program's sampler
void fragment_sampler(EffectTechnique* t, const Program* p, u32 i, ps3std::vector<SamplerParam>* out, ConstWriter* w) {
    char name[0x100];
    be<u32> size = 0x100;
    program_param_name(p, i, name, &size);
    EffectStateBlock* states = technique_find_state_block(t, name);
    if (!states) return;
    EffectParamBlock* texture = technique_find_texture(t, name);
    if (!texture) return;
    const game::StdString& semantic = texture->names.semantic;
    game::StdString render_target;
    game::construct(&render_target, "RenderColorTarget");
    const bool is_target = string_ieq(&semantic, &render_target);
    game::destruct(&render_target);
    if (is_target) {
        fragment_target_sampler(t, p, i, states, texture, name, out, w);
        return;
    }
    SamplerParam s;
    const game::StdString& key = u32(semantic.size) != 0 ? semantic : texture->names.name;
    s.hash = param_hash(key.myptr());
    s.unit = program_param_unit(p, i);
    sampler_states(states, &s);
    out->push_back(s);
}

// @gow1 00229cb0 @gow2 0017bb90  a fragment program's uniform parameters and samplers
void fragment_params(EffectTechnique* t, const Program* p, ps3std::vector<FragmentParam>* params,
                     ps3std::vector<SamplerParam>* samplers, ConstWriter* w) {
    const s32 count = s32(program_param_count(p));
    for (s32 i = 0; i < count; ++i) {
        if (program_param_direction(p, i) != kCgIn) continue;
        if (program_param_variability(p, i) != kCgUniform) continue;
        const u16 type = program_param_type(p, i);
        if (u16(type - 0x429) <= 4) fragment_sampler(t, p, i, samplers, w);   // sampler1D .. samplerCUBE
        else fragment_param(p, i, params);
    }
}

}  // namespace

// @gow1 003cd238 @gow2 003d6bb8  (the hash and index; the two pad bytes are not copied)
FragmentParam::FragmentParam(const FragmentParam& o) : hash(o.hash), index(o.index) {
    if (u16_vec_buy(&offsets, o.offsets.size()))
        offsets.last = u16_ucopy(o.offsets.begin_ptr(), o.offsets.end_ptr(), offsets.first.get());
}
// the implicit assignment (inlined in the sort): hash, index, then vector<u16>::operator=
FragmentParam& FragmentParam::operator=(const FragmentParam& o) {
    hash = o.hash;
    index = o.index;
    dinkum::assign(&offsets, &o.offsets, [] { ps3std::throw_length_error("vector<T> too long"); });
    return *this;
}
FragmentParam::~FragmentParam() {
    free_vector(offsets.first.get());
    offsets.construct();
}

// ---- the constant writer
// @gow1 0020e240 @gow2 0017e528 @gow1 0020e234 @gow2 0017e51c
void const_writer_init(ConstWriter* w, u8* buffer) {
    w->cur = buffer;
    w->start = buffer;
}
static void const_put(ConstWriter* w, u32 hash, const void* data, u32 bytes) {
    u8* p = w->cur.get();
    w->cur = p + 8 + bytes;
    *reinterpret_cast<be<u32>*>(p) = hash;
    *reinterpret_cast<be<u32>*>(p + 4) = bytes;
    std::memcpy(p + 8, data, bytes);
}
// @gow1 0020e24c @gow2 0017e534
void const_writer_put16(ConstWriter* w, u32 hash, const void* data) { const_put(w, hash, data, 0x10); }
// @gow1 0020e55c @gow2 0017e844
void const_writer_put48(ConstWriter* w, u32 hash, const void* data) { const_put(w, hash, data, 0x30); }
// @gow1 0020e4ec @gow2 0017e7d4
void const_writer_put64(ConstWriter* w, u32 hash, const void* data) { const_put(w, hash, data, 0x40); }
// @gow1 0020e28c @gow2 0017e574  a sampler's texture: {gamma, clamp s, clamp t, CellGcmTexture} (Renderer_SPU's put_samplers)
void const_writer_put_texture(ConstWriter* w, u32 hash, const Texture* t, u32 clamp_s, u32 clamp_t, u32 gamma) {
    struct Record {
        be<u32> gamma, clamp_s, clamp_t;
        ps3::CellGcmTexture tex;
    };
    static_assert(sizeof(Record) == 0x24);
    Record r;
    r.gamma = gamma;
    r.clamp_s = clamp_s;
    r.clamp_t = clamp_t;
    r.tex = t->tex;
    const_put(w, hash, &r, sizeof(r));
}

// ---- effect lookups
// @gow1 00206fec @gow2 0015ce64  @gow1 00205f58 @gow2 0015bdd0
EffectTechnique* effect_find_technique(EffectFile* f, u32 id) {
    for (EffectTechnique* t = f->techniques.begin_ptr(); t != f->techniques.end_ptr(); ++t)
        if (u32(t->id) == id) return t;
    return nullptr;
}

// @gow1 00206704 @gow2 0015c57c
EffectStateBlock* technique_find_state_block(EffectTechnique* t, const char* name) {
    for (EffectStateBlock* b = t->state_blocks.begin_ptr(); b != t->state_blocks.end_ptr(); ++b)
        if (std::strcmp(b->names.name.myptr(), name) == 0) return b;
    return nullptr;
}

// @gow1 002065ec @gow2 0015c464
EffectParamBlock* technique_find_param_block(EffectTechnique* t, const char* name) {
    for (EffectParamBlock* b = t->param_blocks.begin_ptr(); b != t->param_blocks.end_ptr(); ++b)
        if (std::strcmp(b->names.name.myptr(), name) == 0) return b;
    return nullptr;
}

// @gow1 00227320 @gow2 001791f8  the texture a sampler reads: its state block's "Texture" state names a parameter block
EffectParamBlock* technique_find_texture(EffectTechnique* t, const char* sampler) {
    EffectStateBlock* b = technique_find_state_block(t, sampler);
    if (!b) return nullptr;
    for (EffectState* s = b->states.begin_ptr(); s != b->states.end_ptr(); ++s) {
        const char* name = s->names.name.myptr();
        const u32 len = u32(std::strlen(name));
        const u32 n = len < 7 ? len : 7;
        s32 r = sdk::strnicmp("Texture", name, n);
        if (r == 0) r = 7 < len ? -1 : (7 != len ? 1 : 0);
        if (r != 0) continue;
        auto* v = static_cast<const EffectString*>(s->value.px.get());
        return technique_find_param_block(t, v->text.myptr());
    }
    return nullptr;
}

// ---- compiled passes
// @gow1 00202884 @gow2 0015a894  @gow1 002028b8 @gow2 0015a8c8 (the base class) and the derived class's constructor
// @gow1 002264a4 @gow2 0017837c  @gow1 002264e4 @gow2 001783bc (out-of-line derived constructors: the base, then vt and data again)
void compiled_pass_construct(CompiledPass* p) {
    p->target_kind = -1;
    p->_04 = 0;
    p->target = nullptr;
    p->name.res = game::StdString::kBufSize - 1;
    p->name.bx.buf[0] = 0;
    p->name.size = 0;
    p->vt = &g_compiled_pass_vt;
    p->data = nullptr;
}

namespace {

bool script_ieq(const game::StdString* a, const char* lit) {
    game::StdString tmp;
    game::construct(&tmp, lit);
    const bool eq = string_ieq(a, &tmp);
    game::destruct(&tmp);
    return eq;
}

// @gow1 0010dd44 @gow2 001f4f2c  split `src` at any of the characters of `delim` into `out` (runs of delimiters are skipped;
// empty pieces are never added). In core's address range, but only the pass-script parser calls it.
void string_split(const game::StdString* src, ps3std::vector<game::StdString>* out, const char* delim) {
    const u32 size = src->size;   // read once
    if (size == 0) return;
    u32 pos = 0;
    for (;;) {
        // a NUL character counts as a delimiter too (strchr finds the terminator)
        while (std::strchr(delim, src->myptr()[pos]) && ++pos < size) {}
        if (pos == size) return;
        u32 end = pos + 1;
        while (end < size && !std::strchr(delim, src->myptr()[end])) ++end;
        // string(src, pos, end - pos)
        game::StdString piece;
        game::tidy(&piece, false);
        const u32 count = std::min(end - pos, u32(src->size) - pos);
        if (game::grow(&piece, count)) {
            std::memcpy(piece.myptr(), src->myptr() + pos, count);
            game::eos(&piece, count);
        }
        // push_back: an empty string in the new slot, then assigned (when the vector grows, the PS3 copies
        // every element to the new buffer; ps3std moves them, which leaves the same strings)
        game::StdString empty;
        game::tidy(&empty, false);
        out->push_back(empty);
        game::assign(out->end_ptr() - 1, &piece);
        game::destruct(&piece);
        if (end + 1 >= size) return;
        pos = end + 1;
    }
}

void script_strings_destroy(ps3std::vector<game::StdString>* v) {
    if (game::StdString* p = v->first.get()) {
        for (game::StdString* q = p; q != v->last.get(); ++q) game::destruct(q);
        mem::free_checked(p);
    }
    v->construct();
}

}  // namespace

// @gow1 00202aa0 @gow2 0015aab0  "RenderColorTarget=...;RenderTargetMask=r,g,b,a;Draw=FullScreenQuad"
void parse_pass_script(CompiledPass* p, game::StdString* script) {
    ps3std::vector<game::StdString> cmds;
    cmds.construct();
    string_split(script, &cmds, ";");
    const u32 n = cmds.size();
    for (u32 i = 0; i < n; ++i) {
        ps3std::vector<game::StdString> kv;
        kv.construct();
        string_split(&cmds.begin_ptr()[i], &kv, "=");
        if (kv.size() == 2) {
            const game::StdString* key = &kv.begin_ptr()[0];
            const game::StdString* val = &kv.begin_ptr()[1];
            if (script_ieq(key, "RenderColorTarget")) {
                if (script_ieq(val, "g_FrameBufferTexture")) {
                    p->target_kind = 0;
                } else if (script_ieq(val, "g_BackBuffer")) {
                    p->target_kind = 2;
                } else {
                    p->target_kind = 3;
                    game::assign(&p->name, val);
                }
            } else if (script_ieq(key, "RenderTargetMask")) {
                ps3std::vector<game::StdString> mask;
                mask.construct();
                string_split(val, &mask, ",");
                if (mask.size() == 4) {
                    p->target_kind = 1;
                    for (int c = 0; c < 4; ++c) p->keep_color[c] = script_ieq(&mask.begin_ptr()[c], "true");
                }
                script_strings_destroy(&mask);
            } else if (script_ieq(key, "Draw")) {
                if (script_ieq(val, "FullScreenQuad")) p->_04 = 1;
            }
        }
        script_strings_destroy(&kv);
    }
    script_strings_destroy(&cmds);
}

// @gow1 00226b40 @gow2 00178a18 @gow1-inline 003c99f0 @gow2-inline 003d3380  the RSX command bytes applying a pass takes (a measuring context: the setters only
// advance 'current'), rounded up to 16
s32 pass_command_size(const u8* data, u32) {
    auto* h = reinterpret_cast<const PassHeader*>(data);
    u32 cur = 0;
    cur += 4;   // 0x236efc
    {   // cellGcmSetVertexProgram (0x236fa0)
        auto* cfg = reinterpret_cast<const VertexConfig*>(data + u32(h->vertex_config));
        const u16 n = cfg->instructions;
        const u32 rest = (n << 2) & 0x1c;
        cur += ((rest ? rest + 1 : 0) + (n >> 3) * 33) * 4 + 0x1c;
    }
    {   // cellGcmSetVertexProgramParameter per parameter (0x236fe0)
        const u8* p = data + u32(h->vertex_params);
        const u8* end = p + (u32(h->vertex_params_size) & ~3u);
        for (; p < end; p += 0x10) {
            const u32 n = *reinterpret_cast<const be<u32>*>(p + 4);
            const u32 rest = n & 0x1f;
            cur += ((rest ? rest + 2 : 0) + (n >> 5) * 34) * 4;
        }
    }
    {   // the fragment program (0x236f0c, 0x236f5c)
        FragmentConfig cfg;
        std::memcpy(&cfg, data + u32(h->fragment_config), sizeof(cfg));
        cfg._00 = 0;
        cur += 8;
        cur += 0x10;
        for (u16 mask = cfg._08; mask; mask >>= 1)
            if (mask & 1) cur += 8;
        cur += 8;
    }
    {   // the samplers (0x3c99f0): a texture (0x23746c) and four sampler registers each
        const u8* p = data + u32(h->sampler_params);
        const u8* end = p + u32(h->sampler_params_size);
        for (; p < end; p += 0xc) cur += 0x24 + 4 * 8;
    }
    return s32((cur + 0xf) & ~0xfu);
}

// @gow1 00229de8 @gow2 0017bcc8  CCompiledShader::ConvertPass
void convert_pass(EffectTechnique* t, EffectPassBody* body, CompiledPass* out) {
    // the two command buffers (render states / their reset), the constants and the parameter tables
    // On Linux ELF, thread_local (.tbss) lives above 4 GB; allocate per-thread scratch in the low-4GB arena.
    struct Buffers {
        be<u32> set[0x800 / 4];
        be<u32> reset[0x800 / 4];
        u8 constants[0x4000];
    };
    struct ArenaBuf {
        Buffers* p = static_cast<Buffers*>(arena::alloc_block(sizeof(Buffers)));
        ~ArenaBuf() { arena::free_block(p); }
    };
    static thread_local ArenaBuf buf_owner;
    Buffers& buf = *buf_owner.p;
    CellGcmContextData set_ctx, reset_ctx;
    context_init(&set_ctx, buf.set, 0x800);
    context_init(&reset_ctx, buf.reset, 0x800);
    ConstWriter constants;
    const_writer_init(&constants, buf.constants);
    ps3std::vector<FragmentParam> fragment_params_v;
    ps3std::vector<VertexParam> vertex_params_v;
    ps3std::vector<SamplerParam> sampler_params_v;
    fragment_params_v.construct();
    vertex_params_v.construct();
    sampler_params_v.construct();
    VertexConfig vertex_config{};
    FragmentConfig fragment_config{};
    const u8* vertex_ucode = nullptr;
    u32 vertex_ucode_size = 0;
    const u8* fragment_ucode = nullptr;
    u32 fragment_ucode_size = 0;
    PassFlags flags{1, 1, 1, 1, 1, 0, 0, 0};
    bool alpha_func_set = false;
    u32 alpha_func = 0x204;   // CELL_GCM_GREATER
    u32 alpha_ref = 0;
    Program program;

    for (EffectState* s = body->states.begin_ptr(); s != body->states.end_ptr(); ++s) {
        const EffectNumber* n = number(*s);
        switch (s32(u32(s->state))) {
        case -1:
            core::game_log("CCompiledShader::ConvertPass: Unsupported state %s\n", s->names.name.myptr());
            break;
        case 0:   // AlphaBlendEnable
            if (n->flags[0]) {
                ::cellGcmSetBlendEnableUnsafe(&set_ctx, 1);
                ::cellGcmSetBlendEnableUnsafe(&reset_ctx, 0);
            }
            break;
        case 1:   // AlphaTestEnable
            if (n->flags[0]) {
                ::cellGcmSetAlphaTestEnableUnsafe(&set_ctx, 1);
                ::cellGcmSetAlphaTestEnableUnsafe(&reset_ctx, 0);
            }
            break;
        case 2:   // AlphaRef
            alpha_func_set = true;
            alpha_ref = u32(s64(f32(n->value[0]) * 255.0f));
            break;
        case 3:   // AlphaFunc
            alpha_func_set = true;
            alpha_func = u32(s64(f32(n->value[0])));
            break;
        case 4:   // BlendFunc
            ::cellGcmSetBlendFuncUnsafe(&set_ctx, half(n, 0), half(n, 1), half(n, 0), half(n, 1));
            break;
        case 5:   // BlendFuncSeparate
            ::cellGcmSetBlendFuncUnsafe(&set_ctx, half(n, 0), half(n, 1), half(n, 2), half(n, 3));
            break;
        case 6:   // ZEnable
            flags.depth_test = n->flags[0];
            break;
        case 7:   // ZWriteEnable
            if (!n->flags[0]) {
                ::cellGcmSetDepthMaskUnsafe(&set_ctx, 0);
                ::cellGcmSetDepthMaskUnsafe(&reset_ctx, 1);
            }
            break;
        case 8:   // ColorMask
            flags.alpha = n->flags[3];
            flags.red = n->flags[0];
            flags.green = n->flags[1];
            flags.blue = n->flags[2];
            break;
        case 9: {   // VertexShader
            auto* v = reinterpret_cast<const EffectStruct*>(s->value.px.get());
            program_parse(v->data.get(), v->size, &program);
            program_vertex_config(&program, &vertex_config);
            vertex_ucode = program_ucode(&program);
            vertex_ucode_size = program_ucode_size(&program);
            const s32 defaults = s32(program_default_count(&program));
            for (s32 i = 0; i < defaults; ++i) {
                be<u16> reg = 0;
                const be<f32>* values = nullptr;
                program_default(&program, i, &reg, &values);
                const u16 r = reg;
                VertexParam vp;
                vp._0c = 0;
                vp.hash = r;
                vp.size = 4;
                vp.reg = r;
                dinkum::push_back(&vertex_params_v, vp, vertex_param_vec_insert_n);
                be<f32> d[4] = {values[0], values[1], values[2], values[3]};
                const_writer_put16(&constants, r, d);
            }
            struct_constants(v, &constants);
            program_vertex_params(&program, &vertex_params_v);
            break;
        }
        case 10: {   // PixelShader
            auto* v = reinterpret_cast<const EffectStruct*>(s->value.px.get());
            program_parse(v->data.get(), v->size, &program);
            program_fragment_config(&program, &fragment_config);
            for (const EffectParam* p = body->params.begin_ptr(); p != body->params.end_ptr(); ++p) {
                game::StdString key;
                game::construct(&key, "TempRegisterCount");
                const bool match = string_ieq(&p->name, &key);
                game::destruct(&key);
                if (!match) continue;
                fragment_config.temp_registers = u8(word(static_cast<const EffectNumber*>(p->value.px.get()), 0));
                break;
            }
            fragment_config.control = u32(fragment_config.control) & ~0x8000u;
            fragment_ucode = program_ucode(&program);
            fragment_ucode_size = program_ucode_size(&program);
            struct_constants(v, &constants);
            fragment_params(t, &program, &fragment_params_v, &sampler_params_v, &constants);
            break;
        }
        case 11:   // CullFaceEnable
            ::cellGcmSetCullFaceEnableUnsafe(&set_ctx, n->flags[0]);
            ::cellGcmSetCullFaceEnableUnsafe(&reset_ctx, 1);
            break;
        case 12:   // CullFace
            ::cellGcmSetCullFaceUnsafe(&set_ctx, word(n, 0));
            ::cellGcmSetCullFaceUnsafe(&reset_ctx, 0x405);   // CELL_GCM_BACK
            break;
        default: break;   // sampler states (Texture, filters, addressing) are read per sampler
        }
    }
    if (alpha_func_set) {
        ::cellGcmSetAlphaFuncUnsafe(&set_ctx, alpha_func, alpha_ref);
        ::cellGcmSetAlphaFuncUnsafe(&reset_ctx, 0x204, 0);
    }

    for (EffectParam* p = body->params.begin_ptr(); p != body->params.end_ptr(); ++p) {
        if (u32(p->name.size) == 0) continue;
        if (str_equals(p->name, "Script")) {
            parse_pass_script(out, &static_cast<EffectString*>(p->value.px.get())->text);
            break;
        }
        if (str_equals(p->name, "AlphaToCoverage")) flags.alpha_to_coverage = 1;
        else if (str_equals(p->name, "WaitForRenderTargetResult")) flags.wait_for_target = 1;
        else if (str_equals(p->name, "ForceDisableAA")) flags.force_disable_aa = 1;
    }

    // the parameter tables
    const u32 set_size = bytes_used(&set_ctx);
    const u32 reset_size = bytes_used(&reset_ctx);
    core::ByteStream vparams, fparams, sparams;
    core::byte_stream_construct(&vparams, 0x1000);
    sort_by_hash(&vertex_params_v, vertex_param_sort);
    for (VertexParam* v = vertex_params_v.begin_ptr(); v && v != vertex_params_v.end_ptr(); ++v) {
        core::stream_write_be<u32>(&vparams, v->hash);
        core::stream_write_be<u32>(&vparams, v->size);
        core::stream_write_be<u32>(&vparams, v->reg);
        core::stream_write_be<u32>(&vparams, v->_0c);
    }
    core::byte_stream_construct(&fparams, 0x1000);
    sort_by_hash(&fragment_params_v, fragment_param_sort);
    for (FragmentParam* f = fragment_params_v.begin_ptr(); f && f != fragment_params_v.end_ptr(); ++f) {
        core::stream_write_be<u32>(&fparams, f->hash);
        core::stream_write_be<u16>(&fparams, f->index);
        core::stream_write_be<u16>(&fparams, u16(f->offsets.size()));
        for (u32 k = 0; k < f->offsets.size(); ++k) core::stream_write_be<u16>(&fparams, f->offsets.begin_ptr()[k]);
    }
    core::byte_stream_construct(&sparams, 0x1000);
    sort_by_hash(&sampler_params_v, sampler_param_sort);
    for (SamplerParam* s = sampler_params_v.begin_ptr(); s && s != sampler_params_v.end_ptr(); ++s) {
        core::stream_write_be<u32>(&sparams, s->hash);
        core::stream_write_be<u16>(&sparams, s->unit);
        core::stream_put(&sparams, s->min_filter);
        core::stream_put(&sparams, s->mag_filter);
        core::stream_put(&sparams, s->convolution);
        core::stream_put(&sparams, s->wrap_u);
        core::stream_put(&sparams, s->wrap_v);
        core::stream_put(&sparams, s->wrap_w);
    }

    // the block: the header of offsets (fixups against "Start") and sizes, then each part 16-aligned
    core::RelocStream block;
    core::reloc_stream_construct(&block, 0x1000);
    auto str = [](game::StdString* s, const char* text) { game::construct(s, text); };
    game::StdString start, name;
    str(&start, "Start");
    core::reloc_stream_mark(&block, &start);
    game::destruct(&start);
    auto fixup = [&](const char* part) {
        game::StdString a, b;
        str(&a, part);
        str(&b, "Start");
        core::reloc_stream_fixup32(&block, &a, &b);
        game::destruct(&b);
        game::destruct(&a);
    };
    const u32 constants_size = u32(constants.cur.get() - constants.start.get()) & ~3u;
    fixup("SetState");           core::stream_write_be<u32>(&block, set_size);
    fixup("ResetState");         core::stream_write_be<u32>(&block, reset_size);
    fixup("VertexParameters");   core::stream_write_be<u32>(&block, u32(core::byte_stream_tell(&vparams)));
    fixup("FragmentParameters"); core::stream_write_be<u32>(&block, u32(core::byte_stream_tell(&fparams)));
    fixup("SamplerParameters");  core::stream_write_be<u32>(&block, u32(core::byte_stream_tell(&sparams)));
    fixup("ShaderConstants");    core::stream_write_be<u32>(&block, constants_size);
    fixup("VertexConfig");
    fixup("VertexUCode");
    fixup("FragmentConfig");
    fixup("FragmentUCode");      core::stream_write_be<u32>(&block, fragment_ucode_size);
    fixup("PassData");           core::stream_write_be<u32>(&block, 0);

    auto part = [&](const char* label, const void* data, u32 size) {
        core::byte_stream_align(&block, 0x10);
        str(&name, label);
        core::reloc_stream_mark(&block, &name);
        game::destruct(&name);
        if (data) core::stream_write(&block, data, size);
    };
    auto stream_part = [&](const char* label, core::ByteStream* s) {
        core::byte_stream_align(&block, 0x10);
        str(&name, label);
        core::reloc_stream_mark(&block, &name);
        game::destruct(&name);
        if (core::byte_stream_tell(s) > 0) {
            u8* d = core::byte_stream_data(s);
            core::stream_write(&block, d, u32(core::byte_stream_tell(s)));
        }
    };
    part("SetState", buf.set, set_size);
    part("ResetState", buf.reset, reset_size);
    stream_part("VertexParameters", &vparams);
    stream_part("FragmentParameters", &fparams);
    stream_part("SamplerParameters", &sparams);
    part("ShaderConstants", nullptr, 0);
    if (s32(constants_size) > 0) core::stream_write(&block, buf.constants, constants_size);
    part("VertexConfig", &vertex_config, sizeof(vertex_config));
    part("VertexUCode", vertex_ucode, vertex_ucode_size);
    part("FragmentConfig", &fragment_config, sizeof(fragment_config));
    part("FragmentUCode", fragment_ucode, fragment_ucode_size);
    part("PassData", nullptr, 0);
    core::stream_put(&block, flags.red);
    core::stream_put(&block, flags.green);
    core::stream_put(&block, flags.blue);
    core::stream_put(&block, flags.alpha);
    core::stream_put(&block, flags.depth_test);
    core::stream_put(&block, flags.alpha_to_coverage);
    core::stream_put(&block, flags.wait_for_target);
    core::stream_put(&block, flags.force_disable_aa);

    core::reloc_stream_resolve(&block);
    const u32 size = u32(core::byte_stream_tell(&block));
    u8* data = core::byte_stream_data(&block);
    reinterpret_cast<PassHeader*>(data)->command_size = u32(pass_command_size(data, size));
    out->data = static_cast<u8*>(sdk::memalign(0x10, size));
    std::memcpy(out->data.get(), core::byte_stream_data(&block), size);
    out->size = size;

    core::reloc_stream_destruct(&block);
    core::byte_stream_destruct(&sparams);
    core::byte_stream_destruct(&fparams);
    core::byte_stream_destruct(&vparams);
    free_vector(sampler_params_v.first.get());
    for (FragmentParam* f = fragment_params_v.begin_ptr(); f && f != fragment_params_v.end_ptr(); ++f) f->~FragmentParam();
    free_vector(fragment_params_v.first.get());
    free_vector(vertex_params_v.first.get());
}

// @gow1 0022bfdc @gow2 0017debc  @gow1 0022c304 @gow2 0017e1e4  (the C1/C2 pair) one compiled pass per body of the technique's first pass
void compiled_technique_construct(CompiledTechnique* c, EffectTechnique* t) {
    c->current = -1;
    c->passes.construct();
    EffectPass* first = t->passes.begin_ptr();
    ps3std::vector<EffectPassBody>& bodies = first->bodies;
    if (!bodies.first) return;
    c->passes.reserve(bodies.size());
    for (u32 i = 0; bodies.first && i < bodies.size(); ++i) {
        auto* p = static_cast<CompiledPass*>(mem::alloc(sizeof(CompiledPass)));
        compiled_pass_construct(p);
        convert_pass(t, &bodies.begin_ptr()[i], p);
        bep<CompiledPass> e = p;
        dinkum::push_back(&c->passes, e, pass_ptr_vec_insert_n);
    }
}

}  // namespace gowc::render
