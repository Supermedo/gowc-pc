// SuperMedo God of War Collection PC - decompiled GOW2: class 0x11's (GOW1 19's) level records, the particle
// systems (GOW1: src/gow1/engine/c13_record.cpp c13_record_load 0x198840 / c13_obj_construct 0x195c4c). The
// payload and its swaps are GOW1's (GOW2 swaps the id word twice, so it ends as it was); the object is 0x78 bytes:
// GOW1's without the scale at +0x78 and without GOW1's per-level scale fixes.
#include <cstring>
#include <utility>

#include "gow1/engine/c13_part.h"
#include "gow1/engine/heap_array.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"
#include "sdk/libc.h"

extern "C" gowc::u8 g_007f3fe8[4];   // the global particle systems (pushed by 0x28de34), linked through ObjHdr +0x14

namespace gowc::engine {

namespace {

void swap16(u8* p) { std::swap(p[0], p[1]); }
void swap32(u8* p) {
    std::swap(p[0], p[3]);
    std::swap(p[1], p[2]);
}
void swap16s(u8* p, u32 n) {
    for (u32 i = 0; i < n; ++i) swap16(p + i * 2);
}
void swap32s(u8* p, u32 n) {
    for (u32 i = 0; i < n; ++i) swap32(p + i * 4);
}
// 8 halfwords [0,1,2,3,4,5,6,7] -> [0,2,4,6,1,3,5,7] (4x2 transpose)
void shuffle8(u8* p) {
    u16 t[8];
    std::memcpy(t, p, 16);
    const u16 o[8] = {t[0], t[2], t[4], t[6], t[1], t[3], t[5], t[7]};
    std::memcpy(p, o, 16);
}

struct LinkRing {
    bep<LinkRing> next, prev;
    bep<void> item;
};

}  // namespace

// a particle system definition (0x78 bytes; GOW1 C13Obj 0x7c, see c13_part.h for the fields)
struct C13Obj2 {
    ObjDef def;            // 0x00
    HeapArray class8;      // 0x10
    char name[0x18];       // 0x28
    be<u32> _40;           // 0x40 payload +0x6c
    be<f32> _44;           // 0x44 payload +0x70
    be<u32> _48;           // 0x48 payload +0x74
    be<f32> fade_near;     // 0x4c payload +0x78
    be<f32> fade_far;      // 0x50 payload +0x7c
    be<u32> flags;         // 0x54 payload +0x80
    be<u32> pos_count;     // 0x58 the halfword blocks > 0
    be<u32> _5c;           // 0x5c payload +0x8c
    be<u32> _60;           // 0x60 payload +0x90
    be<u32> _64;           // 0x64 payload +0x94
    be<u32> extra;         // 0x68 n84*0x10 + copy[+8] + 0x90
    bep<u8> data;          // 0x6c payload +0x98 copy
    bep<void> level;       // 0x70 the world's current level
    be<u32> _74;           // 0x74
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(C13Obj2, class8, 0x10);
GOWC_OFFSET(C13Obj2, name, 0x28);
GOWC_OFFSET(C13Obj2, data, 0x6c);
#pragma clang diagnostic pop
GOWC_SIZE(C13Obj2, 0x78);

// @gow2 0028d6bc @gow2 0028c788  GOW1 c13_obj_construct 0x195c4c
void c13_obj_construct2(C13Obj2* o, u8* p) {
    auto* ring = static_cast<LinkRing*>(mem::pool_alloc(link_pool()));
    ring->prev = ring;
    ring->next = ring;
    ring->item = link_pool();
    objdef_init_from(&o->def, reinterpret_cast<const ObjDefSrc*>(p), addr_of(ring));
    heap_array_init(&o->class8, &g_class8_array_vt, 1);
    o->_40 = *reinterpret_cast<be<u32>*>(p + 0x6c);
    o->_44 = f32(*reinterpret_cast<be<f32>*>(p + 0x70));
    o->_48 = *reinterpret_cast<be<u32>*>(p + 0x74);
    o->fade_near = f32(*reinterpret_cast<be<f32>*>(p + 0x78));
    o->fade_far = f32(*reinterpret_cast<be<f32>*>(p + 0x7c));
    o->flags = *reinterpret_cast<be<u32>*>(p + 0x80);
    o->_5c = *reinterpret_cast<be<u32>*>(p + 0x8c);
    o->_60 = *reinterpret_cast<be<u32>*>(p + 0x90);
    o->_64 = *reinterpret_cast<be<u32>*>(p + 0x94);
    ObjClass* world = world_class();
    o->level = ptr<void>(world->vt->slot_48(world));
    o->_74 = 0;
    // (issue #118, as GOW1 c13_obj_construct) the PS3 strcpy: a 24-character name fills name[0x18] and the copy goes
    // on into _40.. with the record's +0x6c.. bytes, the same bytes just stored there; through the object's bytes so
    // the native Linux build's fortified strcpy does not stop the game (no GOW2 level has such a name)
    {
        const char* src = reinterpret_cast<const char*>(p + 0x54);
        std::memcpy(reinterpret_cast<u8*>(o) + 0x28, src, std::strlen(src) + 1);
    }
    const u32 size = u32(*reinterpret_cast<be<u32>*>(p + 0x50)) - 0x98;
    u8* copy = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), size, 0x10));
    o->data = copy;
    std::memcpy(copy, p + 0x98, size);
    o->pos_count = 0;
    o->extra = u32(*reinterpret_cast<be<s32>*>(p + 0x84)) * 0x10 + u32(*reinterpret_cast<be<s32>*>(copy + 8)) + 0x90;
    for (u32 i = 0; i < 8; ++i) {
        if (s16(*reinterpret_cast<be<s16>*>(copy + 0x30 + i * 2)) > 0) o->pos_count = u32(o->pos_count) + 1;
    }
    for (u32 i = 0; i < 8; ++i) {
        if (s16(*reinterpret_cast<be<s16>*>(copy + 0x40 + i * 2)) > 0) o->pos_count = u32(o->pos_count) + 1;
    }
    u32 flags = o->flags;
    if (u32(*reinterpret_cast<be<u32>*>(p + 0x9c)) != 6) {
        flags |= 0x100;
        o->flags = flags;
    }
    if (!(0.0f <= f32(o->_44))) {   // (GOW2 tests "0 <= x": a NaN is cleared too)
        flags |= 0x1000;
        o->_44 = 0.0f;
        o->flags = flags;
    }
    if (flags & 0x8000) {
        objdef_clear_xform(&o->def);
        o->def.joint = s16(0xffff);
    }
}

