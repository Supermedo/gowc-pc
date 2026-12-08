// SuperMedo God of War Collection PC - decompiled GOW1: VFS variables (see variables.h).
#include <cstring>

#include "gow1/vfs/variables.h"
// B's functions (relinked from their fn_ bridges)
namespace gowc::vfs {
s32 choice8_get_int(Var* v);   // variables_b.cpp
s32 choice_get_int(Var* v);   // variables_b.cpp
s32 f32_get_int(Var* v);   // variables_b.cpp
s32 flag_get_int(Var* v);   // variables_b.cpp
s32 s16_get_int(Var* v);   // variables_b.cpp
s32 s32_get_int(Var* v);   // variables_b.cpp
s32 s8_get_int(Var* v);   // variables_b.cpp
s32 u32_get_int(Var* v);   // variables_b.cpp
s32 u8_get_int(Var* v);   // variables_b.cpp
void byte_set_int(Var* v, s32 n);   // variables_b.cpp
void byte_set_number(Var* v, double x);   // variables_b.cpp
void choice8_set_int(Var* v, s32 n);   // variables_b.cpp
void choice_set_int(Var* v, s32 n);   // variables_b.cpp
void f32_set_int(Var* v, s32 n);   // variables_b.cpp
void f32_set_number(Var* v, double x);   // variables_b.cpp
void flag_set_int(Var* v, s32 n);   // variables_b.cpp
void s16_set_int(Var* v, s32 n);   // variables_b.cpp
void s32_set_int(Var* v, s32 n);   // variables_b.cpp
void s32_set_number(Var* v, double x);   // variables_b.cpp
void u32_set_int(Var* v, s32 n);   // variables_b.cpp
void u32_set_number(Var* v, double x);   // variables_b.cpp
void* string_text(Var* v);   // variables_b.cpp
}

// not decompiled yet (the variables' other virtuals)
extern "C" {
extern gowc::bep<gowc::mem::Pool> g_006d0878;
extern gowc::bep<gowc::mem::Pool> g_006d087c;
extern gowc::u8 g_0052b760[4];
extern gowc::u8 g_006d08a0[0x80];
extern gowc::bep<gowc::mem::Pool> g_006d086c;
extern gowc::bep<gowc::mem::Pool> g_006d0870;
extern gowc::bep<gowc::mem::Pool> g_006d0880;
extern gowc::bep<gowc::mem::Pool> g_006d0884;
extern gowc::bep<gowc::mem::Pool> g_006d0888;
extern gowc::bep<gowc::mem::Pool> g_006d088c;
extern gowc::bep<gowc::mem::Pool> g_006d0890;
extern gowc::bep<gowc::mem::Pool> g_006d0894;
extern gowc::bep<gowc::mem::Pool> g_006d0898;
extern gowc::bep<gowc::mem::Pool> g_006d089c;
extern gowc::bep<gowc::mem::Pool> g_006d0920;
}

