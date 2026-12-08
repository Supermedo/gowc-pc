// SuperMedo God of War Collection PC - decompiled GOW2: class 25's (GOW1 30's) fourteen record factories (GOW1:
// src/gow1/engine/c30_factory.cpp). The shared table init (GOW1 init_001d6bd8 = GOW2 0x2cfd94, boot/
// data_static_init.cpp) stores them by their GOW1 C++ names; the gow2 instances of those names are the GOW2 tables
// here. Eleven factories build the shared 0xa4-byte object (engine/c30_objects.h).
#include <cstring>
#include <utility>

#include "engine/engine/c30_objects.h"
#include "gow1/engine/c30_factory.h"
#include "gow1/mem/heap.h"
#include "gow2/particle/emitter2.h"

extern "C" {
// not decompiled yet (GOW2): the other factories' loads and the allocs

}

namespace gowc::engine {

void* trail_alloc2(void*, const ObjDef* def);   // 0x4319f0 (trail2.cpp)
void* trail_list_alloc2();
void* emitter_list_alloc2_bone();   // (src/gow2/particle/emitter_list2.cpp)   // 0x23bebc (trail2.cpp)
void* emitter_list_alloc2_mesh();   // (src/gow2/particle/emitter_list2.cpp)
void* emitter_list_alloc2_curve();   // (src/gow2/particle/emitter_list2.cpp)
void* emitter_list_alloc2_cone();   // (src/gow2/particle/emitter_list2.cpp)
void* emitter_list_alloc2_sphere();   // (src/gow2/particle/emitter_list2.cpp)
void* emitter_list_alloc2_box();   // (src/gow2/particle/emitter_list2.cpp)
void* emitter_list_alloc2_ball();   // (src/gow2/particle/emitter_list2.cpp)
void* emitter_list_alloc2_cylinder();   // (src/gow2/particle/emitter_list2.cpp)
void* emitter_list_alloc2_cone_solid();   // (src/gow2/particle/emitter_list2.cpp)
void* emitter_list_alloc2_torus();   // (src/gow2/particle/emitter_list2.cpp)
void trail_def_init2(u8* o, const u8* src, s32 n, u32 flags);   // 0x23c97c (trail2.cpp)


namespace {
void swap16(u8* p) { std::swap(p[0], p[1]); }
void swap32(u8* p) {
    std::swap(p[0], p[3]);
    std::swap(p[1], p[2]);
}
void swap32s(u8* p, u32 n) {
    for (u32 i = 0; i < n; ++i) swap32(p + i * 4);
}

// the header every record payload starts with: GOW2 swaps the id word too (GOW1 swap_header leaves it)
void swap_header2(u8* p) {
    swap32(p);
    swap32(p + 4);
    swap16(p + 8);
    swap16(p + 0xa);
    swap32(p + 0xc);
    swap32s(p + 0x10, 16);
    swap32(p + 0x50);
}
}  // namespace

// GOW1 c30_fact_load_a4 (0x3a17d4 and copies): the header swapped twice (so it ends as it was), the body
// +0x84..+0xe0 swapped, the 0xa4-byte object built
// @gow2 00432f60 @gow2 00433590 @gow2 00433bc0 @gow2 004341f0 @gow2 00434820 @gow2 00434e50
// @gow2 00435480 @gow2 004311f8 @gow2 00431cd0 @gow2 00432300 @gow2 00432930
ObjHdr* c30_fact_load_a4_2(void*, u8* payload) {
    swap_header2(payload);
    swap_header2(payload);
    swap32s(payload + 0x84, 24);
    auto* o = static_cast<C30ObjA4*>(mem::heap_alloc(mem::heap_current(), sizeof(C30ObjA4), 0x10));
    c30_obj_a4_construct(o, payload);
    return reinterpret_cast<ObjHdr*>(o);
}

// @gow2 0023c874 @gow2 0023c8f8  (GOW1 c30_obj_64_construct 0x14a074) the trail definition (0x8c bytes) from its payload: the
// point count at +0x9c and the flags at +0x70
void trail_def_from_payload2(u8* o, const u8* p) {
    trail_def_init2(o, p, s32(*reinterpret_cast<const be<s32>*>(p + 0x9c)), u32(*reinterpret_cast<const be<u32>*>(p + 0x70)));
}

// @gow2 0043058c  (GOW1 c30_fact_load_64 0x3a0d44) the trail factory's load: the header swapped twice, the body words
// +0x6c, +0x70, +0x74..+0x80 and +0x9c swapped, the 0x8c-byte trail definition built (GOW1: 0x64 bytes, 2 points)
ObjHdr* c30_fact_load_trail2(void*, u8* payload) {
    swap_header2(payload);
    swap_header2(payload);
    swap32(payload + 0x6c);
    swap32(payload + 0x70);
    swap32s(payload + 0x74, 4);
    swap32(payload + 0x9c);
    auto* o = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), 0x8c, 0x10));
    trail_def_from_payload2(o, payload);
    return reinterpret_cast<ObjHdr*>(o);
}