// @gow2 0028f450  slot 0x28 of class 0x11's levels (GOW1 c13_record_load 0x198840)
ObjHdr* c13_record_load2(ObjClass*, void*, void* payload) {
    auto* p = static_cast<u8*>(payload);
    swap32(p);
    swap32(p);
    swap32(p + 0xc);
    swap32(p + 4);
    swap16(p + 8);
    swap16(p + 0xa);
    swap32s(p + 0x10, 16);
    swap32(p + 0x50);
    swap32(p + 0x6c);
    swap32(p + 0x70);
    swap32(p + 0x74);
    swap32(p + 0x78);
    swap32(p + 0x7c);
    swap32(p + 0x80);
    swap32(p + 0x84);
    swap32(p + 0x88);
    swap32(p + 0x98);
    swap32(p + 0x9c);
    swap32(p + 0xa0);
    swap32(p + 0xa4);
    for (u32 i = 0; i < 8; ++i) swap16s(p + 0xa8 + i * 0x10, 8);
    const u32 a0 = *reinterpret_cast<be<u32>*>(p + 0xa0);
    const u32 n84 = *reinterpret_cast<be<u32>*>(p + 0x84);
    const u32 n88 = *reinterpret_cast<be<u32>*>(p + 0x88);
    const u32 nA4 = *reinterpret_cast<be<u32>*>(p + 0xa4);
    u32 n = a0 >> 2;
    if (s32(n) != 0) swap32s(p + 0x128, n);
    n = (nA4 << 2) * n88;
    if (s32(n) != 0) swap32s(p + 0x128 + a0 + (n84 << 4), n);
    n = n84 << 2;
    if (s32(n) != 0) swap32s(p + 0x128 + a0, n);
    for (u32 i = 0; i < 8; ++i) shuffle8(p + 0xa8 + i * 0x10);
    auto* o = static_cast<C13Obj2*>(mem::heap_alloc(mem::heap_current(), sizeof(C13Obj2), 0x10));
    c13_obj_construct2(o, p);
    return reinterpret_cast<ObjHdr*>(o);
}

// ---- the live particle systems: GOW2's are 0x190 bytes (c13_part.h: two halfwords at +0x188)

