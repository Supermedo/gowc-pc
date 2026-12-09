// SuperMedo God of War Collection PC - decompiled GOW1: small actor helpers the creature code uses (see
// foe/actor_util.h). Slot numbers are PS3 vtable slots (byte offset / 4) of the actor classes (game/actor.h).
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "gow1/foe/actor_util.h"
#include "gow1/foe/combat_ctl.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/instance.h"
#include "gow1/engine/model.h"
#include "gow1/engine/name_hash.h"
#include "gow1/game/actor.h"
#include "gow1/game/creature_aura.h"
#include "gow1/mem/heap.h"

extern "C" {
// not decompiled yet
extern gowc::bep<void> g_0053a6b4;                     // the object handle table
}
extern gowc::be<gowc::u32> g_player_obj;               // the player object (+4 its creature, +0xc flags)

namespace gowc::engine {
struct C26Obj;
void actor_show_circle(Actor* a, u32 on);              // 0x6112c actor.cpp
void actor_untie(Actor* a);                            // 0x5faac actor.cpp
void c26_obj_stop_sound(C26Obj* o, const ObjDef* sound);   // 0x1aea30 level_sets.cpp
struct HandleEntry {
    be<u32> handle;             // 0x00 the live handle, or (free) the next free index | 0x80000000
    bep<Instance> instance;     // 0x04
    bep<void> obj;              // 0x08
};
struct HandleTable {
    be<u32> serial;             // 0x00
    be<s32> free;               // 0x04 first free entry
    HandleEntry entries[0x200]; // 0x08
};
}  // namespace gowc::engine

