// SuperMedo God of War Collection PC - decompiled GOW1 / GOW2: the system base's slots (vtable GOW1 0x4d48c0;
// GOW2's systems 0x517208 / 0x517280 use the same bodies) and class 10's register (split from
// src/gow1/engine/system_class.cpp).
#include "gow1/engine/system_class.h"
#include "gow1/engine/system21.h"
#include "gow1/mem/heap.h"

extern "C" {
extern gowc::be<gowc::u32> g_0052b878;   // set: the frame started (class 11 exists)
}

namespace gowc::engine {

// a frame-end hook (set_frame_end_hook sets it, returning the old one; the movie player's frame while a movie is
// on; moved from src/gow1/engine/system_class.cpp)
bfn<void()> g_frame_end_hook;   // @gow1 006cffc4 @gow2 00821fc4

// @gow1 001bd2ac @gow2 002b1db4
bfn<void()> set_frame_end_hook(bfn<void()> hook) {
    const bfn<void()> old = g_frame_end_hook;
    g_frame_end_hook = hook;
    return old;
}

namespace {
System* sys(ObjClass* c) { return reinterpret_cast<System*>(c); }
void set_root(ObjClass* c) { c->vt = &g_obj_class_root_vt; }
}  // namespace

// @gow1 00381740 @gow2 00412c28  @gow1 0039340c @gow2 0042ac5c  @gow1 003933f8 @gow2 0042ac0c
void system_dtor(ObjClass* c) { set_root(c); }
// @gow1 00381710 @gow2 00412ad0  @gow1 003933bc @gow2 0042ac20  @gow1 00393420 @gow2 0042ac70
void system_destroy_self(ObjClass* c) {
    set_root(c);
    mem::free_checked(c);
}
// @gow1 00381298 @gow2 00412914
void system_register(ObjClass* c) { g_006cffd0[obj_type(c->hdr.id)] = c; }
// @gow1 00381538 @gow2 00412b08
void system_update_all(ObjClass*) {}
// @gow1 00381634 @gow2 00412c04
void system_shutdown(ObjClass* c) {
    const u32 t = obj_type(c->hdr.id);
    if (g_006cffd0[t].get() == c) g_006cffd0[t] = nullptr;
}
// @gow1 003812ac @gow2 00412928
ObjHdr* system_create(ObjClass* c, const ObjDef* def) {
    if (ObjHdr* o = c->vt->find_existing(c, def)) return o;
    ObjHdr* o = c->vt->alloc(c, def);
    c->vt->construct(c, o, def);
    return o;
}
// @gow1 003813a0 @gow2 00412a1c
bool system_activate(ObjClass* c, ObjHdr* o) {
    System* s = sys(c);
#if GOWC_GAME == 1
    if (u32(s->active_count) >= u32(s->max_active) || !c->vt->can_activate(c, o)) return false;
#else
    if (!c->vt->can_activate(c, o)) return false;   // (GOW2 0x412a1c: no max_active check)
#endif
    s->active_count = u32(s->active_count) + 1;
    o->state = u16(o->state) | kObjStateActive;
    return true;
}
// @gow1 0038153c @gow2 00412b0c
bool system_deactivate(ObjClass* c, ObjHdr* o) {
    if (!c->vt->can_deactivate(c, o)) return false;
    System* s = sys(c);
    s->active_count = u32(s->active_count) - 1;
    const u16 st = o->state;
    o->state = u16(st & 0xfffa);
    if (st & kObjStateDestroy) c->vt->destroy(c, o);
    return true;
}
// @gow1 00381200 @gow2 0041287c
void system_destroy(ObjClass* c, ObjHdr* o) {
    if (c->vt->can_free(c)) c->vt->free(c, o);
}
// @gow1 00381450
void system_slot_28(ObjClass*, ObjHdr*) {}
// @gow1 00381458
void system_slot_2c(ObjClass*) {}
// @gow1 00381534 @gow2 00412b04
void system_pause_all(ObjClass*) {}
// @gow1 00381530 @gow2 00412aa4 @gow2 00412b00
void system_resume_all(ObjClass*) {}
// @gow1 0038145c
ObjHdr* system_alloc(ObjClass*, const ObjDef*) { return nullptr; }
// @gow1 00381464
void* system_slot_50(ObjClass*, ObjHdr*) { return nullptr; }
// @gow1 00381294 @gow2 00412910
void system_free(ObjClass*, ObjHdr*) {}
// @gow1 0038146c
bool system_construct(ObjClass*, ObjHdr*, const ObjDef*) { return true; }
// @gow1 0038128c @gow2 00412908
bool system_can_free(ObjClass*) { return true; }
// @gow1 003811f8 @gow2 00412874
bool system_can_deactivate(ObjClass*, ObjHdr*) { return true; }
// @gow1 00381474 @gow2 00412ab8 @gow2 00412ac0
bool system_can_activate(ObjClass*, ObjHdr*) { return true; }
// @gow1 0038147c @gow2 00412a9c @gow2 00412aa8 @gow2 00412ab0 @gow2 00412ac8
ObjHdr* system_find_existing(ObjClass*, const ObjDef*) { return nullptr; }

void system_construct_hdr(System* s, const ObjDef* def) {
    auto* d = reinterpret_cast<const be<u32>*>(def);
    const u32 id = d[0];
    s->hdr.id = (id & 0x0fff0000) | (id & 0xffff) | 0x40000000;
    s->hdr.state = kObjStateNew;
    s->hdr.prev = nullptr;
    s->hdr.next = nullptr;
    s->hdr.guard = 0xdeadbeef;
    s->max_active = u32(d[3]);
    s->_1c = u32(d[2]);
    s->_20 = -1;
    s->active_count = 0;
    s->hdr.guard = u32(d[4]);
}

// ---- class 10

// @gow1 001bd2d0 @gow2 002b1f10  a 0x300-byte double arena
void clock_register(ObjClass* c) {
    system_register(c);
    auto* a = static_cast<mem::DoubleArena*>(mem::alloc(sizeof(mem::DoubleArena)));
    a->vt = &mem::g_arena_vt;
    mem::double_arena_setup(a, 0x300);
    reinterpret_cast<ClockSystem*>(c)->arena = a;
}

// @gow1 001bcc68  (class 10 in 0x1bbf84)
ObjHdr* clock_system_alloc(const ObjDef* def) {
    auto* s = static_cast<ClockSystem*>(mem::alloc(sizeof(ClockSystem)));
    system_construct_hdr(s, def);
#if GOWC_GAME == 1
    s->vt = &g_clock_vt;   // (0x4d48c0, then 0x4d67b0)
#else
    s->vt = &g_clock_vt2;  // (GOW2 0x517280)
#endif
    return &s->hdr;
}

// @gow1 001bcd08  (class 11 in 0x1bbf84)
ObjHdr* frame_start_system_alloc(const ObjDef* def) {
    auto* s = static_cast<System*>(mem::alloc(sizeof(System)));
    system_construct_hdr(s, def);
#if GOWC_GAME == 1
    s->vt = &g_frame_start_vt;
#else
    s->vt = &g_frame_start_vt2;   // (GOW2 0x517208)
#endif
    g_0052b878 = 1;
    return &s->hdr;
}

// ---- class 21 (GOW2 class 19), the post office: the slots both games share (split from system_class.cpp)

// @gow1 00142038 @gow2 00234e68 @gow2 00234eb8 @gow1 001414a0  (two identical copies)
void system21_dtor(ObjClass* c) { set_root(c); }
// @gow1 00141ffc @gow2 00234e7c
void system21_destroy_self(ObjClass* c) {
    set_root(c);
    mem::free_checked(c);
}
// @gow1 003811e0 @gow2 0041285c
void system21_pause_all(ObjClass* c) { reinterpret_cast<System21*>(c)->paused = 1; }
// @gow1 003811ec @gow2 00412868
void system21_resume_all(ObjClass* c) { reinterpret_cast<System21*>(c)->paused = 0; }

}  // namespace gowc::engine
