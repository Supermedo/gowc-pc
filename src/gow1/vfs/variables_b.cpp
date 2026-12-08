// SuperMedo God of War Collection PC - decompiled GOW1: VFS variables, the typed get / set slots of the
// number variables, the u8 bit variable (table 0x4d6af0), the variable base table
// 0x4d6a30 and the adders A's variables.cpp has not got: bit variables by name, "flagged" variables
// (kind bit 26) and the vector adders ("Position:X" ... one f32 per component).
//
// A number slot works on the value itself, or, when the variable's kind names a bit field (bits 9..12 its
// width), on that field of the (unaligned) word at the value through bits_get / bits_set.
#include <cstdio>
#include <cstring>

#include "sdk/cxxrt.h"
#include "gow1/vfs/variables.h"
#include "gow1/vfs/tweak_template.h"
#include "gow1/mem/heap.h"

extern "C" {
extern gowc::bep<gowc::mem::Pool> g_006d0874;   // u8 bit variables
extern gowc::bep<gowc::mem::Pool> g_006d0898;   // bit variables
extern gowc::bep<gowc::mem::Pool> g_006d089c;   // u16 bit variables
extern gowc::bep<gowc::mem::Pool> g_006d09a4;   // template member links
}

namespace gowc::vfs {

namespace {

template <class F>
void (*vslot(F* f))() { return reinterpret_cast<void (*)()>(f); }

u32 field_shift(const Var* v) { return (u32(v->kind) >> 13) & 0x1f; }
u32 field_width(const Var* v) { return (u32(v->kind) >> 9) & 0xf; }
u32 field_bias(const Var* v) { return (u32(v->kind) >> 5) & 0xf; }

// the bit field at the value, as bits_get reads it (the PS3 first copies the 4 bytes to the stack)
s32 field_get(const Var* v) {
    u8 word[4];
    std::memcpy(word, v->value.get(), 4);
    return bits_get(word, field_shift(v), field_width(v), field_bias(v));
}

// 'n' into the bit field at the value
void field_set(Var* v, s32 n) {
    const be<s32> from = n;
    bits_set(&from, v->value.get(), field_shift(v), field_bias(v), field_width(v));
}

// fctiwz / fctidz: toward zero, saturating, NaN the most negative value
s32 to_s32(double x) {
    if (!(x == x)) return s32(0x80000000u);
    if (x >= 2147483648.0) return 0x7fffffff;
    if (x <= -2147483648.0) return s32(0x80000000u);
    return s32(x);
}
s64 to_s64(double x) {
    if (!(x == x)) return s64(0x8000000000000000ull);
    if (x >= 9223372036854775808.0) return 0x7fffffffffffffffll;
    if (x <= -9223372036854775808.0) return s64(0x8000000000000000ull);
    return s64(x);
}

template <class T>
be<T>& value_of(Var* v) { return *static_cast<be<T>*>(v->value.get()); }

}  // namespace

// ---- f32 (table 0x4d6d30)

// @gow1 00394bc8  the float toward zero, or the bit field
s32 f32_get_int(Var* v) {
    if (field_width(v)) return field_get(v);
    return to_s32(double(f32(value_of<f32>(v))));
}
// @gow1 00394768
void f32_set_number(Var* v, double x) { value_of<f32>(v) = f32(x); }
// @gow1 003948e8  the int as a float (through a 64-bit convert), or into the bit field
void f32_set_int(Var* v, s32 n) {
    if (field_width(v)) return field_set(v, n);
    value_of<f32>(v) = f32(double(s64(n)));
}

// ---- s32 (table 0x4d6c70) / u32 (0x4d6cb0)

// @gow1 00394dbc
s32 s32_get_int(Var* v) {
    if (field_width(v)) return field_get(v);
    return value_of<s32>(v);
}
// @gow1 003947d8
void s32_set_number(Var* v, double x) { value_of<s32>(v) = to_s32(x); }
// @gow1 003951bc
void s32_set_int(Var* v, s32 n) {
    if (field_width(v)) return field_set(v, n);
    value_of<s32>(v) = n;
}
// @gow1 00394e5c
s32 u32_get_int(Var* v) {
    if (field_width(v)) return field_get(v);
    return s32(u32(value_of<u32>(v)));
}
// @gow1 00394798  a 64-bit convert, its low word kept
void u32_set_number(Var* v, double x) { value_of<u32>(v) = u32(u64(to_s64(x))); }
// @gow1 00395150
void u32_set_int(Var* v, s32 n) {
    if (field_width(v)) return field_set(v, n);
    value_of<u32>(v) = u32(n);
}

// ---- s16 (table 0x4d6c30)

// @gow1 00394efc
s32 s16_get_int(Var* v) {
    if (field_width(v)) return field_get(v);
    return s16(value_of<s16>(v));
}
// @gow1 003950e4
void s16_set_int(Var* v, s32 n) {
    if (field_width(v)) return field_set(v, n);
    value_of<u16>(v) = u16(n);
}

// ---- s8 (table 0x4d6bb0) / u8 (0x4d6bf0)

// @gow1 00394d18
s32 s8_get_int(Var* v) {
    if (field_width(v)) return field_get(v);
    return s8(*static_cast<u8*>(v->value.get()));
}
// @gow1 00394854 @gow1 00394894  (s8 and u8: the low byte of the int)
void byte_set_number(Var* v, double x) { *static_cast<u8*>(v->value.get()) = u8(to_s32(x)); }
// @gow1 0039500c @gow1 00394fa0  (s8 and u8)
void byte_set_int(Var* v, s32 n) {
    if (field_width(v)) return field_set(v, n);
    *static_cast<u8*>(v->value.get()) = u8(n);
}
// @gow1 00394c78
s32 u8_get_int(Var* v) {
    if (field_width(v)) return field_get(v);
    return *static_cast<u8*>(v->value.get());
}

// ---- flag (0x4d6ab0), string (0x4d69f0)

// @gow1 00394350
s32 flag_get_int(Var* v) { return value_of<s32>(v); }
// @gow1 00394360
void flag_set_int(Var* v, s32 n) { value_of<s32>(v) = n; }
// @gow1 00394744  slot 0x1c of a text variable: its buffer
void* string_text(Var* v) { return v->value.get(); }

// ---- choice (0x4d6a70, a u16) / choice8 (0x4d6e10, a u8): the index, sign-extended

// @gow1 00394b60
s32 choice_get_int(Var* v) {
    if (field_width(v)) return s16(field_get(v));
    return s16(value_of<s16>(v));
}
// @gow1 00395078
void choice_set_int(Var* v, s32 n) {
    if (field_width(v)) return field_set(v, n);
    value_of<u16>(v) = u16(n);
}
// @gow1 00396c6c
s32 choice8_get_int(Var* v) {
    if (field_width(v)) return s8(field_get(v));
    return s8(*static_cast<u8*>(v->value.get()));
}
// @gow1 00396e04
void choice8_set_int(Var* v, s32 n) {
    if (field_width(v)) return field_set(v, n);
    *static_cast<u8*>(v->value.get()) = u8(n);
}

// ---- the variable base table 0x4d6a30: number/int none, the value and load slots pure

const VarVt& var_base_vt();

namespace {

// @gow1 003948b8 @gow1 00394964  (its destructor and its deleting destructor: neither frees)
void var_base_destruct(Object* o) {
    o->vt = reinterpret_cast<const ObjectVt*>(&var_base_vt());
    object_destruct(o);
}

}  // namespace

// The slots shared with the other tables are the same PS3 functions; they are static in A's
// variables.cpp, so they are taken from those tables (built on first use, after static init).
// @gow1 004d6a30
const VarVt& var_base_vt() {
    static const VarVt vt = {vslot(var_base_destruct), vslot(var_base_destruct), object_set_name, object_set_hash,
                             g_string_vt.slot_10, g_string_vt.number, g_string_vt.get_int, g_flag_vt.slot_1c,
                             g_string_vt.set_number, g_string_vt.set_int, g_string_vt.slot_28, g_string_vt.slot_2c,
                             vslot(sdk::pure_virtual_called), vslot(sdk::pure_virtual_called)};
    return vt;
}

// ---- the u8 bit variable (table 0x4d6af0): the bits 'mask' of a byte (BitsVar, kind 1)

// @gow1 003946ec  1 if any masked bit is set
s32 bits8_get_int(Var* v) {
    auto* b = static_cast<BitsVar*>(v);
    return (*static_cast<u8*>(v->value.get()) & u32(b->mask)) != 0;
}
// @gow1 0039470c  or the mask in, or clear it
void bits8_set_int(Var* v, s32 on) {
    auto* b = static_cast<BitsVar*>(v);
    u8& x = *static_cast<u8*>(v->value.get());
    x = on ? u8(u32(b->mask) | x) : u8(x & ~u32(b->mask));
}

namespace {

// @gow1 003955d4
void bits8_destruct(Object* o) {
    o->vt = reinterpret_cast<const ObjectVt*>(&var_base_vt());
    object_destruct(o);
}
// @gow1 00395578
void bits8_destroy(Object* o) {
    bits8_destruct(o);
    mem::pool_free(g_006d0874.get(), o);
}

}  // namespace

// The rest of its slots (none / zero / the value / the load of a bit variable) are the u32 bit variable's.
// @gow1 004d6af0
const VarVt& bits8_vt() {
    static const VarVt vt = {vslot(bits8_destruct), vslot(bits8_destroy), object_set_name, object_set_hash,
                             g_bits_vt.slot_10, g_bits_vt.number, vslot(bits8_get_int), g_bits_vt.slot_1c,
                             g_bits_vt.set_number, vslot(bits8_set_int), g_bits_vt.slot_28, g_bits_vt.slot_2c,
                             g_bits_vt.set_value, g_bits_vt.load};
    return vt;
}

// ---- bit variable constructors and adders

namespace {

void bits_var_init(BitsVar* v, void* value, u32 mask, const VarVt* vt) {
    v->kind = 0;
    v->vt = reinterpret_cast<const ObjectVt*>(&var_base_vt());
    v->_10 = 0;
    v->vt = reinterpret_cast<const ObjectVt*>(vt);
    v->mask = mask;
    v->value = value;
    v->kind = (u32(v->kind) & 0x0fffffff) | 0x10000000;
}

}  // namespace

// @gow1 001c2a14 @gow1 001c41ac  a u8 bit variable named 'name'
void bits8_var_construct(BitsVar* v, const char* name, void* value, u32 mask) {
    object_construct(v, name, 4);
    bits_var_init(v, value, mask, &bits8_vt());
}
// @gow1 001c2bb8 @gow1 001c2c44  the same named by a hash
void bits8_var_construct_hashed(BitsVar* v, u32 hash, void* value, u32 mask) {
    object_construct_hashed(v, hash, 4);
    bits_var_init(v, value, mask, &bits8_vt());
}
// @gow1 001c375c @gow1 001c3898  a (u32) bit variable named 'name'
void bits_var_construct(BitsVar* v, const char* name, void* value, u32 mask) {
    object_construct(v, name, 4);
    bits_var_init(v, value, mask, &g_bits_vt);
}
// @gow1 001c3594 @gow1 001c36d0  a u16 bit variable named 'name'
void bits16_var_construct(BitsVar* v, const char* name, void* value, u32 mask) {
    object_construct(v, name, 4);
    bits_var_init(v, value, mask, &g_bits16_vt);
}

namespace {

BitsVar* bits_alloc(bep<mem::Pool>& pool) {
    if (!pool) pool = pool_for(sizeof(BitsVar));
    return static_cast<BitsVar*>(mem::pool_alloc(pool.get()));
}

}  // namespace

// @gow1 001c37e8  the bits 'mask' of the u32 at 'value'
Var* add_bits(const char* dir, const char* name, void* value, u32 mask) {
    BitsVar* v = bits_alloc(g_006d0898);
    bits_var_construct(v, name, value, mask);
    add_object(dir, v);
    return v;
}
// @gow1 001c3620  the bits 'mask' of the u16 at 'value'
Var* add_bits16(const char* dir, const char* name, void* value, u32 mask) {
    BitsVar* v = bits_alloc(g_006d089c);
    bits16_var_construct(v, name, value, mask);
    add_object(dir, v);
    return v;
}
// @gow1 001c4238  the bits 'mask' of the byte at 'value'
Var* add_bits8(const char* dir, const char* name, void* value, u32 mask) {
    BitsVar* v = bits_alloc(g_006d0874);
    bits8_var_construct(v, name, value, mask);
    add_object(dir, v);
    return v;
}

// @gow1 001c8fb0  a template member over some bits of a u8 field (linked at the tail of its member list)
Var* template_add_bits8(TweakTemplate* t, u32 hash, const void* base, const void* field, u32 mask) {
    BitsVar* v = bits_alloc(g_006d0874);
    bits8_var_construct_hashed(v, hash, const_cast<void*>(field), mask);
    if (!g_006d09a4) g_006d09a4 = pool_for(0x10);   // 0x1c859c
    auto* l = static_cast<TemplateMember*>(mem::pool_alloc(g_006d09a4.get()));
    l->var = v;
    l->offset = u32(static_cast<const u8*>(field) - static_cast<const u8*>(base));
    l->prev = nullptr;
    TemplateMember* tail = t->members.prev.get();
    l->next = reinterpret_cast<TemplateMember*>(&t->members);
    t->members.prev = l;
    l->prev = tail;
    tail->next = l;
    return v;
}

// ---- "flagged" variables: kind bit 26 set after the plain add

namespace {

Var* flagged(Var* v) {
    v->kind = u32(v->kind) | 0x04000000;
    return v;
}

}  // namespace

// @gow1 001c3560
Var* add_flag_flagged(const char* dir, const char* name, void* value) { return flagged(add_flag(dir, name, value)); }
// @gow1 001c3238
Var* add_s16_flagged(const char* dir, const char* name, void* value) { return flagged(add_s16(dir, name, value)); }
// @gow1 001c3358
Var* add_s32_flagged(const char* dir, const char* name, void* value) { return flagged(add_s32(dir, name, value)); }
// @gow1 001c3450
Var* add_choice_flagged(const char* dir, const char* name, void* value, const void* names, u32 flags) {
    return flagged(add_choice(dir, name, value, names, flags));
}
// @gow1 001c3a10
Var* add_u32_flagged(const char* dir, const char* name, void* value) { return flagged(add_u32(dir, name, value)); }
// @gow1 001c3b2c
Var* add_f32_flagged(const char* dir, const char* name, void* value) { return flagged(add_f32(dir, name, value)); }
// @gow1 001c40d0  a 32-char text
Var* add_string32_flagged(const char* dir, const char* name, char* buf) {
    return flagged(add_string(dir, name, buf, 0x20));
}

// ---- vectors: one f32 per component bit in 'mask' (0..3), named "<name>:<component letter>"

// @gow1 001c3b60  (flagged f32s)
s32 add_vec_flagged(const char* dir, const char* name, void* value, u32 mask, const char* letters) {
    char buf[0x108];
    auto* p = static_cast<u8*>(value);
    for (u32 i = 0; i < 4; ++i, p += 4) {
        if ((s32(mask) >> i) & 1) {
            std::snprintf(buf, sizeof buf, "%s:%c", name, s8(letters[i]));
            add_f32_flagged(dir, buf, p);
        }
    }
    return 0;
}

// @gow1 001c3c30  the debug range (min, max, step and one more word) is not kept in this build
s32 add_vec(const char* dir, const char* name, void* value, u32 mask, f32 min, f32 max, f32 step, s32 extra,
            const char* letters) {
    (void)min;
    (void)max;
    (void)step;
    (void)extra;
    char buf[0x108];
    auto* p = static_cast<u8*>(value);
    for (u32 i = 0; i < 4; ++i, p += 4) {
        if ((s32(mask) >> i) & 1) {
            std::snprintf(buf, sizeof buf, "%s:%c", name, s8(letters[i]));
            add_f32(dir, buf, p);
        }
    }
    return 0;
}

}  // namespace gowc::vfs

// not yet relinked: variables.cpp's tables name these slots by address
using gowc::s32;
using gowc::vfs::Var;
extern "C" {
}
