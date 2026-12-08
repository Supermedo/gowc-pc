// SuperMedo God of War Collection PC - decompiled GOW1: compiled RSX shader programs (see rsx_program.h).
#include "gow1/render/rsx_program.h"
#include "gow1/render/shader_vectors.h"

#include <cstdio>
#include <cstring>

namespace gowc::render {

const u32 kCgTypeRegisters[119] = {   // @gow1 00479048 @gow2 004b9cb8
    1, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 1, 1, 1, 1, 1, 1, 1, 1, 2, 2,
    2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3,
    3, 4, 4, 4, 4, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 1, 1, 1, 1, 1, 1, 1, 1, 1,
};
const u32 kCgTypeElements[119] = {   // @gow1 00479224
    1, 2, 3, 4, 1, 2, 3, 4, 2, 4, 6, 8, 3, 6, 9, 12, 4, 8, 12, 16, 1, 2, 3, 4, 1, 2, 3, 4, 2, 4,
    6, 8, 3, 6, 9, 12, 4, 8, 12, 16, 0, 0, 0, 0, 0, 1, 2, 3, 4, 1, 2, 3, 4, 2, 4, 6, 8, 3, 6, 9,
    12, 4, 8, 12, 16, 1, 1, 1, 1, 1, 2, 3, 4, 1, 2, 3, 4, 2, 4, 6, 8, 3, 6, 9, 12, 4, 8, 12, 16, 1,
    1, 2, 3, 4, 1, 2, 3, 4, 2, 4, 6, 8, 3, 6, 9, 12, 4, 8, 12, 16, 1, 0, 0, 0, 0, 0, 0, 0, 0,
};

namespace {

u16 rd16(const u8* p) { return *reinterpret_cast<const be<u16>*>(p); }
u32 rd32(const u8* p) { return *reinterpret_cast<const be<u32>*>(p); }
const u8* bytes(const ProgramBinary* b) { return reinterpret_cast<const u8*>(b); }

// the 8-byte type entry of parameter i (null without the table)
const u8* type_entry(const Program* p, u32 i) {
    const u8* t = p->param_types.get();
    return t ? t + i * 8 : nullptr;
}

}  // namespace

// @gow1 00234140 @gow2 002eeb10
s32 program_parse(const void* binary, u32, Program* p) {
    auto* b = static_cast<const ProgramBinary*>(binary);
    p->binary = b;
    if (b->kind > 1) return -1;
    p->ucode = bytes(b) + 0x20;
    const u8* defaults = nullptr;
    if (b->flags & 1) {
        defaults = p->ucode.get() + u16(b->ucode_size);
        p->default_regs = reinterpret_cast<const be<u16>*>(defaults + 4);
        const u16 count = rd16(defaults + 2);
        p->default_count = count;
        const u32 end = u32((defaults + 4 + count * 2) - bytes(b));
        p->default_values = reinterpret_cast<const be<f32>*>(bytes(b) + ((end + 0xf) & ~0xfu));
    } else {
        p->default_values = nullptr;
        p->default_count = 0;
        p->default_regs = nullptr;
    }
    const u8* params = nullptr;
    if (b->flags & 2) {
        params = defaults ? defaults + rd16(defaults) : p->ucode.get() + u16(b->ucode_size);
        const u16 count = rd16(params + 2);
        p->params = params + 6;
        p->param_count = count;
        p->param_regs = params + 6 + count * 8;
        p->strings = reinterpret_cast<const char*>(p->param_regs.get() + rd16(params + 4) * 2);
    } else {
        p->strings = nullptr;
        p->param_count = 0;
        p->params = nullptr;
        p->param_regs = nullptr;
    }
    if (b->flags & 4) p->param_types = params + rd16(params) + 4;   // (the game assumes flags & 2 too)
    else p->param_types = nullptr;
    return 0;
}

// @gow1 002342b4 @gow2 002eec84
u32 program_kind(const Program* p) { return p->binary->kind; }

// @gow1 002342c0 @gow2 002eec90
s32 program_vertex_config(const Program* p, VertexConfig* out) {
    const u8* b = bytes(p->binary.get());
    if (p->binary->kind != 0) return -1;
    out->_00 = rd16(b + 0x18);
    out->_04 = rd16(b + 0x0c);
    out->instructions = u16(u16(p->binary->ucode_size) >> 4);
    out->_06 = b[0x0e];
    return 0;
}

// @gow1 00234310 @gow2 002eece0
s32 program_fragment_config(const Program* p, FragmentConfig* out) {
    const u8* b = bytes(p->binary.get());
    if (p->binary->kind != 1) return -1;
    out->_08 = rd16(b + 0x10);
    out->_04 = rd32(b + 0x0c);
    out->_0a = rd16(b + 0x12);
    out->_0c = rd16(b + 0x14);
    out->control = rd32(b + 0x18);
    out->temp_registers = b[0x1c];
    return 0;
}

// A vertex program's attribute masks (header words 0x10 / 0x14); -1 for a fragment program.
// @gow1 0023436c @gow2 002eed3c
s32 program_vertex_input_mask(const Program* p, be<u32>* out) {
    if (p->binary->kind != 0) return -1;
    *out = rd32(bytes(p->binary.get()) + 0x10);
    return 0;
}
// @gow1 00234394 @gow2 002eed64
s32 program_vertex_output_mask(const Program* p, be<u32>* out) {
    if (p->binary->kind != 0) return -1;
    *out = rd32(bytes(p->binary.get()) + 0x14);
    return 0;
}

// @gow1 002343bc @gow2 002eed8c
u32 program_ucode_size(const Program* p) { return p->binary->ucode_size; }
// @gow1 002343c8 @gow2 002eed98
const u8* program_ucode(const Program* p) { return p->ucode.get(); }
// @gow1 002343d0 @gow2 002eeda0 @gow1 0041e160 @gow2 0046d098 @gow1 00426b5c @gow2 00475a94
u32 program_default_count(const Program* p) { return p->default_count; }

// @gow1 002343d8 @gow2 002eeda8
void program_default(const Program* p, u32 i, be<u16>* reg, const be<f32>** values) {
    if (p->binary->kind != 0 || i >= u32(p->default_count)) {
        *reg = 0xffff;
        return;
    }
    *values = p->default_values.get() + i * 4;
    *reg = p->default_regs.get()[i];
}

// @gow1 00234444 @gow2 002eee14
u32 program_param_count(const Program* p) { return p->param_count; }

// @gow1 0023444c @gow2 002eee1c  a vertex parameter's register, and its default value when it has one
void program_param_register(const Program* p, u32 i, be<u16>* reg, const be<f32>** values) {
    if (p->binary->kind != 0) {
        *reg = 0xffff;
        return;
    }
    const u16 r = rd16(p->params.get() + i * 8 + 6);
    *reg = r;
    if (r == 0xffff || !values) return;
    const s32 count = s32(p->default_count);
    for (s32 k = 0; k < count; ++k) {
        if (p->default_regs.get()[k] == r) {
            *values = p->default_values.get() + k * 4;
            return;
        }
    }
    *values = nullptr;
}

// @gow1 0023442c @gow2 002eedfc  a parameter's texture unit word (the u16 at +6 of its 8-byte record: the texture unit of a sampler)
u16 program_param_unit(const Program* p, u32 i) {
    return *reinterpret_cast<const be<u16>*>(p->params.get() + i * 8 + 6);
}

// @gow1 002346f4 @gow2 002ef0c4  the full name ("a.b[3]"), built backwards from the parameter through its parents;
// copied when it fits, *size set to the length with the terminator
void program_param_name(const Program* p, u32 i, char* buf, be<u32>* size) {
    char tmp[0x170];
    char* end = tmp + 0x16f;
    *end = 0;
    const u8* e = p->params.get() + i * 8;
    const char* name = p->strings.get() + rd32(e);
    u32 len = u32(std::strlen(name));
    char* s;
    bool index;
    if (u8(name[0] - '0') <= 9) {
        s = end - (len + 2);
        std::sprintf(s, "[%s]", name);
        index = true;
    } else {
        s = end - len;
        std::strcpy(s, name);
        index = false;
    }
    for (u16 parent = rd16(e + 4); parent != 0xffff; parent = rd16(e + 4)) {
        if (!index) *--s = '.';
        e = p->params.get() + ((u32(parent) << 3) & 0x7fff8);
        name = p->strings.get() + rd32(e);
        len = u32(std::strlen(name));
        if (u8(name[0] - '0') <= 9) {
            s[-1] = ']';
            s -= 1 + len;
            std::strncpy(s, name, len);
            *--s = '[';
            index = true;
        } else {
            s -= len;
            std::strncpy(s, name, len);
            index = false;
        }
    }
    const u32 total = u32(tmp + 0x170 - s);
    if (buf) {
        if (total <= u32(*size)) std::strcpy(buf, s);
        else if (u32(*size) != 0) buf[0] = 0;
    }
    *size = total;
}

// @gow1 00232a60 @gow2 00184110
u16 program_param_type(const Program* p, u32 i) {
    const u8* t = type_entry(p, i);
    return t ? rd16(t) : 0xffff;
}
// @gow1 00232a8c @gow2 0018413c
u16 program_param_resource(const Program* p, u32 i) {
    const u8* t = type_entry(p, i);
    return t ? rd16(t + 2) : 0xffff;
}
// @gow1 00232ab8 @gow2 00184168
u16 program_param_variability(const Program* p, u32 i) {
    const u8* t = type_entry(p, i);
    if (!t) return 0xffff;
    switch (rd16(t + 4) & 3) {
    case 0: return kCgVarying;
    case 1: return kCgUniform;
    case 2: return kCgConstant;
    default: return kCgMixed;
    }
}
// @gow1 00232b18 @gow2 001841c8
u16 program_param_direction(const Program* p, u32 i) {
    const u8* t = type_entry(p, i);
    if (!t) return 0xffff;
    switch (rd16(t + 4) & 0xc) {
    case 0: return kCgIn;
    case 4: return kCgOut;
    case 8: return kCgInOut;
    default: return 0xffff;
    }
}
// @gow1 00232b6c @gow2 0018421c
u16 program_param_array_size(const Program* p, u32 i) {
    const u8* t = type_entry(p, i);
    return t ? rd16(t + 6) : 0xffff;
}
// @gow1 00232b98 @gow2 00184248
bool program_param_is_array(const Program* p, u32 i) {
    const u8* t = type_entry(p, i);
    return t ? ((rd16(t + 4) >> 4) & 1) != 0 : false;
}

// the two below have no callers in GOW1
// @gow1 00234634 @gow2 002ef004  a fragment parameter's slot in param_regs (registers 0x400 and up), else 0xffff
void program_param_fragment_slot(const Program* p, u32 i, be<u16>* out) {
    if (p->binary->kind == 1) {
        const u16 slot = u16(rd16(p->params.get() + i * 8 + 6) - 0x400);
        if (slot < 0xfbff) {
            *out = rd16(p->param_regs.get() + slot * 2);
            return;
        }
    }
    *out = 0xffff;
}

// @gow1 00234690 @gow2 002ef060  the binary's size: the microcode, then one section (u16 size first) per flag bit; -1 if
// the kind is unknown
s32 program_binary_size(const ProgramBinary* b) {
    if (b->kind >= 2) return -1;
    s32 size = u16(b->ucode_size) + 0x20;
    for (u8 f = b->flags; f != 0; f &= f - 1) size += rd16(bytes(b) + size);
    return size;
}

// @gow1 0020e5f0
u32 param_hash(const char* name) {
    if (!name || !*name) return 0xffffffffu;
    u32 crc = 0xffffffffu;
    for (const u8* c = reinterpret_cast<const u8*>(name); *c; ++c) {
        u32 x = (crc ^ *c) & 0xff;
        for (int k = 0; k < 8; ++k) x = (x & 1) ? (x >> 1) ^ 0xedb88320u : x >> 1;
        crc = x ^ (crc >> 8);
    }
    return crc;
}

// @gow1 00227990 @gow2 00179868
void program_vertex_params(const Program* p, ps3std::vector<VertexParam>* out) {
    const s32 count = s32(program_param_count(p));
    for (s32 i = 0; i < count; ++i) {
        if (program_param_direction(p, i) != kCgIn) continue;
        if (program_param_variability(p, i) != kCgUniform) continue;
        char name[0x100];
        be<u32> size = 0x100;
        program_param_name(p, i, name, &size);
        program_param_resource(p, i);
        const u16 type = program_param_type(p, i);
        be<u16> reg;
        program_param_register(p, i, &reg, nullptr);
        if (u16(reg) == 0xffff) continue;
        const u16 elements = program_param_array_size(p, i);
        VertexParam v;
        if (!program_param_is_array(p, i)) {
            v._0c = 0;
            v.hash = param_hash(name);
            v.size = elements;
            v.reg = u16(reg);
            dinkum::push_back(out, v, vertex_param_vec_insert_n);
            continue;
        }
        const u32 stride = kCgTypeRegisters[type - 0x401];
        const u32 type_size = kCgTypeElements[type - 0x401];
        u32 r = u16(reg);
        for (s32 k = 0; k < s32(elements); ++k) {
            char element[0x100];
            std::sprintf(element, "%s[%d]", name, k);
            v.hash = 0;
            v.size = 0;
            v.reg = 0;
            v._0c = 0;
            v.hash = param_hash(element);
            v.reg = r;
            v.size = type_size;
            dinkum::push_back(out, v, vertex_param_vec_insert_n);
            r += stride;
        }
    }
}

// A parameter's index by its full name ("a.b[3]"), or -1. Candidates are the parameters whose own name
// matches the last component of `name` (after its last '.' or '[', without the brackets); each is confirmed
// by building its full name. The parameter count is read again after a confirmed candidate fails.
// @gow1 0023494c @gow2 002ef31c
u32 program_find_param(const Program* p, const char* name) {
    const u32 len = u32(std::strlen(name));
    const char* end = name + len;
    const char* last = end;   // the last component's start ('.' / '[' included)
    u32 last_len = 0;
    if (name < end && *end != '[' && *end != '.') {   // (*end is the terminator: always true)
        const char* q = end;
        for (u32 n = len;;) {
            --q;
            if (--n == 0) break;
            if (*q == '[' || *q == '.') break;
        }
        last_len = u32(end - q);
        last = q;
    }
    s32 count = s32(u32(p->param_count));
    for (u32 i = 0; s32(i) < count;) {
        const u8 c = u8(*last);
        const u32 skip = (c == '[' || c == '.') ? 1 : 0;   // the separator
        const u32 bracket = c == '[' ? 1 : 0;             // and the closing ']'
        const char* own = p->strings.get() + rd32(p->params.get() + i * 8);
        if (std::strncmp(own, last + skip, last_len - skip - bracket) != 0) {
            ++i;
            continue;
        }
        char full[0x100];
        be<u32> size = 0x100;
        program_param_name(p, i, full, &size);
        if (std::strcmp(full, name) == 0) return i;
        count = s32(u32(p->param_count));
        ++i;
    }
    return 0xffffffffu;
}

}  // namespace gowc::render
