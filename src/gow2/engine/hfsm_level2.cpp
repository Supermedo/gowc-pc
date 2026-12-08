// SuperMedo God of War Collection PC - decompiled GOW2: the HFSMs' levels (GOW2 class 0x14, GOW1 23; GOW1
// src/gow1/engine/world_class.cpp hfsm_level_alloc 0x380c6c / g_hfsm_obj_vt 0x4d4590, game/hfsm_object.cpp).
// GOW2's HFSM objects are 0x34 bytes (GOW1 0x38) and come from the world's class 0x14 pool ring.
#include "gow1/engine/pooled_server.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "gow1/engine/world_level.h"
#include "gow1/game/hfsm.h"
#include "gow1/mem/heap.h"
#include "sdk/cxxrt.h"

extern "C" {
using gowc::engine::ObjClass;
using gowc::engine::ObjHdr;
using gowc::engine::ObjDef;
// not decompiled yet (GOW2): the HFSM level object's slots (vtable 0x515298); world_class.cpp / hfsm_object.cpp
// are not built for gow2
extern gowc::u8 g_006b9ad8[0x20c];   // the behaviour setup registry: +0 the current HFSM (behaviour_setup.cpp)
extern gowc::be<gowc::u32> g_00577968;   // the player (PC test aid b193)
extern gowc::be<gowc::u32> g_006b9ce4;   // the message an HFSM's handlers run on (GOW1 g_hfsm_message 0x563980)
}

namespace gowc::behavior {
void* create2(int index);          // 0x25bb28 (src/gow2/game/hfsm_types2.cpp)
const char* name2(int index);      // 0x25bad4
}

