// SuperMedo God of War Collection PC - decompiled GOW2: class 25's (GOW1 30's) emitter objects, the 0xc8-byte
// particle emitters (GOW1: src/gow1/engine/c30_factory.cpp c30_obj_d0_init / c30_d0_*). GOW2's emitter has no
// type-list word and no kind word after its Node, so every field sits 8 bytes lower (gow1/particle/emitter.h), and
// its motion block comes from a pool of the emitter's level instead of the heap. Eleven derived vtables differ
// only in their destructors, which store their own vtable and then run the base destructor.
#include <cstring>

#include "engine/engine/c30_objects.h"
#include "gow1/engine/c30_factory.h"
#include "gow1/mem/heap.h"
#include "gow1/particle/emitter.h"
#include "gow2/particle/emitter2.h"

namespace gowc::particle {

using engine::C13Part;
using engine::Obj;
using engine::ObjClass;
using engine::ObjDef;
using engine::ObjHdr;

namespace {
const EmitterVt* base_obj_vt() { return reinterpret_cast<const EmitterVt*>(&engine::g_c30_obj_base_vt); }
}  // namespace

// @gow2 002ce7d4 @gow2 002cee74  (GOW1 0x1ed784) the Node, two zero vectors, the parameters at the definition's
// +0x44, type, rate scale 1; distance fading when the definition gives both distances
void emitter_init2(Emitter* o, const ObjDef* def) {
    engine::node_init(&o->node, def);
    o->vt = base_obj_vt();
    o->vt = &g_emitter_base_vt2;
    o->offset.x = 0.0f;
    o->offset.w = 0.0f;
    o->offset.y = 0.0f;
    o->offset.z = 0.0f;
    o->vel_offset.x = 0.0f;
    o->vel_offset.w = 0.0f;
    o->vel_offset.y = 0.0f;
    o->vel_offset.z = 0.0f;
    const u8* d = reinterpret_cast<const u8*>(def);
    o->params = reinterpret_cast<EmitterParams*>(const_cast<u8*>(d) + 0x44);
    o->motion = nullptr;
    o->system = nullptr;
    o->sibling = nullptr;
    o->scale = 1.0f;
    o->carry = 0.0f;
    o->xform_kind = 0;
    o->type = engine::obj_type(u32(def->id));
    o->flags = 0;
    o->xform = nullptr;
    const f32 a = *reinterpret_cast<const be<f32>*>(d + 0x9c);
    const f32 b = *reinterpret_cast<const be<f32>*>(d + 0xa0);
    if (a >= 0.0f && b >= 0.0f) o->flags = kEmitterFade;
}

// The base destructor (0x2ceda4 is the base vtable's slot 0, 0x2cf8f0 the copy the derived destructors call): a
// private parameter copy freed, the motion block back to its level's pool (class 25's slot 0x50 names the level),
// the Node detached.
// @gow2 002ceda4 @gow2 002cf8f0
// Derived destructors (each stores its vtable first):
// @gow2 0042de50 @gow2 0042ee44 @gow2 0042eeb8 @gow2 0042ef2c @gow2 0042efa0 @gow2 0042efd0 @gow2 0042f050
// @gow2 0043034c @gow2 004303dc @gow2 0043046c @gow2 004304fc
void emitter_dtor2(Emitter* o) {
    o->vt = &g_emitter_base_vt2;
    if (u32(o->flags) & kEmitterOwnsParams) mem::free_checked(o->params.get());
    if (o->motion) {
        ObjClass* m = engine::obj_class_by_index(25);
        void* level = m->vt->slot_50(m, reinterpret_cast<ObjHdr*>(&o->node));
        mem::Pool* pool = (*ptr<bep<mem::Pool>>(addr_of(level) + 0x7c)).get();
        mem::pool_free(pool, o->motion.get());
    }
    o->vt = base_obj_vt();
    engine::obj_detach(reinterpret_cast<Obj*>(&o->node));
}

// @gow2 002cf9c0
// Derived destroys (each stores its vtable, runs 0x2cf8f0, frees):
// @gow2 0042ee00 @gow2 0042ee74 @gow2 0042eee8 @gow2 0042ef5c @gow2 0042f00c @gow2 0042f080 @gow2 004302f8
// @gow2 00430388 @gow2 00430418 @gow2 004304a8 @gow2 00430538
void emitter_destroy2(Emitter* o) {
    emitter_dtor2(o);
    mem::free(o);
}

// @gow2 002cef6c  (GOW1 0x1edd8c) slot 8: bind a class-17 (GOW1 19) particle system of the owner whose definition
// has this emitter's system name, then a type-13 class-25 sibling by name; then the motion restarts
// @lib gow2 00372d28 strncmp
// @lib gow2 00372984 strcmp
void emitter_on_activate2(Emitter* o) {
    engine::Instance* owner = o->node.owner.get();
    if (!o->system) {
        const u8* def = reinterpret_cast<const u8*>(o->node.def.get());
        if (def[0x14]) {
            for (void* link = owner->children[engine::child_slot(17)].get(); link;
                 link = *static_cast<bep<void>*>(link)) {
                Obj* c = engine::obj_from_link(link);
                void* inner = c;   // type 0: the system itself; else the one it holds (+0x20)
                if (engine::obj_type(u32(c->id)) != 0) {
                    inner = (*reinterpret_cast<bep<void>*>(reinterpret_cast<u8*>(c) + 0x20)).get();
                    if (!inner) continue;
                }
                const u8* idef = (*reinterpret_cast<bep<u8>*>(static_cast<u8*>(inner) + 0x1c)).get();
                if (std::strncmp(reinterpret_cast<const char*>(def + 0x14), reinterpret_cast<const char*>(idef + 0x28),
                                 0x18) == 0) {
                    emitter_bind(o, static_cast<C13Part*>(inner));
                    break;
                }
            }
        }
    }
    if (!o->sibling) {
        const u8* def = reinterpret_cast<const u8*>(o->node.def.get());
        if (def[0x2c]) {
            for (void* link = owner->children[engine::child_slot(25)].get(); link;
                 link = *static_cast<bep<void>*>(link)) {
                Obj* c = engine::obj_from_link(link);
                if (engine::obj_type(u32(c->id)) != 13) continue;
                u8* other = reinterpret_cast<u8*>(c) - 8;
                const u8* ndef = (*reinterpret_cast<bep<u8>*>(other + 0x78)).get();
                if (std::strcmp(reinterpret_cast<const char*>(def + 0x2c), reinterpret_cast<const char*>(ndef + 0x14)) ==
                    0) {
                    o->sibling = other;
                    break;
                }
            }
        }
    }
    if (EmitterMotion* m = o->motion.get()) motion_reset(m);
}

// @gow2 002ce568  (GOW1 0x1ed4e8) slot 0x10: the first time, give the bound animation channel a private copy of
// the 0x58-byte parameters and point the channel's value at it (type 0x16); later resets copy the definition back
// @lib gow2 0036ade0 memcpy
void emitter_reset2(Emitter* o) {
    if (u32(o->flags) & kEmitterOwnsParams) {
        const u8* def = reinterpret_cast<const u8*>(o->node.def.get());
        std::memcpy(o->params.get(), def + 0x44, 0x58);
        return;
    }
    u8* ch = engine::node_find_channel(&o->node);
    if (!ch) return;
    auto* copy = static_cast<EmitterParams*>(mem::alloc(0x58));
    std::memcpy(copy, o->params.get(), 0x58);
    o->params = copy;
    **reinterpret_cast<bep<bep<EmitterParams>>*>(ch + 0x60) = copy;
    **reinterpret_cast<bep<be<u32>>*>(ch + 0x64) = 0x16;
    o->flags = u32(o->flags) | kEmitterOwnsParams;
}

namespace {
void nop(Emitter* o) { engine::c30_obj_nop(reinterpret_cast<u8*>(o)); }
}  // namespace

#define EMITTER_VT2 {emitter_dtor2, emitter_destroy2, emitter_on_activate2, nop, emitter_reset2}
const EmitterVt g_emitter_base_vt2 = EMITTER_VT2;   // @gow2 00517890
const EmitterVt g_emitter_vt2_7ae0 = EMITTER_VT2;   // @gow2 00517ae0
const EmitterVt g_emitter_vt2_7b18 = EMITTER_VT2;   // @gow2 00517b18
const EmitterVt g_emitter_vt2_7b50 = EMITTER_VT2;   // @gow2 00517b50
const EmitterVt g_emitter_vt2_7b88 = EMITTER_VT2;   // @gow2 00517b88
const EmitterVt g_emitter_vt2_7bc0 = EMITTER_VT2;   // @gow2 00517bc0
const EmitterVt g_emitter_vt2_7be0 = EMITTER_VT2;   // @gow2 00517be0 (an intermediate class: its constructors store it first)
const EmitterVt g_emitter_vt2_7c18 = EMITTER_VT2;   // @gow2 00517c18
const EmitterVt g_emitter_vt2_7c50 = EMITTER_VT2;   // @gow2 00517c50
const EmitterVt g_emitter_vt2_7c88 = EMITTER_VT2;   // @gow2 00517c88
const EmitterVt g_emitter_vt2_7cc0 = EMITTER_VT2;   // @gow2 00517cc0
const EmitterVt g_emitter_vt2_7d40 = EMITTER_VT2;   // @gow2 00517d40
#undef EMITTER_VT2

}  // namespace gowc::particle