template <class F> void (*slot(F* f))() { return reinterpret_cast<void (*)()>(f); }
using LoadFn = ObjHdr* (*)(void*, u8*);

// GOW1 c30_fact_load_74 (0x3a11d4): a 0x74-byte object (GOW1 C30Obj74): the definition, payload +4 and +0x54, and
// payload +0x58..+0xb4 copied
// @gow2 00430b9c
ObjHdr* c30_fact_load_74_2(void*, u8* payload) {
    swap_header2(payload);
    swap_header2(payload);
    swap32s(payload + 0x54, 24);
    auto* o = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), 0x74, 0x10));
    objdef_init_from(reinterpret_cast<ObjDef*>(o), reinterpret_cast<const ObjDefSrc*>(payload), 0);
    *reinterpret_cast<be<u32>*>(o + 0x10) = *reinterpret_cast<be<u32>*>(payload + 4);
    *reinterpret_cast<be<u32>*>(o + 0x14) = *reinterpret_cast<be<u32>*>(payload + 0x54);
    std::memcpy(o + 0x18, payload + 0x58, 0x5c);
    return reinterpret_cast<ObjHdr*>(o);
}

// GOW1 c30_fact_load_34 (0x3a0f78): the 0x34-byte object (engine/c30_objects.h)
// @gow2 004308dc
ObjHdr* c30_fact_load_34_2(void*, u8* payload) {
    swap_header2(payload);
    swap_header2(payload);
    swap32(payload + 0x54);
    auto* o = static_cast<C30Obj34*>(mem::heap_alloc(mem::heap_current(), sizeof(C30Obj34), 0x10));
    c30_obj_34_construct(o, payload);
    return reinterpret_cast<ObjHdr*>(o);
}

// ---- the emitter factories' slot 4: a GOW2 emitter (gow2/particle/emitter2.cpp, 0xc8 bytes; GOW1's are 0xd0 or
// 0x120) with its type's vtable. Some types are a class derived from 0x517be0, whose vtable their constructor
// stores first.
namespace {
using particle::Emitter;
using particle::EmitterVt;

void* alloc_emitter(const ObjDef* def, u32 size, const EmitterVt* vt, const EmitterVt* mid = nullptr) {
    auto* o = static_cast<Emitter*>(mem::heap_alloc(mem::heap_current(), size, 0x10));
    particle::emitter_init2(o, def);
    if (mid) o->vt = mid;
    o->vt = vt;
    return o;
}
}  // namespace