namespace gowc::foe {

using engine::Actor;
using engine::Instance;
using engine::PhysActor;
using engine::Vec4;

namespace {

template <class T>
T& fld(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }

be<u32>& ctl_flags(Actor* a) { return fld<be<u32>>(engine::vcall<u8*>(a, 12), 0x1ac); }

// the ring node of an instance's handle list (Instance +0xf4)
struct HandleNode {
    bep<HandleNode> next;   // 0x00
    bep<HandleNode> prev;   // 0x04
    be<u32> handle;         // 0x08
};

}  // namespace

// @gow1 0005f990
void actor_ctl_set_400(Actor* a) {
    if (engine::vcall<u8*>(a, 12)) ctl_flags(a) = u32(ctl_flags(a)) | 0x400;
}
// @gow1 0005fa1c
void actor_ctl_clear_400(Actor* a) {
    if (engine::vcall<u8*>(a, 12)) ctl_flags(a) = u32(ctl_flags(a)) & ~0x400u;
}
// @gow1 000605c8
void actor_ctl_set_1000(Actor* a) {
    if (engine::vcall<u8*>(a, 12)) ctl_flags(a) = u32(ctl_flags(a)) | 0x1000;
}
// @gow1 00060654
void actor_ctl_clear_1000(Actor* a) {
    if (engine::vcall<u8*>(a, 12)) ctl_flags(a) = u32(ctl_flags(a)) & ~0x1000u;
}

// @gow1 0005fce0  +0xf8 cleared, classes 39, 17 and 3 deactivated; every class 30 object of kind <= 10 gets
// its +0xb4 (as the object's C++ base sits 8 bytes before the Obj) cleared
void instance_sleep(Instance* in) {
    in->_f8 = 0;
    engine::instance_deactivate_class(in, 0x27);
    engine::instance_deactivate_class(in, 0x11);
    engine::instance_deactivate_class(in, 3);
    for (void* link = in->children[engine::child_slot(30)].get(); link; link = *static_cast<bep<void>*>(link)) {
        u8* o = static_cast<u8*>(link) - 0x1c;   // (0 for link 0x14 in the original: never)
        if (((u32(fld<be<u32>>(o, 8)) >> 16) & 0xfff) <= 10) fld<be<u32>>(o, 0xb4) = 0;
    }
}

// @gow1 00061994  the actor's two aura slots hidden (if it has an aura, slot 13), then its instance and every
// instance under it put to sleep
void actor_sleep_tree(Actor* a) {
    if (engine::vcall<void*>(a, 13)) {
        game::aura_hide(engine::vcall<game::CreatureAura*>(a, 13), 0);
        game::aura_hide(engine::vcall<game::CreatureAura*>(a, 13), 1);
    }
    instance_sleep(a->instance.get());
    each_child_instance(a->instance.get(), [](Instance* in) { instance_sleep(in); });
}

// @gow1 00061e34
void actor_deactivate_c17_tree(Actor* a) {
    engine::instance_deactivate_class(a->instance.get(), 0x11);
    each_child_instance(a->instance.get(), [](Instance* in) { engine::instance_deactivate_class(in, 0x11); });
}

// @gow1 00061fec
void actor_activate_c17_tree(Actor* a) {
    engine::instance_activate_class(a->instance.get(), 0x11);
    each_child_instance(a->instance.get(), [](Instance* in) { engine::instance_activate_class(in, 0x11); });
}

// @gow1 0006235c
void actor_activate_c39_tree(Actor* a) {
    engine::instance_activate_class(a->instance.get(), 0x27);
    each_child_instance(a->instance.get(), [](Instance* in) { engine::instance_activate_class(in, 0x27); });
}

// @gow1 000664b4  a live handle's ring node (on its instance, if the entry has one) unlinked and freed, then the
// entry goes back on the free list (whether or not the handle was live)
void handle_release(engine::HandleTable* t, u32 handle) {
    const u32 index = handle & 0x1ff;
    engine::HandleEntry& e = t->entries[index];
    if (u32(e.handle) == handle && e.instance) {
        auto* ring = static_cast<HandleNode*>(e.instance->_f4.get());
        HandleNode* n = ring->next.get();
        while (n != ring && u32(n->handle) != handle) n = n->next.get();
        // (a live handle is always on its instance's ring; the PS3 would unlink a null node otherwise)
        if (n != ring) {
            HandleNode* prev = n->prev.get();
            prev->next = n->next;
            HandleNode* next = n->next.get();
            n->next = nullptr;
            next->prev = prev;
            n->prev = nullptr;
            mem::pool_free(mem::g_heaps.pool_12.get(), n);
        }
    }
    e.handle = (u32(e.handle) & 0x1fffffffu) | 0x80000000u;
    e.handle = (u32(e.handle) & 0xe0000000u) | (u32(t->free) & 0x1fffffffu);
    t->free = s32(index);
}

// @gow1 0005ff74 @gow2-open 000641a0  the first handle of kind 0 (an actor) on the instance's ring released; handle 0 if none
void actor_release_handle(Actor* a) {
    auto* t = static_cast<engine::HandleTable*>(g_0053a6b4.get());
    if (auto* ring = static_cast<HandleNode*>(a->instance->_f4.get())) {
        for (HandleNode* n = ring->next.get(); n != ring; n = n->next.get()) {
            if ((u32(n->handle) & 0xe0000000u) == 0) {
                handle_release(t, n->handle);
                return;
            }
        }
    }
    handle_release(t, 0);
}

// @gow1 000613a4
// health (+0x164) less `amount` (clamped by actor_set_164), +0x188 cleared. With a combat
// control (slot 12) and amount >= 0, each of the listener's six minigame thresholds (its slot 5, -1: none)
// that the health falls past (cur >= threshold > cur - amount) shows the minigame circle; returns 1 then.
u32 actor_hurt(Actor* a, f32 amount) {
    const f32 cur = a->_164;
    if (!engine::vcall<void*>(a, 12) || !(amount >= 0.0f)) {
        engine::actor_set_164(a, cur - amount);
        a->_188 = 0.0f;
        return 0;
    }
    const f32 left = cur - amount;
    u32 crossed = 0;
    for (s32 i = 0; i <= 5; ++i) {
        const s16 at = engine::vcall<s16>(a->listener.get(), 5, i);
        if (at == -1) continue;
        const f32 v = f32(at);
        if (cur >= v && left < v) {
            crossed = 1;
            engine::actor_show_circle(a, 1);
        }
    }
    engine::actor_set_164(a, left);
    a->_188 = 0.0f;
    return crossed;
}

// @gow1 000601bc
// the instance's position (its local matrix's row 3, +0x50), raised by 8 * slot 23 (the actor's height) when
// `raised`. (Fixed 2026-12-09: this read the world matrix (+0xa0), which a root instance never fills, so actors
// without an aim joint, the cabin twins among them, were aimed at the world's origin: the auto-aim and the grab
// lost them unless the stick pointed that way; issues #3 and #6.)
Vec4* actor_aim_point(Vec4* out, Actor* a, u32 raised) {
    const be<f32>* w = a->instance->local.m;
    out->x = f32(w[12]);
    out->y = f32(w[13]);
    out->z = f32(w[14]);
    out->w = f32(w[15]);
    if (raised) out->y = std::fmaf(engine::vcall<f32>(a, 23), 8.0f, f32(out->y));
    return out;
}

// @gow1 0006057c  +0x16c = t; t > 0 clears +0x188; state bit 0x2000000 is set unless this is the player's
// creature with the player's flag 2
void actor_set_stun(Actor* a, f32 t) {
    u8* player = ptr<u8>(u32(g_player_obj));
    if (t > 0.0f) a->_188 = 0.0f;
    if (u32(fld<be<u32>>(player, 4)) != addr_of(a) || !(u32(fld<be<u32>>(player, 0xc)) & 2)) {
        a->state = u32(a->state) | 0x2000000;
    }
    fld<be<f32>>(a, 0x16c) = t;
}

// @gow1 00060098  (GOW2 0x62548 / 0x62888: creature_play_named2 / creature_stop_named2, src/gow2/game/rage_titans2.cpp)
void actor_play_sound_named(Actor* a, const char* name) { actor_play_sound(a, engine::name_hash(name, 0)); }

// @gow1 000600d8  the sound `hash` (the actor's level frame, else the global table) stops looping on its body
void actor_stop_sound(Actor* a, u32 hash) {
    u32 s = engine::level_find_hash(static_cast<u8*>(a->frame.get()), hash);
    if (s == 0) s = addr_of(engine::c24_hashed_find_or_make(hash));
    if (s != 0) engine::c26_obj_stop_sound(reinterpret_cast<engine::C26Obj*>(a->body.get()), ptr<engine::ObjDef>(s));
}

// @gow1 00060150
void actor_stop_sound_named(Actor* a, const char* name) { actor_stop_sound(a, engine::name_hash(name, 0)); }

// moved to src/engine/game/actor_fields.cpp (shared with GOW2): vel_drag 0x606e4

// moved to src/engine/game/actor_fields.cpp (shared with GOW2): snap_min_size 0x470f0

// moved to src/engine/game/actor_fields.cpp (shared with GOW2): phys_actor_follow_joint 0x47674

}  // namespace gowc::foe
