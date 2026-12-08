// SuperMedo God of War Collection PC - decompiled GOW1: class 23's HFSM objects (0x13a48c-0x13c110).
// An Hfsm (0x38 bytes, from the class level's pool) is built from an HfsmDef. On its first update it asks
// the behaviour registry for its behaviour object and lets the behaviour enter its first state (message
// 0x66); messages then go to the current state, which may hand back the next state. While an Hfsm's
// handlers run, g_behaviour_setups.current_hfsm points at it and g_hfsm_message at the message.
#include <cstring>

#include "sdk/cxxrt.h"
#include "gow1//core/behavior_types.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/pooled_server.h"
#include "gow1/game/hfsm.h"
#include "gow1/game/statics.h"
#include "gow1/mem/heap.h"

extern "C" {
// not decompiled yet (class 21, the message system)
}

namespace gowc::engine {

// @gow1 00563980  the message an HFSM's handlers are running on (null outside them)
bep<HfsmMsg> g_hfsm_message;

namespace {

ObjClass* message_system() { return g_006cffd0[21]; }
Instance* current_instance() {
    return ptr<Instance>(u32(reinterpret_cast<InstanceSet*>(g_006cffd0[1].get())->_d8));
}
Hfsm* current_hfsm() { return ptr<Hfsm>(u32(game::g_behaviour_setups.current_hfsm)); }
void set_current_hfsm(Hfsm* h) { game::g_behaviour_setups.current_hfsm = addr_of(h); }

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

// the current state exits (message 0), then the behaviour is destroyed (inlined in reset and the dtors)
void hfsm_release(Hfsm* h) {
    if (!h->behaviour) return;
    if (HfsmState* s = h->state.get()) {
        HfsmMsg msg = make_msg(0);
        s->vt->exit(s, nullptr, h, &msg);
        if (!h->behaviour) return;
    }
    Behaviour* b = h->behaviour.get();
    b->vt->destroy(b);
}

}  // namespace

// message_system_watch 0x141214 (GOW2 0x2337d0 / 0x233a68): moved to src/engine/game/hfsm_shared.cpp
void message_system_watch(ObjClass*, Instance*);
// @gow1 00141218  class 21: stop watching it (empty in this build)
void message_system_unwatch(ObjClass*, Instance*) {}

// @gow1 0013a64c
void hfsm_watch_owner(Hfsm*, Instance* owner) { message_system_watch(message_system(), owner); }

void hfsm_def_destruct(HfsmDef* d);   // 0x13a798 (moved to src/engine/game/hfsm_shared.cpp)

void hfsm_base_destruct(Hfsm* h);
void hfsm_base_destroy(Hfsm* h);
void hfsm_finish(Hfsm* h);
static const HfsmVt k_hfsm_base_vt = {   // @gow1 004d44e8
    hfsm_base_destruct, hfsm_base_destroy,
    reinterpret_cast<void (*)(Hfsm*, HfsmMsg*)>(gowc::sdk::pure_virtual_called), reinterpret_cast<u32 (*)(Hfsm*)>(gowc::sdk::pure_virtual_called),
    reinterpret_cast<void (*)(Hfsm*)>(gowc::sdk::pure_virtual_called), reinterpret_cast<void (*)(Hfsm*)>(gowc::sdk::pure_virtual_called),
    reinterpret_cast<void (*)(Hfsm*)>(gowc::sdk::pure_virtual_called), reinterpret_cast<void (*)(Hfsm*, u32)>(gowc::sdk::pure_virtual_called),
    hfsm_finish,
};

// @gow1 0013a678 @gow1 0013b210  the base constructor
void hfsm_base_construct(Hfsm* h, HfsmDef* def) {
    obj_header_init(&h->obj, reinterpret_cast<const ObjDef*>(def));
    h->obj.owner = nullptr;
    h->obj.def = reinterpret_cast<const ObjDef*>(def);
    h->vt = &k_hfsm_base_vt;
    h->fallback = nullptr;
    h->_28 = 0;
    const char* name = behavior::name(reinterpret_cast<const HfsmDef*>(h->obj.def.get())->type);
    if (std::strcmp(name, "Breakable") == 0) {
        Instance* in = current_instance();
        in->flags = u32(in->flags) & ~1u;
    }
    h->finished = 0;
    hfsm_watch_owner(h, current_instance());
}

// @gow1 0013aba4 @gow1 0013a7cc  the base destructor
void hfsm_base_destruct(Hfsm* h) {
    h->vt = &k_hfsm_base_vt;
    Instance* owner = h->obj.owner;
    message_system_unwatch(message_system(), owner);
    message_handlers_drop(message_system(), h->obj.owner.get());
    auto* def = reinterpret_cast<HfsmDef*>(const_cast<ObjDef*>(h->obj.def.get()));
    if (def && def->owned) {
        hfsm_def_destruct(def);
        mem::free_checked(def);
    }
    obj_detach(&h->obj);
}

// @gow1 0013b330
void hfsm_base_destroy(Hfsm* h) {
    hfsm_base_destruct(h);
    mem::free_checked(h);
}

// @gow1 0013a48c  slot 7: drop the behaviour; with restart, update again (makes a fresh behaviour)
void hfsm_reset(Hfsm* h, u32 restart) {
    hfsm_release(h);
    h->finished = 0;
    h->behaviour = nullptr;
    h->state = nullptr;
    h->fallback = nullptr;
    h->_28 = 0;
    if (restart) h->vt->update(h);
}

// @gow1 0013b064  slot 2: the current state handles the message; a state it returns becomes current, a
// message nobody took goes to the fallback
void hfsm_handle(Hfsm* h, HfsmMsg* msg) {
    if (!h->behaviour || !h->obj.def) return;
    HfsmMsg* saved = g_hfsm_message.get();
    g_hfsm_message = msg;
    if (HfsmState* s = h->state.get()) {
        if (HfsmState* next = s->vt->handle(s, h, msg)) {
            h->state = next;
        } else if (h->fallback) {
            h->fallback(h, msg);
        }
    }
    g_hfsm_message = saved;
}

u32 hfsm_slot_0c(Hfsm*);   // 0x13a5ac (src/engine/game/hfsm_shared.cpp)
void hfsm_slot_10(Hfsm*);   // 0x13a5b4 (src/engine/game/hfsm_shared.cpp)
void hfsm_on_finish(Hfsm*);   // 0x3809a0 (src/engine/game/hfsm_shared.cpp)

// @gow1 0013b67c  slot 5: makes the behaviour (once there is a def) and lets it enter its first state
void hfsm_update(Hfsm* h) {
    if (!h->behaviour) {
        if (auto* def = reinterpret_cast<const HfsmDef*>(h->obj.def.get())) h->behaviour = static_cast<Behaviour*>(behavior::create(def->type));
    }
    if (h->state || !h->behaviour) return;
    HfsmMsg msg = make_msg(0x66);
    HfsmMsg* saved = g_hfsm_message.get();
    g_hfsm_message = &msg;
    Behaviour* b = h->behaviour.get();
    h->state = b->vt->enter(b, h, &msg);
    g_hfsm_message = saved;
}

// @gow1 0013b5a4  slot 8: once, message 0x67 then on_finish; the owner is no longer watched
void hfsm_finish(Hfsm* h) {
    if (h->finished) return;
    HfsmMsg msg = make_msg(0x67);
    Hfsm* saved = current_hfsm();
    set_current_hfsm(h);
    h->vt->handle(h, &msg);
    h->vt->on_finish(h);
    message_system_unwatch(message_system(), h->obj.owner);
    set_current_hfsm(saved);
    h->finished = 1;
}

void hfsm_destruct(Hfsm* h);
void hfsm_destroy(Hfsm* h);
static const HfsmVt k_hfsm_vt = {   // @gow1 004d44b8
    hfsm_destruct, hfsm_destroy, hfsm_handle, hfsm_slot_0c, hfsm_slot_10,
    hfsm_update, hfsm_on_finish, hfsm_reset, hfsm_finish,
};

// @gow1 0013ad5c @gow1 0013ae3c
void hfsm_destruct(Hfsm* h) {
    h->vt = &k_hfsm_vt;
    hfsm_release(h);
    hfsm_base_destruct(h);
}

// @gow1 0013ac70
void hfsm_destroy(Hfsm* h) {
    hfsm_destruct(h);
    mem::free_checked(h);
}

// @gow1 0013b1b8 @gow1 0013b160  owned by the current instance; starts right away
void hfsm_construct(Hfsm* h, HfsmDef* def) {
    hfsm_base_construct(h, def);
    h->behaviour = nullptr;
    h->vt = &k_hfsm_vt;
    h->state = nullptr;
    h->obj.owner = current_instance();
    hfsm_reset(h, 1);
}

// ---- the class 23 level's object slots

// @gow1 0013bea0 @gow2-twin 0022e684  slot 0x0c: killed objects are deactivated, the rest updated
void hfsm_class_update_all(ObjClass* c) {
    for (ObjLink* link = c->active; link;) {
        ObjHdr* o = obj_from_active_link(link);
        const u16 state = o->state;
        link = link->next;
        if (state & kObjStatePaused) continue;
        if (state & (kObjStateKill | kObjStateDestroy)) {
            c->vt->deactivate(c, o);
        } else {
            Hfsm* h = hfsm_of(o);
            set_current_hfsm(h);   // left set afterwards
            h->vt->update(h);
        }
    }
}

// @gow1 0013bdcc @gow2-open 0022e52c  slot 0x4c: only kind-1 defs get an object
ObjHdr* hfsm_class_alloc(ObjClass* c, const ObjDef* d) {
    auto* def = reinterpret_cast<HfsmDef*>(const_cast<ObjDef*>(d));
    if (u32(def->kind) != 1) return nullptr;
    auto* h = static_cast<Hfsm*>(mem::pool_alloc(static_cast<PooledServer*>(c)->pool.get()));
    hfsm_construct(h, def);
    return h ? &h->obj : nullptr;
}

// @gow1 0013bc14 @gow2-twin 0022e0fc  slot 0x54
void hfsm_class_free(ObjClass* c, ObjHdr* o) {
    Hfsm* h = hfsm_of(o);
    h->vt->dtor(h);
    mem::pool_free(static_cast<PooledServer*>(c)->pool.get(), h);
}

// @gow1 0013c01c  slot 0x5c: finishes the HFSM, then it may go
bool hfsm_class_can_free(ObjClass*, ObjHdr* o) {
    Hfsm* h = hfsm_of(o);
    h->vt->finish(h);
    return true;
}

// @gow1 0013c074 @gow2-twin 0022e7e0  slot 0x60: tells the HFSM (message 0x7a)
bool hfsm_class_can_deactivate(ObjClass*, ObjHdr* o) {
    HfsmMsg msg = make_msg(0x7a);
    Hfsm* saved = current_hfsm();
    Hfsm* h = hfsm_of(o);
    set_current_hfsm(h);
    h->vt->handle(h, &msg);
    set_current_hfsm(saved);
    return true;
}

}  // namespace gowc::engine