// @gow2 0042f6d4  (GOW1 0x3a1e8c: 0x120 bytes)
void* c30_fact_alloc2_7b50(void*, const ObjDef* def) { return alloc_emitter(def, 0xc8, &particle::g_emitter_vt2_7b50); }
// @gow2 00431a54  (GOW1 0x3a1e8c)
void* c30_fact_alloc2_7b88(void*, const ObjDef* def) { return alloc_emitter(def, 0xc8, &particle::g_emitter_vt2_7b88); }
// @gow2 00431b4c  (GOW1 0x3a1e8c) 0x118 bytes; the init only fills the first 0xc8
void* c30_fact_alloc2_7b18(void*, const ObjDef* def) { return alloc_emitter(def, 0x118, &particle::g_emitter_vt2_7b18); }
// @gow2 00435ab0  (GOW1 0x3a01c0)
void* c30_fact_alloc2_7ae0(void*, const ObjDef* def) { return alloc_emitter(def, 0xc8, &particle::g_emitter_vt2_7ae0); }
// @gow2 0043188c  (GOW1 0x3a01c0)
void* c30_fact_alloc2_7d40(void*, const ObjDef* def) { return alloc_emitter(def, 0xc8, &particle::g_emitter_vt2_7d40); }
// @gow2 0042f74c  (GOW1 0x3a1ff4)
void* c30_fact_alloc2_7c50(void*, const ObjDef* def) {
    return alloc_emitter(def, 0xc8, &particle::g_emitter_vt2_7c50, &particle::g_emitter_vt2_7be0);
}
// @gow2 00435b30  (GOW1 0x3a1ff4)
void* c30_fact_alloc2_7bc0(void*, const ObjDef* def) {
    return alloc_emitter(def, 0xc8, &particle::g_emitter_vt2_7bc0, &particle::g_emitter_vt2_7be0);
}
// @gow2 00431c50  (GOW1 0x3a1ff4)
void* c30_fact_alloc2_7c18(void*, const ObjDef* def) {
    return alloc_emitter(def, 0xc8, &particle::g_emitter_vt2_7c18, &particle::g_emitter_vt2_7be0);
}
// @gow2 0043190c  (GOW1 0x3a1ff4)
void* c30_fact_alloc2_7c88(void*, const ObjDef* def) {
    return alloc_emitter(def, 0xc8, &particle::g_emitter_vt2_7c88, &particle::g_emitter_vt2_7be0);
}
// @gow2 00431acc  (GOW1 0x3a1ff4)
void* c30_fact_alloc2_7cc0(void*, const ObjDef* def) {
    return alloc_emitter(def, 0xc8, &particle::g_emitter_vt2_7cc0, &particle::g_emitter_vt2_7be0);
}
// @gow2 0043198c  (GOW1 0x1de440 shape) the plain emitter: the base vtable the init stores
void* c30_fact_alloc2_7890(void*, const ObjDef* def) {
    auto* o = static_cast<Emitter*>(mem::heap_alloc(mem::heap_current(), 0xc8, 0x10));
    particle::emitter_init2(o, def);
    return o;
}