// @gow2 0028da64 @gow2 0028c3b8  GOW1 c13_part_construct 0x1960a0. GOW2 adds: the halfwords +0x188/+0x18a cleared, and three
// effects (PRTX_spir20, PRTX_R_Sister01/02, by the server's level's name) get the sound mode 3 of flag 0x80000
void c13_part_construct2(C13Part* o, const C13Obj2* def, ObjClass* mgr) {
    c13_part_base(o, &def->def, const_cast<HeapArray*>(&def->class8));
    o->_11c = 0.0f;
    o->_120 = 0.0f;
    o->_124 = 0.0f;
    o->_128 = u32(def->_48);
    o->_140 = 0;
    o->_148 = u32(def->_5c);
    o->_14c = u32(def->_60);
    o->block_tail = 0;
    o->_150 = u32(def->_64);
    o->block_head = 0;
    o->frame_fn = nullptr;
    o->mgr = mgr;
    node_set_from_def(o, &def->def);
    o->_158 = 0;
    o->emitted = 0;
    const auto* d = reinterpret_cast<const C13Obj2*>(o->def.get());
    o->_164 = u32(s32(u32(d->extra)) / 16 + 0x16);   // (srawi + addze: rounds toward zero)
    for (int i = 0; i < 16; i++) o->mtx.m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
    auto* b = reinterpret_cast<const u8*>(&o->_150);
    const u32 b152 = b[2];
    const u32 b151 = b[1];
    const u32 b153 = b[3];
    const s32 a = (0x109 - s32(u32(o->_164))) / s32(b152);
    o->_18a = 0;
    o->max_count = u32(d->_40);
    o->_188 = 0;
    o->_168 = f32(d->_44);
    s32 c = 0x7d / s32(b151 + (2 - ((b153 & 1) ^ 1)) * b152);
    if (c > a) c = a;
    o->block_records = u32(c);
    o->block_qwords = u32(c) * b152;
    c13_seed_take(o->rand);
    u32 flags = u32(d->flags);
    if (ObjClass* m = o->mgr.get()) {
        const u8* level = ptr<u8>(u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(m) + 0x38)));
        const char* name = reinterpret_cast<const char*>(level + 0x34);
        if (sdk::stricmp(name, "PRTX_spir20") == 0 || sdk::stricmp(name, "PRTX_R_Sister01") == 0 ||
            sdk::stricmp(name, "PRTX_R_Sister02") == 0)
            flags |= 0x80000;
    }
    if (flags & 0x4040) o->mode = 6;
    else if (flags & 0x2000) o->mode = 5;
    else switch (flags & 3) {
        case 1: o->mode = 3; break;
        case 0: o->mode = 1; break;
        case 2: o->mode = (flags & 0x40000) ? 4 : 2; break;
        case 3: o->mode = 0; break;
        }
    if (flags & 0x80000) o->sounds = 3;
}

// @gow2 0028de34  a system onto the global list (g_007f3fe8, through its ObjHdr +0x14)
void c13_global_push(ObjHdr* h) {
    u8* link = h ? reinterpret_cast<u8*>(h) + 0x14 : nullptr;
    *reinterpret_cast<be<u32>*>(link) = *reinterpret_cast<be<u32>*>(g_007f3fe8);
    *reinterpret_cast<be<u32>*>(g_007f3fe8) = addr_of(link);
}

namespace {
// what a shared definition (flags 0x8000) hands out instead of a system: a 0x24-byte handle to the one system
struct C13Handle2 {
    ObjHdr hdr;                    // 0x00
    be<u32> _14;                   // 0x14
    be<u32> _18;                   // 0x18
    bep<const ObjDef> def;         // 0x1c
    bep<ObjHdr> inner;             // 0x20
};
GOWC_SIZE(C13Handle2, 0x24);
}  // namespace

// @gow2 0028fe50  slot 0x4c (GOW1 c13_obj_alloc 0x199200): a 0x190 system, or for a shared definition a 0x24 handle
// to its one system (made the first time with the level's slot 0x40 around it; GOW2 also pushes it onto the global
// list)
ObjHdr* c13_obj_alloc2(ObjClass* c, const ObjDef* def) {
    auto* d = reinterpret_cast<C13Obj2*>(const_cast<ObjDef*>(def));
    if (!(u32(d->flags) & 0x8000)) {
        auto* o = static_cast<C13Part*>(mem::heap_alloc(mem::heap_current(), sizeof(C13Part), 0x10));
        c13_part_construct2(o, d, c);
        return o;
    }
    if (u32(d->_74) == 0) {
        ObjHdr* lh = hdr_of_sub(static_cast<ObjClass*>(d->level.get()));
        ObjClass* m = obj_class_of(lh);
        m->vt->slot_40(m, lh);
        d->flags = u32(d->flags) & ~0x8000u;
        m = obj_class_by_index(obj_class(u32(d->def.id)));
        ObjHdr* inner = m->vt->create(m, &d->def);
        m = obj_class_of(inner);
        m->vt->activate(m, inner);
        d->_74 = addr_of(inner);
        d->flags = u32(d->flags) | 0x8000u;
        world_class()->vt->slot_44(world_class());
        c13_global_push(ptr<ObjHdr>(u32(d->_74)));
    }
    auto* h = static_cast<C13Handle2*>(mem::alloc(sizeof(C13Handle2)));
    h->hdr.id = kObjLive | (u32(d->def.id) & 0x0fff0000u) | obj_class(u32(d->def.id));
    h->hdr.state = kObjStateNew;
    h->hdr.next = nullptr;
    h->hdr.prev = nullptr;
    h->hdr.guard = 0xdeadbeef;
    h->_18 = 0;
    h->def = &d->def;
    h->inner = ptr<ObjHdr>(u32(d->_74));
    h->hdr.id = (u32(h->hdr.id) & 0xf000ffffu) | 0x10000u;
    return &h->hdr;
}

// @gow2 0028ea98  slot 0x64 (new in GOW2): a system (type 0) whose definition has flag 0x100000 gets +0x188 = 1;
// always allowed
bool c13_obj_can_activate2(ObjClass*, ObjHdr* o) {
    if (obj_type(u32(o->id)) != 0) return true;
    auto* p = static_cast<C13Part*>(o);
    const auto* d = reinterpret_cast<const C13Obj2*>(p->def.get());
    if (u32(d->flags) & 0x100000) p->_188 = 1;
    return true;
}

}  // namespace gowc::engine
