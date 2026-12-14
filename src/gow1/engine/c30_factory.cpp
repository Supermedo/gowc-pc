// SuperMedo God of War Collection PC - decompiled GOW1: class 30's 14 factory objects (g_006d16c8).
// Each object is a vtable pointer. Slot 0 (0x1d7f1c) builds a payload; slot 1 (0x1d7230) allocates one.
// boot/data_static_init.cpp stores them (c30_factory.h) into g_006d16c8 +0x3c..+0x70.
// Eleven factories share the 0xa4-byte object (swap the header twice, swap +0x84..+0xe0, construct).
#include <cmath>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <utility>

#include "sdk/cxxrt.h"
#include "gow1//engine/c30_factory.h"
#include "engine/engine/c30_objects.h"
#include "gow1/engine/camera.h"
#include "gow1/engine/object.h"
#include "gow1/engine/trail.h"
#include "gow1/render/record_table.h"
#include "gow1/mem/heap.h"
#include "gow1/particle/emitter.h"

extern "C" {
extern gowc::u8 g_006d16c8[];
extern gowc::be<gowc::f32> g_0052b21c;   // a trail definition's default +0x14 (0.32)
// the one slot of each class-30 type list's vtable (not decompiled yet)
}

namespace gowc::engine {

namespace {

void swap16(u8* p) { std::swap(p[0], p[1]); }
void swap32(u8* p) {
    std::swap(p[0], p[3]);
    std::swap(p[1], p[2]);
}
void swap32s(u8* p, u32 n) {
    for (u32 i = 0; i < n; ++i) swap32(p + i * 4);
}

// the ObjDefSrc header every class-30 payload starts with (also swapped by 0x1d7f1c)
void swap_header(u8* p) {
    swap32(p + 4);
    swap16(p + 8);
    swap16(p + 0xa);
    swap32(p + 0xc);
    swap32s(p + 0x10, 16);
    swap32(p + 0x50);
}

}  // namespace

// struct C30ObjA4 and c30_obj_a4_construct (0x1edc34) moved to src/engine/engine/c30_objects.h/.cpp

// @gow1 003a17d4 @gow1 003a2258 @gow1 003a282c @gow1 003a2e00 @gow1 003a33d4
// @gow1 003a39a8 @gow1 003a3f7c @gow1 003a4550 @gow1 003a4b24 @gow1 003a50f8 @gow1 003a56cc
ObjHdr* c30_fact_load_a4(void*, u8* payload) {
    swap_header(payload);
    swap_header(payload);
    swap32s(payload + 0x84, 24);
    auto* o = static_cast<C30ObjA4*>(mem::heap_alloc(mem::heap_current(), sizeof(C30ObjA4), 0x10));
    c30_obj_a4_construct(o, payload);
    return reinterpret_cast<ObjHdr*>(o);
}

struct C30Obj74 {
    ObjDef def;          // 0x00
    be<u32> src_04;      // 0x10 payload +4
    be<u32> src_54;      // 0x14 payload +0x54
    u8 body[0x5c];       // 0x18 payload +0x58
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(C30Obj74, src_04, 0x10);
GOWC_OFFSET(C30Obj74, src_54, 0x14);
GOWC_OFFSET(C30Obj74, body, 0x18);
#pragma clang diagnostic pop
GOWC_SIZE(C30Obj74, 0x74);

// @lib gow1 0031c028 memcpy
void c30_obj_74_construct(C30Obj74* o, u8* p) {
    objdef_init_from(&o->def, reinterpret_cast<const ObjDefSrc*>(p), 0);
    o->src_04 = *reinterpret_cast<be<u32>*>(p + 4);
    o->src_54 = *reinterpret_cast<be<u32>*>(p + 0x54);
    std::memcpy(o->body, p + 0x58, 0x5c);
}

// @gow1 003a11d4
ObjHdr* c30_fact_load_74(void*, u8* payload) {
    swap_header(payload);
    swap_header(payload);
    swap32s(payload + 0x54, 24);
    auto* o = static_cast<C30Obj74*>(mem::heap_alloc(mem::heap_current(), sizeof(C30Obj74), 0x10));
    c30_obj_74_construct(o, payload);
    return reinterpret_cast<ObjHdr*>(o);
}

// struct C30Obj34 and c30_obj_34_construct (0x1e8e60) moved to src/engine/engine/c30_objects.h/.cpp

// @gow1 003a0f78
ObjHdr* c30_fact_load_34(void*, u8* payload) {
    swap_header(payload);
    swap_header(payload);
    swap32(payload + 0x54);
    auto* o = static_cast<C30Obj34*>(mem::heap_alloc(mem::heap_current(), sizeof(C30Obj34), 0x10));
    c30_obj_34_construct(o, payload);
    return reinterpret_cast<ObjHdr*>(o);
}

// @gow1 001499f8  a trail definition's body: +0x14 (the source's +0x6c, then the default 0x52b21c), n points
// (+0x18, array +0x20) and an identity matrix (+0x24); with a curve named at the source's +0x54 the points are
// sampled from it evenly over its whole parameter range (each segment's rational cubic, divided by w, x16)
void trail_def_build(u8* o, const u8* src, s32 n) {
    *reinterpret_cast<be<f32>*>(o + 0x14) = *reinterpret_cast<const be<f32>*>(src + 0x6c);
    const auto* name = reinterpret_cast<const char*>(src + 0x54);
    CameraCurve* curve = name[0] ? camera_curve_find(name) : nullptr;
    *reinterpret_cast<be<f32>*>(o + 0x14) = f32(g_0052b21c);
    *reinterpret_cast<be<s32>*>(o + 0x18) = n;
    void* pts = mem::alloc(u32(n) * 16);
    *reinterpret_cast<be<u32>*>(o + 0x20) = addr_of(pts);
    auto* m = reinterpret_cast<be<f32>*>(o + 0x24);
    for (int k = 0; k < 16; ++k) m[k] = (k % 5 == 0) ? 1.0f : 0.0f;
    *reinterpret_cast<be<u32>*>(o + 0x1c) = 0u;
    if (!curve) return;
    for (s32 i = 0; i < s32(*reinterpret_cast<be<s32>*>(o + 0x18)); ++i) {
        const u32 count = curve->count;
        const be<f32>* knots = curve->knots.get();
        const f32 t = (f32(i) * f32(knots[count - 1])) / f32(s32(*reinterpret_cast<be<s32>*>(o + 0x18)) - 1);
        const f32 t2 = t * t, t3 = t * t2;
        u32 seg = 0;
        if (s32(count) > 1) {
            seg = count - 1;
            for (u32 j = 0; j + 1 < count; ++j) {
                if (f32(knots[j]) >= t) {
                    seg = j;
                    break;
                }
            }
        }
        const be<f32>* a = curve->segments.get()[seg].m;
        f32 v[4];
        for (int c = 0; c < 4; ++c)
            v[c] = std::fmaf(t, f32(a[8 + c]), std::fmaf(t3, f32(a[c]), t2 * f32(a[4 + c]))) + f32(a[12 + c]);
        const f32 inv = 1.0f / v[3];
        auto* out = reinterpret_cast<be<f32>*>(static_cast<u8*>(pts) + u32(i) * 16);
        out[3] = (v[3] * inv) * 16.0f;
        out[1] = (v[1] * inv) * 16.0f;
        out[2] = (v[2] * inv) * 16.0f;
        out[0] = (v[0] * inv) * 16.0f;
    }
}

// @gow1 00149f74 @gow1 00149ff4  a trail definition from its source with n points (the blades' chains)
void trail_def_init(u8* o, const u8* src, s32 n) {
    objdef_init_from(reinterpret_cast<ObjDef*>(o), reinterpret_cast<const ObjDefSrc*>(src), 0);
    *reinterpret_cast<be<u32>*>(o + 0x10) = *reinterpret_cast<const be<u32>*>(src + 4);
    trail_def_build(o, src, n);
}

// @gow1 0014a074 @gow1 00149cd0
void c30_obj_64_construct(u8* o, u8* p) {
    objdef_init_from(reinterpret_cast<ObjDef*>(o), reinterpret_cast<const ObjDefSrc*>(p), 0);
    *reinterpret_cast<be<u32>*>(o + 0x10) = *reinterpret_cast<be<u32>*>(p + 4);
    trail_def_build(o, p, 2);
}

// @gow1 003a0d44
ObjHdr* c30_fact_load_64(void*, u8* payload) {
    swap_header(payload);
    swap_header(payload);
    auto* o = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), 0x64, 0x10));
    c30_obj_64_construct(o, payload);
    return reinterpret_cast<ObjHdr*>(o);
}