namespace gowc::engine {

void hfsm_class_dtor(ObjClass* c);   // 0x412478 (src/engine/engine/level_slots.cpp)
void hfsm_class_destroy_self(ObjClass* c);   // 0x4123c0 (src/engine/engine/level_slots.cpp)

ObjHdr* hfsm_record_load2(ObjClass*, void*, void* payload);   // 0x22e5a0 (src/gow2/game/hfsm_types2.cpp)

void pooled_register(ObjClass*);                                 // render/texture_server.cpp
bool pooled_construct(ObjClass* c, ObjHdr* o, const ObjDef*);
bool obj_class_construct(ObjClass*, ObjHdr*, const ObjDef*);     // obj_class.cpp
ObjHdr* obj_class_find_existing(ObjClass*, const ObjDef*);
void obj_class_slot_28(ObjClass*, ObjHdr*);
void obj_class_slot_2c(ObjClass*);
mem::Pool* world_shared_pool2(u32 cls, u32 size, u32 count, u16 grow, u32 align);   // instance_level2.cpp

namespace {
// a GOW2 HFSM object (0x34 bytes; GOW1 Hfsm 0x38 keeps a word more before the behaviour)
struct Hfsm2 {
    bep<const HfsmVt> vt;                    // 0x00
    Obj obj;                                 // 0x04 the class sees +4; owner +0x1c, def +0x20
    bfn<void(Hfsm2*, HfsmMsg*)> fallback;    // 0x24 called with messages the state did not take
    be<u32> finished;                        // 0x28 finish ran
    bep<Behaviour> behaviour;                // 0x2c
    bep<HfsmState> state;                    // 0x30
};
GOWC_SIZE(Hfsm2, 0x34);

Hfsm* as_v1(Hfsm2* h) { return reinterpret_cast<Hfsm*>(h); }
Hfsm2* hfsm2_of(ObjHdr* o) { return o ? reinterpret_cast<Hfsm2*>(reinterpret_cast<u8*>(o) - 4) : nullptr; }
be<u32>& current_hfsm() { return *reinterpret_cast<be<u32>*>(g_006b9ad8); }
Instance* current_instance() {
    const u8* c1 = reinterpret_cast<const u8*>(obj_class_by_index(kClassInstance));
    return ptr<Instance>(u32(*reinterpret_cast<const be<u32>*>(c1 + 0xd8 + s8(c1[0x118]) * 4)));
}
HfsmMsg make_msg(u16 type) {
    HfsmMsg m;
    m.type = type;
    m._02[0] = m._02[1] = 0;   // padding (not written on the PS3)
    m.a = 0;
    m.b = 0;
    m.c = 0;
    m.d = 0;
    return m;
}
// the current state exits (message 0), then the behaviour is destroyed
void hfsm2_release(Hfsm2* h) {
    if (!h->behaviour) return;
    if (HfsmState* s = h->state.get()) {
        HfsmMsg msg = make_msg(0);
        s->vt->exit(s, nullptr, as_v1(h), &msg);
        if (!h->behaviour) return;
    }
    Behaviour* b = h->behaviour.get();
    b->vt->destroy(b);
}
}  // namespace

void hfsm_def_destruct(HfsmDef* d);   // 0x22cfb4 (src/engine/game/hfsm_shared.cpp)
u32 hfsm_slot_0c(Hfsm*);              // 0x22ce80
void hfsm_slot_10(Hfsm*);             // 0x22ce88
void hfsm_on_finish(Hfsm*);           // 0x412088

void hfsm2_base_destruct(Hfsm* h);
void hfsm2_base_destroy(Hfsm* h);
void hfsm2_finish(Hfsm* h);
void hfsm2_destruct(Hfsm* h);
void hfsm2_destroy(Hfsm* h);
void hfsm2_handle(Hfsm* h, HfsmMsg* msg);
void hfsm2_update(Hfsm* h);
void hfsm2_reset(Hfsm* h, u32 restart);

const HfsmVt g_hfsm_base_vt2 = {   // @gow2 005151f0
    hfsm2_base_destruct, hfsm2_base_destroy,
    reinterpret_cast<void (*)(Hfsm*, HfsmMsg*)>(gowc::sdk::pure_virtual_called), reinterpret_cast<u32 (*)(Hfsm*)>(gowc::sdk::pure_virtual_called),
    reinterpret_cast<void (*)(Hfsm*)>(gowc::sdk::pure_virtual_called), reinterpret_cast<void (*)(Hfsm*)>(gowc::sdk::pure_virtual_called),
    reinterpret_cast<void (*)(Hfsm*)>(gowc::sdk::pure_virtual_called), reinterpret_cast<void (*)(Hfsm*, u32)>(gowc::sdk::pure_virtual_called),
    hfsm2_finish,
};
const HfsmVt g_hfsm_vt2 = {   // @gow2 005151c0
    hfsm2_destruct, hfsm2_destroy, hfsm2_handle, hfsm_slot_0c, hfsm_slot_10, hfsm2_update, hfsm_on_finish, hfsm2_reset, hfsm2_finish,
};

// @gow2 0022cec8 @gow2 0022d51c  (GOW1 hfsm_base_construct 0x13a678) the base constructor: the header written in place (state
// 0x20), no owner; a "Breakable" clears bit 0 of the high half of the current instance's flags
void hfsm2_base_construct(Hfsm* hv, HfsmDef* def) {
    auto* h = reinterpret_cast<Hfsm2*>(hv);
    h->obj.id = (u32(def->id) & 0x0fffffffu) | 0x40000000u;
    h->obj.state = 0x20;
    h->obj.prev = nullptr;
    h->obj.next = nullptr;
    h->obj.def = reinterpret_cast<const ObjDef*>(def);
    h->obj.guard = 0xdeadbeefu;
    h->obj.owner = nullptr;
    h->vt = &g_hfsm_base_vt2;
    h->fallback = nullptr;
    const char* name = behavior::name2(reinterpret_cast<const HfsmDef*>(h->obj.def.get())->type);
    if (std::strcmp(name, "Breakable") == 0) {
        auto& hi = *reinterpret_cast<be<u16>*>(reinterpret_cast<u8*>(current_instance()) + 0xf0);
        hi = u16(u16(hi) & 0xfffe);
    }
    h->finished = 0;
}

// @gow2 0022d8e0 @gow2 0022cfe8  (GOW1 hfsm_base_destruct 0x13aba4; GOW2 no longer tells the message system) the def
// destructed and freed when the HFSM owns it, the object detached
void hfsm2_base_destruct(Hfsm* hv) {
    auto* h = reinterpret_cast<Hfsm2*>(hv);
    h->vt = &g_hfsm_base_vt2;
    auto* def = reinterpret_cast<HfsmDef*>(const_cast<ObjDef*>(h->obj.def.get()));
    if (def && def->owned) {
        hfsm_def_destruct(def);
        mem::free_checked(def);
    }
    obj_detach(&h->obj);
}

// @gow2 0022d0bc  (GOW1 hfsm_base_destroy 0x13b330)
void hfsm2_base_destroy(Hfsm* h) {
    hfsm2_base_destruct(h);
    mem::free_checked(h);
}

// @gow2 0022cd64  (GOW1 hfsm_reset 0x13a48c) slot 7: the behaviour dropped; with restart, updated again
void hfsm2_reset(Hfsm* hv, u32 restart) {
    auto* h = reinterpret_cast<Hfsm2*>(hv);
    hfsm2_release(h);
    h->finished = 0;
    h->behaviour = nullptr;
    h->state = nullptr;
    h->fallback = nullptr;
    if (restart) h->vt->update(hv);
}

// @gow2 0022d420  (GOW1 hfsm_handle 0x13b064) slot 2: the current state handles the message; a state it returns
// becomes current, a message nobody took goes to the fallback
void hfsm2_handle(Hfsm* hv, HfsmMsg* msg) {
    auto* h = reinterpret_cast<Hfsm2*>(hv);
    const u32 saved = g_006b9ce4;
    if (static const bool gl = std::getenv("GOWC_GRABLOG") != nullptr; gl && u16(msg->type) == 0x64 && u32(g_00577968)) {   // (PC test aid, b193)
        const u32 pc = u32(g_00577968), cr = u32(*ptr<be<u32>>(pc + 4)), hi = cr ? u32(*ptr<be<u32>>(cr + 4)) : 0u;
        static u32 hn = 0;
        if (hi && u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(h) + 0x1c)) == hi && (u32(*ptr<be<u32>>(cr + 0x16c)) & 4) && hn++ < 60) {
            HfsmState* s = h->state.get();
            std::fprintf(stderr, "hfsm64 player state %08x handle %p beh %08x\n", addr_of(s), s ? reinterpret_cast<void*>(s->vt->handle) : nullptr,
                         addr_of(h->behaviour.get()));
        }
    }
    if (h->behaviour && h->obj.def) {
        if (HfsmState* s = h->state.get()) {
            g_006b9ce4 = addr_of(msg);
            if (HfsmState* next = s->vt->handle(s, hv, msg)) {
                h->state = next;
            } else if (h->fallback) {
                h->fallback(h, msg);
            }
        }
    }
    g_006b9ce4 = saved;
}

