// SuperMedo God of War Collection PC - decompiled GOW1: the Player listener's destructors
// (table 0x4d1f38 slots 0 / 4, player.cpp) and the two helpers only they call.
#include "gow1/engine/object.h"
#include "gow1/game/actor.h"
#include "gow1/game/camera_target.h"
#include "gow1/game/listener.h"
#include "gow1/game/player.h"
#include "gow1/mem/heap.h"
#include "gow1/rope/creature.h"

extern "C" {
extern gowc::be<gowc::u32> g_player_obj;   // player.cpp 0x53ad38 (the player block's +0x628)
}

namespace gowc::magic {
void rock_statue_break();   // 0xfc1ec turn_to_rock.cpp
}

namespace gowc::game {

extern const void* const g_watched_xform_vt;   // player.cpp: 0x4d2ae0
extern const void* const g_player_ctl_vt;      // player.cpp: 0x4d1f38

namespace {

template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }

// an object taken off the hero instance's child list, deactivated and destroyed
void drop_child(engine::Instance* owner, bep<engine::Obj>& slot) {
    engine::Obj* o = slot.get();
    engine::instance_remove_child(owner, o);
    auto* h = reinterpret_cast<engine::ObjHdr*>(o);
    engine::ObjClass* c = engine::obj_class_of(h);
    c->vt->deactivate(c, h);
    h = reinterpret_cast<engine::ObjHdr*>(slot.get());
    c = engine::obj_class_of(h);
    c->vt->destroy(c, h);
    slot = nullptr;
}

}  // namespace

// @gow1 00072df0  the eight instance definitions the listener holds (+0x24..+0x40) released; +0x44 / +0x48
// cleared first
void player_ctl_release_defs(PlayerCtl* p) {
    at<be<u32>>(p, 0x48) = 0;
    at<be<u32>>(p, 0x44) = 0;
    for (u32 off = 0; off <= 0x1c; off += 4) {
        if (u32 d = at<be<u32>>(p, 0x24 + off)) engine::instance_def_release(ptr<void>(d));
    }
}

// @gow1 000721fc  the hero's camera target forgotten, every camera target dropped
void player_cam_targets_drop(PlayerCtl*) {
    g_player_cam_target = nullptr;
    cam_targets_clear();
}

// @gow1 00078eb0 @gow1 000790e0 @gow1-inline 0007911c  slot 0 (0x790e0 is an identical copy; the function list
// splits it at 0x7911c): a statue breaks, the rage ends, the listener's definitions and camera targets go,
// the object at the player block's +0x6f4 and the creature's second node come off the hero instance and are
// destroyed, the joint set and the creature destroyed, the player object forgotten, the fight grid
// transform destructed, then the listener base table
void player_ctl_destruct(PlayerCtl* p) {
    p->vt = g_player_ctl_vt;
    magic::rock_statue_break();
    player_rage_set(p, 0);
    player_ctl_release_defs(p);
    engine::instance_def_release(p->target.get());
    player_cam_targets_drop(p);
    auto& held = *reinterpret_cast<bep<engine::Obj>*>(player_block_at(0x6f4));
    drop_child(p->creature->instance.get(), held);
    rope::Creature* c = p->creature.get();
    drop_child(c->instance.get(), c->body2);
    if (void* js = p->joints.get()) engine::vcall<void>(js, 1);
    if (rope::Creature* cr = p->creature.get()) engine::vcall<void>(cr, 1);
    g_player_obj = 0;
    // watched_xform_dtor (0xd90d4)
    *reinterpret_cast<bep<const void>*>(&p->xform) = g_watched_xform_vt;
    watched_xform_unregister(&p->xform);
    p->vt = engine::k_listener_base_vt;
}

// @gow1 00078c6c  slot 4: destructed and freed
void player_ctl_destroy(PlayerCtl* p) {
    player_ctl_destruct(p);
    mem::free(p);
}

}  // namespace gowc::game