// ---- the class-30 C++ objects: a vtable at +0, the Node (ObjHdr) at +8, the owner's type list at +0x78

using C30ObjD0Vt = C30ObjVt;

// c30_obj_nop 0x381ec8.., c30_obj_base_dtor 0x381f24, c30_obj_base_destroy 0x381ed4 and g_c30_obj_base_vt 0x4d4a20 moved to
// src/engine/engine/c30_objects.cpp (GOW2 shares them)

extern const C30ObjVt g_c30_d0_base_vt;

// @gow1 001ed784 @gow1 001edf58  a 0xd0-byte class-30 object: Node at +8, two zero vec4s, type, scale 1
void c30_obj_d0_init(u8* o, const ObjDef* def) {
    node_init(reinterpret_cast<Node*>(o + 8), def);
    *reinterpret_cast<bep<const C30ObjVt>*>(o) = &g_c30_obj_base_vt;
    *reinterpret_cast<be<u32>*>(o + 0x78) = 0;
    *reinterpret_cast<bep<const C30ObjVt>*>(o) = &g_c30_d0_base_vt;
    *reinterpret_cast<be<u32>*>(o + 0x7c) = *reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(def) + 0x10);
    for (int i = 0; i < 8; ++i) *reinterpret_cast<be<f32>*>(o + 0x80 + i * 4) = 0.0f;
    *reinterpret_cast<bep<const u8>*>(o + 0xa0) = reinterpret_cast<const u8*>(def) + 0x44;
    *reinterpret_cast<be<u32>*>(o + 0xa4) = 0;
    *reinterpret_cast<be<u32>*>(o + 0xa8) = 0;
    *reinterpret_cast<be<u32>*>(o + 0xac) = 0;
    *reinterpret_cast<be<u32>*>(o + 0xb0) = obj_type(u32(def->id));
    *reinterpret_cast<be<f32>*>(o + 0xb4) = 1.0f;
    *reinterpret_cast<be<f32>*>(o + 0xb8) = 0.0f;
    *reinterpret_cast<be<u32>*>(o + 0xc8) = 0;
    *reinterpret_cast<be<u32>*>(o + 0xbc) = 0;
    *reinterpret_cast<be<u32>*>(o + 0xc4) = 0;
    const f32 a = *reinterpret_cast<const be<f32>*>(reinterpret_cast<const u8*>(def) + 0x9c);
    const f32 b = *reinterpret_cast<const be<f32>*>(reinterpret_cast<const u8*>(def) + 0xa0);
    if (a >= 0.0f && b >= 0.0f) *reinterpret_cast<be<u32>*>(o + 0xbc) = 4;
}

