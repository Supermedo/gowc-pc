// SuperMedo God of War Collection PC - decompiled GOW1: class 30's record factories (c30_factory.cpp): the
// factory vtables the class 30 table (0x6d16c8, data_static_init.cpp) lists.
#pragma once
#include "gowc/types.h"

namespace gowc::engine {

struct ObjHdr;

struct C30FactVt {
    ObjHdr* (*load)(void* self, u8* payload);  // 0x00
    void (*alloc)();                           // 0x04  0x1d7230 returns that + 8
    void (*slot_08)();                         // 0x08
};

extern const C30FactVt g_c30_fact_vt_7388;   // 0x4d7388
extern const C30FactVt g_c30_fact_vt_73b8;   // 0x4d73b8
extern const C30FactVt g_c30_fact_vt_73f0;   // 0x4d73f0
extern const C30FactVt g_c30_fact_vt_7428;   // 0x4d7428
extern const C30FactVt g_c30_fact_vt_7460;   // 0x4d7460
extern const C30FactVt g_c30_fact_vt_7498;   // 0x4d7498
extern const C30FactVt g_c30_fact_vt_74f0;   // 0x4d74f0
extern const C30FactVt g_c30_fact_vt_7528;   // 0x4d7528
extern const C30FactVt g_c30_fact_vt_7560;   // 0x4d7560
extern const C30FactVt g_c30_fact_vt_7598;   // 0x4d7598
extern const C30FactVt g_c30_fact_vt_75d0;   // 0x4d75d0
extern const C30FactVt g_c30_fact_vt_75e8;   // 0x4d75e8
extern const C30FactVt g_c30_fact_vt_7600;   // 0x4d7600
extern const C30FactVt g_c30_fact_vt_7618;   // 0x4d7618

// the class-30 C++ objects: a vtable at +0, the Node (ObjHdr) at +8, the owner's type list at +0x78.
// slots 0/4 destroy (4 also frees), slot 8 runs on activation, slot 0x0c on deactivation, slot 0x10 resets
struct C30ObjVt {
    void (*dtor)(u8* o);          // 0x00
    void (*destroy)(u8* o);       // 0x04
    void (*on_activate)(u8* o);   // 0x08
    void (*slot_0c)(u8* o);       // 0x0c
    void (*reset)(u8* o);         // 0x10
};
extern const C30ObjVt g_c30_obj_base_vt;   // 0x4d4a20
void c30_obj_nop(u8* o);                   // 0x381ed0 (and copies)
void c30_obj_base_dtor(u8* o);             // 0x381f24 the Node detached

void trail_def_build(u8* o, const u8* src, s32 n);   // 0x1499f8
void trail_def_init(u8* o, const u8* src, s32 n);    // 0x149f74

}  // namespace gowc::engine
