// SuperMedo God of War Collection PC - decompiled GOW2: class 4's level records, the script objects' definitions
// (GOW1 src/gow1/engine/level_sets.cpp c4_level_record_load 0x15c6b0 / c4_obj_def_init 0x15c538). GOW2's
// definition is 0x50 bytes: the record's name, and a copy of the script type's 0x1c-byte description (found by
// the type's name; else the default one, which only runs nothing), whose first word, when set, is called with
// the new definition.
#include <cstring>
#include <utility>

#include "gow1/engine/frame_registry.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"

namespace gowc::engine {

void script_type_setup(const char* name, void* data, u16 flags);   // 0x24ff78 (script_registry.cpp)

namespace {

void swap16(u8* p) { std::swap(p[0], p[1]); }
void swap32(u8* p) {
    std::swap(p[0], p[3]);
    std::swap(p[1], p[2]);
}

}  // namespace

// @gow2 002d22a8 @gow2 002d22a4  (GOW1 c4_no_run; 0x2d22a4: the same code)
void c4_no_run2(void*) {}

// a script type's description (what a "SCR_..." name finds)
struct C4ScriptType2 {
    bfn<void(void* def)> init;   // 0x00 called with each definition made (0: none)
    be<u32> _04, _08;            // 0x04
    bfn<void(void*)> run;        // 0x0c
    be<u32> _10, _14, _18;       // 0x10
};
GOWC_SIZE(C4ScriptType2, 0x1c);

C4ScriptType2 g_c4_default_script_type2 = {nullptr, 0, 0, c4_no_run2, 0, 0, 0};   // @gow2 0056c9bc

struct C4ObjDef2 {
    be<u32> id;            // 0x00 4
    be<u32> _04;           // 0x04
    char name[0x18];       // 0x08 the record's name (its last character cleared)
    be<u16> joint;         // 0x20 payload +0x1e
    be<u16> sub;           // 0x22 payload +0x1c
    C4ScriptType2 type;    // 0x24
    be<u16> _40;           // 0x40 payload +0x22
    be<u16> flags;         // 0x42 payload +0x20
    bep<u8> data;          // 0x44 the payload after its 0x24-byte header (heap)
    be<u32> data_size;     // 0x48
    be<u32> _4c;           // 0x4c flags & 8: 4 + 4 * the data's first word
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(C4ObjDef2, type, 0x24);
GOWC_OFFSET(C4ObjDef2, data, 0x44);
#pragma clang diagnostic pop
GOWC_SIZE(C4ObjDef2, 0x50);

// @gow2 0024ff28  the script type described under the payload's name (+4), else the default
C4ScriptType2* c4_script_type_find2(u8* p) {
    if (void* t = find_named(reinterpret_cast<char*>(p + 4))) return static_cast<C4ScriptType2*>(t);
    return &g_c4_default_script_type2;
}

// @gow2 002511bc @gow2 00250ffc  GOW1 c4_obj_def_init 0x15c538
// @lib gow2 00372eec strncpy
void c4_obj_def_init2(C4ObjDef2* d, u8* rec, u8* p) {
    d->id = 4;
    d->_04 = 0;
    std::strncpy(d->name, reinterpret_cast<char*>(rec + 8), 0x18);
    d->name[0x17] = 0;
    d->joint = u16(*reinterpret_cast<be<u16>*>(p + 0x1e));
    d->sub = u16(*reinterpret_cast<be<u16>*>(p + 0x1c));
    std::memcpy(&d->type, c4_script_type_find2(p), sizeof(C4ScriptType2));
    d->_40 = u16(*reinterpret_cast<be<u16>*>(p + 0x22));
    d->flags = u16(*reinterpret_cast<be<u16>*>(p + 0x20));
    const u32 size = u32(*reinterpret_cast<be<u32>*>(rec + 4)) - 0x24;
    d->data = nullptr;
    d->_4c = 0;
    d->data_size = size;
    if (size != 0) {
        if (u16(*reinterpret_cast<be<u16>*>(p + 0x20)) & 8) d->_4c = u32(*reinterpret_cast<be<u32>*>(p + 0x24)) * 4 + 4;
        d->data = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), u32(d->data_size), 0x10));
        std::memcpy(d->data.get(), p + 0x24, u32(d->data_size));
        script_type_setup(reinterpret_cast<char*>(p + 4), d->data.get(), u16(d->flags));
    }
    if (auto* init = d->type.init.get()) init(d);
}

// @gow2 0025137c  slot 0x28 of class 4's levels (GOW1 c4_level_record_load 0x15c6b0). GOW2 swaps the id word twice
// (it ends as it was).
ObjHdr* c4_level_record_load2(ObjClass*, void* rec, void* payload) {
    auto* p = static_cast<u8*>(payload);
    swap32(p);
    swap32(p);
    swap16(p + 0x22);
    swap16(p + 0x1c);
    swap16(p + 0x1e);
    swap16(p + 0x20);
    auto* d = static_cast<C4ObjDef2*>(mem::alloc(sizeof(C4ObjDef2)));
    c4_obj_def_init2(d, static_cast<u8*>(rec), p);
    return reinterpret_cast<ObjHdr*>(d);
}

}  // namespace gowc::engine