// @gow1 001edd8c  slot 8: bind a matching class-19 shape, then a type-13 sibling, by name
void c30_d0_on_activate(u8* o) {
    auto* owner = (*reinterpret_cast<bep<Instance>*>(o + 0x20)).get();
    auto* def = (*reinterpret_cast<bep<u8>*>(o + 0x24)).get();
    if (*reinterpret_cast<be<u32>*>(o + 0xa8) == 0 && def[0x14] && owner) {
        for (void* link = owner->children[child_slot(19)].get(); link;
             link = *static_cast<bep<void>*>(link)) {
            Obj* c = obj_from_link(link);
            void* inner = c;   // type 0: the part itself; else the part it holds (+0x20)
            if (obj_type(u32(c->id)) != 0) {
                inner = (*reinterpret_cast<bep<void>*>(reinterpret_cast<u8*>(c) + 0x20)).get();
                if (!inner) continue;
            }
            auto* idef = (*reinterpret_cast<bep<u8>*>(static_cast<u8*>(inner) + 0x1c)).get();
            if (std::strncmp(reinterpret_cast<char*>(def + 0x14), reinterpret_cast<char*>(idef + 0x28),
                             0x18) == 0) {
                particle::emitter_bind(reinterpret_cast<particle::Emitter*>(o), static_cast<C13Part*>(inner));
                break;
            }
        }
    }
    if (*reinterpret_cast<be<u32>*>(o + 0xac) == 0 && def[0x2c] && owner) {
        for (void* link = owner->children[child_slot(30)].get(); link;
             link = *static_cast<bep<void>*>(link)) {
            Obj* c = obj_from_link(link);
            if (obj_type(u32(c->id)) != 13) continue;
            auto* other = reinterpret_cast<u8*>(c) - 8;
            auto* ndef = (*reinterpret_cast<bep<u8>*>(other + 0x80)).get();
            if (std::strcmp(reinterpret_cast<char*>(def + 0x2c), reinterpret_cast<char*>(ndef + 0x14)) ==
                0) {
                *reinterpret_cast<bep<u8>*>(o + 0xac) = other;
                break;
            }
        }
    }
    if (void* p = (*reinterpret_cast<bep<void>*>(o + 0xa4)).get()) particle::motion_reset(static_cast<particle::EmitterMotion*>(p));
}