// @gow2 0022da44  (GOW1 hfsm_update 0x13b67c) slot 5: makes the behaviour (once there is a def) and lets it enter its
// first state (message 0x66)
void hfsm2_update(Hfsm* hv) {
    auto* h = reinterpret_cast<Hfsm2*>(hv);
    if (!h->behaviour) {
        if (auto* def = reinterpret_cast<const HfsmDef*>(h->obj.def.get()))
            h->behaviour = static_cast<Behaviour*>(behavior::create2(def->type));
    }
    if (h->state || !h->behaviour) return;
    HfsmMsg msg = make_msg(0x66);
    const u32 saved = g_006b9ce4;
    g_006b9ce4 = addr_of(&msg);
    Behaviour* b = h->behaviour.get();
    h->state = b->vt->enter(b, hv, &msg);
    g_006b9ce4 = saved;
}

// @gow2 0022d980  (GOW1 hfsm_finish 0x13b5a4) slot 8: once, message 0x67 then on_finish
void hfsm2_finish(Hfsm* hv) {
    auto* h = reinterpret_cast<Hfsm2*>(hv);
    if (h->finished) return;
    HfsmMsg msg = make_msg(0x67);
    const u32 saved = current_hfsm();
    current_hfsm() = addr_of(h);
    h->vt->handle(hv, &msg);
    h->vt->on_finish(hv);
    current_hfsm() = saved;
    h->finished = 1;
}

// @gow2 0022d260 @gow2 0022d340  (GOW1 hfsm_destruct 0x13ad5c)
void hfsm2_destruct(Hfsm* hv) {
    auto* h = reinterpret_cast<Hfsm2*>(hv);
    h->vt = &g_hfsm_vt2;
    hfsm2_release(h);
    hfsm2_base_destruct(hv);
}

// @gow2 0022d174  (GOW1 hfsm_destroy 0x13ac70)
void hfsm2_destroy(Hfsm* h) {
    hfsm2_destruct(h);
    mem::free_checked(h);
}

// @gow2 0022d678 @gow2 0022d608  (GOW1 hfsm_construct 0x13b1b8) owned by the current instance; starts right away
void hfsm2_construct(Hfsm* hv, HfsmDef* def) {
    auto* h = reinterpret_cast<Hfsm2*>(hv);
    hfsm2_base_construct(hv, def);
    h->behaviour = nullptr;
    h->vt = &g_hfsm_vt2;
    h->state = nullptr;
    h->obj.owner = current_instance();
    hfsm2_reset(hv, 1);
}

// ---- the class 0x14 level's object slots