namespace gowc::vfs {

namespace {

// @gow1 0034d7d0 @gow2-twin 0039c594
double number_none(Var*) { return 0; }
// @gow1 0034d7d8
s32 int_none(Var*) { return 0; }
// @gow1 0034d7e0
void set_number_none(Var*, double) {}
// @gow1 0034d7e4
void set_int_none(Var*, s32) {}
// @gow1 0039475c
double number_f32(Var* v) { return double(float(*static_cast<const be<float>*>(v->value.get()))); }
// @gow1 003947b8
double number_s32(Var* v) { return double(s32(*static_cast<const be<s32>*>(v->value.get()))); }
// @gow1 0039477c
double number_u32(Var* v) { return double(u32(*static_cast<const be<u32>*>(v->value.get()))); }
// @gow1 003947f0
double number_s16(Var* v) { return double(s16(*static_cast<const be<s16>*>(v->value.get()))); }
// @gow1 0034d068
double number_u16(Var* v) { return double(u16(*static_cast<const be<u16>*>(v->value.get()))); }
// @gow1 00394834
double number_s8(Var* v) { return double(s8(*static_cast<const be<s8>*>(v->value.get()))); }
// @gow1 00394318  a half float: its exponent rebased by 2^112
double number_f16(Var* v) {
    const u32 h = u16(*static_cast<const be<u16>*>(v->value.get()));
    const u32 bits = ((h << 16) & 0x80000000u) | ((h << 13) & 0x0fffe000u);
    f32 f, scale;
    const u32 k = 0x07800000u;
    std::memcpy(&f, &bits, 4);
    std::memcpy(&scale, &k, 4);
    return double(f / scale);
}
// @gow1 00396a34  a u16 fraction: value / 65535
double number_unorm16(Var* v) {
    return double(f32(u16(*static_cast<const be<u16>*>(v->value.get()))) / 65535.0f);
}
// @gow1 00394878
double number_u8(Var* v) { return double(u8(*static_cast<const be<u8>*>(v->value.get()))); }

template <class F>
void (*slot(F* f))() { return reinterpret_cast<void (*)()>(f); }

// @gow1 001c258c  @gow1 0034d054  @gow1 0034d058
void var_nothing() {}
// @gow1 0034d04c
s32 var_zero(Var*) { return 0; }
// @gow1 0034d060  @gow1 00394774  @gow1 003947e8  @gow1 003947b0  @gow1 0039482c  @gow1 00394870  @gow1 003948b0  @gow1 0039436c @gow1 0039473c  @gow1 0039474c  @gow1 00394558  @gow1 00394630  @gow1 00396bb4  @gow1 00394754
void var_set_value(Var* v, void* value) { v->value = value; }

u32 bits_shift(const Var* v) { return (u32(v->kind) >> 13) & 0x1f; }
u32 bits_width(const Var* v) { return (u32(v->kind) >> 9) & 0xf; }
u32 bits_bias(const Var* v) { return (u32(v->kind) >> 5) & 0xf; }

s32 bits_flag(u32 x) { return x != 0; }

// @gow1 0039441c  BitsVar: the masked u32, 1 if any bit is set
s32 bits_get_int(Var* v) {
    auto* b = static_cast<BitsVar*>(v);
    be<u32> w;
    std::memcpy(&w, b->value.get(), 4);
    return bits_flag(u32(w) & u32(b->mask));
}

// @gow1 00394478  or the mask in, or clear it
void bits_set_int(Var* v, s32 on) {
    auto* b = static_cast<BitsVar*>(v);
    be<u32> w;
    std::memcpy(&w, b->value.get(), 4);
    u32 n = u32(w);
    n = on ? (n | u32(b->mask)) : (n & ~u32(b->mask));
    w = n;
    std::memcpy(b->value.get(), &w, 4);
}

// @gow1 00394560  BitsVar over a u16: sign-extended half, then the mask
s32 bits16_get_int(Var* v) {
    auto* b = static_cast<BitsVar*>(v);
    be<u16> h;
    std::memcpy(&h, b->value.get(), 2);
    return bits_flag(u32(s16(u16(h))) & u32(b->mask));
}

// @gow1 003945a8
void bits16_set_int(Var* v, s32 on) {
    auto* b = static_cast<BitsVar*>(v);
    be<u16> h;
    std::memcpy(&h, b->value.get(), 2);
    u32 n = u16(h);
    n = on ? (n | u32(b->mask)) : (n & ~u32(b->mask));
    h = u16(n);
    std::memcpy(b->value.get(), &h, 2);
}

be<u16>& u16_value(Var* v) { return *static_cast<be<u16>*>(v->value.get()); }

// @gow1 0034d14c  (u16, f16, unorm16)
s32 u16_get_int(Var* v) {
    if (!bits_width(v)) return u16(u16_value(v));
    return bits_get(v->value, bits_shift(v), bits_width(v), bits_bias(v));
}

// @gow1 0034d084 @gow1 00394810
void u16_set_number(Var* v, double x) { u16_value(v) = u16(s32(x)); }

// @gow1 0034d0dc
void u16_set_int(Var* v, s32 x) {
    if (!bits_width(v)) {
        u16_value(v) = u16(x);
        return;
    }
    const be<s32> from = x;
    bits_set(&from, v->value, bits_shift(v), bits_bias(v), bits_width(v));
}

// ---- the variables' values in a stream (VFS data): little-endian; a bit field travels as its int
// (4 bytes, through the variable's get_int / set_int)

void stream_read(Stream* s, void* out, u32 n) { s->vt->read(s, out, n); }

// the value at 'x' of T, swapped around the read (a written stream sends it swapped)
template <class T>
void load_le(Stream* s, be<T>& x) {
    if (u32(s->writing)) x = bswap(T(x));
    stream_read(s, &x, sizeof(T));
    x = bswap(T(x));
}

void load_bits(Var* v, Stream* s) {
    auto* vt = reinterpret_cast<const VarVt*>(v->vt.get());
    be<u32> x = u32(reinterpret_cast<s32 (*)(Var*)>(vt->get_int)(v));
    load_le(s, x);
    reinterpret_cast<void (*)(Var*, s32)>(vt->set_int)(v, s32(u32(x)));
}

// @gow1 00395c00 (f32)  @gow1 00395ddc (s32)  @gow1 00395fbc (u32)
void word_load(Var* v, Stream* s, u32) {
    if (bits_width(v)) return load_bits(v, s);
    load_le(s, *static_cast<be<u32>*>(v->value.get()));
}

// @gow1 0034d1f0 (u16)  @gow1 00396494 (s16)
void half_load(Var* v, Stream* s, u32) {
    if (bits_width(v)) return load_bits(v, s);
    load_le(s, u16_value(v));
}

void float_var_load(Var* v, Stream* s) {
    auto* vt = reinterpret_cast<const VarVt*>(v->vt.get());
    be<f32> x = f32(vt->number(v));
    load_le(s, x);
    reinterpret_cast<void (*)(Var*, double)>(vt->set_number)(v, double(f32(x)));
}

// @gow1 00394294  f16: * 2^112, then sign | (bits << 3) into a half
void f16_set_number(Var* v, double x) {
    const u32 k = 0x07800000u;
    f32 scale;
    std::memcpy(&scale, &k, 4);
    const f32 scaled = f32(x) * scale;
    u32 bits;
    std::memcpy(&bits, &scaled, 4);
    u16_value(v) = u16(((bits & 0x80000000u) | (bits << 3)) >> 16);
}

// @gow1 003942d0  the int's bits as a float
void f16_set_int(Var* v, s32 n) {
    f32 f;
    std::memcpy(&f, &n, 4);
    f16_set_number(v, double(f));
}

// @gow1 00395228  the value as a little-endian float
void f16_load(Var* v, Stream* s, u32) { float_var_load(v, s); }

// @gow1 003969c8
void unorm16_set_number(Var* v, double x) { u16_value(v) = u16(s32(f32(x) * 65535.0f)); }

// @gow1 003969ec  the int's bits as a float
void unorm16_set_int(Var* v, s32 n) {
    f32 f;
    std::memcpy(&f, &n, 4);
    unorm16_set_number(v, double(f));
}

// @gow1 00396a58
void unorm16_load(Var* v, Stream* s, u32) { float_var_load(v, s); }

// @gow1 00396318 (s8)  @gow1 0039619c (u8)
void byte_load(Var* v, Stream* s, u32) {
    if (bits_width(v)) return load_bits(v, s);
    stream_read(s, v->value, 1);
}

// @gow1 00394994  bits of a u32  @gow1 00394638 @gow1 00394a48  bits of a u16
// the current int as 1 byte, then the stream's 1 byte, then set_int
void bits_load(Var* v, Stream* s, u32) {
    auto* vt = reinterpret_cast<const VarVt*>(v->vt.get());
    u8 x = u8(reinterpret_cast<s32 (*)(Var*)>(vt->get_int)(v));
    stream_read(s, &x, 1);
    reinterpret_cast<void (*)(Var*, s32)>(vt->set_int)(v, x);
}

// @gow1 00394374  a flag (an int) travels as 2 bytes
void flag_load(Var* v, Stream* s, u32) {
    auto& value = *static_cast<be<s32>*>(v->value.get());
    be<u16> x = u16(u32(value));
    load_le(s, x);
    value = s32(s16(u16(x)));
}

// @gow1 00395340  a choice: 2 bytes. Into a bit field the PS3 hands bits_set the word at the u16 it read
// (its value << 16, then two stack bytes: taken as 0 here)
void choice_load(Var* v, Stream* s, u32) {
    const u32 width = bits_width(v);
    be<u16> x = u16(width ? bits_get(v->value, bits_shift(v), width, bits_bias(v)) : s32(u16_value(v)));
    load_le(s, x);
    if (!bits_width(v)) {
        u16_value(v) = u16(x);
        return;
    }
    const be<u32> from = u32(u16(x)) << 16;
    bits_set(&from, v->value, bits_shift(v), bits_bias(v), bits_width(v));
}

// @gow1 00396cd8  a choice in a byte: 1 byte (into a bit field as for choice_load: its value << 24)
void choice8_load(Var* v, Stream* s, u32) {
    const u32 width = bits_width(v);
    u8 x = u8(width ? bits_get(v->value, bits_shift(v), width, bits_bias(v)) : *static_cast<u8*>(v->value.get()));
    stream_read(s, &x, 1);
    if (!bits_width(v)) {
        *static_cast<u8*>(v->value.get()) = x;
        return;
    }
    const be<u32> from = u32(x) << 24;
    bits_set(&from, v->value, bits_shift(v), bits_bias(v), bits_width(v));
}

// @gow1 001c259c  text up to its size (the last byte always ends it); flag set: only its name hash is kept
void string_load(Var* v, Stream* s, u32) {
    auto* sv = static_cast<StringVar*>(v);
    const s32 n = s32(u32(sv->size_flag)) >> 1;
    if (!(u32(sv->size_flag) & 1)) {
        auto* buf = static_cast<char*>(v->value.get());
        if (u32(s->writing)) {
            stream_read(s, buf, u32(std::strlen(buf)) + 1);
            return;
        }
        for (s32 i = 0; i != n;) {
            char c;
            stream_read(s, &c, 1);
            buf[i++] = c;
            if (!c) break;
        }
        buf[n - 1] = 0;
        return;
    }
    char name[0x100];
    for (s32 i = 0; i != n;) {
        char c;
        stream_read(s, &c, 1);
        name[i++] = c;
        if (!c) break;
    }
    name[n - 1] = 0;
    *static_cast<be<u32>*>(v->value.get()) = name_hash_nocase(name, 0);
}

}  // namespace

// @gow1 001c27dc  the field of 'width' bits at 'shift' in the (unaligned) word, less the bias
s32 bits_get(const void* word, u32 shift, u32 width, u32 bias) {
    u32 w;
    std::memcpy(&w, word, 4);
    w = bswap(w);
    const u32 mask = width ? ((1u << width) - 1) << shift : 0;
    return s32(((w & mask) >> shift) - bias);
}

// @gow1 001c2840  the int at 'from', plus the bias, into that field (width 0: nothing changes)
void bits_set(const void* from, void* word, u32 shift, u32 bias, u32 width) {
    u32 v, w;
    std::memcpy(&v, from, 4);
    std::memcpy(&w, word, 4);
    v = bswap(v);
    w = bswap(w);
    const u32 mask = width ? ((1u << width) - 1) << shift : 0;
    w = (((v + bias) << shift) & mask) | (w & ~mask);
    w = bswap(w);
    std::memcpy(word, &w, 4);
}

namespace {

// @gow1 003959fc @gow1 003958cc @gow1 00395964 @gow1 00395834 @gow1 0034d0a0
// @gow1 0039579c @gow1 003954f4 @gow1 00395a94 @gow1 00395704 @gow1 00395530
// @gow1 00395b2c @gow1 00395bc4 @gow1 00396f70 @gow1 00396ed0 @gow1 0039566c
void var_dtor(Object* o) { object_destruct(o); }

void var_destroy(Object* o, bep<mem::Pool>& pool) {
    object_destruct(o);
    mem::pool_free(pool.get(), o);
}

// @gow1 003959a0
void f32_destroy(Object* o) { var_destroy(o, g_006d0890); }
// @gow1 00395870
void s32_destroy(Object* o) { var_destroy(o, g_006d0888); }
// @gow1 00395908
void u32_destroy(Object* o) { var_destroy(o, g_006d088c); }
// @gow1 003957d8
void s16_destroy(Object* o) { var_destroy(o, g_006d0884); }
// @gow1 0034d3b0
void u16_destroy(Object* o) { var_destroy(o, g_006d086c); }
// @gow1 00395740
void s8_destroy(Object* o) { var_destroy(o, g_006d0880); }
// @gow1 00395498
void u8_destroy(Object* o) { var_destroy(o, g_006d0870); }
// @gow1 00395a38
void flag_destroy(Object* o) { var_destroy(o, g_006d0894); }
// @gow1 003956a8
void string_destroy(Object* o) { var_destroy(o, g_006d087c); }
// @gow1 00394afc
void f16_destroy(Object* o) { var_destroy(o, g_006d086c); }
// @gow1 00395ad0
void bits_destroy(Object* o) { var_destroy(o, g_006d0898); }
// @gow1 00395b68
void bits16_destroy(Object* o) { var_destroy(o, g_006d089c); }
// @gow1 00396f0c
void unorm16_destroy(Object* o) { var_destroy(o, g_006d086c); }
// @gow1 00396e74
void choice8_destroy(Object* o) { var_destroy(o, g_006d0920); }
// @gow1 00395610
void choice_destroy(Object* o) { var_destroy(o, g_006d0878); }

}  // namespace

const VarVt g_f32_vt = {slot(var_dtor), slot(f32_destroy), object_set_name, object_set_hash, var_nothing, number_f32, reinterpret_cast<void (*)()>(gowc::vfs::f32_get_int), slot(var_zero),
    reinterpret_cast<void (*)()>(gowc::vfs::f32_set_number), reinterpret_cast<void (*)()>(gowc::vfs::f32_set_int), var_nothing, var_nothing, slot(var_set_value), slot(word_load)};   // @gow1 004d6d30
const VarVt g_s32_vt = {slot(var_dtor), slot(s32_destroy), object_set_name, object_set_hash, var_nothing, number_s32, reinterpret_cast<void (*)()>(gowc::vfs::s32_get_int), slot(var_zero),
    reinterpret_cast<void (*)()>(gowc::vfs::s32_set_number), reinterpret_cast<void (*)()>(gowc::vfs::s32_set_int), var_nothing, var_nothing, slot(var_set_value), slot(word_load)};   // @gow1 004d6c70
const VarVt g_u32_vt = {slot(var_dtor), slot(u32_destroy), object_set_name, object_set_hash, var_nothing, number_u32, reinterpret_cast<void (*)()>(gowc::vfs::u32_get_int), slot(var_zero),
    reinterpret_cast<void (*)()>(gowc::vfs::u32_set_number), reinterpret_cast<void (*)()>(gowc::vfs::u32_set_int), var_nothing, var_nothing, slot(var_set_value), slot(word_load)};   // @gow1 004d6cb0
const VarVt g_s16_vt = {slot(var_dtor), slot(s16_destroy), object_set_name, object_set_hash, var_nothing, number_s16, reinterpret_cast<void (*)()>(gowc::vfs::s16_get_int), slot(var_zero),
    slot(u16_set_number), reinterpret_cast<void (*)()>(gowc::vfs::s16_set_int), var_nothing, var_nothing, slot(var_set_value), slot(half_load)};   // @gow1 004d6c30
const VarVt g_u16_vt = {slot(var_dtor), slot(u16_destroy), object_set_name, object_set_hash, var_nothing, number_u16, slot(u16_get_int), slot(var_zero),
    slot(u16_set_number), slot(u16_set_int), var_nothing, var_nothing, slot(var_set_value), slot(half_load)};   // @gow1 004d0ef0
const VarVt g_s8_vt = {slot(var_dtor), slot(s8_destroy), object_set_name, object_set_hash, var_nothing, number_s8, reinterpret_cast<void (*)()>(gowc::vfs::s8_get_int), slot(var_zero),
    reinterpret_cast<void (*)()>(gowc::vfs::byte_set_number), reinterpret_cast<void (*)()>(gowc::vfs::byte_set_int), var_nothing, var_nothing, slot(var_set_value), slot(byte_load)};   // @gow1 004d6bb0
const VarVt g_u8_vt = {slot(var_dtor), slot(u8_destroy), object_set_name, object_set_hash, var_nothing, number_u8, reinterpret_cast<void (*)()>(gowc::vfs::u8_get_int), slot(var_zero),
    reinterpret_cast<void (*)()>(gowc::vfs::byte_set_number), reinterpret_cast<void (*)()>(gowc::vfs::byte_set_int), var_nothing, var_nothing, slot(var_set_value), slot(byte_load)};   // @gow1 004d6bf0
const VarVt g_flag_vt = {slot(var_dtor), slot(flag_destroy), object_set_name, object_set_hash, var_nothing, number_none, reinterpret_cast<void (*)()>(gowc::vfs::flag_get_int), slot(var_zero),
    slot(set_number_none), reinterpret_cast<void (*)()>(gowc::vfs::flag_set_int), var_nothing, var_nothing, slot(var_set_value), slot(flag_load)};   // @gow1 004d6ab0

const VarVt g_string_vt = {slot(var_dtor), slot(string_destroy), object_set_name, object_set_hash, var_nothing, number_none, slot(int_none), reinterpret_cast<void (*)()>(gowc::vfs::string_text),
    slot(set_number_none), slot(set_int_none), var_nothing, var_nothing, slot(var_set_value), slot(string_load)};   // @gow1 004d69f0

const VarVt g_f16_vt = {slot(var_dtor), slot(f16_destroy), object_set_name, object_set_hash, var_nothing, number_f16, slot(u16_get_int), slot(var_zero),
    slot(f16_set_number), slot(f16_set_int), var_nothing, var_nothing, slot(var_set_value), slot(f16_load)};   // @gow1 004d6cf0
const VarVt g_bits_vt = {slot(var_dtor), slot(bits_destroy), object_set_name, object_set_hash, var_nothing, number_none, slot(bits_get_int), slot(var_zero),
    slot(set_number_none), slot(bits_set_int), var_nothing, var_nothing, slot(var_set_value), slot(bits_load)};   // @gow1 004d6b70
const VarVt g_bits16_vt = {slot(var_dtor), slot(bits16_destroy), object_set_name, object_set_hash, var_nothing, number_none, slot(bits16_get_int), slot(var_zero),
    slot(set_number_none), slot(bits16_set_int), var_nothing, var_nothing, slot(var_set_value), slot(bits_load)};   // @gow1 004d6b30
const VarVt g_unorm16_vt = {slot(var_dtor), slot(unorm16_destroy), object_set_name, object_set_hash, var_nothing, number_unorm16, slot(u16_get_int), slot(var_zero),
    slot(unorm16_set_number), slot(unorm16_set_int), var_nothing, var_nothing, slot(var_set_value),
    slot(unorm16_load)};   // @gow1 004d6e50
const VarVt g_choice8_vt = {slot(var_dtor), slot(choice8_destroy), object_set_name, object_set_hash, var_nothing, number_none, reinterpret_cast<void (*)()>(gowc::vfs::choice8_get_int), slot(var_zero),
    slot(set_number_none), reinterpret_cast<void (*)()>(gowc::vfs::choice8_set_int), var_nothing, var_nothing, slot(var_set_value), slot(choice8_load)};   // @gow1 004d6e10
const VarVt g_choice_vt = {slot(var_dtor), slot(choice_destroy), object_set_name, object_set_hash, var_nothing, number_none, reinterpret_cast<void (*)()>(gowc::vfs::choice_get_int), slot(var_zero),
    slot(set_number_none), reinterpret_cast<void (*)()>(gowc::vfs::choice_set_int), var_nothing, var_nothing, slot(var_set_value), slot(choice_load)};   // @gow1 004d6a70

namespace {

// the shape every add_* shares
Var* add(const char* dir, const char* name, void* value, u32 kind, const VarVt* vt, bep<mem::Pool>* pool) {
    if (!*pool) *pool = pool_for(sizeof(Var));
    auto* v = static_cast<Var*>(mem::pool_alloc(pool->get()));
    object_construct(v, name, 4);
    v->vt = reinterpret_cast<const ObjectVt*>(vt);
    v->_10 = 0;
    v->value = value;
    v->kind = kind << 28;
    add_object(dir, v);
    return v;
}

}  // namespace

// @gow1 001c2940 (0x1c4974)  into the directory at 'dir', the cursor left where it was
void add_object(const char* dir, Object* o) {
    Cursor* c = g_vfs.cursor.get();
    Dir* was = c->dir.get();
    change_dir(dir);
    dir_add(c->dir.get(), o);
    cursor_set_dir(c, was);
}

// @gow1 001c3a44
Var* add_f32(const char* dir, const char* name, void* value) {
    return add(dir, name, value, 0, &g_f32_vt, &g_006d0890);
}
// @gow1 001c2de8  an f32 variable named by its hash
Var* add_f32_hashed(const char* dir, u32 hash, void* value) {
    if (!g_006d0890) g_006d0890 = pool_for(sizeof(Var));
    auto* v = static_cast<Var*>(mem::pool_alloc(g_006d0890.get()));
    object_construct_hashed(v, hash, 4);
    v->vt = reinterpret_cast<const ObjectVt*>(&g_f32_vt);
    v->kind = 0;
    v->_10 = 0;
    v->value = value;
    v->kind = u32(v->kind) & 0x0fffffff;
    add_object(dir, v);
    return v;
}
// @gow1 001c3dec  a half float (from the u16 pool)
Var* add_f16(const char* dir, const char* name, void* value) {
    return add(dir, name, value, 0, &g_f16_vt, &g_006d086c);
}
// @gow1 001c326c
Var* add_s32(const char* dir, const char* name, void* value) {
    return add(dir, name, value, 1, &g_s32_vt, &g_006d0888);
}
// @gow1 001c3924
Var* add_u32(const char* dir, const char* name, void* value) {
    return add(dir, name, value, 2, &g_u32_vt, &g_006d088c);
}
// @gow1 001c314c
Var* add_s16(const char* dir, const char* name, void* value) {
    return add(dir, name, value, 3, &g_s16_vt, &g_006d0884);
}
// @gow1 001c3d00
Var* add_u16(const char* dir, const char* name, void* value) {
    return add(dir, name, value, 4, &g_u16_vt, &g_006d086c);
}
// @gow1 001c2f74
Var* add_s8(const char* dir, const char* name, void* value) {
    return add(dir, name, value, 5, &g_s8_vt, &g_006d0880);
}
// @gow1 001c3060
Var* add_u8(const char* dir, const char* name, void* value) {
    return add(dir, name, value, 6, &g_u8_vt, &g_006d0870);
}
// @gow1 001c3484
Var* add_flag(const char* dir, const char* name, void* value) {
    return add(dir, name, value, 7, &g_flag_vt, &g_006d0894);
}

// @gow1 001c3ec4 @gow1 001c4108
void string_var_construct(StringVar* v, const char* name, char* buf, u32 size, u32 flag) {
    object_construct(v, name, 4);
    v->vt = reinterpret_cast<const ObjectVt*>(&g_string_vt);
    v->kind = 0;
    v->_10 = 0;
    v->size_flag = (size << 1) | (flag & 1);
    v->value = buf;
    v->kind = (u32(v->kind) & 0x0fffffff) | 0xa0000000;
}

// @gow1 001c401c
StringVar* add_string(const char* dir, const char* name, char* buf, u32 size) {
    if (!g_006d087c) g_006d087c = pool_for(sizeof(StringVar));
    auto* v = static_cast<StringVar*>(mem::pool_alloc(g_006d087c.get()));
    string_var_construct(v, name, buf, size, 0);
    add_object(dir, v);
    return v;
}

// @gow1 001c3f68  the same with the flag set
StringVar* add_string_flagged(const char* dir, const char* name, char* buf, u32 size) {
    if (!g_006d087c) g_006d087c = pool_for(sizeof(StringVar));
    auto* v = static_cast<StringVar*>(mem::pool_alloc(g_006d087c.get()));
    string_var_construct(v, name, buf, size, 1);
    add_object(dir, v);
    return v;
}

// @gow1 0039665c  a choice among named values (kind 7); the names are not kept in this build
void choice_var_construct(Var* v, const char* name, void* value) {
    object_construct(v, name, 4);
    v->vt = reinterpret_cast<const ObjectVt*>(&g_choice_vt);
    v->kind = 0;
    v->_10 = 0;
    v->kind = (u32(v->kind) & 0x0fffffff) | 0x70000000;
    v->value = value;
}

// @gow1 001c338c
Var* add_choice(const char* dir, const char* name, void* value, const void* names, u32 flags) {
    (void)names;
    (void)flags;
    if (!g_006d0878) g_006d0878 = pool_for(sizeof(Var));
    auto* v = static_cast<Var*>(mem::pool_alloc(g_006d0878.get()));
    choice_var_construct(v, name, value);
    add_object(dir, v);
    return v;
}

// @gow1 001c2594  (a debug hook; nothing in this build)
void end_group(const char*) {}

// inlined at each use: the variable's change handler, by its index in a table of 32 (count at 0x52b760)
void set_handler(Var* v, VarHandler* fn) {
    auto& count = *reinterpret_cast<u8*>(g_0052b760);
    auto* table = reinterpret_cast<bfn<VarHandler>*>(g_006d08a0);
    u32 i = 0;
    if (count == 0 || table[0].get() != fn) {
        for (i = 1; i < count && table[i].get() != fn; ++i) {
        }
        if (count == 0) i = 0;
        if (i >= count) {
            i = count;
            v->kind = (u32(v->kind) & ~0x1fu) | (i & 0x1f);
            ++count;
            table[u32(v->kind) & 0x1f] = fn;
            return;
        }
    }
    v->kind = (u32(v->kind) & ~0x1fu) | (i & 0x1f);
}

}  // namespace gowc::vfs