// Slot 4 (reset): the first time, give the bound animation channel a private copy of the 0x58-byte
// block (def +0x44) and point the channel's value at it (type 0x16); later resets copy the def back.
// @gow1 001ed4e8
// @lib gow1 0031c028 memcpy
void c30_d0_reset(u8* o) {
    auto& flags = *reinterpret_cast<be<u32>*>(o + 0xbc);
    auto& block = *reinterpret_cast<bep<u8>*>(o + 0xa0);
    if (u32(flags) & 1) {
        u8* def = *reinterpret_cast<bep<u8>*>(o + 0x24);
        std::memcpy(block.get(), def + 0x44, 0x58);
        return;
    }
    u8* ch = node_find_channel(reinterpret_cast<Node*>(o + 8));
    if (!ch) return;
    auto* copy = static_cast<u8*>(mem::alloc(0x58));
    std::memcpy(copy, block.get(), 0x58);
    block = copy;
    **reinterpret_cast<bep<bep<u8>>*>(ch + 0x60) = copy;
    **reinterpret_cast<bep<be<u32>>*>(ch + 0x64) = 0x16;
    flags = u32(flags) | 1;
}

// The d0 objects' destructor. Every derived type's destructor (vtables 0x4d73d0..0x4d7630, some through
// 0x4d74d0) only stores its own vtable first, so they all share this code.
// @gow1 001edd00 @gow1 001ee814
// @gow1 0039f7b4 @gow1 0039f658 @gow1 0039f5e4 @gow1 0039f828 @gow1 003a0b1c @gow1 003a0c78
// @gow1 003a0d08 @gow1 003a0be8 @gow1 003a0bac @gow1 0039f6cc @gow1 0039f740
void c30_d0_dtor(u8* o) {
    if (u32(*reinterpret_cast<be<u32>*>(o + 0xbc)) & 1)   // the private copy made by reset
        mem::free_checked((*reinterpret_cast<bep<void>*>(o + 0xa0)).get());
    if (void* p = (*reinterpret_cast<bep<void>*>(o + 0xa4)).get()) mem::free(p);
    c30_obj_base_dtor(o);
}

// @gow1 001ee8a0
// @gow1 0039f770 @gow1 0039f614 @gow1 0039f5a0 @gow1 0039f7e4 @gow1 003a0ac8 @gow1 003a0b58
// @gow1 003a0cb4 @gow1 0039f858 @gow1 003a0c24 @gow1 0039f688 @gow1 0039f6fc
// (GOW2 0x42ee00.. and the destructors 0x42ee44..: emitter_destroy2 / emitter_dtor2, src/gow2/particle/emitter2.cpp)
void c30_d0_destroy(u8* o) {
    c30_d0_dtor(o);
    mem::free(o);
}

#define C30_D0_VT {c30_d0_dtor, c30_d0_destroy, c30_d0_on_activate, c30_obj_nop, c30_d0_reset}
const C30ObjVt g_c30_d0_base_vt = C30_D0_VT;          // @gow1 004d7c88
static const C30ObjVt g_c30_d0_vt = C30_D0_VT;        // @gow1 004d7440
static const C30ObjVt g_c30_d0_vt_73d0 = C30_D0_VT;   // @gow1 004d73d0
static const C30ObjVt g_c30_d0_vt_7408 = C30_D0_VT;   // @gow1 004d7408
static const C30ObjVt g_c30_d0_vt_7478 = C30_D0_VT;   // @gow1 004d7478
static const C30ObjVt g_c30_d0_vt_74b0 = C30_D0_VT;   // @gow1 004d74b0 @gow2-twin 00517c50
static const C30ObjVt g_c30_d0_vt_7508 = C30_D0_VT;   // @gow1 004d7508
static const C30ObjVt g_c30_d0_vt_7540 = C30_D0_VT;   // @gow1 004d7540
static const C30ObjVt g_c30_d0_vt_7578 = C30_D0_VT;   // @gow1 004d7578
static const C30ObjVt g_c30_d0_vt_75b0 = C30_D0_VT;   // @gow1 004d75b0
static const C30ObjVt g_c30_d0_vt_7630 = C30_D0_VT;   // @gow1 004d7630
#undef C30_D0_VT