// @gow2 0022e684  GOW1 hfsm_class_update_all 0x13bea0: killed objects are deactivated, the rest updated (the current
// HFSM is left set)
void hfsm2_class_update_all(ObjClass* c) {
    for (ObjLink* link = c->active; link;) {
        ObjHdr* o = obj_from_active_link(link);
        const u16 state = o->state;
        link = link->next;
        if (state & kObjStatePaused) continue;
        if (state & (kObjStateKill | kObjStateDestroy)) {
            c->vt->deactivate(c, o);
        } else {
            Hfsm2* h = hfsm2_of(o);
            current_hfsm() = addr_of(h);
            h->vt->update(as_v1(h));
        }
    }
}

// @gow2 0022e52c  GOW1 hfsm_class_alloc 0x13bdcc: only kind-1 defs get an object
ObjHdr* hfsm2_class_alloc(ObjClass* c, const ObjDef* d) {
    auto* def = reinterpret_cast<HfsmDef*>(const_cast<ObjDef*>(d));
    if (u32(def->kind) != 1) return nullptr;
    auto* h = static_cast<Hfsm2*>(mem::pool_alloc(static_cast<PooledServer*>(c)->pool.get()));
    hfsm2_construct(as_v1(h), def);
    return h ? &h->obj : nullptr;
}

// @gow2 0022e0fc  GOW1 hfsm_class_free 0x13bc14
void hfsm2_class_free(ObjClass* c, ObjHdr* o) {
    Hfsm2* h = hfsm2_of(o);
    h->vt->dtor(as_v1(h));
    mem::pool_free(static_cast<PooledServer*>(c)->pool.get(), h);
}

// @gow2 0022e77c  (GOW1 hfsm_class_can_free 0x13c01c) an HFSM with an owner is finished first, then it may go
bool hfsm2_class_can_free(ObjClass*, ObjHdr* o) {
    Hfsm2* h = hfsm2_of(o);
    if (h->obj.owner) h->vt->finish(as_v1(h));
    return true;
}

// @gow2 0022e7e0  GOW1 hfsm_class_can_deactivate 0x13c074: tells the HFSM (message 0x7a)
bool hfsm2_class_can_deactivate(ObjClass*, ObjHdr* o) {
    HfsmMsg msg = make_msg(0x7a);
    const u32 saved = current_hfsm();
    Hfsm2* h = hfsm2_of(o);
    current_hfsm() = addr_of(h);
    h->vt->handle(as_v1(h), &msg);
    current_hfsm() = saved;
    return true;
}

// GOW2 0x515298 (GOW1 g_hfsm_obj_vt 0x4d4590; GOW2's slot 0x6c, past ObjClassVt, is hfsm_class_release_active)
const ObjClassVt g_hfsm_obj_vt2 = {
    hfsm_class_dtor, hfsm_class_destroy_self, pooled_register, hfsm2_class_update_all, obj_class_shutdown, obj_class_create, obj_class_activate,
    obj_class_update, obj_class_deactivate, obj_class_destroy, reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(hfsm_record_load2), obj_class_slot_2c, obj_class_pause_all,
    obj_class_resume_all, obj_class_slot_38, obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44, obj_class_slot_48,
    hfsm2_class_alloc, reinterpret_cast<void* (*)(ObjClass*, ObjHdr*)>(obj_class_slot_28), hfsm2_class_free, pooled_construct,
    reinterpret_cast<bool (*)(ObjClass*)>(hfsm2_class_can_free), hfsm2_class_can_deactivate, reinterpret_cast<bool (*)(ObjClass*, ObjHdr*)>(obj_class_construct),   // 0x39d21c
    obj_class_find_existing,
};

// @gow2 0022ecb0 @gow2 0022e87c  the HFSM level's constructor (GOW1 0x13c710): a pooled server whose objects come from the
// world's shared class 0x14 pool (made on the world level when there is none yet)
void hfsm_level_construct2(PooledServer* l, const ObjDef* def) {
    pooled_server_init(l, def, &g_hfsm_obj_vt2, 0);
    l->pool = world_shared_pool2(0x14, 0x34, 0, 0x20, 4);
}

// @gow2 004122e8  the HFSM levels' slot 0x4c (GOW1 hfsm_level_alloc 0x380c6c)
ObjHdr* hfsm_level_alloc2(ObjClass*, const ObjDef* def) {
    auto* l = static_cast<PooledServer*>(mem::alloc(sizeof(PooledServer)));
    hfsm_level_construct2(l, def);
    return l ? &l->hdr : nullptr;
}

}  // namespace gowc::engine
