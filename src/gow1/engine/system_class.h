// SuperMedo God of War Collection PC - decompiled GOW1: the system base (vtable 0x4d48c0), a class manager
// that only counts its active objects. See system_class.cpp.
#pragma once
#include "gow1/engine/object.h"
#include "gow1/mem/frame_arena.h"
#include "gow1/mem/heap.h"

namespace gowc::engine {

struct System {
    bep<const ObjClassVt> vt;   // 0x00
    ObjHdr hdr;                 // 0x04
    be<u32> max_active;         // 0x18
    be<u32> _1c;                // 0x1c
    be<s32> _20;                // 0x20
    be<u32> _24;                // 0x24
    be<u32> active_count;       // 0x28
};
GOWC_SIZE(System, 0x2c);

// class 10, the clocks (0x4d67b0)
struct ClockSystem : System {
    bep<mem::DoubleArena> arena;   // 0x2c
};
GOWC_SIZE(ClockSystem, 0x30);

// the system base's slots (src/engine/engine/system_base.cpp)
void system_dtor(ObjClass* c);
void system_destroy_self(ObjClass* c);
void system_register(ObjClass* c);
void system_update_all(ObjClass*);
void system_shutdown(ObjClass* c);
ObjHdr* system_create(ObjClass* c, const ObjDef* def);
bool system_activate(ObjClass* c, ObjHdr* o);
bool system_deactivate(ObjClass* c, ObjHdr* o);
void system_destroy(ObjClass* c, ObjHdr* o);
void system_slot_28(ObjClass*, ObjHdr*);
void system_slot_2c(ObjClass*);
void system_pause_all(ObjClass*);
void system_resume_all(ObjClass*);
ObjHdr* system_alloc(ObjClass*, const ObjDef*);
void* system_slot_50(ObjClass*, ObjHdr*);
void system_free(ObjClass*, ObjHdr*);
bool system_construct(ObjClass*, ObjHdr*, const ObjDef*);
bool system_can_free(ObjClass*);
bool system_can_deactivate(ObjClass*, ObjHdr*);
bool system_can_activate(ObjClass*, ObjHdr*);
ObjHdr* system_find_existing(ObjClass*, const ObjDef*);
void system_construct_hdr(System* s, const ObjDef* def);   // the inlined base constructor's header part
void clock_register(ObjClass* c);   // 0x1bd2d0 class 10: a 0x300-byte double arena

extern const ObjClassVt g_clock_vt;                  // 0x4d67b0 class 10
extern const ObjClassVt g_frame_start_vt;            // 0x4d6738 class 11
#if GOWC_GAME == 2
extern const ObjClassVt g_clock_vt2, g_frame_start_vt2;   // GOW2 0x517280, 0x517208 (src/gow2/engine/class_manager.cpp)
#endif
ObjHdr* clock_system_alloc(const ObjDef* def);       // class 10 (GOW2 10)
ObjHdr* frame_start_system_alloc(const ObjDef* def); // class 11 (GOW2 11)
extern const ObjClassVt g_system_vt;                 // 0x4d48c0
extern const ObjClassVt g_world_level_base_vt;       // 0x4d6fa8
extern const ObjClassVt g_world_level_vt;            // 0x4d6f30
void system_init(System* s, const ObjDef* def);      // the inlined base constructor (table 0x4d48c0)
extern bfn<void()> g_frame_end_hook;                 // 0x6cffc4 (GOW2 0x821fc4; system_base.cpp)
bfn<void()> set_frame_end_hook(bfn<void()> hook);    // 0x1bd2ac

}  // namespace gowc::engine
