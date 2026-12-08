// SuperMedo God of War Collection PC - decompiled GOW1: VFS variables (type 4 objects): named pointers to
// engine values, placed in a directory ("/System/Sound/Underwater Volume Scale").
#pragma once
#include "gow1/vfs/vfs.h"

namespace gowc::vfs {

struct Var;
struct Stream;
// the typed slots are stored as void (*)(); their calls cast to the signature given
struct VarVt {
    void (*dtor)();                                     // 0x00
    void (*destroy)();                                  // 0x04
    void (*set_name)(Object* self, const char* name);   // 0x08
    void (*set_hash)(Object* self, u32 hash);           // 0x0c
    void (*slot_10)();
    double (*number)(Var* self);                        // 0x14 the value as a number
    void (*get_int)();      // 0x18 s32 (Var* self)
    void (*slot_1c)();
    void (*set_number)();   // 0x20 void (Var* self, double v)
    void (*set_int)();      // 0x24 void (Var* self, s32 v)
    void (*slot_28)();
    void (*slot_2c)();
    void (*set_value)();    // 0x30 void (Var* self, void* value): what it points at
    void (*load)();         // 0x34 void (Var* self, Stream* s, u32): its value from (or to) the stream
};

struct Var : Object {
    be<u32> _10;        // 0x10 0
    be<u32> kind;       // 0x14 bits 28..31: 0 f32, 1 s32, 2 u32, 3 s16, 4 u16, 5 s8, 6 u8, 7 flag;
                        //      a bit field of the word at value: bits 5..8 its bias, 9..12 its width
                        //      (0: none), 13..17 its shift; bits 0..4 the change handler
    bep<void> value;    // 0x18
};
static_assert(sizeof(Var) == 0x1c);

// a text variable (kind 0xa): a buffer of 'size' chars
struct StringVar : Var {
    be<u32> size_flag;   // 0x1c (size << 1) | flag
};
static_assert(sizeof(StringVar) == 0x20);

// a variable over the bits 'mask' of a u32 (kind 1)
struct BitsVar : Var {
    be<u32> mask;   // 0x1c
};
static_assert(sizeof(BitsVar) == 0x20);

using VarHandler = void(Var* v);

// the variable classes' tables
extern const VarVt g_f32_vt;      // 0x4d6d30
extern const VarVt g_s32_vt;      // 0x4d6c70
extern const VarVt g_u32_vt;      // 0x4d6cb0
extern const VarVt g_s16_vt;      // 0x4d6c30
extern const VarVt g_u16_vt;      // 0x4d0ef0
extern const VarVt g_s8_vt;       // 0x4d6bb0
extern const VarVt g_u8_vt;       // 0x4d6bf0
extern const VarVt g_flag_vt;     // 0x4d6ab0
extern const VarVt g_string_vt;   // 0x4d69f0
extern const VarVt g_f16_vt;      // 0x4d6cf0 a half float
extern const VarVt g_bits_vt;     // 0x4d6b70 bits of a u32 (BitsVar)
extern const VarVt g_bits16_vt;   // 0x4d6b30 bits of a u16 (BitsVar)
extern const VarVt g_unorm16_vt;  // 0x4d6e50 a u16 fraction of 65535
extern const VarVt g_choice8_vt;  // 0x4d6e10 a choice held in a u8
extern const VarVt g_choice_vt;   // 0x4d6a70   // called when the variable changes

// a variable named 'name' in the directory 'dir' (made by the caller) for the value at 'value'
Var* add_f32(const char* dir, const char* name, void* value);    // 0x1c3a44
Var* add_s32(const char* dir, const char* name, void* value);    // 0x1c326c
Var* add_u32(const char* dir, const char* name, void* value);    // 0x1c3924
Var* add_s16(const char* dir, const char* name, void* value);    // 0x1c314c
Var* add_u16(const char* dir, const char* name, void* value);    // 0x1c3d00
Var* add_s8(const char* dir, const char* name, void* value);     // 0x1c2f74
Var* add_u8(const char* dir, const char* name, void* value);     // 0x1c3060
Var* add_flag(const char* dir, const char* name, void* value);   // 0x1c3484
Var* add_f16(const char* dir, const char* name, void* value);    // 0x1c3dec a half float

void add_object(const char* dir, Object* o);   // 0x1c2940 / 0x1c4974
void string_var_construct(StringVar* v, const char* name, char* buf, u32 size, u32 flag);   // 0x1c3ec4
StringVar* add_string(const char* dir, const char* name, char* buf, u32 size);           // 0x1c401c
StringVar* add_string_flagged(const char* dir, const char* name, char* buf, u32 size);   // 0x1c3f68 flag 1
Var* add_f32_hashed(const char* dir, u32 hash, void* value);                             // 0x1c2de8
Var* add_choice(const char* dir, const char* name, void* value, const void* names, u32 flags);   // 0x1c338c
void end_group(const char* dir);                                                          // 0x1c2594 nothing
void set_handler(Var* v, VarHandler* fn);
s32 bits_get(const void* word, u32 shift, u32 width, u32 bias);                // 0x1c27dc
void bits_set(const void* from, void* word, u32 shift, u32 bias, u32 width);   // 0x1c2840   // inlined: Var::kind bits 0..4 index a table of handlers

}  // namespace gowc::vfs