void* c30_alloc_d0(const ObjDef* def, const C30ObjD0Vt* vt, u32 size) {
    auto* o = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), size, 0x10));
    c30_obj_d0_init(o, def);
    *reinterpret_cast<bep<const C30ObjD0Vt>*>(o) = vt;
    return o;
}

// @gow1 003a1e0c
void* c30_fact_alloc_73d0(void*, const ObjDef* def) { return c30_alloc_d0(def, &g_c30_d0_vt_73d0, 0xd0); } 
// @gow1 003a1e8c
void* c30_fact_alloc_7408(void*, const ObjDef* def) { return c30_alloc_d0(def, &g_c30_d0_vt_7408, 0x120); }
// @gow1 003a1f04
void* c30_fact_alloc_7440(void*, const ObjDef* def) { return c30_alloc_d0(def, &g_c30_d0_vt, 0xd0); }       
// @gow1 003a1f7c
void* c30_fact_alloc_7478(void*, const ObjDef* def) { return c30_alloc_d0(def, &g_c30_d0_vt_7478, 0xd0); }  
// @gow1 003a2158
void* c30_fact_alloc_74b0(void*, const ObjDef* def) { return c30_alloc_d0(def, &g_c30_d0_vt_74b0, 0xd0); }  
// @gow1 003a2074
void* c30_fact_alloc_7508(void*, const ObjDef* def) { return c30_alloc_d0(def, &g_c30_d0_vt_7508, 0xd0); }  
// @gow1 003a5ca0
void* c30_fact_alloc_7540(void*, const ObjDef* def) { return c30_alloc_d0(def, &g_c30_d0_vt_7540, 0xd0); }  
// @gow1 003a1ff4
void* c30_fact_alloc_7578(void*, const ObjDef* def) { return c30_alloc_d0(def, &g_c30_d0_vt_7578, 0xd0); }  
// @gow1 003a21d8
void* c30_fact_alloc_75b0(void*, const ObjDef* def) { return c30_alloc_d0(def, &g_c30_d0_vt_75b0, 0xd0); }  
// @gow1 003a01c0
void* c30_fact_alloc_7630(void*, const ObjDef* def) { return c30_alloc_d0(def, &g_c30_d0_vt_7630, 0xd0); }  

// struct C30TypeList, C30ListVt and g_c30_list_base_vt 0x4d4a10 moved to src/engine/engine/c30_objects.h/.cpp
static const C30ListVt g_c30_list_vt = {reinterpret_cast<void (*)()>(particle::emitter_list_update)};        // @gow1 004d7c78
// c30_list_update 0x39e824, g_c30_list_vt_7650 0x4d7650 and g_c30_list_vt_7ca8 0x4d7ca8 moved to src/engine/engine/c30_objects.cpp
//
// @gow1 00382714 (GOW2 0x41a1ec: trail_list_update2)  the trails' list frame: killed ones deactivated, live ones (not paused) run their frame
static void trail_list_update(C30TypeList* l, ObjClass* c) {
    for (ObjLink* link = l->head.get(); link;) {
        auto* hdr = reinterpret_cast<ObjHdr*>(reinterpret_cast<u8*>(link) - 8);
        link = link->next.get();
        const u16 state = hdr->state;
        if (state & kObjStatePaused) continue;
        if (state & (kObjStateKill | kObjStateDestroy)) {
            c->vt->deactivate(c, hdr);
            continue;
        }
        trail_frame(hdr ? reinterpret_cast<Trail*>(reinterpret_cast<u8*>(hdr) - 8) : nullptr);
    }
}
static const C30ListVt g_c30_list_vt_4a00 = {reinterpret_cast<void (*)()>(trail_list_update)};   // @gow1 004d4a00
static const C30ListVt g_c30_list_vt_77b8 = {reinterpret_cast<void (*)()>(gowc::particle::emitter_bone_list_update)};   // @gow1 004d77b8
static const C30ListVt g_c30_list_vt_7bf8 = {reinterpret_cast<void (*)()>(particle::emitter_mesh_list_update)};   // @gow1 004d7bf8
static const C30ListVt g_c30_list_vt_7c08 = {reinterpret_cast<void (*)()>(particle::emitter_curve_list_update)};   // @gow1 004d7c08