// ---- factory 0x517cf8's object (0x80 bytes, vtable 0x515628; GOW1 C30Obj88 0x88 without the type-list word and
// the def +0x10 copy): flags (def +0x14) and the 0x5c-byte data block (def +0x18), which the first reset hands a
// private copy of to the bound animation channel (value type 0x17)
namespace {
struct C30Obj80 {
    bep<const C30ObjVt> vt;   // 0x00
    be<u32> _04;
    Node node;                // 0x08
    be<u32> flags;            // 0x78 def +0x14; bit 31: data is a private copy
    bep<u8> data;             // 0x7c def +0x18
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(C30Obj80, flags, 0x78);
#pragma clang diagnostic pop
GOWC_SIZE(C30Obj80, 0x80);
}  // namespace

extern const C30ObjVt g_c30_obj80_vt2;

// @gow2 002358b4 @gow2 00235940  (GOW1 c30_obj88_dtor 0x1d6410)
void c30_obj80_dtor2(u8* p) {
    auto* o = reinterpret_cast<C30Obj80*>(p);
    o->vt = &g_c30_obj80_vt2;
    if (s32(u32(o->flags)) < 0) mem::free_checked(o->data.get());
    o->vt = &g_c30_obj_base_vt;
    obj_detach(reinterpret_cast<Obj*>(&o->node));
}

// @gow2 002359cc  (GOW1 0x1d6528)
void c30_obj80_destroy2(u8* p) {
    c30_obj80_dtor2(p);
    mem::free(p);
}

// @gow2 002354dc  (GOW1 c30_obj88_reset 0x1d6038)
// @lib gow2 0036ade0 memcpy
void c30_obj80_reset2(u8* p) {
    auto* o = reinterpret_cast<C30Obj80*>(p);
    if (s32(u32(o->flags)) < 0) return;
    u8* ch = node_find_channel(&o->node);
    if (!ch) return;
    auto* copy = static_cast<u8*>(mem::alloc(0x5c));
    std::memcpy(copy, o->data.get(), 0x5c);
    o->data = copy;
    **reinterpret_cast<bep<bep<u8>>*>(ch + 0x60) = copy;
    **reinterpret_cast<bep<be<u32>>*>(ch + 0x64) = 0x17;
    o->flags = u32(o->flags) | 0x80000000u;
}

const C30ObjVt g_c30_obj80_vt2 = {   // @gow2 00515628 (GOW1 g_c30_obj88_vt 0x4d7190)
    c30_obj80_dtor2, c30_obj80_destroy2, c30_obj_nop, c30_obj_nop, c30_obj80_reset2,
};

// @gow2 00431bc4  (GOW1 c30_fact_alloc_75e8 0x3a5d20)
void* c30_fact_alloc2_80(void*, const ObjDef* def) {
    auto* o = static_cast<C30Obj80*>(mem::heap_alloc(mem::heap_current(), sizeof(C30Obj80), 0x10));
    node_init(&o->node, def);
    o->vt = &g_c30_obj_base_vt;
    const auto* d = reinterpret_cast<const u8*>(def);
    o->vt = &g_c30_obj80_vt2;
    o->data = const_cast<u8*>(d + 0x18);
    o->flags = *reinterpret_cast<const be<u32>*>(d + 0x14);
    return o;
}

// ---- factory 0x517d10's object (0x88 bytes, vtable 0x5181b0; GOW1 C30Obj90 0x90 without the type-list word and
// the def +0x10 copy) over the 0x34-byte definition
namespace {
struct C30Obj88b {
    bep<const C30ObjVt> vt;   // 0x00
    be<u32> _04;
    Node node;                // 0x08
    bep<const u8> def;        // 0x78
    be<u32> flags;            // 0x7c def +0x2c
    be<u32> extra;            // 0x80 def +0x30 (curve or path)
    u8 _84[4];
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(C30Obj88b, def, 0x78);
GOWC_OFFSET(C30Obj88b, extra, 0x80);
#pragma clang diagnostic pop
GOWC_SIZE(C30Obj88b, 0x88);
}  // namespace

const C30ObjVt g_c30_obj88b_vt2 = {   // GOW2 0x5181b0 (GOW1 g_c30_obj90_vt 0x4d7bd8)
    c30_obj90_dtor, c30_obj90_destroy, c30_obj_nop, c30_obj_nop, c30_obj_nop,
};

// @gow2 002e7c28 @gow2 002e79b8  (GOW1 c30_obj90_construct 0x1e8f60)
void c30_obj88b_construct2(C30Obj88b* o, const ObjDef* def) {
    node_init(&o->node, def);
    o->vt = &g_c30_obj_base_vt;
    const auto* d = reinterpret_cast<const u8*>(def);
    o->vt = &g_c30_obj88b_vt2;
    o->flags = *reinterpret_cast<const be<u32>*>(d + 0x2c);
    o->def = d;
    o->extra = *reinterpret_cast<const be<u32>*>(d + 0x30);
}

// @gow2 00431828  (GOW1 c30_fact_alloc_7600 0x3a015c)
void* c30_fact_alloc2_88(void*, const ObjDef* def) {
    auto* o = static_cast<C30Obj88b*>(mem::heap_alloc(mem::heap_current(), sizeof(C30Obj88b), 0x10));
    c30_obj88b_construct2(o, def);
    return o;
}

const C30FactVt g_c30_fact_vt_7388 = {c30_fact_load_a4_2, slot(c30_fact_alloc2_7890), slot(c30_list_alloc_7ca8)};   // GOW2 0x517a98 (GOW1 0x4d7388)
const C30FactVt g_c30_fact_vt_73b8 = {c30_fact_load_a4_2, slot(c30_fact_alloc2_7ae0), slot(emitter_list_alloc2_mesh)};   // GOW2 0x517ac8 (GOW1 0x4d73b8)
const C30FactVt g_c30_fact_vt_73f0 = {c30_fact_load_a4_2, slot(c30_fact_alloc2_7b18), slot(emitter_list_alloc2_curve)};   // GOW2 0x517b00 (GOW1 0x4d73f0)
const C30FactVt g_c30_fact_vt_7428 = {c30_fact_load_a4_2, slot(c30_fact_alloc2_7b50), slot(emitter_list_alloc2_cone)};   // GOW2 0x517b38 (GOW1 0x4d7428)
const C30FactVt g_c30_fact_vt_7460 = {c30_fact_load_a4_2, slot(c30_fact_alloc2_7b88), slot(emitter_list_alloc2_sphere)};   // GOW2 0x517b70 (GOW1 0x4d7460)
const C30FactVt g_c30_fact_vt_7498 = {c30_fact_load_a4_2, slot(c30_fact_alloc2_7bc0), slot(emitter_list_alloc2_box)};   // GOW2 0x517ba8 (GOW1 0x4d7498)
const C30FactVt g_c30_fact_vt_74f0 = {c30_fact_load_a4_2, slot(c30_fact_alloc2_7c18), slot(emitter_list_alloc2_ball)};   // GOW2 0x517c00 (GOW1 0x4d74f0)
const C30FactVt g_c30_fact_vt_7528 = {c30_fact_load_a4_2, slot(c30_fact_alloc2_7c50), slot(emitter_list_alloc2_cylinder)};   // GOW2 0x517c38 (GOW1 0x4d7528)
const C30FactVt g_c30_fact_vt_7560 = {c30_fact_load_a4_2, slot(c30_fact_alloc2_7c88), slot(emitter_list_alloc2_cone_solid)};   // GOW2 0x517c70 (GOW1 0x4d7560)
const C30FactVt g_c30_fact_vt_7598 = {c30_fact_load_a4_2, slot(c30_fact_alloc2_7cc0), slot(emitter_list_alloc2_torus)};   // GOW2 0x517ca8 (GOW1 0x4d7598)
const C30FactVt g_c30_fact_vt_75d0 = {c30_fact_load_trail2, slot(trail_alloc2), slot(trail_list_alloc2)};   // GOW2 0x517ce0 (GOW1 0x4d75d0)
const C30FactVt g_c30_fact_vt_75e8 = {c30_fact_load_74_2, slot(c30_fact_alloc2_80), slot(c30_list_alloc_7650)};   // GOW2 0x517cf8 (GOW1 0x4d75e8)
const C30FactVt g_c30_fact_vt_7600 = {c30_fact_load_34_2, slot(c30_fact_alloc2_88), slot(c30_list_alloc_7650)};   // GOW2 0x517d10 (GOW1 0x4d7600)
const C30FactVt g_c30_fact_vt_7618 = {c30_fact_load_a4_2, slot(c30_fact_alloc2_7d40), slot(emitter_list_alloc2_bone)};   // GOW2 0x517d28 (GOW1 0x4d7618)

}  // namespace gowc::engine
