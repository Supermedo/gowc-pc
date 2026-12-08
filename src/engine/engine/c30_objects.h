// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: class 30's (GOW2 25's) 0xa4-byte
// record object, the one eleven of the fourteen factories build (moved from src/gow1/engine/c30_factory.cpp).
#pragma once
#include "gow1/engine/object.h"

namespace gowc::engine {

struct C30ObjA4 {
    ObjDef def;          // 0x00
    be<u32> src_04;      // 0x10 payload +4
    char name[0x18];     // 0x14 payload +0x54
    char name2[0x18];    // 0x2c payload +0x6c
    u8 body[0x58];       // 0x44 payload +0x84
    be<f32> _9c;         // 0x9c payload +0xdc
    be<f32> _a0;         // 0xa0 payload +0xe0
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(C30ObjA4, src_04, 0x10);
GOWC_OFFSET(C30ObjA4, name, 0x14);
GOWC_OFFSET(C30ObjA4, name2, 0x2c);
GOWC_OFFSET(C30ObjA4, body, 0x44);
GOWC_OFFSET(C30ObjA4, _9c, 0x9c);
#pragma clang diagnostic pop
GOWC_SIZE(C30ObjA4, 0xa4);

void c30_obj_a4_construct(C30ObjA4* o, u8* p);   // GOW1 0x1edc34, GOW2 0x2cecd8

struct C30Obj34 {
    ObjDef def;          // 0x00
    be<u32> src_04;      // 0x10 payload +4
    char name[0x18];     // 0x14 payload +0x70
    be<u32> flags;       // 0x2c payload +0x54
    bep<void> extra;     // 0x30 curve or path
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(C30Obj34, src_04, 0x10);
GOWC_OFFSET(C30Obj34, name, 0x14);
GOWC_OFFSET(C30Obj34, flags, 0x2c);
GOWC_OFFSET(C30Obj34, extra, 0x30);
#pragma clang diagnostic pop
GOWC_SIZE(C30Obj34, 0x34);

void c30_obj_34_construct(C30Obj34* o, u8* p);   // GOW1 0x1e8e60, GOW2 0x2e7a28 / 0x2e7b28

// ---- (from src/gow1/engine/c30_factory.cpp) the class-30 C++ objects' base (C30ObjVt,
// gow1/engine/c30_factory.h) and the type lists every factory's slot 8 makes

// a type list: the class's objects of one type, linked through their ObjHdr (+8)
struct C30TypeList {
    bep<void> vt;          // 0x00
    bep<ObjLink> head;     // 0x04
    bep<ObjLink> tail;     // 0x08
};
GOWC_SIZE(C30TypeList, 0xc);

// a type list's vtable: one slot, (list, class) once a frame
struct C30ListVt {
    void (*slot_00)();
};

C30TypeList* c30_list_alloc(const C30ListVt* vt);   // a 12-byte type list from the class's pool (inlined on the PS3)
void* c30_list_alloc_7650();                        // GOW1 0x1d6e1c, GOW2 0x2cffd8
void* c30_list_alloc_7ca8();                        // GOW1 0x1ed1c0, GOW2 0x2ce218

void c30_obj90_dtor(u8* p);      // GOW1 0x3a6f40, GOW2 0x4365a0: the base destructor
void c30_obj90_destroy(u8* p);   // GOW1 0x3a6ee8, GOW2 0x436548

}  // namespace gowc::engine