static const C30ListVt g_c30_list_vt_7c18 = {reinterpret_cast<void (*)()>(particle::emitter_list_update_6f80)};   // @gow1 004d7c18
static const C30ListVt g_c30_list_vt_7c28 = {reinterpret_cast<void (*)()>(particle::emitter_list_update_bb44)};   // @gow1 004d7c28
static const C30ListVt g_c30_list_vt_7c38 = {reinterpret_cast<void (*)()>(particle::emitter_list_update_b1cc)};   // @gow1 004d7c38
static const C30ListVt g_c30_list_vt_7c48 = {reinterpret_cast<void (*)()>(particle::emitter_list_update_a854)};   // @gow1 004d7c48
static const C30ListVt g_c30_list_vt_7c58 = {reinterpret_cast<void (*)()>(particle::emitter_list_update_9edc)};   // @gow1 004d7c58
static const C30ListVt g_c30_list_vt_7c68 = {reinterpret_cast<void (*)()>(particle::emitter_sphere_list_update)};   // @gow1 004d7c68

// c30_list_alloc moved to src/engine/engine/c30_objects.cpp

// The factories' slot 8: their type's list. Every one is the same code with its own vtable (most factory
// slots are a small wrapper calling it).
// @gow1 001e8fec @gow1 0039e62c
void* c30_list_alloc_7440() { return c30_list_alloc(&g_c30_list_vt); }
// c30_list_alloc_7650 0x1d6e1c and c30_list_alloc_7ca8 0x1ed1c0 moved to src/engine/engine/c30_objects.cpp
// @gow1 001497ac @gow1 0039e744  (GOW2: trail_list_alloc2 0x23bebc in src/gow2/engine/trail2.cpp)
void* c30_list_alloc_4a00() { return c30_list_alloc(&g_c30_list_vt_4a00); }
// @gow1 001d8078 @gow1 0039e76c
void* c30_list_alloc_77b8() { return c30_list_alloc(&g_c30_list_vt_77b8); }
// @gow1 001e9048 @gow1 0039e5dc
void* c30_list_alloc_7bf8() { return c30_list_alloc(&g_c30_list_vt_7bf8); }
// @gow1 001e90a4 @gow1 0039e604
void* c30_list_alloc_7c08() { return c30_list_alloc(&g_c30_list_vt_7c08); }
// @gow1 001e9100 @gow1 0039e71c
void* c30_list_alloc_7c18() { return c30_list_alloc(&g_c30_list_vt_7c18); }
// @gow1 001e915c @gow1 0039e6f4
void* c30_list_alloc_7c28() { return c30_list_alloc(&g_c30_list_vt_7c28); }
// @gow1 001e91b8 @gow1 0039e6cc
void* c30_list_alloc_7c38() { return c30_list_alloc(&g_c30_list_vt_7c38); }
// @gow1 001e9214 @gow1 0039e6a4
void* c30_list_alloc_7c48() { return c30_list_alloc(&g_c30_list_vt_7c48); }
// @gow1 001e9270 @gow1 0039e67c
void* c30_list_alloc_7c58() { return c30_list_alloc(&g_c30_list_vt_7c58); }
// @gow1 001e92cc @gow1 0039e654
void* c30_list_alloc_7c68() { return c30_list_alloc(&g_c30_list_vt_7c68); }

// @gow1 003a1da8  factory 0x4d7388: the plain d0 object
void* c30_fact_alloc_7388(void*, const ObjDef* def) {
    auto* o = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), 0xd0, 0x10));
    c30_obj_d0_init(o, def);
    return o;
}

// ---- factory 0x4d75e8's object (0x88 bytes, vtable 0x4d7190) over the 0x74-byte definition
struct C30Obj88 {
    bep<const C30ObjVt> vt;   // 0x00
    be<u32> _04;
    Node node;                // 0x08
    be<u32> list;             // 0x78
    be<u32> src_04;           // 0x7c def +0x10
    be<u32> flags;            // 0x80 def +0x14; bit 31: data is a private copy
    bep<u8> data;             // 0x84 def +0x18 (0x5c bytes)
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(C30Obj88, node, 0x08);
GOWC_OFFSET(C30Obj88, list, 0x78);
GOWC_OFFSET(C30Obj88, data, 0x84);
#pragma clang diagnostic pop
GOWC_SIZE(C30Obj88, 0x88);

// @gow1 001d6410 @gow1 001d649c
void c30_obj88_dtor(u8* p) {
    auto* o = reinterpret_cast<C30Obj88*>(p);
    if (s32(u32(o->flags)) < 0) mem::free_checked(o->data.get());
    c30_obj_base_dtor(p);
}

// @gow1 001d6528
void c30_obj88_destroy(u8* p) {
    c30_obj88_dtor(p);
    mem::free(p);
}

// @gow1 001d6038  slot 0x10: the first time, the bound animation channel gets a private copy of the data
// (type 0x17)
// @lib gow1 0031c028 memcpy
void c30_obj88_reset(u8* p) {
    auto* o = reinterpret_cast<C30Obj88*>(p);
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

static const C30ObjVt g_c30_obj88_vt = {   // @gow1 004d7190
    c30_obj88_dtor, c30_obj88_destroy, c30_obj_nop, c30_obj_nop, c30_obj88_reset,
};

// @gow1 003a5d20
void* c30_fact_alloc_75e8(void*, const ObjDef* def) {
    auto* o = static_cast<C30Obj88*>(mem::heap_alloc(mem::heap_current(), sizeof(C30Obj88), 0x10));
    node_init(&o->node, def);
    o->vt = &g_c30_obj_base_vt;
    o->list = 0;
    const auto* d = reinterpret_cast<const u8*>(def);
    o->vt = &g_c30_obj88_vt;
    o->src_04 = *reinterpret_cast<const be<u32>*>(d + 0x10);
    o->flags = *reinterpret_cast<const be<u32>*>(d + 0x14);
    o->data = const_cast<u8*>(d + 0x18);
    return o;
}

// ---- factory 0x4d7600's object (0x90 bytes, vtable 0x4d7bd8) over the 0x34-byte definition
struct C30Obj90 {
    bep<const C30ObjVt> vt;   // 0x00
    be<u32> _04;
    Node node;                // 0x08
    be<u32> list;             // 0x78
    be<u32> src_04;           // 0x7c def +0x10
    bep<const u8> def;        // 0x80
    be<u32> flags;            // 0x84 def +0x2c
    be<u32> extra;            // 0x88 def +0x30 (curve or path)
    u8 _8c[4];
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(C30Obj90, def, 0x80);
GOWC_OFFSET(C30Obj90, extra, 0x88);
#pragma clang diagnostic pop
GOWC_SIZE(C30Obj90, 0x90);

// c30_obj90_dtor (0x3a6f40) moved to src/engine/engine/c30_objects.cpp (GOW2 shares them)
void c30_obj90_dtor(u8* p);
// c30_obj90_destroy (0x3a6ee8) moved to src/engine/engine/c30_objects.cpp (GOW2 shares them)
void c30_obj90_destroy(u8* p);

static const C30ObjVt g_c30_obj90_vt = {   // @gow1 004d7bd8 @gow2-twin 005181b0
    c30_obj90_dtor, c30_obj90_destroy, c30_obj_nop, c30_obj_nop, c30_obj_nop,
};

// @gow1 001e8f60 @gow1 001e8cd4
void c30_obj90_construct(C30Obj90* o, const ObjDef* def) {
    node_init(&o->node, def);
    o->vt = &g_c30_obj_base_vt;
    o->list = 0;
    const auto* d = reinterpret_cast<const u8*>(def);
    o->src_04 = *reinterpret_cast<const be<u32>*>(d + 0x10);
    o->vt = &g_c30_obj90_vt;
    o->def = d;
    o->flags = *reinterpret_cast<const be<u32>*>(d + 0x2c);
    o->extra = *reinterpret_cast<const be<u32>*>(d + 0x30);
}

// @gow1 003a015c
void* c30_fact_alloc_7600(void*, const ObjDef* def) {
    auto* o = static_cast<C30Obj90*>(mem::heap_alloc(mem::heap_current(), sizeof(C30Obj90), 0x10));
    c30_obj90_construct(o, def);
    return o;
}

extern const C30FactVt g_c30_fact_vt_7388 = {c30_fact_load_a4, reinterpret_cast<void (*)()>(c30_fact_alloc_7388),
                                     reinterpret_cast<void (*)()>(c30_list_alloc_7ca8)};  // @gow1 004d7388 @gow2-twin 00517a98
extern const C30FactVt g_c30_fact_vt_73b8 = {c30_fact_load_a4, reinterpret_cast<void (*)()>(c30_fact_alloc_73d0),
                                     reinterpret_cast<void (*)()>(c30_list_alloc_7bf8)};  // @gow1 004d73b8 @gow2-twin 00517ac8
extern const C30FactVt g_c30_fact_vt_73f0 = {c30_fact_load_a4, reinterpret_cast<void (*)()>(c30_fact_alloc_7408),
                                     reinterpret_cast<void (*)()>(c30_list_alloc_7c08)};  // @gow1 004d73f0 @gow2-twin 00517b00
extern const C30FactVt g_c30_fact_vt_7428 = {c30_fact_load_a4, reinterpret_cast<void (*)()>(c30_fact_alloc_7440),
                                     reinterpret_cast<void (*)()>(c30_list_alloc_7440)};  // @gow1 004d7428 @gow2-twin 00517b38
extern const C30FactVt g_c30_fact_vt_7460 = {c30_fact_load_a4, reinterpret_cast<void (*)()>(c30_fact_alloc_7478),
                                     reinterpret_cast<void (*)()>(c30_list_alloc_7c68)};  // @gow1 004d7460 @gow2-twin 00517b70
extern const C30FactVt g_c30_fact_vt_7498 = {c30_fact_load_a4, reinterpret_cast<void (*)()>(c30_fact_alloc_74b0),
                                     reinterpret_cast<void (*)()>(c30_list_alloc_7c58)};  // @gow1 004d7498 @gow2-twin 00517ba8
extern const C30FactVt g_c30_fact_vt_74f0 = {c30_fact_load_a4, reinterpret_cast<void (*)()>(c30_fact_alloc_7508),
                                     reinterpret_cast<void (*)()>(c30_list_alloc_7c48)};  // @gow1 004d74f0 @gow2-twin 00517c00
extern const C30FactVt g_c30_fact_vt_7528 = {c30_fact_load_a4, reinterpret_cast<void (*)()>(c30_fact_alloc_7540),
                                     reinterpret_cast<void (*)()>(c30_list_alloc_7c38)};  // @gow1 004d7528 @gow2-twin 00517c38
extern const C30FactVt g_c30_fact_vt_7560 = {c30_fact_load_a4, reinterpret_cast<void (*)()>(c30_fact_alloc_7578),
                                     reinterpret_cast<void (*)()>(c30_list_alloc_7c28)};  // @gow1 004d7560 @gow2-twin 00517c70
extern const C30FactVt g_c30_fact_vt_7598 = {c30_fact_load_a4, reinterpret_cast<void (*)()>(c30_fact_alloc_75b0),
                                     reinterpret_cast<void (*)()>(c30_list_alloc_7c18)};  // @gow1 004d7598 @gow2-twin 00517ca8
extern const C30FactVt g_c30_fact_vt_75d0 = {c30_fact_load_64, reinterpret_cast<void (*)()>(trail_alloc), reinterpret_cast<void (*)()>(c30_list_alloc_4a00)};  // @gow1 004d75d0 @gow2-twin 00517ce0
extern const C30FactVt g_c30_fact_vt_75e8 = {c30_fact_load_74, reinterpret_cast<void (*)()>(c30_fact_alloc_75e8),
                                     reinterpret_cast<void (*)()>(c30_list_alloc_7650)};  // @gow1 004d75e8 @gow2-twin 00517cf8
extern const C30FactVt g_c30_fact_vt_7600 = {c30_fact_load_34, reinterpret_cast<void (*)()>(c30_fact_alloc_7600),
                                     reinterpret_cast<void (*)()>(c30_list_alloc_7650)};  // @gow1 004d7600 @gow2-twin 00517d10
extern const C30FactVt g_c30_fact_vt_7618 = {c30_fact_load_a4, reinterpret_cast<void (*)()>(c30_fact_alloc_7630),
                                     reinterpret_cast<void (*)()>(c30_list_alloc_77b8)};  // @gow1 004d7618 @gow2-twin 00517d28
}  // namespace gowc::engine
